#include "core/equationops.h"
#include "core/contentcontrolops.h"
#include "core/fieldops.h"
#include "core/editops.h"
#include "core/permranges.h"
#include "core/trackpolicy.h"
#include "core/listpresets.h"
#include "core/reviewops.h"
#include "core/styleops.h"
#include "core/themeops.h"

#include "core/pictureops.h"
#include "core/tableops.h"
#include "core/trackedmove.h"
#include "core/wordformat.h"
#include "core/writeprops.h"
#include "text/textprops.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QPointer>
#include <QRegularExpression>
#include <QSet>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextList>
#include <algorithm>
#include <cmath>
#include <optional>

using namespace jp::office;
using namespace jp::office::wml;

namespace jp::write {

namespace {

// The properties that go with the end of a paragraph (what a section ending in it and the XML after it belong to: the paragraph mark's own), and
// with its beginning (the XML before it, the attributes it had in the file). When a paragraph is cut in two, the second half has the mark's, and
// the first keeps the beginning's; when two become one, the result has the first's beginning and the last's end.
const int kTail[] = {flow::fp::SectionBreakAfter, prop::SectionData, prop::RawAfter};
const int kHead[] = {prop::RawBefore, prop::ParaAttrs, prop::LastSection, prop::MarkFormat, flow::fp::AdvanceTop};

void copyTail(const QTextBlockFormat &from, QTextBlockFormat *to)
{
    for (int key : kTail) {
        if (from.hasProperty(key)) to->setProperty(key, from.property(key));
        else to->clearProperty(key);
    }
}

void copyHead(const QTextBlockFormat &from, QTextBlockFormat *to)
{
    for (int key : kHead) {
        if (from.hasProperty(key)) to->setProperty(key, from.property(key));
        else to->clearProperty(key);
    }
}

void clearTail(QTextBlockFormat *f)
{
    for (int key : kTail) f->clearProperty(key);
}

// The frame a paragraph is a part of (none: 0, the text). A frame's paragraphs are set apart from the text round them: no edit joins one to the other, and a paragraph made
// beside a frame's is of the frame only when it is made in the frame.
int frameKeyOf(const QTextBlock &b)
{
    const QTextBlockFormat f = b.blockFormat();
    return f.boolProperty(tp::OutOfLayout) ? f.intProperty(flow::fp::Frame) : 0;
}

// Whether the paragraphs are in the same place (the same frame, or both in the text): the paragraph marks between them can be taken out.
bool sameFrame(const QTextBlock &a, const QTextBlock &b) { return frameKeyOf(a) == frameKeyOf(b); }

// What puts a paragraph where it is, besides its cell: the frame it is a part of. A format made for the paragraph (a style's) has these given from the paragraph's own.
void copyPlace(const QTextBlockFormat &from, QTextBlockFormat *to)
{
    for (int key : {int(flow::fp::Cell), int(flow::fp::Frame), int(tp::OutOfLayout), int(prop::EndnoteBlock), int(prop::EndnoteNote), int(prop::EndnoteStyle)}) {
        if (from.hasProperty(key)) to->setProperty(key, from.property(key));
        else to->clearProperty(key);
    }
}

void clearHead(QTextBlockFormat *f)
{
    for (int key : kHead) f->clearProperty(key);
}

void setBlockFormatKeepingList(QTextBlock block, QTextBlockFormat nf)
{
    nf.setObjectIndex(block.blockFormat().objectIndex());
    QTextCursor(block).setBlockFormat(nf);
}

// Gives a paragraph a format of its own making (a style's, a copy's), with `list` its list (none: it is in no list).
void setBlockFormatInList(QTextBlock block, QTextBlockFormat nf, QTextList *list)
{
    nf.setObjectIndex(-1);
    if (QTextList *old = block.textList()) old->remove(block);
    QTextCursor(block).setBlockFormat(nf);
    if (list) list->add(block);
}

// (A picture in the line is something to see, a step of the caret as a letter is; one set at a place on the page shows nothing in the text.)
bool isZeroWidth(const QTextCharFormat &f) { return isAtom(f) && f.stringProperty(tp::Field) == QLatin1String("raw:") && !f.hasProperty(tp::InlineObject); }

// The format of the character at `position` (the one that comes after it).
QTextCharFormat charAt(QTextDocument *doc, int position)
{
    QTextCursor t(doc);
    t.setPosition(position + 1);
    return t.charFormat();
}

QTextCharFormat typingFormat(const QTextCursor &c)
{
    QTextCharFormat f = c.charFormat();
    // (Text typed beside what a tracked change deleted is not deleted, nor hidden.)
    if (f.hasProperty(prop::TrackedDeleted)) {
        if (f.intProperty(prop::TrackedDeleted) == prop::HiddenByDeletion) f.clearProperty(tp::HiddenText);
        f.clearProperty(prop::TrackedDeleted);
    }
    // (Nor is it text a tracked change changed or inserted: the look of the changes is the structure's, put on by whoever inserts.)
    f.clearProperty(tp::Revision);
    f.clearProperty(tp::RevisionAuthor);
    f.clearProperty(tp::RevisionFormat);
    // (Text typed beside the result of a page reference is not that result: it shows as it is typed.)
    if (f.stringProperty(tp::Field).startsWith(QLatin1String("pageref:"))) f.clearProperty(tp::Field);
    // (Nor is text typed beside the blanks that are a reference's result: its blanks count in the line's height as any typed do.)
    f.clearProperty(tp::BlankFieldResult);
    if (!isAtom(f)) return f;
    // Beside a piece kept as XML: the look of the text before it, else of the paragraph's mark.
    const QTextBlock b = c.block();
    for (int p = c.position() - 1; p >= b.position(); --p) {
        QTextCharFormat t = charAt(c.document(), p);
        t.clearProperty(tp::BlankFieldResult);
        if (!isAtom(t)) return t;
    }
    return withoutAtom(markFormat(b));
}

// The format for text typed at the cursor, with the look of the tracked changes the place is inside of (text put between the pieces of an insertion, by a person who does not track, is in it).
QTextCharFormat typingFormatIn(WriteDoc &doc, const QTextCursor &c)
{
    QTextCharFormat f = typingFormat(c);
    if (c.document() != doc.story()) return f;
    auto marked = [&](int pos) {
        if (pos < c.block().position() || pos >= c.block().position() + c.block().length() - 1) return false;
        const QTextCharFormat cf = charAt(c.document(), pos);
        return cf.hasProperty(tp::Revision) || (cf.hasProperty(prop::Atom) && storedBytes(cf, prop::Atom).size() > 0);
    };
    if (!marked(c.position() - 1) && !marked(c.position())) return f;
    const RevisionLook look = revisionLookAt(c.block(), c.position());
    return withRevisionLook(f, false, look.deleted ? 0 : look.kind, doc.reviewerIndex(look.author));
}

// The place of the visible character before (after) `position` in its paragraph; -1 when the paragraph has none that way.
// (Text a tracked change deleted is not something a step of the caret or a key deletes: it stays, marked, and the edit acts on what is not deleted.)
bool isUnseen(const QTextCharFormat &f) { return isZeroWidth(f) || f.hasProperty(prop::TrackedDeleted); }

int visibleBefore(QTextDocument *d, int position)
{
    const int start = d->findBlock(position).position();
    for (int p = position - 1; p >= start; --p)
        if (!isUnseen(charAt(d, p))) return p;
    return -1;
}

int visibleAfter(QTextDocument *d, int position)
{
    const QTextBlock b = d->findBlock(position);
    const int end = b.position() + b.length() - 1;
    for (int p = position; p < end; ++p)
        if (!isUnseen(charAt(d, p))) return p;
    return -1;
}

// Whether the paragraph is one a tracked change deleted whose mark and text all show nothing: it takes no room, and there is nothing in it for a person to
// edit.
bool isHiddenDeleted(const QTextBlock &b)
{
    if (!b.isValid() || !markFormat(b).hasProperty(prop::TrackedDeleted)) return false;
    for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
        const QTextCharFormat cf = it.fragment().charFormat();
        if (!cf.hasProperty(prop::TrackedDeleted) && !isZeroWidth(cf)) return false;
    }
    return true;
}

// Where text put at `position` is not inside what a tracked change deleted (in the file it would be deleted with it): just inside the start of a deletion it
// goes before it, anywhere else inside it, after it. (A place outside any deletion is left as it is.)
int outsideDeletion(const QTextBlock &b, int position)
{
    struct Edge { int at; bool open; };
    QVector<Edge> edges;
    for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
        const QTextFragment f = it.fragment();
        const QTextCharFormat cf = f.charFormat();
        if (!cf.hasProperty(prop::Atom)) continue;
        const Inline a = unpackAtom(storedBytes(cf, prop::Atom));
        if (a.kind != Inline::ParaAtom || (a.role != Inline::Open && a.role != Inline::Close) || (a.tag != QLatin1String("del") && a.tag != QLatin1String("moveFrom"))) continue;
        const QString t = f.text();
        for (int k = 0; k < t.size(); ++k)
            if (t[k] == QChar::ObjectReplacementCharacter) edges.push_back({f.position() + k, a.role == Inline::Open});
    }
    int from = -1, to = -1;   // the outermost deletion that has the place inside it
    QVector<int> open;
    for (const Edge &e : std::as_const(edges)) {
        if (e.open) {
            open.push_back(e.at);
        } else if (!open.isEmpty()) {
            const int start = open.takeLast();
            if (start < position && position <= e.at && (from < 0 || start < from)) {
                from = start;
                to = e.at;
            }
        }
    }
    if (from < 0) return position;
    return position == from + 1 ? from : to + 1;
}

// Puts the cursor where typing and pasting are not in what a tracked change deleted: out of a paragraph that shows nothing, to the end of the last paragraph
// before it that does (the start of the next if there is none), and out of a deletion in the paragraph.
void settleBesideDeletions(QTextCursor &c)
{
    if (c.hasSelection()) return;
    QTextBlock b = c.block();
    if (isHiddenDeleted(b)) {
        QTextBlock v = b.previous();
        while (v.isValid() && isHiddenDeleted(v)) v = v.previous();
        if (v.isValid()) {
            c.setPosition(v.position() + v.length() - 1);
        } else {
            v = b.next();
            while (v.isValid() && isHiddenDeleted(v)) v = v.next();
            if (v.isValid()) c.setPosition(v.position());
        }
        b = c.block();
    }
    for (int i = 0; i < 4; ++i) {
        const int at = outsideDeletion(b, c.position());
        if (at == c.position()) break;
        c.setPosition(at);
    }
}

// A tag that has a start and an end in a paragraph (a hyperlink, a content control, a tracked change...), open where the paragraph is cut:
// what the first half must close, and the second open again.
struct Wrapper {
    QTextCharFormat openFormat, closeFormat;
};

QVector<Wrapper> wrappersOpenAt(const QTextBlock &b, int position)
{
    struct Item { office::wml::Inline atom; QTextCharFormat format; int at; };
    QVector<Item> items;
    for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
        const QTextFragment f = it.fragment();
        const QTextCharFormat cf = f.charFormat();
        if (!cf.hasProperty(prop::Atom)) continue;
        const Inline a = unpackAtom(storedBytes(cf, prop::Atom));
        if (a.kind != Inline::ParaAtom || (a.role != Inline::Open && a.role != Inline::Close)) continue;
        const QString t = f.text();
        for (int k = 0; k < t.size(); ++k)
            if (t[k] == QChar::ObjectReplacementCharacter) items.push_back({a, cf, f.position() + k});
    }
    QVector<int> stack;
    QVector<QPair<int, int>> pairs;
    for (int i = 0; i < items.size(); ++i) {
        if (items[i].atom.role == Inline::Open) {
            stack.push_back(i);
        } else {
            // (An end closes the nearest start of its tag that is open: a stray start above it, from a copy, is not part of the pair.)
            int at = int(stack.size()) - 1;
            while (at >= 0 && items[stack[at]].atom.tag != items[i].atom.tag) --at;
            if (at >= 0) {
                pairs.push_back({stack[at], i});
                stack.resize(at);
            }
        }
    }
    QVector<Wrapper> out;
    std::sort(pairs.begin(), pairs.end());
    for (const auto &pr : std::as_const(pairs))
        if (items[pr.first].at < position && items[pr.second].at >= position) out.push_back({items[pr.first].format, items[pr.second].format});
    return out;
}

// Where the cursor is as the person sees it: before the first visible character and after the last, whatever pieces kept as XML
// that show nothing are beside it (a cut there is a cut at the start or the end of the paragraph).
void settleAtEdges(QTextCursor &c)
{
    QTextDocument *d = c.document();
    const QTextBlock b = c.block();
    if (visibleAfter(d, c.position()) < 0) c.setPosition(b.position() + b.length() - 1);
    else if (visibleBefore(d, c.position()) < 0) c.setPosition(b.position());
}

// Closes, at the end of `first`, the wrappers that were open where it was cut from `second`, and opens them again at the start of `second`.
void rewrap(const QVector<Wrapper> &wrappers, QTextBlock first, QTextBlock second)
{
    if (wrappers.isEmpty()) return;
    QTextCursor t(first);
    t.movePosition(QTextCursor::EndOfBlock);
    for (int i = int(wrappers.size()) - 1; i >= 0; --i) t.insertText(QString(QChar::ObjectReplacementCharacter), wrappers[i].closeFormat);
    QTextCursor u(second);
    u.setPosition(second.position());
    for (const Wrapper &w : wrappers) u.insertText(QString(QChar::ObjectReplacementCharacter), w.openFormat);
}

} // namespace

namespace {
// The copy of an endnote whose words the edit that is going on is in (see NoteScopeGuard): 0 for none.
// (Main thread only: no worker thread reaches this: the only worker threads of the app run the find-pane scan (scanRegex over a copy of the plain text, with edits blocked meanwhile), a password check, and the recovery copy writer (writes a snapshot made on the window's thread); none calls an editing command. Trivially destructible, as tools/check_thread_local_allowed.txt says.)
thread_local int t_noteScope = 0;
} // namespace

bool isLocked(const QTextBlock &block)
{
    if (!block.isValid()) return false;
    const QTextBlockFormat f = block.blockFormat();
    if (f.hasProperty(prop::RawBlock)) return true;
    if (!f.hasProperty(prop::EndnoteBlock)) return false;
    return !(t_noteScope != 0 && f.intProperty(prop::EndnoteNote) == t_noteScope);   // (every paragraph of the endnotes but those of the note that is being edited)
}

EndnoteSpan endnoteSpanAt(const QTextDocument *story, int position)
{
    EndnoteSpan s;
    if (!story || position < 0) return s;
    QTextBlock b = story->findBlock(position);
    if (!b.isValid() || !b.blockFormat().hasProperty(prop::EndnoteBlock)) return s;
    const int serial = b.blockFormat().intProperty(prop::EndnoteNote);
    if (serial == 0) return s;   // (the separator)
    auto same = [&](const QTextBlock &x) { return x.isValid() && x.blockFormat().hasProperty(prop::EndnoteBlock) && x.blockFormat().intProperty(prop::EndnoteNote) == serial; };
    QTextBlock first = b, last = b;
    while (same(first.previous())) first = first.previous();
    while (same(last.next())) last = last.next();
    s.valid = true;
    s.editable = serial > 0;
    s.serial = std::abs(serial);
    s.blockFrom = first.position();
    s.textTo = last.position() + last.length() - 1;
    s.textFrom = s.blockFrom;
    // The number that begins the note is the first character of its first paragraph.
    if (first.length() > 1) {
        const QTextFragment f = first.begin().fragment();
        const QTextCharFormat cf = f.charFormat();
        if (f.isValid() && cf.hasProperty(prop::Atom)) {
            const QByteArray bytes = storedBytes(cf, prop::Atom);
            if (bytes.contains("endnoteRef") && unpackAtom(bytes).tag == QLatin1String("endnoteRef")) s.textFrom = first.position() + 1;
        }
    }
    return s;
}

bool inEndnoteWords(const QTextCursor &c)
{
    if (!c.document()) return false;
    const EndnoteSpan s = endnoteSpanAt(c.document(), c.anchor());
    return s.valid && s.editable;
}

namespace {
// (Main thread only: no worker thread reaches this: the only worker threads of the app run the find-pane scan (scanRegex over a copy of the plain text, with edits blocked meanwhile), a password check, and the recovery copy writer (writes a snapshot made on the window's thread); none calls an editing command. Trivially destructible, as tools/check_thread_local_allowed.txt says.)
thread_local int t_guardDepth = 0;
} // namespace

NoteScopeGuard::NoteScopeGuard(WriteDoc &doc, QTextCursor &c) : m_doc(&doc), m_cursor(&c), m_before(t_noteScope), m_outermost(t_guardDepth++ == 0) { enter(c); }

NoteScopeGuard::NoteScopeGuard(const QTextCursor &c) : m_before(t_noteScope) { enter(c); }

void NoteScopeGuard::enter(const QTextCursor &c)
{
    const EndnoteSpan s = c.document() ? endnoteSpanAt(c.document(), c.anchor()) : EndnoteSpan();
    t_noteScope = s.valid && s.editable ? s.serial : 0;
}

NoteScopeGuard::~NoteScopeGuard()
{
    t_noteScope = m_before;
    if (!m_doc) return;
    --t_guardDepth;
    if (m_outermost) m_doc->refreshEndnoteCopies(m_cursor);
}

int noteStartOf(const QTextCursor &c)
{
    if (!c.document()) return 0;
    if (const int start = noteTextStart(c.document())) return start;
    const EndnoteSpan s = endnoteSpanAt(c.document(), c.anchor());
    return s.valid && s.editable ? s.textFrom : 0;
}

int editableEnd(const QTextDocument *story)
{
    // (The endnotes the pages set are the last paragraphs of the story, marked as theirs: the text the person has ends where they begin. Where they begin is kept for the story as it
    // is, and checked each time it is asked for: a story's revision goes back with an undo, so it does not say whether the story is as it was.)
    static QPointer<const QTextDocument> seenStory;   // (a pointer that goes with the story: another at the same address is not it)
    static int seenEnd = 0;
    if (!story) return 0;
    auto marked = [](const QTextBlock &b) { return b.isValid() && b.blockFormat().hasProperty(prop::EndnoteBlock); };
    const int whole = story->characterCount() - 1;
    if (!marked(story->lastBlock())) return whole;
    if (seenStory.data() == story && seenEnd < whole) {
        const QTextBlock first = story->findBlock(seenEnd + 1);
        if (first.isValid() && first.position() == seenEnd + 1 && marked(first) && !marked(first.previous())) return seenEnd;
    }
    QTextBlock first = story->lastBlock();
    while (marked(first.previous())) first = first.previous();
    seenStory = story;
    seenEnd = std::max(0, first.position() - 1);
    return seenEnd;
}

namespace {
bool noteBlock(const QTextBlock &b) { return b.isValid() && b.blockFormat().hasProperty(prop::EndnoteBlock); }

// The place the person may be at that `p` is held to when it is in the endnotes (they are paragraphs of the story, in the middle of it where a section's are set at its end): going on
// (`direction` above 0), the start of the paragraph after them, where there is one; going back (below 0), the end of the paragraph before them; with none, the nearer of the two, by
// the paragraph of the notes it is in (the first half is nearer the text above them). `p` itself where it is not in them.
int outOfEndnotes(QTextDocument *d, int p, int direction)
{
    QTextBlock b = d->findBlock(p);
    if (!noteBlock(b)) return p;
    QTextBlock first = b, last = b;
    while (noteBlock(first.previous())) first = first.previous();
    while (noteBlock(last.next())) last = last.next();
    const int before = std::max(0, first.position() - 1);
    if (!last.next().isValid() || direction < 0) return before;
    const int after = last.next().position();
    if (direction > 0) return after;
    int index = 0, count = 0;
    for (QTextBlock x = first;; x = x.next()) {
        if (x == b) index = count;
        ++count;
        if (x == last) break;
    }
    return index * 2 < count ? before : after;
}
} // namespace

bool touchesEndnotes(const QTextDocument *story, int from, int to)
{
    if (!story) return false;
    for (QTextBlock b = story->findBlock(from); b.isValid() && b.position() <= to; b = b.next())
        if (noteBlock(b)) return true;
    return false;
}

int noteTextStart(const QTextDocument *story)
{
    if (!story || !story->property("jwNote").toBool()) return 0;
    // The number's mark is the first character of the first paragraph (a note that has none, which a custom mark may do, has all its text to edit).
    const QTextBlock first = story->begin();
    if (!first.isValid() || first.length() < 2) return 0;
    const QTextFragment f = first.begin().fragment();
    const QTextCharFormat cf = f.charFormat();
    if (!f.isValid() || !cf.hasProperty(prop::Atom) || f.position() != first.position()) return 0;
    const QByteArray bytes = storedBytes(cf, prop::Atom);
    if (!bytes.contains("footnoteRef")) return 0;
    return unpackAtom(bytes).tag == QLatin1String("footnoteRef") ? first.position() + 1 : 0;
}

void holdInBody(QTextCursor &c, int direction)
{
    QTextDocument *d = c.document();
    if (!d) return;
    // A note's story: the number's mark is held out (the caret and a selection begin after it).
    if (const int start = noteTextStart(d)) {
        const int position = std::max(c.position(), start), anchor = std::max(c.anchor(), start);
        if (position != c.position() || anchor != c.anchor()) {
            c.setPosition(anchor);
            c.setPosition(position, QTextCursor::KeepAnchor);
        }
        return;
    }
    const int end = editableEnd(d);
    // (A caret with no selection is held as one place; the end a selection began at is held by where it is, the other by the way it went.)
    const int position = outOfEndnotes(d, std::min(c.position(), end), direction);
    const int anchor = c.anchor() == c.position() ? position : outOfEndnotes(d, std::min(c.anchor(), end), 0);
    if (anchor == c.anchor() && position == c.position()) return;
    c.setPosition(anchor);
    c.setPosition(position, QTextCursor::KeepAnchor);
}

bool intoBody(QTextCursor &c)
{
    QTextDocument *d = c.document();
    if (!d) return false;
    // The words of one endnote: an edit there is the note's, and the selection stays in them.
    if (const EndnoteSpan s = endnoteSpanAt(d, c.anchor()); s.valid && s.editable) {
        const int position = std::clamp(c.position(), s.textFrom, s.textTo), anchor = std::clamp(c.anchor(), s.textFrom, s.textTo);
        if (position != c.position() || anchor != c.anchor()) {
            c.setPosition(anchor);
            c.setPosition(position, QTextCursor::KeepAnchor);
        }
        return true;
    }
    if (c.selectionStart() > editableEnd(d)) return false;
    // (Wholly in one run of endnotes set in the middle of the text: nothing is to be done either.)
    const QTextBlock first = d->findBlock(c.selectionStart()), last = d->findBlock(c.selectionEnd());
    if (noteBlock(first) && noteBlock(last)) {
        bool run = true;
        for (QTextBlock b = first; run; b = b.next()) {
            run = noteBlock(b);
            if (b == last) break;
        }
        if (run) return false;
    }
    holdInBody(c);
    return true;
}

bool isInvisibleAtom(const QTextCharFormat &format) { return isZeroWidth(format); }

QTextCharFormat markFormat(const QTextBlock &block)
{
    if (!block.previous().isValid() && block.blockFormat().hasProperty(prop::MarkFormat)) return unpackFormat(storedBytes(block.blockFormat(), prop::MarkFormat));
    return block.charFormat();
}

void setMarkFormat(QTextBlock block, const QTextCharFormat &format)
{
    QTextCursor(block).setBlockCharFormat(format);
    if (!block.previous().isValid()) {
        QTextBlockFormat bf = block.blockFormat();
        setStored(bf, prop::MarkFormat, packFormat(format));
        QTextCursor(block).setBlockFormat(bf);
    }
}

QVector<QTextBlock> selectedBlocks(const QTextCursor &c)
{
    QVector<QTextBlock> out;
    QTextDocument *d = c.document();
    QTextBlock first = d->findBlock(c.selectionStart()), last = d->findBlock(c.selectionEnd());
    if (c.hasSelection() && last != first && c.selectionEnd() == last.position()) last = last.previous();
    for (QTextBlock b = first; b.isValid(); b = b.next()) {
        out.push_back(b);
        if (b == last) break;
    }
    return out;
}

// ---- typing

namespace {

// Whether a paragraph has the instruction of an ADVANCE field (with \\y) among its characters.
bool hasAdvanceField(const QTextBlock &block)
{
    for (QTextBlock::iterator it = block.begin(); !it.atEnd(); ++it) {
        const QTextCharFormat f = it.fragment().charFormat();
        if (isAtom(f) && advanceTopOf(unpackAtom(storedBytes(f, prop::Atom)))) return true;
    }
    return false;
}

// A paragraph asks for a place (fp::AdvanceTop) by its ADVANCE field, and only while it has it: when an edit has taken the field out of the paragraph the cursor is in, the ask
// goes too, as part of that edit (one undo brings back both).
struct AdvanceGuard {
    explicit AdvanceGuard(const QTextCursor &cursor) : c(cursor) {}
    ~AdvanceGuard()
    {
        const QTextBlock b = c.block();
        if (!b.isValid() || !b.blockFormat().hasProperty(flow::fp::AdvanceTop) || hasAdvanceField(b)) return;
        QTextCursor t(b);
        t.joinPreviousEditBlock();
        QTextBlockFormat f = b.blockFormat();
        f.clearProperty(flow::fp::AdvanceTop);
        t.setBlockFormat(f);
        t.endEditBlock();
    }
    const QTextCursor &c;
};

// An edit block that is opened when the edit needs it (the endnotes taken out of the story and the paragraphs joined are one step of the undo stack) and is ended with the scope.
struct HeldEdit {
    explicit HeldEdit(QTextDocument *d) : cursor(d) {}
    ~HeldEdit()
    {
        if (open) cursor.endEditBlock();
    }
    void begin()
    {
        if (open) return;
        open = true;
        cursor.beginEditBlock();
    }
    QTextCursor cursor;
    bool open = false;
    HeldEdit(const HeldEdit &) = delete;
    HeldEdit &operator=(const HeldEdit &) = delete;
};

// Numbers the items of the lists again when an edit that can change them is done (the guard is made before the edit's own edit block, and what it changes joins that edit's
// undo step). Edits that call one another renumber once, when the first is done.
struct NumberGuard {
    NumberGuard(WriteDoc &d, QTextDocument *s) : doc(d), story(s)
    {
        if (depth()++ == 0) {
            sections() = doc.sectionCount();
            revision() = s->revision();
        }
    }
    ~NumberGuard()
    {
        if (--depth() == 0) {
            // (An edit that changed the sections, or took the notes out of the story to join the paragraphs round them, sets the endnotes at the ends of sections again, as part of its
            // own undo step.)
            if (doc.hasSectionEndEndnotes() && (doc.sectionCount() != sections() || doc.endnoteTailsStripped())) doc.rebuildEndnoteTails();
            // (An edit of the text that changed which notes its references name sets the endnotes again, and numbers the notes and their references anew, as part of its own undo step.)
            if (story == doc.story() && (story->revision() != revision() || doc.endnoteSettlePending())) doc.settleEndnotes();
            doc.renumberLists(story);
        }
    }
    // (The counters of this guard are main thread only: no worker thread reaches this: the only worker threads of the app run the find-pane scan (scanRegex over a copy of the plain text, with edits blocked meanwhile), a password check, and the recovery copy writer (writes a snapshot made on the window's thread); none calls an editing command. Trivially destructible, as tools/check_thread_local_allowed.txt says.)
    static int &sections()
    {
        static thread_local int n = 0;
        return n;
    }
    static int &revision()
    {
        static thread_local int n = 0;
        return n;
    }
    NumberGuard(const NumberGuard &) = delete;
    NumberGuard &operator=(const NumberGuard &) = delete;
    static int &depth()
    {
        static thread_local int d = 0;
        return d;
    }
    WriteDoc &doc;
    QTextDocument *story;
};

} // namespace

// ---- tracked changes (Track Changes on): the same commands make changes that are recorded

namespace {

// (This depth and the story below are main thread only: no worker thread reaches this: the only worker threads of the app run the find-pane scan (scanRegex over a copy of the plain text, with edits blocked meanwhile), a password check, and the recovery copy writer (writes a snapshot made on the window's thread); none calls an editing command. Trivially destructible, as tools/check_thread_local_allowed.txt says.)
int &untrackedDepth()
{
    static thread_local int d = 0;
    return d;
}

const QTextDocument *&trackedStory()
{
    static thread_local const QTextDocument *s = nullptr;
    return s;
}

// Whether an edit of the story the cursor is in is recorded as a tracked change: the text, a header, a footer, a footnote, or the story of a text box being changed.
bool tracking(const WriteDoc &doc, const QTextCursor &c)
{
    return doc.trackChanges() && untrackedDepth() == 0 && (c.document() == doc.story() || doc.isSideStory(c.document()) || (trackedStory() && c.document() == trackedStory()));
}

// With Track Changes on, an edit that is not recorded as a tracked change (in a header, a footer, or a note; a list or an indent) is made as it is with Track Changes off, and the document says
// so once the edit has made a step of the history.
class UntrackedNote {
public:
    UntrackedNote(WriteDoc &doc, bool applies = true) : m_doc(doc), m_before(doc.nextStepSerial()), m_on(applies && doc.trackChanges() && untrackedDepth() == 0) {}
    UntrackedNote(WriteDoc &doc, const QTextCursor &c) : UntrackedNote(doc, doc.isSideStory(c.document()) && !tracking(doc, c)) {}
    ~UntrackedNote()
    {
        if (m_on && m_doc.nextStepSerial() > m_before) m_doc.noteUntrackedChange();
    }
    UntrackedNote(const UntrackedNote &) = delete;
    UntrackedNote &operator=(const UntrackedNote &) = delete;

private:
    WriteDoc &m_doc;
    quint64 m_before;
    bool m_on;
};

// Whether a command on the body's paragraphs is recorded as a change of their properties (the old indents and list kept in each paragraph's record): the text, with Track Changes on. The paragraphs
// of a header, a footer, a note, or a text box are made as they are with Track Changes off, and the document says so.
bool recordsParagraphs(const WriteDoc &doc, const QTextCursor &c)
{
    return tracking(doc, c) && c.document() == doc.story();
}

// The paragraphs a list or indent command changes, as they were: when it goes out of scope each one that changed is given the record of its old properties (the old list and indents too), in the
// command's own step (it holds an edit block of the document open until then, so the change and its record are one Undo).
class ParagraphRecord {
public:
    ParagraphRecord(WriteDoc &doc, const QTextCursor &c, bool applies = true) : m_doc(doc), m_on(applies && recordsParagraphs(doc, c)), m_edit(c.document())
    {
        if (m_on) m_edit.beginEditBlock();
    }
    ~ParagraphRecord() { finish(); }
    // The records are made and the step is closed (once).
    void finish()
    {
        if (!m_on) return;
        m_on = false;
        for (const auto &was : std::as_const(m_was)) {
            const QTextBlockFormat now = was.first.blockFormat();
            if (now == was.second) continue;
            const QTextBlockFormat recorded = withParagraphRecord(m_doc, was.second, now);
            if (recorded != now) setBlockFormatKeepingList(was.first, recorded);
        }
        m_edit.endEditBlock();
    }
    void before(const QTextBlock &b)
    {
        if (m_on) m_was.push_back({b, b.blockFormat()});
    }
    ParagraphRecord(const ParagraphRecord &) = delete;
    ParagraphRecord &operator=(const ParagraphRecord &) = delete;

private:
    WriteDoc &m_doc;
    bool m_on;
    QTextCursor m_edit;
    QVector<std::pair<QTextBlock, QTextBlockFormat>> m_was;
};

// The look of text the reviewer inserted.
QTextCharFormat insertedLook(WriteDoc &doc, const QTextCharFormat &f) { return withRevisionLook(f, false, 1, doc.reviewerIndex(doc.reviewer())); }

// Whether the place is just inside an insertion of the reviewer's.
bool insideOwnInsertion(WriteDoc &doc, const QTextBlock &b, int position)
{
    const QVector<std::pair<QString, QByteArray>> open = openRevisionsAt(b, position);
    return !open.isEmpty() && open.last().first == QLatin1String("ins") && revisionAuthorOf(open.last().second) == doc.reviewer();
}

// Whether the character at `position` is a piece that ends (or begins) an insertion of the reviewer's.
bool ownInsertionEdge(WriteDoc &doc, QTextDocument *d, int position, bool end)
{
    const QTextBlock b = d->findBlock(position);
    if (position < b.position() || position >= b.position() + b.length() - 1) return false;
    const QTextCharFormat cf = charAt(d, position);
    if (!cf.hasProperty(prop::Atom)) return false;
    const Inline a = unpackAtom(storedBytes(cf, prop::Atom));
    if (a.kind != Inline::ParaAtom || a.tag != QLatin1String("ins") || a.role != (end ? Inline::Close : Inline::Open)) return false;
    if (end) {
        // (The author is the start tag's: the insertion this piece closes.)
        const QVector<std::pair<QString, QByteArray>> open = openRevisionsAt(b, position);
        return !open.isEmpty() && open.last().first == QLatin1String("ins") && revisionAuthorOf(open.last().second) == doc.reviewer();
    }
    return revisionAuthorOf(a.raw) == doc.reviewer();
}

// Text typed (no paragraph break in it) as an insertion: inside the reviewer's own insertion when the caret is in one (or just after it), else between the pieces of a new one.
void trackedType(WriteDoc &doc, QTextCursor &c, const QString &text)
{
    QTextDocument *d = c.document();
    settleBesideDeletions(c);
    // Just after an insertion of the reviewer's, typing goes on in it.
    if (c.position() > c.block().position() && ownInsertionEdge(doc, d, c.position() - 1, true)) c.setPosition(c.position() - 1);
    QTextCharFormat f = typingFormat(c);
    if (insideOwnInsertion(doc, c.block(), c.position())) {
        c.insertText(text, insertedLook(doc, f));
        return;
    }
    const QByteArray tag = revisionStartTag(doc, QStringLiteral("ins"));
    const int at = c.position();
    c.beginEditBlock();
    c.insertText(QString(QChar::ObjectReplacementCharacter), revisionPiece(tag, QStringLiteral("ins"), true, f));
    c.insertText(text, insertedLook(doc, f));
    const int end = c.position();
    c.insertText(QString(QChar::ObjectReplacementCharacter), revisionPiece(tag, QStringLiteral("ins"), false, f));
    c.setPosition(end);
    c.endEditBlock();
    Q_UNUSED(at);
}

// Deletes [from, to) of the body as tracked changes: text the reviewer typed as an insertion goes for good, the rest is marked deleted (and stays), and the mark of a paragraph the range
// covers is marked deleted (or taken away, for one the reviewer inserted). `start` and `end` are put where the range began and ended.
// A reference to a note, found in the text.
struct NoteRef {
    int id = 0;
    bool endnote = false;
    bool operator==(const NoteRef &o) const { return id == o.id && endnote == o.endnote; }
};

// The references to notes in [from, to) of the paragraph (each note once).
void collectNoteReferences(const QTextBlock &b, int from, int to, QVector<NoteRef> *out)
{
    for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
        const QTextFragment f = it.fragment();
        if (f.position() >= to || f.position() + int(f.length()) <= from) continue;
        const QTextCharFormat cf = f.charFormat();
        if (!cf.hasProperty(prop::Atom)) continue;
        const QByteArray bytes = storedBytes(cf, prop::Atom);
        if (!bytes.contains("footnoteReference") && !bytes.contains("endnoteReference")) continue;
        const Inline a = unpackAtom(bytes);
        const bool footnote = a.tag == QLatin1String("footnoteReference"), endnote = a.tag == QLatin1String("endnoteReference");
        bool ok = false;
        const int id = (footnote || endnote) ? a.key.toInt(&ok) : 0;
        if (ok && !out->contains(NoteRef{id, endnote})) out->push_back({id, endnote});
    }
}

// The characters of the words of some blocks (a note's), what the limit of a copy counts.
qsizetype noteCharacters(const QVector<Block> &blocks)
{
    qsizetype n = 0;
    for (const Block &b : blocks) {
        n += b.isRaw ? b.display.size() : 0;
        for (const Inline &in : b.para.content) n += in.text.size() + in.display.size();
    }
    return n;
}
QString noteKey(const NoteRef &r) { return QLatin1String(r.endnote ? "e" : "f") + QString::number(r.id); }

void trackedDeleteRange(WriteDoc &doc, QTextDocument *d, int from, int to, QTextCursor *start, QTextCursor *end, bool inNote = false);
void trackPastedAsInserted(WriteDoc &doc, QTextDocument *d, int from, int *to);

// The paragraph marks of [from, to) of a note's story marked deleted (but not those the reviewer inserted: they go with the text).
void markNoteParagraphMarks(WriteDoc &doc, QTextDocument *story, int from, int to)
{
    const QString me = doc.reviewer();
    for (QTextBlock b = story->findBlock(from); b.isValid() && b.position() <= to; b = b.next())
        if (!markFormat(b).hasProperty(prop::TrackedDeleted) && !paragraphMarkInsertedBy(b, me)) markParagraphMark(doc, b, "del");
}

// A note marked deleted as its reference was: the number that begins it, its words, and the mark of each of its paragraphs, as the other program writes it. Someone else's note goes with its
// reference, and Reject brings both back. (The reviewer's own insertions in it go for good.)
void markNoteDeleted(WriteDoc &doc, const NoteRef &ref)
{
    if (ref.endnote) {
        int from = 0, to = 0;
        if (!doc.endnoteWords(ref.id, &from, &to)) return;
        const EndnoteSpan span = endnoteSpanAt(doc.story(), to > from ? to - 1 : from);
        if (!span.valid) return;
        QTextCursor in(doc.story());
        in.setPosition(from);
        const NoteScopeGuard guard(in);
        trackedDeleteRange(doc, doc.story(), span.blockFrom, span.textTo, nullptr, nullptr, true);
        markNoteParagraphMarks(doc, doc.story(), span.blockFrom, endnoteSpanAt(doc.story(), span.blockFrom).textTo);
        return;
    }
    QTextDocument *note = doc.editableFootnote(ref.id);
    if (!note) return;
    trackedDeleteRange(doc, note, 0, note->characterCount() - 1, nullptr, nullptr, true);
    markNoteParagraphMarks(doc, note, 0, note->characterCount() - 1);
}

// The reference to a new note, and its words, marked as inserted (one change for the reviewer: Accept keeps both, Reject takes both).
void markNoteInserted(WriteDoc &doc, const NoteRef &ref)
{
    QTextDocument *story = nullptr;
    int from = 0, to = 0;
    if (ref.endnote) {
        int w0 = 0, w1 = 0;
        if (!doc.endnoteWords(ref.id, &w0, &w1)) return;
        story = doc.story();
        const EndnoteSpan span = endnoteSpanAt(story, w1 > w0 ? w1 - 1 : w0);
        if (!span.valid) return;
        from = span.blockFrom;
        to = span.textTo;
    } else {
        story = doc.editableFootnote(ref.id);
        if (!story) return;
        to = story->characterCount() - 1;
    }
    QTextCursor in(story);
    in.setPosition(from);
    const NoteScopeGuard guard(in);
    trackPastedAsInserted(doc, story, from, &to);
}

// The reference to a new note (and the mark typed after it): inserted, inside the reviewer's own insertion when it is put in one.
void trackNoteReferenceInserted(WriteDoc &doc, int from, int *to)
{
    QTextDocument *d = doc.story();
    if (!insideOwnInsertion(doc, d->findBlock(from), from)) {
        trackPastedAsInserted(doc, d, from, to);
        return;
    }
    QTextCursor t(d);
    const int author = doc.reviewerIndex(doc.reviewer());
    t.setPosition(from);
    t.setPosition(*to, QTextCursor::KeepAnchor);
    t.setCharFormat(withRevisionLook(t.charFormat(), false, 1, author));
}

void trackedDeleteRange(WriteDoc &doc, QTextDocument *d, int from, int to, QTextCursor *start, QTextCursor *end, bool inNote)
{
    // (The words of an endnote the caret is in are past the text's end, and are changed where they stand; those of the other notes are not touched.)
    const EndnoteSpan span = endnoteSpanAt(d, from);
    if (span.valid && span.editable) {
        inNote = true;
        to = std::min(to, span.textTo);
    }
    if (!inNote) to = std::min(to, editableEnd(d));
    if (from >= to) return;
    QTextCursor edit(d);
    QTextCursor head(d), tail(d);
    head.setPosition(from);
    head.setKeepPositionOnInsert(true);
    tail.setPosition(to);
    edit.beginEditBlock();
    const QString me = doc.reviewer();
    QVector<NoteRef> noteRefs;   // (the notes whose reference is marked deleted: their words go with it)
    // From the last paragraph to the first, so that the places of the rest stay.
    for (QTextBlock b = d->findBlock(std::max(0, to - 1)); b.isValid() && b.position() + b.length() > from; b = b.previous()) {
        if (isLocked(b) || (b.blockFormat().hasProperty(prop::EndnoteBlock) && !inNote)) {
            if (!b.previous().isValid()) break;
            continue;
        }
        const int number = b.blockNumber();
        const int blockEnd = b.position() + b.length() - 1;
        const int a = std::max(from, b.position()), z = std::min(to, blockEnd);
        // (The mark of a paragraph that a cell, a frame, or the endnotes part it from the next is no mark to delete: nothing joins there.)
        const bool coversMark = from <= blockEnd && to > blockEnd && b.next().isValid() && canJoinBlocks(b, b.next()) && frameKeyOf(b) == frameKeyOf(b.next()) && !b.next().blockFormat().hasProperty(prop::EndnoteBlock);
        const DeletionPlan plan = a < z ? planDeletion(b, a, z, me) : DeletionPlan();
        // The runs, last first.
        struct Run { int from, to; bool remove; };
        QVector<Run> runs;
        for (const auto &r : plan.remove) runs.push_back({r.first, r.second, true});
        for (const auto &r : plan.mark) runs.push_back({r.first, r.second, false});
        std::sort(runs.begin(), runs.end(), [](const Run &x, const Run &y) { return x.from > y.from; });
        if (coversMark) {
            if (paragraphMarkInsertedBy(b, me)) {
                // (A paragraph the reviewer made is joined for good, after what is in it is dealt with.)
                for (const Run &r : std::as_const(runs)) {
                    if (r.remove) removeOwnInsertion(d, r.from, r.to);
                    else markDeleted(doc, d, r.from, r.to);
                }
                removeParagraphMark(doc, d, number);
                continue;
            }
        }
        if (d == doc.story() && !inNote)
            for (const Run &r : std::as_const(runs))
                if (!r.remove) collectNoteReferences(b, r.from, r.to, &noteRefs);
        for (const Run &r : std::as_const(runs)) {
            if (r.remove) removeOwnInsertion(d, r.from, r.to);
            else markDeleted(doc, d, r.from, r.to);
        }
        if (coversMark && !markFormat(d->findBlockByNumber(number)).hasProperty(prop::TrackedDeleted)) markParagraphMark(doc, d->findBlockByNumber(number), "del");
        if (!b.previous().isValid()) break;
    }
    {
        const WriteDoc::NoteChangeBatch batch(doc);   // (the pages are told once for all the notes)
        for (const NoteRef &ref : std::as_const(noteRefs)) markNoteDeleted(doc, ref);
    }
    edit.endEditBlock();
    if (start) *start = head;
    if (end) *end = tail;
}

// Text put in as a whole (a paste, a copy dropped) with Track Changes on: it is an insertion, and the paragraph marks it brought are inserted marks. `to` is where the text ends, moved on by
// the pieces that are put round it.
void trackPastedAsInserted(WriteDoc &doc, QTextDocument *d, int from, int *to)
{
    if (*to <= from) return;
    QTextCursor t(d);
    const int author = doc.reviewerIndex(doc.reviewer());
    const int lastNumber = d->findBlock(*to).blockNumber();   // (its mark is the target's: the paste ended in it)
    for (QTextBlock b = d->findBlock(std::max(0, *to - 1)); b.isValid() && b.position() + b.length() > from; b = b.previous()) {
        if (isLocked(b)) {
            if (!b.previous().isValid()) break;
            continue;
        }
        const int blockEnd = b.position() + b.length() - 1;
        const int a = std::max(from, b.position()), z = std::min(*to, blockEnd);
        const int number = b.blockNumber();
        if (a < z) {
            // The look of what is inserted (what is deleted already stays so), then the two pieces.
            struct Edit { int from, to; QTextCharFormat format; };
            QVector<Edit> edits;
            QTextCharFormat like;
            for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
                const QTextFragment f = it.fragment();
                const int fs = std::max(f.position(), a), fe = std::min(f.position() + int(f.length()), z);
                if (fs >= fe) continue;
                if (!like.isValid()) like = f.charFormat();
                const QTextCharFormat cf = f.charFormat();
                if (cf.hasProperty(prop::TrackedDeleted) || (cf.hasProperty(prop::Atom) && isInvisibleAtom(cf))) continue;
                edits.push_back({fs, fe, withRevisionLook(cf, false, 1, author)});
            }
            for (const Edit &e : std::as_const(edits)) {
                t.setPosition(e.from);
                t.setPosition(e.to, QTextCursor::KeepAnchor);
                t.setCharFormat(e.format);
            }
            const QByteArray tag = revisionStartTag(doc, QStringLiteral("ins"));
            t.setPosition(z);
            t.insertText(QString(QChar::ObjectReplacementCharacter), revisionPiece(tag, QStringLiteral("ins"), false, like));
            t.setPosition(a);
            t.insertText(QString(QChar::ObjectReplacementCharacter), revisionPiece(tag, QStringLiteral("ins"), true, like));
            *to += 2;
        }
        // A paragraph mark inside the pasted text is one the paste made.
        if (number < lastNumber) markParagraphMark(doc, d->findBlockByNumber(number), "ins");
        if (!b.previous().isValid()) break;
    }
}

// Past the end of a deletion the caret is at the end of (the deleted text is not something to type in).
void pastDeletionEnd(QTextCursor &c)
{
    QTextDocument *d = c.document();
    for (int guard = 0; guard < 8; ++guard) {
        const QTextBlock b = c.block();
        if (c.position() >= b.position() + b.length() - 1) break;
        const QTextCharFormat cf = charAt(d, c.position());
        if (!cf.hasProperty(prop::Atom)) break;
        const Inline a = unpackAtom(storedBytes(cf, prop::Atom));
        if (a.kind == Inline::ParaAtom && a.role == Inline::Close && (a.tag == QLatin1String("del") || a.tag == QLatin1String("moveFrom"))) c.setPosition(c.position() + 1);
        else break;
    }
}

// A selection deleted.
void trackedRemoveSelection(WriteDoc &doc, QTextCursor &c)
{
    QTextCursor start(c.document()), end(c.document());
    trackedDeleteRange(doc, c.document(), c.selectionStart(), c.selectionEnd(), &start, &end);
    c.setPosition(end.position());
    pastDeletionEnd(c);
}

// Backspace and Delete: the character (or word) before or after the caret, or the paragraph mark at the start or end of a paragraph.
void trackedDeleteOne(WriteDoc &doc, QTextCursor &c, bool back, bool byWord)
{
    QTextDocument *d = c.document();
    if (c.hasSelection()) {
        trackedRemoveSelection(doc, c);
        return;
    }
    settleBesideDeletions(c);
    const int here = c.position();
    int from = here, to = here;
    if (back) {
        const int at = visibleBefore(d, here);
        if (at >= 0) {
            from = at;
            if (byWord && !c.atBlockStart()) {
                QTextCursor w = c;
                w.movePosition(QTextCursor::PreviousWord, QTextCursor::KeepAnchor);
                from = w.selectionStart();
            }
        } else {
            // At the start of a paragraph: the mark of the one before it that shows.
            QTextBlock prev = c.block().previous();
            while (prev.isValid() && isHiddenDeleted(prev)) prev = prev.previous();
            if (!prev.isValid() || isLocked(prev) || isLocked(c.block())) return;
            from = prev.position() + prev.length() - 1;
        }
        to = here;
        if (at < 0) to = from + 1;
    } else {
        const int at = visibleAfter(d, here);
        if (at >= 0) {
            from = at;
            to = at + 1;
            if (byWord && !c.atBlockEnd()) {
                QTextCursor w = c;
                w.movePosition(QTextCursor::NextWord, QTextCursor::KeepAnchor);
                to = w.selectionEnd();
                from = here;
            }
        } else {
            QTextBlock next = c.block().next();
            while (next.isValid() && isHiddenDeleted(next)) next = next.next();
            if (!next.isValid() || isLocked(next) || isLocked(c.block())) return;
            from = c.block().position() + c.block().length() - 1;
            to = from + 1;
        }
    }
    if (from >= to) return;
    if (!contentControlsAllow(doc, d, from, to, false)) return;
    QTextCursor start(d), end(d);
    trackedDeleteRange(doc, d, from, to, &start, &end);
    if (back) {
        c.setPosition(start.position());
    } else {
        c.setPosition(end.position());
        pastDeletionEnd(c);
    }
}

} // namespace

void trackRangeDeleted(WriteDoc &doc, QTextDocument *story, int from, int to) { trackedDeleteRange(doc, story, from, to, nullptr, nullptr); }
void trackRangeInserted(WriteDoc &doc, QTextDocument *story, int from, int *to) { trackPastedAsInserted(doc, story, from, to); }

bool untrackedEditActive() { return untrackedDepth() != 0; }
UntrackedEdit::UntrackedEdit() { ++untrackedDepth(); }
UntrackedEdit::~UntrackedEdit() { --untrackedDepth(); }
bool isTrackedStory(const QTextDocument *story) { return story && story == trackedStory(); }
TrackedStory::TrackedStory(const QTextDocument *story) : m_before(trackedStory()) { trackedStory() = story; }
TrackedStory::~TrackedStory() { trackedStory() = m_before; }

struct EditScope::Impl {
    Impl(WriteDoc &doc, QTextDocument *story) : numbers(doc, story) {}
    NumberGuard numbers;
};
EditScope::EditScope(WriteDoc &doc, QTextDocument *story) : m_impl(std::make_unique<Impl>(doc, story)) {}
EditScope::~EditScope() = default;

void insertText(WriteDoc &doc, QTextCursor &c, const QString &typed)
{
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    const UntrackedNote untrackedNote(doc, c);
    // (A header or footer has no page or column breaks: they are not typed into one.)
    QString text = typed;
    if ((doc.isSideStory(c.document()) || inEndnoteWords(c)) && (text.contains(flow::kPageBreak) || text.contains(flow::kColumnBreak))) text.remove(flow::kPageBreak).remove(flow::kColumnBreak);
    if (text.isEmpty()) return;
    if (isLocked(c.block()) && !c.hasSelection()) return;
    // A content control keeps what its lock says; what is typed over a placeholder takes its place, in one step with the typing.
    std::optional<WriteDoc::StepGroup> controlStep;
    if (c.document() == doc.story()) {
        if (!contentControlsAllow(doc, c.document(), c.selectionStart(), c.selectionEnd(), true)) return;
        if (typingReplacesPlaceholder(doc, c)) {
            controlStep.emplace(doc);
            prepareTypingInControl(doc, c);
        }
    }
    // (Typing a character changes no number; a selection replaced, or a paragraph made by the text, may.)
    std::optional<NumberGuard> numbers;
    if (c.hasSelection() || text.contains(QLatin1Char('\n')) || text.contains(QLatin1Char('\r')) || text.contains(QChar::ParagraphSeparator)) numbers.emplace(doc, c.document());
    if (tracking(doc, c)) {
        // Typed as an insertion; a paragraph break in the text is an Enter.
        c.beginEditBlock();
        if (c.hasSelection()) trackedRemoveSelection(doc, c);
        QString pending;
        QChar last;
        for (const QChar ch : text) {
            const bool isBreak = ch == QLatin1Char('\n') || ch == QLatin1Char('\r') || ch == QChar::ParagraphSeparator;
            if (isBreak && last == QLatin1Char('\r') && ch == QLatin1Char('\n')) {
                last = ch;
                continue;
            }
            last = ch;
            if (!isBreak) {
                pending += ch;
                continue;
            }
            if (!pending.isEmpty()) trackedType(doc, c, pending);
            pending.clear();
            insertParagraph(doc, c);
        }
        if (!pending.isEmpty()) trackedType(doc, c, pending);
        c.endEditBlock();
        return;
    }
    settleBesideDeletions(c);
    QTextCharFormat f = typingFormatIn(doc, c);
    if (c.hasSelection()) {
        c.beginEditBlock();
        removeSelection(doc, c);
        settleBesideDeletions(c);
        f = typingFormatIn(doc, c);
        c.insertText(text, f);
        c.endEditBlock();
    } else if (doc.endnoteHasCopies(c.block())) {
        // (In an edit block: the others' copies set again after it join its undo step, and Qt joins a step only to one that is a block. Typing elsewhere is left to merge with the characters before it.)
        c.beginEditBlock();
        c.insertText(text, f);
        c.endEditBlock();
    } else {
        c.insertText(text, f);
    }
}

// The style of a paragraph: its own, or, for a paragraph of an endnote the pages set (which keeps its style apart from the document's), the note's.
static QString styleOf(const QTextBlockFormat &bf)
{
    return bf.hasProperty(prop::EndnoteBlock) ? bf.stringProperty(prop::EndnoteStyle) : bf.stringProperty(tp::StyleName);
}

static void removeFromList(WriteDoc &doc, QTextBlock block)
{
    if (QTextList *l = block.textList()) l->remove(block);
    QTextBlockFormat nf = block.blockFormat();
    const QString style = styleOf(nf);
    const QTextBlockFormat base = doc.styleBlockFormat(style);
    nf.clearProperty(prop::NumId);
    nf.clearProperty(prop::NumLevel);
    nf.clearProperty(tp::BulletChar);
    nf.setLeftMargin(base.leftMargin());
    nf.setTextIndent(base.textIndent());
    nf.setObjectIndex(-1);
    QTextCursor(block).setBlockFormat(nf);
}

// Cuts the paragraph at the cursor in two, as Enter does: the first half keeps what comes before the paragraph (the XML kept before it, its
// attributes in the file), the second has the paragraph mark's own (a section that ends here, the XML after it), and what is open where it is
// cut (a hyperlink, a content control, a tracked change) is closed in the first and opened again in the second. The cursor is at the start of
// the second. Returns the first half.
static QTextBlock splitParagraph(QTextCursor &c)
{
    settleAtEdges(c);
    const QVector<Wrapper> wrappers = wrappersOpenAt(c.block(), c.position());
    // (Beside a piece kept as XML, a footnote's mark for one, the new paragraph has the look of the words, as what is typed there has: not the piece's.)
    if (isAtom(c.charFormat())) c.insertBlock(c.blockFormat(), typingFormat(c));
    else c.insertBlock();
    QTextBlock first = c.block().previous(), second = c.block();
    QTextBlockFormat a = first.blockFormat(), b = second.blockFormat();
    clearTail(&a);
    clearHead(&b);
    setBlockFormatKeepingList(first, a);
    setBlockFormatKeepingList(second, b);
    rewrap(wrappers, first, second);
    c.setPosition(second.position() + int(wrappers.size()));
    return first;
}

void insertParagraph(WriteDoc &doc, QTextCursor &c)
{
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    const UntrackedNote untrackedNote(doc, c);
    NumberGuard numbers(doc, c.document());
    if (caretInKnownControl(doc, c) || !contentControlsAllow(doc, c.document(), c.selectionStart(), c.selectionEnd(), true)) return;   // (a content control's two ends stay in one paragraph)
    c.beginEditBlock();
    if (c.hasSelection()) removeSelection(doc, c);
    QTextBlock cur = c.block();
    if (isLocked(cur)) {
        // After the element kept as XML: a paragraph of the default style.
        c.movePosition(QTextCursor::EndOfBlock);
        const QString style = doc.defaultParagraphStyle();
        QTextBlockFormat nf = doc.styleBlockFormat(style);
        copyPlace(cur.blockFormat(), &nf);   // (in the cell, or the frame, the element is in)
        c.insertBlock(nf, doc.styleCharFormat(style));
        c.endEditBlock();
        return;
    }
    // Enter on an empty list item ends the list.
    if (cur.blockFormat().hasProperty(prop::NumId) && cur.length() <= 1) {
        removeFromList(doc, cur);
        c.endEditBlock();
        return;
    }
    settleAtEdges(c);
    const bool atEnd = c.atBlockEnd();
    const QString style = styleOf(cur.blockFormat());
    const QTextBlock firstHalf = splitParagraph(c);
    // (A paragraph mark made as a tracked change is an inserted mark: the first half ends in it.)
    if (tracking(doc, c)) markParagraphMark(doc, firstHalf, "ins");
    // At the end of a paragraph, the next one is in the style the style says follows it (a heading is followed by body text); it is a paragraph of
    // that style, with the paragraph mark's own (a section that ends here...) that the end of the paragraph had.
    if (atEnd) {
        const Style *s = doc.styleSheet().find(style);
        if (s && !s->next.isEmpty() && s->next != style && doc.ensureStyle(s->next)) {
            QTextBlock b = c.block();
            const QTextBlockFormat tailOwner = b.blockFormat();
            QTextBlockFormat nf = doc.styleBlockFormat(s->next);
            copyTail(tailOwner, &nf);
            copyPlace(tailOwner, &nf);   // (the paragraph after it is in its cell, or its frame)
            if (nf.hasProperty(prop::EndnoteBlock)) {
                nf.setProperty(prop::EndnoteStyle, s->next);   // (a paragraph of a note says its style so, and has no style name)
                nf.clearProperty(tp::StyleName);
                nf.clearProperty(prop::Outline);
            }
            setBlockFormatInList(b, nf, nullptr);
            setMarkFormat(b, doc.styleCharFormat(s->next));
            c.setCharFormat(doc.styleCharFormat(s->next));
        }
    }
    c.endEditBlock();
}

void insertPageBreak(WriteDoc &doc, QTextCursor &c)
{
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c) || doc.isSideStory(c.document()) || inEndnoteWords(c)) return;   // (a header, a footer, or a note has no pages to break)
    NumberGuard numbers(doc, c.document());
    if (isLocked(c.block())) return;
    c.beginEditBlock();
    if (c.hasSelection()) removeSelection(doc, c);
    settleBesideDeletions(c);
    // The break is a character of the paragraph (the page ends after the line that has it); what follows it goes on in a paragraph of its own,
    // as the program a person may be used to does it, so that the cursor is at the top of the next page.
    if (tracking(doc, c)) {
        // (A break made with Track Changes on is an insertion, and so is the paragraph mark it brings.)
        trackedType(doc, c, QString(flow::kPageBreak));
        markParagraphMark(doc, splitParagraph(c), "ins");
        c.endEditBlock();
        return;
    }
    c.insertText(QString(flow::kPageBreak), typingFormat(c));
    splitParagraph(c);
    c.endEditBlock();
}

void insertSectionBreak(WriteDoc &doc, QTextCursor &c, const QString &type)
{
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c) || doc.isSideStory(c.document()) || inEndnoteWords(c)) return;   // (nor sections)
    NumberGuard numbers(doc, c.document());
    if (isLocked(c.block()) || inTable(c.block())) return;   // (a section ends in a paragraph that is not in a table's cell)
    c.beginEditBlock();
    if (c.hasSelection()) removeSelection(doc, c);
    // The paragraph the cursor is in ends the section; the cursor goes to a new paragraph in the section that follows.
    const QTextBlock first = splitParagraph(c);
    doc.insertSectionBreak(first, type);
    c.endEditBlock();
}

// A selection that goes over endnotes set in the middle of the text (at the end of a section) takes the text on either side of them and not them: the paragraphs before and after them are
// never joined.
static bool removeSelectionAcrossEndnotes(WriteDoc &doc, QTextCursor &c)
{
    if (!c.hasSelection() || inEndnoteWords(c)) return false;   // (a selection in the words of one note is the note's: it is held in them)
    QTextDocument *d = c.document();
    const int from = c.selectionStart(), to = c.selectionEnd();
    const QTextBlock a = d->findBlock(from), b = d->findBlock(to);
    if (a == b) return false;
    struct Stretch {
        int first, last;
    };
    QVector<Stretch> stretches;
    bool notes = false, inNotes = true;
    for (QTextBlock blk = a; blk.isValid(); blk = blk.next()) {
        if (noteBlock(blk)) {
            notes = inNotes = true;
        } else {
            if (inNotes || stretches.isEmpty()) stretches.push_back({blk.position(), blk.position()});
            else stretches.last().last = blk.position();
            inNotes = false;
        }
        if (blk == b) break;
    }
    if (!notes) return false;
    c.beginEditBlock();
    for (int i = int(stretches.size()) - 1; i >= 0; --i) {
        const QTextBlock last = d->findBlock(stretches[i].last);
        const int start = std::max(from, stretches[i].first), end = std::min(to, last.position() + last.length() - 1);
        if (end <= start) continue;
        QTextCursor part(d);
        part.setPosition(start);
        part.setPosition(end, QTextCursor::KeepAnchor);
        removeSelection(doc, part);
    }
    c.setPosition(std::min(from, d->characterCount() - 1));
    c.endEditBlock();
    return true;
}

// A selection that holds the paragraphs of a frame and of the text round it (or of two frames) is cut a stretch at a time, each stretch being the paragraphs of one place: what is
// selected of the text is cut from the text, and what is selected of the frame from the frame, and neither is joined to the other. True when it did that.
static bool removeSelectionAcrossFrames(WriteDoc &doc, QTextCursor &c)
{
    if (!c.hasSelection() || doc.flow().frames.isEmpty()) return false;
    QTextDocument *d = c.document();
    const int from = c.selectionStart(), to = c.selectionEnd();
    const QTextBlock a = d->findBlock(from), b = d->findBlock(to);
    if (a == b) return false;
    struct Stretch {
        int first, last;
    };
    QVector<Stretch> stretches;
    int key = -1;
    for (QTextBlock blk = a; blk.isValid(); blk = blk.next()) {
        const int k = frameKeyOf(blk);
        if (k != key || stretches.isEmpty()) stretches.push_back({blk.position(), blk.position()});
        else stretches.last().last = blk.position();
        key = k;
        if (blk == b) break;
    }
    if (stretches.size() <= 1) return false;   // (in one place: the paragraphs are joined as anywhere)
    c.beginEditBlock();
    for (int i = int(stretches.size()) - 1; i >= 0; --i) {
        const QTextBlock last = d->findBlock(stretches[i].last);
        const int start = std::max(from, stretches[i].first), end = std::min(to, last.position() + last.length() - 1);
        if (end <= start) continue;
        QTextCursor part(d);
        part.setPosition(start);
        part.setPosition(end, QTextCursor::KeepAnchor);
        removeSelection(doc, part);
    }
    c.setPosition(std::min(from, d->characterCount() - 1));
    c.endEditBlock();
    return true;
}

void removeSelection(WriteDoc &doc, QTextCursor &c)
{
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    const UntrackedNote untrackedNote(doc, c);
    NumberGuard numbers(doc, c.document());
    if (!c.hasSelection()) return;
    if (!contentControlsAllow(doc, c.document(), c.selectionStart(), c.selectionEnd(), false)) return;
    const AdvanceGuard advance(c);
    {
        // A selection that begins or ends in a paragraph that shows nothing (a tracked change deleted it) begins or ends where the paragraphs that show do:
        // what is left is never put in the deleted paragraph, with its deleted mark.
        QTextDocument *doc2 = c.document();
        int from = c.selectionStart(), to = c.selectionEnd();
        QTextBlock first = doc2->findBlock(from), last = doc2->findBlock(to);
        if (first != last && (isHiddenDeleted(first) || isHiddenDeleted(last))) {
            while (first.isValid() && first.position() <= to && isHiddenDeleted(first)) first = first.next();
            while (last.isValid() && last.position() >= from && isHiddenDeleted(last)) last = last.previous();
            if (first.isValid() && first.position() > from) from = first.position();
            if (last.isValid() && last.position() + last.length() - 1 < to) to = last.position() + last.length() - 1;
            if (from >= to) {
                c.setPosition(std::min(from, to));
                return;
            }
            c.setPosition(from);
            c.setPosition(to, QTextCursor::KeepAnchor);
        }
    }
    if (tracking(doc, c)) {
        // (Deleted as a tracked change, in a table, a frame, or round endnotes too: the text stays, marked, and no paragraph is joined to one that is in another place.)
        trackedRemoveSelection(doc, c);
        return;
    }
    if (removeSelectionAcrossEndnotes(doc, c)) return;   // (the text round the endnotes of a section is cut from them, and never joined)
    if (removeSelectionAcrossFrames(doc, c)) return;   // (a frame's text is cut from the frame, and the text round it from the text: never joined)
    if (removeSelectionAcrossCells(doc, c)) return;   // (cells are emptied, and tables the selection holds go: paragraphs of different cells are never joined)
    QTextDocument *d = c.document();
    c.beginEditBlock();
    const int from = c.selectionStart(), to = c.selectionEnd();
    QTextBlock a = d->findBlock(from), b = d->findBlock(to);
    if (a == b) {
        if (isLocked(a)) {
            // The element kept as XML goes, with its paragraph.
            if (a.previous().isValid()) {
                QTextCursor t(d);
                t.setPosition(a.position() - 1);
                t.setPosition(a.position() + a.length() - 1, QTextCursor::KeepAnchor);
                t.removeSelectedText();
                QTextBlock m = d->findBlock(std::max(0, a.position() - 1));
                c.setPosition(std::min(m.position() + m.length() - 1, d->characterCount() - 1));
            } else {
                c.removeSelectedText();
                QTextBlockFormat nf = a.blockFormat();
                nf.clearProperty(prop::RawBlock);
                setBlockFormatKeepingList(a, nf);
            }
        } else {
            c.removeSelectedText();
        }
        c.endEditBlock();
        return;
    }
    const QTextBlockFormat aFormat = a.blockFormat(), bFormat = b.blockFormat();
    const QTextCharFormat bMark = markFormat(b);
    const bool aLocked = isLocked(a);
    // The XML kept between the two paragraphs' text stays: it ends up after the paragraph they become, in its order (a content control's end
    // that was before the last paragraph is before what comes after the result, and so still ends it).
    QVector<Block> between;
    auto carry = [&](const QTextBlockFormat &f, int key) {
        if (f.hasProperty(key)) between += unpackBlocks(storedBytes(f, key));
    };
    carry(aFormat, prop::RawAfter);
    for (QTextBlock m = a.next(); m.isValid() && m != b; m = m.next()) {
        const QTextBlockFormat mf = m.blockFormat();
        carry(mf, prop::RawBefore);
        carry(mf, prop::RawAfter);
    }
    carry(bFormat, prop::RawBefore);
    c.removeSelectedText();
    QTextBlock m = d->findBlock(from);
    QTextBlockFormat nf = m.blockFormat();
    clearTail(&nf);
    for (int key : {int(flow::fp::SectionBreakAfter), int(prop::SectionData)})
        if (bFormat.hasProperty(key)) nf.setProperty(key, bFormat.property(key));
    QVector<Block> rawAfter = between;
    rawAfter += unpackBlocks(storedBytes(bFormat, prop::RawAfter));
    if (aLocked) {
        // What is left of the last paragraph takes the place of the one that was kept as XML, with the XML that was before that one, and what was
        // between them before it.
        const QByteArray before = storedBytes(aFormat, prop::RawBefore);
        const int list = nf.objectIndex();
        nf = bFormat;
        nf.setObjectIndex(list);
        clearHead(&nf);
        if (aFormat.hasProperty(prop::LastSection)) nf.setProperty(prop::LastSection, aFormat.property(prop::LastSection));
        clearTail(&nf);
        for (int key : {int(flow::fp::SectionBreakAfter), int(prop::SectionData)})
            if (bFormat.hasProperty(key)) nf.setProperty(key, bFormat.property(key));
        QVector<Block> head = unpackBlocks(before);
        head += between;
        rawAfter = unpackBlocks(storedBytes(bFormat, prop::RawAfter));
        if (!head.isEmpty()) setStored(nf, prop::RawBefore, packBlocks(head));
        QTextCursor(m).setBlockCharFormat(bMark);
        if (!m.previous().isValid()) setStored(nf, prop::MarkFormat, packFormat(bMark));
    }
    if (!rawAfter.isEmpty()) setStored(nf, prop::RawAfter, packBlocks(rawAfter));
    QTextCursor(m).setBlockFormat(nf);
    c.setPosition(from);
    c.endEditBlock();
}

// Joins `visible` and `b`, the paragraph after it that shows, across the paragraphs between them that a tracked change deleted and the lines hide: those stay,
// after the joined paragraph, as paragraphs of their own, so that no paragraph that has text is given their deleted mark. The cursor is where they joined.
static void joinAcrossDeleted(WriteDoc &doc, QTextCursor &c, const QTextBlock &visible, const QTextBlock &b)
{
    QTextDocument *d = c.document();
    const QTextBlock lastHidden = b.previous();
    const int cut = visible.position() + visible.length() - 1;
    QTextCursor t(d);
    t.setPosition(cut);
    t.setPosition(lastHidden.position() + lastHidden.length() - 1, QTextCursor::KeepAnchor);
    const QTextDocumentFragment hidden = t.selection();
    c.beginEditBlock();
    t.removeSelectedText();
    QTextCursor join(d);
    join.setPosition(cut);
    join.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);   // (the paragraph break between the two, now side by side)
    removeSelection(doc, join);
    const QTextBlock joined = d->findBlock(cut);
    QTextCursor at(d);
    at.setPosition(joined.position() + joined.length() - 1);
    at.insertFragment(hidden);
    c.setPosition(cut);
    c.endEditBlock();
}

void deleteBack(WriteDoc &doc, QTextCursor &c, bool byWord)
{
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    const UntrackedNote untrackedNote(doc, c);
    NumberGuard numbers(doc, c.document());
    const AdvanceGuard advance(c);
    if (c.hasSelection()) {
        removeSelection(doc, c);
        return;
    }
    if (c.position() <= noteStartOf(c)) return;   // (just after a note's number: nothing is behind the caret that is the text's)
    QTextDocument *d = c.document();
    HeldEdit held(d);
    if (isLocked(c.block())) return;
    if (tracking(doc, c)) {
        trackedDeleteOne(doc, c, true, byWord);
        return;
    }
    settleBesideDeletions(c);
    if (byWord && !c.atBlockStart()) {
        c.movePosition(QTextCursor::PreviousWord, QTextCursor::KeepAnchor);
        removeSelection(doc, c);
        return;
    }
    const int at = visibleBefore(d, c.position());
    if (at >= 0 && !contentControlsAllow(doc, d, at, at + 1, false)) return;
    if (at >= 0) {
        // (In an edit block: what the edit does to the notes after it joins its undo step, and Qt joins a step only to one that is a block.)
        if (at + 1 == c.position()) {
            c.beginEditBlock();
            c.deletePreviousChar();
            c.endEditBlock();
            return;
        }
        // The pieces kept as XML between the cursor and the letter stay: the letter goes alone.
        QTextCursor t(d);
        t.setPosition(at + 1);
        t.beginEditBlock();
        t.deletePreviousChar();
        t.endEditBlock();
        return;
    }
    // At the start of a paragraph.
    QTextBlock b = c.block();
    if (b.blockFormat().hasProperty(prop::NumId)) {
        c.beginEditBlock();
        removeFromList(doc, b);
        c.endEditBlock();
        return;
    }
    QTextBlock prev = b.previous();
    while (prev.isValid() && isHiddenDeleted(prev)) prev = prev.previous();
    // After the endnotes set at the end of a section: the break ends, as it does where there are none; the notes are taken out and set again when the paragraphs are joined.
    if (prev.isValid() && noteBlock(prev) && doc.hasSectionEndEndnotes()) {
        QTextBlock real = prev;
        while (noteBlock(real)) real = real.previous();
        if (!real.isValid() || isLocked(real) || !canJoinBlocks(real, b) || !sameFrame(real, b)) return;
        held.begin();
        doc.stripEndnoteTails();
        b = c.block();
        prev = b.previous();
    }
    if (!prev.isValid() || isLocked(prev) || !canJoinBlocks(prev, b) || !sameFrame(prev, b)) return;
    if (inEndnoteWords(c) && prev.blockFormat().intProperty(prop::EndnoteNote) != b.blockFormat().intProperty(prop::EndnoteNote)) return;   // (a note's paragraphs are joined to its own and no other)
    if (prev.next() != b) {
        joinAcrossDeleted(doc, c, prev, b);
        return;
    }
    EdgeJoin edge;
    if (!beginJoinAtEdge(doc, prev, true, &edge)) return;   // (a control round paragraphs is not left with none)
    QTextCursor t(d);
    t.setPosition(b.position());
    t.movePosition(QTextCursor::PreviousCharacter, QTextCursor::KeepAnchor);
    c.beginEditBlock();
    c.setPosition(t.selectionStart());
    c.setPosition(t.selectionEnd(), QTextCursor::KeepAnchor);
    removeSelection(doc, c);
    endJoinAtEdge(edge);
    c.endEditBlock();
}

void deleteForward(WriteDoc &doc, QTextCursor &c, bool byWord)
{
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    const UntrackedNote untrackedNote(doc, c);
    NumberGuard numbers(doc, c.document());
    const AdvanceGuard advance(c);
    if (c.hasSelection()) {
        removeSelection(doc, c);
        return;
    }
    QTextDocument *d = c.document();
    HeldEdit held(d);
    if (isLocked(c.block())) return;
    if (tracking(doc, c)) {
        trackedDeleteOne(doc, c, false, byWord);
        return;
    }
    settleBesideDeletions(c);
    if (byWord && !c.atBlockEnd()) {
        c.movePosition(QTextCursor::NextWord, QTextCursor::KeepAnchor);
        removeSelection(doc, c);
        return;
    }
    const int at = visibleAfter(d, c.position());
    if (at >= 0 && !contentControlsAllow(doc, d, at, at + 1, false)) return;
    if (at >= 0) {
        if (at == c.position()) {
            c.beginEditBlock();
            c.deleteChar();
            c.endEditBlock();
            return;
        }
        QTextCursor t(d);
        t.setPosition(at);
        t.beginEditBlock();
        t.deleteChar();
        t.endEditBlock();
        return;
    }
    QTextBlock next = c.block().next();
    while (next.isValid() && isHiddenDeleted(next)) next = next.next();
    // Before the endnotes set at the end of a section, with a paragraph after them: the break ends, as it does where there are none (as Backspace does at the start of that paragraph).
    if (next.isValid() && noteBlock(next) && doc.hasSectionEndEndnotes()) {
        QTextBlock real = next;
        while (noteBlock(real)) real = real.next();
        if (!real.isValid() || isLocked(real) || !canJoinBlocks(c.block(), real) || !sameFrame(c.block(), real)) return;
        held.begin();
        doc.stripEndnoteTails();
        next = c.block().next();
    }
    if (!next.isValid() || isLocked(next) || !canJoinBlocks(c.block(), next) || !sameFrame(c.block(), next)) return;
    if (inEndnoteWords(c) && next.blockFormat().intProperty(prop::EndnoteNote) != c.block().blockFormat().intProperty(prop::EndnoteNote)) return;
    if (c.block().next() != next) {
        joinAcrossDeleted(doc, c, c.block(), next);
        return;
    }
    EdgeJoin edge;
    if (!beginJoinAtEdge(doc, c.block(), false, &edge)) return;
    c.beginEditBlock();
    c.movePosition(QTextCursor::EndOfBlock);
    c.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
    removeSelection(doc, c);
    endJoinAtEdge(edge);
    c.endEditBlock();
}

void insertTab(WriteDoc &doc, QTextCursor &c, bool back)
{
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    const QTextBlock b = c.block();
    if (!c.hasSelection() && b.blockFormat().hasProperty(prop::NumId) && (c.atBlockStart() || back)) {
        changeIndent(doc, c, back ? -36 : 36);
        return;
    }
    if (tabThroughCells(doc, c, back)) return;
    if (back) return;
    insertText(doc, c, QStringLiteral("\t"));
}

// ---- the clipboard

QTextDocumentFragment selectionFragment(const QTextCursor &whole)
{
    QTextCursor c(whole);
    const NoteScopeGuard scopeGuard(c);
    if (!intoBody(c) || !c.hasSelection()) return QTextDocumentFragment();
    QTextDocumentFragment fragment(c);
    if (inEndnoteWords(c) || !touchesEndnotes(c.document(), c.selectionStart(), c.selectionEnd())) return fragment;
    // (Endnotes set in the middle of the text, at the end of a section, are not copied: their paragraphs are left out of a copy of what is round them.)
    QTextDocument copy;
    QTextCursor into(&copy);
    into.insertFragment(fragment);
    for (QTextBlock b = copy.lastBlock(); b.isValid();) {
        const QTextBlock before = b.previous();
        if (noteBlock(b)) {
            QTextCursor gone(&copy);
            if (before.isValid()) {
                gone.setPosition(before.position() + before.length() - 1);
                gone.setPosition(b.position() + b.length() - 1, QTextCursor::KeepAnchor);
            } else {
                gone.setPosition(b.position());
                gone.setPosition(b.position() + b.length(), QTextCursor::KeepAnchor);
            }
            gone.removeSelectedText();
        }
        b = before;
    }
    return QTextDocumentFragment(&copy);
}

QString plainTextOf(const QTextDocumentFragment &f, const FieldContext *shown)
{
    QString t = f.toPlainText();
    if (shown && t.contains(QChar::ObjectReplacementCharacter)) {
        // What each stand-in character shows, in the order they come.
        QTextDocument copy;
        QTextCursor(&copy).insertFragment(f);
        QStringList results;
        for (QTextBlock b = copy.begin(); b.isValid(); b = b.next())
            for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
                const QTextFragment part = it.fragment();
                const QString code = part.charFormat().stringProperty(tp::Field);
                for (const QChar ch : part.text())
                    if (ch == QChar::ObjectReplacementCharacter) results << (code.isEmpty() ? QString() : shown->resolve(code));
            }
        QString out;
        int next = 0;
        for (const QChar ch : std::as_const(t)) {
            if (ch != QChar::ObjectReplacementCharacter) out += ch;
            else if (next < results.size()) out += results[next++];
        }
        t = out;
    } else {
        t.remove(QChar::ObjectReplacementCharacter);
    }
    t.replace(QChar(QChar::LineSeparator), QLatin1Char('\n'));
    return t;
}

// What was pasted into a header or footer between `from` and `to` that it does not take is taken out again.
static void keepOutOfFurniture(QTextDocument *d, int from, int to)
{
    for (QTextBlock b = d->findBlock(from); b.isValid() && b.position() <= to; b = b.next()) {
        QTextBlockFormat nf = b.blockFormat();
        bool changed = false;
        for (const int key : {int(flow::fp::SectionBreakAfter), int(prop::SectionData), int(prop::LastSection)})
            if (nf.hasProperty(key)) {
                nf.clearProperty(key);
                changed = true;
            }
        if (changed) setBlockFormatKeepingList(b, nf);
    }
    QVector<QPair<int, int>> gone;   // (position, length)
    for (QTextBlock b = d->findBlock(from); b.isValid() && b.position() <= to; b = b.next()) {
        if (isLocked(b)) continue;
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            const QTextCharFormat cf = f.charFormat();
            if (f.position() >= to || f.position() + f.length() <= from) continue;   // (only what was pasted: a note's own mark before it stays)
            bool drop = cf.stringProperty(tp::Field).startsWith(QLatin1String("footnote:")) || cf.stringProperty(tp::Field).startsWith(QLatin1String("endnote:"));
            if (!drop && cf.hasProperty(prop::Atom)) {
                const QString tag = unpackAtom(storedBytes(cf, prop::Atom)).tag;
                drop = tag == QLatin1String("footnoteReference") || tag == QLatin1String("endnoteReference") || tag == QLatin1String("footnoteRef") || tag == QLatin1String("endnoteRef") || tag == QLatin1String("commentReference") ||
                       tag == QLatin1String("commentRangeStart") || tag == QLatin1String("commentRangeEnd") || tag == QLatin1String("sectPr");
            }
            if (drop) {
                gone.push_back({f.position(), f.length()});
                continue;
            }
            const QString text = f.text();
            for (int i = 0; i < text.size(); ++i)
                if ((text[i] == flow::kPageBreak || text[i] == flow::kColumnBreak) && f.position() + i >= from && f.position() + i < to) gone.push_back({f.position() + i, 1});
        }
    }
    for (int i = int(gone.size()) - 1; i >= 0; --i) {
        QTextCursor t(d);
        t.setPosition(gone[i].first);
        t.setPosition(gone[i].first + gone[i].second, QTextCursor::KeepAnchor);
        t.removeSelectedText();
    }
}

// A reference to a footnote or an endnote that was pasted cites the note it cited if nothing else in the text does now (it was cut: the note moves with it), and else a copy of the note
// (it was copied: the pasted reference has a note of its own that says the same, and several pasted references to one note cite one copy).
// What a paste has to make notes of: the clip's own copies of them.
struct PastedNotes {
    const Clip *clip = nullptr;
};
static void settlePastedNoteReferences(WriteDoc &doc, QTextDocument *d, int from, int to, bool recording, PastedNotes *pasted)
{
    if (d != doc.story()) return;
    struct Found {
        int at = 0, id = 0;
        QTextCharFormat format;
        office::wml::Inline atom;
    };
    for (const bool endnote : {false, true}) {
        const QByteArray tag = endnote ? "endnoteReference" : "footnoteReference";
        QVector<Found> found;
        QSet<int> ids;
        for (QTextBlock b = d->findBlock(from); b.isValid() && b.position() < to; b = b.next()) {
            if (isLocked(b)) continue;
            for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
                const QTextFragment f = it.fragment();
                const QTextCharFormat cf = f.charFormat();
                if (!cf.hasProperty(prop::Atom) || f.position() + f.length() <= from || f.position() >= to) continue;
                const QByteArray bytes = storedBytes(cf, prop::Atom);
                if (!bytes.contains(tag)) continue;
                const office::wml::Inline atom = unpackAtom(bytes);
                bool ok = false;
                const int id = atom.tag == QString::fromLatin1(tag) ? atom.key.toInt(&ok) : 0;
                if (!ok || !(endnote ? doc.hasEndnote(id) : doc.hasFootnote(id))) continue;
                const QString text = f.text();
                for (int k = 0; k < text.size(); ++k)
                    if (text[k] == QChar::ObjectReplacementCharacter && f.position() + k >= from && f.position() + k < to) found.push_back({f.position() + k, id, cf, atom});
                ids.insert(id);
            }
        }
        if (found.isEmpty()) continue;
        QHash<int, int> outside;
        for (const int id : std::as_const(ids)) {
            int n = 0;
            for (const int at : endnote ? doc.endnoteReferences(id) : doc.footnoteReferences(id)) n += at < from || at >= to;
            outside.insert(id, n);
        }
        QHash<int, int> copies;
        static const QRegularExpression idAttribute(QStringLiteral("\\b((?:[\\w.-]+:)?id=\")\\d+(\")"));
        {
            // The notes are all made first (before the text is touched, and in one batch): making each one looks through the document again otherwise, and a paste of hundreds of references takes the square of their number.
            const WriteDoc::NoteBatch batch(doc);
            if (endnote) doc.captureNotesForCopy(ids);
            QSet<int> made;
            for (const Found &f : std::as_const(found)) {
                if (made.contains(f.id)) continue;
                // With Track Changes on a pasted reference always has a note of its own, a clean copy recorded as one inserted change (the note it cited may be marked deleted now, or gone with the cut).
                QVector<Block> own = recording && pasted && pasted->clip ? pasted->clip->notes.value(noteKey(NoteRef{f.id, endnote})) : QVector<Block>();
                if (recording && own.isEmpty() && outside.value(f.id) != 0) own = doc.noteContentForCopy(f.id, endnote, endnote);
                if (outside.value(f.id) == 0 && own.isEmpty()) continue;
                made.insert(f.id);   // (a note that could not be made is not tried again: the pasted reference cites the one the copied did)
                int fresh = 0;
                if (recording && !own.isEmpty()) {
                    markBlocksInserted(doc, &own);
                    fresh = endnote ? doc.endnoteFromBlocks(own) : doc.footnoteFromBlocks(own);
                } else {
                    fresh = endnote ? doc.duplicateEndnote(f.id) : doc.duplicateFootnote(f.id);
                }
                if (fresh) copies.insert(f.id, fresh);
            }
        }
        for (const Found &f : std::as_const(found)) {
            const int fresh = copies.value(f.id);
            if (!fresh) continue;
            office::wml::Inline atom = f.atom;
            atom.key = QString::number(fresh);
            {
                QString raw = QString::fromUtf8(atom.raw);
                const QRegularExpressionMatch m = idAttribute.match(raw);
                if (m.hasMatch()) raw.replace(m.capturedStart(0), m.capturedLength(0), m.captured(1) + QString::number(fresh) + m.captured(2));
                atom.raw = raw.toUtf8();
            }
            QTextCharFormat nf = f.format;
            setStored(nf, prop::Atom, packAtom(atom));
            if (!endnote) nf.setProperty(tp::Field, QStringLiteral("footnote:fn%1").arg(fresh));
            QTextCursor t(d);
            t.setPosition(f.at);
            t.setPosition(f.at + 1, QTextCursor::KeepAnchor);
            t.setCharFormat(nf);
        }
    }
}

// Pastes, and says where what was pasted is (from, to) when the paste is done.
static void pasteInto(WriteDoc &doc, QTextCursor &c, const QTextDocumentFragment &fragment, int *pastedFrom, int *pastedTo, bool sameDocument, const QHash<int, int> *tableKeys = nullptr, const QVector<QTextCharFormat> *cellMarks = nullptr, PastedNotes *pasted = nullptr);

static void pasteInto(WriteDoc &doc, QTextCursor &c, const QTextDocumentFragment &fragment, int *pastedFrom, int *pastedTo, bool sameDocument, const QHash<int, int> *tableKeys, const QVector<QTextCharFormat> *cellMarks, PastedNotes *pasted)
{
    NumberGuard numbers(doc, c.document());
    c.beginEditBlock();
    if (c.hasSelection()) removeSelection(doc, c);
    settleBesideDeletions(c);
    if (isLocked(c.block())) {
        c.movePosition(QTextCursor::EndOfBlock);
        const QString style = doc.defaultParagraphStyle();
        QTextBlockFormat nf = doc.styleBlockFormat(style);
        copyPlace(c.block().blockFormat(), &nf);
        c.insertBlock(nf, doc.styleCharFormat(style));
    }
    QTextDocument *d = c.document();
    // The paragraph pasted into: its paragraph's look and what it keeps stay with the part of it that is there after the paste (the text
    // after the cursor), and what it keeps before it with the part before. (The text engine's own way of pasting gives the paragraph the
    // look of what was copied where the cursor is at its start, and takes its section break away.)
    const QTextBlock target = c.block();
    const QTextBlockFormat tf = target.blockFormat();
    const int targetNote = tf.hasProperty(prop::EndnoteBlock) && t_noteScope != 0 ? tf.intProperty(prop::EndnoteNote) : 0;   // (the note whose words are pasted into, else none)
    const QString targetNoteStyle = tf.stringProperty(prop::EndnoteStyle);
    const int targetCell = cellKeyOf(target);
    const QTextCharFormat tmark = markFormat(target);
    const int targetListId = target.textList() ? target.blockFormat().objectIndex() : -1;   // (the list, found again after the paste: it may be gone with the paragraph that was its only one)
    const bool atStart = c.position() == target.position();
    const QVector<Wrapper> wrappers = wrappersOpenAt(target, c.position());
    const int from = c.position();
    c.insertFragment(fragment);
    if (fragment.toPlainText().contains(QChar::ObjectReplacementCharacter)) removePermMarks(d, from, c.position());   // (a range permission is not copied: the part it holds would no longer be one)
    QTextList *targetList = targetListId >= 0 ? qobject_cast<QTextList *>(d->object(targetListId)) : nullptr;
    const int to = c.position();
    *pastedFrom = from;
    const QTextBlock first = d->findBlock(from), last = d->findBlock(to);
    const bool several = first != last;
    auto sameLook = [](QTextBlockFormat x, QTextBlockFormat y) {
        x.setObjectIndex(-1);
        y.setObjectIndex(-1);
        return x == y;
    };
    if (!several) {
        if (!sameLook(first.blockFormat(), tf) || (first.textList() != targetList)) setBlockFormatInList(first, tf, targetList);
        if (markFormat(first) != tmark) setMarkFormat(first, tmark);
    } else {
        for (QTextBlock b = first;; b = b.next()) {
            QTextBlockFormat nf = b.blockFormat();
            if (b == first) {
                clearTail(&nf);
                if (atStart) clearHead(&nf);
                copyHead(tf, &nf);
                if (nf.hasProperty(prop::RawBlock) && b.length() != 2) nf.clearProperty(prop::RawBlock);
                if (nf != b.blockFormat()) setBlockFormatKeepingList(b, nf);
                if (tableKeys && markFormat(b) != tmark) setMarkFormat(b, tmark);   // (the paragraph pasted into keeps its mark: the empty paragraph made before a table is not one that is seen)
            } else if (b == last) {
                QTextBlockFormat rest = tf;
                clearHead(&rest);
                setBlockFormatInList(b, rest, targetList);
                setMarkFormat(b, tmark);
            } else {
                clearHead(&nf);
                clearTail(&nf);
                if (nf.hasProperty(prop::RawBlock) && b.length() != 2) nf.clearProperty(prop::RawBlock);
                if (nf != b.blockFormat()) setBlockFormatKeepingList(b, nf);
            }
            if (b == last) break;
        }
        rewrap(wrappers, first, last);
    }
    // What is pasted is in the cell it was pasted into (or in none), and in the frame it was pasted into (or in none: a frame's key is its document's, and a paragraph set apart from
    // the text with the key of another's would be lost to it).
    if (tableKeys && !targetCell) {
        giveCellKeys(d->findBlock(from), d->findBlock(to), *tableKeys);   // (the tables of a copy are made in this document: their paragraphs are in their cells)
        if (cellMarks) {
            // The marks of the paragraphs of the cells are those the copy had (the engine's own way of pasting gives a paragraph the look of its first words).
            const QSet<int> made(tableKeys->cbegin(), tableKeys->cend());
            QVector<QTextBlock> cellBlocks;
            for (QTextBlock b = d->findBlock(from); b.isValid() && b.position() <= to; b = b.next())
                if (made.contains(cellKeyOf(b))) cellBlocks.push_back(b);
            if (cellBlocks.size() == cellMarks->size())
                for (qsizetype i = 0; i < cellBlocks.size(); ++i)
                    if (markFormat(cellBlocks[i]) != cellMarks->at(i)) setMarkFormat(cellBlocks[i], cellMarks->at(i));
        }
    } else {
        giveCellKey(d->findBlock(from), d->findBlock(to), targetCell);
    }
    const bool targetFramed = tf.boolProperty(tp::OutOfLayout) && tf.intProperty(flow::fp::Frame) > 0 && !targetCell;
    for (QTextBlock b = d->findBlock(from); b.isValid() && b.position() <= to; b = b.next()) {
        QTextBlockFormat nf = b.blockFormat();
        // (A copy of an endnote's paragraph, from a clipboard of any time, is a paragraph of the text; one pasted in the words of a note is a paragraph of that note.)
        if (targetNote > 0) {
            nf.setProperty(prop::EndnoteBlock, true);
            nf.setProperty(prop::EndnoteNote, targetNote);
            nf.setProperty(prop::EndnoteStyle, targetNoteStyle);
        } else {
            nf.clearProperty(prop::EndnoteBlock);
            nf.clearProperty(prop::EndnoteNote);
            nf.clearProperty(prop::EndnoteStyle);
        }
        if (targetFramed) {
            nf.setProperty(flow::fp::Frame, tf.property(flow::fp::Frame));
            nf.setProperty(tp::OutOfLayout, true);
        } else {
            nf.clearProperty(flow::fp::Frame);
            nf.clearProperty(tp::OutOfLayout);
        }
        if (nf != b.blockFormat()) setBlockFormatKeepingList(b, nf);
    }
    // The ids a paragraph carries in the file are its own: a copy has none (the first, if it is the target's, kept them above).
    for (QTextBlock b = d->findBlock(from); b.isValid() && b.position() <= to; b = b.next()) {
        QTextBlockFormat nf = b.blockFormat();
        if (b != first && nf.hasProperty(prop::ParaAttrs)) {
            nf.clearProperty(prop::ParaAttrs);
            setBlockFormatKeepingList(b, nf);
        }
    }
    // And the stand-in characters that came without their paragraph (or the piece they stood for) go.
    QVector<QPair<int, int>> strays;
    for (QTextBlock b = d->findBlock(from); b.isValid() && b.position() <= to; b = b.next()) {
        if (isLocked(b)) continue;
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            const QTextCharFormat cf = f.charFormat();
            if (!cf.hasProperty(prop::Atom) && cf.stringProperty(tp::Field).startsWith(QLatin1String("raw:"))) strays.push_back({f.position(), f.length()});
        }
    }
    for (int i = int(strays.size()) - 1; i >= 0; --i) {
        QTextCursor t(d);
        t.setPosition(strays[i].first);
        t.setPosition(strays[i].first + strays[i].second, QTextCursor::KeepAnchor);
        t.removeSelectedText();
    }
    // A header, a footer, or a note takes the words and their look, not a note's reference, a comment, a break of a page, a column, or a section.
    if (doc.isSideStory(d) || targetNote > 0) keepOutOfFurniture(d, from, c.position());
    else if (sameDocument) settlePastedNoteReferences(doc, d, from, c.position(), tracking(doc, c), pasted);
    if (tracking(doc, c)) {
        int end = c.position();
        trackPastedAsInserted(doc, d, from, &end);
        c.setPosition(end);
    }
    *pastedTo = c.position();
    refreshEquationPictures(doc, d, *pastedFrom, *pastedTo);   // (a copy from another document names that document's pictures)
    c.endEditBlock();
}

bool insertFieldAtom(WriteDoc &doc, QTextCursor &c, const office::wml::Inline &field)
{
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return false;
    if (isLocked(c.block()) && !c.hasSelection()) return false;
    std::optional<NumberGuard> numbers;
    if (c.hasSelection()) numbers.emplace(doc, c.document());
    QTextCursor edit = c;
    edit.beginEditBlock();
    if (edit.hasSelection()) removeSelection(doc, edit);
    settleBesideDeletions(edit);
    QTextCharFormat f = typingFormat(edit);
    setStored(f, prop::Atom, packAtom(field));
    f.setProperty(tp::Field, field.key.isEmpty() ? QStringLiteral("raw:") + field.display : field.key);
    if (field.tag == office::wml::kFieldGroupTag) {
        // (Show Field Codes shows the code of a field that is one character in its place.)
        static const QRegularExpression instr(QStringLiteral("<w:instrText[^>]*>(.*?)</w:instrText>"), QRegularExpression::DotMatchesEverythingOption);
        QString code;
        for (auto m = instr.globalMatch(QString::fromUtf8(field.raw.left(20000))); m.hasNext();) code += m.next().captured(1);
        code.replace(QLatin1String("&lt;"), QLatin1String("<")).replace(QLatin1String("&gt;"), QLatin1String(">")).replace(QLatin1String("&quot;"), QLatin1String("\"")).replace(QLatin1String("&amp;"), QLatin1String("&"));
        f.setProperty(tp::FieldId, nextFieldId());
        if (isMergeFieldCode(code)) f.setProperty(tp::MergeField, true);
        f.setProperty(tp::FieldCodeText, QStringLiteral("{ ") + code.trimmed() + QStringLiteral(" }"));
    }
    edit.insertText(QString(QChar::ObjectReplacementCharacter), f);
    edit.endEditBlock();
    c = edit;
    return true;
}

void insertPageNumber(WriteDoc &doc, QTextCursor &c)
{
    // The field as the file has it: its begin mark, code, separator, result (the number 1), and end mark. The look of its runs is the atom's.
    office::wml::Inline field;
    field.kind = office::wml::Inline::ParaAtom;
    field.role = office::wml::Inline::Single;
    field.tag = office::wml::kFieldGroupTag;
    field.raw = "<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> PAGE </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r>"
                "<w:r><w:t>1</w:t></w:r><w:r><w:fldChar w:fldCharType=\"end\"/></w:r>";
    field.key = liveFieldFor(QStringLiteral(" PAGE "));
    field.display = QStringLiteral("1");
    insertFieldAtom(doc, c, field);
}

bool insertDrawnAtom(WriteDoc &doc, QTextCursor &c, const office::wml::Inline &atom, QTextCharFormat *made, bool allowSide)
{
    const NoteScopeGuard scopeGuard(doc, c);
    // (A header or a footer takes a drawing, its pictures kept by its own part; a note keeps its pictures as pieces it does not edit.)
    const bool inSide = allowSide && c.document() != doc.story() && doc.isHeaderFooterStory(c.document());
    if (c.document() != doc.story() && !inSide) return false;
    if (!intoBody(c)) return false;
    if (isLocked(c.block()) && !c.hasSelection()) return false;
    std::optional<NumberGuard> numbers;
    if (c.hasSelection()) numbers.emplace(doc, c.document());
    QTextCursor edit = c;
    edit.beginEditBlock();
    if (edit.hasSelection()) removeSelection(doc, edit);
    settleBesideDeletions(edit);
    QTextCharFormat f = typingFormat(edit);
    // (Put in after words a tracked change deleted, the look taken from the words before it is theirs: the drawing is not deleted.)
    if (f.hasProperty(prop::TrackedDeleted)) f = withRevisionLook(f, false, 0, 0);
    f.clearProperty(flow::fp::AnchorId);
    f.clearProperty(tp::InlineObject);
    setStored(f, prop::Atom, packAtom(atom));
    if (!doc.makeDrawnFormat(atom, &f, inSide ? doc.partOfPictureAt(c.document(), c.selectionStart()) : QString())) {
        edit.endEditBlock();
        return false;
    }
    edit.insertText(QString(QChar::ObjectReplacementCharacter), f);
    edit.endEditBlock();
    doc.keepObjectsForTheHistory();
    if (made) *made = f;
    c = edit;
    return true;
}

namespace {
// The look of the typed mark that follows a note's reference: the reference's, as plain text.
QTextCharFormat markTextFormat(QTextCharFormat reference)
{
    for (int key : {int(prop::Atom), int(tp::Field), int(tp::NoteMarkCustom), int(tp::InlineObject)}) reference.clearProperty(key);
    return reference;
}
} // namespace

QTextDocument *insertFootnote(WriteDoc &doc, QTextCursor &c, const QString &mark)
{
    if (c.document() != doc.story()) return nullptr;   // (a header, a footer, or a note takes none)
    QTextCursor at = c;
    if (!intoBody(at) || inEndnoteWords(at)) return nullptr;
    if (at.hasSelection()) at.setPosition(at.selectionEnd());
    if (isLocked(at.block())) return nullptr;
    const bool record = tracking(doc, at);   // (with Track Changes on the reference and the note are one inserted change)
    std::optional<WriteDoc::StepGroup> group;
    if (record) group.emplace(doc);
    NumberGuard numbers(doc, doc.story());
    const int id = doc.makeFootnote(mark);
    if (!id) return nullptr;
    const QString style = at.blockFormat().stringProperty(tp::StyleName);
    at.beginEditBlock();
    settleBesideDeletions(at);
    const QTextCharFormat reference = doc.footnoteReferenceFormat(id, style, mark);
    const int referenceAt = at.position();
    at.insertText(QString(QChar::ObjectReplacementCharacter), reference);
    if (!mark.isEmpty()) at.insertText(mark, markTextFormat(reference));
    if (record) {
        int to = at.position();
        trackNoteReferenceInserted(doc, referenceAt, &to);
    }
    at.endEditBlock();
    QTextDocument *note = doc.editableFootnote(id);
    if (!note) return nullptr;
    if (record) markNoteInserted(doc, NoteRef{id, false});
    QTextCursor inNote(note);
    inNote.setPosition(note->characterCount() - 1);
    c = inNote;
    return note;
}

bool insertEndnote(WriteDoc &doc, QTextCursor &c, const QString &mark)
{
    if (c.document() != doc.story()) return false;   // (a header, a footer, or a note takes none)
    QTextCursor at = c;
    if (!intoBody(at) || inEndnoteWords(at)) return false;
    if (at.hasSelection()) at.setPosition(at.selectionEnd());
    if (isLocked(at.block())) return false;
    int id = 0;
    const bool record = tracking(doc, at);   // (with Track Changes on the reference and the note are one inserted change)
    std::optional<WriteDoc::StepGroup> group;
    if (record) group.emplace(doc);
    {
        NumberGuard numbers(doc, doc.story());
        id = doc.makeEndnote(mark);
        if (!id) return false;
        const QString style = at.blockFormat().stringProperty(tp::StyleName);
        at.beginEditBlock();
        settleBesideDeletions(at);
        const QTextCharFormat reference = doc.endnoteReferenceFormat(id, style, mark);
        const int referenceAt = at.position();
        at.insertText(QString(QChar::ObjectReplacementCharacter), reference);
        if (!mark.isEmpty()) at.insertText(mark, markTextFormat(reference));
        if (record) {
            int end = at.position();
            trackNoteReferenceInserted(doc, referenceAt, &end);
        }
        at.endEditBlock();
    }   // (the notes are set again as the guard ends, the new one among them, and the notes and their references are numbered anew)
    if (record) markNoteInserted(doc, NoteRef{id, true});
    int from = 0, to = 0;
    if (!doc.endnoteWords(id, &from, &to)) return true;   // (the note is not set: too many, or too long; the reference is in the text)
    QTextCursor inNote(doc.story());
    inNote.setPosition(to);
    c = inNote;
    return true;
}

int convertNotes(WriteDoc &doc, NoteConversion mode, int onlyFootnote, int onlyEndnote)
{
    struct Place {
        int position = 0, id = 0;
        bool endnote = false;
    };
    QVector<Place> places;
    if (mode != NoteConversion::EndnotesToFootnotes)
        for (const int id : doc.citedFootnotes()) {
            if (onlyFootnote && id != onlyFootnote) continue;
            for (const int at : doc.footnoteReferences(id)) places.push_back({at, id, false});
        }
    if (mode != NoteConversion::FootnotesToEndnotes)
        for (const int id : doc.citedEndnotes()) {
            if (onlyEndnote && id != onlyEndnote) continue;
            for (const int at : doc.endnoteReferences(id)) places.push_back({at, id, true});
        }
    if (places.isEmpty()) return 0;
    std::sort(places.begin(), places.end(), [](const Place &a, const Place &b) { return a.position < b.position; });   // (a reference is replaced by one character: the positions stay)
    QTextDocument *story = doc.story();
    int done = 0;
    WriteDoc::StepGroup group(doc);
    NumberGuard numbers(doc, story);
    // (The notes are all made first, then the references replaced: a note made while the text is being changed has the whole text read again to find which notes it cites, for each one.)
    QVector<int> fresh;
    int lastFootnote = 0, lastEndnote = 0;   // (the Id of the note made last of each kind: the next is the one above it)
    for (const Place &p : places) {
        const int id = doc.convertedNote(p.id, !p.endnote, p.endnote ? lastFootnote : lastEndnote);
        if (!id) break;
        (p.endnote ? lastFootnote : lastEndnote) = id;
        fresh.push_back(id);
    }
    for (int i = 0; i < fresh.size(); ++i) {
        const Place &p = places[i];
        const QTextBlock block = story->findBlock(p.position);
        const QString style = block.blockFormat().stringProperty(tp::StyleName);
        QTextCursor at(story);
        at.setPosition(p.position);
        at.beginEditBlock();
        at.setPosition(p.position + 1, QTextCursor::KeepAnchor);
        at.removeSelectedText();
        at.insertText(QString(QChar::ObjectReplacementCharacter), p.endnote ? doc.footnoteReferenceFormat(fresh[i], style) : doc.endnoteReferenceFormat(fresh[i], style));
        at.endEditBlock();
        ++done;
    }
    return done;
}

// Whether what is pasted, with the controls the text has, would be more than the most a file holds (each control is two atoms in the fragment's text).
static bool pasteWouldOverfillControls(WriteDoc &doc, const QTextDocumentFragment &fragment)
{
    const QString text = fragment.toPlainText();
    if (!text.contains(QChar::ObjectReplacementCharacter)) return false;
    qsizetype atoms = 0;
    for (const QChar ch : text) atoms += ch == QChar::ObjectReplacementCharacter;
    return atoms / 2 + qsizetype(contentControls(doc).size()) > kMostControls;
}

void pasteFragment(WriteDoc &doc, QTextCursor &c, const QTextDocumentFragment &fragment)
{
    doc.forgetDrawingIds();   // (what is pasted may hold drawings with ids of their own)
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    const UntrackedNote untrackedNote(doc, c);
    NumberGuard numbers(doc, c.document());
    if (fragment.isEmpty()) return;
    if (c.document() == doc.story() && (caretInKnownControl(doc, c) || typingReplacesPlaceholder(doc, c) || pasteWouldOverfillControls(doc, fragment))) {   // (in a content control only the words go in; so for more controls than a file holds)
        pasteText(doc, c, plainTextOf(fragment));
        return;
    }
    if (!contentControlsAllow(doc, c.document(), c.selectionStart(), c.selectionEnd(), true)) return;
    int from = 0, to = 0;
    PastedNotes pasted;
    pasteInto(doc, c, fragment, &from, &to, true, nullptr, nullptr, &pasted);
}

namespace {

// The values of the attributes in kept XML that name a relationship of the file (r:id, r:embed, r:link...).
struct Reference {
    qsizetype at = 0, length = 0;
    QString id;
};

QVector<Reference> referencesIn(const QByteArray &xml)
{
    QVector<Reference> out;
    for (qsizetype i = xml.indexOf("r:"); i >= 0; i = xml.indexOf("r:", i + 1)) {
        if (i == 0 || (xml[i - 1] != ' ' && xml[i - 1] != '\n' && xml[i - 1] != '\t' && xml[i - 1] != '\r')) continue;
        qsizetype j = i + 2;
        while (j < xml.size() && ((xml[j] >= 'a' && xml[j] <= 'z') || (xml[j] >= 'A' && xml[j] <= 'Z'))) ++j;
        if (j + 1 >= xml.size() || xml[j] != '=') continue;
        const char quote = xml[j + 1];
        if (quote != '"' && quote != '\'') continue;
        const qsizetype from = j + 2, to = xml.indexOf(quote, from);
        if (to < 0) break;
        out.push_back({from, to - from, QString::fromUtf8(xml.mid(from, to - from))});
        i = to;
    }
    return out;
}

} // namespace

// A fragment with an empty paragraph before it, or after it, or both: a copy that begins or ends in a table is pasted between paragraphs, so that no words of the paragraph pasted into are joined to a cell.
static QTextDocumentFragment bracketed(const QTextDocumentFragment &fragment, bool before, bool after, const QTextBlockFormat &firstFormat)
{
    QTextDocument scratch;
    QTextCursor t(&scratch);
    t.insertFragment(fragment);
    if (before) QTextCursor(scratch.begin()).setBlockFormat(firstFormat);   // (a fragment does not keep the look of its first paragraph when the selection began at its start)
    // (A paragraph is cut off at the start, or made at the end, and takes the plain look: it has no cell.)
    if (before) {
        QTextCursor at(&scratch);
        at.insertBlock();
        QTextCursor(scratch.begin()).setBlockFormat(QTextBlockFormat());
    }
    if (after) {
        QTextCursor at(&scratch);
        at.movePosition(QTextCursor::End);
        at.insertBlock();
        QTextCursor(scratch.lastBlock()).setBlockFormat(QTextBlockFormat());
    }
    return QTextDocumentFragment(&scratch);
}

// The part a header's or a footer's story is of (its pictures are named by that part's own relationships); empty for any other story.
static QString sidePartOf(const WriteDoc &doc, const QTextDocument *story)
{
    return doc.isHeaderFooterStory(story) ? doc.storyPartName(story) : QString();
}

void endClipWithAParagraph(Clip &clip)
{
    QTextDocument holder;
    QTextCursor t(&holder);
    t.insertFragment(clip.fragment);
    t.insertBlock();
    clip.fragment = QTextDocumentFragment(&holder);
}

Clip copySelection(const WriteDoc &doc, const QTextCursor &whole, bool keepChangedTables)
{
    Clip clip;
    QTextCursor c(whole);   // (what is copied is the person's text: the endnotes the pages set are not)
    const NoteScopeGuard scopeGuard(c);
    if (!intoBody(c)) return clip;
    clip.fragment = selectionFragment(c);
    // (A selection that holds one end of a content control copies its words and not the end: a pasted half would leave the file unbalanced.)
    if (c.hasSelection() && c.document() == doc.story() && splitsContentControl(c.document(), c.selectionStart(), c.selectionEnd()))
        clip.fragment = QTextDocumentFragment::fromPlainText(plainTextOf(clip.fragment));
    clip.source = doc.id();
    clip.generation = byteStoreGeneration();
    clip.pin = pinByteStore();
    if (!c.hasSelection()) return clip;
    if (c.document() == doc.story() && !inEndnoteWords(c)) {
        // The notes of the references in the selection, as they stand now (a tracked cut takes them out of the text, and may take the notes themselves: those the reviewer made).
        QVector<NoteRef> refs;
        for (QTextBlock b = c.document()->findBlock(c.selectionStart()); b.isValid() && b.position() < c.selectionEnd(); b = b.next())
            if (!isLocked(b)) collectNoteReferences(b, c.selectionStart(), c.selectionEnd(), &refs);
        qsizetype characters = 0;
        QSet<int> endnoteIds;
        for (const NoteRef &r : std::as_const(refs))
            if (r.endnote) endnoteIds.insert(r.id);
        const_cast<WriteDoc &>(doc).captureNotesForCopy(endnoteIds);   // (once for all of them: the story is looked through for each otherwise)
        for (const NoteRef &r : std::as_const(refs)) {
            const QVector<Block> blocks = const_cast<WriteDoc &>(doc).noteContentForCopy(r.id, r.endnote, true);
            if (blocks.isEmpty()) continue;
            characters += noteCharacters(blocks);
            if (characters > kMostCopiedNoteChars) {
                // (Every note is kept whole or the copy is refused: a note pasted empty would lose the person's words.)
                Clip refused;
                refused.source = clip.source;
                refused.generation = clip.generation;
                refused.pin = clip.pin;
                refused.notesTooLarge = true;
                return refused;
            }
            clip.notes.insert(noteKey(r), blocks);
        }
    }
    {
        // The tables the selection holds whole are kept as tables, with the styles they use: the paragraphs of the fragment carry their cells' keys, which `tables` says how to make again.
        const CopiedTables found = copyTables(doc, c, keepChangedTables);
        clip.tablesAsWords = found.asWords;
        if (found.wholeAsWords > 0) clip.wholeAsWords = found.changedAsWords ? Clip::WholeAsWords::Changes : Clip::WholeAsWords::Many;
        if (!found.tables.isEmpty() && splitsContentControl(c.document(), c.selectionStart(), c.selectionEnd())) {
            clip.tablesAsWords += int(found.tables.size());
            clip.wholeAsWords = Clip::WholeAsWords::Control;
        } else if (!found.tables.isEmpty()) {
            clip.tables = found.tables;
            QSet<QString> have;
            std::function<void(const QString &, int)> addStyle = [&](const QString &id, int depth) {
                const office::wml::Style *s = id.isEmpty() || depth > 8 || have.contains(id) ? nullptr : doc.styleSheet().find(id);
                if (!s || s->type != QLatin1String("table")) return;
                have.insert(id);
                addStyle(s->basedOn, depth + 1);
                clip.tableStyles.push_back(*s);
            };
            for (const CopiedTable &t : std::as_const(clip.tables)) addStyle(t.style, 0);
            QSet<int> carried;
            for (const CopiedTable &t : std::as_const(clip.tables))
                for (const CopiedTable::Row &r : t.rows)
                    for (const CopiedTable::Cell &cell : r.cells) carried.insert(cell.key);
            for (QTextBlock b = c.document()->findBlock(c.selectionStart()); b.isValid() && b.position() < c.selectionEnd(); b = b.next())
                if (carried.contains(cellKeyOf(b))) clip.cellMarks.push_back(markFormat(b));
            clip.bracketedBefore = found.startsInTable;
            clip.bracketedAfter = found.endsInTable;
            // (Only the private paste has the empty paragraphs: the fragment itself, and so the clipboard's words, are what was selected.)
            if (found.startsInTable || found.endsInTable) clip.fragmentForTables = bracketed(clip.fragment, found.startsInTable, found.endsInTable, c.document()->findBlock(c.selectionStart()).blockFormat());
        }
    }
    QSet<QString> ids;
    auto collect = [&](const QByteArray &raw) {
        for (const Reference &r : referencesIn(raw)) ids.insert(r.id);
    };
    QTextDocument *d = c.document();
    const int from = c.selectionStart(), to = c.selectionEnd();
    for (QTextBlock b = d->findBlock(from); b.isValid() && b.position() < to; b = b.next()) {
        if (isLocked(b)) {
            for (const Block &r : unpackBlocks(storedBytes(b.blockFormat(), prop::RawBlock))) collect(r.raw);
            continue;
        }
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            if (f.position() + f.length() <= from || f.position() >= to || !f.charFormat().hasProperty(prop::Atom)) continue;
            collect(unpackAtom(storedBytes(f.charFormat(), prop::Atom)).raw);
        }
    }
    clip.sourcePart = sidePartOf(doc, d);
    const QVector<Relationship> sourceLinks = clip.sourcePart.isEmpty() ? QVector<Relationship>() : doc.storyRelationships(d);
    for (const QString &id : std::as_const(ids)) {
        Relationship r;
        if (clip.sourcePart.isEmpty()) {
            r = doc.mainRelationship(id);
        } else {
            for (const Relationship &o : sourceLinks)
                if (o.id == id) r = o;
        }
        if (r.id.isEmpty()) continue;
        Clip::Link link;
        link.id = r.id;
        link.type = r.type;
        link.target = r.target;
        link.external = r.external;
        if (!r.external && r.type.endsWith(QLatin1String("/image"))) link.data = doc.partData(r.target, &link.contentType);
        if (!r.external && r.type.endsWith(QLatin1String("/chart"))) link.chart = chartCopyOf(doc, r.id);
        if (!r.external && (r.type.endsWith(QLatin1String("/package")) || r.type.endsWith(QLatin1String("/oleObject")))) link.data = doc.partData(r.target, &link.contentType);
        clip.links.push_back(link);
    }
    return clip;
}

Clip joinClips(const QVector<Clip> &parts, const QVector<QTextBlockFormat> &firstFormats)
{
    Clip out;
    if (parts.isEmpty()) return out;
    out = parts.first();
    out.fragment = QTextDocumentFragment();
    out.fragmentForTables = QTextDocumentFragment();
    out.links.clear();
    out.notes.clear();
    out.tables.clear();
    out.tableStyles.clear();
    out.cellMarks.clear();
    out.tablesAsWords = 0;
    out.wholeAsWords = Clip::WholeAsWords::None;
    out.bracketedBefore = out.bracketedAfter = false;
    QTextDocument joined;
    QTextCursor into(&joined);
    QSet<QString> haveStyle;
    bool full = false, keptFirst = false, keptLast = false;
    for (int i = 0; i < parts.size(); ++i) {
        const Clip &one = parts[i];
        // (A paragraph of its own, with no cell, between the parts: the first paragraph of a part is put in it, and a part that begins in a table has its first cell's look given back.)
        if (i > 0) into.insertBlock(QTextBlockFormat(), QTextCharFormat());
        const int start = into.position();
        into.insertFragment(one.fragment);
        const bool keepTables = !one.tables.isEmpty() && !full && out.tables.size() + one.tables.size() <= kMostCopiedTables;
        if (i == 0) keptFirst = keepTables;
        if (i == parts.size() - 1) keptLast = keepTables;
        if (keepTables) {
            if (one.bracketedBefore && i < firstFormats.size()) QTextCursor(joined.findBlock(start)).setBlockFormat(firstFormats[i]);
            out.tables += one.tables;
            out.cellMarks += one.cellMarks;
            for (const office::wml::Style &s : one.tableStyles)
                if (!haveStyle.contains(s.id)) {
                    haveStyle.insert(s.id);
                    out.tableStyles.push_back(s);
                }
        } else if (!one.tables.isEmpty()) {
            full = true;
            out.tablesAsWords += int(one.tables.size());
            out.wholeAsWords = Clip::WholeAsWords::Many;
        }
        out.tablesAsWords += one.tablesAsWords;
        if (out.wholeAsWords == Clip::WholeAsWords::None) out.wholeAsWords = one.wholeAsWords;
        for (const Clip::Link &link : one.links) {
            const bool have = std::any_of(out.links.begin(), out.links.end(), [&link](const Clip::Link &l) { return l.id == link.id; });
            if (!have) out.links.push_back(link);
        }
        for (auto it = one.notes.cbegin(); it != one.notes.cend(); ++it) out.notes.insert(it.key(), it.value());
    }
    out.fragment = QTextDocumentFragment(&joined);
    if (!out.tables.isEmpty()) {
        out.bracketedBefore = keptFirst && parts.first().bracketedBefore;
        out.bracketedAfter = keptLast && parts.last().bracketedAfter;
        if (out.bracketedBefore || out.bracketedAfter) out.fragmentForTables = bracketed(out.fragment, out.bracketedBefore, out.bracketedAfter, firstFormats.value(0));
    }
    return out;
}

QString pasteRefusal(const WriteDoc &doc, const QVector<const Clip *> &clips)
{
    QVector<const ChartCopy *> charts;
    QVector<qint64> objects;
    for (const Clip *clip : clips) {
        if (clip->source == doc.id()) continue;   // (its own copy: the parts are the document's already)
        for (const Clip::Link &l : clip->links) {
            if (l.external) continue;
            const bool chart = l.type.endsWith(QLatin1String("/chart"));
            const bool object = l.type.endsWith(QLatin1String("/package")) || l.type.endsWith(QLatin1String("/oleObject"));
            if (!chart && !object && !l.type.endsWith(QLatin1String("/image"))) continue;
            if (l.leftOut) return QCoreApplication::translate("jp::write::Pictures", "Nothing is pasted, because the clipboard history let go of a picture, chart, or object in this copy to stay small. Copy it again.");
            if (chart) {
                if (l.chart.isEmpty()) return QCoreApplication::translate("jp::write::Pictures", "Nothing is pasted, because a chart in this copy refers to a part that is not in the document it came from.");
                charts.push_back(&l.chart);
            } else if (object && !l.data.isEmpty()) {
                objects.push_back(l.data.size());
            }
        }
    }
    if (!charts.isEmpty())
        if (const QString why = chartsRefusal(doc, charts); !why.isEmpty()) return why;
    if (!objects.isEmpty()) return objectsRefusal(doc, objects);
    return QString();
}

qint64 bytesKeptBy(const Clip &clip)
{
    qint64 n = 0;
    for (const Clip::Link &l : clip.links) n += l.data.size() + l.chart.bytes();
    return n;
}

Clip withoutKeptBytes(const Clip &clip)
{
    Clip out = clip;
    for (Clip::Link &l : out.links) {
        if (l.data.isEmpty() && l.chart.isEmpty()) continue;
        l.data.clear();
        l.chart = ChartCopy();
        l.leftOut = true;
    }
    return out;
}

bool pasteClip(WriteDoc &doc, QTextCursor &c, const Clip &clip)
{
    doc.forgetDrawingIds();   // (what is pasted may hold drawings with ids of their own)
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return true;
    const UntrackedNote untrackedNote(doc, c);
    NumberGuard numbers(doc, c.document());
    if (clip.isEmpty()) return true;
    const bool same = clip.source == doc.id();
    // (A picture copied between the body, a header, and a footer names its image by the relationship of the part it came from: it is made over in the part it goes into.)
    const QString here = sidePartOf(doc, c.document());
    const bool relink = !same || clip.sourcePart != here;
    if (!same && clip.generation != byteStoreGeneration()) {
        pasteText(doc, c, plainTextOf(clip.fragment));   // (the kept bytes its formats stood for are gone)
        return true;
    }
    if (c.document() == doc.story() && (caretInKnownControl(doc, c) || typingReplacesPlaceholder(doc, c) || pasteWouldOverfillControls(doc, clip.fragment))) {
        pasteText(doc, c, plainTextOf(clip.fragment));
        return true;
    }
    if (!contentControlsAllow(doc, c.document(), c.selectionStart(), c.selectionEnd(), true)) return true;
    // (All or nothing: the charts and objects of the copy are held to what the document keeps before any of it is put in.)
    if (!same)
        if (const QString why = pasteRefusal(doc, {&clip}); !why.isEmpty()) {
            doc.pictureNotice = why;
            return false;
        }
    c.beginEditBlock();
    // The tables of the copy are made here first (outside a table, in the text): their styles, then their cells' records, which the pasted paragraphs are given.
    std::optional<TableRecordScope> records;
    QHash<int, int> tableKeys;
    if (!clip.tables.isEmpty() && (c.document() == doc.story() || doc.isHeaderFooterStory(c.document())) && !inEndnoteWords(c) && !cellKeyOf(c.document()->findBlock(c.selectionStart()))) {
        records.emplace(doc);
        QStringList used;
        for (const CopiedTable &t : clip.tables)
            if (!t.style.isEmpty() && !used.contains(t.style)) used.push_back(t.style);
        QHash<QString, QString> renamed;
        importTableStyles(doc, clip.tableStyles, used, &renamed);
        QVector<CopiedTable> tables = clip.tables;
        if (!renamed.isEmpty()) {
            // (A style of the copy that is not the document's style of that name is in under another: the table of the copy uses that one, and the document's own tables are as they were.)
            static const QRegularExpression tableStyleAttribute(QStringLiteral("<w:tblStyle\\s+w:val=\"[^\"]*\""));
            for (CopiedTable &t : tables) {
                const QString now = renamed.value(t.style);
                if (now.isEmpty()) continue;
                QString escaped = now;
                escaped.replace(QLatin1Char('&'), QLatin1String("&amp;")).replace(QLatin1Char('<'), QLatin1String("&lt;")).replace(QLatin1Char('>'), QLatin1String("&gt;")).replace(QLatin1Char('"'), QLatin1String("&quot;"));
                QString open = QString::fromUtf8(t.open);
                open.replace(tableStyleAttribute, QStringLiteral("<w:tblStyle w:val=\"") + escaped + QLatin1Char('"'));
                t.open = open.toUtf8();
                t.style = now;
            }
        }
        tableKeys = makeCopiedTables(doc, tables, tracking(doc, c), c.document());
    }
    // (Where the copy goes at the start of a paragraph, or the end of one, the empty paragraph made beside its table is a paragraph of its own: it goes when the paste is done.)
    bool dropBefore = false, dropAfter = false;
    if (!tableKeys.isEmpty()) {
        const QTextBlock first = c.document()->findBlock(c.selectionStart()), last = c.document()->findBlock(c.selectionEnd());
        dropBefore = clip.bracketedBefore && c.selectionStart() == first.position();
        dropAfter = clip.bracketedAfter && c.selectionEnd() == last.position() + last.length() - 1;
    }
    int from = 0, to = 0;
    PastedNotes pasted;
    pasted.clip = &clip;
    const bool madeTables = !tableKeys.isEmpty();
    pasteInto(doc, c, madeTables && !clip.fragmentForTables.isEmpty() ? clip.fragmentForTables : clip.fragment, &from, &to, same, madeTables ? &tableKeys : nullptr, madeTables ? &clip.cellMarks : nullptr, &pasted);
    // (The places the pasted text begins and ends at, which follow the edits made to it below.)
    QTextCursor pastedFrom(c.document()), pastedTo(c.document());
    pastedFrom.setPosition(from);
    pastedTo.setPosition(to);
    if (!relink) {
        // The drawn forms the pasted pictures had are the ones the document may have let go since the copy: they are made again from the drawings (the same form, while it is held).
        struct Redo { int from, to; QTextCharFormat format; };
        QVector<Redo> redo;
        QTextDocument *dd = c.document();
        for (QTextBlock b = dd->findBlock(from); b.isValid() && b.position() <= to; b = b.next())
            for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
                const QTextFragment f = it.fragment();
                if (f.position() + f.length() <= from || f.position() >= to || !f.charFormat().hasProperty(prop::Atom)) continue;
                const Inline a = unpackAtom(storedBytes(f.charFormat(), prop::Atom));
                if (a.tag != QLatin1String("drawing")) continue;
                // (One character at a time: characters alike are one fragment, and each picture is to have a number of its own.)
                const QString text = f.text();
                for (int k = 0; k < text.size(); ++k) {
                    const int at = f.position() + k;
                    if (text[k] != QChar::ObjectReplacementCharacter || at < from || at >= to) continue;
                    Inline copy = a;
                    copy.raw = withDrawingId(a.raw, doc.nextDrawingId(doc.story()));
                    QTextCharFormat nf = f.charFormat();
                    setStored(nf, prop::Atom, packAtom(copy));
                    nf.clearProperty(tp::InlineObject);
                    nf.clearProperty(flow::fp::AnchorId);
                    if (doc.makeDrawnFormat(copy, &nf, here)) redo.push_back({at, at + 1, nf});
                }
            }
        for (int i = int(redo.size()) - 1; i >= 0; --i) {
            QTextCursor t(dd);
            t.setPosition(redo[i].from);
            t.setPosition(redo[i].to, QTextCursor::KeepAnchor);
            t.setCharFormat(redo[i].format);
        }
        renumberPastedTextBoxChains(doc, pastedFrom.position(), pastedTo.position());
        if (dropBefore || dropAfter) dropBracketParagraphs(doc, c.document(), pastedFrom.position(), pastedTo.position(), dropBefore, dropAfter);
        c.endEditBlock();
        doc.keepObjectsForTheHistory();
        return true;
    }
    // From another document: what the pasted pieces refer to by relationship Id is made over in this one's, or the pieces are left out.
    QTextDocument *d = c.document();
    QHash<QString, QString> mapped;
    auto remap = [&](const QByteArray &raw, bool *ok) {
        *ok = true;
        QByteArray out;
        qsizetype last = 0;
        for (const Reference &r : referencesIn(raw)) {
            QString id = mapped.value(r.id);
            if (id.isEmpty()) {
                const Clip::Link *link = nullptr;
                for (const Clip::Link &l : clip.links)
                    if (l.id == r.id) link = &l;
                if (!link) { *ok = false; return raw; }
                if (link->external) {
                    id = doc.addExternalLink(link->type, link->target);
                } else if (link->type.endsWith(QLatin1String("/image")) && !link->data.isEmpty()) {
                    bool added = false;
                    id = doc.addPartMedia(here, link->data, link->target.section(QLatin1Char('.'), -1).toLower(), link->contentType, &added);
                    // (The pictures of a document come to no more than the total, a paste too.)
                    if (added && doc.mediaBytes() > doc.mediaLimit) {
                        doc.removePartMedia(here, id);
                        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "The pictures in this document are as large together as JeffWrite puts in one, so this one is not added.");
                        *ok = false;
                        return raw;
                    }
                } else if ((link->type.endsWith(QLatin1String("/package")) || link->type.endsWith(QLatin1String("/oleObject"))) && !link->data.isEmpty()) {
                    QString problem;
                    id = putObjectCopy(doc, link->data, link->target.section(QLatin1Char('.'), -1).toLower(), link->contentType, link->type, &problem);
                    if (id.isEmpty()) {
                        doc.pictureNotice = problem;
                        *ok = false;
                        return raw;
                    }
                } else if (link->type.endsWith(QLatin1String("/chart")) && !link->chart.isEmpty()) {
                    QString problem;
                    id = putChartCopy(doc, link->chart, &problem);
                    if (id.isEmpty()) {
                        doc.pictureNotice = problem;
                        *ok = false;
                        return raw;
                    }
                } else {
                    *ok = false;
                    return raw;
                }
                mapped.insert(r.id, id);
            }
            out += raw.mid(last, r.at - last) + id.toUtf8();
            last = r.at + r.length;
        }
        out += raw.mid(last);
        return out;
    };
    struct Fix { int from, to; QTextCharFormat format; bool remove; };
    QVector<Fix> fixes;
    QVector<int> standIns;
    for (QTextBlock b = d->findBlock(from); b.isValid() && b.position() <= to; b = b.next()) {
        if (isLocked(b)) {
            QVector<Block> blocks = unpackBlocks(storedBytes(b.blockFormat(), prop::RawBlock));
            bool all = true, changed = false;
            for (Block &r : blocks) {
                bool ok = true;
                const QByteArray raw = remap(r.raw, &ok);
                all = all && ok;
                if (ok && raw != r.raw) {
                    r.raw = raw;
                    changed = true;
                }
            }
            if (!all) {
                standIns.push_back(b.position());
            } else if (changed) {
                QTextBlockFormat nf = b.blockFormat();
                setStored(nf, prop::RawBlock, packBlocks(blocks));
                setBlockFormatKeepingList(b, nf);
            }
            continue;
        }
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            if (f.position() + f.length() <= from || f.position() >= to) continue;   // (only what was pasted: a picture beside it keeps its own relationship)
            // A reference to one of the other document's notes points at nothing here (its text isn't), and an object's place on the page is a place in the
            // other's objects: the first is left out, and the second isn't carried (what the object is as the file has it is kept).
            const QString field = f.charFormat().stringProperty(tp::Field);
            const bool referenceToNote = field.startsWith(QLatin1String("footnote:"));
            Inline a;
            const bool atom = f.charFormat().hasProperty(prop::Atom);
            if (atom) a = unpackAtom(storedBytes(f.charFormat(), prop::Atom));
            if (!same && (referenceToNote || (atom && (a.tag == QLatin1String("footnoteReference") || a.tag == QLatin1String("endnoteReference"))))) {
                fixes.push_back({f.position(), f.position() + f.length(), QTextCharFormat(), true});
                continue;
            }
            QTextCharFormat nf = f.charFormat();
            bool changed = false;
            if (nf.hasProperty(flow::fp::AnchorId)) {
                nf.clearProperty(flow::fp::AnchorId);
                changed = true;
            }
            if (atom && (a.tag == QLatin1String("drawing") || !referencesIn(a.raw).isEmpty())) {   // (a shape or a text box has no picture to find, and is made in this document as well)
                bool ok = true;
                const QByteArray raw = remap(a.raw, &ok);
                if (!ok) {
                    fixes.push_back({f.position(), f.position() + f.length(), QTextCharFormat(), true});
                    continue;
                }
                if (raw != a.raw) {
                    a.raw = raw;
                    setStored(nf, prop::Atom, packAtom(a));
                    changed = true;
                }
                // A picture is drawn from this document's own pictures (the other document's numbers mean nothing here), and each has a drawing number of its own.
                if (a.tag == QLatin1String("drawing")) {
                    const QString text = f.text();
                    for (int k = 0; k < text.size(); ++k) {
                        const int at = f.position() + k;
                        if (text[k] != QChar::ObjectReplacementCharacter || at < from || at >= to) continue;
                        Inline copy = a;
                        copy.raw = withDrawingId(a.raw, doc.nextDrawingId(doc.story()));
                        QTextCharFormat df = nf;
                        setStored(df, prop::Atom, packAtom(copy));
                        df.clearProperty(tp::InlineObject);
                        df.clearProperty(flow::fp::AnchorId);
                        doc.makeDrawnFormat(copy, &df, here);
                        fixes.push_back({at, at + 1, df, false});
                    }
                    continue;
                }
            }
            if (changed) fixes.push_back({f.position(), f.position() + f.length(), nf, false});
        }
    }
    for (int i = int(fixes.size()) - 1; i >= 0; --i) {
        QTextCursor t(d);
        t.setPosition(fixes[i].from);
        t.setPosition(fixes[i].to, QTextCursor::KeepAnchor);
        if (fixes[i].remove) t.removeSelectedText();
        else t.setCharFormat(fixes[i].format);
    }
    renumberPastedTextBoxChains(doc, pastedFrom.position(), pastedTo.position());
    for (int i = int(standIns.size()) - 1; i >= 0; --i) {
        const QTextBlock b = d->findBlock(standIns[i]);
        if (!b.isValid() || !isLocked(b)) continue;
        QTextCursor t(d);
        t.setPosition(b.position());
        t.setPosition(b.position() + b.length() - 1, QTextCursor::KeepAnchor);
        removeSelection(doc, t);
    }
    if (dropBefore || dropAfter) dropBracketParagraphs(doc, c.document(), pastedFrom.position(), pastedTo.position(), dropBefore, dropAfter);
    c.endEditBlock();
    doc.keepObjectsForTheHistory();
    return true;
}

void pasteText(WriteDoc &doc, QTextCursor &c, const QString &text)
{
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    const UntrackedNote untrackedNote(doc, c);
    NumberGuard numbers(doc, c.document());
    QString t = text;
    t.replace(QLatin1String("\r\n"), QLatin1String("\n")).replace(QLatin1Char('\r'), QLatin1Char('\n'));
    c.beginEditBlock();
    if (c.hasSelection()) removeSelection(doc, c);
    const QStringList lines = t.split(QLatin1Char('\n'));
    for (int i = 0; i < lines.size(); ++i) {
        if (i > 0) insertParagraph(doc, c);
        if (!lines[i].isEmpty()) insertText(doc, c, lines[i]);
    }
    c.endEditBlock();
}

// ---- moving

void moveCursor(QTextCursor &c, QTextCursor::MoveOperation op, bool select, int n)
{
    const QTextCursor::MoveMode mode = select ? QTextCursor::KeepAnchor : QTextCursor::MoveAnchor;
    QTextDocument *d = c.document();
    if (op == QTextCursor::NextCharacter || op == QTextCursor::Right) {
        for (int i = 0; i < n; ++i) {
            if (!select && c.hasSelection()) {
                c.setPosition(c.selectionEnd());
                continue;
            }
            // The pieces kept as XML that show nothing are passed on the way to the next letter.
            for (int guard = 0; guard < 1000 && !c.atBlockEnd() && isUnseen(charAt(d, c.position())); ++guard) c.movePosition(QTextCursor::NextCharacter, mode);
            c.movePosition(QTextCursor::NextCharacter, mode);
        }
    } else if (op == QTextCursor::PreviousCharacter || op == QTextCursor::Left) {
        for (int i = 0; i < n; ++i) {
            if (!select && c.hasSelection()) {
                c.setPosition(c.selectionStart());
                continue;
            }
            for (int guard = 0; guard < 1000 && !c.atBlockStart() && isUnseen(charAt(d, c.position() - 1)); ++guard) c.movePosition(QTextCursor::PreviousCharacter, mode);
            c.movePosition(QTextCursor::PreviousCharacter, mode);
        }
    } else {
        c.movePosition(op, mode, n);
    }
}

// ---- characters

bool allSelected(const QTextCursor &c, const std::function<bool(const QTextCharFormat &)> &test)
{
    if (!c.hasSelection()) return test(typingFormat(c));
    QTextDocument *d = c.document();
    const int from = c.selectionStart(), to = c.selectionEnd();
    // The pieces kept as XML (a bookmark, a field's code, a note's mark) are not the text's look: they are left out, unless the selection is nothing else.
    // (The paragraphs that stand for something kept as XML, and the endnotes the pages set, are not the text's look either.)
    for (const bool withAtoms : {false, true}) {
        bool any = false;
        for (QTextBlock b = d->findBlock(from); b.isValid() && b.position() < to; b = b.next()) {
            if (isLocked(b)) continue;
            for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
                const QTextFragment f = it.fragment();
                if (f.position() + f.length() <= from || f.position() >= to) continue;
                if (!withAtoms && isAtom(f.charFormat())) continue;
                any = true;
                if (!test(f.charFormat())) return false;
            }
        }
        if (any) return true;
    }
    return true;
}

// A paragraph of a style that updates itself (w:autoRedefine) that has been formatted by hand gives the style what it says, as part of the edit's own step.
// (Main thread only: no worker thread reaches this: the only worker threads of the app run the find-pane scan (scanRegex over a copy of the plain text, with edits blocked meanwhile), a password check, and the recovery copy writer (writes a snapshot made on the window's thread); none calls an editing command. Trivially destructible, as tools/check_thread_local_allowed.txt says.)
static thread_local int g_autoRedefineOff = 0;
AutoRedefineOff::AutoRedefineOff() { ++g_autoRedefineOff; }
AutoRedefineOff::~AutoRedefineOff() { --g_autoRedefineOff; }

// (Only what a person does to the look of one paragraph, and one command at a time: a command that formats several paragraphs, or that is part of another, leaves the styles alone, so that
// a command never costs more than one restyle.)
static void followAutoRedefine(WriteDoc &doc, QTextCursor &c)
{
    if (g_autoRedefineOff > 0) return;
    if (c.document() != doc.story() || doc.story()->findBlock(c.selectionStart()) != doc.story()->findBlock(std::max(c.selectionStart(), c.selectionEnd() - 1)) || isLocked(c.document()->findBlock(c.selectionStart()))) return;
    const QString id = styleOf(c.document()->findBlock(c.selectionStart()).blockFormat());
    const office::wml::Style *s = doc.styleSheet().find(id.isEmpty() ? doc.defaultParagraphStyle() : id);
    if (s && s->autoRedefine && s->type == QLatin1String("paragraph")) updateStyleToSelection(doc, c);
}

void changeCharFormat(WriteDoc &doc, QTextCursor &c, const std::function<void(QTextCharFormat &)> &change)
{
    if (doc.numberSelection().numId > 0) {   // (the numbers were clicked: what is done to the look of characters is done to them)
        if (!doc.formattingLimited()) changeNumbersLook(doc, change);
        else doc.noteFormattingRefused();
        return;
    }
    const UntrackedNote untrackedNote(doc, c);
    if (doc.formattingLimited()) {
        doc.noteFormattingRefused();
        return;
    }
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    Q_UNUSED(doc);
    QTextDocument *d = c.document();
    if (c.hasSelection() && !contentControlsAllowFormat(d, c.selectionStart(), c.selectionEnd())) return;   // (a content control keeps the look of what is in it)
    if (!c.hasSelection()) {
        if (isLocked(c.block())) return;
        QTextCharFormat f = typingFormat(c);
        change(f);
        c.setCharFormat(f);
        if (c.block().length() <= 1) {
            QTextCharFormat mark = markFormat(c.block());
            change(mark);
            setMarkFormat(c.block(), mark);
        }
        return;
    }
    struct Edit { int from, to; QTextCharFormat format; };
    QVector<Edit> edits;
    const int from = c.selectionStart(), to = c.selectionEnd();
    QVector<QPair<QTextBlock, QTextCharFormat>> marks;
    const bool record = tracking(doc, c);   // (a change of the look of text is recorded as a tracked change: its old look is kept)
    for (QTextBlock b = d->findBlock(from); b.isValid() && b.position() < to; b = b.next()) {
        if (isLocked(b)) continue;   // (what stands for a piece kept as XML, and the endnotes the pages set, are not the text: the looks of the characters leave them alone)
        QVector<std::pair<int, int>> own;
        if (record) own = ownInsertionRanges(b, doc.reviewer());
        const QString paragraphStyle = b.blockFormat().stringProperty(tp::StyleName).isEmpty() ? doc.defaultParagraphStyle() : b.blockFormat().stringProperty(tp::StyleName);
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            const int fs = std::max(f.position(), from), fe = std::min(f.position() + f.length(), to);
            if (fs >= fe) continue;
            QTextCharFormat nf = f.charFormat();
            change(nf);
            if (nf != f.charFormat() && record) {
                bool mine = false;
                for (const auto &r : std::as_const(own)) mine = mine || (r.first <= fs && fe <= r.second);
                if (!mine) nf = withFormatRecord(doc, paragraphStyle, f.charFormat(), nf);
            }
            if (nf != f.charFormat()) edits.push_back({fs, fe, nf});
        }
        if (from <= b.position() && to > b.position() + b.length() - 1) {
            QTextCharFormat nf = markFormat(b);
            change(nf);
            if (nf != markFormat(b)) marks.push_back({b, nf});
        }
    }
    c.beginEditBlock();
    for (const Edit &e : std::as_const(edits)) {
        QTextCursor t(d);
        t.setPosition(e.from);
        t.setPosition(e.to, QTextCursor::KeepAnchor);
        t.setCharFormat(e.format);
    }
    for (const auto &m : std::as_const(marks)) setMarkFormat(m.first, m.second);
    if (!edits.isEmpty()) refreshEquationPictures(doc, d, from, to);   // (an equation's picture is the size and color its run has)
    if (!edits.isEmpty()) followAutoRedefine(doc, c);
    c.endEditBlock();
}

namespace {

void dropKeptRunProperty(QTextCharFormat &f, const char *tag);

// What each of the on-and-off character looks tests, and does.
bool hasLook(CharToggle which, const QTextCharFormat &f)
{
    switch (which) {
    case CharToggle::Bold: return f.fontWeight() >= QFont::DemiBold;
    case CharToggle::Italic: return f.fontItalic();
    case CharToggle::Underline: return f.underlineStyle() != QTextCharFormat::NoUnderline;
    case CharToggle::Strike: return f.fontStrikeOut();
    case CharToggle::Subscript: return f.verticalAlignment() == QTextCharFormat::AlignSubScript;
    case CharToggle::Superscript: return f.verticalAlignment() == QTextCharFormat::AlignSuperScript;
    case CharToggle::Border: return f.hasProperty(tp::RunBorder);
    }
    return false;
}

void giveLook(CharToggle which, QTextCharFormat &f, bool on)
{
    switch (which) {
    case CharToggle::Bold: f.setFontWeight(on ? QFont::Bold : QFont::Normal); break;
    case CharToggle::Italic: f.setFontItalic(on); break;
    case CharToggle::Underline:
        f.setUnderlineStyle(on ? QTextCharFormat::SingleUnderline : QTextCharFormat::NoUnderline);
        f.clearProperty(tp::UnderlineKind);
        f.clearProperty(prop::UnderlineAttrs);
        if (!on) f.clearProperty(QTextFormat::TextUnderlineColor);
        f.clearProperty(QTextFormat::FontUnderline);
        break;
    case CharToggle::Strike:
        f.setFontStrikeOut(on);
        f.clearProperty(prop::DoubleStrike);
        break;
    case CharToggle::Subscript: f.setVerticalAlignment(on ? QTextCharFormat::AlignSubScript : QTextCharFormat::AlignNormal); break;
    case CharToggle::Superscript: f.setVerticalAlignment(on ? QTextCharFormat::AlignSuperScript : QTextCharFormat::AlignNormal); break;
    case CharToggle::Border:
        dropKeptRunProperty(f, "<w:bdr");
        if (on) {
            const QString border = QStringLiteral("single;4;0;");   // (a half-point line, automatic color, close to the letters)
            f.setProperty(tp::RunBorder, border);
            f.setProperty(prop::CharBorder, border);
        } else {
            f.clearProperty(tp::RunBorder);
            f.clearProperty(prop::CharBorder);
        }
        break;
    }
}

} // namespace

bool selectionHasLook(const QTextCursor &c, CharToggle which)
{
    return allSelected(c, [which](const QTextCharFormat &f) { return hasLook(which, f); });
}

void setCharToggle(WriteDoc &doc, QTextCursor &c, CharToggle which, bool on)
{
    if (doc.numberSelection().numId > 0 && !numberedParagraphs(doc).isEmpty()) {
        changeNumbersLook(doc, [which, on](QTextCharFormat &f) { giveLook(which, f, on); });
        return;
    }
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    // (Already as asked: all of it has the look, or none of it has: nothing is changed and no step is made.)
    if (allSelected(c, [which, on](const QTextCharFormat &f) { return hasLook(which, f) == on; })) return;
    changeCharFormat(doc, c, [which, on](QTextCharFormat &f) { giveLook(which, f, on); });
}

void toggleCharLook(WriteDoc &doc, QTextCursor &c, CharToggle which)
{
    if (doc.numberSelection().numId > 0 && !numberedParagraphs(doc).isEmpty()) {   // (the numbers are picked: they are what is on or off)
        const bool on = !hasLook(which, numbersLook(doc));
        changeNumbersLook(doc, [which, on](QTextCharFormat &f) { giveLook(which, f, on); });
        return;
    }
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    const bool on = !allSelected(c, [which](const QTextCharFormat &f) { return hasLook(which, f); });
    changeCharFormat(doc, c, [which, on](QTextCharFormat &f) { giveLook(which, f, on); });
}

void toggleBold(WriteDoc &doc, QTextCursor &c) { toggleCharLook(doc, c, CharToggle::Bold); }
void toggleItalic(WriteDoc &doc, QTextCursor &c) { toggleCharLook(doc, c, CharToggle::Italic); }
void toggleUnderline(WriteDoc &doc, QTextCursor &c) { toggleCharLook(doc, c, CharToggle::Underline); }
void toggleStrike(WriteDoc &doc, QTextCursor &c) { toggleCharLook(doc, c, CharToggle::Strike); }
void toggleSubscript(WriteDoc &doc, QTextCursor &c) { toggleCharLook(doc, c, CharToggle::Subscript); }
void toggleSuperscript(WriteDoc &doc, QTextCursor &c) { toggleCharLook(doc, c, CharToggle::Superscript); }

void setFontFamily(WriteDoc &doc, QTextCursor &c, const QString &family)
{
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    changeCharFormat(doc, c, [family](QTextCharFormat &f) {
        if (family == QLatin1String("+Heading") || family == QLatin1String("+Body")) {
            f.clearProperty(QTextFormat::FontFamilies);
            f.clearProperty(QTextFormat::FontFamily);
            f.setProperty(tp::ThemeFont, family == QLatin1String("+Heading") ? QStringLiteral("major") : QStringLiteral("minor"));
        } else {
            f.setFontFamilies({family});
            f.clearProperty(tp::ThemeFont);
        }
    });
}

void setFontSize(WriteDoc &doc, QTextCursor &c, double points)
{
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    points = std::clamp(points, 1.0, 1638.0);
    changeCharFormat(doc, c, [points](QTextCharFormat &f) { f.setFontPointSize(points); });
}

void changeFontSize(WriteDoc &doc, QTextCursor &c, int steps)
{
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    static const double sizes[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 10.5, 11, 12, 14, 16, 18, 20, 22, 24, 26, 28, 36, 48, 72, 80, 96, 120, 144, 200, 300, 500, 1000, 1638};
    const double now = typingFormat(c).fontPointSize() > 0 ? typingFormat(c).fontPointSize() : 11;
    double target = now;
    if (steps > 0) {
        for (double s : sizes)
            if (s > now + 0.01) {
                target = s;
                break;
            }
    } else {
        for (int i = int(sizeof sizes / sizeof *sizes) - 1; i >= 0; --i)
            if (sizes[i] < now - 0.01) {
                target = sizes[i];
                break;
            }
    }
    setFontSize(doc, c, target);
}

void setTextColor(WriteDoc &doc, QTextCursor &c, const QColor &color)
{
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    changeCharFormat(doc, c, [color](QTextCharFormat &f) {
        f.clearProperty(prop::ColorAttrs);
        f.clearProperty(prop::ColorAttrsRgb);
        if (color.isValid()) {
            f.setForeground(QBrush(color));
            f.setProperty(tp::ColorRefP, ColorRef::rgb(color).toString());
        } else {
            f.clearProperty(QTextFormat::ForegroundBrush);
            f.clearProperty(tp::ColorRefP);
        }
    });
}

void setTextColorRef(WriteDoc &doc, QTextCursor &c, const ColorRef &ref)
{
    const QColor plain = ref.isNone() ? QColor() : ref.resolve(doc.flow().env.colors);
    // (the palette's slots, in the order of the scheme: the main text color, five accents, and the two link colors)
    static const char *const names[] = {"text1", "accent1", "accent2", "accent3", "accent4", "accent5", "hyperlink", "followedHyperlink"};
    static_assert(sizeof names / sizeof *names == SlotCount, "a name for every slot of a color scheme");
    if (ref.kind() != ColorRef::Scheme || ref.slot() < 0 || ref.slot() >= SlotCount) return setTextColor(doc, c, plain);
    const QString name = QLatin1String(names[ref.slot()]);
    const QString tint = ref.lighten() > 0 ? themeTintHex(100 - ref.lighten()) : QString(), shade = ref.darken() > 0 && ref.lighten() <= 0 ? themeTintHex(100 - ref.darken()) : QString();
    QColor shown;   // (the file format's color for the reference: the one drawn, saved as the plain value, and read back by any program)
    if (!themeColorOf(doc, name, tint, shade, &shown)) return setTextColor(doc, c, plain);
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    changeCharFormat(doc, c, [&](QTextCharFormat &f) {
        f.setForeground(QBrush(shown));
        f.setProperty(tp::ColorRefP, ColorRef::rgb(shown).toString());
        f.setProperty(prop::ColorAttrs, name + QLatin1Char(';') + tint + QLatin1Char(';') + shade);
        f.setProperty(prop::ColorAttrsRgb, shown.name(QColor::HexRgb).mid(1).toUpper());
    });
}

void setHighlight(WriteDoc &doc, QTextCursor &c, const QString &name)
{
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    changeCharFormat(doc, c, [name](QTextCharFormat &f) {
        if (name.isEmpty()) f.clearProperty(tp::HighlightRefP);
        else f.setProperty(tp::HighlightRefP, ColorRef::rgb(highlightColor(name)).toString());
    });
}

namespace {

// The run properties a format keeps as written, less the ones that begin with `tag` (w:shd, w:bdr): a person's choice takes the place of the file's.
void dropKeptRunProperty(QTextCharFormat &f, const char *tag)
{
    if (!f.hasProperty(prop::RawRPr)) return;
    QVector<office::wml::RawChild> kept = unpackRaw(storedBytes(f, prop::RawRPr));
    for (int i = int(kept.size()) - 1; i >= 0; --i)
        if (kept.at(i).xml.startsWith(tag)) kept.removeAt(i);
    if (kept.isEmpty()) f.clearProperty(prop::RawRPr);
    else setStored(f, prop::RawRPr, packRaw(kept));
}

} // namespace

tp::ParaBox paragraphBoxAt(const QTextCursor &c)
{
    QTextCursor at(c);
    if (c.hasSelection()) at.setPosition(c.selectionStart());
    return tp::ParaBox::parse(at.blockFormat().stringProperty(tp::Borders));
}

// The children of a kept w:pBdr (its sides, each as written), or none when `xml` is not one.
static QVector<QPair<QByteArray, QByteArray>> boxSidesOf(const QByteArray &xml)
{
    QVector<QPair<QByteArray, QByteArray>> out;
    int at = xml.indexOf('>');
    if (!xml.startsWith("<w:pBdr") || at < 0 || xml.at(at - 1) == '/') return out;
    ++at;
    while (at < xml.size() && out.size() < 16) {
        while (at < xml.size() && xml.at(at) != '<') ++at;
        if (at >= xml.size() || xml.mid(at, 2) == "</") break;
        const int end = xml.indexOf('>', at);
        if (end < 0) break;
        int nameEnd = at + 1;
        while (nameEnd < end && xml.at(nameEnd) != ' ' && xml.at(nameEnd) != '/') ++nameEnd;
        const QByteArray name = xml.mid(at + 1, nameEnd - at - 1);
        int stop = end + 1;
        if (xml.at(end - 1) != '/') {
            const int close = xml.indexOf("</" + name + ">", end);
            if (close < 0) break;
            stop = close + int(name.size()) + 3;
        }
        out.push_back({name.mid(name.indexOf(':') + 1), xml.mid(at, stop - at)});
        at = stop;
    }
    return out;
}

QVector<tp::ParaBox> paragraphBoxesOf(const QTextCursor &c)
{
    QVector<tp::ParaBox> out;
    for (const QTextBlock &b : selectedBlocks(c)) out.push_back(tp::ParaBox::parse(b.blockFormat().stringProperty(tp::Borders)));
    return out;
}

void setBoxOn(QTextBlockFormat &bf, const tp::ParaBox &box, int parts, const tp::ParaBox &inherited)
{
    tp::ParaBox now = tp::ParaBox::parse(bf.stringProperty(tp::Borders));
    // (Only what differs from the paragraph's box is set: a side the person left alone stays as the file had it.)
    int changed = 0;
    if ((parts & boxpart::Top) && !(now.top == box.top)) changed |= boxpart::Top;
    if ((parts & boxpart::Left) && !(now.left == box.left)) changed |= boxpart::Left;
    if ((parts & boxpart::Bottom) && !(now.bottom == box.bottom)) changed |= boxpart::Bottom;
    if ((parts & boxpart::Right) && !(now.right == box.right)) changed |= boxpart::Right;
    if ((parts & boxpart::Between) && !(now.between == box.between)) changed |= boxpart::Between;
    if ((parts & boxpart::Fill) && !(now.fill == box.fill)) changed |= boxpart::Fill;
    if (!changed) return;
    if (changed & boxpart::Top) now.top = box.top;
    if (changed & boxpart::Left) now.left = box.left;
    if (changed & boxpart::Bottom) now.bottom = box.bottom;
    if (changed & boxpart::Right) now.right = box.right;
    if (changed & boxpart::Between) now.between = box.between;
    if (changed & boxpart::Fill) now.fill = box.fill;
    if (now.any()) bf.setProperty(tp::Borders, now.spec());
    else bf.clearProperty(tp::Borders);
    // (A line or fill taken off is written only where a style gives one that has to be overridden; else the paragraph has nothing of its own there.)
    int own = bf.intProperty(prop::BoxOwn) | changed, overridden = 0;
    const struct { int part; const tp::BoxSide &side, &style; } sides[] = {{boxpart::Top, now.top, inherited.top},       {boxpart::Left, now.left, inherited.left}, {boxpart::Bottom, now.bottom, inherited.bottom},
                                                                            {boxpart::Right, now.right, inherited.right}, {boxpart::Between, now.between, inherited.between}};
    for (const auto &x : sides)
        if ((changed & x.part) && !x.side.visible()) {
            if (x.style.visible()) overridden |= x.part;
            else own &= ~x.part;
        }
    if ((changed & boxpart::Fill) && !now.fill.isValid()) {
        if (inherited.fill.isValid()) overridden |= boxpart::Fill;
        else own &= ~boxpart::Fill;
    }
    if (own) bf.setProperty(prop::BoxOwn, own);
    else bf.clearProperty(prop::BoxOwn);
    if (!bf.hasProperty(prop::RawPPr)) return;
    QVector<office::wml::RawChild> kept = unpackRaw(storedBytes(bf, prop::RawPPr));
    for (int i = 0; i < kept.size(); ++i) {
        if (kept.at(i).xml.startsWith("<w:shd") && (changed & boxpart::Fill)) {
            kept.removeAt(i--);   // (the fill is written again from the box)
            continue;
        }
        if (!kept.at(i).xml.startsWith("<w:pBdr") || !(changed & boxpart::Lines)) continue;
        // The sides the person set are written over, in the order the schema has them; the others stay as written (their line style, theme color, bar).
        static const struct { const char *name, *other; int part; } order[] = {{"top", "", boxpart::Top}, {"left", "start", boxpart::Left}, {"bottom", "", boxpart::Bottom}, {"right", "end", boxpart::Right},
                                                                                  {"between", "", boxpart::Between}};
        const QVector<QPair<QByteArray, QByteArray>> sides = boxSidesOf(kept.at(i).xml);
        QByteArray x = "<w:pBdr>";
        for (const auto &o : order) {
            const tp::BoxSide &side = o.part == boxpart::Top ? now.top : o.part == boxpart::Left ? now.left : o.part == boxpart::Bottom ? now.bottom : o.part == boxpart::Right ? now.right : now.between;
            if (changed & o.part) {
                if (side.visible() || (overridden & o.part)) x += boxSideXml(o.name, side);
                continue;
            }
            for (const auto &c : sides)
                if (c.first == o.name || c.first == o.other) x += c.second;
        }
        for (const auto &c : sides)   // (the bar, and what else the box had)
            if (c.first != "top" && c.first != "left" && c.first != "start" && c.first != "bottom" && c.first != "right" && c.first != "end" && c.first != "between") x += c.second;
        if (x == "<w:pBdr>") {   // (no side left)
            kept.removeAt(i--);
            continue;
        }
        kept[i].xml = x + "</w:pBdr>";
    }
    if (kept.isEmpty()) bf.clearProperty(prop::RawPPr);
    else setStored(bf, prop::RawPPr, packRaw(kept));
}

void setParagraphBox(WriteDoc &doc, QTextCursor &c, const tp::ParaBox &box, int parts)
{
    changeBlockFormat(doc, c, [&](QTextBlockFormat &bf) {
        // (What the paragraph's style gives it: a line or fill the person takes off has to be written over it.)
        const QString style = bf.stringProperty(tp::StyleName).isEmpty() ? doc.defaultParagraphStyle() : bf.stringProperty(tp::StyleName);
        setBoxOn(bf, box, parts, boxOf(doc.baselineParagraph(style, 0, 0)));
    });
}

void setCharShading(WriteDoc &doc, QTextCursor &c, const QColor &color)
{
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    changeCharFormat(doc, c, [color](QTextCharFormat &f) {
        const QString shade = f.stringProperty(prop::CharShade);
        dropKeptRunProperty(f, "<w:shd");
        // (The color behind the letters is the shading's, unless a highlight has taken its place.)
        if (!shade.isEmpty() && f.stringProperty(tp::HighlightRefP) == ColorRef::rgb(QColor(QLatin1Char('#') + shade)).toString()) f.clearProperty(tp::HighlightRefP);
        if (!color.isValid()) {
            f.clearProperty(prop::CharShade);
            return;
        }
        f.setProperty(prop::CharShade, color.name(QColor::HexRgb).mid(1).toUpper());
        if (!f.hasProperty(tp::HighlightRefP)) f.setProperty(tp::HighlightRefP, ColorRef::rgb(color).toString());
    });
}

void setCharBorder(WriteDoc &doc, QTextCursor &c, bool on)
{
    setCharToggle(doc, c, CharToggle::Border, on);
}

namespace {

// Properties of a character format that a character style or a paragraph style gives, and so are told apart from what the text says.
const int kStyleDriven[] = {QTextFormat::FontFamilies,   QTextFormat::FontPointSize,    QTextFormat::FontWeight,   QTextFormat::FontItalic,   QTextFormat::TextUnderlineStyle,
                            QTextFormat::FontStrikeOut,  QTextFormat::ForegroundBrush,  QTextFormat::FontCapitalization, QTextFormat::TextVerticalAlignment,
                            QTextFormat::FontLetterSpacing, QTextFormat::FontLetterSpacingType, QTextFormat::FontStretch, QTextFormat::TextUnderlineColor,
                            tp::ThemeFont, tp::ColorRefP, tp::HighlightRefP, tp::UnderlineKind, prop::UnderlineAttrs, prop::ColorAttrs, prop::ColorAttrsRgb, prop::DoubleStrike, tp::HiddenText, prop::Raised, tp::NoProof, tp::Language};

// The format with what `was` gave it (and it still has) taken for what `now` gives.
QTextCharFormat restyled(const QTextCharFormat &f, const QTextCharFormat &was, const QTextCharFormat &now)
{
    QTextCharFormat out = f;
    for (int key : kStyleDriven) {
        if (f.property(key) != was.property(key)) continue;   // the text says this itself
        if (now.hasProperty(key)) out.setProperty(key, now.property(key));
        else out.clearProperty(key);
    }
    return out;
}

} // namespace

void clearFormatting(WriteDoc &doc, QTextCursor &c)
{
    if (doc.numberSelection().numId > 0 && !numberedParagraphs(doc).isEmpty()) {   // (numbers are picked: Clear takes away what the numbers say of their own look, and touches nothing else)
        if (!doc.formattingLimited()) changeNumbersLook(doc, {}, true);
        else doc.noteFormattingRefused();
        return;
    }
    const NoteScopeGuard scopeGuard(doc, c);
    const AutoRedefineOff noAutoUpdate;
    if (!intoBody(c)) return;
    if (!contentControlsAllowFormat(c.document(), c.hasSelection() ? c.selectionStart() : c.block().position(), c.hasSelection() ? c.selectionEnd() : c.block().position() + c.block().length() - 1)) return;
    c.beginEditBlock();
    applyParagraphStyle(doc, c, doc.defaultParagraphStyle());
    const QTextCharFormat base = doc.styleCharFormat(doc.defaultParagraphStyle());
    changeCharFormat(doc, c, [&](QTextCharFormat &f) {
        QTextCharFormat nf = base;
        // What makes the text a piece kept as XML, and what the file says besides, stays.
        // (And the language the run states, which the file keeps: spelling follows what the file says.)
        for (int key : {int(prop::Atom), int(tp::Field), int(prop::RawRPr), int(tp::Language), int(tp::NoteMarkCustom)})
            if (f.hasProperty(key)) nf.setProperty(key, f.property(key));
        // (And text a tracked change deleted stays deleted, hidden from the lines: the format says whether the style hides it itself.)
        if (f.hasProperty(prop::TrackedDeleted)) {
            nf.setProperty(prop::TrackedDeleted, nf.boolProperty(tp::HiddenText) ? prop::HiddenAlready : prop::HiddenByDeletion);
            nf.setProperty(tp::HiddenText, true);
        }
        f = nf;
    });
    c.endEditBlock();
}

// ---- paragraphs

// Whether a paragraph is where a content control keeps its contents from being changed (the look of its paragraphs is part of them).
static bool paragraphKept(const QVector<std::pair<int, int>> &locked, const QTextBlock &b)
{
    return !locked.isEmpty() && overlapsRanges(locked, b.position(), b.position() + std::max(1, b.length() - 1));
}

void changeBlockFormat(WriteDoc &doc, QTextCursor &c, const std::function<void(QTextBlockFormat &)> &change, const QVector<std::pair<int, int>> *locked)
{
    const UntrackedNote untrackedNote(doc, c);
    if (doc.formattingLimited()) {
        doc.noteFormattingRefused();
        return;
    }
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    Q_UNUSED(doc);
    bool changedAny = false;
    const QVector<std::pair<int, int>> own = locked ? QVector<std::pair<int, int>>() : lockedContentRanges(c.document(), false);
    const QVector<std::pair<int, int>> &kept = locked ? *locked : own;
    c.beginEditBlock();
    for (const QTextBlock &b : selectedBlocks(c)) {
        if (isLocked(b) || paragraphKept(kept, b)) continue;
        QTextBlockFormat nf = b.blockFormat();
        const QTextBlockFormat was = nf;
        change(nf);
        if (nf != was && tracking(doc, c)) nf = withParagraphRecord(doc, was, nf);
        if (nf != was) {
            QTextCursor(b).setBlockFormat(nf);
            changedAny = true;
        }
    }
    if (changedAny) followAutoRedefine(doc, c);
    c.endEditBlock();
}

void setAlignment(WriteDoc &doc, QTextCursor &c, Qt::Alignment alignment, const QVector<std::pair<int, int>> *locked)
{
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    changeBlockFormat(doc, c, [alignment](QTextBlockFormat &bf) {
        bf.setAlignment(alignment);
        bf.clearProperty(prop::JcRaw);   // (a chosen alignment is the plain kind)
    }, locked);
}

static void setBlockList(WriteDoc &doc, QTextBlock block, int numId, int level, QTextList *join);

void changeIndent(WriteDoc &doc, QTextCursor &c, double points)
{
    const UntrackedNote untrackedNote(doc, !recordsParagraphs(doc, c));   // (a paragraph of a header, a footer, or a note is not recorded)
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    NumberGuard numbers(doc, c.document());
    ParagraphRecord record(doc, c);
    const QVector<std::pair<int, int>> kept = lockedContentRanges(c.document(), false);
    c.beginEditBlock();
    for (const QTextBlock &b : selectedBlocks(c)) {
        if (isLocked(b) || paragraphKept(kept, b)) continue;
        record.before(b);
        const QTextBlockFormat bf = b.blockFormat();
        if (bf.hasProperty(prop::NumId)) {
            const int level = std::clamp(bf.intProperty(prop::NumLevel) + (points > 0 ? 1 : -1), 0, 8);
            setBlockList(doc, b, bf.intProperty(prop::NumId), level, nullptr);
            continue;
        }
        QTextBlockFormat nf = bf;
        nf.setLeftMargin(std::max(0.0, bf.leftMargin() + points));
        if (nf != bf) QTextCursor(b).setBlockFormat(nf);
    }
    c.endEditBlock();
}

void setIndents(WriteDoc &doc, QTextCursor &c, double left, double right, double firstLine)
{
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    changeBlockFormat(doc, c, [&](QTextBlockFormat &bf) {
        bf.setLeftMargin(std::max(0.0, left));
        bf.setRightMargin(std::max(0.0, right));
        bf.setTextIndent(firstLine);
    });
}

namespace {
// What the paragraph's spacing says on one side that a measure set by a person replaces: that the spacing is automatic, and a number of lines.
void dropSpacingAttributes(QTextBlockFormat &bf, const char *side)
{
    if (!bf.hasProperty(prop::SpacingAttrs)) return;
    QByteArray attrs = storedBytes(bf, prop::SpacingAttrs);
    for (const char *suffix : {"Autospacing", "Lines"}) {
        const QByteArray name = QByteArray(" w:") + side + suffix + "=\"";
        for (int at = attrs.indexOf(name); at >= 0; at = attrs.indexOf(name)) {
            const int end = attrs.indexOf('"', at + name.size());
            if (end < 0) break;
            attrs.remove(at, end + 1 - at);
        }
    }
    if (attrs.isEmpty()) bf.clearProperty(prop::SpacingAttrs);
    else setStored(bf, prop::SpacingAttrs, attrs);
}
} // namespace

void setSpaceBefore(QTextBlockFormat &bf, double points)
{
    bf.setTopMargin(std::max(0.0, points));
    bf.clearProperty(tp::SpaceBeforeAuto);
    dropSpacingAttributes(bf, "before");
}

void setSpaceAfter(QTextBlockFormat &bf, double points)
{
    bf.setBottomMargin(std::max(0.0, points));
    bf.clearProperty(tp::SpaceAfterAuto);
    dropSpacingAttributes(bf, "after");
}

void setSpacing(WriteDoc &doc, QTextCursor &c, double before, double after)
{
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    changeBlockFormat(doc, c, [&](QTextBlockFormat &bf) {
        setSpaceBefore(bf, before);
        setSpaceAfter(bf, after);
    });
}

void setLineSpacing(WriteDoc &doc, QTextCursor &c, QTextBlockFormat::LineHeightTypes type, double value)
{
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    changeBlockFormat(doc, c, [&](QTextBlockFormat &bf) {
        if (type == QTextBlockFormat::ProportionalHeight) bf.setLineHeight(std::max(0.1, value) * 100.0, type);
        else bf.setLineHeight(std::max(0.1, value), type);
    });
}

// ---- lists

ListKind listKindOf(const WriteDoc &doc, const QTextBlock &block)
{
    const QTextBlockFormat bf = block.blockFormat();
    if (!bf.hasProperty(prop::NumId)) return ListKind::None;
    const Level *l = doc.numbering().levelOf(bf.intProperty(prop::NumId), bf.intProperty(prop::NumLevel));
    if (!l) return ListKind::None;
    const QString fmt = l->numFmt;
    return fmt == QLatin1String("bullet") || fmt == QLatin1String("none") ? ListKind::Bullets : ListKind::Numbers;
}

// Makes the paragraph an item of the list of that definition and level, in `join` (null: the nearest list before it that is the same, else
// a new one).
static void setBlockList(WriteDoc &doc, QTextBlock block, int numId, int level, QTextList *join)
{
    level = std::clamp(level, 0, std::max(0, doc.deepestLevel(numId)));   // (a definition may have fewer than nine levels)
    const QTextListFormat lf = doc.listFormat(numId, level);
    if (!join) {
        for (QTextBlock p = block.previous(); p.isValid(); p = p.previous()) {
            const QTextBlockFormat pf = p.blockFormat();
            if (!pf.hasProperty(prop::NumId) || pf.intProperty(prop::NumId) != numId) continue;
            const int pl = pf.intProperty(prop::NumLevel);
            if (pl < level) break;
            if (pl == level && p.textList()) {
                join = p.textList();
                break;
            }
        }
    }
    const int indentBefore = block.blockFormat().indent();
    if (QTextList *old = block.textList()) old->remove(block);   // (Qt adds the list's indent step to the paragraph's own when it takes it out)
    QTextBlockFormat nf = block.blockFormat();
    nf.setObjectIndex(-1);
    nf.setProperty(prop::NumId, numId);
    nf.setProperty(prop::NumLevel, level);
    nf.clearProperty(tp::BulletChar);
    const ParaProps indents = doc.levelParagraph(numId, level);
    nf.setLeftMargin(indents.indLeft.value_or(0) / 20.0);
    nf.setTextIndent(indents.indFirst.value_or(0) / 20.0);
    QTextCursor t(block);
    t.setBlockFormat(nf);
    if (join) join->add(block);
    else t.createList(lf);
    // (The editor of a text box lays the words out by Qt's own rules, which add a block's indent step to its list's: a paragraph moved to a new list must not be left one step further in.)
    if (const QTextDocument *d = block.document(); d != doc.story() && !doc.isSideStory(d) && t.blockFormat().indent() != indentBefore) {
        QTextBlockFormat same = t.blockFormat();
        same.setIndent(indentBefore);
        t.setBlockFormat(same);
    }
}

QVector<QTextBlock> numberedParagraphs(WriteDoc &doc)
{
    QVector<QTextBlock> out;
    const WriteDoc::NumberSelection pick = doc.numberSelection();
    if (pick.numId <= 0) return out;
    for (QTextBlock b = doc.numberStory()->begin(); b.isValid(); b = b.next()) {
        const QTextBlockFormat bf = b.blockFormat();
        if (!isLocked(b) && bf.hasProperty(prop::NumId) && bf.intProperty(prop::NumId) == pick.numId && std::clamp(bf.intProperty(prop::NumLevel), 0, 8) == pick.level) out.push_back(b);
    }
    if (out.isEmpty()) doc.clearNumberSelection();
    return out;
}

QTextCharFormat numbersLook(const WriteDoc &doc)
{
    const WriteDoc::NumberSelection pick = doc.numberSelection();
    QTextCharFormat look;
    const Level *l = doc.numbering().levelOf(pick.numId, pick.level);
    for (QTextBlock b = doc.numberStory()->begin(); b.isValid(); b = b.next()) {
        const QTextBlockFormat bf = b.blockFormat();
        if (bf.hasProperty(prop::NumId) && bf.intProperty(prop::NumId) == pick.numId && std::clamp(bf.intProperty(prop::NumLevel), 0, 8) == pick.level) {
            look = markFormat(b);
            break;
        }
    }
    if (l) look.merge(charFormatOf(l->rPr, doc.theme()));
    return look;
}

void changeNumbersLook(WriteDoc &doc, const std::function<void(QTextCharFormat &)> &change, bool clear)
{
    const WriteDoc::NumberSelection pick = doc.numberSelection();
    const UntrackedNote untrackedNote(doc);   // (numbering is not recorded as a tracked change yet)
    const QVector<QTextBlock> items = numberedParagraphs(doc);
    if (items.isEmpty()) return;
    const QTextCharFormat before = numbersLook(doc);
    QTextCharFormat after = before;
    if (!clear) change(after);
    if (!clear && after == before) return;   // (as asked already: no step)
    const RunProps was = runPropsOf(before);
    RunProps now = runPropsOf(after);
    // (A theme font is named by its place in the theme and by the face, which the numbers' drawing reads.)
    if (now.fonts && now.fonts->ascii.isEmpty()) now.fonts->ascii = now.fonts->hAnsi = now.fonts->asciiTheme.startsWith(QLatin1String("major")) ? doc.flow().env.fonts.heading : doc.flow().env.fonts.body;
    const bool numbered = listKindOf(doc, items.first()) == ListKind::Numbers;
    AbstractNum def = listDefinitionAt(doc, items.first(), numbered);
    Level &level = def.levels[pick.level];
    if (clear) level.rPr = RunProps();   // (the numbers' own look goes: they are as their paragraph's mark has them)
    else level.rPr.overlay(now.differences(was));
    if (const Level *old = doc.numbering().levelOf(pick.numId, pick.level); old && old->rPr == level.rPr) return;   // (nothing the level says changed)
    QTextDocument *story = doc.numberStory();
    QTextCursor edit(story);
    // (The words of a text box are typed in a story of their own, with no history of the document's: the editor's own undo takes the whole change, the renumbering too, as one step.)
    struct OuterStep {
        QTextCursor c;
        bool on;
        ~OuterStep()
        {
            if (on) c.endEditBlock();
        }
    } outer{QTextCursor(story), story != doc.story() && !doc.isSideStory(story)};
    if (outer.on) outer.c.beginEditBlock();
    NumberGuard numbers(doc, story);
    doc.setNumbersOwnEdit(true);   // (the step this makes keeps them picked: it may be added when an outer edit block ends)
    edit.beginEditBlock();
    const int numId = doc.listLike(pick.numId, def);
    // Every paragraph of the old list moves to the new, at its own level, in order (the list's numbers go on as they did).
    QVector<QTextBlock> all;
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
        if (b.blockFormat().hasProperty(prop::NumId) && b.blockFormat().intProperty(prop::NumId) == pick.numId && !isLocked(b)) all.push_back(b);
    // A paragraph style that numbers by the old list now names the new (a paragraph given the style later joins the same list, with the new look).
    QVector<office::wml::Style> linked;
    for (const office::wml::Style &s : std::as_const(doc.styleSheet().styles))
        if (s.type == QLatin1String("paragraph") && s.pPr.numId == pick.numId) linked.push_back(s);
    for (office::wml::Style s : std::as_const(linked)) {
        s.pPr.numId = numId;
        s.raw.clear();
        doc.putStyle(s);
    }
    for (const QTextBlock &b : std::as_const(all)) setBlockList(doc, b, numId, b.blockFormat().intProperty(prop::NumLevel), nullptr);
    if (!linked.isEmpty()) doc.markStyleStep();
    edit.endEditBlock();
    if (!linked.isEmpty()) doc.settleStyleEdit();
    doc.selectNumbers(numId, pick.level, story);
    if (outer.on) doc.setNumbersOwnEdit(false);   // (no step of the document's history is made here to use it up)
}

bool putBlockInList(WriteDoc &doc, QTextBlock block, int numId, int level)
{
    if (numId <= 0 || doc.deepestLevel(numId) < 0) return false;
    setBlockList(doc, block, numId, level, nullptr);
    return true;
}

void takeBlockOutOfList(WriteDoc &doc, QTextBlock block) { removeFromList(doc, block); }

void toggleList(WriteDoc &doc, QTextCursor &c, bool numbered)
{
    setList(doc, c, numbered, std::nullopt);
}

void setList(WriteDoc &doc, QTextCursor &c, bool numbered, std::optional<bool> on, ListJoin *joined)
{
    const UntrackedNote untrackedNote(doc, !recordsParagraphs(doc, c));   // (a paragraph of a header, a footer, or a note is not recorded)
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    NumberGuard numbers(doc, c.document());
    ParagraphRecord record(doc, c);
    const QVector<QTextBlock> blocks = selectedBlocks(c);
    const ListKind want = numbered ? ListKind::Numbers : ListKind::Bullets;
    bool all = true, any = false;
    for (const QTextBlock &b : blocks) {
        if (isLocked(b)) continue;
        any = true;
        all = all && listKindOf(doc, b) == want;
    }
    if (!any) return;
    if (on && *on && all) {   // (already as asked: the selections after it join its list)
        if (joined && joined->numId == 0)
            for (const QTextBlock &b : blocks)
                if (!isLocked(b)) {
                    joined->numId = b.blockFormat().intProperty(prop::NumId);
                    joined->level = b.blockFormat().intProperty(prop::NumLevel);
                    break;
                }
        return;
    }
    if (on && !*on) {   // (taken off: the paragraphs that have this kind of list lose it, and no other does)
        bool some = false;
        for (const QTextBlock &b : blocks) some = some || (!isLocked(b) && listKindOf(doc, b) == want);
        if (!some) return;
        c.beginEditBlock();
        for (const QTextBlock &b : blocks)
            if (!isLocked(b) && listKindOf(doc, b) == want) {
                record.before(b);
                removeFromList(doc, b);
            }
        c.endEditBlock();
        return;
    }
    c.beginEditBlock();
    if (all) {
        for (const QTextBlock &b : blocks)
            if (!isLocked(b)) {
                record.before(b);
                removeFromList(doc, b);
            }
        c.endEditBlock();
        return;
    }
    // Joins the list just before, if it is of this kind; else starts one.
    int numId = 0, level = 0;
    const QTextBlock before = blocks.first().previous();
    if (joined && joined->numId > 0) {
        numId = joined->numId;
        level = joined->level;
    } else if (before.isValid() && listKindOf(doc, before) == want) {
        numId = before.blockFormat().intProperty(prop::NumId);
        level = before.blockFormat().intProperty(prop::NumLevel);
    } else {
        numId = doc.newListInstance(numbered);
    }
    if (joined && joined->numId == 0) *joined = ListJoin{numId, level};
    QTextList *list = nullptr;
    for (const QTextBlock &b : blocks) {
        if (isLocked(b)) continue;
        // (Joined to the list of another selection, an item of this kind keeps its level.)
        const int at = joined && listKindOf(doc, b) == want ? b.blockFormat().intProperty(prop::NumLevel) : level;
        record.before(b);
        setBlockList(doc, b, numId, at, list);
        list = b.textList();
    }
    c.endEditBlock();
}

// ---- list setup: the gallery entries, the levels, and the numbering values

using office::wml::AbstractNum;
using office::wml::Level;

static bool inListNow(const WriteDoc &doc, const QTextBlock &b)
{
    const QTextBlockFormat bf = b.blockFormat();
    return bf.hasProperty(prop::NumId) && doc.numbering().levelOf(bf.intProperty(prop::NumId), bf.intProperty(prop::NumLevel));
}

AbstractNum listDefinitionAt(const WriteDoc &doc, const QTextBlock &block, bool numbers)
{
    if (inListNow(doc, block))
        if (const AbstractNum *a = doc.numbering().abstractOf(block.blockFormat().intProperty(prop::NumId))) {
            AbstractNum def = *a;
            const int numId = block.blockFormat().intProperty(prop::NumId);
            const AbstractNum plain = plainListDefinition(numbers);
            for (int i = 0; i < 9; ++i) {
                // (a level the id writes out itself comes over the definition's: the copy says what the list says)
                if (const Level *own = doc.numbering().levelOf(numId, i)) def.levels[i] = *own;
                if (!def.levels[i].present) def.levels[i] = plain.levels[i];
            }
            return def;
        }
    return plainListDefinition(numbers);
}

void clearList(WriteDoc &doc, QTextCursor &c)
{
    const UntrackedNote untrackedNote(doc, !recordsParagraphs(doc, c));   // (a paragraph of a header, a footer, or a note is not recorded)
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    NumberGuard numbers(doc, c.document());
    ParagraphRecord record(doc, c);
    c.beginEditBlock();
    for (const QTextBlock &b : selectedBlocks(c))
        if (!isLocked(b) && b.blockFormat().hasProperty(prop::NumId)) {
            record.before(b);
            removeFromList(doc, b);
        }
    c.endEditBlock();
}

void applyListLevel(WriteDoc &doc, QTextCursor &c, const Level &spec)
{
    const UntrackedNote untrackedNote(doc, !recordsParagraphs(doc, c));   // (a paragraph of a header, a footer, or a note is not recorded)
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    QVector<QTextBlock> blocks;
    for (const QTextBlock &b : selectedBlocks(c))
        if (!isLocked(b)) blocks.push_back(b);
    if (blocks.isEmpty()) return;
    NumberGuard numbers(doc, c.document());
    ParagraphRecord record(doc, c);
    const bool numbered = spec.numFmt != QLatin1String("bullet") && spec.numFmt != QLatin1String("none");
    c.beginEditBlock();
    const QTextBlock before = blocks.first().previous();
    QHash<QString, int> made;
    for (const QTextBlock &b : std::as_const(blocks)) {
        const bool inList = inListNow(doc, b);
        const int level = inList ? std::clamp(b.blockFormat().intProperty(prop::NumLevel), 0, 8) : 0;
        AbstractNum def = listDefinitionAt(doc, b, numbered);
        Level l = spec;
        l.present = true;
        l.pPr = def.levels[level].pPr;
        if (numbered) l.text.replace(QLatin1String("%1"), QStringLiteral("%") + QString::number(level + 1));
        def.levels[level] = l;
        const QString key = definitionSignature(def) + QLatin1Char('@') + QString::number(level);
        int numId = made.value(key);
        if (!numId) {
            if (!numbered) {
                numId = doc.listFor(def, false);
            } else {
                // A list of the same kind just above goes on; else the numbers begin at the start.
                if (before.isValid() && inListNow(doc, before))
                    if (const AbstractNum *a = doc.numbering().abstractOf(before.blockFormat().intProperty(prop::NumId)); a && definitionSignature(*a) == definitionSignature(def))
                        numId = before.blockFormat().intProperty(prop::NumId);
                if (!numId) numId = doc.listFor(def, true, level, spec.start, inList ? b.blockFormat().intProperty(prop::NumId) : 0);
            }
            made.insert(key, numId);
        }
        record.before(b);
        setBlockList(doc, b, numId, level, nullptr);
    }
    c.endEditBlock();
}

void applyMultilevelList(WriteDoc &doc, QTextCursor &c, const AbstractNum &def)
{
    // (A level that is linked to a style changes that style, which is not recorded: such a list is made as it is with Track Changes off, and says so.)
    bool linkedStyle = false;
    for (const Level &l : def.levels) linkedStyle = linkedStyle || !l.pStyle.isEmpty();
    const UntrackedNote untrackedNote(doc, linkedStyle || !recordsParagraphs(doc, c));
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    QVector<QTextBlock> blocks;
    for (const QTextBlock &b : selectedBlocks(c))
        if (!isLocked(b)) blocks.push_back(b);
    if (blocks.isEmpty()) return;
    NumberGuard numbers(doc, c.document());
    ParagraphRecord record(doc, c, !linkedStyle);
    c.beginEditBlock();
    int numId = 0;
    const QTextBlock before = blocks.first().previous();
    if (before.isValid() && inListNow(doc, before))
        if (const AbstractNum *a = doc.numbering().abstractOf(before.blockFormat().intProperty(prop::NumId)); a && definitionSignature(*a) == definitionSignature(def))
            numId = before.blockFormat().intProperty(prop::NumId);
    if (!numId) numId = doc.listFor(def, true, 0, def.levels[0].start);
    // A level linked to a style numbers the paragraphs of that style, in the style itself and in the paragraphs that have it now.
    QHash<QString, int> linked;
    for (int i = 0; i < 9; ++i) {
        const QString id = def.levels[i].pStyle;
        if (id.isEmpty() || linked.contains(id) || !doc.ensureStyle(id)) continue;
        office::wml::Style s = *doc.styleSheet().find(id);
        s.pPr.numId = numId;
        s.pPr.ilvl = i;
        s.raw.clear();
        doc.putStyle(s);
        linked.insert(id, i);
    }
    for (const QTextBlock &b : std::as_const(blocks)) {
        const int own = inListNow(doc, b) ? std::clamp(b.blockFormat().intProperty(prop::NumLevel), 0, 8) : 0;
        record.before(b);
        setBlockList(doc, b, numId, linked.value(styleOf(b.blockFormat()), own), nullptr);
    }
    if (!linked.isEmpty()) {
        doc.markStyleStep();
        for (QTextBlock b = doc.story()->begin(); b.isValid(); b = b.next()) {
            const auto found = linked.constFind(styleOf(b.blockFormat()));
            if (found != linked.constEnd() && !isLocked(b) && !inListNow(doc, b)) setBlockList(doc, b, numId, found.value(), nullptr);
        }
    }
    c.endEditBlock();
    if (!linked.isEmpty()) doc.settleStyleEdit();
}

namespace {

// The numbering id of a list style's own list (its numbering style's numPr), 0 for none.
int listStyleNumId(const WriteDoc &doc, const QString &styleId)
{
    const office::wml::Style *s = doc.styleSheet().find(styleId);
    return s && s->pPr.numId ? *s->pPr.numId : 0;
}

// The paragraph styles the levels of `def` name are numbered by the list style's own list (as a multilevel list does for its own); those that were linked to it and are not now let it go.
// Returns each linked style's level.
QHash<QString, int> linkStylesToListStyle(WriteDoc &doc, const QString &styleId, const AbstractNum &def)
{
    QHash<QString, int> linked;
    const int numId = listStyleNumId(doc, styleId);
    if (numId <= 0) return linked;
    for (int i = 0; i < 9; ++i) {
        const QString id = def.levels[i].pStyle;
        if (id.isEmpty() || linked.contains(id) || !doc.ensureStyle(id)) continue;
        office::wml::Style s = *doc.styleSheet().find(id);
        if (s.pPr.numId != numId || s.pPr.ilvl != i) {
            s.pPr.numId = numId;
            s.pPr.ilvl = i;
            s.raw.clear();
            doc.putStyle(s);
        }
        linked.insert(id, i);
    }
    for (const office::wml::Style &s : std::as_const(doc.styleSheet().styles))
        if (s.type == QLatin1String("paragraph") && s.pPr.numId == numId && !linked.contains(s.id)) {
            office::wml::Style freed = s;
            freed.pPr.numId.reset();
            freed.pPr.ilvl.reset();
            freed.raw.clear();
            doc.putStyle(freed);
        }
    return linked;
}

// The paragraphs of the style: set again (so that they have the levels as they are now), and those of a linked paragraph style that are not in a list join the style's list.
void settleListStyleUsers(WriteDoc &doc, QTextDocument *story, int styleAbstract, const QHash<QString, int> &linked, int ownNumId)
{
    NumberGuard numbers(doc, story);
    QTextCursor edit(story);
    edit.beginEditBlock();
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next()) {
        if (isLocked(b)) continue;
        if (inListNow(doc, b)) {
            const int numId = b.blockFormat().intProperty(prop::NumId);
            if (doc.numbering().definitionOf(numId) == styleAbstract) setBlockList(doc, b, numId, b.blockFormat().intProperty(prop::NumLevel), nullptr);
        } else if (story == doc.story()) {
            const auto found = linked.constFind(styleOf(b.blockFormat()));
            if (found != linked.constEnd() && ownNumId > 0) setBlockList(doc, b, ownNumId, found.value(), nullptr);
        }
    }
    edit.endEditBlock();
}

// Whether a list style can be given to what the cursor selects: it is in the text, and a paragraph of it is not locked.
bool listStyleCanApply(WriteDoc &doc, QTextCursor &c)
{
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return false;
    for (const QTextBlock &b : selectedBlocks(c))
        if (!isLocked(b)) return true;
    return false;
}

} // namespace

QString saveListStyle(WriteDoc &doc, const QString &name, const AbstractNum &def, QString *problem)
{
    const QString trimmed = name.trimmed();
    QString why = styleNameProblem(doc, trimmed);
    if (why.isEmpty() && doc.numbering().styleCarriers().size() >= office::wml::kMostListStyles) why = QCoreApplication::translate("jp::write::Styles", "The document has too many list styles.");
    if (!why.isEmpty()) {
        if (problem) *problem = why;
        return {};
    }
    QTextCursor edit(doc.story());
    edit.beginEditBlock();
    const QString id = doc.saveListStyle(trimmed, def);
    if (!id.isEmpty()) {
        const QHash<QString, int> linked = linkStylesToListStyle(doc, id, def);
        if (!linked.isEmpty())
            for (const WriteDoc::ListStyleEntry &e : doc.listStyleEntries())
                if (e.id == id) settleListStyleUsers(doc, doc.story(), e.abstractId, linked, listStyleNumId(doc, id));
    }
    doc.markStyleStep();
    edit.endEditBlock();
    if (!doc.settleStyleEdit()) return {};
    return id;
}

bool applyListStyle(WriteDoc &doc, QTextCursor &c, const QString &styleId)
{
    if (!listStyleCanApply(doc, c)) return false;
    const UntrackedNote untrackedNote(doc, !recordsParagraphs(doc, c));   // (a paragraph of a header, a footer, or a note is not recorded)
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return false;
    QVector<QTextBlock> blocks;
    for (const QTextBlock &b : selectedBlocks(c))
        if (!isLocked(b)) blocks.push_back(b);
    int styleAbstract = -1;
    for (const WriteDoc::ListStyleEntry &e : doc.listStyleEntries())
        if (e.id == styleId) styleAbstract = e.abstractId;
    if (styleAbstract < 0) return false;
    NumberGuard numbers(doc, c.document());
    ParagraphRecord record(doc, c);
    c.beginEditBlock();
    int numId = 0;
    const QTextBlock before = blocks.first().previous();
    if (before.isValid() && inListNow(doc, before))
        if (doc.numbering().definitionOf(before.blockFormat().intProperty(prop::NumId)) == styleAbstract) numId = before.blockFormat().intProperty(prop::NumId);
    if (!numId) numId = doc.numberingIdForListStyle(styleId, true);
    for (const QTextBlock &b : std::as_const(blocks)) {
        const int own = inListNow(doc, b) ? std::clamp(b.blockFormat().intProperty(prop::NumLevel), 0, 8) : 0;
        record.before(b);
        setBlockList(doc, b, numId, own, nullptr);
    }
    doc.markStyleStep();
    c.endEditBlock();
    record.finish();
    doc.settleStyleEdit();
    return true;
}

QString saveAndApplyListStyle(WriteDoc &doc, QTextCursor &c, const QString &name, const AbstractNum &def, QString *problem)
{
    if (!listStyleCanApply(doc, c)) {
        if (problem) *problem = QCoreApplication::translate("jp::write::Styles", "A list style can't be given to this text. No list style was saved.");
        return {};
    }
    // One step: the style and its use are taken back together.
    QTextCursor step(doc.story());
    step.beginEditBlock();
    const QString id = saveListStyle(doc, name, def, problem);
    const bool applied = !id.isEmpty() && applyListStyle(doc, c, id);
    step.endEditBlock();
    if (!id.isEmpty() && !applied) {
        doc.undo();
        if (problem) *problem = QCoreApplication::translate("jp::write::Styles", "A list style can't be given to this text. No list style was saved.");
        return {};
    }
    return id;
}

bool modifyListStyle(WriteDoc &doc, const QString &styleId, const AbstractNum &def)
{
    int styleAbstract = -1;
    for (const WriteDoc::ListStyleEntry &e : doc.listStyleEntries())
        if (e.id == styleId) styleAbstract = e.abstractId;
    if (styleAbstract < 0) return false;
    // The style and the text's paragraphs are one step of the text's history (the notes' paragraphs are steps of their own stories).
    QTextCursor edit(doc.story());
    edit.beginEditBlock();
    const bool done = doc.setListStyleDefinition(styleId, def);
    if (done) {
        const QHash<QString, int> linked = linkStylesToListStyle(doc, styleId, def);
        doc.markStyleStep();
        settleListStyleUsers(doc, doc.story(), styleAbstract, linked, listStyleNumId(doc, styleId));
    }
    edit.endEditBlock();
    if (!done) return false;
    // (The headers, footers, and notes; and the text boxes, whose paragraphs are the shapes' own stories.)
    QVector<QTextDocument *> others = doc.storiesWithChanges(true);
    for (const flow::FloatingObject &o : std::as_const(doc.flow().objects))
        if (o.story && !others.contains(o.story.get())) others.push_back(o.story.get());
    for (QTextDocument *story : std::as_const(others))
        if (story != doc.story()) settleListStyleUsers(doc, story, styleAbstract, QHash<QString, int>(), 0);
    return doc.settleStyleEdit();
}

bool deleteListStyle(WriteDoc &doc, const QString &styleId)
{
    QTextCursor edit(doc.story());
    edit.beginEditBlock();
    const bool done = doc.dropListStyle(styleId);
    if (done) doc.markStyleStep();
    edit.endEditBlock();
    return done && doc.settleStyleEdit();
}

void setListLevel(WriteDoc &doc, QTextCursor &c, int level)
{
    const UntrackedNote untrackedNote(doc, !recordsParagraphs(doc, c));   // (a paragraph of a header, a footer, or a note is not recorded)
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    NumberGuard numbers(doc, c.document());
    ParagraphRecord record(doc, c);
    c.beginEditBlock();
    for (const QTextBlock &b : selectedBlocks(c)) {
        if (isLocked(b) || !inListNow(doc, b)) continue;
        record.before(b);
        setBlockList(doc, b, b.blockFormat().intProperty(prop::NumId), std::clamp(level, 0, 8), nullptr);
    }
    c.endEditBlock();
}

bool setNumberingValue(WriteDoc &doc, QTextCursor &c, bool continuePrevious, std::optional<int> value)
{
    const UntrackedNote untrackedNote(doc);   // (every later item of the list moves to the new numbering: rejecting one record could only split the list, so none is made, and the document says so)
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return false;
    const QTextBlock first = selectedBlocks(c).first();
    if (isLocked(first) || !inListNow(doc, first)) return false;
    const int oldId = first.blockFormat().intProperty(prop::NumId), level = std::clamp(first.blockFormat().intProperty(prop::NumLevel), 0, 8);
    const int definition = doc.numbering().definitionOf(oldId);
    int numId = 0;
    if (continuePrevious && !value) {
        for (QTextBlock p = first.previous(); p.isValid() && !numId; p = p.previous())
            if (inListNow(doc, p) && p.blockFormat().intProperty(prop::NumId) != oldId && doc.numbering().definitionOf(p.blockFormat().intProperty(prop::NumId)) == definition)
                numId = p.blockFormat().intProperty(prop::NumId);
        if (!numId) return false;
    }
    NumberGuard numbers(doc, c.document());
    c.beginEditBlock();
    if (!numId) numId = doc.addNumberingId(definition, level, value.value_or(1));
    for (QTextBlock b = first; b.isValid(); b = b.next())
        if (!isLocked(b) && inListNow(doc, b) && b.blockFormat().intProperty(prop::NumId) == oldId) setBlockList(doc, b, numId, b.blockFormat().intProperty(prop::NumLevel), nullptr);
    c.endEditBlock();
    return true;
}

// ---- pasted list items

namespace {

// The paragraph of the list that stands beside the pasted [from, to): the one before it (the one pasted into, when the paste began in it), else the one after.
QTextBlock listBesidePasteBlock(const WriteDoc &doc, int from, int to)
{
    const QTextDocument *d = doc.story();
    const QTextBlock first = d->findBlock(from);
    const QTextBlock before = from > first.position() ? first : first.previous();
    if (before.isValid() && inListNow(doc, before)) return before;
    const QTextBlock after = d->findBlock(to);
    if (after.isValid() && after.position() >= to && inListNow(doc, after)) return after;
    return QTextBlock();
}

}

int pastedListItems(const WriteDoc &doc, int from, int to)
{
    const QTextDocument *d = doc.story();
    int n = 0;
    for (QTextBlock b = d->findBlock(from); b.isValid() && b.position() < to; b = b.next())
        if (b.position() >= from && !isLocked(b) && inListNow(doc, b)) ++n;
    return n;
}

bool listBesidePaste(const WriteDoc &doc, int from, int to)
{
    return pastedListItems(doc, from, to) > 0 && listBesidePasteBlock(doc, from, to).isValid();
}

void applyListPaste(WriteDoc &doc, QTextCursor &c, int from, int to, ListPaste how)
{
    QTextDocument *d = doc.story();
    if (c.document() != d || to <= from) return;
    const QTextBlock beside = listBesidePasteBlock(doc, from, to);
    QVector<QTextBlock> items;
    for (QTextBlock b = d->findBlock(from); b.isValid() && b.position() < to; b = b.next())
        if (b.position() >= from && !isLocked(b) && inListNow(doc, b)) items.push_back(b);
    if (items.isEmpty() || (how != ListPaste::New && !beside.isValid())) return;
    const int besideId = beside.isValid() ? beside.blockFormat().intProperty(prop::NumId) : 0;
    const int besideLevel = beside.isValid() ? beside.blockFormat().intProperty(prop::NumLevel) : 0;
    NumberGuard numbers(doc, d);
    c.beginEditBlock();
    if (how == ListPaste::Merge) {
        int shallowest = 8;
        for (const QTextBlock &b : std::as_const(items)) shallowest = std::min(shallowest, b.blockFormat().intProperty(prop::NumLevel));
        for (const QTextBlock &b : std::as_const(items)) setBlockList(doc, b, besideId, besideLevel + b.blockFormat().intProperty(prop::NumLevel) - shallowest, nullptr);
    } else if (how == ListPaste::Continue) {
        // The items of the beside one's kind are items of its list (its numbering), at the depth they had: the numbers go on through them and past them, and follow every later edit.
        for (const QTextBlock &b : std::as_const(items))
            if (listKindOf(doc, b) == listKindOf(doc, beside)) setBlockList(doc, b, besideId, b.blockFormat().intProperty(prop::NumLevel), nullptr);
    } else {
        // Each list the items came from becomes a list of its own look that begins at 1.
        QHash<int, int> made;
        for (const QTextBlock &b : std::as_const(items)) {
            const int oldId = b.blockFormat().intProperty(prop::NumId), level = b.blockFormat().intProperty(prop::NumLevel);
            if (!made.contains(oldId)) made.insert(oldId, doc.addNumberingId(doc.numbering().definitionOf(oldId), level, 1));
            setBlockList(doc, b, made.value(oldId), level, nullptr);
        }
    }
    c.endEditBlock();
}

QString paragraphStyleAt(const WriteDoc &doc, const QTextCursor &c)
{
    const QString id = styleOf(c.block().blockFormat());
    return id.isEmpty() ? doc.defaultParagraphStyle() : id;
}

static void applyStyleToBlock(WriteDoc &doc, QTextBlock b, const QString &styleId)
{
    const QTextBlockFormat bf = b.blockFormat();
    // (A paragraph of an endnote the pages set keeps its style apart from the document's: it says the style itself.)
    const bool ofNote = bf.hasProperty(prop::EndnoteBlock);
    const QString has = styleOf(bf);
    const QString was = has.isEmpty() ? doc.defaultParagraphStyle() : has;
    QTextBlockFormat nf = doc.styleBlockFormat(styleId);
    // What belongs to the paragraph in the file, not to its style.
    for (int key : {int(prop::MarkFormat), int(prop::LastSection), int(prop::RawBefore), int(prop::RawAfter), int(prop::ParaAttrs), int(prop::RawPPr), int(prop::SpacingAttrs), int(prop::IndAttrs), int(prop::NumExtra), int(prop::OddTabs), int(flow::fp::SectionBreakAfter), int(prop::SectionData), int(flow::fp::Cell), int(flow::fp::Frame), int(tp::OutOfLayout), int(flow::fp::AdvanceTop)})
        if (bf.hasProperty(key)) nf.setProperty(key, bf.property(key));
    if (ofNote) {
        // A paragraph of a note stays one, whatever style it is given: it is the same copy of the same note, and its style is the one it was given (the pages' copy has no style name of its own).
        nf.setProperty(prop::EndnoteBlock, bf.property(prop::EndnoteBlock));
        if (bf.hasProperty(prop::EndnoteNote)) nf.setProperty(prop::EndnoteNote, bf.property(prop::EndnoteNote));
        nf.setProperty(prop::EndnoteStyle, styleId);
        nf.clearProperty(tp::StyleName);
        nf.clearProperty(prop::Outline);
    }
    const int numId = nf.intProperty(prop::NumId), level = nf.intProperty(prop::NumLevel);
    const bool wasList = bf.hasProperty(prop::NumId);
    nf.clearProperty(prop::NumId);
    nf.clearProperty(prop::NumLevel);
    nf.clearProperty(tp::BulletChar);
    // A paragraph in a list keeps its list when the style names none.
    if (wasList && numId == 0) {
        nf.setProperty(prop::NumId, bf.property(prop::NumId));
        nf.setProperty(prop::NumLevel, bf.property(prop::NumLevel));
        nf.setLeftMargin(bf.leftMargin());
        nf.setTextIndent(bf.textIndent());
        if (bf.hasProperty(tp::BulletChar)) nf.setProperty(tp::BulletChar, bf.property(tp::BulletChar));
    }
    if (doc.trackChanges() && untrackedDepth() == 0 && b.document() == doc.story()) nf = withParagraphRecord(doc, bf, nf);
    setBlockFormatKeepingList(b, nf);
    if (numId > 0) setBlockList(doc, b, numId, level, nullptr);

    // The characters: what the old style gave them becomes what the new style gives.
    const QTextCharFormat oldBase = doc.styleCharFormat(was), newBase = doc.styleCharFormat(styleId);
    QVector<std::tuple<int, int, QTextCharFormat>> edits;
    for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
        const QTextFragment f = it.fragment();
        const QTextCharFormat nfmt = restyled(f.charFormat(), oldBase, newBase);
        if (nfmt != f.charFormat()) edits.push_back({f.position(), f.position() + f.length(), nfmt});
    }
    for (const auto &e : std::as_const(edits)) {
        QTextCursor t(b);
        t.setPosition(std::get<0>(e));
        t.setPosition(std::get<1>(e), QTextCursor::KeepAnchor);
        t.setCharFormat(std::get<2>(e));
    }
    setMarkFormat(b, restyled(markFormat(b), oldBase, newBase));
}

bool moveSelectedText(WriteDoc &doc, QTextCursor &c, int to, bool copy)
{
    const NoteScopeGuard scopeGuard(doc, c);
    if (!c.hasSelection() || c.document() != doc.story() || !intoBody(c)) return false;
    const int from = c.selectionStart(), end = c.selectionEnd();
    if (to >= from && to <= end) return false;
    if (to < 0 || to > editableEnd(doc.story())) return false;
    if (isLocked(doc.story()->findBlock(to)) || isLocked(doc.story()->findBlock(from)) || isLocked(doc.story()->findBlock(end))) return false;
    if ((!copy && !contentControlsAllow(doc, doc.story(), from, end, false)) || !contentControlsAllow(doc, doc.story(), to, to, true)) return false;   // (what can't be taken out is not moved, and what can't be put there is not lost)
    Clip clip = copySelection(doc, c);
    if (clip.isEmpty()) return false;
    // (Whole paragraphs that end the document, dragged to the start of a paragraph before them: the mark before them goes with them, and they are put in with a mark of their own.)
    const bool toEnd = !copy && doc.trackChanges() && untrackedDepth() == 0 && wholeParagraphs(doc, from, end, true) && !wholeParagraphs(doc, from, end) && to < from - 1 && doc.story()->findBlock(to).position() == to;
    if (toEnd) endClipWithAParagraph(clip);
    NumberGuard numbers(doc, doc.story());
    QTextCursor edit(doc.story());
    edit.beginEditBlock();
    // (The place follows the cut by being a cursor: what is taken out is not always the length of the selection, when it holds a deleted paragraph, a note's mark, or the like.)
    QTextCursor drop(doc.story());
    drop.setPosition(to);
    // (Whole paragraphs dragged with changes tracked are a move: the places of the two halves are kept as cursors, since the cut and the paste shift them.)
    const bool wholeMove = toEnd || (!copy && doc.trackChanges() && untrackedDepth() == 0 && wholeParagraphs(doc, from, end));
    QTextCursor cutFrom(doc.story()), cutTo(doc.story());
    cutFrom.setPosition(from);
    cutTo.setPosition(end);
    cutFrom.setKeepPositionOnInsert(true);   // (the marks of a deletion are put where the paragraphs begin and end: the places stay outside what is put in at them)
    cutTo.setKeepPositionOnInsert(!toEnd);   // (the end of the text is after the mark that ends the deletion)
    if (!copy) {
        QTextCursor cut(doc.story());
        cut.setPosition(toEnd ? from - 1 : from);
        cut.setPosition(end, QTextCursor::KeepAnchor);
        removeSelection(doc, cut);
    }
    const int at = drop.position();
    QTextCursor dest(doc.story());
    dest.setPosition(at);
    pasteClip(doc, dest, clip);
    if (wholeMove) recordParagraphMove(doc, cutFrom.position(), cutTo.position(), at, dest.position(), toEnd);
    edit.endEditBlock();
    c.setPosition(std::min(at, dest.position()));
    c.setPosition(dest.position(), QTextCursor::KeepAnchor);
    return true;
}

// Takes out the empty paragraph a paste made first, when [from, to) holds one more paragraph than the `wanted` it was to put in: the paragraph at `from` is empty and the next is the first pasted. What was
// pasted keeps its own look.
static void removeStrayParagraph(QTextDocument *story, int from, int to, int wanted)
{
    const QTextBlock first = story->findBlock(from);
    if (!first.isValid() || first.position() != from || first.length() != 1 || !first.next().isValid() || story->findBlock(to).blockNumber() - first.blockNumber() != wanted + 1) return;
    const UntrackedEdit untracked;
    QTextCursor gone(story);
    gone.setPosition(from);
    gone.setPosition(first.next().position(), QTextCursor::KeepAnchor);
    const QTextBlockFormat look = first.next().blockFormat();
    gone.removeSelectedText();
    const QTextBlock now = story->findBlock(from);
    if (now.blockFormat() != look) QTextCursor(now).setBlockFormat(look);
}

bool moveParagraphsAsMove(WriteDoc &doc, int from, int end, int to, int *landedAt, bool endsInBlank, bool toTheEnd)
{
    QTextDocument *story = doc.story();
    if (!story || !doc.trackChanges() || untrackedDepth() != 0) return false;
    const bool toEnd = !toTheEnd && (endsInBlank ? wholeParagraphs(doc, from, end, true) : !wholeParagraphs(doc, from, end) && wholeParagraphs(doc, from, end, true));
    if (!toEnd && !wholeParagraphs(doc, from, end)) return false;
    if (toTheEnd ? (to != editableEnd(story) || to <= end) : (to < 0 || to > editableEnd(story) || (to >= from && to <= end) || story->findBlock(to).position() != to || (toEnd && to >= from - 1))) return false;
    // (Changes already in the paragraphs would be settled by the paste, not moved with them: that is not a move of them.)
    if (!revisionsIn(story, from, std::min(end + 1, story->characterCount())).isEmpty()) return false;
    if (isLocked(story->findBlock(to)) || !contentControlsAllow(doc, story, from, end, false) || !contentControlsAllow(doc, story, to, to, true)) return false;
    QTextCursor sel(story);
    sel.setPosition(from);
    sel.setPosition(end, QTextCursor::KeepAnchor);
    Clip clip = copySelection(doc, sel);
    if (clip.isEmpty()) return false;
    if (toEnd) endClipWithAParagraph(clip);
    if (toTheEnd) {
        // (Below the last paragraph: the clip is a paragraph break and the paragraphs, without the one it ends with, so that the last of them takes the document's last mark. A clip with tables is not made so.)
        if (!clip.tables.isEmpty() || !clip.fragmentForTables.isEmpty()) return false;
        QTextDocument holder;
        QTextCursor t(&holder);
        t.insertFragment(clip.fragment);
        t.deletePreviousChar();
        t.setPosition(0);
        t.insertBlock();
        clip.fragment = QTextDocumentFragment(&holder);
    }
    const int paragraphs = story->findBlock(end).blockNumber() - story->findBlock(from).blockNumber() + (toEnd ? 1 : 0);
    const bool hadSteps = doc.canUndo();
    const quint64 serial = doc.lastStepSerial();
    bool recorded = false;
    int at = -1;
    {
        const WriteDoc::StepGroup group(doc);
        NumberGuard numbers(doc, story);
        QTextCursor edit(story);
        edit.beginEditBlock();
        QTextCursor drop(story);
        drop.setPosition(to);
        QTextCursor cutFrom(story), cutTo(story);
        cutFrom.setPosition(from);
        cutTo.setPosition(end);
        cutFrom.setKeepPositionOnInsert(true);
        cutTo.setKeepPositionOnInsert(!toEnd);
        QTextCursor cut(story);
        cut.setPosition(toEnd ? from - 1 : from);
        cut.setPosition(end, QTextCursor::KeepAnchor);
        removeSelection(doc, cut);
        at = drop.position();
        QTextCursor landing(story);   // (where the copy begins stays as the marks of the move are put in)
        landing.setPosition(at);
        landing.setKeepPositionOnInsert(true);
        QTextCursor dest(story);
        dest.setPosition(at);
        pasteClip(doc, dest, clip);
        // (A list paragraph put at the start of a paragraph that is not in its list comes in after an empty paragraph the paste makes first: that one is taken out, so that the copy is the paragraphs that were cut.)
        if (!toTheEnd) removeStrayParagraph(story, at, dest.position(), paragraphs);
        // (Put in below the last paragraph, the first of them begins after the paragraph break the paste made first.)
        if (toTheEnd) landing.setPosition(at + 1);
        recorded = recordParagraphMove(doc, cutFrom.position(), cutTo.position(), toTheEnd ? at + 1 : at, dest.position(), toEnd, toTheEnd);
        edit.endEditBlock();
        if (recorded) at = landing.position();
    }
    if (!recorded) {
        // All or nothing: what the steps made was taken back, and cannot be done again.
        if (doc.canUndo() != hadSteps || doc.lastStepSerial() != serial) {
            doc.undo();
            doc.discardRedo();
        }
        return false;
    }
    if (landedAt) *landedAt = at;
    return true;
}

QTextCharFormat restyleCharFormat(const QTextCharFormat &f, const QTextCharFormat &was, const QTextCharFormat &now) { return restyled(f, was, now); }

void applyParagraphStyle(WriteDoc &doc, QTextCursor &c, const QString &styleId)
{
    if (doc.formattingLimited() && styleLocked(doc, styleId)) {
        doc.noteFormattingRefused();
        return;
    }
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    NumberGuard numbers(doc, c.document());
    c.beginEditBlock();
    // (A built-in style the document lacks is put in the step of this edit, so that one Undo takes it away with the look it gave.)
    const quint64 sheet = doc.styleSheetRevision();
    if (!doc.ensureStyle(styleId)) {
        c.endEditBlock();
        return;
    }
    if (doc.styleSheetRevision() != sheet) doc.markStyleStep();
    const QVector<std::pair<int, int>> kept = lockedContentRanges(c.document(), false);
    for (const QTextBlock &b : selectedBlocks(c))
        if (!isLocked(b) && !paragraphKept(kept, b)) applyStyleToBlock(doc, b, styleId);
    // The text typed next in an empty paragraph has the style's look too.
    if (!c.hasSelection() && c.block().length() <= 1) c.setCharFormat(doc.styleCharFormat(styleId));
    c.endEditBlock();
}

void applyCharacterStyle(WriteDoc &doc, QTextCursor &c, const QString &styleId)
{
    if (doc.formattingLimited() && styleLocked(doc, styleId)) {
        doc.noteFormattingRefused();
        return;
    }
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    c.beginEditBlock();
    const quint64 sheet = doc.styleSheetRevision();
    if (!doc.ensureStyle(styleId)) {
        c.endEditBlock();
        return;
    }
    if (doc.styleSheetRevision() != sheet) doc.markStyleStep();
    const QString paraStyle = paragraphStyleAt(doc, c);
    const QTextCharFormat base = doc.styleCharFormat(paraStyle);
    const QTextCharFormat with = doc.styleCharFormat(paraStyle, styleId);
    changeCharFormat(doc, c, [&](QTextCharFormat &f) {
        const QString was = f.stringProperty(tp::CharStyle);
        const QTextCharFormat wasBase = was.isEmpty() ? base : doc.styleCharFormat(paraStyle, was);
        f = restyled(f, wasBase, with);
        f.setProperty(tp::CharStyle, styleId);
    });
    c.endEditBlock();
}

void clearCharacterStyle(WriteDoc &doc, QTextCursor &c, const QString &styleId)
{
    const NoteScopeGuard scopeGuard(doc, c);
    if (!intoBody(c)) return;
    const QString paraStyle = paragraphStyleAt(doc, c);
    const QTextCharFormat base = doc.styleCharFormat(paraStyle);
    const QTextCharFormat with = doc.styleCharFormat(paraStyle, styleId);
    c.beginEditBlock();
    changeCharFormat(doc, c, [&](QTextCharFormat &f) {
        if (f.stringProperty(tp::CharStyle) != styleId) return;
        f = restyled(f, with, base);
        f.clearProperty(tp::CharStyle);
    });
    c.endEditBlock();
}

} // namespace jp::write
