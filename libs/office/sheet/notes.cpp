#include "sheet/notes.h"
#include "office/odfthread.h"

#include "sheet/cellref.h"
#include "sheet/foreignbook.h"
#include "sheet/xmlscan.h"

#include <QCoreApplication>
#include <QIODevice>
#include <QSet>
#include <QXmlStreamReader>

#include <atomic>
#include <cmath>
#include <algorithm>
#include <memory>
#include <set>

namespace jp::office::sheet {

namespace {
std::atomic<qint64> g_noteReads{0};
std::atomic<qint64> g_threadPartReads{0};

// A token of the reader written out again as XML text (an element is written with its own prefix and the namespaces it declares).
void appendToken(QString *out, const QXmlStreamReader &r)
{
    auto escape = [](const QString &t) { return t.toHtmlEscaped().replace(QLatin1Char('"'), QStringLiteral("&quot;")); };
    switch (r.tokenType()) {
    case QXmlStreamReader::StartElement:
        *out += QLatin1Char('<') + r.qualifiedName().toString();
        for (const QXmlStreamNamespaceDeclaration &d : r.namespaceDeclarations())
            *out += QStringLiteral(" xmlns") + (d.prefix().isEmpty() ? QString() : QLatin1Char(':') + d.prefix().toString()) + QStringLiteral("=\"") + escape(d.namespaceUri().toString()) + QLatin1Char('"');
        for (const QXmlStreamAttribute &a : r.attributes()) *out += QLatin1Char(' ') + a.qualifiedName().toString() + QStringLiteral("=\"") + escape(a.value().toString()) + QLatin1Char('"');
        *out += QLatin1Char('>');
        break;
    case QXmlStreamReader::EndElement: *out += QStringLiteral("</") + r.qualifiedName().toString() + QLatin1Char('>'); break;
    case QXmlStreamReader::Characters: *out += r.text().toString().toHtmlEscaped(); break;
    default: break;
    }
}

// The name of each person a thread's comments are from, by the id the thread names: read once for the workbook, each name cut to kMaxPersonChars and counted in the budget.
const std::map<QString, QString> &readPersons(const Workbook &book, NoteReadContext &ctx)
{
    if (ctx.personsRead) return ctx.persons;
    ctx.personsRead = true;
    for (const Relationship &rel : book.package().relationshipsOfType(book.mainPart(), QStringLiteral("/person"))) {
        const qint64 size = rel.external ? 0 : book.package().partSize(rel.target);
        if (size <= 0 || size > (qint64(4) << 20)) continue;
        const QByteArray bytes = book.package().part(rel.target);
        QXmlStreamReader r(bytes);
        while (!r.atEnd() && ctx.persons.size() < kMaxPersons) {
            if (r.readNext() == QXmlStreamReader::DTD) break;
            if (r.isStartElement() && r.name() == QLatin1String("person")) {
                QString name = r.attributes().value(QLatin1String("displayName")).toString().left(kMaxPersonChars);
                QString id = r.attributes().value(QLatin1String("id")).toString().left(kMaxPersonChars);
                const QString userId = r.attributes().value(QLatin1String("userId")).toString().left(kMaxPersonChars);
                const QString providerId = r.attributes().value(QLatin1String("providerId")).toString().left(kMaxPersonChars);
                ctx.chars += name.size() + id.size() + userId.size() + providerId.size();
                if (ctx.chars > kMaxNoteCharsPerBook) {
                    ctx.exhausted = true;
                    return ctx.persons;
                }
                ctx.persons[id] = name;
                ctx.personIds[id] = {userId, providerId};
            }
        }
    }
    return ctx.persons;
}

// The comments of each thread of one thread part: by cell, in the order the file has them (the first, then the replies), each with its person. A thread with more than kMaxThreadComments has
// the first of them and is told in `cut`.
void parseThreadPart(const Workbook &book, const Relationship &rel, const std::map<QString, QString> &persons, NoteReadContext &ctx, std::map<quint64, ThreadList> &out, bool *truncated,
                     std::set<quint64> *cut)
{
    qint64 &chars = ctx.chars;
    const qint64 size = rel.external ? 0 : book.package().partSize(rel.target);
    if (size <= 0 || size > kMaxNotesPartBytes) return;
    const std::unique_ptr<QIODevice> device = book.package().openPart(rel.target);
    if (!device) return;
    QXmlStreamReader r(device.get());
    int depth = 0, commentDepth = 0;
    bool inComment = false, inText = false;
    quint32 row = 0, col = 0;
    ThreadComment c;
    QString extra;
    bool extraTooBig = false, capturing = false;
    while (!r.atEnd()) {
        const QXmlStreamReader::TokenType token = r.readNext();
        switch (token) {
        case QXmlStreamReader::DTD: return;
        case QXmlStreamReader::StartElement:
            if (++depth > 40) return;
            if (!inComment && r.name() == QLatin1String("threadedComment")) {
                row = col = 0;
                inComment = parseCellRef(r.attributes().value(QLatin1String("ref")), &row, &col);
                commentDepth = depth;
                c = ThreadComment();
                extra.clear();
                extraTooBig = false;
                capturing = false;
                const QXmlStreamAttributes a = r.attributes();
                c.id = a.value(QLatin1String("id")).toString().left(kMaxPersonChars);
                c.parentId = a.value(QLatin1String("parentId")).toString().left(kMaxPersonChars);
                c.personId = a.value(QLatin1String("personId")).toString().left(kMaxPersonChars);
                c.time = a.value(QLatin1String("dT")).toString().left(64);
                const QStringView done = a.value(QLatin1String("done"));
                c.done = done == QLatin1String("1") || done == QLatin1String("true");
                const auto p = persons.find(c.personId);
                if (p != persons.end()) {
                    c.author = p->second;
                    const auto ids = ctx.personIds.find(c.personId);
                    if (ids != ctx.personIds.end()) {
                        c.userId = ids->second.first;
                        c.providerId = ids->second.second;
                    }
                }
            } else if (inComment && depth == commentDepth + 1 && r.name() == QLatin1String("text")) {
                inText = true;
            } else if (inComment && depth == commentDepth + 1) {
                capturing = true;   // (what follows the words, such as who is mentioned, is kept as it is written)
            }
            if (capturing && !extraTooBig) {
                appendToken(&extra, r);
                if (extra.size() > kMaxThreadExtraChars) {
                    extraTooBig = true;
                    extra.clear();
                }
            }
            break;
        case QXmlStreamReader::Characters:
            if (capturing && !extraTooBig) appendToken(&extra, r);
            if (inComment && inText) {
                chars += r.text().size();
                if (chars > kMaxNoteCharsPerBook) {
                    ctx.exhausted = true;
                    if (truncated) *truncated = true;
                    return;
                }
                c.text += r.text();
            }
            break;
        case QXmlStreamReader::EndElement:
            --depth;
            if (capturing && !extraTooBig) appendToken(&extra, r);
            if (capturing && depth == commentDepth) capturing = false;
            if (inComment && depth == commentDepth && r.name() == QLatin1String("text")) inText = false;
            if (inComment && depth == commentDepth - 1 && r.name() == QLatin1String("threadedComment")) {
                inComment = false;
                if (qint64(out.size()) >= kMaxNotes && !out.count(noteKey(row, col))) {
                    if (truncated) *truncated = true;
                    return;
                }
                ThreadList &into = out[noteKey(row, col)];
                if (ctx.threadComments >= kMaxThreadCommentsPerBook) {
                    if (truncated) *truncated = true;
                    if (cut) cut->insert(noteKey(row, col));
                    break;
                }
                if (into.size() >= size_t(kMaxThreadComments)) {
                    if (cut) cut->insert(noteKey(row, col));
                    break;
                }
                // (what a comment holds besides its words is charged to the workbook's budget too: the extra and the ids)
                chars += extra.size() + c.id.size() + c.parentId.size() + c.personId.size();
                if (chars > kMaxNoteCharsPerBook) {
                    ctx.exhausted = true;
                    if (truncated) *truncated = true;
                    return;
                }
                ++ctx.threadComments;
                xmlscan::decodeEscapes(&c.text);
                c.extra = extra;
                into.push_back(std::move(c));
                c = ThreadComment();
            }
            break;
        default: break;
        }
    }
}

// The comments of each thread of a sheet. A part is parsed once for the workbook, whatever number of sheets name it.
std::map<quint64, ThreadList> readThreads(const Workbook &book, const QString &sheetPart, bool *truncated, NoteReadContext &ctx, std::set<quint64> *cut)
{
    std::map<quint64, ThreadList> out;
    const auto parts = book.package().relationshipsOfType(sheetPart, QStringLiteral("/threadedComment"));
    if (parts.isEmpty()) return out;
    const std::map<QString, QString> &persons = readPersons(book, ctx);
    for (const Relationship &rel : parts) {
        auto found = ctx.threadParts.find(rel.target);
        if (found == ctx.threadParts.end()) {
            g_threadPartReads.fetch_add(1);
            NoteReadContext::ThreadPart &part = ctx.threadParts[rel.target];
            if (!ctx.exhausted) parseThreadPart(book, rel, persons, ctx, part.threads, &part.truncated, &part.cut);
            else part.truncated = true;
            found = ctx.threadParts.find(rel.target);
        }
        const NoteReadContext::ThreadPart &part = found->second;
        if (part.truncated && truncated) *truncated = true;
        for (const auto &cell : part.threads) {
            if (qint64(out.size()) >= kMaxNotes && !out.count(cell.first)) {
                if (truncated) *truncated = true;
                break;
            }
            ThreadList &into = out[cell.first];
            for (const ThreadComment &c : cell.second) {
                if (into.size() >= size_t(kMaxThreadComments)) {
                    if (cut) cut->insert(cell.first);
                    break;
                }
                into.push_back(c);
            }
            if (part.cut.count(cell.first) && cut) cut->insert(cell.first);
        }
    }
    return out;
}

} // namespace

qint64 noteReads() { return g_noteReads.load(); }
qint64 threadPartReads() { return g_threadPartReads.load(); }

std::vector<DrawingShape> drawingShapes(const QByteArray &vml, qint64 most)
{
    std::vector<DrawingShape> out;
    xmlscan::Tag t;
    qsizetype pos = 0;
    int depth = 0;   // (how many `shape` elements we are inside: those inside another are part of it)
    qsizetype start = 0;
    qint64 tags = 0;
    while (xmlscan::nextTag(vml, pos, &t)) {
        pos = t.end;
        if (++tags > most * 64) break;
        if (t.local != "shape") continue;
        if (t.closing) {
            if (depth > 0 && --depth == 0) {
                out.push_back({start, t.end});
                if (qint64(out.size()) >= most) break;
            }
        } else if (t.selfClosing) {
            if (depth == 0) out.push_back({t.start, t.end});
            if (qint64(out.size()) >= most) break;
        } else if (depth++ == 0) {
            start = t.start;
        }
    }
    return out;
}

bool shapeNote(const QByteArray &vml, const DrawingShape &shape, quint32 *row, quint32 *col, bool *shown)
{
    const QByteArrayView body = QByteArrayView(vml).sliced(shape.start, shape.end - shape.start);
    xmlscan::Tag t;
    qsizetype pos = 0;
    bool isNote = false, haveRow = false, haveCol = false, visible = false, first = true;
    quint32 r = 0, c = 0;
    auto number = [&](qsizetype from, quint32 *value) {
        qsizetype e = from;
        while (e < body.size() && body[e] == ' ') ++e;
        quint64 v = 0;
        int digits = 0;
        while (e < body.size() && body[e] >= '0' && body[e] <= '9' && digits < 10) {
            v = v * 10 + quint64(body[e] - '0');
            ++e;
            ++digits;
        }
        *value = quint32(std::min<quint64>(v, 0xFFFFFFFFu));
        return digits > 0;
    };
    qint64 tags = 0;
    while (xmlscan::nextTag(body, pos, &t)) {
        pos = t.end;
        if (++tags > 4096) break;
        if (t.closing) continue;
        if (first) {
            first = false;
            bool found = false;
            const QByteArrayView style = xmlscan::attribute(body.sliced(t.start, t.end - t.start), "style", &found);
            if (found && style.contains("visibility") ) {
                const qsizetype at = style.indexOf("visibility");
                qsizetype e = at + 10;
                while (e < style.size() && (style[e] == ' ' || style[e] == ':')) ++e;
                visible = style.sliced(e).startsWith("visible");
            }
            continue;
        }
        if (t.local == "ClientData") {
            const QByteArrayView type = xmlscan::attribute(body.sliced(t.start, t.end - t.start), "ObjectType");
            isNote = type == "Note";
        } else if (t.local == "Row") {
            haveRow = number(t.end, &r);
        } else if (t.local == "Column") {
            haveCol = number(t.end, &c);
        } else if (t.local == "Visible") {
            visible = true;
        }
    }
    if (!isNote || !haveRow || !haveCol) return false;
    *row = r;
    *col = c;
    *shown = visible;
    return true;
}

NoteBox shapeBox(const QByteArray &vml, const DrawingShape &shape, quint32 row, quint32 col)
{
    NoteBox box;
    const QByteArrayView body = QByteArrayView(vml).sliced(shape.start, shape.end - shape.start);
    xmlscan::Tag t;
    qsizetype pos = 0;
    qint64 tags = 0;
    while (xmlscan::nextTag(body, pos, &t)) {
        pos = t.end;
        if (++tags > 4096) break;
        if (t.closing || t.local != "Anchor" || t.selfClosing) continue;
        const qsizetype close = body.indexOf('<', t.end);
        const QByteArrayView text = body.sliced(t.end, (close < 0 ? body.size() : close) - t.end);
        qint64 v[8];
        int n = 0;
        qsizetype i = 0;
        while (i < text.size() && n < 8) {
            while (i < text.size() && (text[i] == ' ' || text[i] == ',' || text[i] == '\n' || text[i] == '\r' || text[i] == '\t')) ++i;
            bool neg = false;
            if (i < text.size() && text[i] == '-') {
                neg = true;
                ++i;
            }
            qint64 x = 0;
            int digits = 0;
            while (i < text.size() && text[i] >= '0' && text[i] <= '9') {
                if (digits++ < 9) x = x * 10 + (text[i] - '0');
                ++i;
            }
            if (digits == 0) break;
            v[n++] = neg ? -x : x;
        }
        if (n < 8) break;
        auto clamp = [](qint64 x, int most) { return int(std::clamp<qint64>(x, -most, most)); };
        box.col1 = clamp(v[0] - qint64(col), kMaxNoteBoxCells);
        box.x1 = clamp(v[1], kMaxNoteBoxPixels);
        box.row1 = clamp(v[2] - qint64(row), kMaxNoteBoxCells);
        box.y1 = clamp(v[3], kMaxNoteBoxPixels);
        box.col2 = clamp(v[4] - qint64(col), kMaxNoteBoxCells);
        box.x2 = clamp(v[5], kMaxNoteBoxPixels);
        box.row2 = clamp(v[6] - qint64(row), kMaxNoteBoxCells);
        box.y2 = clamp(v[7], kMaxNoteBoxPixels);
        box.set = true;
        break;
    }
    return box;
}

std::map<quint64, NoteBox> noteBoxes(const QByteArray &vml)
{
    std::map<quint64, NoteBox> out;
    qint64 seen = 0;
    for (const DrawingShape &s : drawingShapes(vml)) {
        quint32 row = 0, col = 0;
        bool shown = false;
        if (!shapeNote(vml, s, &row, &col, &shown)) continue;
        if (++seen > kMaxNotes) break;
        const NoteBox box = shapeBox(vml, s, row, col);
        if (box.set) out[noteKey(row, col)] = box;
    }
    return out;
}

std::map<quint64, bool> noteShapes(const QByteArray &vml)
{
    std::map<quint64, bool> out;
    for (const DrawingShape &s : drawingShapes(vml)) {
        quint32 row = 0, col = 0;
        bool shown = false;
        if (shapeNote(vml, s, &row, &col, &shown)) {
            out[noteKey(row, col)] = shown;
            if (qint64(out.size()) >= kMaxNotes) break;
        }
    }
    return out;
}

QString notesDrawingPart(const Package &package, const QString &sheetPart, QByteArray *bytes)
{
    if (bytes) bytes->clear();
    QString spare;
    QByteArray spareBytes;
    for (const Relationship &rel : package.relationshipsOfType(sheetPart, QStringLiteral("/vmlDrawing"))) {
        if (rel.external) continue;
        const qint64 size = package.partSize(rel.target);
        if (size <= 0 || size > kMaxNotesDrawingBytes) continue;
        const QByteArray data = package.part(rel.target);
        if (data.contains("Note") && !noteShapes(data).empty()) {
            if (bytes) *bytes = data;
            return rel.target;
        }
        // (a drawing of the sheet's form controls can hold the notes' shapes too; the header and footer pictures' drawing, whose shapes are named for where they go, is not it)
        static const char *const picturePlaces[] = {"id=\"LH\"", "id=\"CH\"", "id=\"RH\"", "id=\"LF\"", "id=\"CF\"", "id=\"RF\""};
        bool forPictures = false;
        for (const char *place : picturePlaces) forPictures = forPictures || data.contains(place);
        if (!forPictures && spare.isEmpty()) {
            spare = rel.target;
            spareBytes = data;
        }
    }
    if (bytes) *bytes = spareBytes;
    return spare;
}

// Characters as markup has them (what a reader already unescaped is put back as it was: the file's own _xHHHH_ escapes are text to it and stay as they are).
static QByteArray markupEscaped(QStringView text, bool attribute = false)
{
    QString out;
    out.reserve(text.size() + text.size() / 8);
    for (const QChar ch : text) {
        switch (ch.unicode()) {
        case '&': out += QLatin1String("&amp;"); break;
        case '<': out += QLatin1String("&lt;"); break;
        case '>': out += QLatin1String("&gt;"); break;
        case '"': out += QLatin1String("&quot;"); break;
        // (a carriage return is always written as a number, and a tab and a line feed in an attribute too: read as they are, they come back as a line feed and as spaces)
        case '\r': out += QLatin1String("&#13;"); break;
        case '\t': out += attribute ? QLatin1String("&#9;") : QLatin1String("\t"); break;
        case '\n': out += attribute ? QLatin1String("&#10;") : QLatin1String("\n"); break;
        default: out += ch; break;
        }
    }
    return out.toUtf8();
}

// The elements a note's formatted text is made of (runs, their properties, and the phonetic hint): nothing else is written back from a file.
static bool isRunElement(QStringView name)
{
    static const char *const names[] = {"r", "rPr", "t", "rPh", "phoneticPr", "b", "i", "strike", "condense", "extend", "outline", "shadow", "u", "vertAlign", "sz", "color", "rFont", "family", "charset", "scheme"};
    for (const char *n : names)
        if (name == QLatin1String(n)) return true;
    return false;
}

// The notes of a comments part as the file has them (by cell: words, author, whether it is a thread's), read once for the workbook whatever number of sheets name the part.
const std::map<quint64, NoteInfo> &commentsOf(const Workbook &book, const QString &commentsPart, bool *truncated, NoteReadContext &ctx)
{
    const auto cached = ctx.parts.find(commentsPart);
    if (cached != ctx.parts.end()) return cached->second;
    std::map<quint64, NoteInfo> &out = ctx.parts[commentsPart];
    const qint64 size = book.package().partSize(commentsPart);
    if (size <= 0 || size > kMaxNotesPartBytes) {
        if (truncated && size > kMaxNotesPartBytes) *truncated = true;
        return out;
    }
    if (ctx.exhausted) {
        if (truncated) *truncated = true;
        return out;
    }
    g_noteReads.fetch_add(1);
    {
    // (read as a stream: the part is not held whole)
    const std::unique_ptr<QIODevice> device = book.package().openPart(commentsPart);
    if (!device) return out;
    QXmlStreamReader r(device.get());
    int depth = 0;
    bool inComment = false, inText = false, inAuthors = false, inAuthor = false, inPhonetic = false;
    quint32 row = 0, col = 0;
    int authorId = 0;
    QString text, authorText, date;
    QStringList authors;
    // the formatted text of the comment being read: the elements inside its `text` (with the local names, as a part with no prefixes has them), kept when a run is in it
    QByteArray runs;
    QString commentNs;
    int commentAt = 0;
    bool inRuns = false, sawRun = false, runsBad = false;
    bool stopped = false;
    while (!r.atEnd() && !stopped) {
        switch (r.readNext()) {
        case QXmlStreamReader::DTD: stopped = true; break;
        case QXmlStreamReader::StartElement:
            if (++depth > 40) {
                stopped = true;
                break;
            }
            if (inComment && !inRuns && depth == commentAt + 1 && r.name() == QLatin1String("text")) {
                inRuns = true;
            } else if (inComment && inRuns) {
                // (only the elements a note's formatted text has are given back, written by this code from their names: an element of another namespace, an unknown one, or an attribute of another namespace leaves the runs plain, and so does a note whose runs pass the bound)
                if (r.namespaceUri() != commentNs || !isRunElement(r.name())) runsBad = true;
                if (r.name() == QLatin1String("r")) sawRun = true;
                if (!runsBad) {
                    runs += "<" + r.name().toUtf8();
                    for (const QXmlStreamAttribute &a : r.attributes()) {
                        if (!a.namespaceUri().isEmpty() && a.prefix() != QLatin1String("xml")) runsBad = true;
                        runs += " " + a.qualifiedName().toUtf8() + "=\"" + markupEscaped(a.value(), true) + "\"";
                    }
                    runs += ">";
                    if (runsBad || runs.size() > kMaxNoteRunBytesPerBook) {
                        runsBad = true;
                        runs.clear();
                    }
                }
                if (r.name() == QLatin1String("rPh")) inPhonetic = true;
                else if (!inPhonetic && r.name() == QLatin1String("t")) inText = true;
            } else if (r.name() == QLatin1String("authors")) {
                inAuthors = true;
            } else if (inAuthors && r.name() == QLatin1String("author")) {
                inAuthor = true;
                authorText.clear();
            } else if (r.name() == QLatin1String("comment")) {
                inComment = true;
                text.clear();
                runs.clear();
                inRuns = sawRun = runsBad = false;
                commentNs = r.namespaceUri().toString();
                commentAt = depth;
                row = col = 0;
                authorId = r.attributes().value(QLatin1String("authorId")).toInt();
                if (!parseCellRef(r.attributes().value(QLatin1String("ref")), &row, &col)) inComment = false;
                date = r.attributes().value(QLatin1String("urn:jeffoffice:note"), QLatin1String("date")).left(64).toString();
            } else if (inComment && r.name() == QLatin1String("rPh")) {
                inPhonetic = true;
            } else if (inComment && !inPhonetic && r.name() == QLatin1String("t")) {
                inText = true;
            }
            break;
        case QXmlStreamReader::Characters:
            if (inAuthor) {
                authorText += r.text();
                if (authorText.size() > 1000) authorText.truncate(1000);
            } else if (inComment && inText) {
                ctx.chars += r.text().size();
                if (ctx.chars > kMaxNoteCharsPerBook) {
                    ctx.exhausted = true;
                    if (truncated) *truncated = true;
                    stopped = true;
                    break;
                }
                text += r.text();
            }
            if (inComment && inRuns && !runsBad) {
                runs += markupEscaped(r.text());
                if (runs.size() > kMaxNoteRunBytesPerBook) {
                    runsBad = true;
                    runs.clear();
                }
            }
            break;
        case QXmlStreamReader::EndElement:
            --depth;
            if (inComment && inRuns) {
                if (depth == commentAt && r.name() == QLatin1String("text")) {
                    inRuns = false;
                } else {
                    // (inside the text only the run elements count: a name of the part's own structure there ends nothing of it)
                    if (!runsBad) runs += "</" + r.name().toUtf8() + ">";
                    if (r.name() == QLatin1String("t")) inText = false;
                    if (r.name() == QLatin1String("rPh")) inPhonetic = false;
                    break;
                }
            }
            if (r.name() == QLatin1String("t")) inText = false;
            if (r.name() == QLatin1String("rPh")) inPhonetic = false;
            if (r.name() == QLatin1String("authors")) inAuthors = false;
            if (r.name() == QLatin1String("author") && inAuthor) {
                inAuthor = false;
                xmlscan::decodeEscapes(&authorText);
                if (authors.size() < 100000) authors << authorText;
            }
            if (r.name() == QLatin1String("comment") && inComment) {
                inComment = false;
                if (qint64(out.size()) >= kMaxNotes) {
                    if (truncated) *truncated = true;
                    stopped = true;
                    break;
                }
                if (!text.isEmpty()) {
                    NoteInfo &n = out[noteKey(row, col)];
                    xmlscan::decodeEscapes(&text);
                    n.text = text;
                    if (sawRun && !runsBad && ctx.runBytes + runs.size() <= kMaxNoteRunBytesPerBook) {
                        ctx.runBytes += runs.size();
                        n.runs = runs;
                        n.runsFor = text;
                    }
                    n.author = authorId >= 0 && authorId < authors.size() ? authors[authorId] : QString();
                    n.date = date;
                    // (a comment of a thread has an author named "tc=" and the id of the thread)
                    n.threaded = n.author.startsWith(QLatin1String("tc="));
                    if (n.threaded) n.author.clear();
                }
            }
            break;
        default: break;
        }
    }
    }
    return out;
}

QString noteBookLimitMessage(qint64 count)
{
    const int n = int(std::min<qint64>(count, 0x7fffffff));
    return QCoreApplication::translate("jp::office::sheet::Save", "%n note(s) left out, because the workbook has more note text than this program keeps.", nullptr, n);
}

NoteGrid::NoteGrid(const Sheet &sheet) : m_defaultWidth(sheet.format.defaultColWidth > 0 ? sheet.format.defaultColWidth : 9.140625), m_defaultHeight(sheet.format.defaultRowHeight > 0 ? sheet.format.defaultRowHeight : 15)
{
    m_columns.assign(sheet.columns.cbegin(), sheet.columns.cend());
    std::stable_sort(m_columns.begin(), m_columns.end(), [](const ColumnSpan &a, const ColumnSpan &b) { return a.first < b.first; });
    for (const RowSpec &r : sheet.placedRowSpecs()) m_rows.emplace(r.row, std::make_pair(r.height, r.hidden));   // (the first spec of a row is the one used)
}

int NoteGrid::columnPixels(quint32 col) const
{
    double width = m_defaultWidth;
    auto at = std::upper_bound(m_columns.begin(), m_columns.end(), col, [](quint32 c, const ColumnSpan &s) { return c < s.first; });
    if (at != m_columns.begin()) {
        const ColumnSpan &s = *(at - 1);
        if (col <= s.last) {
            if (s.hidden) return 0;
            if (s.width >= 0) width = s.width;
        }
    }
    return int(std::lround(std::min(width, 255.0) * 7.0));
}

int NoteGrid::rowPixels(quint32 row) const
{
    double height = m_defaultHeight;
    const auto at = m_rows.find(row);
    if (at != m_rows.end()) {
        if (at->second.second) return 0;
        if (at->second.first >= 0) height = at->second.first;
    }
    return int(std::lround(std::min(height, 409.5) * 96.0 / 72.0));
}

quint32 NoteGrid::partOf(int pixels, int cellPixels, int parts)
{
    if (cellPixels <= 0 || pixels <= 0) return 0;
    return quint32(std::clamp<qint64>(std::llround(double(pixels) * parts / cellPixels), 0, parts - 1));
}

QString noteBookLimitMessage() { return QCoreApplication::translate("jp::office::sheet::Save", "The workbook has more note text than this program keeps; the rest was left out."); }

ThreadList threadOfImportedNote(const ImportedNote &n, qint64 *chars)
{
    ThreadList list;
    if (!n.marked && n.replies.isEmpty() && n.thread.isEmpty()) return list;
    // the comments our own extension has, or the first annotation and the ones after it (a name that fits no comment makes a top comment)
    QVector<ImportedNote::Reply> all = n.thread;
    if (all.isEmpty()) {
        all.push_back({n.name, n.parent, n.author, n.text, n.date, n.resolved});
        all += n.replies;
    }
    std::vector<odfthread::Link> links;
    QSet<QString> used;   // (the ids, so that two comments never share one: the later is given a new)
    for (const ImportedNote::Reply &r : std::as_const(all)) {
        links.push_back({r.name, r.parent, r.resolved});
        ThreadComment c;
        c.id = !r.name.isEmpty() && !used.contains(r.name) ? r.name : QStringLiteral("odf%1").arg(list.size());
        used.insert(c.id);
        c.author = r.author;
        c.text = r.text;
        c.time = r.date;
        c.done = r.resolved;
        list.push_back(std::move(c));
        if (list.size() > 1 && chars) *chars += r.text.size() + r.author.size() + 16;
    }
    const std::vector<int> parents = odfthread::parentsOf(links);
    for (size_t i = 0; i < list.size(); ++i) list[i].parentId = parents[i] >= 0 ? list[size_t(parents[i])].id : QString();
    return list;
}

std::map<quint64, NoteInfo> noteInfosOf(const Sheet &sheet, qint64 most, bool *truncated, NoteReadContext *context)
{
    std::map<quint64, NoteInfo> out;
    if (truncated) *truncated = false;
    qint64 chars = 0;
    for (const ImportedNote &n : sheet.importedNotes) {
        if (qint64(out.size()) >= most) {
            if (truncated) *truncated = true;
            break;
        }
        chars += n.text.size() + n.author.size();
        NoteInfo &info = out[noteKey(n.row, n.col)];
        info.author = n.author;
        info.text = n.text;
        info.date = n.date;
        info.shown = n.shown;
        info.box = n.box;
        ThreadList list = threadOfImportedNote(n, &chars);
        if (!list.empty()) {
            // (the comments of all the sheets together are bounded as those of one workbook are: what is past it is read as the words of one note)
            bool plain = false;
            if (context) {
                const qint64 room = kMaxThreadCommentsPerBook - context->threadComments;
                if (room < qint64(list.size())) {
                    if (truncated) *truncated = true;
                    if (room < 1) plain = true;
                    else list.resize(size_t(room));
                    info.threadCut = !plain;
                }
                if (!plain) context->threadComments += qint64(list.size());
            }
            if (!plain) {
                info.threaded = true;
                info.author.clear();
                info.text = threadWords(list);
                info.thread = std::make_shared<const ThreadList>(std::move(list));
                info.fileThread = info.thread;
            }
        }
    }
    if (context && !out.empty()) {
        if (context->exhausted || context->chars + chars > kMaxNoteCharsPerBook) {
            // (the sheet's notes go whole or not at all, as a save writes them)
            context->exhausted = true;
            if (truncated) *truncated = true;
            out.clear();
        } else {
            context->chars += chars;
        }
    }
    return out;
}

std::map<quint64, NoteInfo> readSheetNoteInfos(const Workbook &book, int sheet, bool *truncated, qint64 most, NoteReadContext *context)
{
    NoteReadContext local;
    NoteReadContext &c = context ? *context : local;
    std::map<quint64, NoteInfo> out;
    if (truncated) *truncated = false;
    const WorkbookInfo &info = book.info();
    if (sheet >= 0 && sheet < info.sheets.size() && !info.sheets[sheet].deleted && !info.sheets[sheet].isNew && book.isConverted() && (!book.foreignBook() || book.foreignBook()->mayHaveNotes(sheet))) {
        // (a workbook read from an OpenDocument file or the older binary form has its notes in the sheet's model, and is read again to have them)
        Sheet read;
        if (book.readSheet(sheet, &read)) out = noteInfosOf(read, std::min(most, kMaxNotes), truncated, &c);
        return out;
    }
    if (sheet < 0 || sheet >= info.sheets.size() || info.sheets[sheet].deleted || info.sheets[sheet].isNew || info.sheets[sheet].part.isEmpty()) return out;
    if (book.isConverted()) return out;
    QString commentsPart;
    for (const Relationship &rel : book.package().relationships(info.sheets[sheet].part))
        if (!rel.external && rel.type.endsWith(QLatin1String("/comments"))) {
            commentsPart = rel.target;
            break;
        }
    const bool hasThreads = !book.package().relationshipsOfType(info.sheets[sheet].part, QStringLiteral("/threadedComment")).isEmpty();
    if (commentsPart.isEmpty() && !hasThreads) return out;
    if (!commentsPart.isEmpty()) {
        const std::map<quint64, NoteInfo> &raw = commentsOf(book, commentsPart, truncated, c);
        qint64 taken = 0;
        for (const auto &n : raw) {
            if (taken >= std::min(most, kMaxNotes)) {
                if (truncated) *truncated = true;
                break;
            }
            out.insert(out.end(), n);
            ++taken;
        }
    }
    // (a thread's older note is only its stand-in: a note and a thread on one cell are one thread, and editing it writes over the note, as the format's main producer does)
    // the threads: each one's cell shows its comments (an older note on the cell stands for it; a thread with no older note has a note made for it)
    std::set<quint64> cut;
    if (hasThreads) {
        std::map<quint64, ThreadList> threads = readThreads(book, info.sheets[sheet].part, truncated, c, &cut);
        for (auto &t : threads) {
            if (t.second.empty()) continue;
            if (!out.count(t.first) && qint64(out.size()) >= std::min(most, kMaxNotes)) {
                if (truncated) *truncated = true;
                continue;
            }
            NoteInfo &n = out[t.first];
            n.threaded = true;
            n.author.clear();
            n.text = threadWords(t.second);
            n.threadCut = cut.count(t.first) > 0;
            n.thread = std::make_shared<const ThreadList>(std::move(t.second));
            n.fileThread = n.thread;
        }
    }
    // (an older note made for a thread that is not in the file is only a note)
    for (auto &n : out)
        if (n.second.threaded && !n.second.thread) n.second.threaded = false;
    QByteArray vml;
    if (!notesDrawingPart(book.package(), info.sheets[sheet].part, &vml).isEmpty()) {
        const std::map<quint64, bool> shown = noteShapes(vml);
        const std::map<quint64, NoteBox> boxes = noteBoxes(vml);
        for (auto &n : out) {
            const auto s = shown.find(n.first);
            n.second.shown = s != shown.end() && s->second;
            const auto b = boxes.find(n.first);
            if (b != boxes.end()) n.second.box = b->second;
        }
        // the shapes themselves, so that a note taken away and put back has its own
        for (const DrawingShape &sh : drawingShapes(vml)) {
            quint32 row = 0, col = 0;
            bool isShown = false;
            if (!shapeNote(vml, sh, &row, &col, &isShown)) continue;
            const auto n = out.find(noteKey(row, col));
            const qint64 size = sh.end - sh.start;
            if (n == out.end() || !n->second.shape.isEmpty() || size > kMaxNoteShapeBytes || c.shapeBytes + size > kMaxNoteShapeBytesPerBook) continue;
            c.shapeBytes += size;
            n->second.shape = vml.mid(sh.start, size);
        }
    }
    return out;
}

std::map<quint64, QString> readSheetNotes(const Workbook &book, int sheet, bool *truncated)
{
    std::map<quint64, QString> out;
    for (const auto &n : readSheetNoteInfos(book, sheet, truncated)) out[n.first] = n.second.text;
    return out;
}

} // namespace jp::office::sheet
