#include "core/permranges.h"

#include "core/tableops.h"
#include "core/writeprops.h"
#include "wml/wml.h"

#include <QHash>
#include <QString>
#include <QTextBlock>
#include <QTextDocument>
#include <algorithm>

using namespace jp::office::wml;

namespace jp::write {

namespace {

struct Mark {
    int at = 0;
    bool start = false;
    bool everyone = false;   // (a start that names everyone and nothing narrower)
    bool column = false;     // (a start that names everyone and the table columns colFirst..colLast, both well formed)
    int colFirst = 0, colLast = 0;
    QString id;
};

// The attributes of a mark's own XML that carry the mark's own prefix (the one the file bound to the word-processing namespace for the mark itself: an attribute of another prefix, or none, is another
// namespace's and counts for nothing here). An attribute given twice makes the mark locked. A tag that is not well formed gives what was read to its fault.
Mark readMark(const Inline &a, int at)
{
    Mark m;
    m.at = at;
    m.start = a.tag == QLatin1String("permStart");
    const QByteArray &raw = a.raw;
    qsizetype i = raw.indexOf(' ');
    const qsizetype colon = raw.indexOf(':');
    const QByteArray prefix = colon > 1 && colon < i ? raw.mid(1, colon - 1) : QByteArray();   // ("<w:permStart ..." gives "w")
    bool hasId = false, hasGroup = false, others = false, hasFirst = false, hasLast = false, badColumns = false;
    int first = 0, last = 0;
    QString group;
    while (i >= 0 && i < raw.size()) {
        while (i < raw.size() && (raw[i] == ' ' || raw[i] == '\t' || raw[i] == '\r' || raw[i] == '\n')) ++i;
        const qsizetype eq = raw.indexOf('=', i);
        if (eq < 0 || i >= raw.size() || raw[i] == '/' || raw[i] == '>') break;
        QByteArray name = raw.mid(i, eq - i).trimmed();
        const qsizetype sep = name.indexOf(':');
        const bool own = !prefix.isEmpty() && sep > 0 && name.left(sep) == prefix;
        if (name.startsWith("xmlns")) {
            if (eq + 1 >= raw.size()) break;
            i = raw.indexOf(raw[eq + 1], eq + 2) + 1;   // (a namespace declaration is no attribute of the mark)
            if (i <= 0) break;
            continue;
        }
        name = name.mid(sep + 1);
        qsizetype q = eq + 1;
        if (q >= raw.size() || (raw[q] != '"' && raw[q] != '\'')) break;
        const qsizetype close = raw.indexOf(raw[q], q + 1);
        if (close < 0) break;
        const QString value = QString::fromUtf8(raw.mid(q + 1, close - q - 1));
        if (!own) {
            if (name == "id" || name == "edGrp" || name == "ed" || name == "colFirst" || name == "colLast" || name == "displacedByCustomXml") others = true;   // (another namespace's attribute of the name: the mark is locked)
        } else if (name == "id") {
            if (hasId) others = true;
            m.id = value;
            hasId = true;
        } else if (name == "edGrp") {
            if (hasGroup) others = true;
            group = value;
            hasGroup = true;
        } else if (name == "colFirst" || name == "colLast") {
            bool &has = name == "colFirst" ? hasFirst : hasLast;
            if (has) others = true;
            has = true;
            // (digits only, as many as no real table has columns for: anything else keeps the mark locked)
            bool ok = !value.isEmpty() && value.size() <= 4;
            for (const QChar ch : value) ok = ok && ch >= QLatin1Char('0') && ch <= QLatin1Char('9');
            if (!ok) badColumns = true;
            else (name == "colFirst" ? first : last) = value.toInt();
        } else if (name == "ed" || name == "displacedByCustomXml") {
            others = true;
        }
        i = close + 1;
    }
    const bool base = m.start && hasId && hasGroup && group == QLatin1String("everyone") && !others;
    m.everyone = base && !hasFirst && !hasLast;
    m.column = base && hasFirst && hasLast && !badColumns && first <= last;
    m.colFirst = first;
    m.colLast = last;
    return m;
}

} // namespace

namespace {

bool isPermMark(const QTextCharFormat &cf)
{
    if (!cf.hasProperty(prop::Atom)) return false;
    const QByteArray bytes = storedBytes(cf, prop::Atom);
    if (!bytes.contains("perm")) return false;   // (the tag is looked for in the stored bytes before they are unpacked: most objects of a long story are no mark, and a keystroke rescans them all)
    const Inline a = unpackAtom(bytes);
    return a.kind == Inline::ParaAtom && a.role == Inline::Single && (a.tag == QLatin1String("permStart") || a.tag == QLatin1String("permEnd"));
}

} // namespace

PermRanges permRangesOf(QTextDocument *story, WriteDoc *doc)
{
    PermRanges out;
    if (!story) return out;
    QVector<Mark> marks;
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next()) {
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            const QTextCharFormat cf = f.charFormat();
            if (!isPermMark(cf)) continue;
            const Inline a = unpackAtom(storedBytes(cf, prop::Atom));
            for (int k = 0; k < f.length(); ++k) {
                if (marks.size() >= kMostPermMarks) {
                    out.tooMany = true;
                    return out;
                }
                marks.push_back(readMark(a, f.position() + k));
            }
        }
    }
    for (const Mark &m : std::as_const(marks)) out.marks.push_back(m.at);
    // An Id that two starts or two ends carry is a mistake (or an attack): every part of it is locked.
    QHash<QString, int> starts, ends;
    for (const Mark &m : std::as_const(marks)) ++(m.start ? starts : ends)[m.id];
    struct Part { int from, to; bool open; bool column = false; int colFirst = 0, colLast = 0; };
    QVector<Part> parts;
    QHash<QString, QVector<int>> openStarts;   // the marks of starts that wait for their end, by Id
    QVector<int> startOf;
    const int last = std::max(0, story->characterCount() - 1);
    for (int i = 0; i < marks.size(); ++i) {
        const Mark &m = marks[i];
        if (m.start) {
            openStarts[m.id].push_back(i);
            continue;
        }
        QVector<int> &waiting = openStarts[m.id];
        if (waiting.isEmpty()) continue;   // (an end with no start holds nothing)
        const Mark &s = marks[waiting.takeLast()];
        const bool single = starts.value(m.id) == 1 && ends.value(m.id) == 1;
        parts.push_back({s.at + 1, m.at, (s.everyone || s.column) && single, s.column, s.colFirst, s.colLast});
    }
    for (auto it = openStarts.cbegin(); it != openStarts.cend(); ++it)
        for (const int i : it.value()) parts.push_back({marks[i].at + 1, last, false, false, 0, 0});   // (a start with no end holds the text to the end)
    // Parts that cross (one begins inside another and ends after it) are locked, both.
    std::sort(parts.begin(), parts.end(), [](const Part &a, const Part &b) { return a.from != b.from ? a.from < b.from : a.to > b.to; });
    QVector<int> stack;
    for (int i = 0; i < parts.size(); ++i) {
        while (!stack.isEmpty() && parts[stack.last()].to < parts[i].from) stack.removeLast();
        if (!stack.isEmpty() && parts[i].to > parts[stack.last()].to) parts[i].open = parts[stack.last()].open = false;
        stack.push_back(i);
    }
    // A part for table columns opens the cells of its rows that lie wholly in the columns, and nothing else: it stays locked when the table cannot be found, a mark is outside the table, or a
    // column is past the table's grid. Work is bounded: no part looks at more than kMostPermPartCells cells, and all together no more than kMostPermStoryCells (past either, the part stays locked).
    int cellsLeft = kMostPermStoryCells;
    for (const Part &p : std::as_const(parts)) {
        if (!p.open || !p.column) {
            (p.open ? out.open : out.held).push_back({p.from, p.to});
            continue;
        }
        QVector<GridCell> cells;
        int columns = 0;
        if (doc && gridCellsBetween(*doc, story, p.from - 1, p.to, std::min(kMostPermPartCells, cellsLeft), &columns, &cells) && p.colLast < columns) {
            cellsLeft -= int(cells.size());
            for (const GridCell &g : std::as_const(cells)) {
                if (g.col < p.colFirst || g.col + g.span - 1 > p.colLast) continue;
                for (const auto &st : g.stretches) {
                    const int from = std::max(st.first, p.from), to = std::min(st.second, p.to);
                    if (from <= to) out.open.push_back({from, to});
                }
            }
        } else {
            out.held.push_back({p.from, p.to});
        }
    }
    out.columnCells = kMostPermStoryCells - cellsLeft;
    return out;
}

bool permRangeOpen(const PermRanges &ranges, int from, int to)
{
    if (ranges.tooMany) return false;
    if (to < from) std::swap(from, to);
    bool inside = false;
    for (const PermPart &p : ranges.open)
        if (from >= p.from && to <= p.to) { inside = true; break; }
    if (!inside) return false;
    // A mark inside what changes goes with it (a mark of a part within a part too): refused.
    const auto m = std::lower_bound(ranges.marks.cbegin(), ranges.marks.cend(), from);
    if (m != ranges.marks.cend() && *m < to) return false;
    for (const PermPart &h : ranges.held)
        if (from <= h.to && to >= h.from) return false;
    return true;
}

} // namespace jp::write

namespace jp::write {

bool permParagraphsOpen(const PermRanges &ranges, QTextDocument *story, int from, int to)
{
    if (!story || ranges.tooMany) return false;
    if (to < from) std::swap(from, to);
    const QTextBlock first = story->findBlock(from), last = story->findBlock(to);
    if (!first.isValid() || !last.isValid()) return false;
    from = first.position();
    to = last.position() + last.length() - 1;
    auto isMark = [&](int at) { return std::binary_search(ranges.marks.cbegin(), ranges.marks.cend(), at); };
    while (from < to && isMark(from)) ++from;
    while (to > from && isMark(to - 1)) --to;
    return permRangeOpen(ranges, from, to);
}

} // namespace jp::write

namespace jp::write {

int removePermMarks(QTextDocument *story, int from, int to)
{
    if (!story || to <= from) return 0;
    QVector<int> at;
    for (QTextBlock b = story->findBlock(from); b.isValid() && b.position() < to; b = b.next())
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            if (f.position() >= to || f.position() + f.length() <= from || !isPermMark(f.charFormat())) continue;
            for (int k = 0; k < f.length(); ++k)
                if (f.position() + k >= from && f.position() + k < to) at.push_back(f.position() + k);
        }
    for (int i = int(at.size()) - 1; i >= 0; --i) {
        QTextCursor c(story);
        c.setPosition(at[i]);
        c.setPosition(at[i] + 1, QTextCursor::KeepAnchor);
        c.removeSelectedText();
    }
    return int(at.size());
}

} // namespace jp::write
