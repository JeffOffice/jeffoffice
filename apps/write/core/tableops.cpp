#include "core/tableops.h"
#include "core/contentcontrolops.h"

#include "core/editops.h"
#include "core/reviewops.h"
#include "core/trackpolicy.h"
#include "core/tablecolumnsettle.h"
#include "core/tablemodel.h"
#include "core/writeprops.h"
#include "flow/tableflow.h"
#include "rtf/rtfwrite.h"
#include "text/textprops.h"
#include "wml/xmltree.h"

#include <QCoreApplication>
#include <QDate>
#include <QHash>
#include <QLocale>
#include <QMutex>
#include <QRegularExpression>
#include <QSet>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>
#include <optional>

using namespace jp::office::wml;

namespace jp::write {

namespace {
// Whether the table at the caret is in a content control whose contents can't be edited.
bool lockedByControl(const QTextCursor &c) { return !contentControlsAllowIn(c.document(), c.selectionStart(), c.selectionEnd(), true); }
} // namespace


namespace {
// The records of the cells of the table the cursor is in made again from its parts, so that what its style gives each cell by its place (the header row, the banded rows and
// columns) is as it is for the rows and columns the table has now.
void restyleTable(WriteDoc &doc, QTextCursor &c);
}

int cellKeyOf(const QTextBlock &block) { return block.isValid() ? block.blockFormat().intProperty(flow::fp::Cell) : 0; }

bool canJoinBlocks(const QTextBlock &first, const QTextBlock &second) { return cellKeyOf(first) == cellKeyOf(second); }

namespace {

// The story the commands work in: the text, unless a change of another story (a header, a footer, or a note) is being resolved.
QTextDocument *g_otherStory = nullptr;
QTextDocument *tableStory(WriteDoc &doc) { return g_otherStory ? g_otherStory : doc.story(); }
struct TableStoryScope {
    QTextDocument *was = g_otherStory;
    TableStoryScope(WriteDoc &doc, QTextDocument *story) { g_otherStory = story == doc.story() ? nullptr : story; }
    ~TableStoryScope() { g_otherStory = was; }
};

// Whether the story the commands work in now was taken from a caret that is neither in the text nor in a header or a footer (a note, or a box): the commands look for no table there.
bool g_foreignCaret = false;

// The story a command at the cursor works in: the cursor's own (a header's or a footer's have their tables as paragraphs of their own story, with their records in the store the text's
// are in), never the text's in place of another story's. A caret in any story that is not the text's, nor a header's or a footer's, finds no table.
QTextDocument *storyAtCursor(WriteDoc &doc, const QTextCursor &c) { return c.document() == doc.story() ? tableStory(doc) : c.document(); }

struct CursorStoryScope : TableStoryScope {
    bool wasForeign = g_foreignCaret;
    // (the story open before this scope is not foreign: a change of a note's table being resolved runs the commands in the note)
    CursorStoryScope(WriteDoc &doc, const QTextCursor &c) : TableStoryScope(doc, storyAtCursor(doc, c)) { g_foreignCaret = c.document() != doc.story() && !doc.isHeaderFooterStory(c.document()) && c.document() != was; }
    ~CursorStoryScope() { g_foreignCaret = wasForeign; }
};

// The commands that do not yet work in a header's or a footer's table turn the caret there down (and say so), so that none can change the text's tables in its place.
bool notInHeaderFooter(WriteDoc &doc, const QTextCursor &c);
// The commands that work in a header's or a footer's table as in the text's: they turn down only a caret that is in no story a table can be in (a note, a box), or in another story
// than the one open for a change being resolved.
bool notInThisStory(WriteDoc &doc, const QTextCursor &c);

// ---- the table the cursor is in, as the commands see it

// What the story's tables come to at one moment, kept for as long as the story is as it was (the caret moving about a table, a command that asks twice): every paragraph's
// place is looked at once to make the index, which a long story makes dear.
struct ViewCache {
    const QTextDocument *story = nullptr;
    int revision = -1, characters = -1, records = -1;
    std::shared_ptr<flow::TableIndex> index;
    std::shared_ptr<void> last;     // the View made last, for the table it is of
};

qint64 g_viewsBuilt = 0, g_cellsScanned = 0, g_fontMeasures = 0, g_fragmentsMade = 0, g_rangeCellsScanned = 0, g_indexRebuilds = 0;

struct View {
    std::shared_ptr<flow::TableIndex> own;
    flow::TableIndex &index;
    std::shared_ptr<flow::TableLayout> layout;
    int first = 0, last = 0, depth = 0;       // the table's paragraphs in the index, and how many cells deep it is
    explicit View(std::shared_ptr<flow::TableIndex> i) : own(std::move(i)), index(*own) {}
};

// The table that has the position, at `depth` cells deep (-1: the innermost one that has it).
std::shared_ptr<View> viewAt(WriteDoc &doc, int position, int depth = -1)
{
    if (g_foreignCaret) return nullptr;
    QTextDocument *story = tableStory(doc);
    const QTextBlock b = story->findBlock(std::clamp(position, 0, std::max(0, story->characterCount() - 1)));
    const int key = cellKeyOf(b);
    if (!key) return nullptr;
    auto &cache = *std::static_pointer_cast<ViewCache>(doc.tableViewCache ? doc.tableViewCache : (doc.tableViewCache = std::make_shared<ViewCache>()));
    if (cache.story != story || cache.revision != story->revision() || cache.characters != story->characterCount() || cache.records != doc.flow().tables.count()) {
        cache = ViewCache();
        cache.story = story;
        cache.revision = story->revision();
        cache.characters = story->characterCount();
        cache.records = doc.flow().tables.count();
        cache.index = std::make_shared<flow::TableIndex>();
        cache.index->rebuild(story, doc.flow().tables);
        ++g_indexRebuilds;
    }
    // (the table made last, when the place is in it)
    if (auto last = std::static_pointer_cast<View>(cache.last)) {
        const std::vector<flow::BlockRef> &refs = last->index.refs();
        if (b.position() >= refs[size_t(last->first)].pos && b.position() < refs[size_t(last->last - 1)].end) {
            const QVector<const flow::CellRecord *> &chain = last->index.chain(key);
            if (depth < 0 ? int(chain.size()) - 1 == last->depth : depth == last->depth && int(chain.size()) > depth) return last;
        }
    }
    auto v = std::make_shared<View>(cache.index);
    const QVector<const flow::CellRecord *> &chain = v->index.chain(key);
    if (chain.isEmpty()) return nullptr;
    if (depth >= int(chain.size())) return nullptr;
    v->depth = depth < 0 ? int(chain.size()) - 1 : depth;
    const flow::TableData *table = chain[v->depth]->table.get();
    const std::vector<flow::BlockRef> &refs = v->index.refs();
    const auto found = std::lower_bound(refs.begin(), refs.end(), b.position(), [](const flow::BlockRef &r, int p) { return r.pos < p; });
    if (found == refs.end() || found->pos != b.position()) return nullptr;
    const int at = int(found - refs.begin());
    auto inThis = [&](int i) {
        const QVector<const flow::CellRecord *> &c = v->index.chain(refs[size_t(i)].key);
        return int(c.size()) > v->depth && c[v->depth]->table.get() == table;
    };
    int i0 = at, i1 = at + 1;
    while (i0 > 0 && inThis(i0 - 1)) --i0;
    while (i1 < int(refs.size()) && inThis(i1)) ++i1;
    flow::TableContext ctx;
    ctx.doc = &doc.flow();
    ctx.index = &v->index;
    ctx.live = std::make_shared<flow::TableContext::Live>();
    ctx.at = 0;
    v->layout = flow::TableLayout::make(ctx, i0, i1, v->depth);
    v->first = i0;
    v->last = i1;
    ++g_viewsBuilt;
    if (!v->layout) return nullptr;
    cache.last = v;
    return v;
}

// The keys that something can still reach: those a paragraph of the story holds, those a step of the history can bring back (Undo or Redo), and those of a command that has no
// step yet; each with the records of the cells it is in.
QSet<int> reachableKeys(WriteDoc &doc)
{
    const flow::TableStore &store = doc.flow().tables;
    QSet<int> out;
    auto add = [&](int key) {
        for (const flow::CellRecord *r = store.get(key); r && !out.contains(r->key); r = store.get(r->parent)) out.insert(r->key);
    };
    for (QTextBlock b = doc.story()->begin(); b.isValid(); b = b.next()) add(cellKeyOf(b));
    for (const QTextDocument *side : doc.sideStories())
        for (QTextBlock b = side->begin(); b.isValid(); b = b.next()) add(cellKeyOf(b));
    const QSet<quint64> steps = doc.stepSerials();
    for (auto it = doc.tableStepKeys.begin(); it != doc.tableStepKeys.end();) {
        if (!steps.contains(it.key())) {
            it = doc.tableStepKeys.erase(it);   // (the step left the history: a new edit after Undo, or the history's end)
            continue;
        }
        for (int key : it.value()) add(key);
        ++it;
    }
    for (int key : doc.tablePendingKeys) add(key);
    return out;
}

// Every command makes the records of the cells of its table again, so the ones the paragraphs held before pile up. The history keeps what it can bring back; a record that no
// paragraph and no step holds is let go. (What the person can undo is never let go for the sake of room.)
void collectRecords(WriteDoc &doc)
{
    flow::TableStore &store = doc.flow().tables;
    constexpr int kRecordsFree = 30000;
    if (store.liveCount() < kRecordsFree || doc.retiredCells.isEmpty()) return;
    const QSet<int> reachable = reachableKeys(doc);
    QVector<int> left;
    QSet<int> seen;
    bool freed = false;
    for (int key : std::as_const(doc.retiredCells)) {
        if (seen.contains(key)) continue;
        seen.insert(key);
        if (reachable.contains(key)) {
            left.push_back(key);
        } else {
            store.release(key);
            freed = true;
        }
    }
    doc.retiredCells = left;
    if (freed) doc.tableViewCache.reset();
}

// The keys of the cells of the paragraphs from `from` to `to`, which a command is about to take out of the story: nothing holds them then.
void retireRange(WriteDoc &doc, int from, int to)
{
    for (QTextBlock b = tableStory(doc)->findBlock(from); b.isValid() && b.position() < to; b = b.next())
        if (const int key = cellKeyOf(b)) doc.retiredCells.push_back(key);
}

// The keys a command made and took from paragraphs go with the step it made (or the next step, when it is in an edit block that ends later).
void keepForTheHistory(WriteDoc &doc, int createdFrom, qsizetype retiredFrom)
{
    for (int key = createdFrom + 1; key <= doc.flow().tables.count(); ++key) {
        doc.tablePendingKeys.push_back(key);
        doc.retiredCells.push_back(key);
    }
    for (qsizetype i = retiredFrom; i < doc.retiredCells.size(); ++i) doc.tablePendingKeys.push_back(doc.retiredCells[i]);
    if (doc.nextStepSerial() > doc.tableStepsSeen) {
        doc.tableStepsSeen = doc.nextStepSerial();
        if (const quint64 last = doc.lastStepSerial()) {
            doc.tableStepKeys[last] += doc.tablePendingKeys;
            doc.tablePendingKeys.clear();
        }
    }
}

// What every command of tables begins with: it has no refusal yet, and when it is done the records that nothing can reach are let go.
struct TableCommand {
    WriteDoc &doc;
    int createdFrom;
    qsizetype retiredFrom;
    static inline int depth = 0;   // (one command that runs another is one command: the records go when the outer one is done)
    // Set when Track Changes is on and the command does not record its change: it does what it does with Track Changes off, and `trackNotice` says so (the window shows it if the command changed
    // the document). The commands that record theirs say `tracks`.
    bool untracked = false;
    quint64 stepsBefore = 0;
    explicit TableCommand(WriteDoc &d, bool tracks = false) : doc(d), createdFrom(d.flow().tables.count()), retiredFrom(d.retiredCells.size())
    {
        if (depth++ == 0) {
            doc.tableNotice.clear();
            if (doc.tableStepsSeen == 0) doc.tableStepsSeen = doc.nextStepSerial();
            if (!tracks && doc.trackChanges() && !untrackedEditActive()) {
                doc.trackNotice = untrackedNoticeText();
                untracked = true;
                stepsBefore = doc.nextStepSerial();
            }
        }
    }
    // A command that records its change in general and cannot record this one: it is made as with Track Changes off, and says so. (Called before the command changes anything.)
    void declineTracking()
    {
        if (depth != 1 || untracked || !doc.trackChanges() || untrackedEditActive()) return;
        doc.trackNotice = untrackedNoticeText();
        untracked = true;
        stepsBefore = doc.nextStepSerial();
    }
    ~TableCommand()
    {
        if (--depth != 0) return;
        if (untracked && doc.nextStepSerial() > stepsBefore) doc.noteUntrackedChange();
        keepForTheHistory(doc, createdFrom, retiredFrom);
        collectRecords(doc);
    }
};

bool refuse(WriteDoc &doc, const QString &why)
{
    doc.tableNotice = why;
    return false;
}

bool notInHeaderFooter(WriteDoc &doc, const QTextCursor &c)
{
    if (g_otherStory && c.document() == g_otherStory) return false;   // (resolving a change of a header's table runs the commands in its story: not a person's command)
    if (!g_otherStory && c.document() == doc.story()) return false;
    // (Any other cursor while a story is open, another header's or the text's, would have its places looked up in the open story: that is refused as well.)
    if (c.document() != doc.story() && !doc.isHeaderFooterStory(c.document())) {
        refuse(doc, QCoreApplication::translate("jp::write::Tables", "Not available for a table in a note or a box."));
        return true;
    }
    refuse(doc, QCoreApplication::translate("jp::write::Tables", "Not available for a table in a header or footer."));
    return true;
}

bool notInThisStory(WriteDoc &doc, const QTextCursor &c)
{
    if (g_otherStory ? c.document() == g_otherStory : (c.document() == doc.story() || doc.isHeaderFooterStory(c.document()))) return false;
    return notInHeaderFooter(doc, c);
}

bool rowSays(WriteDoc &doc, const flow::TableLayout::Row &row, const char *name, bool byReviewer);
// Whether the start of a cell says it is a cell put in ("cellIns") or a cell taken out ("cellDel"), by the reviewer or by anyone. (Defined with the tracked changes.)
bool cellSays(WriteDoc &doc, const flow::TableLayout::Cell &cell, const char *name, bool byReviewer);
// Whether the cell has a record of a tracked change of its own (put in, deleted, joined, or a change of its look). (Defined with the tracked changes.)
bool cellHasRecords(const flow::TableLayout::Cell &cell);
// Whether a cell has a record of a change that is not one of its properties (put in, taken out, or joined). (Defined with the tracked changes.)
bool cellHasMarks(const flow::TableLayout::Cell &cell);
// The record of a change of a cell: `name` is "cellIns", "cellDel", or "cellMerge", `attributes` what more it says (each cell has an id of its own). (Defined with the tracked changes.)
QByteArray cellMark(WriteDoc &doc, const char *name, const QByteArray &attributes = QByteArray());
// Puts the mark of a deleted cell on each of the cells `cells` (their places in the layout of the table the cursor is in) that has none. (Defined with the tracked changes.)
bool markCellsDeleted(WriteDoc &doc, QTextCursor &c, const QVector<int> &cells);
// Whether any of the paragraphs in `ranges` (from the first) holds a change by someone who is not one of `authors`. (Defined with the settling of changes.)
bool holdsOthers(WriteDoc &doc, const QVector<std::pair<int, int>> &ranges, const QSet<QString> &authors, bool leaveCellMarks = false);
// Takes the records of a change of properties (of the table, its grid, its rows, and its cells) that say nothing changed out of the table the cursor is in, when no cell in it is marked as put in. (Defined with the settling of changes.)
void dropRecordsOfNoChange(WriteDoc &doc, QTextCursor &c);

// Whether Track Changes is on and the table has a row that is an inserted or a deleted row: a command that does not record its change would take part of that row (cells out of it, text of it
// replaced), which leaves the row's marks wrong, so it is not made and `tableNotice` says so.
bool takesTrackedRow(WriteDoc &doc, const View &v)
{
    if (!doc.trackChanges() || untrackedEditActive() || !trackedMarksCanBeResolved(doc)) return false;   // (where the person cannot resolve the marks, nothing is turned down: the change is made and said not to be recorded)
    const flow::TableLayout &t = *v.layout;
    for (int r = 0; r < t.rowCount(); ++r)
        if (rowSays(doc, t.row(r), "ins", false) || rowSays(doc, t.row(r), "del", false)) {
            doc.tableNotice = trackedRowsText();
            return true;
        }
    return false;
}

constexpr int kMostTrackedColumnRows = 5000;   // a column put in or taken out with Track Changes on marks a cell in each row; the same figure as the rows Compare marks (real tables have under 500)

QString tableText(const char *text) { return QCoreApplication::translate("jp::write::Tables", text); }

// Whether a table of so many rows, grid columns, and cells is past what the file's reader takes (it keeps a bigger one whole, as a stand-in, when the file is opened): a command
// that would make one says so and does nothing.
bool pastTheLimits(WriteDoc &doc, int rows, int columns, qint64 cells)
{
    if (rows > office::wml::kMaxTableRows) return !refuse(doc, tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "A table can have at most 20,000 rows.")));
    if (columns > office::wml::kMaxTableColumns) return !refuse(doc, tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "A table can have at most 256 columns.")));
    if (cells > office::wml::kMaxTableCellsEach) return !refuse(doc, tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "A table can have at most 50,000 cells.")));
    return false;
}

// A row that is made while Track Changes is on is an inserted row: the start of the row with the mark (the person and the time) among its properties. (Defined with the tracked changes.)
QByteArray markRowInserted(WriteDoc &doc, const QByteArray &open);
// Puts the mark `tag` ("ins" or "del") on the end of each of the paragraphs (by number) that does not have the reviewer's mark of that kind. (Defined with the tracked changes.)
void markParagraphs(WriteDoc &doc, const QVector<int> &blocks, const char *tag, bool fresh = false);

// The look of a table as it is before a command that records a change of it, and putting the records on the table once the command is done. (Defined after the table's parts.)
struct LookChange;
std::shared_ptr<LookChange> beginLookChange(WriteDoc &doc, const QTextCursor &c, bool allRows, int depth = -1);
void endLookChange(WriteDoc &doc, QTextCursor &c, const std::shared_ptr<LookChange> &look, int insertedColumn = -1);

// The rows and columns of the cells a selection is in (grid columns, so a cell that spans columns has all of them).
struct Area {
    int r0 = 0, r1 = 0, c0 = 0, c1 = 0;
};

// With Track Changes on, deletes the rows r0 to r1 of the table of `v` as a tracked change: the words in them are marked deleted and each row says it is deleted. False (nothing done) when every
// one of the rows was inserted by the reviewer, which are taken out for good as untracked changes always are. (Defined with the tracked changes.)
bool trackedDeleteRows(WriteDoc &doc, QTextCursor &c, const std::shared_ptr<View> &v, int r0, int r1);
// Whether one of the rows r0 to r1 is part of a vertical merge (a cell that goes down through rows): such a row is deleted without a record, as no other program records it.
bool rowsInVerticalMerge(const View &v, int r0, int r1);

Area areaOf(const View &v, const QTextCursor &c)
{
    const flow::TableLayout &t = *v.layout;
    const QTextDocument *d = c.document();
    int a = c.selectionStart(), b = c.selectionEnd();
    if (c.hasSelection() && b > a && d->findBlock(b).position() == b && d->findBlock(b).length() > 1) --b;   // (the selection ends where a paragraph with something in it begins: it is not in that one; an empty one has no more to select)
    int ca = t.cellOfPosition(a), cb = t.cellOfPosition(b);
    if (ca < 0) ca = cb;
    if (cb < 0) cb = ca;
    Area area;
    if (ca < 0) return area;
    const flow::TableLayout::Cell &x = t.cell(ca), &y = t.cell(cb);
    area.r0 = std::min(x.row, y.row);
    area.r1 = std::max(x.row + x.rows, y.row + y.rows) - 1;
    area.c0 = std::min(x.col, y.col);
    area.c1 = std::max(x.col + x.span, y.col + y.span) - 1;
    return area;
}

// ---- the file's bytes of a table's parts

// The start of a row, a cell, or a table as the file's bytes (see tablemodel.h) read as XML: they are written under the declarations of the root of the part they
// came from, so they are read under a root that has the usual ones. `element` is the element they are the start of; false when they can't be read.
bool parseKept(XmlTree *t, const QByteArray &start, const char *closing, int *element)
{
    static const QByteArray declarations =
        " xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\""
        " xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\""
        " xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\" xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\""
        " xmlns:m=\"http://schemas.openxmlformats.org/officeDocument/2006/math\" xmlns:v=\"urn:schemas-microsoft-com:vml\" xmlns:o=\"urn:schemas-microsoft-com:office:office\""
        " xmlns:w10=\"urn:schemas-microsoft-com:office:word\" xmlns:w14=\"http://schemas.microsoft.com/office/word/2010/wordml\""
        " xmlns:w15=\"http://schemas.microsoft.com/office/word/2012/wordml\" xmlns:wp14=\"http://schemas.microsoft.com/office/word/2010/wordprocessingDrawing\""
        " xmlns:wps=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\"";
    if (!t->parse("<w:keep" + declarations + ">" + start + closing + "</w:keep>", nullptr)) return false;
    *element = t->firstChild(t->root());
    return *element >= 0;
}

// The start of a row for a new one beside it: no attributes, and what the row says of its height and of keeping its cells together, not that it is a header.
QByteArray rowOpenFor(const QByteArray &open)
{
    XmlTree t;
    int tr = -1;
    if (!parseKept(&t, open, "</w:tr>", &tr)) return "<w:tr>";
    QByteArray out = "<w:tr>", pr;
    for (int c = t.firstChild(tr); c >= 0; c = t.next(c)) {
        if (t.is(c, "tblPrEx")) {
            out += t.raw(c);
        } else if (t.is(c, "trPr")) {
            for (int k = t.firstChild(c); k >= 0; k = t.next(k))
                if (t.is(k, "cantSplit") || t.is(k, "trHeight") || t.is(k, "gridBefore") || t.is(k, "wBefore") || t.is(k, "gridAfter") || t.is(k, "wAfter")) pr += t.raw(k);
        }
    }
    if (!pr.isEmpty()) out += "<w:trPr>" + pr + "</w:trPr>";
    return out;
}

// A row's start with the gaps it leaves before its first cell and after its last said as given (grid columns, and the widths in twentieths of a point that the row
// says of them: a width the row did not say is not added), and what else the row said as it was.
QByteArray rowOpenWithGaps(const QByteArray &open, int before, int beforeTwips, int after, int afterTwips)
{
    XmlTree t;
    int tr = -1;
    if (!parseKept(&t, open, "</w:tr>", &tr)) return open;
    QByteArray out = t.startTag(tr), pr;
    bool saidBefore = false, saidAfter = false;
    for (int c = t.firstChild(tr); c >= 0; c = t.next(c)) {
        if (t.is(c, "trPr")) {
            for (int k = t.firstChild(c); k >= 0; k = t.next(k)) {
                if (t.is(k, "gridBefore") || t.is(k, "gridAfter")) continue;
                if (t.is(k, "wBefore")) saidBefore = true;
                else if (t.is(k, "wAfter")) saidAfter = true;
                else pr += t.raw(k);
            }
        } else {
            out += t.raw(c);
        }
    }
    QByteArray gaps;
    if (before > 0) {
        gaps += "<w:gridBefore w:val=\"" + QByteArray::number(before) + "\"/>";
        if (saidBefore) gaps += "<w:wBefore w:w=\"" + QByteArray::number(std::max(0, beforeTwips)) + "\" w:type=\"dxa\"/>";
    }
    if (after > 0) {
        gaps += "<w:gridAfter w:val=\"" + QByteArray::number(after) + "\"/>";
        if (saidAfter) gaps += "<w:wAfter w:w=\"" + QByteArray::number(std::max(0, afterTwips)) + "\" w:type=\"dxa\"/>";
    }
    pr = gaps + pr;
    if (!pr.isEmpty()) out += "<w:trPr>" + pr + "</w:trPr>";
    return out;
}

int twipsOf(const QVector<double> &columns, int first, int count)
{
    double w = 0;
    for (int i = first; i < first + count && i < columns.size(); ++i)
        if (i >= 0) w += columns[i];
    return int(std::lround(w * 20));
}

// The same row with other gaps (its cells are the new table's, so it is another row for the table): `columns` are the new grid's widths.
std::shared_ptr<flow::RowData> rowWithGaps(const flow::RowData &old, int before, int after, const QVector<double> &columns)
{
    auto row = std::make_shared<flow::RowData>(old);
    row->before = before;
    row->after = after;
    const RowPart *rp = static_cast<const RowPart *>(old.app.get());
    auto np = std::make_shared<RowPart>(rp ? *rp : RowPart());
    np->open = rowOpenWithGaps(rp ? rp->open : QByteArray("<w:tr>"), before, twipsOf(columns, 0, before), after, twipsOf(columns, int(columns.size()) - after, after));
    row->app = np;
    return row;
}

int tcPrRank(const QByteArray &name)
{
    static const QList<QByteArray> order = {"cnfStyle", "tcW", "gridSpan", "hMerge", "vMerge", "tcBorders", "shd", "noWrap", "tcMar", "textDirection", "tcFitText", "vAlign", "hideMark",
                                            "headers", "cellIns", "cellDel", "cellMerge", "tcPrChange"};
    const int i = int(order.indexOf(name));
    return i < 0 ? 100 : i;
}

// The start of a cell for a new one, or the same one with another width or span or merge: its properties as they were, those three as given (a span of 1 and a
// merge of "" are not written), and no attributes.
QByteArray cellOpenFor(const QByteArray &open, int widthTwips, int span, const QString &vmerge)
{
    XmlTree t;
    QVector<std::pair<int, QByteArray>> kids;
    int tc = -1;
    if (parseKept(&t, open, "</w:tc>", &tc)) {
        const int pr = t.child(tc, "tcPr");
        for (int c = pr >= 0 ? t.firstChild(pr) : -1; c >= 0; c = t.next(c)) {
            const QByteArray name = t.localName(c);
            if (name == "tcW" || name == "gridSpan" || name == "vMerge") continue;
            kids.push_back({tcPrRank(name), t.raw(c)});
        }
    }
    if (widthTwips > 0) kids.push_back({tcPrRank("tcW"), "<w:tcW w:w=\"" + QByteArray::number(widthTwips) + "\" w:type=\"dxa\"/>"});
    if (span > 1) kids.push_back({tcPrRank("gridSpan"), "<w:gridSpan w:val=\"" + QByteArray::number(span) + "\"/>"});
    if (vmerge == QLatin1String("restart")) kids.push_back({tcPrRank("vMerge"), "<w:vMerge w:val=\"restart\"/>"});
    else if (vmerge == QLatin1String("continue")) kids.push_back({tcPrRank("vMerge"), "<w:vMerge/>"});
    std::stable_sort(kids.begin(), kids.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    QByteArray out = "<w:tc>";
    if (!kids.isEmpty()) {
        out += "<w:tcPr>";
        for (const auto &k : kids) out += k.second;
        out += "</w:tcPr>";
    }
    return out;
}

QByteArray gridXml(const QVector<double> &columns)
{
    QByteArray out = "<w:tblGrid>";
    for (double w : columns) out += "<w:gridCol w:w=\"" + QByteArray::number(int(std::lround(w * 20))) + "\"/>";
    return out + "</w:tblGrid>";
}

// ---- making paragraphs and records

// A paragraph's format for the empty paragraph of a new cell like the one it came from: its look, and none of what belongs to that paragraph alone.
QTextBlockFormat emptyLike(QTextBlockFormat bf, int key)
{
    for (int k : {int(prop::RawBefore), int(prop::RawAfter), int(prop::RawBlock), int(prop::ParaAttrs), int(prop::SectionData), int(prop::LastSection), int(prop::MarkFormat),
                  int(prop::NumId), int(prop::NumLevel), int(prop::NumDirect), int(flow::fp::SectionBreakAfter)})
        bf.clearProperty(k);
    bf.clearProperty(tp::BulletChar);
    bf.setObjectIndex(-1);
    bf.setProperty(flow::fp::Cell, key);
    return bf;
}

// A new paragraph before `b` (not in b's cell: the format given), and one after it.
void insertBefore(QTextDocument *d, QTextBlock b, const QTextBlockFormat &bf, const QTextCharFormat &cf)
{
    const QTextBlockFormat oldF = b.blockFormat();
    const QTextCharFormat oldC = b.charFormat();
    const int at = b.position();
    QTextCursor t(d);
    t.setPosition(at);
    t.insertBlock(oldF, oldC);   // (the text keeps its paragraph's format: the empty one before it is given the new one)
    const QTextBlock made = d->findBlock(at);
    QTextCursor(made).setBlockFormat(bf);
    QTextCursor(made).setBlockCharFormat(cf);
}

void insertAfter(QTextDocument *d, QTextBlock b, const QTextBlockFormat &bf, const QTextCharFormat &cf)
{
    QTextCursor t(d);
    t.setPosition(b.position() + b.length() - 1);
    t.insertBlock(bf, cf);
}

QTextCharFormat markOf(const QTextBlock &b) { return markFormat(b); }

// Takes whole paragraphs out, first to last (a paragraph's format is that of its end, so what is taken is from the first one's start to the start of the one after the last,
// and the paragraphs on either side are as they were).
void removeParagraphs(QTextDocument *d, QTextBlock first, QTextBlock last)
{
    const QTextBlock next = last.next(), prev = first.previous();
    if (next.isValid()) {
        // The story's first paragraph holds what the story keeps in it (the last section's properties, its mark's format): the paragraph that comes to be first has them.
        QTextBlockFormat nf = next.blockFormat();
        const QTextCharFormat nc = next.charFormat();
        const bool atStart = !prev.isValid();
        if (atStart) {
            const QTextBlockFormat firstF = first.blockFormat();
            for (int k : {int(prop::LastSection), int(prop::MarkFormat)})
                if (firstF.hasProperty(k)) nf.setProperty(k, firstF.property(k));
            // (A mark that records a change goes with its paragraph here too: the one that comes to be first keeps its own mark.)
            const QTextCharFormat firstMark = markFormat(first);
            if (firstMark.hasProperty(prop::RawRPr) || firstMark.hasProperty(prop::TrackedDeleted)) setStored(nf, prop::MarkFormat, packFormat(nc));
        }
        // (A mark that records a change goes with its paragraph: it is not left on the paragraph that comes after.)
        const bool markedFirst = first.charFormat().hasProperty(prop::RawRPr) || first.charFormat().hasProperty(prop::TrackedDeleted);
        const int firstAt = first.position();
        QTextCursor t(d);
        t.setPosition(first.position());
        t.setPosition(next.position(), QTextCursor::KeepAnchor);
        t.removeSelectedText();
        if (markedFirst && !atStart && d->findBlock(firstAt).charFormat() != nc) QTextCursor(d->findBlock(firstAt)).setBlockCharFormat(nc);
        if (atStart) {
            QTextCursor(d->begin()).setBlockFormat(nf);
            QTextCursor(d->begin()).setBlockCharFormat(nc);
        }
        return;
    }
    // The story's last paragraphs: the one before takes the last one's place (the end of the story is not taken out), with its own format.
    if (prev.isValid()) {
        const QTextBlockFormat pf = prev.blockFormat();
        const QTextCharFormat pc = prev.charFormat();
        const int at = prev.position();
        QTextCursor t(d);
        t.setPosition(first.position() - 1);
        t.setPosition(last.position() + last.length() - 1, QTextCursor::KeepAnchor);
        t.removeSelectedText();
        QTextBlock p = d->findBlock(at);
        QTextCursor(p).setBlockFormat(pf);
        QTextCursor(p).setBlockCharFormat(pc);
        return;
    }
    // Everything: one empty paragraph is left, out of any table.
    QTextCursor t(d);
    t.setPosition(first.position());
    t.setPosition(last.position() + last.length() - 1, QTextCursor::KeepAnchor);
    t.removeSelectedText();
    QTextBlockFormat nf = d->begin().blockFormat();
    nf.clearProperty(flow::fp::Cell);
    nf.clearProperty(prop::RawBefore);
    nf.clearProperty(prop::RawAfter);
    QTextCursor(d->begin()).setBlockFormat(nf);
}

// The paragraph after a table that is the story's last: a story ends with a paragraph that is not in a table.
void keepAParagraphAfter(WriteDoc &doc)
{
    QTextDocument *d = tableStory(doc);
    const QTextBlock last = d->lastBlock();
    if (!cellKeyOf(last)) return;
    QTextCursor t(d);
    t.setPosition(last.position() + last.length() - 1);
    const QString style = doc.defaultParagraphStyle();
    t.insertBlock(doc.styleBlockFormat(style), doc.styleCharFormat(style));
}

// Gives the cells of a table, and the cells of the tables in them, new records, so that the paragraphs of the table can be given their cell's new key. The cells of
// `table` become cells of `newTable` (and `change` may alter the record); the cells of tables in them keep their own tables, and have their new parents; the cell the
// table is in (its key is `stop`, 0 for none) is as it was.
class Rekey {
public:
    Rekey(WriteDoc &doc, const flow::TableData *table, std::shared_ptr<const flow::TableData> newTable, int stop, std::function<void(const flow::CellRecord &, flow::CellRecord *)> change)
        : m_store(&doc.flow().tables), m_old(table), m_new(std::move(newTable)), m_stop(stop), m_change(std::move(change))
    {
    }
    int keyFor(int key)
    {
        if (!key) return 0;
        const auto it = m_map.constFind(key);
        if (it != m_map.constEnd()) return it.value();
        const flow::CellRecord *rec = m_store->get(key);
        if (!rec || rec->table.get() == m_new.get()) return key;   // (a cell that has its new record already: one made for the change)
        flow::CellRecord copy = *rec;
        copy.parent = rec->parent == m_stop ? m_stop : keyFor(rec->parent);
        if (rec->table.get() == m_old) {
            copy.table = m_new;
            if (m_change) m_change(*rec, &copy);
        }
        const int made = m_store->add(copy);
        m_map.insert(key, made);
        return made;
    }

private:
    flow::TableStore *m_store;
    const flow::TableData *m_old;
    std::shared_ptr<const flow::TableData> m_new;
    int m_stop;
    std::function<void(const flow::CellRecord &, flow::CellRecord *)> m_change;
    QHash<int, int> m_map;
};

// Gives the paragraphs of the table (and of the tables in it) their cell's new key.
void applyRekey(WriteDoc &doc, const flow::TableData *table, Rekey *rekey)
{
    QTextDocument *d = tableStory(doc);
    const flow::TableStore &store = doc.flow().tables;
    for (QTextBlock b = d->begin(); b.isValid(); b = b.next()) {
        const int key = cellKeyOf(b);
        if (!key) continue;
        bool involved = false;
        for (const flow::CellRecord *r = store.get(key); r && !involved; r = store.get(r->parent)) involved = r->table.get() == table;
        if (!involved) continue;
        QTextBlockFormat bf = b.blockFormat();
        bf.setProperty(flow::fp::Cell, rekey->keyFor(key));
        QTextCursor(b).setBlockFormat(bf);
    }
}

// What a table the columns of which change is: the same with other columns, its start's grid written as them, and its width (when it says one in twentieths of a point)
// as much more or less as the columns came to. `was` are the columns it had.
std::shared_ptr<flow::TableData> tableWithColumns(const flow::TableData &old, const QVector<double> &columns, const QVector<double> &was)
{
    auto t = std::make_shared<flow::TableData>(old);
    t->columns = columns;
    const TablePart *part = static_cast<const TablePart *>(old.app.get());
    if (part) {
        auto np = std::make_shared<TablePart>(*part);
        np->original.clear();
        np->fingerprint.clear();
        QByteArray grid = gridXml(columns);
        auto mark = std::make_shared<TableMark>(part->mark ? *part->mark : TableMark());
        QByteArray open = part->open;
        qsizetype gridBegin = mark->gridBegin, gridEnd = mark->gridEnd;
        // The width the table says: it goes with the columns.
        if (part->mark && mark->width.stated() && mark->width.isDxa() && mark->width.w > 0 && mark->width.type == QLatin1String("dxa")) {
            XmlTree x;
            int tbl = -1;
            if (parseKept(&x, part->open, "</w:tbl>", &tbl)) {
                const int pr = x.child(tbl, "tblPr");
                const int w = pr >= 0 ? x.child(pr, "tblW") : -1;
                if (w >= 0) {
                    const QByteArray was2 = x.raw(w);
                    const int width = std::max(1, mark->width.w + twipsOf(columns, 0, int(columns.size())) - twipsOf(was, 0, int(was.size())));
                    const QByteArray now = "<w:tblW w:w=\"" + QByteArray::number(width) + "\" w:type=\"dxa\"/>";
                    const qsizetype at = open.indexOf(was2);
                    if (at >= 0) {
                        open.replace(at, was2.size(), now);
                        if (gridBegin >= 0 && at < gridBegin) {
                            gridBegin += now.size() - was2.size();
                            gridEnd += now.size() - was2.size();
                        }
                        mark->width.w = width;
                    }
                }
            }
        }
        if (gridBegin >= 0) {
            // A record of an earlier change of the grid is inside the grid's element: it stays there.
            XmlTree g;
            int ge = -1;
            if (parseKept(&g, open.mid(gridBegin, gridEnd - gridBegin), "", &ge)) {
                const int record = g.child(ge, "tblGridChange");
                if (record >= 0) grid.insert(grid.size() - 12, g.raw(record));
            }
            np->open = open.left(gridBegin) + grid + open.mid(gridEnd);
            mark->gridBegin = gridBegin;
            mark->gridEnd = gridBegin + int(grid.size());
            mark->grid.clear();
            for (double w : columns) mark->grid.push_back(int(std::lround(w * 20)));
        } else {
            // (A file that had no grid: it has one now, after the table's properties.)
            np->open = open + grid;
            mark->gridBegin = int(open.size());
            mark->gridEnd = mark->gridBegin + int(grid.size());
        }
        np->mark = mark;
        t->app = np;
    }
    return t;
}

// The parent of the cells of the table: the cell it is in (0 when it is not in one).
int parentOf(const View &v)
{
    return v.layout->cellCount() ? v.layout->cell(0).rec->parent : 0;
}

int columnCountOf(const flow::TableLayout &t)
{
    int n = 0;
    for (int i = 0; i < t.cellCount(); ++i) n = std::max(n, t.cell(i).col + t.cell(i).span);
    return n;
}

QVector<double> columnWidthsOf(const flow::TableLayout &t)
{
    QVector<double> w = t.data().columns;
    const int n = columnCountOf(t);
    double pad = 0;
    int counted = 0;
    for (double x : std::as_const(w))
        if (x > 0) {
            pad += x;
            ++counted;
        }
    pad = counted ? pad / counted : 72;
    while (w.size() < n) w.push_back(pad);
    return w;
}

QTextBlock firstBlockOf(const View &v, QTextDocument *d) { return d->findBlock(v.index.refs()[size_t(v.first)].pos); }
QTextBlock lastBlockOf(const View &v, QTextDocument *d) { return d->findBlock(v.index.refs()[size_t(v.last - 1)].pos); }

// The paragraph a table nested in a cell is replaced with when the cell has nothing else: an empty one in the cell.
void keepCellParagraph(WriteDoc &doc, int cellKey, int atPosition)
{
    if (!cellKey) return;
    QTextDocument *d = tableStory(doc);
    for (QTextBlock b = d->begin(); b.isValid(); b = b.next())
        if (cellKeyOf(b) == cellKey) return;
    // (None is left: one is made where the table was.)
    QTextBlock at = d->findBlock(atPosition);
    const QString style = doc.defaultParagraphStyle();
    QTextBlockFormat bf = doc.styleBlockFormat(style);
    bf.setProperty(flow::fp::Cell, cellKey);
    QTextCursor t(d);
    t.setPosition(std::clamp(atPosition, 0, std::max(0, d->characterCount() - 1)));
    t.insertBlock(bf, doc.styleCharFormat(style));
    Q_UNUSED(at);
}

// A row after (or before) row `ref` of a table, with a cell for each of the reference row's, like them and empty.
void addRow(WriteDoc &doc, View &v, int ref, bool below)
{
    flow::TableLayout &t = *v.layout;
    QTextDocument *d = tableStory(doc);
    flow::TableStore &store = doc.flow().tables;
    const flow::TableLayout::Row &refRow = t.row(ref);
    auto row = std::make_shared<flow::RowData>(*refRow.data);
    row->header = false;
    {
        const RowPart *rp = static_cast<const RowPart *>(refRow.data->app.get());
        // (A hidden row is made no height: a row beside it is as high as the file says that row is, which is a row of any other kind.)
        if (rp && rp->hidden) {
            row->height = rp->height;
            row->exact = rp->exact;
        }
        auto np = std::make_shared<RowPart>();
        if (rp) {
            np->height = rp->height;
            np->exact = rp->exact;
        }
        np->open = rowOpenFor(rp ? rp->open : QByteArray("<w:tr>"));
        if (doc.trackChanges() && !untrackedEditActive()) np->open = markRowInserted(doc, np->open);
        row->app = np;
    }
    struct NewParagraph {
        QTextBlockFormat bf;
        QTextCharFormat cf;
    };
    QVector<NewParagraph> made;
    for (int i = refRow.cell0; i < refRow.cell0 + refRow.cells; ++i) {
        const flow::TableLayout::Cell &cell = t.cell(i);
        flow::CellRecord rec = *cell.rec;
        rec.row = row;
        // (The cell of a hidden row has none of its lines and margins: a cell beside it has those the file gave it.)
        if (const CellPart *own = static_cast<const CellPart *>(cell.rec->cell.app.get()); own && own->shown) rec.cell = *own->shown;
        // A cell beside others that are joined down is joined if the row it is in goes on being: below a row whose cell goes on in the next, above a row that continues one.
        bool continues = false;
        if (below) {
            if (ref + 1 < t.rowCount()) {
                const flow::TableLayout::Row &after = t.row(ref + 1);
                for (int j = after.cell0; j < after.cell0 + after.cells; ++j)
                    if (t.cell(j).col == cell.col && t.cell(j).covered) continues = true;
            }
        } else {
            continues = cell.covered;
        }
        rec.cell.vmerge = continues ? flow::CellData::VMerge::Continue : flow::CellData::VMerge::None;
        const CellPart *cp = static_cast<const CellPart *>(cell.rec->cell.app.get());
        auto np = std::make_shared<CellPart>();
        np->open = cellOpenFor(cp ? cp->open : QByteArray("<w:tc>"), int(std::lround(cell.w * 20)), cell.span, continues ? QStringLiteral("continue") : QString());
        if (cp) np->layer = cp->layer;
        rec.cell.app = np;
        const int key = store.add(rec);
        const QTextBlock like = d->findBlock(cell.from);
        made.push_back({emptyLike(like.blockFormat(), key), markOf(like)});
    }
    // (Each new paragraph is an empty one, a place on from the one before it: they are put by place, not by the paragraph they go beside, for that one may be as empty as they are.)
    if (below) {
        int at = refRow.to - 1;
        for (const NewParagraph &n : std::as_const(made)) {
            insertAfter(d, d->findBlock(at), n.bf, n.cf);
            ++at;
        }
    } else {
        int at = refRow.from;
        for (const NewParagraph &n : std::as_const(made)) {
            insertBefore(d, d->findBlock(at), n.bf, n.cf);
            ++at;
        }
    }
    // The paragraph of each new cell says its mark is inserted too.
    if (doc.trackChanges() && !untrackedEditActive()) {
        QSet<int> keys;
        for (const NewParagraph &n : std::as_const(made)) keys.insert(n.bf.intProperty(flow::fp::Cell));
        QVector<int> numbers;
        for (QTextBlock b = d->findBlock(refRow.from); b.isValid() && numbers.size() < made.size(); b = b.next())
            if (keys.contains(cellKeyOf(b))) numbers.push_back(b.blockNumber());
        markParagraphs(doc, numbers, "ins", true);   // (the paragraphs are made like the ones beside them, and have the marks of those: each is given its own)
    }
}

} // namespace

CellRoom cellRoomAt(WriteDoc &doc, QTextDocument *story, int position)
{
    CellRoom room;
    const TableStoryScope inStory(doc, story);
    const auto v = viewAt(doc, position);
    const int i = v ? v->layout->cellOfPosition(position) : -1;
    if (i < 0) return room;
    const flow::TableLayout::Cell &cell = v->layout->cell(i);
    room.width = std::max(kLeastCellRoom, v->layout->innerWidth(cell));
    room.turned = cell.rec->cell.direction != flow::CellDirection::Horizontal;
    return room;
}

CellPlace cellPlace(WriteDoc &doc, const QTextCursor &c)
{
    const CursorStoryScope inStory(doc, c);
    CellPlace p;
    const auto v = viewAt(doc, c.position());
    if (!v) return p;
    const int i = v->layout->cellOfPosition(c.position());
    if (i < 0) return p;
    p.inTable = true;
    p.row = v->layout->cell(i).row;
    p.column = v->layout->cell(i).col;
    p.rows = v->layout->rowCount();
    p.columns = columnCountOf(*v->layout);
    return p;
}

void giveCellKey(QTextBlock first, QTextBlock last, int key)
{
    for (QTextBlock b = first; b.isValid(); b = b.next()) {
        QTextBlockFormat bf = b.blockFormat();
        if (bf.intProperty(flow::fp::Cell) != key) {
            if (key) bf.setProperty(flow::fp::Cell, key);
            else bf.clearProperty(flow::fp::Cell);
            QTextCursor(b).setBlockFormat(bf);
        }
        if (b == last) break;
    }
}

bool removeSelectionAcrossCells(WriteDoc &doc, QTextCursor &c)
{
    const CursorStoryScope inStory(doc, c);
    TableCommand command(doc, true);   // (the keys it takes out of the story go with the step that the caller's edit makes; the caller's edit is tracked)
    if (!c.hasSelection() || doc.flow().tables.isEmpty()) return false;
    QTextDocument *d = c.document();
    const int from = c.selectionStart(), to = c.selectionEnd();
    const QTextBlock a = d->findBlock(from), b = d->findBlock(to);
    if (a == b) return false;
    QSet<int> keys;
    for (QTextBlock blk = a; blk.isValid(); blk = blk.next()) {
        keys.insert(cellKeyOf(blk));
        if (blk == b) break;
    }
    if (keys.size() == 1) return false;   // (in one cell, or none in a table: the paragraphs are joined as anywhere)
    c.beginEditBlock();
    QTextCursor sel(d);
    sel.setPosition(from);
    sel.setPosition(to, QTextCursor::KeepAnchor);
    // The tables the selection holds whole are taken out, last first.
    {
        flow::TableIndex index;
        index.rebuild(d, doc.flow().tables);
        QVector<std::pair<int, int>> whole;
        for (const flow::TableIndex::Span &s : index.spans())
            if (from <= s.from && to >= s.to - 1) whole.push_back({s.from, s.to});
        for (const auto &w : whole) retireRange(doc, w.first, w.second);
        for (int i = int(whole.size()) - 1; i >= 0; --i) removeParagraphs(d, d->findBlock(whole[i].first), d->findBlock(whole[i].second - 1));
        if (!whole.isEmpty()) keepAParagraphAfter(doc);
    }
    if (sel.hasSelection()) {
        const int f = sel.selectionStart(), t = sel.selectionEnd();
        QSet<int> left;
        const QTextBlock fb = d->findBlock(f), tb = d->findBlock(t);
        for (QTextBlock blk = fb; blk.isValid(); blk = blk.next()) {
            left.insert(cellKeyOf(blk));
            if (blk == tb) break;
        }
        if (left.size() <= 1) {
            // (What is left of the selection is in one place: the paragraphs it has are joined, as when what was between them has gone.)
            QTextCursor again(d);
            again.setPosition(f);
            again.setPosition(t, QTextCursor::KeepAnchor);
            removeSelection(doc, again);
        } else {
            // Each stretch of the selection that is in one cell, or in none, is deleted on its own, so that what is in another cell is not joined to it.
            struct Stretch {
                int first, last;
            };
            QVector<Stretch> stretches;
            int key = -1;
            for (QTextBlock blk = fb; blk.isValid(); blk = blk.next()) {
                const int k = cellKeyOf(blk);
                if (k != key || stretches.isEmpty()) stretches.push_back({blk.position(), blk.position()});
                else stretches.last().last = blk.position();
                key = k;
                if (blk == tb) break;
            }
            for (int i = int(stretches.size()) - 1; i >= 0; --i) {
                const QTextBlock last = d->findBlock(stretches[i].last);
                const int start = std::max(f, stretches[i].first), end = std::min(t, last.position() + last.length() - 1);
                if (end <= start) continue;
                QTextCursor part(d);
                part.setPosition(start);
                part.setPosition(end, QTextCursor::KeepAnchor);
                removeSelection(doc, part);
            }
        }
    }
    c.setPosition(std::min(from, d->characterCount() - 1));
    c.endEditBlock();
    return true;
}

void insertTableRow(WriteDoc &doc, QTextCursor &c, bool below) { insertTableRows(doc, c, below, 0); }

void insertTableRows(WriteDoc &doc, QTextCursor &c, bool below, int rows)
{
    if (notInThisStory(doc, c)) return;
    const CursorStoryScope inStory(doc, c);
    if (lockedByControl(c)) return;   // (a content control keeps what is in it)
    TableCommand command(doc, true);
    auto v = viewAt(doc, c.selectionStart());
    if (!v) return;
    const Area area = areaOf(*v, c);
    const int count = rows > 0 ? rows : area.r1 - area.r0 + 1;   // (as many as the rows the selection covers, unless a number is asked for: all are made beside the row the caret is in, with one layout)
    if (pastTheLimits(doc, v->layout->rowCount() + count, columnCountOf(*v->layout), v->layout->cellCount() + qint64(count) * v->layout->row(below ? area.r1 : area.r0).cells)) return;
    c.beginEditBlock();
    for (int n = 0; n < count; ++n) addRow(doc, *v, below ? area.r1 : area.r0, below);
    restyleTable(doc, c);
    c.endEditBlock();
}

bool insertTableRowRuns(WriteDoc &doc, const QVector<RowRun> &runs)
{
    if (runs.isEmpty()) return true;
    QTextCursor first = runs.first().at;
    if (lockedByControl(first)) return false;
    TableCommand command(doc, true);
    auto v = viewAt(doc, first.selectionStart());
    if (!v) return false;
    struct Place {
        int ref, count, point;   // (the row it is beside, how many, and where in the text the new rows go: the places are worked from the last, so that those before are where they were)
        bool below;
    };
    QVector<Place> places;
    qint64 cells = v->layout->cellCount();
    int rows = v->layout->rowCount();
    for (const RowRun &r : runs) {
        const Area area = areaOf(*v, r.at);
        const int ref = r.below ? area.r1 : area.r0;
        if (area.r1 < area.r0 || ref < 0 || ref >= v->layout->rowCount() || r.count <= 0) return false;
        const flow::TableLayout::Row &row = v->layout->row(ref);
        places.push_back({ref, r.count, r.below ? row.to - 1 : row.from, r.below});
        rows += r.count;
        cells += qint64(r.count) * row.cells;
    }
    if (pastTheLimits(doc, rows, columnCountOf(*v->layout), cells)) return false;
    std::stable_sort(places.begin(), places.end(), [](const Place &a, const Place &b) { return a.point > b.point; });
    first.beginEditBlock();
    for (const Place &p : std::as_const(places))
        for (int n = 0; n < p.count; ++n) addRow(doc, *v, p.ref, p.below);
    restyleTable(doc, first);
    first.endEditBlock();
    return true;
}

void insertTableColumns(WriteDoc &doc, QTextCursor &c, bool right, int count)
{
    if (notInThisStory(doc, c)) return;
    const CursorStoryScope inStory(doc, c);
    if (count <= 0) return;
    if (lockedByControl(c)) return;
    TableCommand command(doc, trackedMarksCanBeResolved(doc));
    const auto v = viewAt(doc, c.selectionStart());
    if (!v) return;
    // (All or none: the grid after the last is looked at before the first is put in.)
    if (pastTheLimits(doc, v->layout->rowCount(), columnCountOf(*v->layout) + count, v->layout->cellCount() + qint64(v->layout->rowCount()) * count)) return;
    c.beginEditBlock();
    for (int n = 0; n < count; ++n) insertTableColumn(doc, c, right);
    c.endEditBlock();
}

void insertTableColumn(WriteDoc &doc, QTextCursor &c, bool right)
{
    if (notInThisStory(doc, c)) return;
    const CursorStoryScope inStory(doc, c);
    if (lockedByControl(c)) return;   // (a content control keeps what is in it)
    TableCommand command(doc, trackedMarksCanBeResolved(doc));   // (a change of the look is recorded)
    const auto look = beginLookChange(doc, c, true);
    auto v = viewAt(doc, c.selectionStart());
    if (!v) return;
    flow::TableLayout &t = *v->layout;
    const Area area = areaOf(*v, c);
    QTextDocument *d = tableStory(doc);
    flow::TableStore &store = doc.flow().tables;
    const int gc = right ? area.c1 + 1 : area.c0;      // the place in the grid of the new column
    const int refColumn = right ? area.c1 : area.c0;
    QVector<double> columns = columnWidthsOf(t);
    const double width = columns.value(std::min(refColumn, int(columns.size()) - 1), 72.0);
    QVector<double> wider = columns;
    wider.insert(std::min(gc, int(wider.size())), width);
    if (pastTheLimits(doc, t.rowCount(), int(wider.size()), t.cellCount() + qint64(t.rowCount()))) return;
    if (look && t.rowCount() > kMostTrackedColumnRows) {
        refuse(doc, tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "Track Changes can mark a new column in at most 5,000 rows. Turn Track Changes off to insert this column.")));
        return;
    }
    std::shared_ptr<flow::TableData> table = tableWithColumns(t.data(), wider, columns);
    c.beginEditBlock();
    // A cell in each row: before the cell that begins at the new column, or after the last; a cell the new column is inside of is made one wider.
    struct Add {
        int position;       // where the paragraph goes
        bool before;
        flow::CellRecord rec;
        QTextBlockFormat bf;
        QTextCharFormat cf;
    };
    QVector<Add> adds;
    QHash<const flow::CellRecord *, int> widened;
    QHash<const flow::RowData *, std::shared_ptr<flow::RowData>> newRows;   // rows whose gap the new column is in: the gap is a column wider and the row has no new cell
    const int was = int(columns.size());
    for (int r = 0; r < t.rowCount(); ++r) {
        const flow::TableLayout::Row &row = t.row(r);
        {
            const flow::RowData &rd = *row.data;
            const bool inBefore = rd.before > 0 && gc < rd.before, inAfter = !inBefore && rd.after > 0 && gc > was - rd.after;
            if (inBefore || inAfter) {
                newRows.insert(row.data, rowWithGaps(rd, rd.before + (inBefore ? 1 : 0), rd.after + (inAfter ? 1 : 0), wider));
                continue;
            }
        }
        int cover = -1, last = -1;
        for (int i = row.cell0; i < row.cell0 + row.cells; ++i) {
            const flow::TableLayout::Cell &cell = t.cell(i);
            last = i;
            if (cell.col <= gc && gc < cell.col + cell.span) cover = i;
        }
        if (last < 0) continue;
        if (cover >= 0 && t.cell(cover).col < gc) {
            widened.insert(t.cell(cover).rec, 1);
            continue;
        }
        // The cell that is beside the new one: the one the column begins at (or, in the gap a row leaves before its first cell, that cell), or the last.
        const bool before = cover >= 0 || gc <= t.cell(row.cell0).col;
        const flow::TableLayout::Cell &beside = t.cell(cover >= 0 ? cover : before ? row.cell0 : last);
        if (cover < 0 && !before && t.cell(last).col + t.cell(last).span < gc) continue;   // (a row that stops short of the column)
        flow::CellRecord rec = *beside.rec;
        rec.table = table;
        rec.cell.span = 1;
        rec.cell.vmerge = flow::CellData::VMerge::None;
        const CellPart *cp = static_cast<const CellPart *>(beside.rec->cell.app.get());
        auto np = std::make_shared<CellPart>();
        np->open = cellOpenFor(cp ? cp->open : QByteArray("<w:tc>"), int(std::lround(width * 20)), 1, QString());
        if (cp) np->layer = cp->layer;
        rec.cell.app = np;
        const int key = store.add(rec);
        const QTextBlock like = d->findBlock(beside.from);
        Add add;
        add.before = before;
        add.position = before ? beside.from : t.cell(last).to - 1;
        add.rec = rec;
        add.bf = emptyLike(like.blockFormat(), key);
        add.cf = markOf(like);
        adds.push_back(add);
    }
    // (From the last row up, so that where the first ones go is where it was.)
    std::sort(adds.begin(), adds.end(), [](const Add &a, const Add &b) { return a.position > b.position; });
    for (const Add &a : std::as_const(adds)) {
        const QTextBlock at = d->findBlock(a.position);
        if (a.before) insertBefore(d, at, a.bf, a.cf);
        else insertAfter(d, at, a.bf, a.cf);
    }
    // The other cells of the table have the table as it is now, the ones with the new column inside them a column more.
    const int stop = parentOf(*v);
    const int at = c.selectionStart();
    auto changed = [&](const flow::CellRecord &old, flow::CellRecord *rec) {
        const auto row = newRows.constFind(old.row.get());
        if (row != newRows.constEnd()) rec->row = row.value();
        if (!widened.contains(&old)) return;
        ++rec->cell.span;
        const CellPart *cp = static_cast<const CellPart *>(old.cell.app.get());
        // (The width the file says for it is the old and the new column's together.)
        double w = 0;
        for (int i = 0; i < t.cellCount(); ++i)
            if (t.cell(i).rec == &old) w = t.cell(i).w + width;
        auto np = std::make_shared<CellPart>(cp ? *cp : CellPart());
        np->open = cellOpenFor(cp ? cp->open : QByteArray("<w:tc>"), int(std::lround(w * 20)), rec->cell.span,
                               old.cell.vmerge == flow::CellData::VMerge::Restart ? QStringLiteral("restart") : old.cell.vmerge == flow::CellData::VMerge::Continue ? QStringLiteral("continue") : QString());
        rec->cell.app = np;
    };
    (void)at;
    Rekey rekey(doc, &t.data(), table, stop, changed);
    applyRekey(doc, &t.data(), &rekey);
    restyleTable(doc, c);
    endLookChange(doc, c, look, gc);
    c.endEditBlock();
}

void deleteTable(WriteDoc &doc, QTextCursor &c)
{
    if (notInThisStory(doc, c)) return;
    const CursorStoryScope inStory(doc, c);
    if (lockedByControl(c)) return;   // (a content control keeps what is in it)
    TableCommand command(doc, true);
    auto v = viewAt(doc, c.selectionStart());
    if (!v) return;
    if (doc.trackChanges() && !untrackedEditActive()) {
        if (rowsInVerticalMerge(*v, 0, v->layout->rowCount() - 1)) command.declineTracking();
        else if (trackedDeleteRows(doc, c, v, 0, v->layout->rowCount() - 1)) return;
    }
    QTextDocument *d = tableStory(doc);
    const int stop = parentOf(*v);
    const int at = v->index.refs()[size_t(v->first)].pos;
    retireRange(doc, at, v->index.refs()[size_t(v->last - 1)].end);
    c.beginEditBlock();
    removeParagraphs(d, firstBlockOf(*v, d), lastBlockOf(*v, d));
    if (stop) keepCellParagraph(doc, stop, std::min(at, d->characterCount() - 1));
    keepAParagraphAfter(doc);
    c.setPosition(std::clamp(at, 0, std::max(0, d->characterCount() - 1)));
    c.endEditBlock();
}

void deleteTableRows(WriteDoc &doc, QTextCursor &c)
{
    if (notInThisStory(doc, c)) return;
    const CursorStoryScope inStory(doc, c);
    if (lockedByControl(c)) return;   // (a content control keeps what is in it)
    TableCommand command(doc, true);
    auto v = viewAt(doc, c.selectionStart());
    if (!v) return;
    flow::TableLayout &t = *v->layout;
    const Area area = areaOf(*v, c);
    if (area.r0 == 0 && area.r1 >= t.rowCount() - 1) {
        deleteTable(doc, c);
        return;
    }
    if (doc.trackChanges() && !untrackedEditActive()) {
        if (rowsInVerticalMerge(*v, area.r0, area.r1)) command.declineTracking();
        else if (trackedDeleteRows(doc, c, v, area.r0, area.r1)) return;
    }
    QTextDocument *d = tableStory(doc);
    flow::TableStore &store = doc.flow().tables;
    retireRange(doc, v->index.refs()[size_t(v->first)].pos, v->index.refs()[size_t(v->last - 1)].end);
    c.beginEditBlock();
    // A cell joined down that begins in a row that goes, and goes on below: the next row's cell is what it was (the first of the cells joined, or on its own now).
    const int after = area.r1 + 1;
    if (after < t.rowCount()) {
        const flow::TableLayout::Row &next = t.row(after);
        for (int r = area.r0; r <= area.r1; ++r) {
            const flow::TableLayout::Row &row = t.row(r);
            for (int i = row.cell0; i < row.cell0 + row.cells; ++i) {
                const flow::TableLayout::Cell &cell = t.cell(i);
                if (cell.covered || cell.rows <= 1 || cell.row + cell.rows - 1 < after) continue;
                const int left = cell.row + cell.rows - after;   // the rows of it that are left, from `after`
                for (int j = next.cell0; j < next.cell0 + next.cells; ++j) {
                    const flow::TableLayout::Cell &below = t.cell(j);
                    if (below.col != cell.col || !below.covered) continue;
                    flow::CellRecord rec = *below.rec;
                    rec.cell.vmerge = left > 1 ? flow::CellData::VMerge::Restart : flow::CellData::VMerge::None;
                    const CellPart *cp = static_cast<const CellPart *>(below.rec->cell.app.get());
                    auto np = std::make_shared<CellPart>(cp ? *cp : CellPart());
                    np->open = cellOpenFor(cp ? cp->open : QByteArray("<w:tc>"), int(std::lround(below.w * 20)), below.span, left > 1 ? QStringLiteral("restart") : QString());
                    rec.cell.app = np;
                    giveCellKey(d->findBlock(below.from), d->findBlock(below.to - 1), store.add(rec));
                }
            }
        }
    }
    // The kept pieces between the rows that go (a content control's start or end) whose partners are not among them: they go to what is left after the rows, so that a control is
    // neither cut in two nor dropped with a row. (The pieces with partners go with the rows.)
    QVector<office::wml::Block> carry;
    {
        QVector<office::wml::Block> pieces;
        for (int r = area.r0; r <= area.r1; ++r)
            if (const RowPart *rp = static_cast<const RowPart *>(t.row(r).data->app.get())) pieces += rp->before;
        QVector<int> open;
        QVector<bool> keep(pieces.size(), false);
        for (int i = 0; i < pieces.size(); ++i) {
            if (pieces[i].role == Inline::Open) {
                open.push_back(i);
            } else if (pieces[i].role == Inline::Close) {
                int at = int(open.size()) - 1;
                while (at >= 0 && pieces[open[at]].tag != pieces[i].tag) --at;
                if (at >= 0) open.resize(at);
                else keep[i] = true;
            }
        }
        for (const int i : std::as_const(open)) keep[i] = true;
        for (int i = 0; i < pieces.size(); ++i)
            if (keep[i]) carry << pieces[i];
    }
    const flow::RowData *carriedTo = after < t.rowCount() ? t.row(after).data : nullptr;
    std::shared_ptr<flow::RowData> carriedRow;
    std::shared_ptr<flow::TableData> carriedTable;
    if (!carry.isEmpty()) {
        carriedTable = std::make_shared<flow::TableData>(t.data());
        if (carriedTo) {
            carriedRow = std::make_shared<flow::RowData>(*carriedTo);
            const RowPart *rp = static_cast<const RowPart *>(carriedTo->app.get());
            auto np = std::make_shared<RowPart>(rp ? *rp : RowPart());
            np->before = carry + np->before;
            carriedRow->app = np;
        } else {
            const TablePart *tp = static_cast<const TablePart *>(t.data().app.get());
            auto np = std::make_shared<TablePart>(tp ? *tp : TablePart());
            np->after = carry + np->after;
            carriedTable->app = np;
        }
    }
    const int at = t.row(area.r0).from;
    removeParagraphs(d, d->findBlock(t.row(area.r0).from), d->findBlock(t.row(area.r1).to - 1));
    if (carriedTable) {
        const int stop = parentOf(*v);
        auto changed = [&](const flow::CellRecord &old, flow::CellRecord *rec) {
            if (carriedRow && old.row.get() == carriedTo) rec->row = carriedRow;
        };
        Rekey rekey(doc, &t.data(), carriedTable, stop, changed);
        applyRekey(doc, &t.data(), &rekey);
    }
    c.setPosition(std::clamp(at, 0, std::max(0, d->characterCount() - 1)));
    restyleTable(doc, c);
    c.endEditBlock();
}

void deleteTableColumns(WriteDoc &doc, QTextCursor &c)
{
    if (notInThisStory(doc, c)) return;
    const CursorStoryScope inStory(doc, c);
    if (lockedByControl(c)) return;   // (a content control keeps what is in it)
    TableCommand command(doc, trackedMarksCanBeResolved(doc));
    auto v = viewAt(doc, c.selectionStart());
    if (!v) return;
    flow::TableLayout &t = *v->layout;
    const Area area = areaOf(*v, c);
    const QVector<double> columns = columnWidthsOf(t);
    const bool wholeTable = area.c0 <= 0 && area.c1 >= columns.size() - 1;
    std::optional<UntrackedEdit> plain;
    std::optional<QTextCursor> stay;   // (a place in the table that the edit keeps, once the cells go for good)
    if (!wholeTable && doc.trackChanges() && !untrackedEditActive() && trackedMarksCanBeResolved(doc)) {
        // With Track Changes on the cells stay, each marked as a deleted cell (a cell the columns only part of is joined across them: it stays, and gets narrower when the change is accepted).
        if (t.rowCount() > kMostTrackedColumnRows) {
            refuse(doc, tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "Track Changes can mark deleted cells in at most 5,000 rows. Turn Track Changes off to delete these cells.")));
            return;
        }
        QVector<int> targets;
        QVector<std::pair<int, int>> ranges;
        bool own = true;
        for (int r = 0; r < t.rowCount(); ++r)
            for (int i = t.row(r).cell0; i < t.row(r).cell0 + t.row(r).cells; ++i) {
                const flow::TableLayout::Cell &cell = t.cell(i);
                const int count = std::min(cell.col + cell.span - 1, area.c1) - std::max(cell.col, area.c0) + 1;
                if (count <= 0 || count < cell.span) continue;
                targets.push_back(i);
                ranges.push_back({cell.from, cell.to});
                own = own && cellSays(doc, cell, "cellIns", true);
            }
        std::sort(ranges.begin(), ranges.end());
        if (targets.isEmpty()) {
            command.declineTracking();
        } else if (own && !holdsOthers(doc, ranges, {doc.reviewer()})) {
            plain.emplace();   // (cells that this person put in and that nobody else has changed go for good, as rejecting their insertion would take them)
            const QSet<int> going(targets.cbegin(), targets.cend());
            for (int i = 0; i < t.cellCount() && !stay; ++i)
                if (!going.contains(i)) {
                    stay.emplace(tableStory(doc));
                    stay->setPosition(t.cell(i).from);
                }
        } else {
            markCellsDeleted(doc, c, targets);
            return;
        }
    }
    if (takesTrackedRow(doc, *v)) return;
    if (wholeTable) {
        deleteTable(doc, c);
        return;
    }
    QTextDocument *d = tableStory(doc);
    const int gone = area.c1 - area.c0 + 1;
    QVector<double> narrower = columns;
    narrower.remove(area.c0, std::min(gone, int(narrower.size()) - area.c0));
    std::shared_ptr<flow::TableData> table = tableWithColumns(t.data(), narrower, columns);
    retireRange(doc, v->index.refs()[size_t(v->first)].pos, v->index.refs()[size_t(v->last - 1)].end);
    c.beginEditBlock();
    // A cell that is wholly in the columns goes, one that is partly in them has fewer; a row that has no cell left goes.
    struct Cut {
        int from, to;
    };
    QVector<Cut> cuts;
    QVector<Cut> rowsGone;
    QHash<const flow::CellRecord *, int> overlap;
    QHash<const flow::RowData *, std::shared_ptr<flow::RowData>> newRows;   // rows that lose some of a gap before or after their cells
    const int n = int(columns.size());
    auto overlapOf = [&](int a, int b) { return std::max(0, std::min(b, area.c1) - std::max(a, area.c0) + 1); };   // the columns [a, b] that are among the ones taken
    for (int r = 0; r < t.rowCount(); ++r) {
        const flow::TableLayout::Row &row = t.row(r);
        int kept = 0;
        for (int i = row.cell0; i < row.cell0 + row.cells; ++i) {
            const flow::TableLayout::Cell &cell = t.cell(i);
            const int lo = std::max(cell.col, area.c0), hi = std::min(cell.col + cell.span - 1, area.c1);
            const int count = hi - lo + 1;
            if (count <= 0) {
                ++kept;
            } else if (count >= cell.span) {
                cuts.push_back({cell.from, cell.to});
            } else {
                overlap.insert(cell.rec, count);
                ++kept;
            }
        }
        if (kept == 0) {
            rowsGone.push_back({row.from, row.to});
            continue;
        }
        const flow::RowData &rd = *row.data;
        const int lostBefore = overlapOf(0, rd.before - 1), lostAfter = overlapOf(n - rd.after, n - 1);
        if (lostBefore > 0 || lostAfter > 0) newRows.insert(row.data, rowWithGaps(rd, rd.before - lostBefore, rd.after - lostAfter, narrower));
    }
    // The cells and the rows go together, last first: a paragraph's place is where it was when everything before it is still there. (The cells in a row that goes are
    // not cut twice.)
    QVector<Cut> all = rowsGone;
    for (const Cut &g : std::as_const(cuts)) {
        bool inGoneRow = false;
        for (const Cut &r : std::as_const(rowsGone)) inGoneRow |= g.from >= r.from && g.to <= r.to;
        if (!inGoneRow) all.push_back(g);
    }
    std::sort(all.begin(), all.end(), [](const Cut &a, const Cut &b) { return a.from > b.from; });
    for (const Cut &g : std::as_const(all)) removeParagraphs(d, d->findBlock(g.from), d->findBlock(g.to - 1));
    const int stop = parentOf(*v);
    const int at = std::clamp(c.selectionStart(), 0, std::max(0, d->characterCount() - 1));
    {
        auto changed = [&](const flow::CellRecord &old, flow::CellRecord *rec) {
            const auto row = newRows.constFind(old.row.get());
            if (row != newRows.constEnd()) rec->row = row.value();
            const auto it = overlap.constFind(&old);
            if (it == overlap.constEnd()) return;
            rec->cell.span = std::max(1, rec->cell.span - it.value());
            const CellPart *cp = static_cast<const CellPart *>(old.cell.app.get());
            double w = 0;
            for (int i = 0; i < t.cellCount(); ++i)
                if (t.cell(i).rec == &old) w = t.cell(i).w;
            for (int k = 0; k < it.value() && k < gone; ++k) w -= columns.value(area.c0 + k, 0);
            auto np = std::make_shared<CellPart>(cp ? *cp : CellPart());
            np->open = cellOpenFor(cp ? cp->open : QByteArray("<w:tc>"), int(std::lround(std::max(1.0, w) * 20)), rec->cell.span,
                                   old.cell.vmerge == flow::CellData::VMerge::Restart ? QStringLiteral("restart") : old.cell.vmerge == flow::CellData::VMerge::Continue ? QStringLiteral("continue") : QString());
            rec->cell.app = np;
        };
        Rekey rekey(doc, &t.data(), table, stop, changed);
        applyRekey(doc, &t.data(), &rekey);
    }
    c.setPosition(std::clamp(at, 0, std::max(0, d->characterCount() - 1)));
    restyleTable(doc, c);
    if (stay) dropRecordsOfNoChange(doc, *stay);
    c.endEditBlock();
}

bool deleteTableCellsShiftLeft(WriteDoc &doc, QTextCursor &c, bool apply)
{
    if (notInHeaderFooter(doc, c)) return false;
    if (lockedByControl(c)) return false;   // (a content control keeps what is in it)
    TableCommand command(doc, !apply || trackedMarksCanBeResolved(doc));
    auto v = viewAt(doc, c.selectionStart());
    if (!v) return false;
    flow::TableLayout &t = *v->layout;
    const Area area = areaOf(*v, c);
    QVector<double> columns = columnWidthsOf(t);
    const bool settling = untrackedEditActive();   // (cells taken out as a change is accepted or rejected: a grid that rows were wider than is the grid it was)
    struct Cut {
        int from, to;
    };
    QVector<Cut> cuts;
    QVector<int> hitCells;
    bool wholeColumns = area.r0 <= 0 && area.r1 >= t.rowCount() - 1;   // (the cells are all of the columns: each row loses the same columns)
    struct Left {
        const flow::RowData *data;
        int kept, after;   // (the grid columns its cells and gap before keep, and the gap after it has now that the cells are out)
    };
    QVector<Left> leftOf;
    for (int r = area.r0; r <= area.r1 && r < t.rowCount(); ++r) {
        const flow::TableLayout::Row &row = t.row(r);
        int hit = 0, span = 0;
        for (int i = row.cell0; i < row.cell0 + row.cells; ++i) {
            const flow::TableLayout::Cell &cell = t.cell(i);
            if (!(cell.row <= area.r1 && cell.row + cell.rows - 1 >= area.r0 && cell.col <= area.c1 && cell.col + cell.span - 1 >= area.c0)) continue;
            // (A cell joined with others down is more than this row's: it is not shifted.)
            if (cell.rows > 1 || cell.covered || cell.rec->cell.vmerge != flow::CellData::VMerge::None) return false;
            ++hit;
            span += cell.span;
            cuts.push_back({cell.from, cell.to});
            hitCells.push_back(i);
            wholeColumns = wholeColumns && cell.col >= area.c0 && cell.col + cell.span - 1 <= area.c1;
        }
        if (hit == 0 || hit >= row.cells) return false;   // (a row with no cell left is a row to delete)
        wholeColumns = wholeColumns && span == area.c1 - area.c0 + 1;
        int kept = row.data->before - span;
        for (int i = row.cell0; i < row.cell0 + row.cells; ++i) kept += t.cell(i).span;
        leftOf.push_back({row.data, kept, row.data->after + span});
    }
    // A grid that rows were wider than, as while a join of cells waits to be settled, is the grid it was once the cells are out and the rows fit it again (only when settling: a person's own
    // command keeps the widest row's columns).
    const int own = int(t.data().columns.size());
    const bool wider = settling && own > 0 && int(columns.size()) > own;
    if (wider) {
        QSet<const flow::RowData *> inArea;
        int widest = own;
        for (const Left &row : std::as_const(leftOf)) {
            inArea.insert(row.data);
            widest = std::max(widest, row.kept);
        }
        for (int r = 0; r < t.rowCount(); ++r) {
            if (inArea.contains(t.row(r).data)) continue;
            int width = t.row(r).data->before + t.row(r).data->after;
            for (int i = t.row(r).cell0; i < t.row(r).cell0 + t.row(r).cells; ++i) width += t.cell(i).span;
            widest = std::max(widest, width);
        }
        if (widest < int(columns.size())) columns.resize(widest);
    }
    QHash<const flow::RowData *, std::shared_ptr<flow::RowData>> newRows;
    for (const Left &row : std::as_const(leftOf)) newRows.insert(row.data, rowWithGaps(*row.data, row.data->before, wider ? std::max(0, int(columns.size()) - row.kept) : row.after, columns));
    if (cuts.isEmpty()) return false;
    if (!apply) return true;
    std::optional<UntrackedEdit> plain;
    if (doc.trackChanges() && !untrackedEditActive() && trackedMarksCanBeResolved(doc)) {
        // With Track Changes on the cells stay, marked as deleted cells; the rest of each row moves when the change is accepted.
        if (hitCells.size() > kMostTrackedColumnRows) return refuse(doc, tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "Track Changes can mark deleted cells in at most 5,000 rows. Turn Track Changes off to delete these cells.")));
        bool own = true;
        QVector<std::pair<int, int>> ranges;
        for (const int i : std::as_const(hitCells)) {
            own = own && cellSays(doc, t.cell(i), "cellIns", true);
            ranges.push_back({t.cell(i).from, t.cell(i).to});
        }
        std::sort(ranges.begin(), ranges.end());
        if (own && !holdsOthers(doc, ranges, {doc.reviewer()})) {
            // (Whole columns of them go as columns: taking the cells out and shifting the rest would leave a column in the grid that no row has.)
            if (wholeColumns) {
                deleteTableColumns(doc, c);
                return true;
            }
            plain.emplace();   // (cells that this person put in and that nobody else has changed go for good, as rejecting their insertion would take them)
        } else {
            markCellsDeleted(doc, c, hitCells);
            return true;
        }
    }
    QTextDocument *d = tableStory(doc);
    std::shared_ptr<flow::TableData> table = tableWithColumns(t.data(), columns, columns);
    retireRange(doc, v->index.refs()[size_t(v->first)].pos, v->index.refs()[size_t(v->last - 1)].end);
    c.beginEditBlock();
    std::sort(cuts.begin(), cuts.end(), [](const Cut &a, const Cut &b) { return a.from > b.from; });
    for (const Cut &g : std::as_const(cuts)) removeParagraphs(d, d->findBlock(g.from), d->findBlock(g.to - 1));
    const int stop = parentOf(*v);
    const int at = std::clamp(c.selectionStart(), 0, std::max(0, d->characterCount() - 1));
    {
        auto changed = [&](const flow::CellRecord &old, flow::CellRecord *rec) {
            const auto row = newRows.constFind(old.row.get());
            if (row != newRows.constEnd()) rec->row = row.value();
        };
        Rekey rekey(doc, &t.data(), table, stop, changed);
        applyRekey(doc, &t.data(), &rekey);
    }
    c.setPosition(std::clamp(at, 0, std::max(0, d->characterCount() - 1)));
    restyleTable(doc, c);
    c.endEditBlock();
    return true;
}

bool deleteTableCellsShiftUp(WriteDoc &doc, QTextCursor &c, bool apply)
{
    if (notInHeaderFooter(doc, c)) return false;
    if (lockedByControl(c)) return false;   // (a content control keeps what is in it)
    TableCommand command(doc, !apply);
    auto v = viewAt(doc, c.selectionStart());
    if (!v) return false;
    if (apply && takesTrackedRow(doc, *v)) return false;
    const flow::TableLayout &t = *v->layout;
    QTextDocument *d = tableStory(doc);
    const Area area = areaOf(*v, c);
    const int last = t.rowCount() - 1, gone = area.r1 - area.r0 + 1;
    // The cells of the columns, row by row from the first row of the selection to the end: the same ones in the same columns in each, none joined down, none with a table in it.
    QVector<std::pair<int, int>> shape;
    QVector<QVector<int>> cells(last - area.r0 + 1);
    for (int r = area.r0; r <= last; ++r) {
        const flow::TableLayout::Row &row = t.row(r);
        QVector<std::pair<int, int>> mine;
        for (int i = row.cell0; i < row.cell0 + row.cells; ++i) {
            const flow::TableLayout::Cell &cell = t.cell(i);
            if (cell.col > area.c1 || cell.col + cell.span - 1 < area.c0) continue;
            if (cell.covered || cell.rows > 1 || cell.rec->cell.vmerge != flow::CellData::VMerge::None) return false;
            for (QTextBlock b = d->findBlock(cell.from); b.isValid() && b.position() < cell.to; b = b.next())
                if (cellKeyOf(b) != cell.rec->key) return false;
            mine.push_back({cell.col, cell.span});
            cells[r - area.r0].push_back(i);
        }
        if (mine.isEmpty()) return false;
        if (r == area.r0) shape = mine;
        else if (mine != shape) return false;
    }
    if (!apply) return true;
    struct Content {
        QTextDocumentFragment words;
        QVector<QTextBlockFormat> formats;
    };
    // The words of each cell that is to move: the cells below the ones that go.
    QVector<QVector<Content>> was(cells.size());
    for (int r = gone; r < cells.size(); ++r)
        for (const int i : std::as_const(cells[r])) {
            const flow::TableLayout::Cell &cell = t.cell(i);
            Content content;
            QTextCursor all(d);
            all.setPosition(cell.from);
            all.setPosition(std::max(cell.from, cell.to - 1), QTextCursor::KeepAnchor);
            content.words = all.selection();
            for (QTextBlock b = d->findBlock(cell.from); b.isValid() && b.position() < cell.to; b = b.next()) content.formats.push_back(b.blockFormat());
            was[r].push_back(content);
        }
    // Each cell is given the words of the one `gone` rows under it, or none; from the last cell to the first, so that the places of those before are as they were.
    const int firstFrom = t.cell(cells.first().first()).from;
    c.beginEditBlock();
    for (int r = cells.size() - 1; r >= 0; --r)
        for (int k = cells[r].size() - 1; k >= 0; --k) {
            const flow::TableLayout::Cell &cell = t.cell(cells[r][k]);
            QTextCursor fill(d);
            fill.setPosition(cell.from);
            fill.setPosition(std::max(cell.from, cell.to - 1), QTextCursor::KeepAnchor);
            const bool has = r + gone < cells.size() && !was[r + gone][k].words.isEmpty();
            if (!has) {
                fill.removeSelectedText();
                continue;
            }
            const Content &src = was[r + gone][k];
            fill.insertFragment(src.words);
            const int stop = fill.position();
            int n = 0;
            for (QTextBlock b = d->findBlock(cell.from); b.isValid() && b.position() <= stop && n < src.formats.size(); b = b.next(), ++n) {
                QTextBlockFormat bf = src.formats[n];
                bf.setProperty(flow::fp::Cell, cell.rec->key);
                QTextCursor(b).setBlockFormat(bf);
            }
        }
    c.setPosition(firstFrom);
    c.endEditBlock();
    return true;
}

bool tabThroughCells(WriteDoc &doc, QTextCursor &c, bool back)
{
    const CursorStoryScope inStory(doc, c);
    TableCommand command(doc, true);
    auto v = viewAt(doc, c.position());
    if (!v) return false;
    const flow::TableLayout &t = *v->layout;
    const int i = t.cellOfPosition(c.position());
    if (i < 0) return false;
    int j = i;
    do j += back ? -1 : 1;
    while (j >= 0 && j < t.cellCount() && t.cell(j).covered);
    if (j < 0) return true;
    if (j >= t.cellCount()) {
        // After the last cell: one row after the table's last (whatever cells are joined down in it), and the cursor in its first cell.
        const int rows = t.rowCount();
        if (pastTheLimits(doc, rows + 1, columnCountOf(t), t.cellCount() + qint64(t.row(rows - 1).cells))) return true;
        c.beginEditBlock();
        addRow(doc, *v, rows - 1, true);
        restyleTable(doc, c);
        c.endEditBlock();
        if (auto fresh = viewAt(doc, c.position())) {
            const flow::TableLayout &u = *fresh->layout;
            const int r = std::min(rows, u.rowCount() - 1);
            c.setPosition(u.cell(u.row(r).cell0).from);
        }
        return true;
    }
    const flow::TableLayout::Cell &cell = t.cell(j);
    c.setPosition(cell.from);
    if (cell.to - 1 > cell.from) c.setPosition(cell.to - 1, QTextCursor::KeepAnchor);
    return true;
}


// ==== Making and changing tables
//
// A table is changed by changing the bytes of its parts (the start of the table with its properties and grid, of each row, and of each cell with its properties) and
// making the records of its cells again from them, the way the file's reader does (TableBuilder), so that what the program shows is what the file will say when it is
// opened again. The paragraphs of the cells are then given the keys of the new records.

namespace {

constexpr int kTbl = 0, kRow = 1, kCell = 2;

QByteArray twipsText(double points) { return QByteArray::number(int(std::lround(points * 20))); }

struct Patch {
    QByteArray name;    // the element's local name
    QByteArray xml;     // the whole element (empty: it is taken out); for borders and margins the group, whose sides are put among the ones it has
};

int sideRank(const QByteArray &name)
{
    static const QList<QByteArray> order = {"top", "left", "start", "bottom", "right", "end", "insideH", "insideV", "tl2br", "tr2bl"};
    const int i = int(order.indexOf(name));
    return i < 0 ? 100 : i;
}

int tblPrRank(const QByteArray &name)
{
    static const QList<QByteArray> order = {"tblStyle", "tblpPr", "tblOverlap", "bidiVisual", "tblStyleRowBandSize", "tblStyleColBandSize", "tblW", "jc", "tblCellSpacing",
                                            "tblInd", "tblBorders", "shd", "tblLayout", "tblCellMar", "tblLook", "tblCaption", "tblDescription", "decorative", "tblPrChange"};
    const int i = int(order.indexOf(name));
    return i < 0 ? 100 : i;
}

int trPrRank(const QByteArray &name)
{
    static const QList<QByteArray> order = {"cnfStyle", "divId", "gridBefore", "gridAfter", "wBefore", "wAfter", "cantSplit", "trHeight", "tblHeader", "tblCellSpacing", "jc", "hidden",
                                            "ins", "del", "trPrChange"};
    const int i = int(order.indexOf(name));
    return i < 0 ? 100 : i;
}

bool isGroup(const QByteArray &name) { return name == "tblBorders" || name == "tcBorders" || name == "tcMar" || name == "tblCellMar"; }

// The start of a table, a row, or a cell with the properties in `patches` set (put among the ones it has, in the order the schema gives), and for a table the grid
// replaced by `grid` when that is not empty.
QByteArray patchPr(const QByteArray &open, int kind, const QVector<Patch> &patches, const QByteArray &grid = QByteArray())
{
    const char *outer = kind == kTbl ? "tbl" : kind == kRow ? "tr" : "tc";
    const QByteArray closing = QByteArray("</w:") + outer + ">";
    const char *prName = kind == kTbl ? "tblPr" : kind == kRow ? "trPr" : "tcPr";
    auto rank = [kind](const QByteArray &n) { return kind == kTbl ? tblPrRank(n) : kind == kRow ? trPrRank(n) : tcPrRank(n); };
    XmlTree t;
    int el = -1;
    QByteArray start = QByteArray("<w:") + outer + ">", before, others;
    QVector<std::pair<int, QByteArray>> kids;
    QHash<QByteArray, QByteArray> groups;       // the group elements the patches add to, as they are
    if (parseKept(&t, open, closing.constData(), &el)) {
        start = t.startTag(el);
        for (int c = t.firstChild(el); c >= 0; c = t.next(c)) {
            if (t.is(c, prName)) {
                for (int k = t.firstChild(c); k >= 0; k = t.next(k)) {
                    const QByteArray name = t.localName(k);
                    bool patched = false;
                    for (const Patch &p : patches)
                        if (p.name == name) patched = true;
                    if (patched && isGroup(name)) groups.insert(name, t.raw(k));
                    if (!patched) kids.push_back({rank(name), t.raw(k)});
                }
            } else if (kind == kRow && t.is(c, "tblPrEx")) {
                before += t.raw(c);
            } else if (kind == kTbl && t.is(c, "tblGrid") && !grid.isEmpty()) {
                continue;
            } else {
                others += t.raw(c);
            }
        }
    }
    for (const Patch &p : patches) {
        if (p.xml.isEmpty()) continue;
        if (!isGroup(p.name)) {
            kids.push_back({rank(p.name), p.xml});
            continue;
        }
        // The sides the element had, with the ones the patch has over them (a side the file spelled start or end is the left or the right).
        auto sidesOf = [&](const QByteArray &element) {
            XmlTree g;
            int ge = -1;
            QMap<int, QByteArray> out;
            if (!parseKept(&g, element, "", &ge)) return out;
            for (int k = g.firstChild(ge); k >= 0; k = g.next(k)) {
                const QByteArray name = g.localName(k);
                out.insert(sideRank(name == "start" ? "left" : name == "end" ? "right" : name), g.raw(k));
            }
            return out;
        };
        QMap<int, QByteArray> sides = sidesOf(groups.value(p.name));
        const QMap<int, QByteArray> mine = sidesOf(p.xml);
        for (auto it = mine.constBegin(); it != mine.constEnd(); ++it) sides.insert(it.key(), it.value());
        QByteArray element = "<w:" + p.name + ">";
        for (const QByteArray &s : std::as_const(sides)) element += s;
        element += "</w:" + p.name + ">";
        kids.push_back({rank(p.name), element});
    }
    std::stable_sort(kids.begin(), kids.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    QByteArray out = start + before;
    if (!kids.isEmpty()) {
        out += QByteArray("<w:") + prName + ">";
        for (const auto &k : kids) out += k.second;
        out += QByteArray("</w:") + prName + ">";
    }
    return out + others + grid;
}

QByteArray shdXml(const QColor &fill)
{
    const QByteArray hex = fill.isValid() && fill.alpha() > 0 ? fill.name().mid(1).toUpper().toLatin1() : QByteArray("auto");
    return "<w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"" + hex + "\"/>";
}

QByteArray borderXml(const char *side, const flow::TableLine &line)
{
    if (!line.visible()) return QByteArray("<w:") + side + " w:val=\"nil\"/>";
    const char *style = line.style == flow::TableLine::Style::Double ? "double" : line.style == flow::TableLine::Style::Dotted ? "dotted" : line.style == flow::TableLine::Style::Dashed ? "dashed"
                        : line.style == flow::TableLine::Style::Triple ? "triple" : "single";
    const QByteArray color = line.color.isValid() ? line.color.name().mid(1).toUpper().toLatin1() : QByteArray("auto");
    return QByteArray("<w:") + side + " w:val=\"" + style + "\" w:sz=\"" + QByteArray::number(std::clamp(int(std::lround(line.width * 8)), 2, 96)) + "\" w:space=\"0\" w:color=\"" + color + "\"/>";
}

// ---- a table as the pieces it is written from

struct XCell {
    QByteArray open;
    std::shared_ptr<const CellPart> part;
    int key = 0;        // its record's key now (0: a cell that is new)
    int li = -1;        // its place in the layout it was read from
    int tag = 0;        // what the command that changes the table marks it with
    int like = -1;      // the position of a paragraph that the paragraph of a cell made new is like
};
struct XRow {
    QByteArray open;
    std::shared_ptr<const RowPart> part;
    QVector<XCell> cells;
};
struct XTable {
    QByteArray open;
    std::shared_ptr<const TablePart> part;
    QVector<XRow> rows;
    QVector<double> columns;
    int parent = 0;
};

XTable modelOf(const View &v)
{
    const flow::TableLayout &t = *v.layout;
    XTable x;
    x.columns = columnWidthsOf(t);
    x.parent = parentOf(v);
    x.part = std::static_pointer_cast<const TablePart>(t.data().app);
    x.open = x.part ? x.part->open : QByteArray("<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr>");
    if (!x.open.contains("<w:tblGrid")) x.open += gridXml(x.columns);
    for (int r = 0; r < t.rowCount(); ++r) {
        const flow::TableLayout::Row &row = t.row(r);
        XRow xr;
        xr.part = std::static_pointer_cast<const RowPart>(row.data->app);
        xr.open = xr.part ? xr.part->open : QByteArray("<w:tr>");
        for (int i = 0; i < row.cells; ++i) {
            const flow::TableLayout::Cell &cell = t.cell(row.cell0 + i);
            XCell xc;
            xc.part = std::static_pointer_cast<const CellPart>(cell.rec->cell.app);
            xc.open = xc.part ? xc.part->open : QByteArray("<w:tc>");
            xc.key = cell.rec->key;
            xc.li = row.cell0 + i;
            xr.cells.push_back(xc);
        }
        x.rows.push_back(xr);
    }
    return x;
}

Block structureOf(const char *tag, Inline::Role role, const QByteArray &raw, int markKind = -1)
{
    Block b;
    b.isRaw = true;
    b.role = role;
    b.tag = QLatin1String(tag);
    b.raw = raw;
    if (role == Inline::Open && markKind >= 0) b.table = std::make_shared<TableMark>(readTableMark(TableMark::Kind(markKind), raw));
    return b;
}

// The records of the table's cells made again from its parts: the key of each cell's new record, row by row.
QVector<QVector<int>> remake(WriteDoc &doc, const XTable &x)
{
    QVector<Block> body;
    body.push_back(structureOf("tbl", Inline::Open, QByteArray()));
    for (int i = 0; i < x.rows.size(); ++i) body.push_back(structureOf("tr", Inline::Open, QByteArray()));
    TableBuilder builder(&doc.flow(), &doc.tableSheet(), doc.compatMode(), body);
    QVector<Block> pending;
    if (x.part) pending = x.part->before;
    builder.take(structureOf("tbl", Inline::Open, x.open, TableMark::Table), &pending);
    QVector<QVector<int>> keys;
    for (const XRow &r : x.rows) {
        if (r.part)
            for (const Block &k : r.part->before) builder.take(k, &pending);
        builder.take(structureOf("tr", Inline::Open, r.open, TableMark::Row), &pending);
        QVector<int> rowKeys;
        for (const XCell &c : r.cells) {
            if (c.part)
                for (const Block &k : c.part->before) builder.take(k, &pending);
            builder.take(structureOf("tc", Inline::Open, c.open, TableMark::Cell), &pending);
            rowKeys.push_back(builder.key());
            if (c.part) builder.addTail(c.part->tail);
            builder.take(structureOf("tc", Inline::Close, "</w:tc>"), &pending);
        }
        if (r.part)
            for (const Block &k : r.part->after) builder.take(k, &pending);
        builder.take(structureOf("tr", Inline::Close, "</w:tr>"), &pending);
        keys.push_back(rowKeys);
    }
    if (x.part)
        for (const Block &k : x.part->after) builder.take(k, &pending);
    builder.take(structureOf("tbl", Inline::Close, "</w:tbl>"), &pending);
    if (x.parent) {
        // A table in a cell: its cells are that cell's.
        flow::TableStore &store = doc.flow().tables;
        for (QVector<int> &row : keys)
            for (int &k : row) {
                flow::CellRecord rec = *store.get(k);
                rec.parent = x.parent;
                doc.retiredCells.push_back(k);   // (the one the builder made is not used)
                k = store.add(rec);
            }
    }
    return keys;
}

// The keys for the paragraphs of cells that have new records: the cell, and the cells of the tables in it, which have the new key for their parent.
class Remap {
public:
    Remap(flow::TableStore *store, QHash<int, int> map, QVector<int> *retired = nullptr) : m_store(store), m_map(std::move(map)), m_retired(retired) {}
    int keyFor(int key)
    {
        if (!key) return 0;
        const auto it = m_map.constFind(key);
        if (it != m_map.constEnd()) return it.value();
        const flow::CellRecord *rec = m_store->get(key);
        if (!rec || !rec->parent) return key;
        const int parent = keyFor(rec->parent);
        if (parent == rec->parent) return key;
        flow::CellRecord copy = *rec;
        copy.parent = parent;
        const int made = m_store->add(copy);
        m_map.insert(key, made);
        if (m_retired) m_retired->push_back(key);
        return made;
    }

private:
    flow::TableStore *m_store;
    QHash<int, int> m_map;
    QVector<int> *m_retired;
};

void giveKeys(WriteDoc &doc, int from, int to, const QHash<int, int> &map)
{
    QTextDocument *d = tableStory(doc);
    Remap remap(&doc.flow().tables, map, &doc.retiredCells);
    for (QTextBlock b = d->findBlock(from); b.isValid() && b.position() < to; b = b.next()) {
        const int key = cellKeyOf(b);
        if (!key) continue;
        const int now = remap.keyFor(key);
        if (now == key) continue;
        doc.retiredCells.push_back(key);
        QTextBlockFormat bf = b.blockFormat();
        bf.setProperty(flow::fp::Cell, now);
        QTextCursor(b).setBlockFormat(bf);
    }
}

void giveNewKeys(WriteDoc &doc, const View &v, const XTable &x, const QVector<QVector<int>> &keys)
{
    QHash<int, int> map;
    for (int r = 0; r < x.rows.size(); ++r)
        for (int i = 0; i < x.rows[r].cells.size(); ++i)
            if (x.rows[r].cells[i].key) map.insert(x.rows[r].cells[i].key, keys[r][i]);
    const std::vector<flow::BlockRef> &refs = v.index.refs();
    giveKeys(doc, refs[size_t(v.first)].pos, refs[size_t(v.last - 1)].end, map);
}

// Changes the table the cursor is in: `edit` changes the parts, and the cells are made again from them.
bool editTable(WriteDoc &doc, QTextCursor &c, const std::function<bool(XTable &, const View &, const Area &)> &edit, int depth = -1)
{
    const auto v = viewAt(doc, c.selectionStart(), depth);
    if (!v) return false;
    const Area area = areaOf(*v, c);
    XTable x = modelOf(*v);
    if (!edit(x, *v, area)) return false;
    c.beginEditBlock();
    const QVector<QVector<int>> keys = remake(doc, x);
    giveNewKeys(doc, *v, x, keys);
    c.endEditBlock();
    return true;
}

void restyleTable(WriteDoc &doc, QTextCursor &c)
{
    editTable(doc, c, [](XTable &, const View &, const Area &) { return true; });
}

// ---- a change of a table's look, recorded

// What a command that changes the look of a table records while Track Changes is on, in the form another program writes: one record on the table (its properties as they were), one on its grid, one on
// each row it touched (the exceptions the row says), and one on each cell of those rows (the cell's properties as they were). It takes the table as it is before the command, and `finish` puts the
// records on the table as the command left it. A record that a part has already (from the file, or from an earlier edit) stays as it is: the old properties are the first ones.
struct LookChange {
    bool on = false;
    XTable was;
    int r0 = 0, r1 = -1;   // the rows the command touches
    int depth = -1;        // how many cells deep the table is (-1: the innermost one at the cursor)

    // `all`: every row is touched (the table's own look, a column); else the rows of the selection.
    LookChange(WriteDoc &doc, const QTextCursor &c, bool all, int depthGiven = -1) : depth(depthGiven)
    {
        if (!doc.trackChanges() || untrackedEditActive() || !trackedMarksCanBeResolved(doc)) return;
        const auto v = viewAt(doc, c.selectionStart(), depth);
        if (!v) return;
        const Area area = areaOf(*v, c);
        was = modelOf(*v);
        r0 = all ? 0 : std::max(0, area.r0);
        r1 = all ? int(was.rows.size()) - 1 : std::min(area.r1, int(was.rows.size()) - 1);
        on = true;
    }

    // The elements inside the properties of a table, a row, or a cell (`prName`) that it has now, without the record of a change and the marks of an inserted or a deleted row or cell.
    static QByteArray kidsOf(const QByteArray &open, int kind, const char *prName)
    {
        XmlTree t;
        int el = -1;
        const char *closing = kind == kTbl ? "</w:tbl>" : kind == kRow ? "</w:tr>" : "</w:tc>";
        if (!parseKept(&t, open, closing, &el)) return QByteArray();
        QByteArray out;
        for (int c = t.firstChild(el); c >= 0; c = t.next(c))
            if (t.is(c, prName))
                for (int k = t.firstChild(c); k >= 0; k = t.next(k)) {
                    const QByteArray name = t.localName(k);
                    if (!name.endsWith("Change") && name != "ins" && name != "del" && name != "cellIns" && name != "cellDel" && name != "cellMerge") out += t.raw(k);
                }
        return out;
    }

    // The properties a row had besides its conditional-format mark.
    static QByteArray withoutMark(const QByteArray &kids)
    {
        XmlTree t;
        int el = -1;
        if (!parseKept(&t, "<w:trPr>" + kids + "</w:trPr>", "</w:trPr>", &el)) return kids;
        QByteArray out;
        for (int k = t.firstChild(el); k >= 0; k = t.next(k))
            if (t.localName(k) != "cnfStyle") out += t.raw(k);
        return out;
    }

    static QByteArray record(WriteDoc &doc, const char *change, const char *inner, const QByteArray &oldKids)
    {
        QByteArray start = revisionStartTag(doc, QString::fromLatin1(change));
        if (QByteArray(change) == "tblGridChange") start = start.left(start.indexOf(" w:author")) + ">";   // (the samples' record of a grid has an id and nothing else)
        return start + "<w:" + inner + ">" + oldKids + "</w:" + inner + "></w:" + change + ">";
    }

    // The start of a table with the record of a change of its grid put in the grid (the grid as it is: it is what the other program writes), and the start of a row with its record put in its exceptions.
    // The record holds the grid as it was before the command (`oldOpen` is the start of the table then): a column put in is a column more than the record has.
    static QByteArray withGridRecord(WriteDoc &doc, const QByteArray &open, const QByteArray &oldOpen)
    {
        XmlTree t;
        int el = -1;
        if (!parseKept(&t, open, "</w:tbl>", &el)) return open;
        const QByteArray oldGrid = [&] {
            XmlTree o;
            int oe = -1;
            QByteArray cols;
            if (!parseKept(&o, oldOpen, "</w:tbl>", &oe)) return cols;
            for (int c = o.firstChild(oe); c >= 0; c = o.next(c))
                if (o.is(c, "tblGrid"))
                    for (int k = o.firstChild(c); k >= 0; k = o.next(k))
                        if (!o.is(k, "tblGridChange")) cols += o.raw(k);
            return cols;
        }();
        // A record the table had before (an earlier command's) is the one it keeps: the grid as it was at the first.
        const QByteArray earlier = [&] {
            XmlTree o;
            int oe = -1;
            if (!parseKept(&o, oldOpen, "</w:tbl>", &oe)) return QByteArray();
            for (int c = o.firstChild(oe); c >= 0; c = o.next(c))
                if (o.is(c, "tblGrid"))
                    for (int k = o.firstChild(c); k >= 0; k = o.next(k))
                        if (o.is(k, "tblGridChange")) return o.raw(k);
            return QByteArray();
        }();
        QByteArray out = t.startTag(el);
        for (int c = t.firstChild(el); c >= 0; c = t.next(c)) {
            if (!t.is(c, "tblGrid") || open.contains("<w:tblGridChange")) {
                out += t.raw(c);
                continue;
            }
            QByteArray cols;
            for (int k = t.firstChild(c); k >= 0; k = t.next(k)) cols += t.raw(k);
            out += t.startTag(c) + cols + (!earlier.isEmpty() ? earlier : record(doc, "tblGridChange", "tblGrid", oldGrid.isEmpty() ? cols : oldGrid)) + t.endTag(c);
        }
        return out;
    }

    static QByteArray withExceptionRecord(WriteDoc &doc, const QByteArray &open, const QByteArray &oldOpen)
    {
        if (open.contains("<w:tblPrExChange")) return open;
        XmlTree t;
        int el = -1;
        if (!parseKept(&t, open, "</w:tr>", &el)) return open;
        const QByteArray old = [&] {
            XmlTree o;
            int oe = -1;
            QByteArray kids;
            if (!parseKept(&o, oldOpen, "</w:tr>", &oe)) return kids;
            for (int c = o.firstChild(oe); c >= 0; c = o.next(c))
                if (o.is(c, "tblPrEx"))
                    for (int k = o.firstChild(c); k >= 0; k = o.next(k))
                        if (!o.localName(k).endsWith("Change")) kids += o.raw(k);
            return kids;
        }();
        QByteArray out = t.startTag(el);
        for (int c = t.firstChild(el); c >= 0; c = t.next(c)) {
            if (!t.is(c, "tblPrEx")) {
                out += t.raw(c);
                continue;
            }
            QByteArray kids;
            for (int k = t.firstChild(c); k >= 0; k = t.next(k)) kids += t.raw(k);
            out += t.startTag(c) + kids + record(doc, "tblPrExChange", "tblPrEx", old) + t.endTag(c);
        }
        return out;
    }

    static QByteArray cellInsertedMark(WriteDoc &doc)
    {
        QByteArray mark = revisionStartTag(doc, QStringLiteral("cellIns"));
        mark.chop(1);
        return mark + "/>";
    }

    // Puts the records on the table the command made (the cursor is in it). `inserted`: the grid column a new column was put at (-1: none was).
    void finish(WriteDoc &doc, QTextCursor &c, int inserted = -1)
    {
        if (!on) return;
        editTable(doc, c, [&](XTable &x, const View &v, const Area &) {
            if (x.rows.size() != was.rows.size()) return false;
            bool changed = x.open != was.open;
            for (int r = 0; r < x.rows.size() && !changed; ++r) {
                changed = x.rows[r].open != was.rows[r].open || x.rows[r].cells.size() != was.rows[r].cells.size();
                for (int i = 0; i < x.rows[r].cells.size() && !changed; ++i) changed = x.rows[r].cells[i].open != was.rows[r].cells[i].open;
            }
            if (!changed) return false;
            // (in the order the file has them: the table, its grid, and each row with its cells)
            if (!x.open.contains("<w:tblPrChange"))
                x.open = patchPr(x.open, kTbl, {{"tblPrChange", record(doc, "tblPrChange", "tblPr", kidsOf(was.open, kTbl, "tblPr"))}});
            x.open = withGridRecord(doc, x.open, was.open);
            for (int r = 0; r < x.rows.size(); ++r) {
                XRow &row = x.rows[r];
                const XRow &old = was.rows[r];
                // (A command records the rows and cells it changed, and the table; a column put in is a cell put in in every row, and records every cell of the rows it touches.)
                const bool everyCell = inserted >= 0;
                const bool inRange = r >= std::max(r0, 0) && r <= r1;
                bool differs = row.open != old.open || row.cells.size() != old.cells.size();
                for (int i = 0; i < row.cells.size() && !differs && row.cells.size() == old.cells.size(); ++i) differs = row.cells[i].open != old.cells[i].open;
                if (everyCell ? !inRange && !differs : !differs) continue;
                if (everyCell || row.open != old.open || row.cells.size() != old.cells.size()) {
                    row.open = withExceptionRecord(doc, row.open, old.open);
                    // (A row that had properties besides the conditional-format mark gets a record of them as they were; a row with only the mark gets none.)
                    const QByteArray oldRow = kidsOf(old.open, kRow, "trPr");
                    // (A row that had none, and now has a mark or a choice or a height, records that it had none, so that Reject takes the new ones away.)
                    const bool newOnes = withoutMark(oldRow).isEmpty() && !withoutMark(kidsOf(row.open, kRow, "trPr")).isEmpty();
                    if (!row.open.contains("<w:trPrChange") && (!withoutMark(oldRow).isEmpty() || newOnes))
                        row.open = patchPr(row.open, kRow, {{"trPrChange", record(doc, "trPrChange", "trPr", oldRow)}});
                }
                // The cell each one was: the same place in the row, less the one a new column put in.
                int added = -1;
                if (inserted >= 0 && row.cells.size() == old.cells.size() + 1)
                    for (int i = 0; i < row.cells.size() && added < 0; ++i)
                        if (v.layout->cell(row.cells[i].li).col >= inserted) added = i;
                for (int i = 0; i < row.cells.size(); ++i) {
                    XCell &cell = row.cells[i];
                    // (A column put in is a cell put in, in every row; the new cell has none of its neighbor's records.)
                    if (i == added) cell.open = patchPr(cell.open, kCell, {{"cellIns", cellInsertedMark(doc)}, {"cellDel", QByteArray()}, {"cellMerge", QByteArray()}, {"tcPrChange", QByteArray()}});
                    if (cell.open.contains("<w:tcPrChange")) continue;
                    const int was_ = row.cells.size() == old.cells.size() ? i : added >= 0 ? (i == added ? -1 : i < added ? i : i - 1) : -2;
                    if (!everyCell && (was_ < 0 || cell.open == old.cells[was_].open)) continue;   // (a cell that is as it was has no record)
                    if (everyCell && !inRange && (row.cells.size() != old.cells.size() || cell.open == old.cells[i].open)) continue;
                    const QByteArray before = was_ >= 0 ? kidsOf(old.cells[was_].open, kCell, "tcPr") : kidsOf(cell.open, kCell, "tcPr");   // (a cell that is new says it was as it is)
                    cell.open = patchPr(cell.open, kCell, {{"tcPrChange", record(doc, "tcPrChange", "tcPr", before)}});
                }
            }
            return true;
        }, depth);
    }
};

std::shared_ptr<LookChange> beginLookChange(WriteDoc &doc, const QTextCursor &c, bool allRows, int depth)
{
    auto look = std::make_shared<LookChange>(doc, c, allRows, depth);
    return look->on ? look : nullptr;
}

void endLookChange(WriteDoc &doc, QTextCursor &c, const std::shared_ptr<LookChange> &look, int insertedColumn)
{
    if (look) look->finish(doc, c, insertedColumn);
}


bool hits(const flow::TableLayout::Cell &cell, const Area &a)
{
    return cell.row <= a.r1 && cell.row + cell.rows - 1 >= a.r0 && cell.col <= a.c1 && cell.col + cell.span - 1 >= a.c0;
}

void forCells(XTable &x, const View &v, const Area &a, const std::function<void(XCell &, const flow::TableLayout::Cell &)> &fn)
{
    for (XRow &r : x.rows)
        for (XCell &c : r.cells) {
            const flow::TableLayout::Cell &lc = v.layout->cell(c.li);
            if (hits(lc, a)) fn(c, lc);
        }
}

// A row with the gaps it leaves at its ends as given (grid columns), and the widths it says of them as the grid `columns` has them.
void setRowGaps(XRow &row, int before, int after, const QVector<double> &columns)
{
    row.open = rowOpenWithGaps(row.open, before, twipsOf(columns, 0, before), after, twipsOf(columns, int(columns.size()) - after, after));
}

// The grid replaced, the cells' widths and the table's (when it is in points) following it.
void setColumns(XTable &x, const View &v, const QVector<double> &columns)
{
    const QVector<double> was = x.columns;
    x.columns = columns;
    const TableMark mark = readTableMark(TableMark::Table, x.open);
    QVector<Patch> patches;
    if (mark.width.stated() && mark.width.type == QLatin1String("dxa") && mark.width.w > 0)
        patches.push_back({"tblW", "<w:tblW w:w=\"" + QByteArray::number(std::max(1, mark.width.w + twipsOf(columns, 0, int(columns.size())) - twipsOf(was, 0, int(was.size())))) + "\" w:type=\"dxa\"/>"});
    x.open = patchPr(x.open, kTbl, patches, gridXml(columns));
    for (int ri = 0; ri < x.rows.size(); ++ri) {
        XRow &r = x.rows[ri];
        const flow::RowData *data = v.layout->row(ri).data;
        if (data->before > 0 || data->after > 0) setRowGaps(r, data->before, data->after, columns);   // (and the widths of the gaps the row says)
        for (XCell &c : r.cells) {
            const flow::TableLayout::Cell &lc = v.layout->cell(c.li);
            const TableMark cm = readTableMark(TableMark::Cell, c.open);
            if (cm.cellWidth.type == QLatin1String("pct")) continue;
            c.open = patchPr(c.open, kCell, {{"tcW", "<w:tcW w:w=\"" + QByteArray::number(twipsOf(columns, lc.col, lc.span)) + "\" w:type=\"dxa\"/>"}});
        }
    }
}

// The words of the cell's paragraphs and how wide they are on one line, for fitting a column to its cells.
double naturalWidth(const QTextDocument *d, int from, int to, QHash<QString, QFontMetricsF> *metrics)
{
    double most = 0;
    for (QTextBlock b = d->findBlock(from); b.isValid() && b.position() < to; b = b.next()) {
        double w = 0;
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            const QFont font = f.charFormat().font();
            auto at = metrics->find(font.key());
            if (at == metrics->end()) {
                at = metrics->insert(font.key(), QFontMetricsF(font));
                ++g_fontMeasures;
            }
            w += at->horizontalAdvance(f.text());
        }
        w += b.blockFormat().leftMargin() + b.blockFormat().rightMargin() + std::max(0.0, b.blockFormat().textIndent());
        most = std::max(most, w);
    }
    return most;
}

} // namespace

// ---- shading, borders, alignment

void setShading(WriteDoc &doc, QTextCursor &c, const QColor &fill)
{
    const CursorStoryScope inStory(doc, c);
    TableCommand command(doc, trackedMarksCanBeResolved(doc));   // (a change of the look is recorded)
    const auto look = beginLookChange(doc, c, false);
    c.beginEditBlock();
    editTable(doc, c, [&](XTable &x, const View &v, const Area &a) {
        forCells(x, v, a, [&](XCell &cell, const flow::TableLayout::Cell &) { cell.open = patchPr(cell.open, kCell, {{"shd", shdXml(fill)}}); });
        return true;
    });
    endLookChange(doc, c, look);
    c.endEditBlock();
}

void setBorders(WriteDoc &doc, QTextCursor &c, int sides, const flow::TableLine &line)
{
    const CursorStoryScope inStory(doc, c);
    TableCommand command(doc, trackedMarksCanBeResolved(doc));   // (a change of the look is recorded)
    const auto look = beginLookChange(doc, c, false);
    c.beginEditBlock();
    editTable(doc, c, [&](XTable &x, const View &v, const Area &a) {
        const flow::TableLayout &t = *v.layout;
        auto edge = [&](const char *side, bool on) { return on ? borderXml(side, line) : QByteArray(); };
        for (XRow &r : x.rows)
            for (XCell &cell : r.cells) {
                const flow::TableLayout::Cell &lc = t.cell(cell.li);
                const int lastRow = lc.row + lc.rows - 1, lastCol = lc.col + lc.span - 1;
                QByteArray group;
                if (hits(lc, a)) {
                    group += edge("top", (sides & BorderSide::Top && lc.row <= a.r0) || (sides & BorderSide::InsideH && lc.row > a.r0));
                    group += edge("left", (sides & BorderSide::Left && lc.col <= a.c0) || (sides & BorderSide::InsideV && lc.col > a.c0));
                    group += edge("bottom", (sides & BorderSide::Bottom && lastRow >= a.r1) || (sides & BorderSide::InsideH && lastRow < a.r1));
                    group += edge("right", (sides & BorderSide::Right && lastCol >= a.c1) || (sides & BorderSide::InsideV && lastCol < a.c1));
                } else {
                    // A cell beside the cells: its side that touches theirs is the same line.
                    const bool overAcross = lc.col <= a.c1 && lastCol >= a.c0, overDown = lc.row <= a.r1 && lastRow >= a.r0;
                    group += edge("bottom", sides & BorderSide::Top && overAcross && lastRow == a.r0 - 1);
                    group += edge("top", sides & BorderSide::Bottom && overAcross && lc.row == a.r1 + 1);
                    group += edge("right", sides & BorderSide::Left && overDown && lastCol == a.c0 - 1);
                    group += edge("left", sides & BorderSide::Right && overDown && lc.col == a.c1 + 1);
                }
                if (!group.isEmpty()) cell.open = patchPr(cell.open, kCell, {{"tcBorders", "<w:tcBorders>" + group + "</w:tcBorders>"}});
            }
        return true;
    });
    endLookChange(doc, c, look);
    c.endEditBlock();
}

bool moveTable(WriteDoc &doc, QTextCursor &c, int tablePosition, int to)
{
    QTextDocument *story = doc.story();
    if (to < 0 || to >= story->characterCount() || tablePosition < 0 || tablePosition >= story->characterCount()) return false;
    doc.tableNotice.clear();
    if (c.document() != story) return refuse(doc, QCoreApplication::translate("jp::write::Tables", "A table can only be moved in the main text."));
    if (inTable(story->findBlock(to))) return refuse(doc, QCoreApplication::translate("jp::write::Tables", "Drop the table between paragraphs, not inside a table."));
    QTextCursor whole(story);
    whole.setPosition(tablePosition);
    if (!inTable(whole.block())) return false;
    selectInTable(doc, whole, TableUnit::Table);
    if (!whole.hasSelection()) return false;
    to = story->findBlock(to).position();
    const int start = whole.selectionStart(), end = whole.selectionEnd();
    const QTextBlock after = story->findBlock(end).next();
    if (!after.isValid() || inTable(after)) return refuse(doc, QCoreApplication::translate("jp::write::Tables", "A table can only be moved where a paragraph follows it."));
    if (to >= start && to <= after.position()) return false;   // (where it is)
    const QTextBlock above = story->findBlock(to).previous();
    if (above.isValid() && inTable(above)) return refuse(doc, QCoreApplication::translate("jp::write::Tables", "A table can't be put right against another table. Keep a paragraph between them."));
    // The table's blocks (each has its cell's key in its format, and the cells' records stay where they are): the blocks' formats are kept, a copy of the words is put in at the new place
    // (in a block of its own, made for it), and the old blocks are taken out, as one step. The paragraph after the table keeps its own format and the formatting of its mark.
    QVector<QTextBlockFormat> formats;
    for (QTextBlock b = story->findBlock(start); b.isValid() && b.position() < end; b = b.next()) formats.push_back(b.blockFormat());
    const QTextBlockFormat afterFormat = after.blockFormat();
    const QTextCharFormat afterMark = after.charFormat();
    const QTextBlock goesBefore = story->findBlock(to);
    const QTextBlockFormat targetFormat = goesBefore.blockFormat();
    const QTextCharFormat targetMark = goesBefore.charFormat();
    const int removed = after.position() - start;
    const QTextDocumentFragment fragment = whole.selection();
    TableCommand command(doc);
    QTextCursor edit(story);
    edit.beginEditBlock();
    QTextCursor cutFrom(story), cutTo(story), put(story);
    cutFrom.setPosition(start);
    cutTo.setPosition(after.position());
    put.setPosition(to);
    put.insertBlock();
    put.movePosition(QTextCursor::PreviousBlock);
    const int placed = put.position();
    put.insertFragment(fragment);
    QTextBlock nb = story->findBlock(placed);
    for (int i = 0; i < formats.size() && nb.isValid(); ++i, nb = nb.next()) QTextCursor(nb).setBlockFormat(formats[i]);
    QTextCursor target(story);   // (the paragraph the table went before keeps its own format and the formatting of its mark: the split gave them to the block made for the table)
    if (nb.isValid()) target.setPosition(nb.position());
    QTextCursor cut(story);
    cut.setPosition(cutFrom.position());
    cut.setPosition(cutTo.position(), QTextCursor::KeepAnchor);
    cut.removeSelectedText();
    QTextCursor keep(story->findBlock(cutFrom.position()));
    keep.setBlockFormat(afterFormat);
    keep.setBlockCharFormat(afterMark);
    {
        QTextCursor t(target.block());
        t.setBlockFormat(targetFormat);
        t.setBlockCharFormat(targetMark);
    }
    edit.endEditBlock();
    c = QTextCursor(story);
    c.setPosition(std::min(placed > start ? placed - removed : placed, story->characterCount() - 1));
    selectInTable(doc, c, TableUnit::Table);
    return true;
}

namespace {
qint64 g_moveLooks = 0, g_moveBlocks = 0;
}

TableMoveRoom tableMoveRoom(WriteDoc &doc, const QTextCursor &c)
{
    if (notInHeaderFooter(doc, c)) return {};
    ++g_moveLooks;
    TableMoveRoom room;
    QTextDocument *story = doc.story();
    const QString main = QCoreApplication::translate("jp::write::Tables", "A table can only be moved in the main text.");
    if (c.document() != story) {
        room.upWhy = room.downWhy = main;
        return room;
    }
    if (!inTable(story->findBlock(c.position()))) return room;
    const auto v = viewAt(doc, c.position());
    if (!v || v->depth > 0) {
        room.upWhy = room.downWhy = QCoreApplication::translate("jp::write::Tables", "A table inside a table can't be moved this way.");
        return room;
    }
    // Only what is just before and just after the table is looked at; the table's own extent is the index's (made once for the story as it is).
    const std::vector<flow::BlockRef> &refs = v->index.refs();
    const int start = refs[size_t(v->first)].pos, end = refs[size_t(v->last - 1)].end;
    room.first = start;
    const QString against = QCoreApplication::translate("jp::write::Tables", "A table can't be put right against another table. Keep a paragraph between them.");
    ++g_moveBlocks;
    const QTextBlock next = story->findBlock(end);
    const bool followed = next.isValid() && next.position() == end && !inTable(next);
    const QString nothingAfter = QCoreApplication::translate("jp::write::Tables", "A table can only be moved where a paragraph follows it.");
    ++g_moveBlocks;
    const QTextBlock prev = start > 0 ? story->findBlock(start - 1) : QTextBlock();
    if (!prev.isValid() || inTable(prev)) {
        room.upWhy = QCoreApplication::translate("jp::write::Tables", "There is no paragraph above the table to move it past.");
    } else if (!followed) {
        room.upWhy = nothingAfter;
    } else {
        ++g_moveBlocks;
        const QTextBlock beyond = prev.previous();
        if (beyond.isValid() && inTable(beyond)) room.upWhy = against;
        else room.upTarget = prev.position();
    }
    if (!followed) {
        room.downWhy = next.isValid() && next.position() == end ? against : QCoreApplication::translate("jp::write::Tables", "There is no paragraph below the table to move it past.");
    } else {
        ++g_moveBlocks;
        const QTextBlock beyond = next.next();
        if (!beyond.isValid()) room.downWhy = QCoreApplication::translate("jp::write::Tables", "A table can't be moved below the last paragraph of the document.");
        else if (inTable(beyond)) room.downWhy = against;
        else room.downTarget = beyond.position();
    }
    return room;
}

qint64 tableMoveLooksForTest() { return g_moveLooks; }
qint64 tableMoveBlocksLookedAtForTest() { return g_moveBlocks; }

bool canMoveTableByParagraph(WriteDoc &doc, const QTextCursor &c, bool up)
{
    if (notInHeaderFooter(doc, c)) return false;
    const TableMoveRoom room = tableMoveRoom(doc, c);
    return up ? room.upTarget >= 0 : room.downTarget >= 0;
}

bool moveTableByParagraph(WriteDoc &doc, QTextCursor &c, bool up)
{
    if (notInHeaderFooter(doc, c)) return false;
    doc.tableNotice.clear();
    const TableMoveRoom room = tableMoveRoom(doc, c);
    const int target = up ? room.upTarget : room.downTarget;
    if (target < 0) {
        const QString &why = up ? room.upWhy : room.downWhy;
        return why.isEmpty() ? false : refuse(doc, why);
    }
    return moveTable(doc, c, room.first, target);
}

bool paintBorderEdges(WriteDoc &doc, const QVector<BorderEdge> &edges, const flow::TableLine &line, int depth, QTextDocument *story)
{
    if (edges.isEmpty()) return false;
    if (story && story != doc.story() && !doc.isHeaderFooterStory(story)) return false;   // (only the text's tables and a header's or a footer's have cells to paint)
    const TableStoryScope inStory(doc, story ? story : doc.story());
    TableCommand command(doc, trackedMarksCanBeResolved(doc));   // (a change of the look is recorded)
    QTextCursor at(tableStory(doc));
    at.setPosition(std::clamp(edges.first().cell, 0, std::max(0, tableStory(doc)->characterCount() - 1)));
    const auto look = beginLookChange(doc, at, false, depth);
    bool changed = false;
    at.beginEditBlock();
    editTable(doc, at, [&](XTable &x, const View &v, const Area &) {
        QHash<int, int> sides;   // the cells' first places and the sides asked for
        for (const BorderEdge &e : edges) sides[e.cell] |= e.side;
        for (XRow &r : x.rows)
            for (XCell &cell : r.cells) {
                const int wanted = sides.value(v.layout->cell(cell.li).from, 0);
                if (!wanted) continue;
                QByteArray group;
                if (wanted & BorderSide::Top) group += borderXml("top", line);
                if (wanted & BorderSide::Left) group += borderXml("left", line);
                if (wanted & BorderSide::Bottom) group += borderXml("bottom", line);
                if (wanted & BorderSide::Right) group += borderXml("right", line);
                cell.open = patchPr(cell.open, kCell, {{"tcBorders", "<w:tcBorders>" + group + "</w:tcBorders>"}});
                changed = true;
            }
        return changed;
    }, depth);
    if (changed) endLookChange(doc, at, look);
    at.endEditBlock();
    return changed;
}

void setCellAlignment(WriteDoc &doc, QTextCursor &c, Qt::Alignment across, flow::CellAlign down)
{
    const CursorStoryScope inStory(doc, c);
    TableCommand command(doc, trackedMarksCanBeResolved(doc));   // (a change of the look is recorded; the paragraphs' own alignment is recorded as any other)
    const auto v = viewAt(doc, c.selectionStart());
    if (!v) return;
    const Area area = areaOf(*v, c);
    const auto look = beginLookChange(doc, c, false);
    QVector<std::pair<int, int>> ranges;
    for (int i = 0; i < v->layout->cellCount(); ++i)
        if (hits(v->layout->cell(i), area) && !v->layout->cell(i).covered) ranges.push_back({v->layout->cell(i).from, v->layout->cell(i).to});
    c.beginEditBlock();
    editTable(doc, c, [&](XTable &x, const View &w, const Area &a) {
        const QByteArray value = down == flow::CellAlign::Center ? "center" : down == flow::CellAlign::Bottom ? "bottom" : "top";
        forCells(x, w, a, [&](XCell &cell, const flow::TableLayout::Cell &) { cell.open = patchPr(cell.open, kCell, {{"vAlign", "<w:vAlign w:val=\"" + value + "\"/>"}}); });
        return true;
    });
    const QVector<std::pair<int, int>> locked = lockedContentRanges(tableStory(doc), false);   // (once, not for each cell)
    for (const auto &range : std::as_const(ranges)) {
        QTextCursor cc(tableStory(doc));
        cc.setPosition(range.first);
        cc.setPosition(std::max(range.first, range.second - 1), QTextCursor::KeepAnchor);
        setAlignment(doc, cc, across, &locked);
    }
    endLookChange(doc, c, look);
    c.endEditBlock();
}

bool hasTurnedText(WriteDoc &doc, const QTextCursor &c)
{
    if (notInHeaderFooter(doc, c)) return false;
    const auto v = viewAt(doc, c.selectionStart());
    if (!v) return false;
    const Area area = areaOf(*v, c);
    for (int i = 0; i < v->layout->cellCount(); ++i)
        if (hits(v->layout->cell(i), area) && v->layout->cell(i).rec && v->layout->cell(i).rec->cell.direction != flow::CellDirection::Horizontal) return true;
    return false;
}

void setCellTextDirection(WriteDoc &doc, QTextCursor &c, flow::CellDirection direction)
{
    if (notInHeaderFooter(doc, c)) return;
    TableCommand command(doc, trackedMarksCanBeResolved(doc));   // (a change of the look is recorded)
    const auto look = beginLookChange(doc, c, false);
    c.beginEditBlock();
    editTable(doc, c, [&](XTable &x, const View &w, const Area &a) {
        const QByteArray element = direction == flow::CellDirection::TopToBottom ? QByteArray("<w:textDirection w:val=\"tbRl\"/>")
                                   : direction == flow::CellDirection::BottomToTop ? QByteArray("<w:textDirection w:val=\"btLr\"/>") : QByteArray();
        bool changed = false;
        forCells(x, w, a, [&](XCell &cell, const flow::TableLayout::Cell &lc) {
            if (lc.rec && lc.rec->cell.direction == direction) return;
            cell.open = patchPr(cell.open, kCell, {{"textDirection", element}});
            changed = true;
        });
        return changed;
    });
    endLookChange(doc, c, look);
    c.endEditBlock();
}

// ---- size

void setColumnWidth(WriteDoc &doc, QTextCursor &c, double points)
{
    const CursorStoryScope inStory(doc, c);
    TableCommand command(doc, trackedMarksCanBeResolved(doc));   // (a change of the look is recorded)
    const auto look = beginLookChange(doc, c, true);
    c.beginEditBlock();
    editTable(doc, c, [&](XTable &x, const View &v, const Area &a) {
        QVector<double> columns = x.columns;
        for (int col = a.c0; col <= a.c1 && col < columns.size(); ++col) columns[col] = std::max(1.0, points);
        setColumns(x, v, columns);
        forCells(x, v, a, [&](XCell &cc, const flow::TableLayout::Cell &lc) {   // (a width in points replaces one in percent)
            cc.open = patchPr(cc.open, kCell, {{"tcW", "<w:tcW w:w=\"" + QByteArray::number(twipsOf(columns, lc.col, lc.span)) + "\" w:type=\"dxa\"/>"}});
        });
        return true;
    });
    endLookChange(doc, c, look);
    c.endEditBlock();
}

void setTableWidth(WriteDoc &doc, QTextCursor &c, double points)
{
    if (notInThisStory(doc, c)) return;
    const CursorStoryScope inStory(doc, c);
    TableCommand command(doc, trackedMarksCanBeResolved(doc));   // (a change of the look is recorded)
    const auto look = beginLookChange(doc, c, true);
    c.beginEditBlock();
    editTable(doc, c, [&](XTable &x, const View &v, const Area &) {
        QVector<double> columns = x.columns;
        double sum = 0;
        for (double w : columns) sum += w;
        if (sum <= 0 || columns.isEmpty()) return false;
        const double factor = std::max(double(columns.size()) * 6.0, points) / sum;
        for (double &w : columns) w *= factor;
        setColumns(x, v, columns);
        return true;
    });
    endLookChange(doc, c, look);
    c.endEditBlock();
}

void setRowHeight(WriteDoc &doc, QTextCursor &c, double points, bool exact)
{
    const CursorStoryScope inStory(doc, c);
    TableCommand command(doc, trackedMarksCanBeResolved(doc));   // (a change of the look is recorded)
    const auto look = beginLookChange(doc, c, false);
    c.beginEditBlock();
    editTable(doc, c, [&](XTable &x, const View &, const Area &a) {
        const QByteArray height = points > 0 ? "<w:trHeight w:val=\"" + twipsText(points) + "\" w:hRule=\"" + (exact ? "exact" : "atLeast") + "\"/>" : QByteArray();
        for (int r = a.r0; r <= a.r1 && r < x.rows.size(); ++r) x.rows[r].open = patchPr(x.rows[r].open, kRow, {{"trHeight", height}});
        return true;
    });
    endLookChange(doc, c, look);
    c.endEditBlock();
}

void distributeColumns(WriteDoc &doc, QTextCursor &c)
{
    const CursorStoryScope inStory(doc, c);
    TableCommand command(doc, trackedMarksCanBeResolved(doc));   // (a change of the look is recorded)
    const auto look = beginLookChange(doc, c, true);
    c.beginEditBlock();
    editTable(doc, c, [&](XTable &x, const View &v, const Area &a) {
        QVector<double> columns = x.columns;
        int c0 = a.c0, c1 = std::min<int>(a.c1, int(columns.size()) - 1);
        if (c0 >= c1) {
            c0 = 0;
            c1 = int(columns.size()) - 1;
        }
        double sum = 0;
        for (int col = c0; col <= c1; ++col) sum += columns[col];
        for (int col = c0; col <= c1; ++col) columns[col] = sum / (c1 - c0 + 1);
        setColumns(x, v, columns);
        return true;
    });
    endLookChange(doc, c, look);
    c.endEditBlock();
}

void distributeRows(WriteDoc &doc, QTextCursor &c)
{
    const CursorStoryScope inStory(doc, c);
    TableCommand command(doc, trackedMarksCanBeResolved(doc));   // (a change of the look is recorded)
    const auto look = beginLookChange(doc, c, true);
    c.beginEditBlock();
    editTable(doc, c, [&](XTable &x, const View &v, const Area &a) {
        int r0 = a.r0, r1 = std::min<int>(a.r1, int(x.rows.size()) - 1);
        if (r0 >= r1) {
            r0 = 0;
            r1 = int(x.rows.size()) - 1;
        }
        double sum = 0;
        for (int r = r0; r <= r1; ++r) sum += v.layout->rowHeight(r);
        const double each = sum / (r1 - r0 + 1);
        for (int r = r0; r <= r1; ++r) x.rows[r].open = patchPr(x.rows[r].open, kRow, {{"trHeight", "<w:trHeight w:val=\"" + twipsText(each) + "\" w:hRule=\"atLeast\"/>"}});
        return true;
    });
    endLookChange(doc, c, look);
    c.endEditBlock();
}

double textWidthAt(WriteDoc &doc, int position)
{
    int section = -1;   // (a header's or a footer's places are not the text's: it is as wide as the text of the section it is first in)
    if (!g_otherStory || !doc.headerFooterSlotOf(g_otherStory, &section, nullptr, nullptr)) section = doc.sectionAt(position);
    const flow::Section &s = doc.flow().section(section);
    double w = s.orientation == flow::Section::Orientation::Landscape ? s.paper.height() : s.paper.width();
    w -= s.margins.left() + s.margins.right();
    if (s.columns > 1) w = (w - s.columnGap * (s.columns - 1)) / s.columns;
    return std::max(36.0, w);
}

void fitTable(WriteDoc &doc, QTextCursor &c, TableFit fit)
{
    const CursorStoryScope inStory(doc, c);
    TableCommand command(doc, trackedMarksCanBeResolved(doc));   // (a change of the look is recorded)
    const double room = textWidthAt(doc, c.selectionStart());
    const auto look = beginLookChange(doc, c, true);
    c.beginEditBlock();
    editTable(doc, c, [&](XTable &x, const View &v, const Area &) {
        const flow::TableLayout &t = *v.layout;
        QVector<double> columns = x.columns;
        auto total = [&] {
            double s = 0;
            for (double w : std::as_const(columns)) s += w;
            return s;
        };
        QVector<Patch> patches;
        if (fit == TableFit::Fixed) {
            patches = {{"tblW", "<w:tblW w:w=\"" + QByteArray::number(twipsOf(columns, 0, int(columns.size()))) + "\" w:type=\"dxa\"/>"}, {"tblLayout", "<w:tblLayout w:type=\"fixed\"/>"}};
        } else if (fit == TableFit::Window) {
            const double sum = total();
            if (sum > 0)
                for (double &w : columns) w = std::max(1.0, w * (room - t.data().margins.left() - t.data().margins.right()) / sum);
            patches = {{"tblW", "<w:tblW w:w=\"5000\" w:type=\"pct\"/>"}, {"tblLayout", "<w:tblLayout w:type=\"autofit\"/>"}};
        } else {
            // To the contents: each column as wide as the widest text in a cell that is in it alone, and the whole no wider than the text area.
            QHash<QString, QFontMetricsF> metrics;   // (one for each font that is in the cells: a cell has few, and a table has many cells)
            QVector<double> wanted(columns.size(), 18.0);
            for (int i = 0; i < t.cellCount(); ++i) {
                const flow::TableLayout::Cell &lc = t.cell(i);
                if (lc.span != 1 || lc.col >= wanted.size()) continue;
                const double w = naturalWidth(tableStory(doc), lc.from, lc.to, &metrics) + lc.margins.left() + lc.margins.right() + 1;
                wanted[lc.col] = std::max(wanted[lc.col], w);
            }
            double sum = 0;
            for (double w : std::as_const(wanted)) sum += w;
            if (sum > room)
                for (double &w : wanted) w = std::max(18.0, w * room / sum);
            columns = wanted;
            patches = {{"tblW", "<w:tblW w:w=\"0\" w:type=\"auto\"/>"}, {"tblLayout", "<w:tblLayout w:type=\"autofit\"/>"}};
        }
        x.open = patchPr(x.open, kTbl, patches);
        // (the table's width is said by `patches` now: the grid is set after, and does not change a width that is not in points)
        setColumns(x, v, columns);
        return true;
    });
    endLookChange(doc, c, look);
    c.endEditBlock();
}


// ---- Table Properties, the table's style and its options

namespace {

// Whether the start of a table (as the file wrote it) has the mark of a decorative table among its properties.
bool tableMarkedDecorative(const QByteArray &open)
{
    static const QRegularExpression mark(QStringLiteral("<jwr:decorative(?=[\\s/>])"));
    return mark.match(QString::fromUtf8(open)).hasMatch();
}

QString textOfElement(const QByteArray &open, const char *name)
{
    XmlTree t;
    int tbl = -1;
    if (!parseKept(&t, open, "</w:tbl>", &tbl)) return QString();
    const int pr = t.child(tbl, "tblPr");
    const int e = pr >= 0 ? t.child(pr, name) : -1;
    return e >= 0 ? t.val(e) : QString();
}

QByteArray lookXml(int look)
{
    auto bit = [&](int b) { return look & b ? "1" : "0"; };
    char hex[8];
    std::snprintf(hex, sizeof hex, "%04X", look);
    return QByteArray("<w:tblLook w:val=\"") + hex + "\" w:firstRow=\"" + bit(0x20) + "\" w:lastRow=\"" + bit(0x40) + "\" w:firstColumn=\"" + bit(0x80) + "\" w:lastColumn=\"" + bit(0x100) +
           "\" w:noHBand=\"" + bit(0x200) + "\" w:noVBand=\"" + bit(0x400) + "\"/>";
}

} // namespace

flow::TableData::Place defaultTablePlace()
{
    flow::TableData::Place p;
    p.across = flow::TableData::Place::From::Margin;
    p.acrossSpec = flow::TableData::Place::Spec::Start;
    p.y = 0.05;   // (a twentieth of a point: the offset the file's own default has)
    p.room = QMarginsF(9, 0, 9, 0);
    return p;
}

flow::TableData::Place keptTablePlace(const flow::TableData::Place &place)
{
    using Spec = flow::TableData::Place::Spec;
    auto twips = [](double v, double least) { return std::clamp(std::lround(v * 20) / 20.0, least, kMostTablePlaceDistance); };
    flow::TableData::Place p = place;
    p.x = p.acrossSpec == Spec::None ? twips(p.x, -kMostTablePlaceDistance) : 0;
    p.y = p.downSpec == Spec::None ? twips(p.y, -kMostTablePlaceDistance) : 0;
    p.room = QMarginsF(twips(p.room.left(), 0), twips(p.room.top(), 0), twips(p.room.right(), 0), twips(p.room.bottom(), 0));
    return p;
}

bool sameTablePlace(const flow::TableData::Place &a, const flow::TableData::Place &b)
{
    return a.across == b.across && a.down == b.down && a.acrossSpec == b.acrossSpec && a.downSpec == b.downSpec && std::abs(a.x - b.x) < 0.001 && std::abs(a.y - b.y) < 0.001 &&
           a.room == b.room && a.overlap == b.overlap;
}

QPointF keptTablePull(const QPointF &delta, const QRectF &table, const QRectF &bound)
{
    auto within = [](double d, double from, double size, double low, double high) {
        if (!std::isfinite(d)) return 0.0;
        // (A table that is outside the bound already, or bigger than it, may not go farther out: the range is never empty.)
        const double least = std::min(low, from), most = std::max(from, high - size);
        return std::clamp(from + d, least, most) - from;
    };
    return QPointF(within(delta.x(), table.left(), table.width(), bound.left(), bound.right()), within(delta.y(), table.top(), table.height(), bound.top(), bound.bottom()));
}

flow::TableData::Place pulledTablePlace(const flow::TableData::Place &was, const QPointF &delta, const QRectF &table, const QRectF &bound, const flow::TableFragment::PlacedFrom &from)
{
    using Place = flow::TableData::Place;
    using From = Place::From;
    const QPointF to = table.topLeft() + keptTablePull(delta, table, bound);
    // From where the table is drawn (the layout may have moved it off its offsets: clamped it, put it up from the foot) to where it is let go, by a distance from the same anchors the
    // layout measures from (the section's margin, the column, the paragraph).
    Place p = was;
    p.x = to.x() - (p.across == From::Page ? 0.0 : p.across == From::Margin ? from.margin.x() : from.columnLeft);
    p.acrossSpec = Place::Spec::None;
    p.y = to.y() - (p.down == From::Page ? 0.0 : p.down == From::Margin ? from.margin.y() : from.paragraphTop);
    p.downSpec = Place::Spec::None;
    return keptTablePlace(p);
}

bool tablePullable(const flow::TableFragment &fragment, int position)
{
    // (One the file sets at a place by its own properties, not by its paragraphs' frames; and not with the position in a table inside it.)
    const flow::TableData &data = fragment.layout->data();
    const auto part = std::static_pointer_cast<const TablePart>(data.app);
    if (!fragment.floating || !data.place.has_value() || !part || !part->mark || !part->mark->floating) return false;
    bool inner = false;
    fragment.forTables([&](const flow::TableFragment &t, int depth) { inner = inner || (depth > 0 && t.contains(position)); });
    return !inner;
}

bool setTablePlace(WriteDoc &doc, QTextCursor &c, int position, const flow::TableData::Place &was, const flow::TableData::Place &now)
{
    QTextDocument *story = doc.story();
    if (position < 0 || position >= story->characterCount() || c.document() != story || !inTable(story->findBlock(position))) return false;
    QTextCursor at(story);
    at.setPosition(position);
    const TableProps props = tablePropsAt(doc, at);
    if (!props.wrapAround || !props.canFloat || !sameTablePlace(props.place, keptTablePlace(was))) return false;
    TableProps next = props;
    next.place = now;
    if (sameTablePlace(next.place, props.place)) return false;
    setTableProps(doc, at, props, next);
    c = at;
    return true;
}

bool tableFloatsAt(WriteDoc &doc, const QTextDocument *story, const QTextBlock &block, int depth)
{
    // (The layout sets at a place only the tables of the body text of the page: not those of a header, a footer, a note, a text box, or a cell.)
    return depth == 0 && story == doc.story() && !doc.endnoteIdOf(block);
}

bool TableProps::operator==(const TableProps &o) const
{
    return align == o.align && indent == o.indent && widthKind == o.widthKind && width == o.width && fixedLayout == o.fixedLayout && margins == o.margins && spacing == o.spacing &&
           altTitle == o.altTitle && altText == o.altText && decorative == o.decorative && style == o.style && look == o.look && rowHeight == o.rowHeight && rowExact == o.rowExact && cantSplit == o.cantSplit &&
           header == o.header && columnWidth == o.columnWidth && valign == o.valign && noWrap == o.noWrap && fitText == o.fitText && direction == o.direction && wrapAround == o.wrapAround && sameTablePlace(place, o.place);
}

TableProps tablePropsAt(WriteDoc &doc, const QTextCursor &c)
{
    const CursorStoryScope inStory(doc, c);
    TableProps p;
    const auto v = viewAt(doc, c.selectionStart());
    if (!v) return p;
    const Area a = areaOf(*v, c);
    const XTable x = modelOf(*v);
    const TableMark m = readTableMark(TableMark::Table, x.open);
    const flow::TableData &data = v->layout->data();
    p.align = data.align;
    p.indent = data.indent;
    if (m.width.type == QLatin1String("pct")) {
        p.widthKind = TableProps::Width::Percent;
        p.width = m.width.w / 50.0;
    } else if (m.width.type == QLatin1String("dxa") && m.width.w > 0) {
        p.widthKind = TableProps::Width::Points;
        p.width = m.width.w / 20.0;
    }
    p.fixedLayout = m.layout == QLatin1String("fixed");
    p.margins = data.margins;
    p.wrapAround = data.place.has_value();
    if (data.place) p.place = keptTablePlace(*data.place);
    p.placedByFrames = data.place.has_value() && !m.floating;
    p.placeLeftOutOfRtf = data.place.has_value() && (v->depth != 0 || !office::rtf::writesTablePlace(x.open));
    p.canFloat = tableFloatsAt(doc, c.document(), c.block(), v->depth) && !p.placedByFrames;
    p.spacing = data.spacing;
    p.altTitle = textOfElement(x.open, "tblCaption");
    p.altText = textOfElement(x.open, "tblDescription");
    p.decorative = tableMarkedDecorative(x.open);
    p.style = m.style;
    p.look = m.look;
    if (a.r0 < x.rows.size()) {
        const TableMark r = readTableMark(TableMark::Row, x.rows[a.r0].open);
        p.rowHeight = r.height / 20.0;
        p.rowExact = r.heightRule == QLatin1String("exact");
        p.cantSplit = r.cantSplit;
        p.header = r.header;
    }
    p.columnWidth = a.c0 < x.columns.size() ? x.columns[a.c0] : 0;
    for (double w : x.columns) p.gridWidth += w;
    for (int i = 0; i < v->layout->cellCount(); ++i)
        if (hits(v->layout->cell(i), a)) {
            p.valign = v->layout->cell(i).rec->cell.valign;
            p.noWrap = v->layout->cell(i).rec->cell.noWrap;
            p.fitText = v->layout->cell(i).rec->cell.fitText;
            p.direction = v->layout->cell(i).rec->cell.direction;
            break;
        }
    return p;
}

void setTableProps(WriteDoc &doc, QTextCursor &c, const TableProps &was, const TableProps &asked)
{
    if (notInThisStory(doc, c)) return;
    // (The text direction of a cell and the repeated header row stay off for a table in a header or a footer: what was there stays.)
    TableProps now = asked;
    if (doc.isHeaderFooterStory(c.document())) {
        now.direction = was.direction;
        now.header = was.header;
    }
    if (now == was) return;
    const CursorStoryScope inStory(doc, c);
    TableCommand command(doc, trackedMarksCanBeResolved(doc));   // (a change of the look is recorded)
    const auto look = beginLookChange(doc, c, false);
    if (!now.style.isEmpty() && now.style != was.style) doc.ensureTableStyle(now.style);
    c.beginEditBlock();
    editTable(doc, c, [&](XTable &x, const View &v, const Area &a) {
        QVector<Patch> table;
        if (now.align != was.align)
            table.push_back({"jc", QByteArray("<w:jc w:val=\"") + (now.align == flow::TableData::Align::Center ? "center" : now.align == flow::TableData::Align::Right ? "right" : "left") + "\"/>"});
        if (now.indent != was.indent) table.push_back({"tblInd", now.indent != 0 ? "<w:tblInd w:w=\"" + twipsText(now.indent) + "\" w:type=\"dxa\"/>" : QByteArray()});
        if (now.widthKind != was.widthKind || now.width != was.width) {
            const QByteArray w = now.widthKind == TableProps::Width::Percent ? "<w:tblW w:w=\"" + QByteArray::number(int(std::lround(now.width * 50))) + "\" w:type=\"pct\"/>"
                                 : now.widthKind == TableProps::Width::Points ? "<w:tblW w:w=\"" + twipsText(now.width) + "\" w:type=\"dxa\"/>"
                                                                              : QByteArray("<w:tblW w:w=\"0\" w:type=\"auto\"/>");
            table.push_back({"tblW", w});
        }
        // (Text wrapped round the table: it is set at a place, a little from the text on either side, with the text going round it; off, it is in the text again.)
        if (was.canFloat && (now.wrapAround != was.wrapAround || (now.wrapAround && !sameTablePlace(now.place, was.place)))) {
            using Place = flow::TableData::Place;
            const Place p = keptTablePlace(now.place);
            auto anchor = [](Place::From f) { return f == Place::From::Margin ? "margin" : f == Place::From::Page ? "page" : "text"; };
            auto spec = [](Place::Spec s, bool across) {
                return s == Place::Spec::Start ? (across ? "left" : "top") : s == Place::Spec::Center ? "center" : s == Place::Spec::End ? (across ? "right" : "bottom")
                       : s == Place::Spec::Inside ? "inside" : "outside";
            };
            QByteArray at = "<w:tblpPr w:leftFromText=\"" + twipsText(p.room.left()) + "\" w:rightFromText=\"" + twipsText(p.room.right()) + "\"";
            if (p.room.top() > 0) at += " w:topFromText=\"" + twipsText(p.room.top()) + "\"";
            if (p.room.bottom() > 0) at += " w:bottomFromText=\"" + twipsText(p.room.bottom()) + "\"";
            at += QByteArray(" w:vertAnchor=\"") + anchor(p.down) + "\" w:horzAnchor=\"" + anchor(p.across) + "\"";
            at += p.acrossSpec == Place::Spec::None ? " w:tblpX=\"" + twipsText(p.x) + "\"" : QByteArray(" w:tblpXSpec=\"") + spec(p.acrossSpec, true) + "\"";
            at += p.downSpec == Place::Spec::None ? " w:tblpY=\"" + twipsText(p.y) + "\"" : QByteArray(" w:tblpYSpec=\"") + spec(p.downSpec, false) + "\"";
            table.push_back({"tblpPr", now.wrapAround ? at + "/>" : QByteArray()});
            table.push_back({"tblOverlap", now.wrapAround && !p.overlap ? QByteArray("<w:tblOverlap w:val=\"never\"/>") : QByteArray()});
        }
        if (now.fixedLayout != was.fixedLayout) table.push_back({"tblLayout", QByteArray("<w:tblLayout w:type=\"") + (now.fixedLayout ? "fixed" : "autofit") + "\"/>"});
        if (now.margins != was.margins)
            table.push_back({"tblCellMar", "<w:tblCellMar><w:top w:w=\"" + twipsText(now.margins.top()) + "\" w:type=\"dxa\"/><w:left w:w=\"" + twipsText(now.margins.left()) +
                                               "\" w:type=\"dxa\"/><w:bottom w:w=\"" + twipsText(now.margins.bottom()) + "\" w:type=\"dxa\"/><w:right w:w=\"" + twipsText(now.margins.right()) +
                                               "\" w:type=\"dxa\"/></w:tblCellMar>"});
        if (now.spacing != was.spacing) table.push_back({"tblCellSpacing", now.spacing > 0 ? "<w:tblCellSpacing w:w=\"" + twipsText(now.spacing) + "\" w:type=\"dxa\"/>" : QByteArray()});
        // (A table that adds nothing has no description: a screen reader skips it. Off, what it had is not brought back.)
        const QString title = now.decorative ? QString() : now.altTitle, description = now.decorative ? QString() : now.altText;
        if (title != was.altTitle) table.push_back({"tblCaption", title.isEmpty() ? QByteArray() : "<w:tblCaption w:val=\"" + escapeXml(title, true) + "\"/>"});
        if (description != was.altText) table.push_back({"tblDescription", description.isEmpty() ? QByteArray() : "<w:tblDescription w:val=\"" + escapeXml(description, true) + "\"/>"});
        if (now.decorative != was.decorative) table.push_back({"decorative", now.decorative ? "<jwr:decorative xmlns:jwr=\"" + QByteArray(office::wml::kTableDecorativeNamespace) + "\"/>" : QByteArray()});
        if (now.style != was.style) table.push_back({"tblStyle", now.style.isEmpty() ? QByteArray() : "<w:tblStyle w:val=\"" + escapeXml(now.style, true) + "\"/>"});
        if (now.look != was.look) table.push_back({"tblLook", lookXml(now.look)});
        if (!table.isEmpty()) x.open = patchPr(x.open, kTbl, table);
        QVector<Patch> row;
        if (now.rowHeight != was.rowHeight || now.rowExact != was.rowExact)
            row.push_back({"trHeight", now.rowHeight > 0 ? "<w:trHeight w:val=\"" + twipsText(now.rowHeight) + "\" w:hRule=\"" + (now.rowExact ? "exact" : "atLeast") + "\"/>" : QByteArray()});
        if (now.cantSplit != was.cantSplit) row.push_back({"cantSplit", now.cantSplit ? "<w:cantSplit/>" : QByteArray()});
        if (now.header != was.header) row.push_back({"tblHeader", now.header ? "<w:tblHeader/>" : QByteArray()});
        if (!row.isEmpty())
            for (int r = a.r0; r <= a.r1 && r < x.rows.size(); ++r) x.rows[r].open = patchPr(x.rows[r].open, kRow, row);
        QVector<Patch> cell;
        if (now.valign != was.valign) cell.push_back({"vAlign", QByteArray("<w:vAlign w:val=\"") + (now.valign == flow::CellAlign::Center ? "center" : now.valign == flow::CellAlign::Bottom ? "bottom" : "top") + "\"/>"});
        if (now.noWrap != was.noWrap) cell.push_back({"noWrap", now.noWrap ? "<w:noWrap/>" : QByteArray()});
        if (now.fitText != was.fitText) cell.push_back({"tcFitText", now.fitText ? "<w:tcFitText/>" : QByteArray()});
        if (now.direction != was.direction)
            cell.push_back({"textDirection", now.direction == flow::CellDirection::TopToBottom ? QByteArray("<w:textDirection w:val=\"tbRl\"/>") : now.direction == flow::CellDirection::BottomToTop ? QByteArray("<w:textDirection w:val=\"btLr\"/>") : QByteArray()});
        if (!cell.isEmpty()) forCells(x, v, a, [&](XCell &cc, const flow::TableLayout::Cell &) { cc.open = patchPr(cc.open, kCell, cell); });
        if (now.columnWidth != was.columnWidth && now.columnWidth > 0) {
            QVector<double> columns = x.columns;
            for (int col = a.c0; col <= a.c1 && col < columns.size(); ++col) columns[col] = now.columnWidth;
            setColumns(x, v, columns);
            // (the cells of the columns say the width as it was given: in percent when it was, else in points)
            forCells(x, v, a, [&](XCell &cc, const flow::TableLayout::Cell &lc) {
                const QByteArray w = now.columnPercent > 0 && lc.span == 1 ? "<w:tcW w:w=\"" + QByteArray::number(int(std::lround(now.columnPercent * 50))) + "\" w:type=\"pct\"/>"
                                                                           : "<w:tcW w:w=\"" + QByteArray::number(twipsOf(columns, lc.col, lc.span)) + "\" w:type=\"dxa\"/>";
                cc.open = patchPr(cc.open, kCell, {{"tcW", w}});
            });
        }
        return true;
    });
    endLookChange(doc, c, look);
    c.endEditBlock();
}

void setTableStyle(WriteDoc &doc, QTextCursor &c, const QString &styleId)
{
    const CursorStoryScope inStory(doc, c);
    TableCommand command(doc, trackedMarksCanBeResolved(doc));   // (a change of the look is recorded)
    const auto look = beginLookChange(doc, c, true);
    if (!styleId.isEmpty()) doc.ensureTableStyle(styleId);
    c.beginEditBlock();
    editTable(doc, c, [&](XTable &x, const View &, const Area &) {
        x.open = patchPr(x.open, kTbl, {{"tblStyle", styleId.isEmpty() ? QByteArray() : "<w:tblStyle w:val=\"" + escapeXml(styleId, true) + "\"/>"}});
        return true;
    });
    endLookChange(doc, c, look);
    c.endEditBlock();
}

// The tables of one story (the text's, or a header's or a footer's) that have one of the styles are made again from them.
static void restyleTablesInStory(WriteDoc &doc, QTextDocument *d, const QSet<QString> &styleIds)
{
    const TableStoryScope inStory(doc, d);
    const flow::TableStore &store = doc.flow().tables;
    // The tables that have one of the styles are found in one pass over the paragraphs (each with a paragraph that is directly in it, the nested ones too, the outer ones first).
    QVector<int> found;
    QSet<const flow::TableData *> seen;
    const QString normal = doc.styleSheet().defaultId(QStringLiteral("table"));
    for (QTextBlock b = d->begin(); b.isValid(); b = b.next()) {
        const flow::CellRecord *rec = store.get(cellKeyOf(b));
        if (!rec || !rec->table || seen.contains(rec->table.get())) continue;
        seen.insert(rec->table.get());
        const TablePart *part = static_cast<const TablePart *>(rec->table->app.get());
        const QString style = part && part->mark ? (part->mark->style.isEmpty() ? normal : part->mark->style) : normal;
        if (styleIds.contains(style)) found.push_back(b.position());
    }
    for (int pos : std::as_const(found)) {
        QTextCursor c(d);
        c.setPosition(pos);
        const auto v = viewAt(doc, pos);
        if (!v) continue;
        const int from = v->index.refs()[size_t(v->first)].pos, to = v->index.refs()[size_t(v->last - 1)].end;
        restyleTable(doc, c);
        // (the table is made again in the same places: the index of the tables is brought up to date for it, not made again for every table)
        auto &cache = *std::static_pointer_cast<ViewCache>(doc.tableViewCache);
        if (cache.story == d && cache.index && cache.index->refresh(d, from, to)) {
            cache.revision = d->revision();
            cache.characters = d->characterCount();
            cache.records = store.count();
            cache.last.reset();
        }
    }
}

void restyleTablesOfStyles(WriteDoc &doc, const QSet<QString> &styleIds)
{
    TableCommand command(doc);
    // The text's tables, and those of every header and footer that is open for editing (one that is shared by sections is visited once; a header as the file has it is not made over here:
    // it names its table's style, which is the one the pages draw it by).
    QVector<QTextDocument *> stories{doc.story()};
    for (int section = 0; section < doc.flow().sections.size(); ++section)
        for (const bool footer : {false, true})
            for (int slot = 0; slot < 3; ++slot) {
                QTextDocument *s = doc.headerFooterStory(section, footer, slot);
                QByteArray source;
                if (s && s != doc.story() && doc.isHeaderFooterStory(s) && !doc.headerFooterAsRead(s, &source) && !stories.contains(s)) stories.push_back(s);
            }
    for (QTextDocument *d : std::as_const(stories)) restyleTablesInStory(doc, d, styleIds);
}

void setTableLook(WriteDoc &doc, QTextCursor &c, int mask, bool on)
{
    const CursorStoryScope inStory(doc, c);
    TableCommand command(doc, trackedMarksCanBeResolved(doc));   // (a change of the look is recorded)
    const auto lookRecord = beginLookChange(doc, c, true);
    c.beginEditBlock();
    editTable(doc, c, [&](XTable &x, const View &, const Area &) {
        int look = readTableMark(TableMark::Table, x.open).look;
        look = on ? (look | mask) : (look & ~mask);
        x.open = patchPr(x.open, kTbl, {{"tblLook", lookXml(look)}});
        return true;
    });
    endLookChange(doc, c, lookRecord);
    c.endEditBlock();
}

// ---- a new table

bool insertReadyTable(WriteDoc &doc, QTextCursor &c, ReadyTable kind, const QDate &month)
{
    const auto word = [](const char *text) { return QCoreApplication::translate("jp::write::ReadyTables", text); };
    QVector<QStringList> rows;
    NewTable table;
    switch (kind) {
    case ReadyTable::Calendar: {
        const QDate first(month.year(), month.month(), 1);
        QStringList days;
        for (int d = 0; d < 7; ++d) days << QLocale().dayName(d == 0 ? 7 : d, QLocale::ShortFormat);   // (Sunday first)
        rows << days;
        QStringList week;
        for (int blank = 0; blank < first.dayOfWeek() % 7; ++blank) week << QString();
        for (int day = 1; day <= first.daysInMonth(); ++day) {
            week << QString::number(day);
            if (week.size() == 7) {
                rows << week;
                week.clear();
            }
        }
        if (!week.isEmpty()) {
            while (week.size() < 7) week << QString();
            rows << week;
        }
        table.style = QStringLiteral("TableGrid");
        break;
    }
    case ReadyTable::Matrix:
        rows << QStringList{QString(), word(QT_TRANSLATE_NOOP("jp::write::ReadyTables", "Column 1")), word(QT_TRANSLATE_NOOP("jp::write::ReadyTables", "Column 2")), word(QT_TRANSLATE_NOOP("jp::write::ReadyTables", "Column 3"))};
        for (int r = 1; r <= 3; ++r) rows << QStringList{word(QT_TRANSLATE_NOOP("jp::write::ReadyTables", "Row %1")).arg(r), QString(), QString(), QString()};
        table.style = QStringLiteral("GridTable4-Accent1");
        break;
    case ReadyTable::List:
        rows << QStringList{word(QT_TRANSLATE_NOOP("jp::write::ReadyTables", "Item")), word(QT_TRANSLATE_NOOP("jp::write::ReadyTables", "Description")), word(QT_TRANSLATE_NOOP("jp::write::ReadyTables", "Quantity")), word(QT_TRANSLATE_NOOP("jp::write::ReadyTables", "Price"))};
        for (int r = 0; r < 4; ++r) rows << QStringList{QString(), QString(), QString(), QString()};
        table.style = QStringLiteral("ListTable3-Accent1");
        break;
    case ReadyTable::Schedule:
        rows << QStringList{QString(), word(QT_TRANSLATE_NOOP("jp::write::ReadyTables", "Monday")), word(QT_TRANSLATE_NOOP("jp::write::ReadyTables", "Tuesday")), word(QT_TRANSLATE_NOOP("jp::write::ReadyTables", "Wednesday")), word(QT_TRANSLATE_NOOP("jp::write::ReadyTables", "Thursday")), word(QT_TRANSLATE_NOOP("jp::write::ReadyTables", "Friday"))};
        for (const char *time : {QT_TRANSLATE_NOOP("jp::write::ReadyTables", "9:00"), QT_TRANSLATE_NOOP("jp::write::ReadyTables", "10:00"), QT_TRANSLATE_NOOP("jp::write::ReadyTables", "11:00"), QT_TRANSLATE_NOOP("jp::write::ReadyTables", "1:00"), QT_TRANSLATE_NOOP("jp::write::ReadyTables", "2:00")}) rows << QStringList{word(time), QString(), QString(), QString(), QString(), QString()};
        table.style = QStringLiteral("GridTable4-Accent1");
        break;
    }
    table.rows = int(rows.size());
    table.columns = int(rows.first().size());
    const CursorStoryScope inStory(doc, c);
    TableCommand command(doc);
    c.beginEditBlock();
    if (!insertTable(doc, c, table)) {
        c.endEditBlock();
        return false;
    }
    const int start = c.position();
    bool firstCell = true;
    for (const QStringList &row : std::as_const(rows))
        for (const QString &text : row) {
            if (!firstCell) tabThroughCells(doc, c, false);
            firstCell = false;
            if (!text.isEmpty()) c.insertText(text);
        }
    c.setPosition(start);
    c.endEditBlock();
    return true;
}

namespace {

// The least width in points of a column of a table made in a cell: narrower columns are slivers no words fit in.
constexpr double kNarrowestNestedColumn = 18.0;

// The width in points a table made in the cell at `position` has to be in (the cell's, less its margins).
double roomInCell(WriteDoc &doc, int position)
{
    const CellRoom room = cellRoomAt(doc, tableStory(doc), position);
    return room.width > 0 ? room.width : textWidthAt(doc, position);
}

// Whether a table of `columns` columns may be made in the cell at `position`: it is no deeper than a saved file reads as tables (office::wml::kMaxTableDepth, so that it opens again as the
// tables it is), and its columns are not slivers. False says why (the table's `tableNotice`), and nothing is changed either way.
bool roomToNest(WriteDoc &doc, int position, int columns)
{
    const flow::TableStore &store = doc.flow().tables;
    int inside = 0;   // the tables the cell is in
    for (const flow::CellRecord *r = store.get(cellKeyOf(tableStory(doc)->findBlock(position))); r && inside <= office::wml::kMaxTableDepth; r = store.get(r->parent)) ++inside;
    if (inside >= office::wml::kMaxTableDepth) return refuse(doc, tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "A table can't be nested deeper than 8 tables.")));
    if (roomInCell(doc, position) / columns < kNarrowestNestedColumn) return refuse(doc, tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "A table with that many columns is too wide for the cell it would be in.")));
    return true;
}

} // namespace

bool insertTable(WriteDoc &doc, QTextCursor &c, const NewTable &table)
{
    const CursorStoryScope inStory(doc, c);
    TableCommand command(doc, true);
    if (table.rows < 1 || table.columns < 1 || table.rows > 500 || table.columns > 63) return false;
    QTextDocument *d = tableStory(doc);
    // (a note's words are paragraphs and no more: the notes the pages set hold no table)
    if (doc.footnoteIdOf(c.document())) return refuse(doc, tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "A table can't be put in a footnote yet.")));
    if (inEndnoteWords(c)) return refuse(doc, tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "A table can't be put in an endnote yet.")));
    if (c.document() != d) return refuse(doc, tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "A table can only be put in the text, a header, or a footer.")));
    if (cellKeyOf(d->findBlock(c.selectionStart())) && !table.nested) return false;
    if (table.nested && cellKeyOf(d->findBlock(c.selectionStart())) && !roomToNest(doc, c.selectionStart(), table.columns)) return false;
    c.beginEditBlock();
    c.setPosition(c.selectionStart());
    const int inCell = cellKeyOf(c.block());   // (a table made in a cell is that cell's: its cells have it as their parent)
    if (c.position() > c.block().position()) insertParagraph(doc, c);
    const QTextBlock after = c.block();
    if (!table.style.isEmpty()) doc.ensureTableStyle(table.style);
    const double room = inCell ? roomInCell(doc, after.position()) : textWidthAt(doc, after.position());   // (a table in a cell fits the cell)
    const double each = table.columnWidth > 0 ? table.columnWidth : room / table.columns;
    QVector<double> columns(table.columns, each);
    if (table.fit == TableFit::Window && table.columnWidth <= 0) columns = QVector<double>(table.columns, room / table.columns);
    XTable x;
    x.columns = columns;
    x.parent = inCell;
    QByteArray pr;
    if (!table.style.isEmpty()) pr += "<w:tblStyle w:val=\"" + escapeXml(table.style, true) + "\"/>";
    if (table.fit == TableFit::Window) pr += "<w:tblW w:w=\"5000\" w:type=\"pct\"/>";
    else if (table.fit == TableFit::Fixed) pr += "<w:tblW w:w=\"" + QByteArray::number(twipsOf(columns, 0, table.columns)) + "\" w:type=\"dxa\"/>";
    else pr += "<w:tblW w:w=\"0\" w:type=\"auto\"/>";
    pr += table.fit == TableFit::Fixed ? "<w:tblLayout w:type=\"fixed\"/>" : "<w:tblLayout w:type=\"autofit\"/>";
    pr += lookXml(0x04A0);
    x.open = "<w:tbl><w:tblPr>" + pr + "</w:tblPr>" + gridXml(columns);
    for (int r = 0; r < table.rows; ++r) {
        XRow row;
        row.open = "<w:tr>";
        if (doc.trackChanges() && !untrackedEditActive()) row.open = markRowInserted(doc, row.open);
        for (int col = 0; col < table.columns; ++col) {
            XCell cell;
            cell.open = "<w:tc><w:tcPr><w:tcW w:w=\"" + QByteArray::number(twipsOf(columns, col, 1)) + "\" w:type=\"dxa\"/></w:tcPr>";
            row.cells.push_back(cell);
        }
        x.rows.push_back(row);
    }
    const QVector<QVector<int>> keys = remake(doc, x);
    // The paragraphs go in before the one the cursor was in, which is the story's first when that is where the cursor is: what the first paragraph holds goes to the new first.
    const QString style = doc.defaultParagraphStyle();
    const flow::TableStore &store = doc.flow().tables;
    const bool atStart = !after.previous().isValid();
    const QTextBlockFormat head = after.blockFormat();
    static const int kHeadProps[] = {prop::RawBefore, prop::ParaAttrs, prop::LastSection, prop::MarkFormat, flow::fp::AdvanceTop};
    int at = after.position();
    const int first = at;
    for (const QVector<int> &row : keys)
        for (int key : row) {
            const CellPart *part = static_cast<const CellPart *>(store.get(key)->cell.app.get());
            QTextBlockFormat bf = doc.styleBlockFormat(style, part ? part->layer.get() : nullptr);
            bf.setProperty(flow::fp::Cell, key);
            if (atStart && at == first)
                for (int k : kHeadProps)
                    if (head.hasProperty(k)) bf.setProperty(k, head.property(k));
            insertBefore(d, d->findBlock(at), bf, doc.styleCharFormat(style, QString(), part ? part->layer.get() : nullptr));
            ++at;
        }
    if (doc.trackChanges() && !untrackedEditActive()) {   // (every paragraph of the new rows says its mark is inserted)
        QVector<int> numbers;
        for (int n = 0; n < at - first; ++n) numbers.push_back(d->findBlock(first + n).blockNumber());
        markParagraphs(doc, numbers, "ins", true);
    }
    if (atStart) {
        QTextBlockFormat bf = d->findBlock(at).blockFormat();
        for (int k : kHeadProps) bf.clearProperty(k);
        QTextCursor(d->findBlock(at)).setBlockFormat(bf);
    }
    c.setPosition(first);
    c.endEditBlock();
    return true;
}


// ---- merging and splitting cells

namespace {

// The area made to hold whole the cells it touches (a cell that is part in and part out is wholly in).
// The cells of the rows an area can touch (those that begin in it, and those that begin above and go down into it), each looked at once.
void forCellsNear(const View &v, const Area &a, const std::function<void(int, const flow::TableLayout::Cell &)> &fn)
{
    const flow::TableLayout &t = *v.layout;
    const int back = t.mostRowsJoined();
    for (int r = std::max(0, a.r0 - back + 1); r <= std::min(a.r1, t.rowCount() - 1); ++r)
        for (int i = t.row(r).cell0; i < t.row(r).cell0 + t.row(r).cells; ++i) {
            ++g_cellsScanned;
            fn(i, t.cell(i));
        }
}

Area closedArea(const View &v, Area a)
{
    bool grew = true;
    while (grew) {
        grew = false;
        forCellsNear(v, a, [&](int, const flow::TableLayout::Cell &lc) {
            if (!hits(lc, a)) return;
            const Area b{std::min(a.r0, lc.row), std::max(a.r1, lc.row + lc.rows - 1), std::min(a.c0, lc.col), std::max(a.c1, lc.col + lc.span - 1)};
            if (b.r0 != a.r0 || b.r1 != a.r1 || b.c0 != a.c0 || b.c1 != a.c1) {
                a = b;
                grew = true;
            }
        });
    }
    return a;
}

// Whether the cells of each row of the area fill its columns from the first to the last with no gap (a row that starts later or ends sooner, because the file leaves
// grid columns empty there, can't be joined with the rows beside it).
bool areaIsFilled(const View &v, const Area &a)
{
    const flow::TableLayout &t = *v.layout;
    for (int r = a.r0; r <= a.r1; ++r) {
        int next = a.c0;
        for (int i = t.row(r).cell0; i < t.row(r).cell0 + t.row(r).cells; ++i) {
            const flow::TableLayout::Cell &lc = t.cell(i);
            if (lc.col + lc.span <= a.c0 || lc.col > a.c1) continue;
            if (lc.col != next) return false;
            next = lc.col + lc.span;
        }
        if (next != a.c1 + 1) return false;
    }
    return true;
}

bool cellIsEmpty(const QTextDocument *d, int from, int to, int ownKey)
{
    for (QTextBlock b = d->findBlock(from); b.isValid() && b.position() < to; b = b.next())
        if (b.length() > 1 || cellKeyOf(b) != ownKey) return false;   // (a table in the cell is something in it, whatever its cells hold)
    return true;
}

// The start of a cell with its width, span, and merge set as given (the span from `col`, in the grid `columns`).
QByteArray cellWith(const QByteArray &open, const QVector<double> &columns, int col, int span, const QString &vmerge)
{
    return patchPr(open, kCell,
                   {{"tcW", "<w:tcW w:w=\"" + QByteArray::number(twipsOf(columns, col, span)) + "\" w:type=\"dxa\"/>"},
                    {"gridSpan", span > 1 ? "<w:gridSpan w:val=\"" + QByteArray::number(span) + "\"/>" : QByteArray()},
                    {"vMerge", vmerge == QLatin1String("restart") ? QByteArray("<w:vMerge w:val=\"restart\"/>") : vmerge == QLatin1String("continue") ? QByteArray("<w:vMerge/>") : QByteArray()}});
}

// With Track Changes on, cells are joined where they stand and the join is recorded: the first cell of each row of the area goes down through the rows (a merge record each), what the other cells hold
// is put after what the first holds as an insertion and is marked deleted where it was. A merge that can't be recorded (a cell joined already, a cell with a change of its own, a table in a cell)
// is not handled here: the answer is empty, and the cells are joined as with Track Changes off.
std::optional<bool> trackedMerge(WriteDoc &doc, QTextCursor &c, const View &v, const Area &a, const QVector<QVector<int>> &inRow)
{
    if (!doc.trackChanges() || untrackedEditActive() || !trackedMarksCanBeResolved(doc)) return std::nullopt;
    const flow::TableLayout &t = *v.layout;
    QTextDocument *d = tableStory(doc);
    for (const QVector<int> &mine : inRow)
        for (const int li : mine) {
            const flow::TableLayout::Cell &lc = t.cell(li);
            if (lc.covered || lc.rows > 1 || lc.rec->cell.vmerge != flow::CellData::VMerge::None || cellHasMarks(lc)) return std::nullopt;   // (a record of the cell's look stays: the first one is the one that gives it back)
            for (QTextBlock b = d->findBlock(lc.from); b.isValid() && b.position() < lc.to; b = b.next())
                if (cellKeyOf(b) != lc.rec->key) return std::nullopt;   // (a table in the cell)
            for (const Revision &rev : revisionsIn(d, lc.from, lc.to))
                if (rev.kind != Revision::CellFormat && rev.kind != Revision::RowFormat && rev.kind != Revision::TableFormat) return std::nullopt;   // (the records of a look are not changes of the words)
        }
    if (a.r1 - a.r0 + 1 > kMostTrackedColumnRows)
        return refuse(doc, tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "Track Changes can mark merged cells in at most 5,000 rows. Turn Track Changes off to merge these cells.")));
    const int topLeft = inRow[0].first();
    struct Carried {
        QTextDocumentFragment words;
        QTextBlockFormat block;
        QTextCharFormat mark;
    };
    QVector<Carried> carry;
    QVector<std::pair<int, int>> goes;   // the words of the other cells, which are marked as deleted
    for (const QVector<int> &mine : inRow)
        for (const int li : mine) {
            const flow::TableLayout::Cell &lc = t.cell(li);
            if (li == topLeft || cellIsEmpty(d, lc.from, lc.to, lc.rec->key)) continue;
            QTextCursor sel(d);
            sel.setPosition(lc.from);
            sel.setPosition(lc.to - 1, QTextCursor::KeepAnchor);
            const QTextBlock first = d->findBlock(lc.from);
            carry.push_back({sel.selection(), first.blockFormat(), first.charFormat()});
            if (lc.to - 1 > lc.from) goes.push_back({lc.from, lc.to - 1});
        }
    const flow::TableLayout::Cell top = t.cell(topLeft);
    if (!viewAt(doc, top.from)) return false;   // (the table is read back there once the words are moved: if it can't be, nothing is changed)
    c.beginEditBlock();
    // (Later places first: marking a deletion puts pieces in the text. The first cell is before every other one.)
    std::sort(goes.begin(), goes.end(), [](const auto &x, const auto &y) { return x.first > y.first; });
    for (const auto &g : std::as_const(goes)) trackRangeDeleted(doc, d, g.first, g.second);
    if (!carry.isEmpty()) {
        const QTextBlock last = d->findBlock(top.to - 1);
        const QTextBlockFormat bf = last.blockFormat();
        const QTextCharFormat cf = last.charFormat();
        const bool onlyEmpty = cellIsEmpty(d, top.from, top.to, top.rec->key);
        QTextCursor put(d);
        const int from = onlyEmpty ? last.position() : last.position() + last.length() - 1;
        put.setPosition(from);
        if (!onlyEmpty) put.insertBlock(bf, cf);
        for (qsizetype i = 0; i < carry.size(); ++i) {
            if (i > 0) put.insertBlock(bf, cf);
            const int at = put.position();
            put.insertFragment(carry[i].words);
            if (i > 0 || !onlyEmpty) {
                QTextBlockFormat own = carry[i].block;
                own.setProperty(flow::fp::Cell, top.rec->key);
                QTextCursor first(d->findBlock(at));
                first.setBlockFormat(own);
                first.setBlockCharFormat(carry[i].mark);
            }
        }
        // (The paragraphs of the other cells' words are the first cell's paragraphs now.)
        for (QTextBlock b = d->findBlock(from); b.isValid() && b.position() <= put.position(); b = b.next())
            if (cellKeyOf(b) != top.rec->key) {
                QTextBlockFormat f = b.blockFormat();
                f.setProperty(flow::fp::Cell, top.rec->key);
                QTextCursor(b).setBlockFormat(f);
            }
        int to = put.position();
        trackRangeInserted(doc, d, from, &to);
    }
    const int rows = a.r1 - a.r0 + 1;
    QTextCursor at(d);
    at.setPosition(top.from);
    const bool marked = editTable(doc, at, [&](XTable &x, const View &w, const Area &) {
        for (int r = a.r0; r <= a.r1 && r < x.rows.size(); ++r) {
            bool first = true;
            for (XCell &cell : x.rows[r].cells) {
                if (cell.li < 0 || cell.li >= w.layout->cellCount()) continue;
                const flow::TableLayout::Cell &lc = w.layout->cell(cell.li);
                if (lc.col < a.c0 || lc.col > a.c1) continue;
                if (!first) {
                    cell.open = patchPr(cell.open, kCell, {{"cellDel", cellMark(doc, "cellDel")}});
                    continue;
                }
                first = false;
                const QByteArray was = cell.open;
                const QString joined = rows > 1 ? (r == a.r0 ? QStringLiteral("restart") : QStringLiteral("continue")) : QString();
                QVector<Patch> marks;
                if (a.c1 > a.c0) {
                    cell.open = cellWith(was, x.columns, a.c0, a.c1 - a.c0 + 1, joined);
                    if (!was.contains("<w:tcPrChange")) marks.push_back({"tcPrChange", LookChange::record(doc, "tcPrChange", "tcPr", LookChange::kidsOf(was, kCell, "tcPr"))});   // (a record the cell has is the first, and stays)
                } else if (rows > 1) {
                    cell.open = patchPr(was, kCell, {{"vMerge", joined == QLatin1String("restart") ? QByteArray("<w:vMerge w:val=\"restart\"/>") : QByteArray("<w:vMerge/>")}});
                }
                if (rows > 1) marks.push_back({"cellMerge", cellMark(doc, "cellMerge", r == a.r0 ? " w:vMerge=\"rest\"" : " w:vMerge=\"cont\"")});
                if (!marks.isEmpty()) cell.open = patchPr(cell.open, kCell, marks);
            }
        }
        return true;
    });
    c.setPosition(top.from);
    c.endEditBlock();
    if (!marked) {
        doc.undo();   // (the words were moved and marked with no cell marks: the document goes back as it was)
        return false;
    }
    return true;
}

} // namespace

bool canMergeCells(WriteDoc &doc, const QTextCursor &c)
{
    if (notInThisStory(doc, c)) return false;
    const CursorStoryScope inStory(doc, c);
    const auto v = viewAt(doc, c.selectionStart());
    if (!v) return false;
    const Area a = closedArea(*v, areaOf(*v, c));
    int real = 0;
    forCellsNear(*v, a, [&](int, const flow::TableLayout::Cell &lc) {
        if (hits(lc, a) && !lc.covered) ++real;
    });
    return real > 1 && areaIsFilled(*v, a);
}

bool mergeCells(WriteDoc &doc, QTextCursor &c)
{
    if (notInThisStory(doc, c)) return false;
    const CursorStoryScope inStory(doc, c);
    if (lockedByControl(c)) return false;   // (a content control keeps what is in it)
    TableCommand command(doc, trackedMarksCanBeResolved(doc));   // (a merge is recorded where it can be)
    const auto v = viewAt(doc, c.selectionStart());
    if (!v) return false;
    if (takesTrackedRow(doc, *v)) return false;
    const Area a = closedArea(*v, areaOf(*v, c));
    const flow::TableLayout &t = *v->layout;
    QTextDocument *d = tableStory(doc);
    // The cells in the area, row by row (a cell joined down is in the row it begins in, and the rows under it have its continuations).
    QVector<QVector<int>> inRow(a.r1 - a.r0 + 1);
    int real = 0;
    forCellsNear(*v, a, [&](int i, const flow::TableLayout::Cell &lc) {
        if (!hits(lc, a)) return;
        if (!lc.covered) ++real;
        inRow[lc.row - a.r0].push_back(i);
    });
    if (real < 2 || !areaIsFilled(*v, a)) return false;
    if (const std::optional<bool> done = trackedMerge(doc, c, *v, a, inRow)) return *done;
    command.declineTracking();
    retireRange(doc, t.cell(inRow[0].first()).from, t.cell(inRow.last().last()).to);
    const int topLeft = inRow[0].first();
    // What the other cells hold, to be put after what the first has: the cells with something in them, in reading order.
    QVector<QTextDocumentFragment> carry;
    QVector<int> carriedKeys;   // (the cells they are from)
    QVector<std::pair<QTextBlockFormat, QTextCharFormat>> carryFormats;   // (the formats of their first paragraphs, which a fragment does not give back)
    bool carryStartsPlain = false;
    for (const QVector<int> &mine : std::as_const(inRow))
        for (int li : mine) {
            const flow::TableLayout::Cell &lc = t.cell(li);
            if (li == topLeft || lc.covered || cellIsEmpty(d, lc.from, lc.to, lc.rec->key)) continue;
            QTextCursor sel(d);
            sel.setPosition(lc.from);
            sel.setPosition(lc.to - 1, QTextCursor::KeepAnchor);
            if (carry.isEmpty()) carryStartsPlain = cellKeyOf(d->findBlock(lc.from)) == lc.rec->key;
            carryFormats.push_back({d->findBlock(lc.from).blockFormat(), d->findBlock(lc.from).charFormat()});
            carry.push_back(sel.selection());
            carriedKeys.push_back(lc.rec->key);
        }
    // (a first cell with nothing in it takes the first thing carried in its one paragraph, when that begins with a paragraph of its cell)
    const bool firstCarriedIsPlain = !carry.isEmpty() && carryStartsPlain;
    // The parts: one cell for the area in each of its rows.
    XTable x = modelOf(*v);
    QVector<int> at(inRow.size(), -1);
    for (int r = a.r0; r <= a.r1; ++r) {
        XRow &row = x.rows[r];
        const QVector<int> &mine = inRow[r - a.r0];
        for (int i = 0; i < row.cells.size(); ++i)
            if (row.cells[i].li == mine.first()) at[r - a.r0] = i;
        XCell cell = row.cells[at[r - a.r0]];
        // What the cells that are joined had between them (a bookmark, a content control) is kept with the cell they are joined into.
        {
            auto part = std::make_shared<CellPart>(cell.part ? *cell.part : CellPart());
            for (int k = 1; k < mine.size(); ++k) {
                const XCell &other = row.cells[at[r - a.r0] + k];
                if (!other.part) continue;
                part->before += other.part->before;
                part->tail += other.part->tail;
            }
            cell.part = part;
        }
        cell.open = cellWith(cell.open, x.columns, a.c0, a.c1 - a.c0 + 1, r == a.r0 ? (a.r1 > a.r0 ? QStringLiteral("restart") : QString()) : QStringLiteral("continue"));
        cell.tag = 1;
        row.cells.erase(row.cells.begin() + at[r - a.r0], row.cells.begin() + at[r - a.r0] + mine.size());
        row.cells.insert(at[r - a.r0], cell);
    }
    c.beginEditBlock();
    const QVector<QVector<int>> keys = remake(doc, x);
    const int before = d->characterCount();
    const std::vector<flow::BlockRef> &refs = v->index.refs();
    const int tableFrom = refs[size_t(v->first)].pos, tableEnd = refs[size_t(v->last - 1)].end;
    // The old keys that become the new ones: the cells that stay, and the ones that are joined into a row's one.
    QHash<int, int> map;
    for (int r = 0; r < x.rows.size(); ++r)
        for (int i = 0; i < x.rows[r].cells.size(); ++i)
            if (x.rows[r].cells[i].key) map.insert(x.rows[r].cells[i].key, keys[r][i]);
    const int topKey = keys[a.r0][at[0]];
    for (int r = a.r0; r <= a.r1; ++r)
        for (int li : inRow[r - a.r0]) map.insert(t.cell(li).rec->key, keys[r][at[r - a.r0]]);
    // The rows below the first lose their cells' paragraphs but one, which is empty.
    for (int r = a.r1; r > a.r0; --r) {
        const QVector<int> &mine = inRow[r - a.r0];
        const int from = t.cell(mine.first()).from, to = t.cell(mine.last()).to;
        QTextBlock first = d->findBlock(from);
        const QTextBlock lastOfRow = d->findBlock(to - 1);
        if (first.length() > 1) {
            QTextCursor wipe(d);
            wipe.setPosition(first.position());
            wipe.setPosition(first.position() + first.length() - 1, QTextCursor::KeepAnchor);
            wipe.removeSelectedText();
        }
        first = d->findBlock(from);
        {
            // (the paragraph that is left is the cell's own, though the cell began with a table: that table is carried or taken out with the rest)
            QTextBlockFormat own = first.blockFormat();
            own.setProperty(flow::fp::Cell, t.cell(mine.first()).rec->key);
            QTextCursor(first).setBlockFormat(own);
        }
        if (lastOfRow != first) removeParagraphs(d, first.next(), lastOfRow);
    }
    {
        // The first row: the other cells' paragraphs go, and what they held is put after the first cell's.
        const QVector<int> &mine = inRow[0];
        const flow::TableLayout::Cell &firstCell = t.cell(mine.first());
        if (mine.size() > 1) removeParagraphs(d, d->findBlock(firstCell.to), d->findBlock(t.cell(mine.last()).to - 1));
        if (!carry.isEmpty()) {
            const QTextBlock last = d->findBlock(firstCell.to - 1);
            const QTextBlockFormat bf = last.blockFormat();
            const QTextCharFormat cf = last.charFormat();
            const bool onlyEmpty = cellIsEmpty(d, firstCell.from, firstCell.to, firstCell.rec->key) && firstCarriedIsPlain;
            QTextCursor put(d);
            int from;
            if (onlyEmpty) {
                // (A first cell with nothing in it has the first thing carried in its one paragraph.)
                from = last.position();
                put.setPosition(from);
            } else {
                put.setPosition(last.position() + last.length() - 1);
                put.insertBlock(bf, cf);
                from = put.position();
            }
            for (int i = 0; i < carry.size(); ++i) {
                if (i > 0) put.insertBlock(bf, cf);
                // (A fragment put into a paragraph that is there takes that paragraph's format for its first: it is given its own back, which is that of a cell of a table when the
                // cell began with one.)
                const int at = put.position();
                put.insertFragment(carry[i]);
                if (i > 0 || !onlyEmpty) {
                    QTextCursor first(d->findBlock(at));
                    first.setBlockFormat(carryFormats[i].first);
                    first.setBlockCharFormat(carryFormats[i].second);
                }
            }
            // The paragraphs of the cells they were in are the merged cell's; the cells of tables in them are the cells of those tables, which are in the merged cell now.
            QHash<int, int> intoTop;
            for (int key : std::as_const(carriedKeys)) intoTop.insert(key, topKey);
            Remap nested(&doc.flow().tables, intoTop, &doc.retiredCells);
            for (QTextBlock b = d->findBlock(from); b.isValid() && b.position() <= put.position(); b = b.next()) {
                const int key = cellKeyOf(b);
                const int now = nested.keyFor(key);
                if (now == key) continue;
                QTextBlockFormat f = b.blockFormat();
                f.setProperty(flow::fp::Cell, now);
                QTextCursor(b).setBlockFormat(f);
            }
        }
    }
    giveKeys(doc, tableFrom, tableEnd + (d->characterCount() - before), map);
    c.setPosition(t.cell(topLeft).from);
    c.endEditBlock();
    return true;
}

bool canSplitCell(WriteDoc &doc, const QTextCursor &c)
{
    if (notInThisStory(doc, c)) return false;
    const CursorStoryScope inStory(doc, c);
    const auto v = viewAt(doc, c.selectionStart());
    if (!v) return false;
    const int li = v->layout->cellOfPosition(c.selectionStart());
    return li >= 0 && !v->layout->cell(li).covered;
}

bool splitCells(WriteDoc &doc, QTextCursor &c, int columns, int rows)
{
    if (notInThisStory(doc, c)) return false;
    const CursorStoryScope inStory(doc, c);
    if (lockedByControl(c)) return false;   // (a content control keeps what is in it)
    TableCommand command(doc, trackedMarksCanBeResolved(doc));   // (a split is recorded where it can be)
    if (columns < 1 || rows < 1 || (columns == 1 && rows == 1)) return refuse(doc, tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "A cell is split into at least two cells.")));   // (not the product: two huge counts overflow it)
    if (columns > 63) return refuse(doc, tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "A cell can be split into at most 63 columns.")));
    if (rows > 500) return refuse(doc, tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "A cell can be split into at most 500 rows.")));
    const auto v = viewAt(doc, c.selectionStart());
    if (!v) return refuse(doc, tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "The caret is not in a table.")));
    if (takesTrackedRow(doc, *v)) return false;
    const flow::TableLayout &t = *v->layout;
    const int li = t.cellOfPosition(c.selectionStart());
    if (li < 0) return refuse(doc, tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "The caret is not in a cell.")));
    if (t.cell(li).covered) return refuse(doc, tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "This part of a joined cell can't be split: split the cell it is joined to.")));
    const flow::TableLayout::Cell L = t.cell(li);
    const int R = L.rows, n = columns, m = rows;
    if (m > 1 && R > 1 && m != R) return refuse(doc, tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "A cell that is joined down over %1 rows can be split into 1 row or into %1 rows.")).arg(R));   // (as many rows as it joins, or kept joined)
    {
        const int moreColumns = std::max(0, n - L.span), moreRows = m > 1 && R == 1 ? m - 1 : 0;
        if (pastTheLimits(doc, t.rowCount() + moreRows, columnCountOf(t) + moreColumns,
                          qint64(t.cellCount()) + qint64(R) * (n - 1) + qint64(moreRows) * (t.row(L.row).cells + n - 1)))
            return false;
    }
    bool trackedAcross = false;
    if (doc.trackChanges() && !untrackedEditActive() && trackedMarksCanBeResolved(doc)) {
        // A cell joined down that is split into the rows it joins stays as the cells it is: each row's cell says it was joined (what it held stays in the first).
        bool clean = R > 1 && m == R && n == 1 && L.rec->cell.vmerge == flow::CellData::VMerge::Restart;
        for (int r = L.row; clean && r < L.row + R && r < t.rowCount(); ++r)
            for (int i = t.row(r).cell0; i < t.row(r).cell0 + t.row(r).cells; ++i)
                if (t.cell(i).col == L.col && t.cell(i).span == L.span && cellHasRecords(t.cell(i))) clean = false;
        if (clean) {
            QTextCursor at(tableStory(doc));
            at.setPosition(L.from);
            c.beginEditBlock();
            const bool done = editTable(doc, at, [&](XTable &x, const View &w, const Area &) {
                for (int r = L.row; r < L.row + R && r < x.rows.size(); ++r)
                    for (XCell &cell : x.rows[r].cells) {
                        if (cell.li < 0 || cell.li >= w.layout->cellCount()) continue;
                        const flow::TableLayout::Cell &lc = w.layout->cell(cell.li);
                        if (lc.col != L.col || lc.span != L.span) continue;
                        const char *was = lc.rec->cell.vmerge == flow::CellData::VMerge::Restart ? " w:vMergeOrig=\"rest\"" : lc.rec->cell.vmerge == flow::CellData::VMerge::Continue ? " w:vMergeOrig=\"cont\"" : "";
                        cell.open = patchPr(cell.open, kCell, {{"vMerge", QByteArray()}, {"cellMerge", cellMark(doc, "cellMerge", was)}});
                    }
                return true;
            });
            c.setPosition(L.from);
            c.endEditBlock();
            return done;
        }
        // A cell split into columns it already has stays as the first of them, narrower (a record of its old width and span), with the others put in as cells that are new.
        trackedAcross = R == 1 && m == 1 && n > 1 && n <= L.span && L.rec->cell.vmerge == flow::CellData::VMerge::None && !cellHasMarks(L);
        if (!trackedAcross) command.declineTracking();
    }
    QTextDocument *d = tableStory(doc);
    XTable x = modelOf(*v);
    // The grid: a cell split into more columns than it takes gets columns more, made from the widest it takes.
    QVector<double> grid = x.columns;
    int extra = 0, widest = L.col;
    if (n > L.span) {
        extra = n - L.span;
        for (int g = L.col; g < L.col + L.span; ++g)
            if (grid[g] > grid[widest]) widest = g;
        // (in whole twentieths of a point, as the file has them: the first has what is left)
        const double share = std::round(grid[widest] * 20.0 / (extra + 1)) / 20.0;
        grid[widest] -= share * extra;
        for (int k = 0; k < extra; ++k) grid.insert(widest + 1, share);
    }
    struct Place { int col, span; };
    auto placeOf = [&](const flow::TableLayout::Cell &lc) {
        Place p{lc.col, lc.span};
        if (extra > 0) {
            if (lc.col > widest) p.col += extra;
            else if (lc.col + lc.span - 1 >= widest) p.span += extra;
        }
        return p;
    };
    // The cells that are not split follow the grid.
    for (XRow &row : x.rows)
        for (XCell &cell : row.cells) {
            const flow::TableLayout::Cell &lc = t.cell(cell.li);
            const Place p = placeOf(lc);
            const TableMark cm = readTableMark(TableMark::Cell, cell.open);
            QVector<Patch> ps;
            if (cm.cellWidth.type != QLatin1String("pct")) ps.push_back({"tcW", "<w:tcW w:w=\"" + QByteArray::number(twipsOf(grid, p.col, p.span)) + "\" w:type=\"dxa\"/>"});
            if (p.span != lc.span) ps.push_back({"gridSpan", p.span > 1 ? "<w:gridSpan w:val=\"" + QByteArray::number(p.span) + "\"/>" : QByteArray()});
            if (!ps.isEmpty()) cell.open = patchPr(cell.open, kCell, ps);
            cell.like = lc.from;
        }
    if (extra > 0) {
        // The rows that leave grid columns empty at their ends have more of them when the new columns are there, and say how wide the gap is.
        const int was = int(x.columns.size());
        for (int ri = 0; ri < x.rows.size(); ++ri) {
            const flow::RowData *data = t.row(ri).data;
            if (data->before <= 0 && data->after <= 0) continue;
            setRowGaps(x.rows[ri], data->before + (widest < data->before ? extra : 0), data->after + (widest >= was - data->after ? extra : 0), grid);
        }
        x.open = patchPr(x.open, kTbl, {}, gridXml(grid));
        x.columns = grid;
    }
    QVector<int> spans;
    if (n <= L.span) {
        for (int k = 0; k < n; ++k) spans << L.span / n + (k < L.span % n ? 1 : 0);
    } else {
        spans = QVector<int>(n, 1);
    }
    // What is to be put in: each group is paragraphs that go in at a place of the story, in the order of `order` (a later one goes after an earlier one at the same place).
    struct Group {
        int pos = 0, order = 0;
        QVector<std::pair<int, int>> cells;     // [row, index] in the new parts
    };
    QVector<Group> groups;
    const int newCol = placeOf(L).col;
    auto splitCellsOf = [&](XRow &row, int at, const XCell &base, const QString &vmerge, int rowIndex, int pos, int order) {
        row.cells.removeAt(at);
        Group g;
        g.pos = pos;
        g.order = order;
        int col = newCol;
        for (int k = 0; k < n; ++k) {
            XCell cell = base;
            cell.key = k == 0 ? base.key : 0;
            cell.li = k == 0 ? base.li : -1;
            if (k > 0) cell.part.reset();
            cell.open = cellWith(base.open, grid, col, spans[k], vmerge);
            if (trackedAcross && k > 0)
                cell.open = patchPr(cell.open, kCell, {{"cellIns", cellMark(doc, "cellIns")}, {"tcPrChange", QByteArray()}});
            else if (trackedAcross && !base.open.contains("<w:tcPrChange"))   // (a record the cell has is the first, and stays)
                cell.open = patchPr(cell.open, kCell, {{"tcPrChange", LookChange::record(doc, "tcPrChange", "tcPr", LookChange::kidsOf(base.open, kCell, "tcPr"))}});
            col += spans[k];
            row.cells.insert(at + k, cell);
            if (k > 0) g.cells.push_back({rowIndex, at + k});
        }
        if (!g.cells.isEmpty()) groups.push_back(g);
    };
    // The rows the cell covers: its cell in each is replaced by the new ones.
    for (int r = L.row; r < L.row + R; ++r) {
        XRow &row = x.rows[r];
        int at = -1;
        for (int i = 0; i < row.cells.size(); ++i) {
            const flow::TableLayout::Cell &lc = t.cell(row.cells[i].li);
            if (lc.col == L.col && lc.span == L.span) at = i;
        }
        if (at < 0) return false;
        const XCell base = row.cells[at];
        QString vmerge;
        if (m == 1 && R > 1) vmerge = r == L.row ? QStringLiteral("restart") : QStringLiteral("continue");
        splitCellsOf(row, at, base, vmerge, r, t.cell(base.li).to, r * 2);
    }
    // A cell of one row split into rows: rows under its row, in which the cells beside it go on (they are joined down through them).
    if (m > 1 && R == 1) {
        XRow &src = x.rows[L.row];
        QVector<XRow> added;
        int firstAt = -1;
        for (int i = 0; i < src.cells.size(); ++i)
            if (src.cells[i].li == li) firstAt = i;
        for (int j = 0; j < m - 1; ++j) {
            XRow row;
            row.open = patchPr(rowOpenFor(src.open), kRow, {{"trHeight", QByteArray()}});
            Group g;
            g.pos = t.row(L.row).to;
            g.order = 1000 + j;
            int col = newCol;
            for (int i = 0; i < src.cells.size(); ++i) {
                XCell cell = src.cells[i];
                cell.key = 0;
                cell.part.reset();
                const bool mine = i >= firstAt && i < firstAt + n;
                if (mine) {
                    cell.li = -1;
                    cell.open = cellWith(cell.open, grid, col, spans[i - firstAt], QString());
                    col += spans[i - firstAt];
                    cell.like = L.from;
                } else {
                    // (a cell beside the split one: it begins a join in the row, and continues it here)
                    const flow::TableLayout::Cell &lc = t.cell(cell.li);
                    const Place p = placeOf(lc);
                    cell.open = cellWith(cell.open, grid, p.col, p.span, QStringLiteral("continue"));
                    cell.li = -1;
                }
                row.cells.push_back(cell);
                g.cells.push_back({L.row + 1 + j, i});
            }
            added.push_back(row);
            groups.push_back(g);
        }
        for (int i = 0; i < src.cells.size(); ++i) {
            if (i >= firstAt && i < firstAt + n) continue;
            const flow::TableLayout::Cell &lc = t.cell(src.cells[i].li);
            if (lc.rows == 1 && !lc.covered) {
                const Place p = placeOf(lc);
                src.cells[i].open = cellWith(src.cells[i].open, grid, p.col, p.span, QStringLiteral("restart"));
            }
        }
        for (int j = 0; j < added.size(); ++j) x.rows.insert(L.row + 1 + j, added[j]);
    }
    c.beginEditBlock();
    const QVector<QVector<int>> keys = remake(doc, x);
    const int before = d->characterCount();
    const std::vector<flow::BlockRef> &refs = v->index.refs();
    const int tableFrom = refs[size_t(v->first)].pos, tableEnd = refs[size_t(v->last - 1)].end;
    QHash<int, int> map;
    for (int r = 0; r < x.rows.size(); ++r)
        for (int i = 0; i < x.rows[r].cells.size(); ++i)
            if (x.rows[r].cells[i].key) map.insert(x.rows[r].cells[i].key, keys[r][i]);
    // The new paragraphs, the later places first (so that the places of the ones before are as they were).
    std::sort(groups.begin(), groups.end(), [](const Group &a, const Group &b) { return a.pos != b.pos ? a.pos > b.pos : a.order > b.order; });
    for (const Group &g : std::as_const(groups)) {
        int at = g.pos;
        for (const auto &place : g.cells) {
            const XCell &cell = x.rows[place.first].cells[place.second];
            const QTextBlock like = d->findBlock(cell.like >= 0 ? cell.like : L.from);
            insertBefore(d, d->findBlock(at), emptyLike(like.blockFormat(), keys[place.first][place.second]), markOf(like));
            ++at;
        }
    }
    giveKeys(doc, tableFrom, tableEnd + (d->characterCount() - before), map);
    c.setPosition(L.from);
    c.endEditBlock();
    return true;
}


qint64 tableViewsBuiltForTest() { return g_viewsBuilt; }
qint64 textToTableFragmentsMadeForTest() { return g_fragmentsMade; }
qint64 formulaRangeCellsScannedForTest() { return g_rangeCellsScanned; }
qint64 tableIndexRebuildsForTest() { return g_indexRebuilds; }
int tableRecordsReachableForTest(WriteDoc &doc) { return int(reachableKeys(doc).size()); }
qint64 tableCellsScannedForTest() { return g_cellsScanned; }
qint64 tableFontMeasuresMadeForTest() { return g_fontMeasures; }

void selectInTable(WriteDoc &doc, QTextCursor &c, TableUnit unit)
{
    const CursorStoryScope inStory(doc, c);
    const auto v = viewAt(doc, c.selectionStart());
    if (!v) return;
    const flow::TableLayout &t = *v->layout;
    const int li = t.cellOfPosition(c.selectionStart());
    if (li < 0) return;
    const flow::TableLayout::Cell here = t.cell(li);
    int first = li, last = li;
    if (unit == TableUnit::Row) {
        const flow::TableLayout::Row &row = t.row(here.row);
        first = row.cell0;
        last = row.cell0 + row.cells - 1;
    } else if (unit == TableUnit::Column) {
        first = -1;
        for (int i = 0; i < t.cellCount(); ++i)
            if (t.cell(i).col <= here.col && t.cell(i).col + t.cell(i).span > here.col) {
                if (first < 0) first = i;
                last = i;
            }
    } else if (unit == TableUnit::Table) {
        first = 0;
        last = t.cellCount() - 1;
    }
    c.setPosition(t.cell(first).from);
    c.setPosition(std::max(t.cell(last).from, t.cell(last).to - 1), QTextCursor::KeepAnchor);
}

// ---- converting text and tables, splitting, sorting, and the cells of formulas

namespace {

// What a cell says in words: its paragraphs (the ones of the cell itself, not of a table in it) with a new line between.
QString textOfCell(const QTextDocument *d, const flow::TableLayout::Cell &cell)
{
    QString out;
    bool first = true;
    for (QTextBlock b = d->findBlock(cell.from); b.isValid() && b.position() < cell.to; b = b.next()) {
        if (cellKeyOf(b) != cell.rec->key) continue;
        if (!first) out += QLatin1Char('\n');
        first = false;
        out += b.text();
    }
    return out;
}

// A number as people write it in a cell: with a currency sign, thousands commas, a percent sign, or in parentheses when it is below zero.
std::optional<double> numberOfText(QString s)
{
    s = s.trimmed();
    if (s.isEmpty()) return std::nullopt;
    bool negative = false;
    if (s.startsWith(QLatin1Char('(')) && s.endsWith(QLatin1Char(')'))) {
        negative = true;
        s = s.mid(1, s.size() - 2).trimmed();
    }
    bool percent = false;
    if (s.endsWith(QLatin1Char('%'))) {
        percent = true;
        s.chop(1);
    }
    QString digits;
    for (QChar ch : std::as_const(s)) {
        if (ch == QLatin1Char(',') || ch.isSpace() || ch == QLatin1Char('$') || ch == QChar(0x20AC) || ch == QChar(0x00A3) || ch == QChar(0x00A5)) continue;
        digits += ch;
    }
    bool ok = false;
    double v = digits.toDouble(&ok);
    if (!ok || !std::isfinite(v)) return std::nullopt;
    if (negative) v = -v;
    return percent ? v / 100.0 : v;
}

std::optional<QDate> dateOfText(const QString &text)
{
    const QString s = text.trimmed();
    if (s.isEmpty()) return std::nullopt;
    static const char *const formats[] = {"yyyy-MM-dd", "M/d/yyyy", "M/d/yy", "MMM d, yyyy", "MMMM d, yyyy", "d MMM yyyy", "d MMMM yyyy", "MMM d yyyy", "MMMM d yyyy"};
    const QLocale english(QLocale::English);
    for (const char *f : formats) {
        QDate d = english.toDate(s, QString::fromLatin1(f));
        if (d.isValid()) return d;
    }
    const QDate d = QLocale().toDate(s, QLocale::ShortFormat);
    return d.isValid() ? std::optional<QDate>(d) : std::nullopt;
}

} // namespace

std::optional<QVector<double>> tableCellValues(WriteDoc &doc, int position, const QString &name, qint64 *scanned, QTextDocument *story)
{
    const TableStoryScope inStory(doc, story ? story : tableStory(doc));
    const auto v = viewAt(doc, position);
    if (!v) return std::nullopt;
    const flow::TableLayout &t = *v->layout;
    const int li = t.cellOfPosition(position);
    if (li < 0) return std::nullopt;
    const flow::TableLayout::Cell here = t.cell(li);
    const QTextDocument *d = tableStory(doc);
    auto indexIn = [&](int r, int i) -> int {
        if (r < 0 || r >= t.rowCount() || i < 0) return -1;
        const flow::TableLayout::Row &row = t.row(r);
        return i < row.cells ? row.cell0 + i : -1;
    };
    auto atColumn = [&](int r, int col) -> int {
        if (r < 0 || r >= t.rowCount()) return -1;
        const flow::TableLayout::Row &row = t.row(r);
        for (int i = row.cell0; i < row.cell0 + row.cells; ++i)
            if (t.cell(i).col <= col && col < t.cell(i).col + t.cell(i).span) return i;
        return -1;
    };
    QVector<double> out;
    // The numbers of a run of cells going one way, up to the first cell that is empty or has words that are not a number (the specification, ECMA-376 17.16.3.5).
    auto walk = [&](const QVector<int> &cells) {
        for (int i : cells) {
            if (i == li) continue;
            const QString text = t.cell(i).covered ? QString() : textOfCell(d, t.cell(i)).trimmed();
            if (text.isEmpty()) break;
            if (const std::optional<double> n = numberOfText(text)) out.push_back(*n);
            else break;
        }
    };
    const QString n = name.trimmed().toUpper();
    const int rowOfHere = here.row, indexOfHere = li - t.row(here.row).cell0;
    QVector<int> run;
    if (n == QLatin1String("ABOVE")) {
        for (int r = rowOfHere - 1; r >= 0; --r) run.push_back(atColumn(r, here.col));
    } else if (n == QLatin1String("BELOW")) {
        for (int r = rowOfHere + here.rows; r < t.rowCount(); ++r) run.push_back(atColumn(r, here.col));
    } else if (n == QLatin1String("LEFT")) {
        for (int i = indexOfHere - 1; i >= 0; --i) run.push_back(indexIn(rowOfHere, i));
    } else if (n == QLatin1String("RIGHT")) {
        for (int i = indexOfHere + 1; i < t.row(rowOfHere).cells; ++i) run.push_back(indexIn(rowOfHere, i));
    } else {
        // A1, or A1:B3: a column's letters and a row's number.
        static const QRegularExpression ref(QStringLiteral("^([A-Z]{1,3})([0-9]{1,5})(?::([A-Z]{1,3})([0-9]{1,5}))?$"));
        const QRegularExpressionMatch m = ref.match(n);
        if (!m.hasMatch()) return std::nullopt;
        auto column = [](const QString &letters) {
            int c = 0;
            for (QChar ch : letters) c = c * 26 + (ch.unicode() - 'A' + 1);
            return c - 1;
        };
        const int c0 = column(m.captured(1)), r0 = m.captured(2).toInt() - 1;
        const bool range = !m.captured(3).isEmpty();
        const int c1 = range ? column(m.captured(3)) : c0, r1 = range ? m.captured(4).toInt() - 1 : r0;
        if (r0 < 0 || r1 < 0) return std::nullopt;
        // (a range is cut to the cells the table has, so a range of a million cells costs what the table holds)
        const int rowsHeld = t.rowCount(), columnsHeld = columnCountOf(t);
        const int rFrom = std::min(r0, r1), rTo = std::min(std::max(r0, r1), rowsHeld - 1);
        const int cFrom = std::min(c0, c1), cTo = std::min(std::max(c0, c1), columnsHeld - 1);
        if (!range && (rFrom > rTo || cFrom > cTo)) return std::nullopt;
        for (int r = rFrom; r <= rTo; ++r)
            for (int c = cFrom; c <= cTo; ++c) {
                ++g_rangeCellsScanned;
                if (scanned) ++*scanned;
                const int i = indexIn(r, c);
                if (i < 0 || i == li) {
                    if (!range) return std::nullopt;
                    continue;
                }
                const QString text = t.cell(i).covered ? QString() : textOfCell(d, t.cell(i)).trimmed();
                if (const std::optional<double> num = numberOfText(text)) out.push_back(*num);
                else if (!range) {
                    if (!text.isEmpty()) return std::nullopt;
                    out.push_back(0);
                }
            }
        return out;
    }
    run.removeAll(-1);
    walk(run);
    return out;
}

bool canConvertTextToTable(WriteDoc &doc, const QTextCursor &c)
{
    if (notInHeaderFooter(doc, c)) return false;
    const QTextDocument *d = tableStory(doc);
    if (c.document() != d || inEndnoteWords(c)) return false;
    int a = c.selectionStart(), b = c.selectionEnd();
    if (b > a && d->findBlock(b).position() == b) --b;
    for (QTextBlock blk = d->findBlock(a); blk.isValid() && blk.position() <= b; blk = blk.next())
        if (cellKeyOf(blk)) return false;
    return true;
}

bool convertTextToTable(WriteDoc &doc, QTextCursor &c, TextSeparator separator, QChar other, int columns)
{
    if (notInHeaderFooter(doc, c)) return false;
    TableCommand command(doc);
    QTextDocument *d = tableStory(doc);
    if (!canConvertTextToTable(doc, c)) return refuse(doc, tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "Text that is in a table can't be made into a table.")));
    int a = c.selectionStart(), b = c.selectionEnd();
    if (b > a && d->findBlock(b).position() == b) --b;
    const QTextBlock firstBlock = d->findBlock(a);
    // What the table would be is worked out before any words are taken: a table made from text has at most 500 rows and 63 columns (what a table made by the program holds).
    const QString tooBig = tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "A table made from text can have at most 500 rows and 63 columns."));
    constexpr int kMostRows = 500, kMostColumns = 63;
    if (columns > kMostColumns && separator == TextSeparator::Paragraphs) return refuse(doc, tooBig);
    const QChar sep = separator == TextSeparator::Tabs ? QChar('\t') : separator == TextSeparator::Commas ? QChar(',') : other;
    if (separator != TextSeparator::Paragraphs && sep.isNull()) return refuse(doc, tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "Type the character that separates the cells.")));
    int wide = std::max(1, columns);
    QVector<QTextBlock> blocks;
    const int mostBlocks = separator == TextSeparator::Paragraphs ? kMostRows * wide : kMostRows;
    for (QTextBlock blk = firstBlock; blk.isValid() && blk.position() <= b; blk = blk.next()) {
        blocks.push_back(blk);
        if (blocks.size() > mostBlocks) return refuse(doc, tooBig);
        if (separator != TextSeparator::Paragraphs) {
            wide = std::max(wide, int(blk.text().count(sep)) + 1);
            if (wide > kMostColumns) return refuse(doc, tooBig);
        }
    }
    // The cells' words, as fragments that keep their formatting: a row for each paragraph, cut at the separator (or, for paragraphs, each paragraph a cell).
    QVector<QVector<QTextDocumentFragment>> rows;
    auto fragmentOf = [&](int from, int to) {
        if (to <= from) return QTextDocumentFragment();
        ++g_fragmentsMade;
        QTextCursor t(d);
        t.setPosition(from);
        t.setPosition(to, QTextCursor::KeepAnchor);
        return t.selection();
    };
    if (separator == TextSeparator::Paragraphs) {
        QVector<QTextDocumentFragment> row;
        for (const QTextBlock &blk : std::as_const(blocks)) {
            row.push_back(fragmentOf(blk.position(), blk.position() + blk.length() - 1));
            if (row.size() == wide) {
                rows.push_back(row);
                row.clear();
            }
        }
        if (!row.isEmpty()) {
            while (row.size() < wide) row.push_back(QTextDocumentFragment());
            rows.push_back(row);
        }
    } else {
        for (const QTextBlock &blk : std::as_const(blocks)) {
            QVector<QTextDocumentFragment> row;
            const QString text = blk.text();
            int from = 0;
            for (int i = 0; i <= text.size(); ++i)
                if (i == text.size() || text[i] == sep) {
                    row.push_back(fragmentOf(blk.position() + from, blk.position() + i));
                    from = i + 1;
                }
            rows.push_back(row);
        }
    }
    NewTable table;
    table.rows = int(rows.size());
    table.columns = wide;
    if (table.rows < 1) return false;
    const int firstPos = firstBlock.position();
    c.beginEditBlock();
    QTextCursor at(d);
    at.setPosition(firstPos);
    if (!insertTable(doc, at, table)) {
        c.endEditBlock();
        return false;
    }
    QVector<int> places;
    for (QTextBlock blk = d->findBlock(firstPos); blk.isValid() && places.size() < table.rows * table.columns; blk = blk.next()) places.push_back(blk.position());
    // The words go in from the last cell to the first (the places before are not moved by it); a cell keeps its key whatever the words' paragraph said.
    for (int i = int(places.size()) - 1; i >= 0; --i) {
        const int r = i / wide, col = i % wide;
        const int key = cellKeyOf(d->findBlock(places[i]));
        if (col < rows[r].size() && !rows[r][col].isEmpty()) {
            QTextCursor fill(d);
            fill.setPosition(places[i]);
            fill.insertFragment(rows[r][col]);
        }
        const QTextBlock cell = d->findBlock(places[i]);
        if (cellKeyOf(cell) != key) {
            QTextBlockFormat bf = cell.blockFormat();
            bf.setProperty(flow::fp::Cell, key);
            QTextCursor(cell).setBlockFormat(bf);
        }
    }
    // The paragraphs that were the text are taken out.
    QTextBlock last = d->findBlock(firstPos);
    for (int i = 1; i < places.size(); ++i) last = last.next();   // (each cell is one paragraph; the places in `places` have moved with the words put in)
    QTextBlock old = last.next();
    QTextBlock oldLast = old;
    for (int i = 1; i < blocks.size() && oldLast.isValid(); ++i) oldLast = oldLast.next();
    if (old.isValid() && oldLast.isValid()) removeParagraphs(d, old, oldLast);
    keepAParagraphAfter(doc);
    c.setPosition(firstPos);
    c.endEditBlock();
    return true;
}

// ---- pasting spreadsheet cells

namespace {

struct CellPlace {
    int from = 0;
    QString text;
};

// Takes everything out of the cell whose first paragraph is at `from` (its paragraphs, and the tables in it, however deep): it is left with one empty paragraph.
void emptyCell(WriteDoc &doc, int from)
{
    QTextDocument *d = tableStory(doc);
    const int key = cellKeyOf(d->findBlock(from));
    const flow::TableStore &store = doc.flow().tables;
    auto within = [&](int k) {
        for (const flow::CellRecord *r = store.get(k); r; r = store.get(r->parent))
            if (r->key == key) return true;
        return false;
    };
    for (int guard = 0; guard < 4096; ++guard) {
        QTextBlock foreign;
        for (QTextBlock b = d->findBlock(from); b.isValid() && within(cellKeyOf(b)); b = b.next())
            if (cellKeyOf(b) != key) {
                foreign = b;
                break;
            }
        if (!foreign.isValid()) break;
        QTextCursor at(d);
        at.setPosition(foreign.position());
        deleteTable(doc, at);   // (the innermost table there; the cell keeps a paragraph to end with)
    }
    QTextBlock last = d->findBlock(from);
    for (QTextBlock b = last; b.isValid() && cellKeyOf(b) == key; b = b.next()) last = b;
    QTextCursor t(d);
    t.setPosition(from);
    t.setPosition(last.position() + last.length() - 1, QTextCursor::KeepAnchor);
    if (t.hasSelection()) removeSelection(doc, t);
}

// Writes the words of the cells (the later cells first, so that the places of the earlier ones stand): what a cell held is taken out, and it is left with the words.
void putCellWords(WriteDoc &doc, QVector<CellPlace> places)
{
    std::sort(places.begin(), places.end(), [](const CellPlace &a, const CellPlace &b) { return a.from > b.from; });
    QTextDocument *d = tableStory(doc);
    for (const CellPlace &p : std::as_const(places)) {
        emptyCell(doc, p.from);
        QTextCursor t(d);
        t.setPosition(p.from);
        QString text = p.text;
        text.replace(QLatin1Char('\n'), QLatin1Char(' ')).replace(QLatin1Char('\r'), QLatin1Char(' '));
        if (!text.isEmpty()) insertText(doc, t, text);
    }
}

// The cells' words in the table at `position`, the first at row `r0` and grid column `c0`: by grid column, so a cell that spans columns takes the first of the words over it. True when some
// words were left out: past the table's edge, or over a cell that has an earlier one's place.
bool fillCells(WriteDoc &doc, int position, int r0, int c0, const office::wml::ClipTable &cells, int *end)
{
    const auto v = viewAt(doc, position);
    if (!v) return true;
    const flow::TableLayout &t = *v->layout;
    QVector<CellPlace> places;
    int lastRow = -1, lastCol = -1;
    bool cut = r0 + cells.rows.size() > t.rowCount();
    for (int rr = 0; rr < cells.rows.size() && r0 + rr < t.rowCount(); ++rr) {
        const flow::TableLayout::Row &row = t.row(r0 + rr);
        const int wide = int(cells.rows[rr].size());
        int delivered = 0;
        for (int i = row.cell0; i < row.cell0 + row.cells; ++i) {
            const flow::TableLayout::Cell &cell = t.cell(i);
            if (cell.covered) continue;
            const int first = std::max(cell.col, c0) - c0;   // the first of the words over the cell's columns
            if (cell.col + cell.span <= c0 || first >= wide) continue;
            places.push_back({cell.from, cells.rows[rr][first]});
            ++delivered;
            if (r0 + rr > lastRow || (r0 + rr == lastRow && cell.col > lastCol)) lastRow = r0 + rr, lastCol = cell.col;
        }
        if (delivered < wide) cut = true;
    }
    putCellWords(doc, places);
    // (The end of the last cell written: where the cursor goes.)
    if (end && lastRow >= 0)
        if (const auto after = viewAt(doc, position)) {
            const flow::TableLayout::Row &row = after->layout->row(lastRow);
            for (int i = row.cell0; i < row.cell0 + row.cells; ++i)
                if (after->layout->cell(i).col == lastCol) *end = after->layout->cell(i).to - 1;
        }
    return cut;
}

} // namespace

bool canPasteCells(WriteDoc &doc, const QTextCursor &c, TablePaste how)
{
    if (notInHeaderFooter(doc, c)) return false;
    QTextDocument *d = tableStory(doc);
    if (c.document() != d) return false;
    const bool in = cellKeyOf(d->findBlock(c.selectionStart())) != 0;
    if (how == TablePaste::NewTable) return !in && !inEndnoteWords(c);
    return in && !inEndnoteWords(c);
}

bool pasteCells(WriteDoc &doc, QTextCursor &c, const office::wml::ClipTable &cells, TablePaste how)
{
    if (notInHeaderFooter(doc, c)) return false;
    if (lockedByControl(c)) return false;   // (a content control keeps what is in it)
    TableCommand command(doc);
    if (cells.rows.isEmpty() || cells.rows[0].isEmpty() || !canPasteCells(doc, c, how)) return false;
    if (how == TablePaste::Merge || how == TablePaste::Overwrite)
        if (const auto at = viewAt(doc, c.selectionStart()); at && takesTrackedRow(doc, *at)) return false;
    const int rows = int(cells.rows.size()), cols = int(cells.rows[0].size());
    if (rows > office::wml::kMostClipRows || cols > office::wml::kMostClipColumns) return refuse(doc, tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "A table pasted from cells can have at most 500 rows and 63 columns.")));
    // Every limit is looked at before anything is changed: what does not fit leaves the document as it was.
    if (how == TablePaste::Nest && !roomToNest(doc, c.selectionStart(), cols)) return false;
    if (how == TablePaste::Merge || how == TablePaste::NewRows) {
        const auto v = viewAt(doc, c.selectionStart());
        if (!v) return false;
        const flow::TableLayout &t = *v->layout;
        const int now = columnCountOf(t), wider = how == TablePaste::Merge ? std::max(now, cols) : now;   // (the grid the table has when the new rows are in)
        if (pastTheLimits(doc, t.rowCount() + rows, wider, t.cellCount() + qint64(wider - now) * t.rowCount() + qint64(rows) * wider)) return false;
    }
    QTextDocument *d = tableStory(doc);
    bool cut = false;
    c.beginEditBlock();
    if (how == TablePaste::NewTable || how == TablePaste::Nest) {
        // (A table made here fits: the limits were looked at, and the place is one a table can be made at, so the selection a new table takes the place of goes only when it will be made.)
        if (how == TablePaste::NewTable && c.hasSelection()) removeSelection(doc, c);
        NewTable made;
        made.rows = rows;
        made.columns = cols;
        made.nested = how == TablePaste::Nest;
        QTextCursor at(d);
        at.setPosition(c.selectionStart());
        if (!insertTable(doc, at, made)) {
            c.endEditBlock();
            return false;
        }
        int end = at.position();
        cut = fillCells(doc, at.position(), 0, 0, cells, &end);
        c.setPosition(end);
    } else {
        c.setPosition(c.selectionStart());
        int end = c.position();
        if (how == TablePaste::Overwrite) {
            const auto v = viewAt(doc, c.position());
            const Area area = areaOf(*v, c);
            cut = fillCells(doc, c.position(), area.r0, area.c0, cells, &end);
        } else {
            // New rows below the cursor's row; Merge first adds the columns the cells need on the right.
            if (how == TablePaste::Merge) {
                for (int guard = 0; guard < office::wml::kMostClipColumns; ++guard) {
                    const auto v = viewAt(doc, c.position());
                    const flow::TableLayout &t = *v->layout;
                    if (columnCountOf(t) >= cols) break;
                    const flow::TableLayout::Row &row = t.row(0);
                    QTextCursor last(d);
                    last.setPosition(t.cell(row.cell0 + row.cells - 1).from);
                    const int before = columnCountOf(t);
                    insertTableColumn(doc, last, true);
                    const auto again = viewAt(doc, c.position());
                    if (columnCountOf(*again->layout) <= before) break;
                }
            }
            auto v = viewAt(doc, c.position());
            const Area area = areaOf(*v, c);
            for (int n = 0; n < rows; ++n) addRow(doc, *v, area.r1, true);
            restyleTable(doc, c);
            cut = fillCells(doc, c.position(), area.r1 + 1, 0, cells, &end);
        }
        c.setPosition(end);
    }
    QString said;
    if (cells.truncated) said = tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "Some of the pasted cells were left out: a pasted table has at most 500 rows, 63 columns, and 4,000 characters in a cell."));
    if (cut) said += (said.isEmpty() ? QString() : QStringLiteral(" ")) + tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "Some of the pasted cells did not fit in the table and were left out."));
    if (!said.isEmpty()) doc.tableNotice = said;
    c.endEditBlock();
    return true;
}

bool convertTableToText(WriteDoc &doc, QTextCursor &c, TextSeparator separator, QChar other)
{
    if (notInHeaderFooter(doc, c)) return false;
    if (lockedByControl(c)) return false;   // (a content control keeps what is in it)
    TableCommand command(doc);
    const auto v = viewAt(doc, c.selectionStart());
    if (!v) return false;
    if (takesTrackedRow(doc, *v)) return false;
    QTextDocument *d = tableStory(doc);
    const flow::TableLayout &t = *v->layout;
    for (int i = 0; i < t.cellCount(); ++i)
        for (QTextBlock b = d->findBlock(t.cell(i).from); b.isValid() && b.position() < t.cell(i).to; b = b.next())
            if (cellKeyOf(b) != t.cell(i).rec->key) return refuse(doc, tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "A table that has a table in a cell has to be made into text from the inside out.")));
    const QChar sep = separator == TextSeparator::Tabs ? QChar('\t') : separator == TextSeparator::Commas ? QChar(',') : other;
    if (separator != TextSeparator::Paragraphs && sep.isNull()) return refuse(doc, tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "Type the character that separates the cells.")));
    const int at = v->index.refs()[size_t(v->first)].pos, end = v->index.refs()[size_t(v->last - 1)].end;
    const int newKey = parentOf(*v);
    QVector<int> joints;    // where a cell's last paragraph ends and the next cell's begins, in the same row
    if (separator != TextSeparator::Paragraphs)
        for (int i = 0; i + 1 < t.cellCount(); ++i)
            if (t.cell(i).row == t.cell(i + 1).row) joints.push_back(t.cell(i).to - 1);
    retireRange(doc, at, end);
    c.beginEditBlock();
    giveCellKey(d->findBlock(at), d->findBlock(end - 1), newKey);
    for (int i = int(joints.size()) - 1; i >= 0; --i) {
        QTextCursor j(d);
        j.setPosition(joints[i]);
        j.insertText(QString(sep));
        j.deleteChar();
    }
    c.setPosition(std::clamp(at, 0, std::max(0, d->characterCount() - 1)));
    c.endEditBlock();
    return true;
}

bool canSplitTable(WriteDoc &doc, const QTextCursor &c)
{
    if (notInHeaderFooter(doc, c)) return false;
    const auto v = viewAt(doc, c.selectionStart());
    if (!v) return false;
    const flow::TableLayout &t = *v->layout;
    const int li = t.cellOfPosition(c.selectionStart());
    if (li < 0) return false;
    const int r = t.cell(li).row;
    if (r <= 0) return false;
    for (int i = 0; i < t.cellCount(); ++i)
        if (t.cell(i).row < r && t.cell(i).row + t.cell(i).rows > r) return false;
    return true;
}

bool splitTable(WriteDoc &doc, QTextCursor &c)
{
    if (notInHeaderFooter(doc, c)) return false;
    if (lockedByControl(c)) return false;   // (a content control keeps what is in it)
    TableCommand command(doc);
    const auto v = viewAt(doc, c.selectionStart());
    if (!v) return false;
    const flow::TableLayout &t = *v->layout;
    const int li = t.cellOfPosition(c.selectionStart());
    if (li < 0) return false;
    const int r = t.cell(li).row;
    if (r <= 0) return refuse(doc, tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "A table can't be split above its first row.")));
    for (int i = 0; i < t.cellCount(); ++i)
        if (t.cell(i).row < r && t.cell(i).row + t.cell(i).rows > r) return refuse(doc, tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "A cell that is joined down goes across that row, so the table can't be split there.")));
    QTextDocument *d = tableStory(doc);
    XTable x = modelOf(*v);
    XTable up = x, down = x;
    up.rows = x.rows.mid(0, r);
    down.rows = x.rows.mid(r);
    if (x.part) {
        auto top = std::make_shared<TablePart>(*x.part);
        top->after.clear();
        up.part = top;
        auto bottom = std::make_shared<TablePart>(*x.part);
        bottom->before.clear();
        down.part = bottom;
    }
    const int cut = t.row(r).from;
    const int parent = parentOf(*v);
    const int from = v->index.refs()[size_t(v->first)].pos, to = v->index.refs()[size_t(v->last - 1)].end;
    c.beginEditBlock();
    const QVector<QVector<int>> upKeys = remake(doc, up), downKeys = remake(doc, down);
    QHash<int, int> map;
    for (int ri = 0; ri < up.rows.size(); ++ri)
        for (int i = 0; i < up.rows[ri].cells.size(); ++i)
            if (up.rows[ri].cells[i].key) map.insert(up.rows[ri].cells[i].key, upKeys[ri][i]);
    for (int ri = 0; ri < down.rows.size(); ++ri)
        for (int i = 0; i < down.rows[ri].cells.size(); ++i)
            if (down.rows[ri].cells[i].key) map.insert(down.rows[ri].cells[i].key, downKeys[ri][i]);
    giveKeys(doc, from, to, map);
    // The paragraph between the two tables, in the cell the table is in when it is in one.
    const QString style = doc.defaultParagraphStyle();
    QTextBlockFormat bf = doc.styleBlockFormat(style);
    if (parent) bf.setProperty(flow::fp::Cell, parent);
    insertBefore(d, d->findBlock(cut), bf, doc.styleCharFormat(style));
    c.setPosition(cut + 1);
    c.endEditBlock();
    return true;
}

bool sortTableRows(WriteDoc &doc, QTextCursor &c, const QVector<TableSortKey> &keys, bool header)
{
    if (notInThisStory(doc, c)) return false;
    const CursorStoryScope inStory(doc, c);
    if (lockedByControl(c)) return false;   // (a content control keeps what is in it)
    TableCommand command(doc);
    if (keys.isEmpty()) return false;
    const auto v = viewAt(doc, c.selectionStart());
    if (!v) return false;
    if (takesTrackedRow(doc, *v)) return false;
    const flow::TableLayout &t = *v->layout;
    QTextDocument *d = tableStory(doc);
    const Area area = areaOf(*v, c);
    int r0 = 0, r1 = t.rowCount() - 1;
    if (area.r1 > area.r0) {
        r0 = area.r0;
        r1 = area.r1;
    }
    if (header && r0 == 0) r0 = 1;
    if (r1 - r0 < 1) return false;
    // Rows that are alike (the same cells in the same columns) swap their words; a cell that is joined down, or a table in a cell, is in the way.
    QVector<std::pair<int, int>> shape;
    for (int r = r0; r <= r1; ++r) {
        const flow::TableLayout::Row &row = t.row(r);
        QVector<std::pair<int, int>> mine;
        for (int i = row.cell0; i < row.cell0 + row.cells; ++i) {
            const flow::TableLayout::Cell &cell = t.cell(i);
            if (cell.covered || cell.rows > 1) return refuse(doc, tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "Rows that have cells joined down can't be sorted.")));
            mine.push_back({cell.col, cell.span});
            for (QTextBlock b = d->findBlock(cell.from); b.isValid() && b.position() < cell.to; b = b.next())
                if (cellKeyOf(b) != cell.rec->key) return refuse(doc, tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "Rows that have a table in a cell can't be sorted.")));
        }
        if (r == r0) shape = mine;
        else if (mine != shape) return refuse(doc, tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "Rows whose cells are not in the same columns can't be sorted.")));
    }
    const int rows = r1 - r0 + 1, per = int(shape.size());
    struct Content {
        QTextDocumentFragment words;
        QVector<QTextBlockFormat> formats;
        QString text;
    };
    QVector<QVector<Content>> was(rows);
    for (int r = 0; r < rows; ++r) {
        const flow::TableLayout::Row &row = t.row(r0 + r);
        for (int i = 0; i < row.cells; ++i) {
            const flow::TableLayout::Cell &cell = t.cell(row.cell0 + i);
            Content content;
            QTextCursor all(d);
            all.setPosition(cell.from);
            all.setPosition(std::max(cell.from, cell.to - 1), QTextCursor::KeepAnchor);
            content.words = all.selection();
            for (QTextBlock b = d->findBlock(cell.from); b.isValid() && b.position() < cell.to; b = b.next()) content.formats.push_back(b.blockFormat());
            content.text = textOfCell(d, cell);
            was[r].push_back(content);
        }
    }
    auto columnIndex = [&](int column) {
        for (int i = 0; i < per; ++i)
            if (shape[i].first <= column && column < shape[i].first + shape[i].second) return i;
        return -1;
    };
    // (the value of each key of each row, worked out once)
    struct Value {
        double number = 0;
        qint64 day = 0;
        bool has = false;
        QString text;
    };
    QVector<QVector<Value>> values(rows);
    for (int r = 0; r < rows; ++r)
        for (const TableSortKey &k : keys) {
            Value val;
            const int i = columnIndex(k.column);
            if (i >= 0) {
                val.text = was[r][i].text;
                if (k.kind == TableSortKey::Kind::Number) {
                    if (const std::optional<double> n = numberOfText(val.text)) val.number = *n, val.has = true;
                } else if (k.kind == TableSortKey::Kind::Date) {
                    if (const std::optional<QDate> day = dateOfText(val.text)) val.day = day->toJulianDay(), val.has = true;
                }
            }
            values[r].push_back(val);
        }
    QVector<int> order(rows);
    for (int i = 0; i < rows; ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](int x, int y) {
        for (int k = 0; k < keys.size(); ++k) {
            const Value &a = values[x][k], &b = values[y][k];
            int cmp = 0;
            if (keys[k].kind == TableSortKey::Kind::Text) cmp = QString::compare(a.text, b.text, Qt::CaseInsensitive);
            else if (a.has != b.has) cmp = a.has ? 1 : -1;
            else if (keys[k].kind == TableSortKey::Kind::Number) cmp = a.number < b.number ? -1 : a.number > b.number ? 1 : 0;
            else cmp = a.day < b.day ? -1 : a.day > b.day ? 1 : 0;
            if (cmp != 0) return keys[k].ascending ? cmp < 0 : cmp > 0;
        }
        return false;
    });
    bool changes = false;
    for (int i = 0; i < rows; ++i) changes = changes || order[i] != i;
    if (!changes) return true;
    // The words of each cell are put in the cell of the row they now belong to, from the last cell to the first.
    c.beginEditBlock();
    for (int r = rows - 1; r >= 0; --r) {
        const flow::TableLayout::Row &row = t.row(r0 + r);
        for (int i = row.cells - 1; i >= 0; --i) {
            const flow::TableLayout::Cell &cell = t.cell(row.cell0 + i);
            const Content &src = was[order[r]][i];
            QTextCursor fill(d);
            fill.setPosition(cell.from);
            fill.setPosition(std::max(cell.from, cell.to - 1), QTextCursor::KeepAnchor);
            if (src.words.isEmpty()) fill.removeSelectedText();
            else fill.insertFragment(src.words);
            const int stop = fill.position();
            int k = 0;
            for (QTextBlock b = d->findBlock(cell.from); b.isValid() && b.position() <= stop && k < src.formats.size(); b = b.next(), ++k) {
                QTextBlockFormat bf = src.formats[k];
                bf.setProperty(flow::fp::Cell, cell.rec->key);
                QTextCursor(b).setBlockFormat(bf);
            }
        }
    }
    c.setPosition(t.cell(t.row(r0).cell0).from);
    c.endEditBlock();
    return true;
}

// ---- tracked changes of tables

namespace {

struct Record {
    QByteArray name, xml;   // the record's element, as written
};

std::atomic<qint64> g_recordParses{0};
// A table whose start is longer than this (bytes) does not take its rows' and cells' records of changes into its own.
constexpr qsizetype kLongestTableStart = 16384;

// Whether the bytes name an element (`name`, as the last part of a tag: "<w:ins " and "<w:ins/>" but not "<w:insideH ").
bool namesElement(const QByteArray &x, const char *name)
{
    const qsizetype len = qstrlen(name);
    for (qsizetype at = x.indexOf(name); at >= 0; at = x.indexOf(name, at + len)) {
        const char before = at > 0 ? x.at(at - 1) : '\0', after = at + len < x.size() ? x.at(at + len) : '\0';
        if ((before == '<' || before == ':') && (after == ' ' || after == '/' || after == '>' || after == '\t' || after == '\r' || after == '\n')) return true;
    }
    return false;
}

// The records of tracked changes among the properties of the start of a table, a row, or a cell (kept as written), and for a table the change of its grid. What is parsed is remembered: the
// starts of a table's parts are the same bytes each time the story is looked through.
QVector<Record> recordsOf(const QByteArray &open, int kind)
{
    // (Most starts say nothing of changes: a look for the elements that do, and not for letters that other names have, as the borders' insideH.)
    if (!open.contains("Change") && !namesElement(open, "ins") && !namesElement(open, "del") && !namesElement(open, "cellIns") && !namesElement(open, "cellDel") && !namesElement(open, "cellMerge")) return {};
    static QMutex lock;
    static QHash<QByteArray, QVector<Record>> parsed;
    static qint64 parsedBytes = 0;   // (what the memory holds: a table of the most cells fits, and a pass over it does not push out what it read first)
    const QByteArray key = QByteArray(1, char('0' + kind)) + open;
    {
        const QMutexLocker locker(&lock);
        const auto it = parsed.constFind(key);
        if (it != parsed.constEnd()) return it.value();
    }
    QVector<Record> out;
    ++g_recordParses;
    XmlTree t;
    int el = -1;
    const char *closing = kind == kTbl ? "</w:tbl>" : kind == kRow ? "</w:tr>" : "</w:tc>";
    const bool readable = parseKept(&t, open, closing, &el);
    const char *prName = kind == kTbl ? "tblPr" : kind == kRow ? "trPr" : "tcPr";
    for (int c = readable ? t.firstChild(el) : -1; c >= 0; c = t.next(c)) {
        const bool pr = t.is(c, prName), grid = kind == kTbl && t.is(c, "tblGrid"), ex = kind == kRow && t.is(c, "tblPrEx");
        if (!pr && !grid && !ex) continue;
        for (int k = t.firstChild(c); k >= 0; k = t.next(k)) {
            const QByteArray name = t.localName(k);
            const bool wanted = kind == kRow ? (name == "ins" || name == "del" || name == "trPrChange" || name == "tblPrExChange")
                              : kind == kCell ? (name == "cellIns" || name == "cellDel" || name == "cellMerge" || name == "tcPrChange")
                                              : (name == "tblPrChange" || name == "tblGridChange");
            if (wanted) out.push_back({name, t.raw(k)});
        }
    }
    const QMutexLocker locker(&lock);
    parsedBytes += key.size() + 64;
    for (const Record &r : out) parsedBytes += r.name.size() + r.xml.size() + 64;
    if (parsedBytes > 160 * 1024 * 1024) {
        parsed.clear();
        parsedBytes = 0;
    }
    parsed.insert(key, out);
    return out;
}

// Whether the cell of `key` is `cell` or in it (a cell of a table in `cell`, at any depth).
bool inCellOf(const flow::TableStore &store, int key, int cell)
{
    for (int depth = 0; key && depth < 64; ++depth) {
        if (key == cell) return true;
        const flow::CellRecord *r = store.get(key);
        key = r ? r->parent : 0;
    }
    return false;
}

const flow::CellRecord *ancestorAtDepth(const flow::TableStore &store, const flow::CellRecord *r, int depth, int *own)
{
    int d = 0;
    for (const flow::CellRecord *p = r; p && d < 64; p = store.get(p->parent), ++d) {
        if (p->parent == 0) {
            *own = d;
            break;
        }
    }
    // (r's depth is `*own`; climb to `depth` if it is deeper)
    int have = *own;
    while (r && have > depth) {
        r = store.get(r->parent);
        --have;
    }
    return have == depth ? r : nullptr;
}

TableChange makeChange(TableChange::Kind kind, const QByteArray &xml, int from, int to, int block)
{
    TableChange c;
    c.kind = kind;
    c.record = xml;
    c.from = from;
    c.to = to;
    c.block = block;
    return c;
}

} // namespace

namespace {

// Whether the start of a row says it is inserted or deleted (`name`), by the reviewer or by anyone.
bool openSays(WriteDoc &doc, const QByteArray &open, const char *name, bool byReviewer)
{
    for (const Record &r : recordsOf(open, kRow))
        if (r.name == name && (!byReviewer || revisionAuthorOf(r.xml) == doc.reviewer())) return true;
    return false;
}

// Whether the row is one the reviewer inserted while changes were tracked, or one that says it is deleted.
bool rowSays(WriteDoc &doc, const flow::TableLayout::Row &row, const char *name, bool byReviewer)
{
    const RowPart *rp = static_cast<const RowPart *>(row.data->app.get());
    return rp && openSays(doc, rp->open, name, byReviewer);
}

bool cellSays(WriteDoc &doc, const flow::TableLayout::Cell &cell, const char *name, bool byReviewer)
{
    const CellPart *cp = static_cast<const CellPart *>(cell.rec->cell.app.get());
    if (cp)
        for (const Record &r : recordsOf(cp->open, kCell))
            if (r.name == name && (!byReviewer || revisionAuthorOf(r.xml) == doc.reviewer())) return true;
    return false;
}

bool cellHasRecords(const flow::TableLayout::Cell &cell)
{
    const CellPart *cp = static_cast<const CellPart *>(cell.rec->cell.app.get());
    return cp && !recordsOf(cp->open, kCell).isEmpty();
}

bool cellHasMarks(const flow::TableLayout::Cell &cell)
{
    const CellPart *cp = static_cast<const CellPart *>(cell.rec->cell.app.get());
    if (!cp) return false;
    for (const Record &r : recordsOf(cp->open, kCell))
        if (r.name != "tcPrChange") return true;
    return false;
}

QByteArray cellMark(WriteDoc &doc, const char *name, const QByteArray &attributes)
{
    QByteArray mark = revisionStartTag(doc, QString::fromLatin1(name));
    mark.chop(1);
    return mark + attributes + "/>";
}

bool markCellsDeleted(WriteDoc &doc, QTextCursor &c, const QVector<int> &cells)
{
    const QSet<int> mine(cells.cbegin(), cells.cend());
    return editTable(doc, c, [&](XTable &x, const View &, const Area &) {
        bool any = false;
        for (XRow &row : x.rows)
            for (XCell &cell : row.cells) {
                if (!mine.contains(cell.li)) continue;
                bool already = false;
                for (const Record &r : recordsOf(cell.open, kCell)) already = already || r.name == "cellDel";
                if (already) continue;
                QByteArray mark = revisionStartTag(doc, QStringLiteral("cellDel"));   // (each cell has an id of its own)
                mark.chop(1);
                cell.open = patchPr(cell.open, kCell, {{"cellDel", mark + "/>"}});
                any = true;
            }
        return any;
    });
}

QByteArray markRowInserted(WriteDoc &doc, const QByteArray &open)
{
    QByteArray mark = revisionStartTag(doc, QStringLiteral("ins"));
    mark.chop(1);
    return patchPr(open, kRow, {{"ins", mark + "/>"}});
}

bool rowsInVerticalMerge(const View &v, int r0, int r1)
{
    const flow::TableLayout &t = *v.layout;
    for (int r = std::max(r0, 0); r <= r1 && r < t.rowCount(); ++r)
        for (int i = t.row(r).cell0; i < t.row(r).cell0 + t.row(r).cells; ++i) {
            const flow::TableLayout::Cell &cell = t.cell(i);
            if (cell.covered || cell.rows > 1 || cell.rec->cell.vmerge != flow::CellData::VMerge::None) return true;
        }
    return false;
}

// The numbers of the paragraphs of the cells of the table's rows `rows`, those of tables nested in them included (a number holds when the text is marked, a position does not).
QVector<int> paragraphsOfRows(WriteDoc &doc, const View &v, const QVector<int> &rows)
{
    const flow::TableLayout &t = *v.layout;
    const std::vector<flow::BlockRef> &refs = v.index.refs();
    QTextDocument *d = tableStory(doc);
    QVector<int> blocks;
    for (const int r : rows)
        for (int i = t.row(r).cell0; i < t.row(r).cell0 + t.row(r).cells; ++i)
            for (int k = t.cell(i).r0; k < t.cell(i).r1; ++k) blocks.push_back(d->findBlock(refs[size_t(k)].pos).blockNumber());
    return blocks;
}

// Puts the mark `tag` ("ins" or "del") on the end of each of the paragraphs (by number) that does not have the reviewer's mark of that kind.
void markParagraphs(WriteDoc &doc, const QVector<int> &blocks, const char *tag, bool fresh)
{
    QTextDocument *d = tableStory(doc);
    const bool deleting = qstrcmp(tag, "del") == 0;
    for (const int number : blocks) {
        const QTextBlock b = d->findBlockByNumber(number);
        if (!b.isValid() || (!fresh && paragraphMarkInsertedBy(b, doc.reviewer())) || (deleting && markFormat(b).hasProperty(prop::TrackedDeleted))) continue;
        markParagraphMark(doc, b, tag, true);
    }
}

// The tables inside the rows of a table that is marked deleted (every row of each, at any depth), found by a paragraph of each and how deep it is; the first is the table itself.
struct MarkTarget {
    int block, depth;
    QVector<int> rows;   // the rows to put the mark on
};
constexpr int kMostTablesMarked = 200;

// Finds the tables in the rows r0 to r1 of `v`; false when there are more than are marked at once.
bool collectTargets(WriteDoc &doc, const View &v, int r0, int r1, QVector<MarkTarget> &out)
{
    const flow::TableLayout &t = *v.layout;
    const std::vector<flow::BlockRef> &refs = v.index.refs();
    QTextDocument *d = tableStory(doc);
    for (int r = r0; r <= r1; ++r)
        for (int ci = t.row(r).cell0; ci < t.row(r).cell0 + t.row(r).cells; ++ci)
            for (int i = t.cell(ci).r0; i < t.cell(ci).r1; ++i) {
                if (int(v.index.chain(refs[size_t(i)].key).size()) <= v.depth + 1) continue;
                const auto nested = viewAt(doc, refs[size_t(i)].pos, v.depth + 1);
                if (!nested) continue;
                if (out.size() > kMostTablesMarked) return false;   // (out holds the table itself too: 200 tables in the rows are marked, the 201st is refused)
                MarkTarget target{d->findBlock(nested->index.refs()[size_t(nested->first)].pos).blockNumber(), nested->depth, {}};
                for (int n = 0; n < nested->layout->rowCount(); ++n)
                    if (!rowSays(doc, nested->layout->row(n), "del", false) && !rowSays(doc, nested->layout->row(n), "ins", true)) target.rows.push_back(n);
                out.push_back(target);
                if (!collectTargets(doc, *nested, 0, nested->layout->rowCount() - 1, out)) return false;
                i = nested->last - 1;
            }
    return true;
}

bool trackedDeleteRows(WriteDoc &doc, QTextCursor &c, const std::shared_ptr<View> &viewGiven, int r0, int r1)
{
    std::shared_ptr<View> v = viewGiven;
    r1 = std::min(r1, v->layout->rowCount() - 1);
    if (r0 < 0 || r0 > r1) return false;
    QVector<int> own;   // the rows of the person's own insertion: they are taken out for good
    for (int r = r0; r <= r1; ++r)
        if (rowSays(doc, v->layout->row(r), "ins", true)) own.push_back(r);
    if (own.size() == r1 - r0 + 1) return false;
    QTextDocument *d = tableStory(doc);
    {   // (what is found first is looked at with nothing changed: a table that holds too many tables is left as it is)
        QVector<MarkTarget> found{MarkTarget{0, 0, {}}};   // (the table itself counts as the first, as it does below)
        if (!collectTargets(doc, *v, r0, r1, found)) {
            doc.tableNotice = tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "This change was not made: the rows hold too many tables to mark as deleted."));
            return true;
        }
    }
    c.beginEditBlock();
    if (!own.isEmpty()) {
        const int start = v->index.refs()[size_t(v->first)].pos, depth = v->depth;
        const flow::TableLayout &t = *v->layout;
        for (qsizetype k = own.size(); k > 0;) {   // (the runs of them, last first: what comes before a run has not moved)
            int hi = own[--k], lo = hi;
            while (k > 0 && own[k - 1] == lo - 1) lo = own[--k];
            QTextCursor run(d);
            run.setPosition(t.cell(t.row(lo).cell0).to - 1);
            run.setPosition(t.cell(t.row(hi).cell0 + t.row(hi).cells - 1).to - 1, QTextCursor::KeepAnchor);
            const UntrackedEdit plain;
            deleteTableRows(doc, run);
        }
        const std::shared_ptr<View> now = viewAt(doc, start, depth);
        if (!now) {
            c.endEditBlock();
            return true;
        }
        r1 -= int(own.size());
        v = now;
    }
    const flow::TableLayout &t = *v->layout;
    const std::vector<flow::BlockRef> &refs = v->index.refs();
    QVector<MarkTarget> targets;
    {
        MarkTarget top{d->findBlock(refs[size_t(v->first)].pos).blockNumber(), v->depth, {}};
        for (int r = r0; r <= r1; ++r)
            if (!rowSays(doc, t.row(r), "del", false)) top.rows.push_back(r);
        targets.push_back(top);
    }
    collectTargets(doc, *v, r0, r1, targets);
    // The words of every cell of the rows, and of the tables in them, last first (marking a deletion puts pieces in the text, which move the places after them).
    struct Span {
        int from, to;
    };
    QVector<Span> spans;
    for (int r = r0; r <= r1; ++r)
        for (int i = t.row(r).cell0; i < t.row(r).cell0 + t.row(r).cells; ++i)
            for (int k = t.cell(i).r0; k < t.cell(i).r1;) {
                int j = k;
                while (j + 1 < t.cell(i).r1 && refs[size_t(j + 1)].key == refs[size_t(k)].key) ++j;
                if (refs[size_t(j)].end - 1 > refs[size_t(k)].pos) spans.push_back({refs[size_t(k)].pos, refs[size_t(j)].end - 1});
                k = j + 1;
            }
    std::sort(spans.begin(), spans.end(), [](const Span &a, const Span &b) { return a.from > b.from; });
    QVector<int> all;
    for (int r = r0; r <= r1; ++r) all.push_back(r);
    const QVector<int> paragraphs = paragraphsOfRows(doc, *v, all);
    for (const Span &s : std::as_const(spans)) trackRangeDeleted(doc, d, s.from, s.to);
    // The paragraph marks (each paragraph of the rows says its own mark is deleted), then the rows themselves, the tables inside first.
    markParagraphs(doc, paragraphs, "del");   // (the numbers were taken before the words were marked)
    for (qsizetype k = targets.size() - 1; k >= 0; --k) {
        const MarkTarget &target = targets[k];
        if (target.rows.isEmpty()) continue;
        QTextCursor at(d);
        at.setPosition(d->findBlockByNumber(target.block).position());
        editTable(doc, at, [&](XTable &x, const View &, const Area &) {
            for (const int r : target.rows) {
                if (r >= x.rows.size()) continue;
                QByteArray mark = revisionStartTag(doc, QStringLiteral("del"));   // (each row has an id of its own)
                mark.chop(1);
                x.rows[r].open = patchPr(x.rows[r].open, kRow, {{"del", mark + "/>"}});
            }
            return true;
        }, target.depth);
    }
    c.endEditBlock();
    return true;
}

} // namespace

qint64 tableRecordParsesForTest() { return g_recordParses.load(); }

bool coveredByRowChange(const flow::TableStore &store, const QTextBlock &b, bool inserted, const QString &author, int fromLevel)
{
    const int key = cellKeyOf(b);
    int depth = 0;
    for (const flow::CellRecord *rec = key ? store.get(key) : nullptr; rec && depth < 64; rec = rec->parent ? store.get(rec->parent) : nullptr, ++depth) {
        const RowPart *rp = static_cast<const RowPart *>(rec->row ? rec->row->app.get() : nullptr);
        if (rp && depth >= fromLevel)
            for (const Record &r : recordsOf(rp->open, kRow))
                if (r.name == (inserted ? "ins" : "del") && QString(revisionAuthorOf(r.xml)) == author) return true;
    }
    return false;
}

bool inTrackedRow(const QTextBlock &b)
{
    const QVariant stored = b.document()->property(kTableStoreProperty);
    const int key = cellKeyOf(b);
    if (!stored.isValid() || !key) return false;
    const flow::TableStore &store = *reinterpret_cast<const flow::TableStore *>(stored.value<quintptr>());
    int depth = 0;
    for (const flow::CellRecord *rec = store.get(key); rec && depth < 64; rec = rec->parent ? store.get(rec->parent) : nullptr, ++depth) {
        const RowPart *rp = static_cast<const RowPart *>(rec->row ? rec->row->app.get() : nullptr);
        if (rp)
            for (const Record &r : recordsOf(rp->open, kRow))
                if (r.name == "ins" || r.name == "del") return true;
    }
    return false;
}

void tableChangesAt(const flow::TableStore &store, const QTextBlock &b, QVector<TableChange> *out)
{
    const int key0 = cellKeyOf(b);
    if (!key0 || !store.get(key0)) return;
    const QTextBlock prev = b.previous();
    const int pkey = prev.isValid() ? cellKeyOf(prev) : 0;
    const flow::CellRecord *prec = pkey ? store.get(pkey) : nullptr;
    // Where the cell, the row, and the table end: the last paragraph that is in them.
    auto endOf = [&](auto inside) {
        int to = b.position() + b.length() - 1;
        for (QTextBlock n = b.next(); n.isValid(); n = n.next()) {
            const int k = cellKeyOf(n);
            if (!k || !inside(k)) break;
            to = n.position() + n.length() - 1;
        }
        return to;
    };
    const int block = b.blockNumber();
    auto at = [](int depth, TableChange c) {
        c.depth = depth;
        return c;
    };
    int cellsDeep = 0;   // (how many cells hold the paragraph, the cell it is in too)
    for (const flow::CellRecord *q = store.get(key0); q && cellsDeep < 64; q = q->parent ? store.get(q->parent) : nullptr) ++cellsDeep;
    // The cells that this paragraph is in, the inner one first: a paragraph that begins a nested table also begins the cell (and the row, and the table) that holds it, so it begins them all, at every
    // level, as long as it is the first paragraph of the cell at that level.
    QVector<int> levels;
    for (int k = key0, n = 0; k && n < 64; ++n) {
        if (pkey && inCellOf(store, pkey, k)) break;   // (not the first paragraph of this cell)
        levels.push_back(k);
        const flow::CellRecord *q = store.get(k);
        k = q ? q->parent : 0;
    }
    for (qsizetype li = levels.size(); li-- > 0;) {   // (the outer cell first)
        const int key = levels[li];
        const flow::CellRecord *rec = store.get(key);
        if (!rec) continue;
        const CellPart *cp = static_cast<const CellPart *>(rec->cell.app.get());
        const RowPart *rp = static_cast<const RowPart *>(rec->row ? rec->row->app.get() : nullptr);
        const TablePart *tp = static_cast<const TablePart *>(rec->table ? rec->table->app.get() : nullptr);
        // The row and the table begin here when the paragraph before is not in them (at the depth of this cell).
        int own = 0;
        const flow::CellRecord *sibling = nullptr;
        if (prec) {
            int depthOfThis = 0;
            for (const flow::CellRecord *p = rec; p && p->parent && depthOfThis < 64; p = store.get(p->parent)) ++depthOfThis;
            sibling = ancestorAtDepth(store, prec, depthOfThis, &own);
        }
        const int depth = cellsDeep - 1 - int(li);   // (how many cells deep this cell's table is)
        const bool newTable = !sibling || sibling->table != rec->table;
        const bool newRow = newTable || sibling->row != rec->row;
        // What a table's own record of a change of properties covers: its grid's record, and the records of its rows and cells that the same person made (one change, as another program lists it, and
        // as it writes one change of a table as a record on the table, its grid, each row, and each cell). A table that has a long start is not looked into for it, so a table of many cells costs no more.
        int coverState = 0;   // (0: not looked at yet, 1: the table has a record of its own, -1: it has none)
        QString coveredBy;
        auto covered = [&](const QByteArray &xml) {
            if (!coverState) {
                coverState = -1;
                if (tp && tp->open.size() <= kLongestTableStart) {
                    const QVector<Record> own = recordsOf(tp->open, kTbl);
                    if (!own.isEmpty()) {
                        coverState = 1;
                        coveredBy = revisionAuthorOf(own.first().xml);
                    }
                }
            }
            return coverState > 0 && (revisionAuthorOf(xml) == coveredBy || (xml.startsWith("<w:tblGridChange") && !xml.contains(" w:author=")));   // (a grid's record has no author: it is the table's)
        };
        if (newTable && tp) {
            bool first = true;
            for (const Record &r : recordsOf(tp->open, kTbl)) {
                TableChange c = makeChange(TableChange::TableProps, r.xml, b.position(), endOf([&](int k) { for (const flow::CellRecord *q = store.get(k); q; q = store.get(q->parent)) if (q->table == rec->table) return true; return false; }), block);
                c.folded = !first && covered(r.xml);
                first = false;
                out->push_back(at(depth, c));
            }
        }
        if (newRow && rp)
            for (const Record &r : recordsOf(rp->open, kRow)) {
                const TableChange::Kind kind = r.name == "ins" ? TableChange::RowInserted : r.name == "del" ? TableChange::RowDeleted : TableChange::RowProps;
                TableChange c = makeChange(kind, r.xml, b.position(), endOf([&](int k) { for (const flow::CellRecord *q = store.get(k); q; q = store.get(q->parent)) if (q->row == rec->row) return true; return false; }), block);
                c.level = int(li);
                c.folded = kind == TableChange::RowProps && covered(r.xml);
                out->push_back(at(depth, c));
            }
        if (cp)
            for (const Record &r : recordsOf(cp->open, kCell)) {
                const TableChange::Kind kind = r.name == "cellIns" ? TableChange::CellInserted : r.name == "cellDel" ? TableChange::CellDeleted : r.name == "cellMerge" ? TableChange::CellMerged : TableChange::CellProps;
                TableChange c = makeChange(kind, r.xml, b.position(), endOf([&](int k) { return inCellOf(store, k, key); }), block);
                c.folded = kind == TableChange::CellProps && covered(r.xml);
                out->push_back(at(depth, c));
            }
    }
}

namespace {

// The properties a change record keeps: the ones the properties of the table, row, or cell were before the change, as the elements of `<w:tblPr>`, `<w:trPr>`, or `<w:tcPr>` inside it.
QByteArray oldPropsOf(const QByteArray &record)
{
    XmlTree t;
    int el = -1;
    if (!parseKept(&t, record, "", &el)) return QByteArray();
    QByteArray out;
    for (int c = t.firstChild(el); c >= 0; c = t.next(c))
        for (int k = t.firstChild(c); k >= 0; k = t.next(k))
            if (!t.localName(k).endsWith("Change")) out += t.raw(k);   // (a record in the old properties is not a change that is made again when they are given back)
    return out;
}

// The start of a table, a row, or a cell with the properties it had before a change of them (the record is taken out), keeping what is not the change's own: the marks of an inserted or
// deleted row or cell and a merge, which are separate changes. For a table's grid change the grid is given back and the properties are left as they are.
QByteArray withOldProps(const QByteArray &open, int kind, const char *changeName)
{
    XmlTree t;
    int el = -1;
    const char *closing = kind == kTbl ? "</w:tbl>" : kind == kRow ? "</w:tr>" : "</w:tc>";
    if (!parseKept(&t, open, closing, &el)) return open;
    const char *prName = kind == kTbl ? "tblPr" : kind == kRow ? "trPr" : "tcPr";
    const bool gridChange = QByteArray(changeName) == "tblGridChange";
    QByteArray out = t.startTag(el);
    for (int c = t.firstChild(el); c >= 0; c = t.next(c)) {
        if (t.is(c, prName) && !gridChange) {
            QByteArray oldKids, keptKids;
            for (int k = t.firstChild(c); k >= 0; k = t.next(k)) {
                const QByteArray name = t.localName(k);
                if (name == changeName) oldKids += oldPropsOf(t.raw(k));
                else if (name == "ins" || name == "del" || name == "cellIns" || name == "cellDel" || name == "cellMerge") keptKids += t.raw(k);
            }
            const QByteArray kids = oldKids + keptKids;
            if (!kids.isEmpty()) out += QByteArray("<w:") + prName + ">" + kids + "</w:" + prName + ">";
        } else if (t.is(c, "tblGrid") && gridChange) {
            QByteArray grid;
            for (int k = t.firstChild(c); k >= 0; k = t.next(k))
                if (t.is(k, "tblGridChange"))
                    for (int g = t.firstChild(k); g >= 0; g = t.next(g))
                        if (t.is(g, "tblGrid"))
                            for (int q = t.firstChild(g); q >= 0; q = t.next(q)) grid += t.raw(q);
            out += t.startTag(c) + grid + t.endTag(c);
        } else {
            out += t.raw(c);
        }
    }
    return out;
}

// The start of a row with the record of a change of the row's table-property exceptions settled: accepted, the record is taken out; rejected, the old exceptions are given back.
QByteArray exChangeSettled(const QByteArray &open, bool accept)
{
    XmlTree t;
    int el = -1;
    if (!parseKept(&t, open, "</w:tr>", &el)) return open;
    QByteArray out = t.startTag(el);
    for (int c = t.firstChild(el); c >= 0; c = t.next(c)) {
        if (!t.is(c, "tblPrEx")) {
            out += t.raw(c);
            continue;
        }
        QByteArray oldKids, keptKids;
        for (int k = t.firstChild(c); k >= 0; k = t.next(k)) {
            if (t.is(k, "tblPrExChange")) oldKids += oldPropsOf(t.raw(k));
            else keptKids += t.raw(k);
        }
        const QByteArray kids = accept ? keptKids : oldKids;
        if (!kids.isEmpty()) out += t.startTag(c) + kids + t.endTag(c);
    }
    return out;
}

// The start of a table with the record of a change of its grid taken out (the grid stays as it is).
QByteArray withoutGridChange(const QByteArray &open)
{
    XmlTree g;
    int el = -1;
    if (!parseKept(&g, open, "</w:tbl>", &el)) return open;
    QByteArray out = g.startTag(el);
    for (int c = g.firstChild(el); c >= 0; c = g.next(c)) {
        if (!g.is(c, "tblGrid")) {
            out += g.raw(c);
            continue;
        }
        out += g.startTag(c);
        for (int k = g.firstChild(c); k >= 0; k = g.next(k))
            if (!g.is(k, "tblGridChange")) out += g.raw(k);
        out += g.endTag(c);
    }
    return out;
}

// What a merge record says the cell was before (w:vMergeOrig): "rest", "cont", or nothing.
QString mergeWasOf(const QByteArray &xml)
{
    XmlTree t;
    int el = -1;
    if (!parseKept(&t, xml, "", &el)) return QString();
    return t.attr(el, "vMergeOrig");
}

} // namespace

namespace {

// How many columns the grid that a record of a change of the table's grid keeps (the grid as it was) has.
int oldGridColumnsOf(const QByteArray &record)
{
    XmlTree t;
    int el = -1;
    if (!parseKept(&t, record, "", &el)) return -1;
    for (int c = t.firstChild(el); c >= 0; c = t.next(c))
        if (t.is(c, "tblGrid")) {
            int n = 0;
            for (int k = t.firstChild(c); k >= 0; k = t.next(k)) n += t.is(k, "gridCol");
            return n;
        }
    return -1;
}

// Whether every row of the table takes exactly `columns` columns (its cells' spans, with what it leaves before and after).
bool rowsFit(const flow::TableLayout &t, int columns)
{
    for (int r = 0; r < t.rowCount(); ++r) {
        const flow::TableLayout::Row &row = t.row(r);
        int width = row.data ? row.data->before + row.data->after : 0;
        for (int i = row.cell0; i < row.cell0 + row.cells; ++i) width += t.cell(i).span;
        if (width != columns) return false;
    }
    return true;
}

// A change of a table that is settled by taking its record out (or giving the old properties back), and whether it is counted as one that was kept (the cell it was on stays).
struct Settled {
    TableChange change;
    bool kept = false;
};

// Takes the records of changes out of the table (the one at `at` is in), or gives the old properties back, in one pass over the table's parts.
void settleRecords(WriteDoc &doc, int at, int depth, const QVector<Settled> &records, bool accept, int *done, int *kept)
{
    QTextCursor c(tableStory(doc));
    c.setPosition(at);
    editTable(doc, c, [&](XTable &x, const View &w, const Area &) {
        const flow::TableLayout &lay = *w.layout;
        QSet<int> ownRecord;   // (the rows that have a record of their own properties: it gives them back, whatever the table's change says)
        for (const Settled &s : records)
            if (s.change.kind == TableChange::RowProps && !s.change.record.startsWith("<w:tblPrExChange"))
                if (const int ci = lay.cellOfPosition(s.change.from); ci >= 0) ownRecord.insert(lay.cell(ci).row);
        for (const Settled &s : records) {
            const TableChange &r = s.change;
            const int ci = lay.cellOfPosition(r.from);
            if (ci < 0) continue;
            const flow::TableLayout::Cell &cell = lay.cell(ci);
            const flow::TableLayout::Row &row = lay.row(cell.row);
            XRow &xr = x.rows[cell.row];
            XCell &xc = xr.cells[ci - row.cell0];
            switch (r.kind) {
            case TableChange::RowInserted: xr.open = patchPr(xr.open, kRow, {{"ins", QByteArray()}}); break;
            case TableChange::RowDeleted: xr.open = patchPr(xr.open, kRow, {{"del", QByteArray()}}); break;
            case TableChange::CellInserted: xc.open = patchPr(xc.open, kCell, {{"cellIns", QByteArray()}}); break;
            case TableChange::CellDeleted: xc.open = patchPr(xc.open, kCell, {{"cellDel", QByteArray()}}); break;
            case TableChange::CellMerged: {
                if (!accept) {
                    // The merge as it was: the cells joined down as they were (w:vMergeOrig).
                    const QString was = mergeWasOf(r.record);
                    xc.open = patchPr(xc.open, kCell, {{"vMerge", was == QLatin1String("rest") ? QByteArray("<w:vMerge w:val=\"restart\"/>") : was == QLatin1String("cont") ? QByteArray("<w:vMerge/>") : QByteArray()}});
                }
                xc.open = patchPr(xc.open, kCell, {{"cellMerge", QByteArray()}});
                break;
            }
            case TableChange::TableProps: {
                const bool grid = r.record.contains("tblGridChange"), props = r.record.contains("tblPrChange");
                if (grid && !accept) {
                    // The old grid is given back only where the rows still fit it: the record keeps no cells, so rows that have more or fewer would be left broken.
                    const int old = oldGridColumnsOf(r.record);
                    if (old >= 0 && rowsFit(lay, int(lay.data().columns.size())) && !rowsFit(lay, old)) {
                        if (kept) ++*kept;
                        continue;
                    }
                }
                if (props) x.open = accept ? patchPr(x.open, kTbl, {{"tblPrChange", QByteArray()}}) : withOldProps(x.open, kTbl, "tblPrChange");
                if (grid) x.open = accept ? withoutGridChange(x.open) : withOldProps(x.open, kTbl, "tblGridChange");
                break;
            }
            case TableChange::RowProps:
                if (r.record.startsWith("<w:tblPrExChange")) {
                    xr.open = exChangeSettled(xr.open, accept);
                    // The old properties of the row are in no record of the file when it had none: given back, it has none (the other program's rejected files have no height or style flags in such a row).
                    // (The reference's own rejected copies of such files, made here before the row's record was written, have no height there either.)
                    if (!accept && r.folded && !ownRecord.contains(cell.row) && !xr.open.contains("<w:trPrChange")) xr.open = patchPr(xr.open, kRow, {{"trHeight", QByteArray()}, {"cnfStyle", QByteArray()}});
                } else xr.open = !accept ? withOldProps(xr.open, kRow, "trPrChange") : patchPr(xr.open, kRow, {{"trPrChange", QByteArray()}});
                break;
            case TableChange::CellProps: xc.open = !accept ? withOldProps(xc.open, kCell, "tcPrChange") : patchPr(xc.open, kCell, {{"tcPrChange", QByteArray()}}); break;
            }
            if (s.kept) {
                if (kept) ++*kept;
            } else {
                ++*done;
            }
        }
        return true;
    }, depth);
}

} // namespace

namespace {

// A person who puts a column in with Track Changes on leaves records of the table as it was (its properties, its grid, each touched row's and cell's). Once the cells they put in have gone for good,
// a record whose old properties are the ones the part has now says nothing, and goes; one that does say something (an older change, a width that did change) stays, as does every record while a cell
// put in is left in the table (the records tell what that column's insertion changed).
void dropRecordsOfNoChange(WriteDoc &doc, QTextCursor &c)
{
    editTable(doc, c, [&](XTable &x, const View &, const Area &) {
        for (const XRow &row : x.rows)
            for (const XCell &cell : row.cells)
                for (const Record &r : recordsOf(cell.open, kCell))
                    if (r.name == "cellIns") return false;
        bool changed = false;
        auto drop = [&](QByteArray *open, const char *change, const QByteArray &without, const QByteArray &given) {
            if (!open->contains(QByteArray("<w:") + change) || without != given) return;
            *open = without;
            changed = true;
        };
        const QByteArray tblProps = patchPr(x.open, kTbl, {{"tblPrChange", QByteArray()}});
        drop(&x.open, "tblPrChange", tblProps, withOldProps(x.open, kTbl, "tblPrChange"));
        drop(&x.open, "tblGridChange", withoutGridChange(x.open), withOldProps(x.open, kTbl, "tblGridChange"));
        for (XRow &row : x.rows) {
            drop(&row.open, "trPrChange", patchPr(row.open, kRow, {{"trPrChange", QByteArray()}}), withOldProps(row.open, kRow, "trPrChange"));
            if (row.open.contains("<w:tblPrExChange") && exChangeSettled(row.open, true) == exChangeSettled(row.open, false)) {
                row.open = exChangeSettled(row.open, true);
                changed = true;
            }
            for (XCell &cell : row.cells) drop(&cell.open, "tcPrChange", patchPr(cell.open, kCell, {{"tcPrChange", QByteArray()}}), withOldProps(cell.open, kCell, "tcPrChange"));
        }
        return changed;
    });
}

// Whether any of the paragraphs in `ranges` (from the first) holds a change by someone who is not one of `authors`. `leaveCellMarks`: the marks of the cells themselves (put in, taken out, a
// record of their look) do not count: the cells are going, and a mark that another person left on them goes with them.
bool holdsOthers(WriteDoc &doc, const QVector<std::pair<int, int>> &ranges, const QSet<QString> &authors, bool leaveCellMarks)
{
    if (ranges.isEmpty()) return false;
    for (const Revision &r : revisionsIn(tableStory(doc), ranges.first().first, ranges.last().second)) {
        if (authors.contains(r.author)) continue;
        if (leaveCellMarks && (r.kind == Revision::CellInserted || r.kind == Revision::CellDeleted || r.kind == Revision::CellFormat)) continue;
        const auto at = std::upper_bound(ranges.cbegin(), ranges.cend(), std::make_pair(r.from, std::numeric_limits<int>::max()));
        if (at != ranges.cbegin() && r.from < (at - 1)->second) return true;
    }
    return false;
}

// Whether the cells of the columns hold what someone else changed: the person whose cells they are put in is not the person of every change in them. `why` says so.
bool columnHoldsOthers(WriteDoc &doc, const InsertedColumns &cut, const QVector<TableChange> &whole, QString *why)
{
    const bool del = cut.mark == ColumnMark::Deleted;
    QSet<QString> authors;
    for (const TableChange &c : whole)
        if (c.kind == TableChange::CellInserted || c.kind == TableChange::CellDeleted)   // (the marks that decide what happens to the column: a width record or a grid record is not a reason to take someone's words with it)
            for (const auto &range : std::as_const(cut.ranges))
                if (c.from >= range.first && c.from < range.second) authors.insert(QString(revisionAuthorOf(c.record)));
    if (!holdsOthers(doc, cut.ranges, authors, true)) return false;
    *why = del ? tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "The deleted column holds changes by someone else. Settle those first, then accept the deletion."))
               : tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "The new column holds changes by someone else. Settle those first, then reject the column."));
    return true;
}

// Whether the place `p` is in one of the paragraphs [from, to) of `ranges` (from the first).
bool insideRanges(const QVector<std::pair<int, int>> &ranges, int p)
{
    const auto at = std::upper_bound(ranges.cbegin(), ranges.cend(), std::make_pair(p, std::numeric_limits<int>::max()));
    return at != ranges.cbegin() && p < (at - 1)->second;
}

// Takes the columns out, as one step. `gone` gets the cells of those that went. False (and `why`) when one could not go: the ones before it have gone, and the rest stay.
bool cutColumns(WriteDoc &doc, const InsertedColumns &cut, InsertedColumns *gone, QString *why)
{
    QTextDocument *d = tableStory(doc);
    for (const auto &range : cut.ranges)
        if (!contentControlsAllowIn(d, range.first, range.second - 1, true)) {
            *why = cut.mark == ColumnMark::Deleted ? tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "A cell of the deleted column is locked by a content control, so the column was not deleted."))
                                               : tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "A cell of the new column is locked by a content control, so the column was not rejected."));
            return false;
        }
    const UntrackedEdit plain;   // (the cells go whatever the document's setting is, as every rejected change does)
    QTextCursor block(d);
    block.beginEditBlock();
    bool all = true;
    QVector<std::pair<int, int>> out;   // (a column's place is where it is once those before it are out)
    for (qsizetype k = 0; k < cut.columns.size(); ++k) {
        QTextCursor at(d);
        at.setPosition(placeAfterCut(out, cut.places[k]));
        if (cut.ends[k] != cut.places[k]) at.setPosition(placeAfterCut(out, cut.ends[k]), QTextCursor::KeepAnchor);
        const int before = d->characterCount();
        deleteTableColumns(doc, at);
        if (d->characterCount() >= before) {
            all = false;
            break;
        }
        out += cut.cells[k];
        std::sort(out.begin(), out.end());
        gone->ranges += cut.cells[k];
    }
    block.endEditBlock();
    if (!all) *why = cut.mark == ColumnMark::Deleted ? tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "The deleted column could not be taken out, so its changes are still waiting."))
                                                     : tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "The new column could not be taken out, so its changes are still waiting."));
    return all;
}

} // namespace

int resolveTableChanges(WriteDoc &doc, QTextDocument *story, const QVector<TableChange> &whichGiven, bool accept, int *keptOut)
{
    if (whichGiven.isEmpty()) return 0;
    const TableStoryScope inStory(doc, story);
    QVector<TableChange> which = whichGiven;
    std::stable_sort(which.begin(), which.end(), [](const TableChange &a, const TableChange &b) { return a.from > b.from; });
    TableCommand command(doc);
    int done = 0, kept = 0;
    QSet<qint64> triedTables;
    for (qsizetype i = 0; i < which.size();) {
        // The changes of one table, together: those that begin in it (the table's paragraphs from its first to its last).
        auto v = viewAt(doc, which[i].from, which[i].depth);
        if (!v) {
            ++i;
            continue;
        }
        const std::vector<flow::BlockRef> &refs = v->index.refs();
        const int tableFrom = refs[size_t(v->first)].pos, tableTo = refs[size_t(v->last - 1)].end;
        // A column that was put in whole goes as a column when it is rejected, and one that was marked as deleted whole when that is accepted (taking its cells out one by one would leave the rows
        // short of the grid). It is looked for among every change of the table, though a table inside it parts them into groups; once a table has been looked at it is not looked at again.
        if (const qint64 tableKey = qint64(tableFrom) * 64 + std::min(v->depth, 63); !triedTables.contains(tableKey) && (triedTables.insert(tableKey), true)) {
            QVector<qsizetype> mine;   // where the table's changes are in `which`
            for (qsizetype j = i; j < which.size() && which[j].from >= tableFrom && which[j].from < tableTo; ++j) {
                const auto inner = viewAt(doc, which[j].from, which[j].depth);
                if (inner && inner->first == v->first && inner->last == v->last) mine.push_back(j);
            }
            QVector<TableChange> whole;
            const QSet<qsizetype> mineSet(mine.cbegin(), mine.cend());
            for (qsizetype j : std::as_const(mine)) whole.push_back(which[j]);
            const InsertedColumns cut = accept ? deletedColumnsIn(*v->layout, whole) : insertedColumnsIn(*v->layout, whole);
            if (cut.tooMuch) {
                doc.tableNotice = accept ? tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "This table is too big to take a deleted column out at once, so its deleted cells were taken out one by one."))
                                         : tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "This table is too big to take a new column out at once, so its new cells were taken out one by one."));
            } else if (cut.any()) {
                QString why;
                InsertedColumns gone;
                gone.mark = cut.mark;
                if (columnHoldsOthers(doc, cut, whole, &why) || !cutColumns(doc, cut, &gone, &why)) {
                    // (What is not settled stays in the list, where it was.)
                    doc.tableNotice = why;
                }
                if (!gone.ranges.isEmpty()) {
                    // The cells that have gone: their changes go with them, and the places after them are where they are now.
                    std::sort(gone.ranges.begin(), gone.ranges.end());
                    QVector<qsizetype> consumed;
                    for (qsizetype j = i; j < which.size(); ++j) {
                        if (mineSet.contains(j) ? goesWithTheColumns(gone, which[j]) : (accept && insideRanges(gone.ranges, which[j].from))) {   // (a deleted cell takes what is in it, a table too)
                            consumed.push_back(j);
                            continue;
                        }
                        which[j].from = placeAfterCut(gone.ranges, which[j].from);
                        which[j].to = placeAfterCut(gone.ranges, which[j].to);
                    }
                    for (qsizetype k = consumed.size() - 1; k >= 0; --k) which.removeAt(consumed[k]);
                    done += int(consumed.size());
                } else {
                    // Nothing was taken out: none of the table's changes is settled (a rejected grid or cell width with the column still there would break it).
                    for (qsizetype k = mine.size() - 1; k >= 0; --k) which.removeAt(mine[k]);
                    kept += int(mine.size());
                }
                continue;
            }
        }
        QVector<TableChange> group;
        for (; i < which.size() && which[i].from >= tableFrom && which[i].from < tableTo; ++i) {
            // (a change in a table inside this one is a later one: its own table's)
            const auto inner = viewAt(doc, which[i].from, which[i].depth);
            if (inner && inner->first == v->first && inner->last == v->last) group.push_back(which[i]);
            else break;
        }
        if (group.isEmpty()) {
            ++i;
            continue;
        }
        const flow::TableLayout &t = *v->layout;
        // Which of the changes remove a row or a cell, and which only take out or restore a record.
        QSet<int> rowsToGo;
        QHash<int, QSet<int>> cellsOfRow;                 // the cells that go, by row
        QHash<int, QVector<TableChange>> removals;       // (their changes, by cell)
        QVector<Settled> records;
        for (const TableChange &c : std::as_const(group)) {
            const bool removes = (c.kind == TableChange::RowInserted || c.kind == TableChange::CellInserted) ? !accept : (c.kind == TableChange::RowDeleted || c.kind == TableChange::CellDeleted) ? accept : false;
            const int ci = t.cellOfPosition(c.from);
            if (ci < 0) continue;
            if (removes && (c.kind == TableChange::RowInserted || c.kind == TableChange::RowDeleted)) {
                rowsToGo.insert(t.cell(ci).row);
                ++done;
            } else if (removes) {
                cellsOfRow[t.cell(ci).row].insert(ci);
                removals[ci].push_back(c);
            } else {
                records.push_back({c, false});
            }
        }
        // A row in which every cell goes is a row that goes. A cell joined with others down can't go without breaking the table: it stays, and its mark goes.
        struct Step {
            int from, to;
            bool row;
            int at = -1;   // for a row: a paragraph of its own table's cells to put the cursor in (the row may begin with a table inside its first cell)
        };
        QVector<Step> steps;
        for (auto it = cellsOfRow.cbegin(); it != cellsOfRow.cend(); ++it) {
            const bool all = it.value().size() >= t.row(it.key()).cells;
            for (int ci : it.value()) {
                const QVector<TableChange> &mine = removals[ci];
                if (rowsToGo.contains(it.key()) || all) {
                    done += int(mine.size());
                    continue;
                }
                const flow::TableLayout::Cell &cell = t.cell(ci);
                if (cell.rows > 1 || cell.covered || cell.rec->cell.vmerge != flow::CellData::VMerge::None) {
                    for (const TableChange &m : mine) records.push_back({m, true});
                    continue;
                }
                // A cell that holds what someone else changed stays, with its change (it is not the rejected person's to take).
                if (holdsOthers(doc, {{cell.from, cell.to}}, {QString(revisionAuthorOf(mine.first().record))})) {
                    kept += int(mine.size());
                    doc.tableNotice = tableText(QT_TRANSLATE_NOOP("jp::write::Tables", "A new cell holds changes by someone else. Settle those first, then reject the cell."));
                    continue;
                }
                steps.push_back({cell.from, cell.to, false});
                done += int(mine.size()) - 1;   // (one more change is counted when the cell goes)
            }
            if (all) rowsToGo.insert(it.key());
        }
        // The records: taken out (or the old properties given back) in one pass over the table's parts.
        if (!records.isEmpty()) settleRecords(doc, group.first().from, group.first().depth, records, accept, &done, &kept);
        // A run of rows that go in one step. Every step is done from the later places to the earlier, and its place is as it was when the table was looked at (nothing before it has changed).
        QVector<int> rows = rowsToGo.values().toVector();
        std::sort(rows.begin(), rows.end());
        for (qsizetype r = 0; r < rows.size();) {
            qsizetype e = r;
            while (e + 1 < rows.size() && rows[e + 1] == rows[e] + 1) ++e;
            Step step{t.row(rows[r]).from, t.row(rows[e]).to, true};
            const std::vector<flow::BlockRef> &blocks = v->index.refs();
            if (int(v->index.chain(blocks[size_t(t.cell(t.row(rows[r]).cell0).r0)].key).size()) != v->depth + 1) {
                // The row begins with a table inside its first cell: the cursor goes in a paragraph that is directly in the row's own cells (every cell ends with one).
                const flow::TableLayout::Row &first = t.row(rows[r]);
                for (int ci = first.cell0; ci < first.cell0 + first.cells && step.at < 0; ++ci)
                    for (int k = t.cell(ci).r0; k < t.cell(ci).r1; ++k)
                        if (int(v->index.chain(blocks[size_t(k)].key).size()) == v->depth + 1) {
                            step.at = blocks[size_t(k)].pos;
                            break;
                        }
            }
            steps.push_back(step);
            r = e + 1;
        }
        std::sort(steps.begin(), steps.end(), [](const Step &a, const Step &b) { return a.from > b.from; });
        for (const Step &st : std::as_const(steps)) {
            QTextCursor c(tableStory(doc));
            c.setPosition(st.row && st.at >= 0 ? st.at : st.from);
            if (st.row) {
                c.setPosition(std::max(st.at >= 0 ? st.at : st.from, st.to - 1), QTextCursor::KeepAnchor);
                deleteTableRows(doc, c);
            } else if (deleteTableCellsShiftLeft(doc, c)) {
                ++done;
            } else {
                // (A cell that can't be taken out: it stays, and so does what it holds.)
                TableChange here;
                here.kind = accept ? TableChange::CellDeleted : TableChange::CellInserted;
                here.from = st.from;
                here.to = st.to;
                here.depth = group.first().depth;
                settleRecords(doc, st.from, here.depth, {{here, true}}, accept, &done, &kept);
            }
        }
    }
    if (keptOut) *keptOut += kept;
    return done;
}

// ---- Tables in a copy

namespace {

// Whether kept bytes of a table, a row, or a cell say it has a tracked change.
bool saysTracked(const QByteArray &xml)
{
    static const QRegularExpression pattern(QStringLiteral("PrChange|GridChange|<w:cell(Ins|Del|Merge)|<w:(ins|del)[\\s/>]"));
    return QString::fromUtf8(xml).contains(pattern);
}

} // namespace

TableRecordScope::TableRecordScope(WriteDoc &doc) : m_command(new TableCommand(doc, true)) {}

TableRecordScope::~TableRecordScope() { delete static_cast<TableCommand *>(m_command); }

QString tableStyleIdOf(const QByteArray &open)
{
    static const QRegularExpression pattern(QStringLiteral("<w:tblStyle\\s+w:val=\"([^\"]*)\""));
    QString id = pattern.match(QString::fromUtf8(open)).captured(1);
    id.replace(QLatin1String("&quot;"), QLatin1String("\"")).replace(QLatin1String("&apos;"), QLatin1String("'")).replace(QLatin1String("&lt;"), QLatin1String("<")).replace(QLatin1String("&gt;"), QLatin1String(">"))
        .replace(QLatin1String("&amp;"), QLatin1String("&"));
    return id;
}

namespace {
std::atomic<qint64> g_copyIndexBuilds{0};
std::atomic<int> g_mostTables{kMostCopiedTables};
std::atomic<qint64> g_mostCells{kMostCopiedCells};
}

void setCopyLimitsForTest(int tables, qint64 cells)
{
    g_mostTables = tables > 0 ? tables : kMostCopiedTables;
    g_mostCells = cells > 0 ? cells : kMostCopiedCells;
}

TableStoryOpenForTest::TableStoryOpenForTest(WriteDoc &doc, QTextDocument *story) : m_was(g_otherStory) { g_otherStory = story == doc.story() ? nullptr : story; }
TableStoryOpenForTest::~TableStoryOpenForTest() { g_otherStory = m_was; }

qint64 copyTableIndexBuildsForTest() { return g_copyIndexBuilds.load(); }

CopiedTables copyTables(const WriteDoc &doc, const QTextCursor &selection, bool keepChanged)
{
    CopiedTables out;
    const flow::TableStore &store = doc.flow().tables;
    QTextDocument *d = selection.document();
    if (!selection.hasSelection() || store.isEmpty() || d != doc.story()) return out;
    const int a = selection.selectionStart(), b = selection.selectionEnd();
    bool any = false;
    for (QTextBlock blk = d->findBlock(a); blk.isValid() && blk.position() < b && !any; blk = blk.next()) any = cellKeyOf(blk) != 0;
    if (!any) return out;
    {
        // A table is held whole only when the selection begins at the start of its first paragraph. Where no paragraph of the selection is a table's first, there is none to find: a few words of a
        // table with a great many cells cost no more than the words (the places of all the document's tables are not made for them).
        QSet<const void *> touched;
        bool startsOne = false;
        for (QTextBlock blk = d->findBlock(a); blk.isValid() && blk.position() < b; blk = blk.next()) {
            const int key = cellKeyOf(blk);
            if (!key) continue;
            const int before = blk.previous().isValid() ? cellKeyOf(blk.previous()) : 0;
            for (const flow::CellRecord *r = store.get(key); r; r = store.get(r->parent)) {
                touched.insert(r->table.get());
                bool joined = false;
                for (const flow::CellRecord *p = store.get(before); p && !joined; p = store.get(p->parent)) joined = p->table == r->table;
                if (blk.position() >= a && !joined) startsOne = true;
            }
        }
        if (!startsOne) {
            out.asWords = int(touched.size());
            return out;
        }
    }
    flow::TableIndex index;
    index.rebuild(d, store);
    ++g_copyIndexBuilds;
    qint64 cells = 0;
    for (const flow::TableIndex::Span &span : index.spans()) {
        if (span.to <= a) continue;
        if (span.from >= b) break;
        // (A table is carried when the selection holds all of it; part of one is its words, as ever, and the person is told.)
        const bool whole = a <= span.from && b >= span.to - 1;
        bool carry = whole && out.tables.size() < g_mostTables.load();
        QVector<CopiedTable> made;
        QHash<const void *, int> tableAt;
        QHash<QPair<int, const void *>, int> rowAt;
        QSet<int> seen;
        qint64 here = 0;
        for (QTextBlock blk = d->findBlock(span.from); carry && blk.isValid() && blk.position() < span.to; blk = blk.next()) {
            const QVector<const flow::CellRecord *> &chain = index.chain(cellKeyOf(blk));
            for (int i = 0; i < chain.size(); ++i) {
                const flow::CellRecord *rec = chain[i];
                int ti = tableAt.value(rec->table.get(), -1);
                if (ti < 0) {
                    const auto part = std::static_pointer_cast<const TablePart>(rec->table->app);
                    CopiedTable t;
                    t.open = part ? part->open : QByteArray("<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr>");
                    if (!t.open.contains("<w:tblGrid") && !rec->table->columns.isEmpty()) t.open += gridXml(rec->table->columns);
                    t.columns = rec->table->columns;
                    t.parent = i > 0 ? chain[i - 1]->key : 0;
                    t.style = tableStyleIdOf(t.open);
                    ti = int(made.size());
                    tableAt.insert(rec->table.get(), ti);
                    made.push_back(t);
                }
                CopiedTable &t = made[ti];
                const QPair<int, const void *> rowKey(ti, rec->row.get());
                int ri = rowAt.value(rowKey, -1);
                if (ri < 0) {
                    const auto part = std::static_pointer_cast<const RowPart>(rec->row->app);
                    CopiedTable::Row row;
                    row.open = part ? part->open : QByteArray("<w:tr>");
                    ri = int(t.rows.size());
                    rowAt.insert(rowKey, ri);
                    t.rows.push_back(row);
                }
                if (seen.contains(rec->key)) continue;
                seen.insert(rec->key);
                const auto part = std::static_pointer_cast<const CellPart>(rec->cell.app);
                CopiedTable::Cell cell;
                cell.open = part ? part->open : QByteArray("<w:tc>");
                cell.key = rec->key;
                t.rows[ri].cells.push_back(cell);
                if (++here + cells > g_mostCells.load()) carry = false;
            }
        }
        bool changed = false;
        if (carry && !keepChanged)
            for (const CopiedTable &t : std::as_const(made)) {
                bool tracked = saysTracked(t.open);
                for (const CopiedTable::Row &r : t.rows) {
                    tracked = tracked || saysTracked(r.open);
                    for (const CopiedTable::Cell &c : r.cells) tracked = tracked || saysTracked(c.open);
                }
                if (tracked) carry = false, changed = true;
            }
        if (!carry) {
            ++out.asWords;
            if (whole) {
                ++out.wholeAsWords;
                out.changedAsWords = out.changedAsWords || changed;
            }
            continue;
        }
        cells += here;
        for (const CopiedTable &t : std::as_const(made)) out.tables.push_back(t);
        out.startsInTable = out.startsInTable || a == span.from;
        out.endsInTable = out.endsInTable || b < span.to;
    }
    return out;
}

QHash<int, int> makeCopiedTables(WriteDoc &doc, const QVector<CopiedTable> &tables, bool tracked, QTextDocument *story)
{
    const TableStoryScope inStory(doc, story ? story : doc.story());
    QHash<int, int> keys;
    for (const CopiedTable &t : tables) {
        XTable x;
        x.open = t.open;
        x.columns = t.columns;
        x.parent = t.parent ? keys.value(t.parent, 0) : 0;
        for (const CopiedTable::Row &row : t.rows) {
            XRow r;
            r.open = row.open;
            if (tracked) {
                // (A row made while changes are tracked is an inserted row, as one that is read from a file: Reject All takes it out.)
                QByteArray mark = revisionStartTag(doc, QStringLiteral("ins"));
                mark.chop(1);
                r.open = patchPr(r.open, kRow, {{"ins", mark + "/>"}});
            }
            for (const CopiedTable::Cell &cell : row.cells) {
                XCell c;
                c.open = cell.open;
                r.cells.push_back(c);
            }
            x.rows.push_back(r);
        }
        const QVector<QVector<int>> made = remake(doc, x);
        for (int r = 0; r < t.rows.size(); ++r)
            for (int i = 0; i < t.rows[r].cells.size(); ++i) keys.insert(t.rows[r].cells[i].key, made[r][i]);
    }
    return keys;
}

void dropBracketParagraphs(WriteDoc &doc, QTextDocument *story, int from, int to, bool head, bool tail)
{
    QTextDocument *d = story ? story : doc.story();
    QTextCursor end(d);
    end.setPosition(std::min(to, d->characterCount() - 1));
    const QTextBlock a = d->findBlock(std::min(from, d->characterCount() - 1));
    if (head && a.isValid() && a.length() == 1 && !cellKeyOf(a) && a.next().isValid() && cellKeyOf(a.next())) removeParagraphs(d, a, a);
    const QTextBlock z = end.block();
    if (tail && z.isValid() && z.length() == 1 && !cellKeyOf(z) && z.previous().isValid() && cellKeyOf(z.previous()) && z.next().isValid() && !cellKeyOf(z.next())) removeParagraphs(d, z, z);
}

void giveCellKeys(QTextBlock first, QTextBlock last, const QHash<int, int> &keys)
{
    for (QTextBlock b = first; b.isValid(); b = b.next()) {
        const int key = keys.value(cellKeyOf(b), 0);
        if (cellKeyOf(b) != key) {
            QTextBlockFormat bf = b.blockFormat();
            if (key) bf.setProperty(flow::fp::Cell, key);
            else bf.clearProperty(flow::fp::Cell);
            QTextCursor(b).setBlockFormat(bf);
        }
        if (b == last) break;
    }
}


bool gridCellsBetween(WriteDoc &doc, QTextDocument *story, int first, int last, int mostCells, int *columns, QVector<GridCell> *out)
{
    out->clear();
    if (!story || story != doc.story() || tableStory(doc) != story || first < 0 || last < first) return false;
    const auto v = viewAt(doc, first);
    if (!v || !v->layout) return false;
    const flow::TableLayout &t = *v->layout;
    const std::vector<flow::BlockRef> &refs = v->index.refs();
    const QTextBlock lastBlock = story->findBlock(last);
    if (!lastBlock.isValid() || lastBlock.position() < refs[size_t(v->first)].pos || lastBlock.position() >= refs[size_t(v->last - 1)].end) return false;
    const int r0 = t.rowOfPosition(first), r1 = t.rowOfPosition(last);
    if (r0 < 0 || r1 < r0) return false;
    qint64 count = 0;
    for (int r = r0; r <= r1; ++r) {
        count += t.row(r).cells;
        if (count > mostCells) return false;
    }
    *columns = columnCountOf(t);
    for (int r = r0; r <= r1; ++r) {
        const flow::TableLayout::Row &row = t.row(r);
        for (int i = row.cell0; i < row.cell0 + row.cells; ++i) {
            const flow::TableLayout::Cell &c = t.cell(i);
            if (c.covered) continue;
            GridCell g;
            g.col = c.col;
            g.span = c.span;
            int from = -1, to = -1;
            for (QTextBlock b = story->findBlock(c.from); b.isValid() && b.position() < c.to; b = b.next()) {
                if (cellKeyOf(b) == c.rec->key) {
                    if (from < 0) from = b.position();
                    to = b.position() + b.length() - 1;
                } else if (from >= 0) {
                    g.stretches.push_back({from, to});
                    from = -1;
                }
            }
            if (from >= 0) g.stretches.push_back({from, to});
            out->push_back(std::move(g));
        }
    }
    return true;
}

bool selectedColumnPart(WriteDoc &doc, QTextDocument *story, int from, int to, int mostCells, ColumnPick *out)
{
    if (!story || story != doc.story() || tableStory(doc) != story || from < 0 || to <= from) return false;
    const auto v = viewAt(doc, from);
    if (!v || !v->layout) return false;
    const flow::TableLayout &t = *v->layout;
    const std::vector<flow::BlockRef> &refs = v->index.refs();
    const QTextBlock endBlock = story->findBlock(to);
    if (!endBlock.isValid() || endBlock.position() < refs[size_t(v->first)].pos || endBlock.position() >= refs[size_t(v->last - 1)].end) return false;
    const int ca = t.cellOfPosition(from), cb = t.cellOfPosition(to);
    if (ca < 0 || cb < 0 || ca == cb) return false;
    QTextCursor sel(story);
    sel.setPosition(from);
    sel.setPosition(to, QTextCursor::KeepAnchor);
    const Area a = areaOf(*v, sel);
    const Area closed = closedArea(*v, a);
    if (closed.r0 != a.r0 || closed.r1 != a.r1 || closed.c0 != a.c0 || closed.c1 != a.c1 || !areaIsFilled(*v, a)) return false;
    ColumnPick pick;
    pick.colFirst = a.c0;
    pick.colLast = a.c1;
    int lastRow = -1;
    for (int r = a.r0; r <= a.r1; ++r) {
        const flow::TableLayout::Row &row = t.row(r);
        for (int i = row.cell0; i < row.cell0 + row.cells; ++i) {
            const flow::TableLayout::Cell &c = t.cell(i);
            if (c.covered || c.col < a.c0 || c.col + c.span - 1 > a.c1) continue;
            int first = -1, last = -1;
            for (QTextBlock b = story->findBlock(c.from); b.isValid() && b.position() < c.to; b = b.next()) {
                if (cellKeyOf(b) != c.rec->key) return false;   // (a table nested in the cell)
                if (first < 0) first = b.position();
                last = b.position() + b.length() - 1;
            }
            if (first < 0) return false;
            pick.stretches.push_back({first, last});
            lastRow = r;
        }
    }
    if (pick.stretches.isEmpty()) return false;
    qint64 count = 0;
    for (int r = a.r0; r <= lastRow; ++r) count += t.row(r).cells;
    if (count > mostCells) return false;
    pick.startAt = pick.stretches.first().first;
    pick.endAt = pick.stretches.last().second;
    *out = std::move(pick);
    return true;
}

} // namespace jp::write
