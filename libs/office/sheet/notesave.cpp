#include "sheet/notesave.h"

#include "sheet/cellref.h"
#include "sheet/formcontrol.h"
#include "sheet/notes.h"
#include "sheet/xmlscan.h"

#include <QCoreApplication>
#include <QHash>
#include <QSet>

#include <algorithm>
#include <map>
#include <set>

namespace jp::office::sheet {

namespace {

using xmlscan::Tag;

// One element of the comments part, whole: where it starts and ends.
struct Span {
    qsizetype start = 0, end = 0;
};

// The element that begins with the open tag `open` (found by `nextTag`), up to and with its close tag; false if it is cut off.
bool wholeElement(const QByteArray &xml, const Tag &open, qsizetype *end)
{
    if (open.selfClosing) {
        *end = open.end;
        return true;
    }
    int depth = 1;
    Tag t;
    qsizetype pos = open.end;
    while (xmlscan::nextTag(xml, pos, &t)) {
        pos = t.end;
        if (t.closing) {
            if (--depth == 0) {
                *end = t.end;
                return true;
            }
        } else if (!t.selfClosing) {
            ++depth;
        }
    }
    return false;
}

// The formatted text of a note with the prefix of the part's names put on each element (the text kept has none: it is made of escaped characters, so a '<' is always a tag's).
QByteArray prefixedRuns(const QByteArray &runs, const QByteArray &prefix)
{
    if (prefix.isEmpty()) return runs;
    QByteArray out;
    out.reserve(runs.size() + runs.size() / 8);
    for (qsizetype i = 0; i < runs.size(); ++i) {
        out += runs[i];
        if (runs[i] != '<') continue;
        if (i + 1 < runs.size() && runs[i + 1] == '/') out += runs[++i];
        out += prefix;
    }
    return out;
}

QByteArray commentXml(const QByteArray &prefix, const NoteOp &op, int authorId)
{
    // (the date is in a name of our own: a reader that does not know it does not see it)
    const QByteArray date = op.date.isEmpty() ? QByteArray() : " xmlns:jo=\"urn:jeffoffice:note\" jo:date=\"" + xmlscan::escapeAttribute(op.date) + "\"";
    // (the formatted text the note had, while its words are the same: a note whose words were changed is plain text)
    const QByteArray words = !op.runs.isEmpty() && op.runsFor == op.text ? prefixedRuns(op.runs, prefix)
                                                                         : "<" + prefix + "t xml:space=\"preserve\">" + xmlscan::escapeText(op.text) + "</" + prefix + "t>";
    QByteArray x = "<" + prefix + "comment ref=\"" + cellName(op.row, op.col).toLatin1() + "\" authorId=\"" + QByteArray::number(authorId) + "\" shapeId=\"0\"" + date + "><" + prefix + "text>" + words + "</" + prefix
                   + "text></" + prefix + "comment>";
    return x;
}

QByteArray authorXml(const QByteArray &prefix, const QString &name) { return "<" + prefix + "author>" + xmlscan::escapeText(name) + "</" + prefix + "author>"; }

} // namespace

bool applyNoteOpsToComments(const QByteArray &xml, const std::vector<NoteOp> &ops, QByteArray *out, QString *why)
{
    auto fail = [&](const QString &text) {
        if (why) *why = text;
        return false;
    };
    if (qint64(ops.size()) > kMaxNoteOps) return fail(QCoreApplication::translate("jp::office::sheet::Save", "There are more changes to notes than a sheet's notes are saved with."));
    // the pieces: the root, the authors, the list of comments and each comment in it
    Tag t, root, authors, list;
    bool haveRoot = false, haveAuthors = false, haveList = false;
    qsizetype authorsEnd = 0, listEnd = 0;
    std::vector<Span> comments;
    std::vector<std::pair<quint32, quint32>> commentCells;
    QStringList names;
    qsizetype pos = 0;
    int depth = 0;
    while (xmlscan::nextTag(xml, pos, &t)) {
        pos = t.end;
        if (t.closing) {
            --depth;
            continue;
        }
        if (!haveRoot) {
            root = t;
            haveRoot = true;
        } else if (t.local == "authors" && !haveAuthors && depth == 1) {
            authors = t;
            haveAuthors = true;
            if (!wholeElement(xml, t, &authorsEnd)) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The notes part of the file is cut off."));
            // the names
            Tag a;
            qsizetype p = t.end;
            while (!t.selfClosing && xmlscan::nextTag(xml, p, &a) && a.start < authorsEnd) {
                p = a.end;
                if (a.closing || a.local != "author") continue;
                qsizetype e = 0;
                if (!wholeElement(xml, a, &e)) break;
                const qsizetype closeStart = xml.lastIndexOf('<', e - 1);
                names << (a.selfClosing ? QString() : xmlscan::unescape(QByteArrayView(xml).sliced(a.end, closeStart - a.end)));
                p = e;
                if (names.size() > 100000) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The notes part of the file has too many authors."));
            }
            pos = authorsEnd;
            continue;
        } else if (t.local == "commentList" && !haveList && depth == 1) {
            list = t;
            haveList = true;
            if (!wholeElement(xml, t, &listEnd)) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The notes part of the file is cut off."));
            Tag c;
            qsizetype p = t.end;
            while (!t.selfClosing && xmlscan::nextTag(xml, p, &c) && c.start < listEnd) {
                p = c.end;
                if (c.closing || c.local != "comment") continue;
                qsizetype e = 0;
                if (!wholeElement(xml, c, &e)) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The notes part of the file is cut off."));
                quint32 row = 0, col = 0;
                bool found = false;
                const QString ref = xmlscan::unescape(xmlscan::attribute(QByteArrayView(xml).sliced(c.start, c.end - c.start), "ref", &found));
                if (found && parseCellRef(ref, &row, &col)) {
                    comments.push_back({c.start, e});
                    commentCells.emplace_back(row, col);
                } else {
                    comments.push_back({c.start, e});
                    commentCells.emplace_back(0xFFFFFFFFu, 0xFFFFFFFFu);   // (one with no place is kept as it is)
                }
                p = e;
                if (comments.size() > size_t(kMaxNotes) + 1000) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The notes part of the file has too many notes."));
            }
            pos = listEnd;
            continue;
        }
        if (!t.selfClosing) ++depth;
    }
    if (!haveRoot || !haveList) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The notes part of the file is not in the form this program changes."));
    const QByteArray prefix(xmlscan::prefixOf(root.name));
    // the authors the changes need (by name, so that many changes do not each look through all the authors)
    QByteArray addedAuthors;
    QHash<QString, int> authorAt;
    for (int a = 0; a < names.size(); ++a)
        if (!authorAt.contains(names[a])) authorAt.insert(names[a], a);
    auto authorIndex = [&](const QString &name) {
        const auto found = authorAt.constFind(name);
        if (found != authorAt.constEnd()) return found.value();
        names << name;
        authorAt.insert(name, int(names.size()) - 1);
        addedAuthors += authorXml(prefix, name);
        return int(names.size()) - 1;
    };
    // the new comments list: the old ones in the order they are in (whatever it is: the file's cells are not assumed sorted), each changed by the change that names its cell (a put
    // takes the place of the first comment of the cell and drops any more; a removal drops them all), and the notes put where the file had none after them, in the order of their cells
    std::map<quint64, const NoteOp *> byCell;
    for (const NoteOp &op : ops) byCell[noteKey(op.row, op.col)] = &op;
    QByteArray listBody;
    std::set<quint64> handled;
    for (size_t i = 0; i < comments.size(); ++i) {
        const quint32 row = commentCells[i].first, col = commentCells[i].second;
        const QByteArray raw = xml.mid(comments[i].start, comments[i].end - comments[i].start);
        if (row == 0xFFFFFFFFu) {
            listBody += raw;   // (one with no place is kept as it is)
            continue;
        }
        const quint64 key = noteKey(row, col);
        const auto op = byCell.find(key);
        if (op == byCell.end()) {
            listBody += raw;
            continue;
        }
        if (!op->second->remove && handled.insert(key).second) listBody += commentXml(prefix, *op->second, authorIndex(op->second->author));
        else handled.insert(key);
    }
    for (const auto &entry : byCell)
        if (!entry.second->remove && !handled.count(entry.first)) listBody += commentXml(prefix, *entry.second, authorIndex(entry.second->author));
    // put together
    QByteArray result;
    QByteArray listOpen = xml.mid(list.start, list.end - list.start);
    if (list.selfClosing) {
        listOpen.chop(2);
        while (listOpen.endsWith(' ')) listOpen.chop(1);
        listOpen += ">";
    }
    const QByteArray listClose = list.selfClosing ? "</" + prefix + "commentList>" : xml.mid(xml.lastIndexOf('<', listEnd - 1), listEnd - xml.lastIndexOf('<', listEnd - 1));
    const qsizetype listAfter = listEnd;
    if (haveAuthors && authors.start < list.start) {
        result += xml.left(authors.start);
        if (authors.selfClosing) {
            QByteArray open = xml.mid(authors.start, authors.end - authors.start);
            open.chop(2);
            while (open.endsWith(' ')) open.chop(1);
            result += open + ">" + addedAuthors + "</" + prefix + "authors>";
        } else {
            const qsizetype closeAt = xml.lastIndexOf('<', authorsEnd - 1);
            result += xml.mid(authors.start, closeAt - authors.start) + addedAuthors + xml.mid(closeAt, authorsEnd - closeAt);
        }
        result += xml.mid(authorsEnd, list.start - authorsEnd);
    } else if (!haveAuthors) {
        result += xml.left(list.start);
        if (!addedAuthors.isEmpty()) result += "<" + prefix + "authors>" + addedAuthors + "</" + prefix + "authors>";
    } else {
        return fail(QCoreApplication::translate("jp::office::sheet::Save", "The notes part of the file is not in the form this program changes."));
    }
    result += listOpen + listBody + listClose + xml.mid(listAfter);
    *out = result;
    return true;
}

QByteArray newCommentsPart(const std::vector<NoteOp> &ops)
{
    QStringList names;
    QHash<QString, int> authorAt;
    QByteArray list;
    for (const NoteOp &op : ops) {
        if (op.remove) continue;
        auto found = authorAt.constFind(op.author);
        if (found == authorAt.constEnd()) {
            names << op.author;
            found = authorAt.insert(op.author, int(names.size()) - 1);
        }
        list += commentXml(QByteArray(), op, found.value());
    }
    QByteArray authors;
    for (const QString &n : names) authors += authorXml(QByteArray(), n);
    return "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<comments xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><authors>" + authors + "</authors><commentList>" + list
           + "</commentList></comments>";
}

namespace {

constexpr const char *kShapeType =
    "<v:shapetype id=\"_x0000_t202\" coordsize=\"21600,21600\" o:spt=\"202\" path=\"m,l,21600r21600,l21600,xe\"><v:stroke joinstyle=\"miter\"/><v:path gradientshapeok=\"t\" o:connecttype=\"rect\"/></v:shapetype>";

// The eight numbers of an anchor for a box, as the file has them (cells counted from the sheet's first, none below it).
QByteArray anchorText(const NoteOp &op)
{
    const qint64 row = op.row, col = op.col;
    auto at = [](qint64 v) { return QByteArray::number(std::max<qint64>(0, v)); };
    auto px = [](int v) { return QByteArray::number(std::max(0, v)); };
    const NoteBox b = noteBoxInsideSheet(op.box, op.row, op.col);
    return at(col + b.col1) + ", " + px(b.x1) + ", " + at(row + b.row1) + ", " + px(b.y1) + ", " + at(col + b.col2) + ", " + px(b.x2) + ", " + at(row + b.row2) + ", " + px(b.y2);
}

// The anchor of a note's box that is not its own: beside the cell, as large as the usual.
QByteArray defaultAnchorText(const NoteOp &op)
{
    const int row = int(op.row), col = int(op.col);
    return QByteArray::number(col + 1) + ", 15, " + QByteArray::number(std::max(0, row - 1)) + ", 10, " + QByteArray::number(col + 3) + ", 15, " + QByteArray::number(std::max(0, row - 1) + 3) + ", 4";
}

QByteArray shapeXml(const NoteOp &op, int id)
{
    const int row = int(op.row), col = int(op.col);
    const QByteArray anchor = op.box.set ? anchorText(op) : op.keepOdf ? QByteArray() : defaultAnchorText(op);
    return "<v:shape id=\"_x0000_s" + QByteArray::number(id) + "\" type=\"#_x0000_t202\" style=\"position:absolute;margin-left:80pt;margin-top:2pt;width:108pt;height:59.25pt;z-index:" + QByteArray::number(id % 1000000)
           + ";visibility:" + (op.shown ? "visible" : "hidden") + "\" fillcolor=\"#ffffe1\" o:insetmode=\"auto\"><v:fill color2=\"#ffffe1\"/><v:shadow on=\"t\" color=\"black\" obscured=\"t\"/><v:path o:connecttype=\"none\"/>"
           + "<v:textbox style=\"mso-direction-alt:auto\"><div style=\"text-align:left\"></div></v:textbox><x:ClientData ObjectType=\"Note\"><x:MoveWithCells/><x:SizeWithCells/><x:Anchor>"
           + anchor + "</x:Anchor><x:AutoFill>False</x:AutoFill><x:Row>"
           + QByteArray::number(row) + "</x:Row><x:Column>" + QByteArray::number(col) + "</x:Column>" + (op.shown ? "<x:Visible/>" : "") + "</x:ClientData></v:shape>";
}

const char *kDrawingHead = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<xml xmlns:v=\"urn:schemas-microsoft-com:vml\" xmlns:o=\"urn:schemas-microsoft-com:office:office\" xmlns:x=\"urn:schemas-microsoft-com:office:excel\">"
                           "<o:shapelayout v:ext=\"edit\"><o:idmap v:ext=\"edit\" data=\"1\"/></o:shapelayout>";

} // namespace

QByteArray newNotesDrawing(const std::vector<NoteOp> &ops)
{
    QByteArray x = kDrawingHead;
    x += kShapeType;
    int id = 1025;
    for (const NoteOp &op : ops)
        if (!op.remove) x += shapeXml(op, id++);
    x += "</xml>";
    return x;
}

namespace {

// A note's shape as the change wants it: the anchor's numbers when `moveBox` (the box was moved or sized, or put back to the default; the shape keeps the rest as it has it), and whether it is shown.
void adjustedShape(QByteArray *shapeBytes, const NoteOp &op, bool shown, bool moveBox)
{
    QByteArray &piece = *shapeBytes;
    if (moveBox) {
        Tag t;
        qsizetype pos = 0;
        while (xmlscan::nextTag(piece, pos, &t)) {
            pos = t.end;
            if (t.closing || t.local != "Anchor" || t.selfClosing) continue;
            const qsizetype close = piece.indexOf('<', t.end);
            if (close < 0) break;
            piece.replace(t.end, close - t.end, op.box.set ? anchorText(op) : op.keepOdf ? QByteArray() : defaultAnchorText(op));
            break;
        }
    }
    if (shown != op.shown) {
        // kept as it is, but for whether it is shown: the shape's style, and the element that says so
        Tag open;
        xmlscan::nextTag(piece, 0, &open);
        QByteArray tag = piece.left(open.end);
        if (op.shown) tag.replace("visibility:hidden", "visibility:visible");
        else tag.replace("visibility:visible", "visibility:hidden");
        QByteArray rest = piece.mid(open.end);
        Tag t;
        qsizetype pos = 0, visibleStart = -1, visibleEnd = -1, clientClose = -1;
        QByteArray prefix;
        while (xmlscan::nextTag(rest, pos, &t)) {
            pos = t.end;
            if (t.local == "Visible" && !t.closing) {
                visibleStart = t.start;
                visibleEnd = t.end;
                if (!t.selfClosing) {
                    Tag c;
                    if (xmlscan::nextTag(rest, t.end, &c) && c.closing && c.local == "Visible") visibleEnd = c.end;
                }
            } else if (t.local == "ClientData" && t.closing) {
                clientClose = t.start;
                prefix = QByteArray(xmlscan::prefixOf(t.name));
            }
        }
        if (op.shown) {
            if (visibleStart < 0 && clientClose >= 0) rest.insert(clientClose, "<" + prefix + "Visible/>");
        } else if (visibleStart >= 0) {
            rest.remove(visibleStart, visibleEnd - visibleStart);
        }
        piece = tag + rest;
    }
}

// The shape a note had when it was read, put where the note is now: its own number (`id`) and cell, its anchor in the cell's terms, and whether it is shown. False if the bytes are not a note's shape.
bool shapeFromFile(const NoteOp &op, qint64 id, QByteArray *out)
{
    QByteArray piece = op.shape;
    const DrawingShape whole{0, piece.size()};
    quint32 row = 0, col = 0;
    bool shown = false;
    if (piece.isEmpty() || !shapeNote(piece, whole, &row, &col, &shown)) return false;
    const NoteBox was = shapeBox(piece, whole, row, col);
    Tag open;
    if (!xmlscan::nextTag(piece, 0, &open) || open.closing) return false;
    // its number and its cell
    QByteArray tag = piece.left(open.end);
    const qsizetype idAt = tag.indexOf(" id=\"");
    if (idAt >= 0) {
        const qsizetype from = idAt + 5, to = tag.indexOf('"', from);
        if (to >= 0) tag.replace(from, to - from, "_x0000_s" + QByteArray::number(id));
    }
    piece = tag + piece.mid(open.end);
    Tag t;
    qsizetype pos = 0;
    while (xmlscan::nextTag(piece, pos, &t)) {
        pos = t.end;
        if (t.closing || t.selfClosing || (t.local != "Row" && t.local != "Column")) continue;
        const qsizetype close = piece.indexOf('<', t.end);
        if (close < 0) break;
        const QByteArray number = QByteArray::number(t.local == "Row" ? op.row : op.col);
        piece.replace(t.end, close - t.end, number);
        pos = t.end + number.size();
    }
    adjustedShape(&piece, op, shown, op.box.set || was.set);
    *out = piece;
    return true;
}

} // namespace

bool applyNoteOpsToDrawing(const QByteArray &vml, const std::vector<NoteOp> &ops, QByteArray *out, QString *why)
{
    if (qint64(ops.size()) > kMaxNoteOps) {
        if (why) *why = QCoreApplication::translate("jp::office::sheet::Save", "There are more changes to notes than a sheet's notes are saved with.");
        return false;
    }
    std::map<quint64, const NoteOp *> byCell;
    for (const NoteOp &op : ops) byCell[noteKey(op.row, op.col)] = &op;
    std::map<quint64, bool> done;
    QByteArray result;
    qsizetype at = 0;
    for (const DrawingShape &shape : drawingShapes(vml)) {
        const QByteArrayView body = QByteArrayView(vml).sliced(shape.start, shape.end - shape.start);
        quint32 row = 0, col = 0;
        bool shown = false;
        if (!shapeNote(vml, shape, &row, &col, &shown)) continue;
        const quint64 key = noteKey(row, col);
        const auto op = byCell.find(key);
        if (op == byCell.end()) continue;
        done[key] = true;
        result += vml.mid(at, shape.start - at);
        at = shape.end;
        if (op->second->remove) continue;
        QByteArray piece = vml.mid(shape.start, shape.end - shape.start);
        const NoteBox was = shapeBox(vml, shape, row, col);
        // (a note of a file made to be saved on as an OpenDocument one may have no box: it is given one when the change has one, and loses it when the change has none)
        const bool moveBox = op->second->box.set ? ((was.set || op->second->keepOdf) && !(was == op->second->box)) : was.set;
        adjustedShape(&piece, *op->second, shown, moveBox);
        result += piece;
    }
    // shapes for notes that were put where the drawing has none
    QByteArray added;
    {
        // (the numbers the drawing has, all of them and as the controls' code reads them, so that a shape made now has one of its own)
        QSet<qint64> taken;
        qint64 id = 1024;
        bool haveTaken = false;
        for (const NoteOp &op : ops) {
            if (op.remove || done.count(noteKey(op.row, op.col))) continue;
            if (!haveTaken) {
                taken = shapeIdsOf(vml);
                for (qint64 t : std::as_const(taken)) id = std::max(id, t);
                haveTaken = true;
            }
            id = freeShapeId(taken, id);
            if (id <= 0) {
                if (why) *why = QCoreApplication::translate("jp::office::sheet::Save", "The drawing of the notes in the file is not in the form this program changes.");
                return false;
            }
            taken.insert(id);
            QByteArray kept;
            added += shapeFromFile(op, id, &kept) ? kept : shapeXml(op, int(id));
        }
    }
    result += vml.mid(at);
    if (!added.isEmpty()) {
        const qsizetype close = result.lastIndexOf("</xml>");
        if (close < 0) {
            if (why) *why = QCoreApplication::translate("jp::office::sheet::Save", "The drawing of the notes in the file is not in the form this program changes.");
            return false;
        }
        QByteArray piece = added;
        if (!result.contains("_x0000_t202")) piece = QByteArray(kShapeType) + piece;
        result.insert(close, piece);
    }
    *out = result;
    return true;
}

} // namespace jp::office::sheet
