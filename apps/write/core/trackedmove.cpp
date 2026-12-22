#include "core/trackedmove.h"

#include "core/editops.h"
#include "core/reviewops.h"
#include "core/tableops.h"
#include "core/writeprops.h"
#include "text/textprops.h"
#include "wml/wml.h"

#include <QSet>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>

namespace jp::write {

namespace {

// The Id a start tag gives.
QString idOfTag(const QByteArray &tag)
{
    const int at = tag.indexOf("w:id=\"");
    if (at < 0) return QString();
    const int end = tag.indexOf('"', at + 6);
    return end < 0 ? QString() : QString::fromLatin1(tag.mid(at + 6, end - at - 6));
}

// Whether the paragraph is the last of the text the person has: only the endnotes the pages set follow it.
bool endsTheText(const QTextBlock &b)
{
    auto note = [](const QTextBlock &x) { return x.blockFormat().hasProperty(prop::EndnoteBlock); };
    if (note(b)) return false;
    for (QTextBlock x = b.next(); x.isValid(); x = x.next())
        if (!note(x)) return false;
    return true;
}

// Whether the paragraph holds a reference to a note.
bool hasNoteReference(const QTextBlock &b)
{
    for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
        const QTextCharFormat cf = it.fragment().charFormat();
        if (!cf.hasProperty(prop::Atom)) continue;
        const QByteArray bytes = storedBytes(cf, prop::Atom);
        if (bytes.contains("footnoteReference") || bytes.contains("endnoteReference")) return true;
    }
    return false;
}

// The numbers of the paragraphs of [from, to) when they are whole paragraphs of the body, as wholeParagraphs says. With `toEnd`, [from, to) may instead end where the text of the document does (the
// last paragraph's mark cannot be taken out, so the mark before the first of them goes with them: the paragraph before must be one a mark can be taken from).
bool paragraphsOf(const WriteDoc &doc, int from, int to, QVector<int> *numbers, bool toEnd = false)
{
    QTextDocument *story = doc.story();
    if (!story || from < 0 || to <= from || to > story->characterCount()) return false;
    QTextBlock b = story->findBlock(from);
    if (!b.isValid() || b.position() != from) return false;
    const QTextBlock atTo = story->findBlock(to);
    // (An empty last paragraph has no words to end the range in: the range ends where that paragraph begins, and the paragraph is the last of it.)
    const bool blankLast = toEnd && atTo.isValid() && atTo.position() == to && atTo.length() == 1 && endsTheText(atTo);
    const bool tail = blankLast || (toEnd && atTo.isValid() && atTo.position() != to && atTo.position() + atTo.length() - 1 == to && endsTheText(atTo));
    if (tail) {
        const QTextBlock before = b.previous();
        if (!before.isValid() || inTable(before) || isLocked(before) || before.blockFormat().hasProperty(flow::fp::SectionBreakAfter) || !canJoinBlocks(before, b)) return false;
    }
    for (; b.isValid() && (b.position() < to || (blankLast && b.position() == to)); b = b.next()) {
        if (numbers->size() >= kMostMovedParagraphs || inTable(b) || isLocked(b) || b.blockFormat().hasProperty(flow::fp::SectionBreakAfter)) return false;
        if (tail && hasNoteReference(b)) return false;   // (the notes of the references would have to go with the paragraphs: such a cut stays a deletion and an insertion)
        numbers->push_back(b.blockNumber());
    }
    return !numbers->isEmpty() && (tail || (b.isValid() && b.position() == to));
}

// The words of the paragraph with that number, without the marks of changes and objects in it.
QString wordsOf(const WriteDoc &doc, int number)
{
    QString text = doc.story()->findBlockByNumber(number).text();
    text.remove(QChar::ObjectReplacementCharacter);
    return text;
}

// Whether every paragraph of `numbers` is wholly the reviewer's deletion (or insertion): its words, and its mark. With `lastMarkBefore`, the last paragraph's mark is the one of the paragraph before the
// first (the document's last mark is never deleted).
bool allTheirs(const WriteDoc &doc, const QVector<int> &numbers, bool deletion, bool lastMarkBefore = false)
{
    QTextDocument *story = doc.story();
    auto theirs = [&](int n, bool wantText, bool wantMark) {
        const QTextBlock b = story->findBlockByNumber(n);
        bool text = !wantText || wordsOf(doc, n).isEmpty(), mark = !wantMark;   // (a blank paragraph has no words to be the reviewer's)
        for (const Revision &r : revisionsIn(story, b.position(), b.position() + b.length())) {
            if (r.block != n || r.author != doc.reviewer()) continue;
            text = text || r.kind == (deletion ? Revision::Deletion : Revision::Insertion);
            mark = mark || r.kind == (deletion ? Revision::MarkDeleted : Revision::MarkInserted);
        }
        return text && mark;
    };
    for (int i = 0; i < numbers.size(); ++i) {
        const bool last = lastMarkBefore && i == numbers.size() - 1;
        if (!theirs(numbers.at(i), true, !last)) return false;
    }
    return !lastMarkBefore || theirs(numbers.first() - 1, false, true);
}

} // namespace

// Makes the tracked deletion (or insertion) that the reviewer just made of the whole of the paragraph at `blockPos` into one half of the move `name`: its marks become w:moveFrom (w:moveTo), the paragraph's mark too, and
// the two marks of the range of the move are put round its text. `markPos` is the start of the paragraph whose mark was made deleted (inserted) with the text: the paragraph's own, or the one before it.
void makeMove(WriteDoc &out, int blockPos, int markPos, const QString &name, bool from, bool withStart, bool withEnd, QString *rangeId)
{
    const UntrackedEdit untracked;
    QTextDocument *story = out.story();
    QTextBlock blk = story->findBlock(blockPos);
    const QString oldTag = from ? QStringLiteral("del") : QStringLiteral("ins"), newTag = from ? QStringLiteral("moveFrom") : QStringLiteral("moveTo");
    QSet<QString> mine;
    for (QTextBlock::iterator it = blk.begin(); !it.atEnd(); ++it) {
        const QTextCharFormat cf = it.fragment().charFormat();
        if (!cf.hasProperty(prop::Atom)) continue;
        const office::wml::Inline a = unpackAtom(storedBytes(cf, prop::Atom));
        if (a.kind == office::wml::Inline::ParaAtom && a.role == office::wml::Inline::Open && a.tag == oldTag && revisionAuthorOf(a.raw) == out.reviewer()) mine.insert(a.key);
    }
    struct Change {
        int from, to;
        QTextCharFormat format;
    };
    QVector<Change> changes;
    QTextCharFormat like;
    for (QTextBlock::iterator it = blk.begin(); !it.atEnd(); ++it) {
        const QTextFragment f = it.fragment();
        QTextCharFormat cf = f.charFormat();
        if (!cf.hasProperty(prop::Atom)) continue;
        office::wml::Inline a = unpackAtom(storedBytes(cf, prop::Atom));
        if (a.kind != office::wml::Inline::ParaAtom || a.tag != oldTag || a.role == office::wml::Inline::Single || !mine.contains(a.key)) continue;
        a.tag = newTag;
        if (a.role == office::wml::Inline::Open) a.raw.replace("<w:" + oldTag.toLatin1(), "<w:" + newTag.toLatin1());
        else a.raw = "</w:" + newTag.toLatin1() + ">";
        setStored(cf, prop::Atom, packAtom(a));
        if (like == QTextCharFormat()) like = cf;
        changes.push_back({f.position(), f.position() + int(f.length()), cf});
    }
    // (A blank paragraph has no words to turn: only its mark does.)
    if (changes.isEmpty() && !wordsOf(out, blk.blockNumber()).isEmpty()) return;
    QTextCursor t(story);
    for (const Change &c : std::as_const(changes)) {
        t.setPosition(c.from);
        t.setPosition(c.to, QTextCursor::KeepAnchor);
        t.setCharFormat(c.format);
    }
    // The mark of the paragraph, where it was made deleted (or inserted) too.
    const QTextBlock markBlock = story->findBlock(markPos);
    if (markBlock.isValid())
        for (const Revision &r : revisionsIn(story, markBlock.position() + markBlock.length() - 1, markBlock.position() + markBlock.length()))
            if (r.block == markBlock.blockNumber() && r.author == out.reviewer() && (from ? r.kind == Revision::MarkDeleted : r.kind == Revision::MarkInserted)) {
                markParagraphMark(out, markBlock, newTag.toLatin1().constData());
                break;
            }
    // The marks of the range that name the move (the end of the range has the Id of its start).
    const QString range = from ? QStringLiteral("moveFromRange") : QStringLiteral("moveToRange");
    QString id = rangeId ? *rangeId : QString();
    QByteArray startRaw;
    if (withStart) {
        startRaw = revisionStartTag(out, range + QStringLiteral("Start"));
        startRaw.chop(1);
        startRaw += " w:name=\"" + name.toLatin1() + "\"/>";
        id = idOfTag(startRaw);
        if (rangeId) *rangeId = id;
    }
    auto rangeMark = [&](const QString &tag, const QByteArray &raw) {
        office::wml::Inline a;
        a.kind = office::wml::Inline::ParaAtom;
        a.role = office::wml::Inline::Single;
        a.tag = tag;
        a.key = id;
        a.raw = raw;
        QTextCharFormat f = like;
        setStored(f, prop::Atom, packAtom(a));
        return f;
    };
    blk = story->findBlock(blockPos);
    if (withEnd && !id.isEmpty()) {
        t.setPosition(blk.position() + blk.length() - 1);
        t.insertText(QString(QChar::ObjectReplacementCharacter), rangeMark(range + QStringLiteral("End"), "<w:" + (range + QStringLiteral("End")).toLatin1() + " w:id=\"" + id.toLatin1() + "\"/>"));
    }
    if (withStart) {
        t.setPosition(blk.position());
        t.insertText(QString(QChar::ObjectReplacementCharacter), rangeMark(range + QStringLiteral("Start"), startRaw));
    }
    refreshRevisionLook(out, story->findBlock(blockPos));
}

QSet<QString> moveNamesIn(const WriteDoc &doc)
{
    QSet<QString> names;
    for (QTextBlock b = doc.story()->begin(); b.isValid(); b = b.next())
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextCharFormat cf = it.fragment().charFormat();
            if (!cf.hasProperty(prop::Atom)) continue;
            const office::wml::Inline a = unpackAtom(storedBytes(cf, prop::Atom));
            if (a.kind != office::wml::Inline::ParaAtom || (a.tag != QLatin1String("moveFromRangeStart") && a.tag != QLatin1String("moveToRangeStart"))) continue;
            const int at = a.raw.indexOf("w:name=\"");
            const int end = at < 0 ? -1 : a.raw.indexOf('"', at + 8);
            if (end >= 0) names.insert(QString::fromUtf8(a.raw.mid(at + 8, end - at - 8)));
        }
    return names;
}

QString newMoveName(WriteDoc &doc, QSet<QString> &used)
{
    // (Each number is tried once, and every one that fails is a name in `used`: at most one more tries than there are names.)
    QString name;
    for (qsizetype tries = 0; tries <= used.size(); ++tries) {
        name = QStringLiteral("move%1").arg(doc.nextRevisionId());
        if (!used.contains(name)) break;
    }
    used.insert(name);
    return name;
}

bool wholeParagraphs(const WriteDoc &doc, int from, int to, bool toEnd)
{
    QVector<int> numbers;
    return paragraphsOf(doc, from, to, &numbers, toEnd);
}

bool recordParagraphMove(WriteDoc &doc, int deletedFrom, int deletedTo, int insertedFrom, int insertedTo, bool deletedToEnd, bool insertedToEnd)
{
    if (!doc.trackChanges() || (insertedFrom < deletedTo && deletedFrom < insertedTo)) return false;
    QVector<int> gone, put;
    if (!paragraphsOf(doc, deletedFrom, deletedTo, &gone, deletedToEnd) || !paragraphsOf(doc, insertedFrom, insertedTo, &put, insertedToEnd) || gone.size() != put.size()) return false;
    // (A cut that ends the document: its last paragraph's mark stays, and the mark before the first paragraph went with the words instead.)
    const QTextBlock atDeletedTo = doc.story()->findBlock(deletedTo);
    const bool tail = deletedToEnd && (atDeletedTo.position() != deletedTo || (atDeletedTo.length() == 1 && endsTheText(atDeletedTo)));
    // (A paste that ends the document: the paragraph it was put after has its mark made inserted with the words, and the last paragraph's own mark is the document's, as it was.)
    const QTextBlock atInsertedTo = doc.story()->findBlock(insertedTo);
    const bool putTail = insertedToEnd && (atInsertedTo.position() != insertedTo || (atInsertedTo.length() == 1 && endsTheText(atInsertedTo)));
    if (!allTheirs(doc, gone, true, tail) || !allTheirs(doc, put, false, putTail)) return false;
    // (The places are the cut's only while they hold what was cut: a paragraph rejected, reworded, and deleted again is another one.)
    for (int i = 0; i < gone.size(); ++i)
        if (wordsOf(doc, gone.at(i)) != wordsOf(doc, put.at(i))) return false;
    QTextDocument *story = doc.story();
    // (One name for the lot, and one range on each side: its start in the first paragraph, its end in the last.)
    QSet<QString> used = moveNamesIn(doc);
    const QString name = newMoveName(doc, used);
    QString fromRange, toRange;
    // (The numbers of the paragraphs stay as the marks are put in them, where their places would not.)
    for (int i = 0; i < gone.size(); ++i) {
        const bool first = i == 0, last = i == gone.size() - 1;
        const int from = story->findBlockByNumber(gone.at(i)).position();
        const int markAt = tail && last ? story->findBlockByNumber(gone.first() - 1).position() : from;
        makeMove(doc, from, markAt, name, true, first, last, &fromRange);
        const int to = story->findBlockByNumber(put.at(i)).position();   // (after the first half: its marks shift what follows them)
        const int markTo = putTail && last ? story->findBlockByNumber(put.first() - 1).position() : to;
        makeMove(doc, to, markTo, name, false, first, last, &toRange);
    }
    // (The paste puts the first paragraph in at the start of the paragraph it went before, which gives it that paragraph's look: it gets back its own, apart from where it is.)
    {
        const UntrackedEdit untracked;
        auto giveBack = [&](const QTextBlock &was, const QTextBlock &now) {
            QTextBlockFormat f = was.blockFormat();
            const QTextBlockFormat here = now.blockFormat();
            for (const int key : {int(prop::RawBefore), int(prop::RawAfter), int(prop::LastSection), int(prop::SectionData), int(flow::fp::SectionBreakAfter)}) {
                if (here.hasProperty(key)) f.setProperty(key, here.property(key));
                else f.clearProperty(key);
            }
            f.setObjectIndex(here.objectIndex());
            if (f != here) QTextCursor(now).setBlockFormat(f);
        };
        giveBack(story->findBlockByNumber(gone.first()), story->findBlockByNumber(put.first()));
        // (Put in below the last paragraph, the last of them has the mark that was that paragraph's: it gets back the look of the paragraph it was, and the mark.)
        if (putTail) {
            const QTextBlock was = story->findBlockByNumber(gone.last()), now = story->findBlockByNumber(put.last());
            giveBack(was, now);
            if (markFormat(now) != markFormat(was)) setMarkFormat(now, markFormat(was));
        }
    }
    return true;
}

} // namespace jp::write
