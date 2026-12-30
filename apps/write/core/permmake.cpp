#include "core/permmake.h"

#include "core/commentops.h"
#include "core/editops.h"
#include "core/formfieldops.h"
#include "core/permranges.h"
#include "core/reviewops.h"
#include "core/tableops.h"
#include "core/writedoc.h"
#include "core/writeprops.h"
#include "text/textprops.h"
#include "wml/wml.h"

#include <QCoreApplication>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QVector>
#include <algorithm>

using namespace jp::office::wml;

namespace jp::write {

namespace {

// The most text boxes read for their Ids (real documents have a few dozen).
constexpr int kMostBoxStories = 5000;

struct Found {
    QVector<int> marks;   // where the marks of parts are
    qint64 most = 0;      // the most of the Ids that marks of parts, bookmarks, and comments' ranges have
};

// The Id in a mark's start tag, or -1.
qint64 idOf(const Inline &a)
{
    bool ok = false;
    const qint64 v = a.key.toLongLong(&ok);
    return ok ? v : -1;
}

// One pass over the story: the marks of parts, and the most of the Ids of the marks that are numbered along with them.
Found scan(QTextDocument *story)
{
    Found out;
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            const QTextCharFormat cf = f.charFormat();
            if (!cf.hasProperty(prop::Atom)) continue;
            const Inline a = unpackAtom(storedBytes(cf, prop::Atom));
            if (a.kind != Inline::ParaAtom || a.role != Inline::Single) continue;
            const bool perm = a.tag == QLatin1String("permStart") || a.tag == QLatin1String("permEnd");
            if (!perm && !a.tag.startsWith(QLatin1String("bookmark")) && !a.tag.startsWith(QLatin1String("commentRange"))) continue;
            out.most = std::max(out.most, idOf(a));
            if (!perm) continue;
            for (int k = 0; k < int(f.length()) && out.marks.size() <= kMostPermMarks; ++k) out.marks.push_back(f.position() + k);
        }
    return out;
}

// The most of those Ids in the stories besides the body: the headers and footers, the footnotes, and the text boxes (the same kinds of marks are numbered through the whole file).
qint64 mostInSideStories(WriteDoc &doc)
{
    qint64 most = 0;
    for (QTextDocument *side : doc.everySideStory()) most = std::max(most, scan(side).most);
    int notes = 0;
    for (const int id : doc.citedFootnotes()) {
        if (++notes > kMostNoteStories) break;
        if (QTextDocument *note = doc.editableFootnote(id)) most = std::max(most, scan(note).most);
    }
    int boxes = 0;
    for (const flow::FloatingObject &o : std::as_const(doc.flow().objects)) {
        if (!o.story || ++boxes > kMostBoxStories) continue;
        most = std::max(most, scan(o.story.get()).most);
    }
    return most;
}

// A start mark for table columns names them (zero-based, the first and last), as the reader takes them.
Inline markAtom(bool start, qint64 id, int colFirst = -1, int colLast = -1)
{
    Inline a;
    a.kind = Inline::ParaAtom;
    a.role = Inline::Single;
    a.tag = QLatin1String(start ? "permStart" : "permEnd");
    a.key = QString::number(id);
    a.raw = QByteArray(start ? "<w:permStart w:id=\"" : "<w:permEnd w:id=\"") + QByteArray::number(id) + (start ? "\" w:edGrp=\"everyone\"" + (colFirst >= 0 ? " w:colFirst=\"" + QByteArray::number(colFirst) + "\" w:colLast=\"" + QByteArray::number(colLast) + "\"" : QByteArray()) + "/>" : "\"/>");
    return a;
}

// The character format of the mark: that of the text it stands in, without what belongs to the text.
QTextCharFormat markFormat(const QTextCharFormat &like, const Inline &atom)
{
    QTextCharFormat f = withRevisionLook(like, false, 0, 0);
    f.clearProperty(tp::RevisionFormat);
    f.clearProperty(prop::RawRPr);
    f.clearProperty(tp::InlineObject);
    f.clearProperty(flow::fp::AnchorId);
    f.clearProperty(tp::Field);
    setStored(f, prop::Atom, packAtom(atom));
    f.setProperty(tp::Field, QStringLiteral("raw:"));
    return f;
}

QTextCharFormat formatAt(QTextDocument *d, int position)
{
    QTextCursor q(d);
    q.setPosition(std::max(1, std::min(position, d->characterCount() - 1)));
    return q.charFormat();
}

// The cell a place is in (what tells it from the other cells of its table; 0 for none). The end of a selection that stops at the start of a paragraph is in the paragraph before.
int cellAt(QTextDocument *d, int position, int from)
{
    QTextBlock b = d->findBlock(position);
    if (position > from && b.isValid() && b.position() == position) b = d->findBlock(position - 1);
    return b.isValid() ? cellKeyOf(b) : 0;
}

} // namespace

QString makeOpenPart(WriteDoc &doc, QTextCursor &c)
{
    QTextDocument *d = c.document();
    if (d != doc.story()) return QCoreApplication::translate("jp::write::PermMake", "Only text in the main body can be left open, not a header, a footer, a note, or a text box.");
    if (!c.hasSelection()) return QCoreApplication::translate("jp::write::PermMake", "Select the text to leave open first.");
    const int from = c.selectionStart(), selectedTo = c.selectionEnd();
    // A selection that takes in a paragraph break (a triple click, Shift+Down) ends at the start of the next paragraph or cell: the part ends with the text of the last paragraph selected instead.
    const QTextBlock endBlock = d->findBlock(selectedTo);
    const int to = selectedTo > from && endBlock.isValid() && endBlock.position() == selectedTo ? selectedTo - 1 : selectedTo;
    if (to <= from) return QCoreApplication::translate("jp::write::PermMake", "Select the text to leave open first.");
    const Found found = scan(d);
    const PermRanges ranges = permRangesOf(d);
    if (ranges.tooMany || found.marks.size() > kMostPermMarks - 2 || found.most > 2000000000) return QCoreApplication::translate("jp::write::PermMake", "That text cannot be left open.");
    // Whole cells of adjacent columns (a column or cells selected) are a part for those columns; a selection that form cannot say (a merged cell reaches out of it, a table nested in a cell, a table
    // with too many cells) stays as it was: across cells, it is refused below.
    ColumnPick column;
    bool columns = false;
    if (cellAt(d, from, from) != cellAt(d, to, from)) columns = selectedColumnPart(doc, d, from, to, std::min(kMostPermPartCells, kMostPermStoryCells - permRangesOf(d, &doc).columnCells), &column);
    const int markFrom = columns ? column.startAt : from, markTo = columns ? column.endAt : to;
    for (const int m : found.marks)
        if (m >= markFrom && m < markTo) return QCoreApplication::translate("jp::write::PermMake", "That text overlaps a part that is already set.");
    for (const QVector<PermPart> *list : {&ranges.open, &ranges.held})
        for (const PermPart &p : *list)
            if ((markFrom >= p.from && markFrom <= p.to) || (markTo >= p.from && markTo <= p.to)) return QCoreApplication::translate("jp::write::PermMake", "That text overlaps a part that is already set.");
    if (!columns && cellAt(d, from, from) != cellAt(d, to, from)) return QCoreApplication::translate("jp::write::PermMake", "A part cannot reach from one table cell to another.");
    // The text the editing keeps closed: the pieces kept as XML, a form's structure, and the endnotes.
    const QString closed = QCoreApplication::translate("jp::write::PermMake", "That text cannot be left open.");
    QVector<QPair<int, int>> spans = {{from, to}};
    if (columns) spans = column.stretches;
    for (const QPair<int, int> &sp : std::as_const(spans))
        for (QTextBlock b = d->findBlock(sp.first); b.isValid() && b.position() < std::max(sp.second, sp.first + 1); b = b.next())
            if (isLocked(b)) return closed;
    QTextCursor body = c;
    if (columns) {
        body.setPosition(markFrom);
        body.setPosition(markTo, QTextCursor::KeepAnchor);
    }
    if (!intoBody(body) || body.selectionStart() != markFrom || body.selectionEnd() != (columns ? markTo : selectedTo)) return closed;
    for (const QPair<int, int> &sp : std::as_const(spans))
        if (formStructureCut(d, sp.first, sp.second)) return closed;
    qint64 id = std::max(found.most, mostInSideStories(doc));
    for (const int k : allCommentIds(doc)) id = std::max(id, qint64(k));
    ++id;
    if (id > 2000000000) return QCoreApplication::translate("jp::write::PermMake", "That text cannot be left open.");
    const UntrackedEdit untracked;
    EditScope scope(doc, d);
    const QTextCharFormat like = formatAt(d, markTo);
    QTextCursor t(d);
    t.beginEditBlock();
    t.setPosition(markTo);
    t.insertText(QString(QChar::ObjectReplacementCharacter), markFormat(like, markAtom(false, id)));
    t.setPosition(markFrom);
    t.insertText(QString(QChar::ObjectReplacementCharacter), markFormat(like, markAtom(true, id, columns ? column.colFirst : -1, columns ? column.colLast : -1)));
    t.endEditBlock();
    if (columns) {
        // (the selection stays what it was, as far as the two marks allow: both are outside it)
        c.setPosition(from + 1);
        c.setPosition(selectedTo + 1 + (selectedTo > markTo ? 1 : 0), QTextCursor::KeepAnchor);
        return QString();
    }
    c.setPosition(from + 1);
    c.setPosition(to + 1, QTextCursor::KeepAnchor);
    return QString();
}

QString removeOpenPart(WriteDoc &doc, QTextCursor &c)
{
    QTextDocument *d = c.document();
    const QString none = QCoreApplication::translate("jp::write::PermMake", "The caret is not in a part everyone may edit.");
    if (d != doc.story()) return none;
    const int at = c.selectionStart();
    const PermRanges ranges = permRangesOf(d);
    const PermPart *best = nullptr;
    for (const PermPart &p : ranges.open)
        if (at >= p.from && at <= p.to && (!best || p.from >= best->from)) best = &p;
    // A part for table columns is held in that reading (it needs the tables): it is the one the caret is in when the caret is in one of its open cells.
    PermPart columnPart;
    bool inColumnPart = false;
    bool inCell = false;
    for (const PermPart &p : permRangesOf(d, &doc).open)
        if (at >= p.from && at <= p.to) inCell = true;
    if (inCell)
        for (const PermPart &p : ranges.held) {
            if (at < p.from || at > p.to || p.from < 1 || (best && p.from < best->from) || (inColumnPart && p.from < columnPart.from)) continue;
            QTextCursor mark(d);
            mark.setPosition(p.from - 1);
            mark.setPosition(p.from, QTextCursor::KeepAnchor);
            const QTextCharFormat cf = mark.charFormat();
            if (!cf.hasProperty(prop::Atom)) continue;
            const Inline a = unpackAtom(storedBytes(cf, prop::Atom));
            if (a.tag != QLatin1String("permStart") || !a.raw.contains("colFirst")) continue;
            columnPart = p;
            inColumnPart = true;
        }
    if (inColumnPart && (!best || columnPart.from > best->from)) best = &columnPart;
    if (!best) return none;
    const int startMark = best->from - 1, endMark = best->to;
    const UntrackedEdit untracked;
    EditScope scope(doc, d);
    QTextCursor t(d);
    t.beginEditBlock();
    t.setPosition(endMark);
    t.setPosition(endMark + 1, QTextCursor::KeepAnchor);
    t.removeSelectedText();
    t.setPosition(startMark);
    t.setPosition(startMark + 1, QTextCursor::KeepAnchor);
    t.removeSelectedText();
    t.endEditBlock();
    c.setPosition(at - 1);
    return QString();
}

} // namespace jp::write
