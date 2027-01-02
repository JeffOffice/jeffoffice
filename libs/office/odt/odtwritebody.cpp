// .docx to OpenDocument text: the body (paragraphs, lists, tables, fields, pictures, notes).

#include "core/imgeffect.h"
#include "office/picturefx_blip.h"
#include "odt/odtwrite.h"
#include "wml/oldlook.h"
#include "office/drawingml.h"
#include "office/bodyoptions.h"
#include "office/drawingml_effects.h"
#include "office/drawingml_geometry.h"

#include "core/fonts.h"
#include "core/svg.h"
#include "core/textdirection.h"
#include "office/barcodemarker.h"
#include "office/chart.h"
#include "office/theme.h"
#include "office/mathobject.h"
#include "wml/wmlmathpath.h"
#include "sheet/odschart.h"
#include "wml/wml.h"
#include "wml/wmlwrap.h"

#include <QColor>
#include <QCoreApplication>
#include <QFileInfo>
#include <QMap>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <cmath>

namespace jp::office::odt {

namespace {

QByteArray num(qint64 v)
{
    return QByteArray::number(v);
}

const char kNsWp[] = "http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing";
const char kNsA[] = "http://schemas.openxmlformats.org/drawingml/2006/main";
const char kNsWps[] = "http://schemas.microsoft.com/office/word/2010/wordprocessingShape";
const char kNsMc[] = "http://schemas.openxmlformats.org/markup-compatibility/2006";
const char kNsV[] = "urn:schemas-microsoft-com:vml";
const char kNsM[] = "http://schemas.openxmlformats.org/officeDocument/2006/math";

bool isNs(const wml::XmlTree &t, int n, const char *local, const char *uri)
{
    const int id = t.namespaceId(uri);
    return id >= 0 && t.is(n, local, id);
}

QString xmlSafe(const QString &s)
{
    QString out;
    out.reserve(s.size());
    for (const QChar c : s) {
        const ushort u = c.unicode();
        if (u < 0x20 && u != 0x9 && u != 0xA && u != 0xD) continue;
        if (u == 0xFFFE || u == 0xFFFF) continue;
        out += c;
    }
    return out;
}

bool onValue(const wml::XmlTree &t, int n)
{
    const QString v = t.val(n);
    return v.isEmpty() || v == QLatin1String("1") || v == QLatin1String("true") || v == QLatin1String("on");
}

// The bookmark marks in some paragraph content, in order.
QByteArray bookmarkTagsOf(const QByteArray &xml)
{
    static const QRegularExpression re(QStringLiteral("<text:bookmark-(?:start|end) [^>]*/>"));
    const QString s = QString::fromUtf8(xml);
    QByteArray out;
    for (auto it = re.globalMatch(s); it.hasNext();) out += it.next().captured(0).toUtf8();
    return out;
}

// The form data of a field's first mark (w:ffData): which kind of control, and what it shows.
void readFormData(const wml::XmlTree &t, int fldChar, int *form, bool *checked, QString *formText)
{
    const int ff = t.child(fldChar, "ffData");
    if (ff < 0) return;
    const int cb = t.child(ff, "checkBox"), ti = t.child(ff, "textInput"), dd = t.child(ff, "ddList");
    if (cb >= 0) {
        *form = 1;
        const int on = t.child(cb, "checked"), def = t.child(cb, "default");
        *checked = on >= 0 ? onValue(t, on) : def >= 0 && onValue(t, def);
    } else if (ti >= 0) {
        *form = 2;
        const int def = t.child(ti, "default");
        if (def >= 0) *formText = t.attr(def, "val");
    } else if (dd >= 0) {
        *form = 3;
        const int result = t.child(dd, "result"), def = t.child(dd, "default");
        const int pick = result >= 0 ? t.val(result).toInt() : def >= 0 ? t.val(def).toInt() : 0;
        int index = 0;
        for (int k = t.firstChild(dd); k >= 0; k = t.next(k))
            if (t.is(k, "listEntry") && index++ == pick) *formText = t.attr(k, "val");
    }
}

} // namespace

// The shapes anchored to a paragraph are written between two marks (U+0001 and U+0002, which no text has) where their runs were, and taken out to the paragraph's start by this.
static QByteArray takeAnchoredToParagraph(QByteArray *xml)
{
    if (!xml->contains('\x01')) return QByteArray();
    QByteArray taken, kept;
    qsizetype at = 0;
    for (;;) {
        const qsizetype open = xml->indexOf('\x01', at), close = open < 0 ? -1 : xml->indexOf('\x02', open);
        if (open < 0 || close < 0) break;
        kept += xml->mid(at, open - at);
        taken += xml->mid(open + 1, close - open - 1);
        at = close + 1;
    }
    kept += xml->mid(at);
    *xml = kept;
    return taken;
}

struct Writer::ParaCtx {
    QByteArray xml;
    QString plain;
    bool lastSpace = true;
    bool pageBreak = false;          // a page break was met: what follows begins a page
    bool firstHasBreak = false;
    bool trailingBreak = false;      // the paragraph ends with a page break (nothing follows it in the paragraph)
    QVector<QPair<QByteArray, bool>> fragments;   // paragraphs made by page breaks inside: their content and whether each begins a page
    struct Field {
        QString instr;
        bool result = false;
        QByteArray savedXml;
        QString savedPlain;
        int form = 0;               // a form field of the older kind: 1 check box, 2 text, 3 drop-down list
        bool checked = false;
        QString formText;           // what such a field shows when its result has nothing
    };
    QVector<Field> fields;
    int skippedFields = 0;           // fields opened past the limit: their ends are not matched to any open field
    bool inNote = false;
    int depth = 0;
    int pendingSpaces = 0;
    bool hasContent = false;
};

// ---- blocks

bool Writer::dropCapPair(const wml::XmlTree &t, int p, DropCapPair *out)
{
    const int pPr = t.child(p, "pPr");
    const int frame = pPr >= 0 ? t.child(pPr, "framePr") : -1;
    if (frame < 0 || t.attr(frame, "dropCap") != QLatin1String("drop")) return false;   // (a drop cap in the margin has no place in the format)
    int next = t.next(p);
    if (next < 0 || !t.is(next, "p")) return false;
    const int nextPr = t.child(next, "pPr");
    const int nextFrame = nextPr >= 0 ? t.child(nextPr, "framePr") : -1;
    if (nextFrame >= 0 && t.attr(nextFrame, "dropCap") != QLatin1String("none") && !t.attr(nextFrame, "dropCap").isEmpty()) return false;
    DropCapPair d;
    d.next = next;
    // What the paragraph has besides the frame must be something the paragraph that takes the letters can have too: a mark that is a tracked change, a change of the paragraph's look, a section, or a look of its own would be lost.
    const QString nextStyle = [&] {
        const int ps = nextPr >= 0 ? t.child(nextPr, "pStyle") : -1;
        return ps >= 0 ? t.val(ps) : QString();
    }();
    for (int c = t.firstChild(pPr); c >= 0; c = t.next(c)) {
        if (t.is(c, "framePr") || t.is(c, "keepNext") || t.is(c, "spacing") || t.is(c, "textAlignment")) continue;
        if (t.is(c, "pStyle") && (t.val(c).isEmpty() || t.val(c) == nextStyle)) continue;
        if (t.is(c, "pageBreakBefore")) {
            d.breakBefore = t.val(c) != QLatin1String("0") && t.val(c) != QLatin1String("false");
            continue;
        }
        if (t.is(c, "rPr")) {
            bool tracked = false;
            for (int k = t.firstChild(c); k >= 0; k = t.next(k)) tracked = tracked || t.is(k, "ins") || t.is(k, "del") || t.is(k, "moveFrom") || t.is(k, "moveTo");
            if (!tracked) continue;
        }
        return false;
    }
    for (int c = t.firstChild(p); c >= 0; c = t.next(c)) {
        if (t.is(c, "pPr")) continue;
        if (!t.is(c, "r")) return false;
        for (int k = t.firstChild(c); k >= 0; k = t.next(k)) {
            if (t.is(k, "rPr")) {
                if (d.rPr < 0) d.rPr = k;
            } else if (t.is(k, "t")) d.letters += t.text(k);
            else return false;
        }
        if (d.letters.size() > 4 * kMostDropCapLetters) return false;
    }
    for (const QChar ch : std::as_const(d.letters))
        if (ch.isSpace() || ch.category() == QChar::Other_Control) return false;
    const int count = dropCapCharacters(d.letters);
    if (count < 1 || count > kMostDropCapLetters) return false;
    d.characters = count;
    d.lines = std::clamp(t.attr(frame, "lines").toInt(), 1, kMostDropCapLines);
    d.hSpace = std::clamp<qint64>(t.attr(frame, "hSpace").toLongLong(), 0, 31680);
    *out = d;
    return true;
}

void Writer::closeLists(ListCtx *lc)
{
    if (!lc || lc->depth == 0) return;
    while (lc->depth > 0) {
        *lc->out += "</text:list-item></text:list>";
        --lc->depth;
    }
    lc->numId = 0;
}

void Writer::emitBlocks(const T &t, int parent, QByteArray *out, int depth, bool body)
{
    if (parent < 0) return;
    if (depth > kMaxNesting) {
        left(QCoreApplication::translate("odt", "content nested too deeply"));
        return;
    }
    ListCtx lc;
    lc.out = out;
    int previous = -1;
    for (int c = t.firstChild(parent); c >= 0; c = t.next(c)) {
        m_tableJoined = previous >= 0 && t.is(previous, "tbl") && t.is(c, "tbl");
        DropCapPair letters;
        if (t.is(c, "p") && dropCapPair(t, c, &letters)) {
            // A list item that begins with a drop cap reads back as an ordinary paragraph, so it is not made: the letters stay a paragraph of their own, and are named.
            const int nextPr = t.child(letters.next, "pPr"), nextStyle = nextPr >= 0 ? t.child(nextPr, "pStyle") : -1;
            int numId = -1;
            numLevelOf(t, nextPr, &numId, nextStyle >= 0 ? t.val(nextStyle) : QString());
            if (numId > 0 && m_numDefs.contains(numId)) left(QCoreApplication::translate("odt", "drop caps (the first letters are saved as a paragraph of their own)"));
            else {
                // (its letters are written at the start of the paragraph after it, which has the drop cap)
                m_dropCap = letters;
                previous = c;
                continue;
            }
        }
        emitBlock(t, c, out, &lc, depth, body);
        previous = c;
    }
    m_tableJoined = false;
    closeLists(&lc);
}

void Writer::emitBlock(const T &t, int n, QByteArray *out, ListCtx *lc, int depth, bool body)
{
    if (t.is(n, "p")) emitParagraph(t, n, out, lc, depth, body);
    else if (t.is(n, "tbl")) {
        closeLists(lc);
        emitTable(t, n, out, depth, body);
    } else if (t.is(n, "sdt")) {
        const int content = t.child(n, "sdtContent");
        left(QCoreApplication::translate("odt", "content controls (the text in them is kept)"));
        leftOfControl(t, n);
        if (content >= 0)
            for (int c = t.firstChild(content); c >= 0; c = t.next(c)) emitBlock(t, c, out, lc, depth, body);
    } else if (t.is(n, "ins") || t.is(n, "moveTo") || t.is(n, "customXml") || t.is(n, "smartTag")) {
        for (int c = t.firstChild(n); c >= 0; c = t.next(c)) emitBlock(t, c, out, lc, depth, body);
    } else if (t.is(n, "bookmarkStart")) {
        const QString name = t.attr(n, "name");
        if (!name.isEmpty()) {
            m_bookmarkNames.insert(t.attr(n, "id").toInt(), name);
            m_pendingBookmarks += "<text:bookmark-start text:name=\"" + esc(name) + "\"/>";
        }
    } else if (t.is(n, "bookmarkEnd")) {
        const int id = t.attr(n, "id").toInt();
        if (m_bookmarkNames.contains(id)) m_pendingBookmarks += "<text:bookmark-end text:name=\"" + esc(m_bookmarkNames.value(id)) + "\"/>";
    }
}

namespace {

// A paragraph's field activity: how many fields it opens and closes, and whether the first is a table of contents.
void scanFields(const wml::XmlTree &t, int n, int *depth, int *net, bool *startsToc, QString *instr, QString *top, int level)
{
    if (level > 24) return;
    for (int c = t.firstChild(n); c >= 0; c = t.next(c)) {
        if (t.is(c, "fldChar")) {
            const QString type = t.attr(c, "fldCharType");
            if (type == QLatin1String("begin")) {
                if (*depth == 0) top->clear();
                ++*depth;
                ++*net;
            } else if (type == QLatin1String("end")) {
                if (*depth > 0) --*depth;
                --*net;
            }
        } else if (t.is(c, "instrText")) {
            if (*depth == 1) *top += t.text(c);
        } else if (t.is(c, "fldSimple")) {
        } else if (t.is(c, "r") || t.is(c, "hyperlink") || t.is(c, "ins") || t.is(c, "sdt") || t.is(c, "sdtContent") || t.is(c, "smartTag")) {
            scanFields(t, c, depth, net, startsToc, instr, top, level + 1);
        }
        if (*depth == 1 && instr->isEmpty() && !top->isEmpty() && t.is(c, "r")) {
            // (The first field's instruction, as far as it has been read.)
            if (top->trimmed().startsWith(QLatin1String("TOC"))) {
                *startsToc = true;
                *instr = *top;
            }
        }
    }
}

} // namespace

int Writer::tocDepthOf(const T &t, int p, bool *startsToc, QString *instr) const
{
    int depth = 0, net = 0;
    QString top;
    *startsToc = false;
    instr->clear();
    scanFields(t, p, &depth, &net, startsToc, instr, &top, 0);
    return net;
}

int Writer::numLevelOf(const T &t, int pPr, int *numId, QString pStyle) const
{
    // The numbering of a paragraph: its own, else its style's (or a style it is based on).
    int level = -1;
    *numId = -1;
    if (pPr >= 0) {
        const int np = t.child(pPr, "numPr");
        if (np >= 0) {
            const int il = t.child(np, "ilvl"), id = t.child(np, "numId");
            if (id >= 0) *numId = t.val(id).toInt();
            if (il >= 0) level = t.val(il).toInt();
        }
    }
    if (*numId < 0 && m_styles) {
        // The style chain.
        QString id = pStyle.isEmpty() ? m_defaultParaStyle : pStyle;
        for (int guard = 0; guard < kMaxStyleChain && !id.isEmpty(); ++guard) {
            const auto it = m_dstyles.constFind(id);
            if (it == m_dstyles.constEnd()) break;
            const int sp = m_styles->child(it->node, "pPr");
            if (sp >= 0) {
                const int np = m_styles->child(sp, "numPr");
                if (np >= 0) {
                    const int idn = m_styles->child(np, "numId"), il = m_styles->child(np, "ilvl");
                    if (idn >= 0 && *numId < 0) *numId = m_styles->val(idn).toInt();
                    if (il >= 0 && level < 0) level = m_styles->val(il).toInt();
                    if (*numId >= 0) break;
                }
            }
            id = it->basedOn;
        }
    }
    return level < 0 ? 0 : std::min(level, 8);
}

namespace {

// A blank that ends a paragraph is a counted blank: the format drops a plain one there, as it drops one at the start.
void keepTrailingBlank(QByteArray *xml)
{
    qsizetype i = xml->size();
    while (i > 0 && (*xml)[i - 1] == '>') {
        const qsizetype open = xml->lastIndexOf('<', i - 1);
        if (open < 0 || open + 1 >= i || (*xml)[open + 1] != '/') break;   // (only closing tags are stepped over)
        i = open;
    }
    if (i > 0 && (*xml)[i - 1] == ' ') xml->replace(i - 1, 1, "<text:s/>");
}

} // namespace

void Writer::emitParagraph(const T &t, int p, QByteArray *out, ListCtx *lc, int depth, bool body)
{
    const int pPr = t.child(p, "pPr");
    QString pStyle;
    if (pPr >= 0) {
        const int ps = t.child(pPr, "pStyle");
        if (ps >= 0) pStyle = t.val(ps);
    }
    QString odfStyle = QStringLiteral("Standard");
    if (!pStyle.isEmpty() && m_dstyles.contains(pStyle)) odfStyle = m_dstyles[pStyle].odfName;
    else if (pStyle.isEmpty() && !m_defaultParaStyle.isEmpty() && m_dstyles.contains(m_defaultParaStyle)) odfStyle = m_dstyles[m_defaultParaStyle].odfName;
    // The table of contents a field holds.
    const bool atBody = body && depth == 0;
    bool openedToc = false;
    if (atBody) {
        bool starts = false;
        QString instr;
        const int delta = tocDepthOf(t, p, &starts, &instr);
        if (!m_inToc && starts && delta > 0) {
            closeLists(lc);
            int levels = 3;
            static const QRegularExpression re(QStringLiteral("\\\\o\\s+\"(\\d)-(\\d)\""));
            const auto m = re.match(instr);
            if (m.hasMatch()) levels = m.captured(2).toInt();
            *out += "<text:table-of-content text:protected=\"false\" text:name=\"Table of Contents" + num(++m_sectionCount) + "\"><text:table-of-content-source text:outline-level=\"" + num(levels) +
                    "\"><text:index-title-template text:style-name=\"Contents_20_Heading\"/></text:table-of-content-source><text:index-body>";
            m_inToc = true;
            m_tocDepth = delta;
            openedToc = true;
        } else if (m_inToc) m_tocDepth += delta;
    }
    // Numbering.
    int numId = -1;
    const int level = numLevelOf(t, pPr, &numId, pStyle);
    bool inList = numId > 0 && m_numDefs.contains(numId) && !m_inToc;
    // Section: the paragraph that begins one.
    QString master;
    bool startsInline = false;
    if (atBody) {
        if (m_sectionIndex < m_sections.size() && m_pendingMaster != QLatin1String("-")) {
            master = m_pendingMaster;
        }
        Q_UNUSED(startsInline);
    }
    // The paragraph's own properties.
    bool breakBefore = false;
    QByteArray tabs;
    int outline = 0;
    QByteArray hyphenation;
    const QByteArray pAttrs = paragraphAttrs(t, pPr, false, &breakBefore, &tabs, &outline, &hyphenation);
    // Heading: an outline level (of its style, up the chain) that is the paragraph's.
    int styleOutline = 0;
    {
        QString id = pStyle.isEmpty() ? m_defaultParaStyle : pStyle;
        for (int guard = 0; guard < kMaxStyleChain && !id.isEmpty() && styleOutline == 0; ++guard) {
            const auto it = m_dstyles.constFind(id);
            if (it == m_dstyles.constEnd() || !m_styles) break;
            const int sp = m_styles->child(it->node, "pPr");
            const int ol = sp >= 0 ? m_styles->child(sp, "outlineLvl") : -1;
            if (ol >= 0) styleOutline = m_styles->val(ol).toInt() + 1;
            id = it->basedOn;
        }
    }
    const int headingLevel = outline > 0 ? outline : styleOutline;
    const bool heading = headingLevel >= 1 && headingLevel <= 9 && !m_inToc;
    // Its content.
    ParaCtx pc;
    pc.depth = depth;
    pc.inNote = m_inNote;
    pc.xml = m_pendingBookmarks;
    const qsizetype pendingSize = m_pendingBookmarks.size();
    m_pendingBookmarks.clear();
    emitInline(t, p, &pc, 0);
    // Fields left open at the end of the paragraph keep what they hold.
    QVector<bool> carried;
    while (!pc.fields.isEmpty()) {
        const auto f = pc.fields.takeLast();
        carried.prepend(!f.result);
        pc.xml = f.savedXml + pc.xml;
        pc.plain = f.savedPlain + pc.plain;
    }
    m_codeAcross += carried;
    // The shapes anchored to the paragraph were marked where their runs were: the standard has them at the start of the paragraph's content (section 19.759), so they are taken from there.
    QByteArray atStart = takeAnchoredToParagraph(&pc.xml);
    for (auto &fragment : pc.fragments) atStart += takeAnchoredToParagraph(&fragment.first);
    keepTrailingBlank(&pc.xml);
    if (pc.fragments.isEmpty() || !pc.xml.isEmpty()) pc.fragments.push_back({pc.xml, pc.pageBreak});
    else if (pc.pageBreak) {
        // (the break ends this paragraph: what follows begins a page, and the paragraph says it ends with a break so it reads back as it was)
        pc.trailingBreak = true;
    }
    // The letters of a drop cap that this paragraph has.
    DropCapPair dropCap;
    if (m_dropCap.next == p && !pc.fragments.isEmpty()) dropCap = m_dropCap;
    m_dropCap = DropCapPair();
    if (dropCap.next == p) {
        // (a space right after the letters is an ordinary one, not the first of a paragraph's spaces that the format counts)
        // (they come after what was left open from the paragraph before: the end of its tracked change or bookmark is not over them)
        QByteArray &rest = pc.fragments.first().first;
        const qsizetype at = rest.size() >= pendingSize ? pendingSize : 0;
        static const QRegularExpression firstSpaces(QStringLiteral("^<text:s(?: text:c=\"(\\d+)\")?/>"));
        const auto sp = firstSpaces.match(QString::fromLatin1(rest.mid(at, 40)));
        if (sp.hasMatch()) {
            const int count = sp.captured(1).isEmpty() ? 1 : sp.captured(1).toInt();
            rest.replace(at, sp.capturedLength(0), count <= 1 ? QByteArray(" ") : count == 2 ? QByteArray(" <text:s/>") : " <text:s text:c=\"" + num(count - 1) + "\"/>");
        }
        rest.insert(at, esc(dropCap.letters, false));
        if (dropCap.breakBefore) breakBefore = true;
    }
    // (The frames of the tables set at a place, which this paragraph of the text is the one after, not one inside a table or a box: they are anchored to it, before the shapes that are.)
    if (atBody && !m_pendingTableFrames.isEmpty()) {
        atStart.prepend(m_pendingTableFrames);
        m_pendingTableFrames.clear();
    }
    if (!atStart.isEmpty()) pc.fragments.first().first.prepend(atStart);
    bool anyContent = false;
    for (const auto &f : std::as_const(pc.fragments))
        if (!f.first.isEmpty()) anyContent = true;
    const bool carriesSection = atBody && m_sectionOfPara.contains(p);
    // A paragraph that was only a page break gives its break to the next one (which says so, so that it reads back as the paragraph it was).
    if (!anyContent && pc.fragments.size() == 1 && pc.fragments[0].second && !carriesSection) {
        m_breakAlone = m_pendingBreak && m_breakSource == kBreakAlone && atBody ? m_breakAlone + 1 : 1;
        m_pendingBreak = true;
        m_breakSource = atBody ? kBreakAlone : kBreakNone;
        // (Closed lists and the table of contents are still as they were.)
        if (openedToc || m_inToc) {
        } else return;
    }
    // (This format keeps a tracked change of a paragraph's look only as the change of a run's: a region round the whole paragraph would read back as that, and hide the changes of the runs in it.)
    if (pPr >= 0 && t.child(pPr, "pPrChange") >= 0) left(QCoreApplication::translate("odt", "tracked changes to paragraph formatting (saved as they stand now)"));
    // Tracked changes of the paragraph itself: a paragraph mark that was inserted or deleted spans the end of it to the start of the next.
    if (pPr >= 0 && !pc.fragments.isEmpty()) {
        QByteArray opening, closing;
        const int markRPr = t.child(pPr, "rPr");
        const int markIns = markRPr >= 0 ? t.child(markRPr, "ins") : -1, markDel = markRPr >= 0 ? t.child(markRPr, "del") : -1;
        if (markIns >= 0 || markDel >= 0) {
            const QByteArray id = changeRegion(t, markIns >= 0 ? markIns : markDel, markIns >= 0 ? "insertion" : "deletion", markIns < 0);
            if (!id.isEmpty()) {
                closing += "<text:change-start text:change-id=\"" + id + "\"/>";
                m_pendingBookmarks += "<text:change-end text:change-id=\"" + id + "\"/>";
            }
        }
        pc.fragments.first().first.prepend(opening);
        pc.fragments.last().first.append(closing);
    }
    if (!inList) closeLists(lc);
    // The look of the paragraph mark of a paragraph with text (it makes the height of the last line), as the program that made the format keeps it.
    QByteArray markerAttr;
    if (pPr >= 0) {
        const QByteArray mark = textAttrs(t, t.child(pPr, "rPr"));
        if (!mark.isEmpty()) markerAttr = " loext:marker-style-name=\"" + esc(m_sink->make("T", "text", "", "<style:text-properties" + mark + "/>")) + "\"";
    }
    bool first = true;
    int fragmentNumber = 0;
    for (const auto &frag : std::as_const(pc.fragments)) {
        const int carried = first && m_pendingBreak && !breakBefore && !frag.second && master.isEmpty() ? m_breakSource : kBreakNone;   // (its break is the one the paragraph before ended with, or gave it)
        const bool pageBreak = frag.second || (first && (breakBefore || m_pendingBreak));
        if (first && !master.isEmpty()) m_pendingBreak = false;
        QByteArray attrs = " style:parent-style-name=\"" + esc(odfStyle) + "\"";
        QByteArray inner;
        QByteArray pa = pAttrs;
        if (pageBreak && master.isEmpty()) pa += " fo:break-before=\"page\"";
        // (page breaks that were runs of the paragraph, and the page break of the paragraph before: ours, so the paragraphs read back as they were)
        if (frag.second) pa += fragmentNumber == 0 ? " jo:break-start=\"run\"" : " jo:break-start=\"join\"";
        if (carried != kBreakNone) pa += carried == kBreakAlone ? " jo:break-carried=\"alone\"" + (m_breakAlone > 1 ? " jo:break-alone=\"" + num(m_breakAlone) + "\"" : QByteArray()) : " jo:break-carried=\"true\"";
        if (pc.trailingBreak && fragmentNumber == pc.fragments.size() - 1) pa += " jo:break-end=\"run\"";
        if (first && !master.isEmpty()) attrs += " style:master-page-name=\"" + master.toUtf8() + "\"";
        QByteArray dropXml;
        if (first && dropCap.next == p) {
            // (the dropped letters' own look is a text style of the property; the size is the format's own, from the lines)
            static const QRegularExpression sizes(QStringLiteral(" (?:fo:font-size|style:font-size-asian|style:font-size-complex|style:text-position)=\"[^\"]*\""));
            const QByteArray look = QString::fromUtf8(textAttrs(t, dropCap.rPr)).remove(sizes).toUtf8();
            dropXml = "<style:drop-cap style:lines=\"" + num(dropCap.lines) + "\" style:length=\"" + num(dropCap.characters) + "\"";
            if (dropCap.hSpace > 0) dropXml += " style:distance=\"" + QByteArray::number(dropCap.hSpace / 1440.0, 'f', 5) + "in" + "\"";
            if (!look.isEmpty()) dropXml += " style:style-name=\"" + esc(m_sink->make("T", "text", "", "<style:text-properties" + look + "/>")) + "\"";
            dropXml += "/>";
        }
        if (!pa.isEmpty() || !tabs.isEmpty() || !dropXml.isEmpty()) inner = "<style:paragraph-properties" + pa + (tabs.isEmpty() && dropXml.isEmpty() ? "/>" : ">" + tabs + dropXml + "</style:paragraph-properties>");
        // An empty paragraph has the look of its mark (a paragraph with text has the looks of its runs).
        // (A numbered paragraph's label takes the look of the paragraph, not of its runs.)
        QByteArray markAttrs = hyphenation;
        if ((!anyContent || inList) && pPr >= 0) {
            QByteArray mark = textAttrs(t, t.child(pPr, "rPr"));
            if (anyContent) {
                // A label takes the size of the paragraph's mark; the weight and color of the mark are not the text's, and neither is its size unless
                // every run of the paragraph says that size itself (a run that says none has its style's, which the mark may not share).
                const int markRPr = t.child(pPr, "rPr");
                const QString markSize = markRPr >= 0 && t.child(markRPr, "sz") >= 0 ? t.val(t.child(markRPr, "sz")) : QString();
                bool same = !markSize.isEmpty();
                QVector<int> stack{p};
                for (int guard = 0; !stack.isEmpty() && same && guard < 20000; ++guard) {
                    const int r = stack.takeLast();
                    if (t.is(r, "r") && t.child(r, "t") >= 0) {
                        const int rp = t.child(r, "rPr");
                        same = rp >= 0 && t.child(rp, "sz") >= 0 && t.val(t.child(rp, "sz")) == markSize;
                        continue;
                    }
                    if (t.is(r, "pPr")) continue;
                    for (int k = t.firstChild(r); k >= 0; k = t.next(k)) stack.push_back(k);
                }
                QByteArray kept;
                if (same)
                    for (const QByteArray &a : mark.split(' '))
                        if (a.startsWith("fo:font-size=") || a.startsWith("style:font-size-")) kept += " " + a;
                mark = kept;
            }
            markAttrs += mark;
        }
        if (!markAttrs.isEmpty()) inner += "<style:text-properties" + markAttrs + "/>";
        QString styleName = odfStyle;
        if (attrs.size() > 0 && (!inner.isEmpty() || !master.isEmpty() || pageBreak)) styleName = m_sink->make("P", "paragraph", attrs, inner);
        if (first) m_pendingBreak = false;
        // The list it is in.
        if (inList && first) {
            const int want = level + 1;
            if (lc->numId != numId || lc->depth == 0) {
                closeLists(lc);
                const bool cont = m_numsSeen.contains(numId);
                m_numsSeen.insert(numId);
                bool styled = false;
                const QByteArray listName = listNameFor(numId, &styled);
                QByteArray continuing = cont ? " text:continue-numbering=\"true\"" : QByteArray();
                QByteArray listId;
                if (styled) {
                    // (Lists of one list style that go on from the last of the style would count with another list's items: each says which list it goes on from.)
                    if (cont && m_listIdOfNum.contains(numId)) continuing = " text:continue-list=\"" + m_listIdOfNum.value(numId) + "\"";
                    const QByteArray made = "list" + num(++m_listIds);
                    listId = " xml:id=\"" + made + "\"";
                    m_listIdOfNum.insert(numId, made);
                }
                *out += "<text:list text:style-name=\"" + listName + "\"" + listId + continuing + ">";
                *out += "<text:list-item>";
                lc->numId = numId;
                lc->depth = 1;
                while (lc->depth < want) {
                    *out += "<text:list><text:list-item>";
                    ++lc->depth;
                }
            } else {
                while (lc->depth > want) {
                    *out += "</text:list-item></text:list>";
                    --lc->depth;
                }
                if (lc->depth == want) *out += "</text:list-item><text:list-item>";
                while (lc->depth < want) {
                    *out += "<text:list><text:list-item>";
                    ++lc->depth;
                }
            }
        }
        const QByteArray tag = heading ? "text:h" : "text:p";
        *out += "<" + tag + " text:style-name=\"" + esc(styleName) + "\"" + (heading ? " text:outline-level=\"" + num(headingLevel) + "\"" : QByteArray()) + markerAttr;
        *out += frag.first.isEmpty() ? QByteArray("/>") : ">" + frag.first + "</" + tag + ">";
        first = false;
        ++fragmentNumber;
    }
    if (pc.trailingBreak) {
        m_pendingBreak = true;
        m_breakSource = atBody ? kBreakEnded : kBreakNone;
    }
    if (atBody) {
        if (!master.isEmpty()) m_pendingMaster.clear();
        if (m_inToc && !openedToc && m_tocDepth <= 0) {
            closeLists(lc);
            *out += "</text:index-body></text:table-of-content>";
            m_inToc = false;
        } else if (openedToc && m_tocDepth <= 0) {
            *out += "</text:index-body></text:table-of-content>";
            m_inToc = false;
        }
        // The end of a section.
        if (carriesSection) {
            closeLists(lc);
            sectionEnded();
            if (m_sectionWrapperOpen) {
                *out += "</text:section>";
                m_sectionWrapperOpen = false;
            }
            ++m_sectionIndex;
            beginSection(out);
        }
    }
}

// ---- sections in the body

void Writer::collectSections()
{
    const T &t = *m_doc;
    const int body = t.child(t.root(), "body");
    if (body < 0) return;
    // Walks the body's paragraphs (and those in content controls) for the ones that end a section.
    QVector<int> stack{body};
    std::vector<int> order;
    QVector<int> paras;
    struct Frame {
        int parent, next;
    };
    QVector<Frame> frames{{body, t.firstChild(body)}};
    while (!frames.isEmpty()) {
        Frame &f = frames.back();
        if (f.next < 0) {
            frames.pop_back();
            continue;
        }
        const int c = f.next;
        f.next = t.next(c);
        if (t.is(c, "p")) {
            const int pPr = t.child(c, "pPr");
            const int sp = pPr >= 0 ? t.child(pPr, "sectPr") : -1;
            if (sp >= 0) {
                m_sectionOfPara.insert(c, int(m_sections.size()));
                m_sections.push_back(sectionOf(t, sp));
            }
        } else if (t.is(c, "sdt")) {
            const int content = t.child(c, "sdtContent");
            if (content >= 0 && frames.size() < kMaxNesting) frames.push_back(Frame{content, t.firstChild(content)});
        }
    }
    m_sections.push_back(sectionOf(t, t.child(body, "sectPr")));
    // A section that has none of a header's or footer's kinds has the section before's.
    for (int i = 1; i < m_sections.size(); ++i)
        for (int k = 0; k < 3; ++k) {
            if (m_sections[i].headerRef[k].isEmpty()) m_sections[i].headerRef[k] = m_sections[i - 1].headerRef[k];
            if (m_sections[i].footerRef[k].isEmpty()) m_sections[i].footerRef[k] = m_sections[i - 1].footerRef[k];
        }
    // Which sections are a page of their own, and which share the page before's (their columns in a section of the text).
    for (int i = 0; i < m_sections.size(); ++i) {
        SectionInfo &s = m_sections[i];
        bool inlineSection = false;
        if (i > 0 && s.continuous) {
            const SectionInfo &p = m_sections[i - 1];
            inlineSection = s.pageW == p.pageW && s.pageH == p.pageH && s.top == p.top && s.bottom == p.bottom && s.left == p.left && s.right == p.right && s.landscape == p.landscape;
        }
        s.inlineSection = inlineSection;
        s.master = inlineSection ? m_sections[i - 1].master : masterFor(s);
    }
    m_sectionIndex = 0;
    m_pendingMaster = m_sections.isEmpty() ? QString() : m_sections[0].master;
}

void Writer::sectionEnded() {}

void Writer::beginSection(QByteArray *out)
{
    if (m_sectionIndex >= m_sections.size()) return;
    const SectionInfo &s = m_sections[m_sectionIndex];
    if (!s.inlineSection) {
        m_pendingMaster = s.master;
        return;
    }
    m_pendingMaster.clear();
    if (s.columns > 1) {
        const QString style = m_sink->make("Sect", "section", "", "<style:section-properties style:editable=\"false\">" + columnsXml(s) + "</style:section-properties>");
        *out += "<text:section text:style-name=\"" + style.toUtf8() + "\" text:name=\"Section" + num(++m_sectionCount) + "\">";
        m_sectionWrapperOpen = true;
    }
}

// ---- runs and what is in them

void Writer::emitText(ParaCtx *pc, const QString &raw, const QString &span)
{
    Q_UNUSED(span);
    const QString text = xmlSafe(raw);
    QByteArray x;
    QString seg;
    int spaces = 0;
    auto flushSeg = [&] {
        if (!seg.isEmpty()) x += esc(seg, false);
        seg.clear();
    };
    auto flushSpaces = [&] {
        if (spaces > 0) {
            flushSeg();
            x += spaces == 1 ? QByteArray("<text:s/>") : "<text:s text:c=\"" + num(spaces) + "\"/>";
        }
        spaces = 0;
    };
    for (const QChar c : text) {
        if (c == QLatin1Char(' ')) {
            if (!pc->lastSpace) {
                seg += c;
                pc->lastSpace = true;
            } else ++spaces;
        } else if (c == QLatin1Char('\t')) {
            flushSpaces();
            flushSeg();
            x += "<text:tab/>";
            pc->lastSpace = true;
        } else if (c == QLatin1Char('\n') || c == QLatin1Char('\r')) {
            flushSpaces();
            flushSeg();
            x += "<text:line-break/>";
            pc->lastSpace = true;
        } else {
            flushSpaces();
            seg += c;
            pc->lastSpace = false;
        }
    }
    flushSpaces();
    flushSeg();
    pc->xml += x;
    pc->plain += raw;
    if (!x.isEmpty()) pc->hasContent = true;
}

QString Writer::spanFor(const T &t, int rPr, ParaCtx *pc)
{
    Q_UNUSED(pc);
    QString rStyle;
    if (rPr >= 0) {
        const int rs = t.child(rPr, "rStyle");
        if (rs >= 0) rStyle = t.val(rs);
    }
    QString parent;
    if (!rStyle.isEmpty() && m_dstyles.contains(rStyle) && rStyle != m_defaultCharStyle) parent = m_dstyles[rStyle].odfName;
    QByteArray attrs = textAttrs(t, rPr);
    if (!m_cellText.isEmpty()) {
        // (the looks the cell's table style gives the words come under the run's own)
        static const QRegularExpression attribute(QStringLiteral(" ([A-Za-z:-]+)="));
        QSet<QString> own;
        for (auto it = attribute.globalMatch(QString::fromUtf8(attrs)); it.hasNext();) own.insert(it.next().captured(1));
        for (auto it = attribute.globalMatch(QString::fromUtf8(m_cellText)); it.hasNext();) {
            const QRegularExpressionMatch m = it.next();
            if (own.contains(m.captured(1))) continue;
            const qsizetype from = m.capturedStart(0), to = m_cellText.indexOf('"', m.capturedEnd(0) + 1);
            if (to > from) attrs += m_cellText.mid(int(from), int(to - from) + 1);
        }
    }
    if (attrs.isEmpty()) return parent;
    return m_sink->make("T", "text", parent.isEmpty() ? QByteArray() : " style:parent-style-name=\"" + esc(parent) + "\"", "<style:text-properties" + attrs + "/>");
}

void Writer::emitSpan(ParaCtx *pc, const QString &span, const QByteArray &content)
{
    if (content.isEmpty()) return;
    if (span.isEmpty()) pc->xml += content;
    else pc->xml += "<text:span text:style-name=\"" + esc(span) + "\">" + content + "</text:span>";
}

QByteArray Writer::fieldXml(const QString &instrRaw, const QString &resultText, const QByteArray &resultXml, ParaCtx *pc, bool *known)
{
    Q_UNUSED(pc);
    *known = true;
    const QString instr = instrRaw.trimmed();
    static const QRegularExpression tokens(QStringLiteral("\"[^\"]*\"|\\S+"));
    QStringList parts;
    for (auto it = tokens.globalMatch(instr); it.hasNext();) {
        QString p = it.next().captured(0);
        if (p.size() >= 2 && p.startsWith(QLatin1Char('"')) && p.endsWith(QLatin1Char('"'))) p = p.mid(1, p.size() - 2);
        parts << p;
    }
    if (parts.isEmpty()) {
        *known = false;
        return resultXml;
    }
    const QString name = parts[0].toUpper();
    const QByteArray text = esc(resultText, false);
    auto hasSwitch = [&](const char *sw) {
        for (int i = 1; i < parts.size(); ++i)
            if (parts[i].compare(QLatin1String(sw), Qt::CaseInsensitive) == 0) return true;
        return false;
    };
    if (instr.startsWith(QLatin1Char('='))) {
        // A formula: kept as the expression of the field; the number picture, \\# "...", goes in an attribute of ours.
        QString formula = instr.mid(1);
        const int picture = int(formula.indexOf(QLatin1String("\\#")));
        QString numberPicture;
        if (picture >= 0) {
            numberPicture = formula.mid(picture + 2).trimmed();
            if (numberPicture.size() >= 2 && numberPicture.startsWith(QLatin1Char('"')) && numberPicture.endsWith(QLatin1Char('"'))) numberPicture = numberPicture.mid(1, numberPicture.size() - 2);
            formula.truncate(picture);
        }
        formula = formula.trimmed();
        if (formula.isEmpty()) {
            *known = false;
            return resultXml;
        }
        bool numeric = false;
        QString plain = resultText;
        plain.remove(QLatin1Char(',')).remove(QLatin1Char('$')).remove(QLatin1Char(' '));
        const double value = plain.toDouble(&numeric);
        const QByteArray typed = numeric && std::isfinite(value) ? "office:value-type=\"float\" office:value=\"" + QByteArray::number(value, 'g', 15) + "\"" : QByteArray("office:value-type=\"string\" office:string-value=\"") + esc(resultText) + "\"";
        return "<text:expression text:formula=\"of:=" + esc(formula) + "\" text:display=\"value\" " + typed + (numberPicture.isEmpty() ? QByteArray() : " jo:number-picture=\"" + esc(numberPicture) + "\"") + ">" + text + "</text:expression>";
    }
    if (name == QLatin1String("PAGE")) return "<text:page-number text:select-page=\"current\">" + text + "</text:page-number>";
    if (name == QLatin1String("NUMPAGES")) return "<text:page-count>" + text + "</text:page-count>";
    if (name == QLatin1String("NUMWORDS")) return "<text:word-count>" + text + "</text:word-count>";
    if (name == QLatin1String("NUMCHARS")) return "<text:character-count>" + text + "</text:character-count>";
    if (name == QLatin1String("TITLE")) return "<text:title>" + text + "</text:title>";
    if (name == QLatin1String("SUBJECT")) return "<text:subject>" + text + "</text:subject>";
    if (name == QLatin1String("AUTHOR")) return "<text:author-name>" + text + "</text:author-name>";
    if (name == QLatin1String("FILENAME")) return "<text:file-name text:display=\"name\">" + text + "</text:file-name>";
    if ((name == QLatin1String("REF") || name == QLatin1String("PAGEREF") || name == QLatin1String("NOTEREF")) && parts.size() >= 2) {
        const QString bm = parts[1];
        const char *format = name == QLatin1String("PAGEREF") ? "page" : hasSwitch("\\p") ? "direction" : (hasSwitch("\\n") || hasSwitch("\\r") || hasSwitch("\\w")) ? "number" : "text";
        return "<text:bookmark-ref text:reference-format=\"" + QByteArray(format) + "\" text:ref-name=\"" + esc(bm) + "\">" + text + "</text:bookmark-ref>";
    }
    if (name == QLatin1String("SEQ") && parts.size() >= 2) {
        m_sequences.insert(parts[1]);
        return "<text:sequence text:ref-name=\"ref" + esc(parts[1]) + num(++m_bookmarkSeq) + "\" text:name=\"" + esc(parts[1]) + "\" text:formula=\"ooow:" + esc(parts[1]) + "+1\" style:num-format=\"1\">" + text + "</text:sequence>";
    }
    if (name == QLatin1String("MERGEFIELD") && parts.size() >= 2 && !parts[1].startsWith(QLatin1Char('\\')))
        return "<text:database-display text:table-name=\"\" text:table-type=\"table\" text:column-name=\"" + esc(parts[1]) + "\">" + text + "</text:database-display>";
    if (name == QLatin1String("HYPERLINK")) {
        QString target;
        bool anchor = false;
        for (int i = 1; i < parts.size(); ++i) {
            if (parts[i].compare(QLatin1String("\\l"), Qt::CaseInsensitive) == 0) {
                anchor = true;
                if (i + 1 < parts.size()) target = parts[i + 1];
                break;
            }
            if (!parts[i].startsWith(QLatin1Char('\\')) && target.isEmpty()) target = parts[i];
        }
        if (target.isEmpty()) {
            *known = false;
            return resultXml;
        }
        return "<text:a xlink:type=\"simple\" xlink:href=\"" + esc(anchor ? QStringLiteral("#") + target : target) + "\">" + resultXml + "</text:a>";
    }
    *known = false;
    return resultXml;
}

void Writer::fieldEnd(ParaCtx *pc)
{
    if (pc->fields.isEmpty()) return;
    ParaCtx::Field f = pc->fields.takeLast();
    if (f.form == 0) {
        const QString code = f.instr.trimmed();
        f.form = code.startsWith(QLatin1String("FORMCHECKBOX")) ? 1 : code.startsWith(QLatin1String("FORMTEXT")) ? 2 : code.startsWith(QLatin1String("FORMDROPDOWN")) ? 3 : 0;
    }
    bool known = false;
    QByteArray made;
    QString shown = pc->plain;
    if (f.form != 0) {
        // A form field of the older kind: a check box is its sign, the others the text they show.
        QString text = f.form == 1 ? QString(QChar(f.checked ? 0x2611 : 0x2610)) : pc->plain;
        // (A blank result shows the default text where there is one; with none, the blank space is what the field shows.)
        if (f.form != 1 && f.result && text.trimmed().replace(QChar(0xA0), QString()).isEmpty()) {
            if (!f.formText.isEmpty()) text = f.formText;
        } else if (f.form != 1 && !f.result) text = f.formText;
        made = esc(xmlSafe(text), false);
        // (A text the field's result shows as it is keeps the runs that show it, with their fonts and sizes; only a default text or a blank is written as plain text.)
        if (f.form != 1 && f.result && text == pc->plain && !pc->xml.isEmpty() && !text.trimmed().replace(QChar(0xA0), QString()).isEmpty()) made = pc->xml;
        // (A check box is its sign for other programs; ours says it is a check box, so that it is read as one.)
        if (f.form == 1) made = QByteArray("<text:span jo:checkbox=\"") + (f.checked ? "checked" : "unchecked") + "\">" + made + "</text:span>";
        shown = text;
        left(QCoreApplication::translate("odt", "form fields (kept as the text they show)"));
    } else if (f.result || f.instr.isEmpty()) made = fieldXml(f.instr, pc->plain, pc->xml, pc, &known);
    // (A bookmark that begins or ends in the code of a field stays, so that its other end has a mate.)
    if (!f.result) made += bookmarkTagsOf(pc->xml);
    pc->xml = f.savedXml + made;
    pc->plain = f.savedPlain + shown;
    pc->lastSpace = false;
}

QByteArray Writer::imagePart(const QString &rid, QString *href)
{
    const Relationship r = m_pkg.relationship(m_source, rid);
    if (r.id.isEmpty() || r.external) return QByteArray();
    const auto done = m_images.constFind(m_source + QLatin1Char('|') + r.target);
    if (done != m_images.constEnd()) {
        *href = done.value();
        return QByteArray("x");
    }
    if (m_imageCount >= kMaxMadeParts || m_pkg.partSize(r.target) > (qint64(64) << 20)) return QByteArray();
    const QByteArray bytes = m_pkg.part(r.target);
    if (bytes.isEmpty()) return QByteArray();
    QString ext = QFileInfo(r.target).suffix().toLower();
    if (ext.isEmpty() || ext.size() > 5) ext = QStringLiteral("bin");
    *href = QStringLiteral("Pictures/image%1.%2").arg(++m_imageCount).arg(ext);
    m_pictures.push_back({*href, bytes});
    m_images.insert(m_source + QLatin1Char('|') + r.target, *href);
    return QByteArray("x");
}

namespace {
// The most charts one document is written with.
constexpr int kMostChartObjects = 200;
}

QString Writer::chartObject(const QString &rid, qint64 widthEmu, qint64 heightEmu)
{
    const Relationship r = m_pkg.relationship(m_source, rid);
    if (r.id.isEmpty() || r.external) return QString();
    const auto done = m_chartDone.constFind(r.target);
    if (done != m_chartDone.constEnd()) return done.value();
    if (m_chartObjects.size() >= kMostChartObjects) {
        left(QCoreApplication::translate("odt", "charts past the %1 a document may have").arg(kMostChartObjects));
        return QString();
    }
    if (m_pkg.partSize(r.target) > sheet::odschart::kMaxPartBytes) return QString();
    const QByteArray bytes = m_pkg.part(r.target);
    if (bytes.isEmpty()) return QString();
    themeColor(QStringLiteral("dk1"));   // (reads the theme part once)
    Theme theme = defaultTheme();
    if (!m_themeXml.isEmpty()) readTheme(m_themeXml.toUtf8(), &theme);
    Chart chart;
    if (!readChart(bytes, theme, ColorMap(), &chart)) {
        left(QCoreApplication::translate("odt", "charts that could not be read"));
        return QString();
    }
    QStringList notes;
    const QByteArray content = sheet::odschart::chartToOdf(chart, widthEmu, heightEmu, &notes);
    for (const QString &n : std::as_const(notes)) left(n);
    if (content.isEmpty()) return QString();
    const QString dir = QStringLiteral("Object %1").arg(m_chartObjects.size() + m_formulas.size() + m_objectDirs + 1);
    m_chartObjects.push_back({dir, content});
    m_chartDone.insert(r.target, dir);
    return dir;
}

namespace {

QByteArray emuLength(qint64 emu)
{
    return QString::number(double(emu) / 914400.0, 'f', 4).toUtf8() + "in";
}

} // namespace

QByteArray Writer::formulaFrame(const T &t, int math)
{
    if (int(m_formulas.size()) >= kMostMathObjects) return QByteArray();
    QByteArray markup = wml::equationMarkupDeclared(t.raw(math));
    // (the letters' size and color are the document's own w: properties: that prefix is declared with the other, if the equation uses it)
    if (markup.contains("<w:") && !markup.contains("xmlns:w=")) {
        const auto at = markup.indexOf(" xmlns:m=");
        if (at >= 0) markup.insert(at, " xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"");
    }
    const QByteArray content = mathObjectFromOmml(markup);
    if (content.isEmpty() || m_formulaBytes + content.size() > kMostMathObjectBytes) return QByteArray();
    // (as large as it lays out at the size of the letters the equation's own run has, 12 points if it names none, and in its color)
    double em = 12;
    QColor color(Qt::black);
    {
        QVector<int> stack{math};
        for (int guard = 0; !stack.isEmpty() && guard < 400; ++guard) {
            const int n = stack.takeLast();
            if (t.ns(n) == wml::NsW && t.localName(n) == "rPr") {
                if (const int sz = t.child(n, "sz"); sz >= 0) {
                    const double v = t.val(sz).toDouble();
                    if (v >= 2 && v <= 3276) em = std::min(v / 2.0, 400.0);
                }
                if (const int col = t.child(n, "color"); col >= 0) {
                    const QColor c(QStringLiteral("#") + t.val(col));
                    if (c.isValid()) color = c;
                }
                break;
            }
            for (int k = t.firstChild(n); k >= 0; k = t.next(k)) stack.push_back(k);
        }
    }
    const auto shape = wml::equationShapeCached(markup, em);
    if (!shape || !shape->valid()) return QByteArray();
    const double keep = std::min(1.0, 2000.0 / std::max(shape->box.width(), shape->box.height()));
    const double w = std::max(1.0, shape->box.width() * keep), h = std::max(1.0, shape->box.height() * keep);
    // (a picture is at most 4,000 pixels each way: both sides are scaled by the same factor to keep the proportions)
    const double px = std::min({4.0, 4000.0 / w, 4000.0 / h});
    const QByteArray png = wml::equationPng(markup, std::max(1, int(std::lround(w * px))), std::max(1, int(std::lround(h * px))), color);
    if (png.isEmpty()) return QByteArray();
    m_formulaBytes += content.size();
    const QString dir = QStringLiteral("Object %1").arg(m_chartObjects.size() + m_formulas.size() + m_objectDirs + 1);
    m_formulas.push_back({dir, content, png});
    const QString style = m_sink->make("fr", "graphic", " style:parent-style-name=\"Graphics\"",
                                       "<style:graphic-properties style:vertical-pos=\"middle\" style:vertical-rel=\"text\" fo:padding=\"0in\" fo:border=\"none\" style:wrap=\"none\" draw:stroke=\"none\" draw:fill=\"none\"/>");
    const QByteArray width = QString::number(w / 72.0, 'f', 4).toUtf8() + "in", height = QString::number(h / 72.0, 'f', 4).toUtf8() + "in";
    return "<draw:frame draw:style-name=\"" + esc(style) + "\" text:anchor-type=\"as-char\" svg:width=\"" + width + "\" svg:height=\"" + height + "\"><draw:object xlink:href=\"./" + esc(dir) +
           "\" xlink:type=\"simple\" xlink:show=\"embed\" xlink:actuate=\"onLoad\"/><draw:image xlink:href=\"ObjectReplacements/" + esc(dir) + ".png\" xlink:type=\"simple\" xlink:show=\"embed\" xlink:actuate=\"onLoad\"/></draw:frame>";
}

QByteArray Writer::objectFrame(const T &t, int object)
{
    int ole = -1, image = -1, shape = -1;
    QVector<int> stack{object};
    for (int guard = 0; !stack.isEmpty() && guard < 2000; ++guard) {
        const int n = stack.takeLast();
        const QByteArray name = t.localName(n);
        if (name == "OLEObject" && ole < 0) ole = n;
        else if (name == "imagedata" && image < 0) image = n;
        else if (name == "shape" && shape < 0) shape = n;
        for (int k = t.firstChild(n); k >= 0; k = t.next(k)) stack.push_back(k);
    }
    if (ole < 0) return QByteArray();
    const Relationship r = m_pkg.relationship(m_source, t.attr(ole, "id", wml::NsR));
    if (r.id.isEmpty() || r.external || !m_pkg.hasPart(r.target)) return QByteArray();
    // The size: the shape's style says it (width:...pt;height:...pt).
    qint64 cx = 914400, cy = 914400;
    if (shape >= 0) {
        const QString st = t.attrAny(shape, "style");
        static const QRegularExpression w(QStringLiteral("width:([0-9.]+)(pt|in|cm|mm)")), h(QStringLiteral("height:([0-9.]+)(pt|in|cm|mm)"));
        auto toEmu = [](const QRegularExpressionMatch &m) {
            const double v = m.captured(1).toDouble();
            const QString u = m.captured(2);
            return qint64(v * (u == QLatin1String("pt") ? 12700 : u == QLatin1String("in") ? 914400 : u == QLatin1String("cm") ? 360000 : 36000));
        };
        if (const auto m = w.match(st); m.hasMatch()) cx = std::clamp<qint64>(toEmu(m), 9525, qint64(12700) * 3000);
        if (const auto m = h.match(st); m.hasMatch()) cy = std::clamp<qint64>(toEmu(m), 9525, qint64(12700) * 3000);
    }
    const QString key = m_source + QLatin1Char('|') + r.target;
    auto done = m_objectDone.find(key);
    if (done == m_objectDone.end()) {
        // (the count and the bytes are looked at before the part is inflated, and what is found is kept for the frames that name the part again)
        const qint64 size = m_pkg.partSize(r.target);
        QString dir;
        bool folder = false;
        if (size <= 0 || size > ole::limits().objectBytes || !m_objectBudget.fits(size)) {
            if (size > 0 && !m_objectsPastLimit)
                left(QCoreApplication::translate("odt", "embedded objects past the %1 a document may have, or the size they may come to together (kept as their pictures)").arg(ole::limits().objects));
            if (size > 0) m_objectsPastLimit = true;
        } else {
            ++ole::odfObjectTestHooks().objectReads;
            ++ole::odfObjectTestHooks().inflatedParts;
            std::optional<ole::EmbeddedObject> kept = ole::keepObject(t.attrAny(ole, "ProgID"), m_pkg.part(r.target), QByteArray(), cx, cy, m_objectBudget, r.target);
            if (kept) {
                kept->odfForm = ole::odfFormOfName(t.attrAny(ole, "odf"));
                kept->mediaType = kept->odfForm == ole::OdfForm::None ? QString() : t.attrAny(ole, "mediaType");
                const QString candidate = QStringLiteral("Object %1").arg(m_chartObjects.size() + m_formulas.size() + m_objectDirs + 1);
                ole::OdfPartsFailure why = ole::OdfPartsFailure::None;
                const QVector<ole::OdfOutPart> parts = ole::odfPartsOf(*kept, candidate, &why);
                if (!parts.isEmpty()) {
                    dir = candidate;
                    folder = parts.first().path.endsWith(QLatin1Char('/'));
                    ++m_objectDirs;
                    m_objectParts += parts;
                } else if (why != ole::OdfPartsFailure::None) {
                    left(ole::odfPartsFailureNote(why));
                    m_objectsPastLimit = true;   // (said: the plainer note after the frame is not said again)
                }
            }
        }
        done = m_objectDone.insert(key, {dir, folder});
    }
    if (done.value().first.isEmpty()) return QByteArray();
    const QString dir = done.value().first;
    const bool folder = done.value().second;
    QString href;
    if (image >= 0) imagePart(t.attr(image, "id", wml::NsR), &href);
    const QString style = m_sink->make("fr", "graphic", " style:parent-style-name=\"Graphics\"",
                                       "<style:graphic-properties style:vertical-pos=\"top\" style:vertical-rel=\"baseline\" style:horizontal-pos=\"center\" style:horizontal-rel=\"char\" style:wrap=\"none\"/>");
    QByteArray frame = "<draw:frame draw:style-name=\"" + esc(style) + "\" draw:name=\"Object" + num(++m_frameCount) + "\" text:anchor-type=\"as-char\" svg:width=\"" + emuLength(cx) + "\" svg:height=\"" + emuLength(cy) +
                       "\"><draw:" + (folder ? "object" : "object-ole") + " xlink:href=\"./" + esc(dir) + "\" xlink:type=\"simple\" xlink:show=\"embed\" xlink:actuate=\"onLoad\"/>";
    if (!href.isEmpty()) frame += "<draw:image xlink:href=\"" + esc(href) + "\" xlink:type=\"simple\" xlink:show=\"embed\" xlink:actuate=\"onLoad\"/>";
    return frame + "</draw:frame>";
}

namespace {

QByteArray turnTransform(double cx, double cy, double w, double h, double turn, bool flipH, bool flipV);

// Where a shape's anchor and its reference areas allow each other (section 19.759, and the tables of 20.299 and 20.398): a shape set in the line (as-char) is placed against the character and the baseline,
// line, or text; one anchored to a paragraph is placed against the page, the page's text, or the paragraph, and not against a character or a line (those anchor to a character). The first pair a shape
// asks for that the anchor does not allow is replaced by the nearest the anchor does.
void allowedAreas(const QByteArray &anchor, QByteArray *h, QByteArray *v)
{
    auto isOneOf = [](const QByteArray &x, std::initializer_list<const char *> list) {
        for (const char *e : list)
            if (x == e) return true;
        return false;
    };
    if (anchor == "as-char") {
        *h = "char";
        if (!isOneOf(*v, {"baseline", "char", "line", "text"})) *v = "baseline";
        return;
    }
    if (*h == "char" && anchor != "char") *h = "paragraph";
    if (isOneOf(*v, {"baseline", "line", "text"}) || (*v == "char" && anchor != "char")) *v = anchor == "char" ? "char" : "paragraph";
}

} // namespace

QByteArray Writer::drawingXml(const T &t, int drawing, ParaCtx *pc, int depth, bool *paragraphAnchor)
{
    const int wp = t.namespaceId(kNsWp);
    if (wp < 0) return QByteArray();
    int anchor = -1;
    for (int c = t.firstChild(drawing); c >= 0; c = t.next(c))
        if (t.is(c, "inline", wp) || t.is(c, "anchor", wp)) {
            anchor = c;
            break;
        }
    if (anchor < 0) return QByteArray();
    const bool inlineFrame = t.is(anchor, "inline", wp);
    // The size, the name, and what it holds.
    qint64 cx = 914400, cy = 914400;
    QString name, descr;
    QJsonObject barcodeSettings;
    QString barcodeHash;
    int blip = -1, txbx = -1, chartNode = -1;
    int fillBlip = -1;   // a shape's picture fill (kept as the picture when the shape has no form of its own to be written in)
    QString shapePrst;
    {
        const int ext = t.child(anchor, "extent", wp);
        if (ext >= 0) {
            cx = std::max<qint64>(9525, std::min<qint64>(t.attr(ext, "cx").toLongLong(), qint64(914400) * 60));
            cy = std::max<qint64>(9525, std::min<qint64>(t.attr(ext, "cy").toLongLong(), qint64(914400) * 60));
        }
        const int dp = t.child(anchor, "docPr", wp);
        if (dp >= 0) {
            name = t.attr(dp, "name");
            descr = t.attr(dp, "descr");
            // The marker of a barcode of ours (office/barcodemarker.h) is kept in an attribute of the frame.
            if (const int marked = t.namespaceId(kBarcodeNamespace); marked >= 0) {
                QVector<int> inside{dp};
                for (int guard = 0; !inside.isEmpty() && guard < 64 && barcodeSettings.isEmpty(); ++guard) {
                    const int n = inside.takeLast();
                    if (t.is(n, "barcode", marked)) {
                        barcodeSettings = barcodeSettingsFromText(t.attr(n, "settings"));
                        barcodeHash = t.attr(n, "png-sha256");
                    }
                    for (int k = t.firstChild(n); k >= 0; k = t.next(k)) inside.push_back(k);
                }
            }
        }
    }
    {
        QVector<int> stack{anchor};
        int guard = 0;
        while (!stack.isEmpty() && guard++ < 4000 && blip < 0 && txbx < 0 && chartNode < 0) {
            const int n = stack.takeLast();
            if (t.localName(n) == "chart" && t.localName(t.parent(n)) == "graphicData" && !t.attr(n, "id", wml::NsR).isEmpty()) chartNode = n;
            else if (t.localName(n) == "blip" && t.localName(t.parent(n)) == "blipFill" && t.localName(t.parent(t.parent(n))) == "spPr") {   // (a shape's picture fill: written with its fill, not as a picture)
                if (fillBlip < 0) fillBlip = n;
                continue;
            }
            else if (t.localName(n) == "blip" && blip < 0) blip = n;
            else if (t.localName(n) == "txbxContent" && txbx < 0) txbx = n;
            else if (t.localName(n) == "prstGeom" && shapePrst.isEmpty() && t.localName(t.parent(t.parent(n))) == "wsp") shapePrst = t.attr(n, "prst");
            for (int k = t.firstChild(n); k >= 0; k = t.next(k)) stack.push_back(k);
        }
    }
    {
        // (A name the shape library does not have is not written as a shape: it is left out and the person is told.)
        static const QRegularExpression plain(QStringLiteral("^[A-Za-z0-9]{1,40}$"));
        const bool lineKind = shapePrst == QLatin1String("line") || shapePrst.startsWith(QLatin1String("straightConnector")) || shapePrst.startsWith(QLatin1String("bentConnector")) ||
                              shapePrst.startsWith(QLatin1String("curvedConnector"));
        if (!plain.match(shapePrst).hasMatch() || !(lineKind || office::hasPresetGeometry(shapePrst) || !office::shapeForPreset(shapePrst).isEmpty())) shapePrst.clear();
    }
    // A shape's turn, flips, adjustments, and line ends: the turn as the format's transform (below), the ends as its marker styles, the flips and the adjustments as the format has them.
    QByteArray shapeAttrs, geomAttrs, markerAttrs;
    double shapeTurn = 0;      // degrees with the clock, of a custom shape
    bool turnedShape = false;
    QPointF turnAt;            // (points) where its unturned box is, against its reference area
    if (blip < 0 && txbx < 0 && chartNode < 0 && !shapePrst.isEmpty()) {
        int xfrm = -1, prstNode = -1, ln = -1;
        QVector<int> stack{anchor};
        for (int guard = 0; !stack.isEmpty() && guard < 4000; ++guard) {
            const int n = stack.takeLast();
            if (t.localName(n) == "xfrm" && xfrm < 0 && t.localName(t.parent(n)) == "spPr") xfrm = n;
            else if (t.localName(n) == "prstGeom" && prstNode < 0) prstNode = n;
            else if (t.localName(n) == "ln" && ln < 0 && t.localName(t.parent(n)) == "spPr") ln = n;
            for (int k = t.firstChild(n); k >= 0; k = t.next(k)) stack.push_back(k);
        }
        if (xfrm >= 0) {
            const double deg = std::fmod(std::fmod(t.attr(xfrm, "rot").toDouble() / 60000.0, 360.0) + 360.0, 360.0);
            if (deg > 0.0001) {
                shapeTurn = deg;
                turnedShape = true;
            }
            if (t.attr(xfrm, "flipH") == QLatin1String("1") || t.attr(xfrm, "flipH") == QLatin1String("true")) geomAttrs += " draw:mirror-horizontal=\"true\"";
            if (t.attr(xfrm, "flipV") == QLatin1String("1") || t.attr(xfrm, "flipV") == QLatin1String("true")) geomAttrs += " draw:mirror-vertical=\"true\"";
        }
        if (prstNode >= 0) {
            const int av = t.child(prstNode, "avLst", t.ns(prstNode));
            QMap<int, QString> values;   // by the adjustment's number (adj is the first)
            for (int k = av >= 0 ? t.firstChild(av) : -1; k >= 0; k = t.next(k)) {
                const QString name = t.attr(k, "name"), fmla = t.attr(k, "fmla").simplified();
                static const QRegularExpression adjName(QStringLiteral("^adj([0-9]*)$"));
                const QRegularExpressionMatch m = adjName.match(name);
                if (m.hasMatch() && fmla.startsWith(QLatin1String("val "))) values.insert(m.captured(1).isEmpty() ? 1 : m.captured(1).toInt(), fmla.mid(4));
            }
            if (!values.isEmpty()) {
                // (Numbered from one; one a shape does not give is its usual: the first numbers that are missing are written as the number the format calls the usual, 0 here and read back as given.)
                QStringList list;
                for (int i = 1; i <= values.lastKey(); ++i) list << values.value(i, QStringLiteral("0"));
                geomAttrs += " draw:modifiers=\"" + esc(list.join(QLatin1Char(' '))) + "\"";
            }
        }
        if (ln >= 0) {
            const int dash = t.child(ln, "prstDash", t.ns(ln)), head = t.child(ln, "headEnd", t.ns(ln)), tail = t.child(ln, "tailEnd", t.ns(ln));
            if (dash >= 0 && t.attr(dash, "val") != QLatin1String("solid")) shapeAttrs += " jo:dash=\"" + esc(t.attr(dash, "val")) + "\"";
            if (const QString cmpd = t.attr(ln, "cmpd"); !cmpd.isEmpty() && cmpd != QLatin1String("sng")) shapeAttrs += " jo:cmpd=\"" + esc(cmpd) + "\"";   // (the format has no compound line of its own)
            if (head >= 0) markerAttrs += lineEndAttrs("start", t.attr(head, "type"), t.attr(ln, "w").toLongLong());
            if (tail >= 0) markerAttrs += lineEndAttrs("end", t.attr(tail, "type"), t.attr(ln, "w").toLongLong());
        }
    }
    // A shape of one freeform path with no text (an icon) is kept as an ODF path: the path's own numbers, its fill, and its line.
    QByteArray pathD;
    qint64 pathW = 0, pathH = 0;
    QByteArray pathStyle;
    // The color of a fill (the element that holds a color: a solid fill, or one stop of a gradient) as six hex digits: a color of the theme is the color it has in the document's theme, a .odt having no theme colors; empty where it is none.
    auto colorOf = [&](int fill) {
        const int c = fill >= 0 ? t.firstChild(fill) : -1;
        if (c < 0) return QString();
        const QString v = t.attr(c, "val");
        QString hex = t.localName(c) == "schemeClr" ? themeColor(v) : hexColorOrEmpty(v);
        if (hex.isEmpty()) return hex;
        // The color's own changes: luminance (lumMod, lumOff), and tint and shade (toward white, toward black).
        QColor color(QStringLiteral("#") + hex);
        double lumMod = 1, lumOff = 0, tint = 1, shade = 1;
        bool changed = false;
        for (int k = t.firstChild(c); k >= 0; k = t.next(k)) {
            const double amount = t.attr(k, "val").toDouble() / 100000.0;
            const QByteArray name = t.localName(k);
            if (name == "lumMod") lumMod = amount, changed = true;
            else if (name == "lumOff") lumOff = amount, changed = true;
            else if (name == "tint") tint = amount, changed = true;
            else if (name == "shade") shade = amount, changed = true;
        }
        if (changed) {
            float h, sat, l, a;
            color.getHslF(&h, &sat, &l, &a);
            color.setHslF(h < 0 ? 0 : h, sat, std::clamp(double(l) * lumMod + lumOff, 0.0, 1.0), a);
            auto mix = [&](int channel) { return std::clamp(int(std::lround((channel * tint + 255.0 * (1.0 - tint)) * shade)), 0, 255); };
            color = QColor(mix(color.red()), mix(color.green()), mix(color.blue()));
            hex = color.name(QColor::HexRgb).mid(1).toUpper();
        }
        return hex;
    };
    // How solid a fill is, as the format keeps it (draw:opacity): the alpha of the fill's color, as a share; empty for a solid one.
    auto opacityOf = [&](int fill) {
        const int c = fill >= 0 ? t.firstChild(fill) : -1;
        const int alpha = c >= 0 ? t.child(c, "alpha", t.ns(c)) : -1;
        if (alpha < 0) return QByteArray();
        const double share = std::clamp(t.attr(alpha, "val").toDouble() / 1000.0, 0.0, 100.0);
        return share >= 99.999 ? QByteArray() : QByteArray::number(share, 'f', 2) + "%";
    };
    // (The same reading serves the parts of a group of freeform shapes: `root` is the drawing, or one part.)
    auto freeform = [&](int root, QByteArray &pathD, qint64 &pathW, qint64 &pathH, QByteArray &pathStyle) -> bool {
        int geom = -1, shapeProps = -1;
        QVector<int> stack{root};
        for (int guard = 0; !stack.isEmpty() && guard < 4000; ++guard) {
            const int n = stack.takeLast();
            if (t.localName(n) == "custGeom" && geom < 0) geom = n;
            else if (t.localName(n) == "spPr" && shapeProps < 0 && t.ns(t.parent(n)) != wml::NsW) shapeProps = n;
            for (int k = t.firstChild(n); k >= 0; k = t.next(k)) stack.push_back(k);
        }
        auto num = [](qint64 v) { return QByteArray::number(v); };
        const int list = geom >= 0 ? t.child(geom, "pathLst", t.ns(geom)) : -1;
        const int path = list >= 0 ? t.firstChild(list) : -1;
        bool ok = path >= 0 && t.next(path) < 0;
        if (ok) {
            pathW = t.attr(path, "w").toLongLong();
            pathH = t.attr(path, "h").toLongLong();
            ok = pathW > 0 && pathH > 0 && pathW < 2000000000 && pathH < 2000000000;
        }
        int pieces = 0;
        for (int c = ok ? t.firstChild(path) : -1; c >= 0 && ok; c = t.next(c)) {
            if (++pieces > 20000) {
                ok = false;
                break;
            }
            const QByteArray op = t.localName(c);
            const char *letter = op == "moveTo" ? "M" : op == "lnTo" ? "L" : op == "cubicBezTo" ? "C" : op == "close" ? "Z" : nullptr;
            if (!letter) {
                ok = false;
                break;
            }
            pathD += pathD.isEmpty() ? "" : " ";
            pathD += letter;
            for (int pt = t.firstChild(c); pt >= 0; pt = t.next(pt))
                if (t.localName(pt) == "pt") pathD += " " + num(t.attr(pt, "x").toLongLong()) + " " + num(t.attr(pt, "y").toLongLong());
        }
        if (!ok || pathD.isEmpty()) return false;
        QMap<QByteArray, QByteArray> pr{{"draw:fill", "none"}, {"draw:stroke", "none"}};
        for (int k = shapeProps >= 0 ? t.firstChild(shapeProps) : -1; k >= 0; k = t.next(k)) {
            if (t.localName(k) == "blipFill") {
                pictureFillProps(t, k, &pr);
            } else if (t.localName(k) == "solidFill") {
                const QString hex = colorOf(k);
                pr.insert("draw:fill", "solid");
                pr.insert("draw:fill-color", "#" + (hex.isEmpty() ? QByteArray("000000") : hex.toUtf8()));
                if (const QByteArray op = opacityOf(k); !op.isEmpty()) pr.insert("draw:opacity", op);
            } else if (t.localName(k) == "ln" && t.child(k, "noFill", t.ns(k)) < 0) {
                const QString hex = colorOf(t.child(k, "solidFill", t.ns(k)));
                pr.insert("draw:stroke", "solid");
                pr.insert("svg:stroke-color", "#" + (hex.isEmpty() ? QByteArray("000000") : hex.toUtf8()));
                pr.insert("svg:stroke-width", emuLength(std::max<qint64>(1, t.attr(k, "w").toLongLong())));
                if (t.attr(k, "cap") == QLatin1String("rnd")) pr.insert("svg:stroke-linecap", "round");
                if (t.child(k, "round", t.ns(k)) >= 0) pr.insert("draw:stroke-linejoin", "round");
            }
        }
        for (auto it = pr.constBegin(); it != pr.constEnd(); ++it) pathStyle += " " + it.key() + "=\"" + it.value() + "\"";
            return true;
    };
    // A group whose parts are each one freeform shape (a graphic turned into shapes) is kept as an ODF group of paths.
    int pathGroup = -1;
    if (blip < 0 && txbx < 0) {
        QVector<int> stack{anchor};
        for (int guard = 0; !stack.isEmpty() && guard < 4000 && pathGroup < 0; ++guard) {
            const int n = stack.takeLast();
            if (t.localName(n) == "wgp") pathGroup = n;
            else if (n == anchor || t.localName(n) == "graphic" || t.localName(n) == "graphicData")
                for (int k = t.firstChild(n); k >= 0; k = t.next(k)) stack.push_back(k);
        }
        if (pathGroup >= 0) {
            int parts = 0;
            bool all = true;
            for (int k = t.firstChild(pathGroup); k >= 0 && all; k = t.next(k)) {
                if (t.localName(k) != "wsp") continue;
                bool custom = false;
                for (int g = t.firstChild(k); g >= 0; g = t.next(g))
                    if (t.localName(g) == "spPr")
                        for (int q = t.firstChild(g); q >= 0; q = t.next(q)) custom = custom || t.localName(q) == "custGeom";
                all = custom && ++parts <= 20000;
            }
            if (!all || parts == 0) pathGroup = -1;
        }
    }
    if (blip < 0 && txbx < 0 && chartNode < 0 && shapePrst.isEmpty() && pathGroup < 0 && !freeform(anchor, pathD, pathW, pathH, pathStyle)) {
        if (fillBlip >= 0) {
            // (A picture-filled shape with no form to be written in is the picture, as it always was.)
            blip = fillBlip;
            pathD.clear();
        } else {
                left(QCoreApplication::translate("odt", "drawings, shapes, and charts"));
            return QByteArray();
        }
    }
    if (blip < 0 && txbx < 0 && chartNode < 0 && shapePrst.isEmpty() && pathD.isEmpty() && pathGroup < 0) {
        left(QCoreApplication::translate("odt", "drawings, shapes, and charts"));
        return QByteArray();
    }
    // The frame's style: how it is set among the text.
    QByteArray gp;
    QByteArray contour;   // a tight wrap's outline, as the frame holds it
    QByteArray frameAttrs = " draw:name=\"" + esc(name.isEmpty() ? QStringLiteral("Object%1").arg(++m_frameCount) : name) + "\"";
    if (inlineFrame) {
        gp = " style:vertical-pos=\"top\" style:vertical-rel=\"baseline\" style:horizontal-pos=\"center\" style:horizontal-rel=\"char\" fo:margin-left=\"0in\" fo:margin-right=\"0in\" fo:margin-top=\"0in\" fo:margin-bottom=\"0in\" style:wrap=\"none\"";
        frameAttrs += " text:anchor-type=\"as-char\"";
    } else {
        QByteArray xy;
        qint64 offX = 0, offY = 0;
        QString hPos = QStringLiteral("from-left"), vPos = QStringLiteral("from-top"), hRel = QStringLiteral("paragraph"), vRel = QStringLiteral("paragraph");
        for (int c = t.firstChild(anchor); c >= 0; c = t.next(c)) {
            const bool h = t.is(c, "positionH", wp), v = t.is(c, "positionV", wp);
            if (!h && !v) continue;
            const QString from = t.attr(c, "relativeFrom");
            QString align;
            qint64 off = 0;
            for (int k = t.firstChild(c); k >= 0; k = t.next(k)) {
                if (t.is(k, "align", wp)) align = t.text(k).trimmed();
                else if (t.is(k, "posOffset", wp)) off = t.text(k).trimmed().toLongLong();
            }
            if (h) {
                hRel = from == QLatin1String("page") ? QStringLiteral("page") : from == QLatin1String("margin") ? QStringLiteral("page-content") : from == QLatin1String("character") ? QStringLiteral("char") : QStringLiteral("paragraph");
                if (align == QLatin1String("left")) hPos = QStringLiteral("left");
                else if (align == QLatin1String("center")) hPos = QStringLiteral("center");
                else if (align == QLatin1String("right")) hPos = QStringLiteral("right");
                else if (align == QLatin1String("inside")) hPos = QStringLiteral("inside");
                else if (align == QLatin1String("outside")) hPos = QStringLiteral("outside");
                else offX = off;
            } else {
                vRel = from == QLatin1String("page") ? QStringLiteral("page") : from == QLatin1String("margin") ? QStringLiteral("page-content") : from == QLatin1String("line") ? QStringLiteral("line") : QStringLiteral("paragraph");
                if (align == QLatin1String("top")) vPos = QStringLiteral("top");
                else if (align == QLatin1String("center")) vPos = QStringLiteral("middle");
                else if (align == QLatin1String("bottom")) vPos = QStringLiteral("bottom");
                else offY = off;
            }
        }
        QByteArray wrap = "none";
        QByteArray extra;
        for (int c = t.firstChild(anchor); c >= 0; c = t.next(c)) {
            if (t.is(c, "wrapSquare", wp) || t.is(c, "wrapTight", wp) || t.is(c, "wrapThrough", wp)) {
                const QString side = t.attr(c, "wrapText");
                wrap = side == QLatin1String("left") ? "left" : side == QLatin1String("right") ? "right" : side == QLatin1String("largest") ? "biggest" : "parallel";
                if (const QPolygonF outline = wml::readWrapPolygon(t, c); outline.size() >= 3 && !t.is(c, "wrapSquare", wp)) {
                    // (The points are in units of 1/21600 of the frame, in a view box of that size over the frame's own size.)
                    contour = "<draw:contour-polygon svg:width=\"" + emuLength(cx) + "\" svg:height=\"" + emuLength(cy) + "\" svg:viewBox=\"0 0 21600 21600\" draw:points=\"";
                    for (int i = 0; i < outline.size(); ++i)
                        contour += (i ? " " : "") + num(qint64(std::llround(outline[i].x() * 21600.0))) + "," + num(qint64(std::llround(outline[i].y() * 21600.0)));
                    contour += "\"/>";
                    extra += " style:wrap-contour=\"true\"";
                }
            } else if (t.is(c, "wrapTopAndBottom", wp)) wrap = "none";
            else if (t.is(c, "wrapNone", wp)) {
                wrap = "run-through";
                if (t.attr(anchor, "behindDoc") == QLatin1String("1") || t.attr(anchor, "behindDoc") == QLatin1String("true")) extra = " style:run-through=\"background\"";
                else extra = " style:run-through=\"foreground\"";
            }
        }
        auto dist = [&](const char *a) { return emuLength(t.attr(anchor, a).toLongLong()); };
        // A position against a character, or against the line, is a shape anchored to a character (just before it); against anything else, to the paragraph (written at its start).
        QByteArray anchorKind = "paragraph", hArea = hRel.toUtf8(), vArea = vRel.toUtf8();
        if (hArea == "char" || vArea == "line") anchorKind = "char";
        if (vArea == "line") vArea = "char";
        allowedAreas(anchorKind, &hArea, &vArea);
        gp = " style:vertical-pos=\"" + vPos.toUtf8() + "\" style:vertical-rel=\"" + vArea + "\" style:horizontal-pos=\"" + hPos.toUtf8() + "\" style:horizontal-rel=\"" + hArea + "\" style:wrap=\"" + wrap + "\"" + extra +
             " fo:margin-left=\"" + dist("distL") + "\" fo:margin-right=\"" + dist("distR") + "\" fo:margin-top=\"" + dist("distT") + "\" fo:margin-bottom=\"" + dist("distB") + "\"";
        frameAttrs += " text:anchor-type=\"" + anchorKind + "\"";
        // (A turned custom shape is placed by its transform, which holds its place; the other shapes by their place.)
        if (!turnedShape) frameAttrs += " svg:x=\"" + emuLength(offX) + "\" svg:y=\"" + emuLength(offY) + "\"";
        else turnAt = QPointF(double(offX) / 12700.0, double(offY) / 12700.0);
        if (anchorKind == "paragraph" && paragraphAnchor) *paragraphAnchor = true;
        frameAttrs += " draw:z-index=\"" + num(std::max<qint64>(0, std::min<qint64>(t.attr(anchor, "relativeHeight").toLongLong() - 251658240, 100000))) + "\"";
    }
    if (turnedShape) {
        const double w = double(cx) / 12700.0, h = double(cy) / 12700.0;
        shapeAttrs += " draw:transform=\"" + turnTransform(turnAt.x() + w / 2, turnAt.y() + h / 2, w, h, shapeTurn, false, false) + "\"";
    }
    // A picture's cut edges.
    if (blip >= 0) {
        const int fill = t.parent(blip);
        for (int k = t.firstChild(fill); k >= 0; k = t.next(k))
            if (t.localName(k) == "srcRect") {
                auto share = [&](const char *e) { return std::clamp(t.attr(k, e).toDouble() / 100000.0, -1.0, 0.95); };
                const double l = share("l"), tp = share("t"), r = share("r"), b = share("b");
                if (l + r < 0.99 && tp + b < 0.99 && (l != 0 || tp != 0 || r != 0 || b != 0)) {
                    const double w0 = double(cx) / (1.0 - l - r), h0 = double(cy) / (1.0 - tp - b);
                    gp += " fo:clip=\"rect(" + emuLength(qint64(tp * h0)) + ", " + emuLength(qint64(r * w0)) + ", " + emuLength(qint64(b * h0)) + ", " + emuLength(qint64(l * w0)) + ")\"";
                }
            }
    }
    // A picture's shape, border, and effects (what its shape properties hold besides its place): kept as written in an attribute of ours, so that a picture reads back as it was, and the
    // border also as the format's own.
    if (blip >= 0 && (t.raw(blip).contains(office::pictureFxExtensionUri()) || !jp::artisticImgEffectsIn(QString::fromUtf8(t.raw(blip))).isEmpty()))
        left(QCoreApplication::translate("odt", "pictures with sharpen, soften, color temperature, or an artistic effect (saved as the finished picture, and the effect can't be changed or taken off again)"));
    if (blip >= 0) {
        const int pic = t.parent(t.parent(blip));
        int sp = -1;
        for (int k = pic >= 0 ? t.firstChild(pic) : -1; k >= 0; k = t.next(k))
            if (t.localName(k) == "spPr") sp = k;
        QByteArray look;
        for (int k = sp >= 0 ? t.firstChild(sp) : -1; k >= 0; k = t.next(k)) {
            const QByteArray name = t.localName(k);
            if (name == "prstGeom" || name == "ln" || name == "effectLst" || name == "scene3d" || name == "sp3d") look += t.raw(k);
            if (name == "ln" && t.child(k, "noFill", t.ns(k)) < 0) {
                const int sf = t.child(k, "solidFill", t.ns(k));
                const int clr = sf >= 0 ? t.firstChild(sf) : -1;
                const QString hex = clr >= 0 ? hexColorOrEmpty(t.attr(clr, "val")) : QString();
                if (sf >= 0) gp += " draw:stroke=\"solid\" svg:stroke-color=\"#" + (hex.isEmpty() ? QByteArray("000000") : hex.toUtf8()) + "\" svg:stroke-width=\"" + emuLength(std::max<qint64>(6350, t.attr(k, "w").toLongLong())) + "\"";
            }
        }
        if (!look.isEmpty() && look.size() <= 32768) gp += " jo:picture-look=\"" + esc(look) + "\"";
        // A picture is mirrored by the standard's own property (a shape's mirror is its transform's).
        int xf = -1;
        for (int k = sp >= 0 ? t.firstChild(sp) : -1; k >= 0 && xf < 0; k = t.next(k))
            if (t.localName(k) == "xfrm") xf = k;
        if (xf >= 0) {
            auto on = [&](const char *flag) { return t.attr(xf, flag) == QLatin1String("1") || t.attr(xf, flag) == QLatin1String("true"); };
            const bool across = on("flipH"), down = on("flipV");
            if (across || down) gp += " style:mirror=\"" + QByteArray(across ? "horizontal" : "") + (across && down ? " " : "") + (down ? "vertical" : "") + "\"";
        }
    }
    // A text box's padding, fill, and line, from its shape.
    QByteArray boxProps, boxChildren;
    bool growsToFit = false;   // (a text box that says its height is at least what it is: it grows with its text)
    if (txbx >= 0 || (blip < 0 && !shapePrst.isEmpty())) {
        // (One value for each attribute: later ones replace the usual.)
        QMap<QByteArray, QByteArray> pr{{"fo:padding", "0in"}, {"fo:border", "none"}, {"draw:fill", "none"}, {"draw:stroke", "none"}};
        int body = -1, sp = -1;
        QVector<int> stack{anchor};
        for (int guard = 0; !stack.isEmpty() && guard < 4000; ++guard) {
            const int n = stack.takeLast();
            if (t.localName(n) == "bodyPr" && body < 0) body = n;
            else if (t.localName(n) == "spPr" && sp < 0 && t.ns(t.parent(n)) != wml::NsW) sp = n;
            for (int k = t.firstChild(n); k >= 0; k = t.next(k)) stack.push_back(k);
        }
        for (int k = body >= 0 ? t.firstChild(body) : -1; k >= 0; k = t.next(k))
            if (t.localName(k) == "spAutoFit") growsToFit = true;
        if (body >= 0) {
            // (A margin the body does not say is the usual one, not none: 0.1 inch at the sides and 0.05 inch above and below.)
            auto ins = [&](const char *a, qint64 usual) {
                bool have = false;
                const qint64 v = t.attr(body, a).toLongLong(&have);
                return emuLength(have ? std::max<qint64>(0, v) : usual);
            };
            pr.insert("fo:padding-left", ins("lIns", 91440));
            pr.insert("fo:padding-top", ins("tIns", 45720));
            pr.insert("fo:padding-right", ins("rIns", 91440));
            pr.insert("fo:padding-bottom", ins("bIns", 45720));
            // Where the words sit up and down, whether lines break at the sides, and what the box does with words that don't fit.
            const QString anchorAt = t.attr(body, "anchor");
            pr.insert("draw:textarea-vertical-align", anchorAt == QLatin1String("ctr") ? "middle" : anchorAt == QLatin1String("b") ? "bottom" : "top");
            if (t.attr(body, "wrap") == QLatin1String("none")) pr.insert("fo:wrap-option", "no-wrap");
            for (int k = t.firstChild(body); k >= 0; k = t.next(k)) {
                if (t.localName(k) == "normAutofit") pr.insert("style:shrink-to-fit", "true");
                else if (t.localName(k) == "spAutoFit") pr.insert("draw:auto-grow-height", "true");
            }
            // The columns: a child of the style's graphic properties.
            const int cols = std::max(1, std::min(office::kMaxBodyColumns, t.attr(body, "numCol").toInt()));
            if (cols > 1) boxChildren = "<style:columns fo:column-count=\"" + QByteArray::number(cols) + "\" fo:column-gap=\"" + emuLength(std::max<qint64>(0, t.attr(body, "spcCol").toLongLong())) + "\"/>";
        }
        // (The way the words run: the style's writing mode.)
        const TextDirection direction = body >= 0 ? textDirectionFromVert(t.attr(body, "vert")).value_or(TextDirection::Horizontal) : TextDirection::Horizontal;
        if (sp >= 0) {
            for (int k = t.firstChild(sp); k >= 0; k = t.next(k)) {
                // (This kind of file has no place for a shadow, glow, reflection, soft edges, bevel, or turn in space of a shape: it is told, not dropped quietly.)
                bool hasEffect = false;
                if (t.localName(k) == "effectLst") {
                    for (const office::ShapeEffectKind kind : office::shapeEffectKinds())
                        if (kind != office::ShapeEffectKind::Bevel && office::hasShapeEffect(t.raw(k), kind)) hasEffect = true;
                } else if (t.localName(k) == "sp3d") {
                    hasEffect = office::hasShapeEffect(t.raw(k), office::ShapeEffectKind::Bevel);
                } else if (t.localName(k) == "scene3d") {
                    hasEffect = t.raw(k).contains(":rot ");   // (a turn in space; the flat camera has none)
                }
                if (hasEffect)
                    left(QCoreApplication::translate("odt", "shadows, glows, and other effects of shapes and text boxes"));
                if (t.localName(k) == "blipFill") {
                    pictureFillProps(t, k, &pr);
                    continue;
                }
                if (t.localName(k) == "solidFill" || t.localName(k) == "gradFill") {
                    // (a gradient is kept as its first color: the shape's fill has no place for a gradient here)
                    int source = k;
                    if (t.localName(k) == "gradFill") {
                        const int stops = t.child(k, "gsLst", t.ns(k));
                        source = stops >= 0 ? t.firstChild(stops) : -1;
                    }
                    const QString hex = source >= 0 ? colorOf(source) : QString();
                    if (!hex.isEmpty()) {
                        pr.insert("draw:fill", "solid");
                        pr.insert("draw:fill-color", "#" + hex.toUtf8());
                        if (const QByteArray op = opacityOf(source); !op.isEmpty()) pr.insert("draw:opacity", op);
                    }
                } else if (t.localName(k) == "ln" && t.child(k, "noFill", t.ns(k)) < 0) {
                    const int sf = t.child(k, "solidFill", t.ns(k));
                    const QString hex = sf >= 0 ? colorOf(sf) : QString();
                    pr.insert("draw:stroke", "solid");
                    pr.insert("svg:stroke-color", "#" + (hex.isEmpty() ? QByteArray("000000") : hex.toUtf8()));
                    pr.insert("svg:stroke-width", emuLength(std::max<qint64>(6350, t.attr(k, "w").toLongLong())));
                    // The cap, the join, and how see-through the line is: the format's own properties.
                    const QString cap = t.attr(k, "cap");
                    if (cap == QLatin1String("rnd")) pr.insert("svg:stroke-linecap", "round");
                    else if (cap == QLatin1String("sq")) pr.insert("svg:stroke-linecap", "square");
                    if (t.child(k, "round", t.ns(k)) >= 0) pr.insert("draw:stroke-linejoin", "round");
                    else if (t.child(k, "bevel", t.ns(k)) >= 0) pr.insert("draw:stroke-linejoin", "bevel");
                    if (const QByteArray op = opacityOf(sf); !op.isEmpty()) pr.insert("svg:stroke-opacity", op);
                }
            }
        }
        for (auto it = pr.constBegin(); it != pr.constEnd(); ++it) boxProps += " " + it.key() + "=\"" + it.value() + "\"";
        boxProps += markerAttrs;
        boxProps += textDirectionOdfAttributes(direction).toUtf8();
    }
    if (pathGroup >= 0) {
        // A group of freeform parts: each part is a path of its own, set at its place in the group (the group's own place is added to each part's, as the format has no place of its own for a group).
        double baseX = 0, baseY = 0;
        QByteArray groupAttrs = frameAttrs;
        static const QRegularExpression place(QStringLiteral(" svg:([xy])=\"(-?[0-9.]+)in\""));
        const QString attrText = QString::fromLatin1(frameAttrs);
        for (auto it = place.globalMatch(attrText); it.hasNext();) {
            const QRegularExpressionMatch m = it.next();
            (m.captured(1) == QLatin1String("x") ? baseX : baseY) = m.captured(2).toDouble();
            groupAttrs.replace(m.captured(0).toLatin1(), QByteArray());
        }
        auto inches = [](double v) { return QString::number(v, 'f', 4).toLatin1() + "in"; };
        QByteArray parts;
        for (int k = t.firstChild(pathGroup); k >= 0; k = t.next(k)) {
            if (t.localName(k) != "wsp") continue;
            QByteArray d, style;
            qint64 w = 0, h = 0;
            if (!freeform(k, d, w, h, style)) {
                left(QCoreApplication::translate("odt", "drawings, shapes, and charts"));
                return QByteArray();
            }
            qint64 offX = 0, offY = 0, extX = 0, extY = 0;
            for (int g = t.firstChild(k); g >= 0; g = t.next(g)) {
                if (t.localName(g) != "spPr") continue;
                int xfrm = -1, off = -1, ext = -1;
                for (int q = t.firstChild(g); q >= 0 && xfrm < 0; q = t.next(q))
                    if (t.localName(q) == "xfrm") xfrm = q;
                for (int q = xfrm >= 0 ? t.firstChild(xfrm) : -1; q >= 0; q = t.next(q)) {
                    if (t.localName(q) == "off") off = q;
                    else if (t.localName(q) == "ext") ext = q;
                }
                if (off >= 0) {
                    offX = t.attr(off, "x").toLongLong();
                    offY = t.attr(off, "y").toLongLong();
                }
                if (ext >= 0) {
                    extX = std::max<qint64>(1, t.attr(ext, "cx").toLongLong());
                    extY = std::max<qint64>(1, t.attr(ext, "cy").toLongLong());
                }
            }
            if (extX <= 0 || extY <= 0) continue;
            const QString partStyle = m_sink->make("fr", "graphic", QByteArray(), "<style:graphic-properties" + style + "/>");
            parts += "<draw:path draw:style-name=\"" + esc(partStyle) + "\" svg:x=\"" + inches(baseX + double(offX) / 914400.0) + "\" svg:y=\"" + inches(baseY + double(offY) / 914400.0) +
                     "\" svg:width=\"" + emuLength(extX) + "\" svg:height=\"" + emuLength(extY) + "\" svg:viewBox=\"0 0 " + QByteArray::number(w) + " " + QByteArray::number(h) + "\" svg:d=\"" + d + "\"/>";
        }
        const QString groupStyle = m_sink->make("fr", "graphic", QByteArray(), "<style:graphic-properties" + gp + "/>");
        QByteArray group = "<draw:g draw:style-name=\"" + esc(groupStyle) + "\"" + groupAttrs + ">";
        if (!descr.isEmpty()) group += "<svg:desc>" + esc(descr, false) + "</svg:desc>";
        return group + parts + "</draw:g>";
    }
    if (!pathD.isEmpty()) {
        const QString pathStyleName = m_sink->make("fr", "graphic", QByteArray(), "<style:graphic-properties" + gp + pathStyle + "/>");
        QByteArray shape = "<draw:path draw:style-name=\"" + esc(pathStyleName) + "\"" + frameAttrs + " svg:width=\"" + emuLength(cx) + "\" svg:height=\"" + emuLength(cy) + "\" svg:viewBox=\"0 0 " +
                           QByteArray::number(pathW) + " " + QByteArray::number(pathH) + "\" svg:d=\"" + pathD + "\">";
        if (!descr.isEmpty()) shape += "<svg:desc>" + esc(descr, false) + "</svg:desc>";
        // (The contour polygon is for a frame; a shape is wrapped by its own outline, and wrap-contour says so. The points edited by hand are not kept.)
        if (!contour.isEmpty()) left(QCoreApplication::translate("odt", "edited wrap points on shapes"));
        return shape + "</draw:path>";
    }
    if (blip >= 0 && !barcodeSettings.isEmpty()) frameAttrs += " jo:barcode=\"" + esc(barcodeSettingsText(barcodeSettings)) + "\" jo:barcode-sha256=\"" + esc(barcodeHash) + "\"";
    const QString style = m_sink->make("fr", "graphic", " style:parent-style-name=\"" + QByteArray(blip >= 0 || chartNode >= 0 ? "Graphics" : "Frame") + "\"", "<style:graphic-properties" + gp + boxProps + (boxChildren.isEmpty() ? QByteArray("/>") : ">" + boxChildren + "</style:graphic-properties>"));
    QByteArray x = "<draw:frame draw:style-name=\"" + esc(style) + "\"" + frameAttrs + " svg:width=\"" + emuLength(cx) + "\"";
    if (chartNode >= 0) {
        // A chart: an embedded object of its own, as the format keeps one (its numbers and looks in a document of the chart's own).
        const QString dir = chartObject(t.attr(chartNode, "id", wml::NsR), cx, cy);
        if (dir.isEmpty()) {
            left(QCoreApplication::translate("odt", "charts that could not be read"));
            return QByteArray();
        }
        x += " svg:height=\"" + emuLength(cy) + "\"><draw:object xlink:href=\"./" + esc(dir) + "\" xlink:type=\"simple\" xlink:show=\"embed\" xlink:actuate=\"onLoad\"/>";
        if (!descr.isEmpty()) x += "<svg:desc>" + esc(descr, false) + "</svg:desc>";
        return x + contour + "</draw:frame>";
    }
    if (blip < 0 && txbx < 0) {
        // A shape with no words: a custom shape that names its preset (the drawing format's), which other programs read as that shape.
        x = "<draw:custom-shape draw:style-name=\"" + esc(style) + "\"" + frameAttrs + shapeAttrs + " svg:width=\"" + emuLength(cx) + "\" svg:height=\"" + emuLength(cy) +
            "\">";
        // (The description comes before the geometry, as the format's order for a custom shape has it.)
        if (!descr.isEmpty()) x += "<svg:desc>" + esc(descr, false) + "</svg:desc>";
        x += "<draw:enhanced-geometry svg:viewBox=\"0 0 21600 21600\" draw:type=\"ooxml-" + shapePrst.toLatin1() + "\"" + geomAttrs + "/>";
        if (!contour.isEmpty()) left(QCoreApplication::translate("odt", "edited wrap points on shapes"));
        return x + "</draw:custom-shape>";
    }
    if (blip >= 0) {
        QString href;
        QString rid = t.attr(blip, "embed", wml::NsR);
        // A graphic is kept as the SVG that is linked beside its PNG (the PNG is for the programs that can't draw one; this one keeps the picture itself).
        {
            QString svgRid;
            for (int k = t.firstChild(blip); k >= 0 && svgRid.isEmpty(); k = t.next(k))
                for (int ext = t.firstChild(k); ext >= 0 && svgRid.isEmpty(); ext = t.next(ext))
                    for (int m = t.firstChild(ext); m >= 0; m = t.next(m))
                        if (t.localName(m) == "svgBlip") svgRid = t.attr(m, "embed", wml::NsR);
            QString svgHref;
            // (A barcode keeps its PNG: its marker names the fingerprint of it.)
            // (And only an SVG that is one a graphic may be: the same look as when it is put in a document, for the references that go outside it, its size, and what it costs to draw. Else the
            // PNG stays, and the SVG is not taken into the file.)
            const Relationship svgLink = svgRid.isEmpty() ? Relationship() : m_pkg.relationship(m_source, svgRid);
            const bool svgOk = !svgLink.id.isEmpty() && !svgLink.external && svgLink.target.endsWith(QLatin1String(".svg"), Qt::CaseInsensitive) && m_pkg.partSize(svgLink.target) <= svg::kMostGraphicBytes &&
                               svg::vetGraphic(m_pkg.part(svgLink.target)) == svg::Vet::Ok;
            if (barcodeSettings.isEmpty() && svgOk && !imagePart(svgRid, &svgHref).isEmpty() && svgHref.endsWith(QLatin1String(".svg"), Qt::CaseInsensitive)) rid = svgRid;
        }
        if (imagePart(rid, &href).isEmpty()) {
            // (A picture the file links to and does not hold: the image names its address, and the file holds no part for it.)
            href = linkedImageAddress(t.attr(blip, "link", wml::NsR));
            if (href.isEmpty()) {
                left(QCoreApplication::translate("odt", "pictures that can't be read"));
                return QByteArray();
            }
        }
        x += " svg:height=\"" + emuLength(cy) + "\"><draw:image xlink:href=\"" + esc(href) + "\" xlink:type=\"simple\" xlink:show=\"embed\" xlink:actuate=\"onLoad\"/>";
        if (!descr.isEmpty()) x += "<svg:desc>" + esc(descr, false) + "</svg:desc>";
        x += contour + "</draw:frame>";
        return x;
    }
    // A text box: the paragraphs it holds.
    if (pc->depth >= kMaxNesting - 6) return QByteArray();
    QByteArray inner;
    emitBlocks(t, txbx, &inner, pc->depth + 6, false);
    // (Section 19.240: a box that grows with its text says its least height on the text box inside the frame, which then has no height of its own; a box of one height says it on the frame.)
    x += (growsToFit ? QByteArray("><draw:text-box fo:min-height=\"") : QByteArray(" svg:height=\"")) + emuLength(cy) + (growsToFit ? "\">" : "\"><draw:text-box>") + (inner.isEmpty() ? QByteArray("<text:p text:style-name=\"Standard\"/>") : inner) + "</draw:text-box>" + contour + "</draw:frame>";
    Q_UNUSED(depth);
    return x;
}

namespace {

// A length of twips (the file's unit for a table's place) as the format writes it.
QByteArray twipsLength(double twips) { return inchesFromTwips(twips).toUtf8(); }

} // namespace

// The frame that holds a table set at a place: anchored to the paragraph after it, with its position, the distances from the text, and whether it may be over another in its style. `place` is the
// table's w:tblpPr; `table` is the table written as it is in the text. Positions that the standard has (left, center, right, inside, outside; top, middle, bottom; from the page, its text area, or the
// paragraph) are written as it has them; a vertical "inside" or "outside" has none, so its standard form is top or bottom and the frame says the rest in jo:down-spec.
QByteArray Writer::tableFrame(const T &t, int place, const QByteArray &table, qint64 width)
{
    auto at = [&](const char *name) { return t.attr(place, name); };
    auto twips = [&](const char *name, double low, double high) {
        const double v = at(name).toDouble();
        return std::isfinite(v) ? std::clamp(v, low, high) : 0.0;
    };
    constexpr double kMost = 200000;   // twips: 10000 points, as far as the .docx reader takes a table's place (real files use under 2000)
    const QString hFrom = at("horzAnchor"), vFrom = at("vertAnchor");
    const QByteArray hRel = hFrom == QLatin1String("page") ? "page" : hFrom == QLatin1String("margin") ? "page-content" : "paragraph";
    const QByteArray vRel = vFrom == QLatin1String("page") ? "page" : vFrom == QLatin1String("margin") ? "page-content" : "paragraph";
    const QString hSpec = at("tblpXSpec"), vSpec = at("tblpYSpec");
    QByteArray hPos = "from-left", vPos = "from-top", downSpec;
    if (hSpec == QLatin1String("left")) hPos = "left";
    else if (hSpec == QLatin1String("center")) hPos = "center";
    else if (hSpec == QLatin1String("right")) hPos = "right";
    else if (hSpec == QLatin1String("inside")) hPos = "inside";
    else if (hSpec == QLatin1String("outside")) hPos = "outside";
    if (vSpec == QLatin1String("top")) vPos = "top";
    else if (vSpec == QLatin1String("center")) vPos = "middle";
    else if (vSpec == QLatin1String("bottom")) vPos = "bottom";
    else if (vSpec == QLatin1String("inside")) {
        vPos = "top";
        downSpec = "inside";
    } else if (vSpec == QLatin1String("outside")) {
        vPos = "bottom";
        downSpec = "outside";
    }
    const bool hOffset = hPos == "from-left", vOffset = vPos == "from-top";
    const double x = hOffset ? twips("tblpX", -kMost, kMost) : 0, y = vOffset ? twips("tblpY", -kMost, kMost) : 0;
    bool neverOver = false;
    if (const int tb = t.parent(place) >= 0 ? t.child(t.parent(place), "tblOverlap") : -1; tb >= 0) neverOver = t.attr(tb, "val").toLower() == QLatin1String("never");
    const QByteArray gp = " style:vertical-pos=\"" + vPos + "\" style:vertical-rel=\"" + vRel + "\" style:horizontal-pos=\"" + hPos + "\" style:horizontal-rel=\"" + hRel +
                          "\" style:wrap=\"parallel\" fo:margin-left=\"" + twipsLength(twips("leftFromText", 0, kMost)) + "\" fo:margin-right=\"" + twipsLength(twips("rightFromText", 0, kMost)) +
                          "\" fo:margin-top=\"" + twipsLength(twips("topFromText", 0, kMost)) + "\" fo:margin-bottom=\"" + twipsLength(twips("bottomFromText", 0, kMost)) +
                          "\" fo:padding=\"0in\" fo:border=\"none\" draw:fill=\"none\" draw:stroke=\"none\"";
    const QString style = m_sink->make("fr", "graphic", QByteArray(), "<style:graphic-properties" + gp + "/>");
    return "<draw:frame draw:style-name=\"" + esc(style) + "\" draw:name=\"Table frame" + num(++m_frameCount) + "\" jo:table-place=\"1\" text:anchor-type=\"paragraph\"" + (neverOver ? " loext:allow-overlap=\"false\"" : "") + (hOffset ? " svg:x=\"" + twipsLength(x) + "\"" : QByteArray()) +
           (vOffset ? " svg:y=\"" + twipsLength(y) + "\"" : QByteArray()) + " svg:width=\"" + twipsLength(double(std::max<qint64>(20, width))) + "\"" + (downSpec.isEmpty() ? QByteArray() : " jo:down-spec=\"" + downSpec + "\"") +
           "><draw:text-box>" + table + "</draw:text-box></draw:frame>";
}

QString Writer::fillImageName(const QString &href)
{
    const auto it = m_fillImages.constFind(href);
    if (it != m_fillImages.constEnd()) return it.value();
    const QString name = QStringLiteral("FillImage%1").arg(m_fillImages.size() + 1);
    m_fillImages.insert(href, name);
    return name;
}

// A shape's picture fill (the shape properties' blipFill) as the graphic properties of the standard's bitmap fill: the picture stretched over the shape, or repeated, and how solid it is. What the
// format has no property for is told.
void Writer::pictureFillProps(const T &t, int blipFill, QMap<QByteArray, QByteArray> *pr)
{
    const int blip = t.child(blipFill, "blip", t.ns(blipFill));
    QString href;
    if (blip < 0 || imagePart(t.attr(blip, "embed", wml::NsR), &href).isEmpty()) {
        left(QCoreApplication::translate("odt", "pictures that fill shapes and can't be read (the shapes are kept without them)"));
        return;
    }
    auto moved = [&](int node, const char *const *names) {
        for (; *names; ++names)
            if (const QString v = t.attr(node, *names); !v.isEmpty() && v.toLongLong() != 0) return true;
        return false;
    };
    static const char *const edges[] = {"l", "t", "r", "b", nullptr};
    const int tile = t.child(blipFill, "tile", t.ns(blipFill)), cut = t.child(blipFill, "srcRect", t.ns(blipFill)), stretch = t.child(blipFill, "stretch", t.ns(blipFill));
    const int offsets = stretch >= 0 ? t.child(stretch, "fillRect", t.ns(stretch)) : -1;
    bool lost = (cut >= 0 && moved(cut, edges)) || (offsets >= 0 && moved(offsets, edges));
    if (tile >= 0) {
        static const char *const places[] = {"tx", "ty", nullptr};
        lost = lost || moved(tile, places) || (!t.attr(tile, "sx").isEmpty() && t.attr(tile, "sx").toLongLong() != 100000) || (!t.attr(tile, "sy").isEmpty() && t.attr(tile, "sy").toLongLong() != 100000);
    }
    if (lost) left(QCoreApplication::translate("odt", "the crop, offset, and tile size of pictures that fill shapes (the picture is kept, without them)"));
    pr->insert("draw:fill", "bitmap");
    pr->insert("draw:fill-image-name", esc(fillImageName(href)));
    pr->insert("style:repeat", tile >= 0 ? "repeat" : "stretch");
    if (const int alpha = t.child(blip, "alphaModFix", t.ns(blip)); alpha >= 0) {
        // (An amount the shape does not give is the whole: fully solid.)
        bool numeric = false;
        const double amount = t.attr(alpha, "amt").toDouble(&numeric);
        if (numeric && amount < 99999.0) pr->insert("draw:opacity", QByteArray::number(std::clamp(amount / 1000.0, 0.0, 100.0), 'f', 2) + "%");
    }
}

QByteArray Writer::lineEndAttrs(const char *side, const QString &type, qint64 lineWidth)
{
    // (The drawing format's kinds of line end, and the marker style each is written as; sections 20.143 and 20.146 name a marker by its style's name.)
    static const QHash<QString, QByteArray> names = {{QStringLiteral("triangle"), "Triangle"}, {QStringLiteral("stealth"), "Stealth"}, {QStringLiteral("diamond"), "Diamond"},
                                                    {QStringLiteral("oval"), "Oval"}, {QStringLiteral("arrow"), "Open arrow"}};
    const QByteArray name = names.value(type);
    if (name.isEmpty()) return QByteArray();
    m_markersUsed.insert(name);
    const QByteArray s = side;
    const qint64 width = std::clamp<qint64>(lineWidth * 3, 76200, 914400);
    return " draw:marker-" + s + "=\"" + name + "\" draw:marker-" + s + "-width=\"" + emuLength(width) + "\" draw:marker-" + s + "-center=\"false\"";
}

QString Writer::linkedImageAddress(const QString &rid) const
{
    if (rid.isEmpty()) return QString();
    const Relationship r = m_pkg.relationship(m_source, rid);
    if (r.id.isEmpty() || !r.external) return QString();
    QString target = r.target.trimmed();
    if (target.isEmpty() || target.size() > 2048) return QString();
    for (const QChar c : target)
        if (c.unicode() < 0x20 || c.unicode() == 0x7F) return QString();
    // (the standard's reference is an address: a path's backslashes are slashes and its spaces are escaped; an address that has a scheme is kept as it is; a network location, \\host\share, is the
    // file address of that host, file://host/share, so that it is not a path from the root of this computer)
    if (target.startsWith(QLatin1String("\\\\")) && target.size() > 2 && target[2] != QLatin1Char('\\')) target = QStringLiteral("file://") + target.mid(2).replace(QLatin1Char('\\'), QLatin1Char('/')).replace(QLatin1Char(' '), QLatin1String("%20"));
    else if (!target.contains(QLatin1String("://")) && !target.startsWith(QLatin1String("mailto:"))) target.replace(QLatin1Char('\\'), QLatin1Char('/')).replace(QLatin1Char(' '), QLatin1String("%20"));
    return target;
}

namespace {

qint64 pointsEmu(double points)
{
    return std::llround(std::clamp(points, -1.0e6, 1.0e6) * 12700.0);
}

// (A line's ends, like the other places and sizes, are bounded: no line is longer than a page of the most any file has.)
double lineEndPoints(double points)
{
    return std::clamp(points, -12000.0, 12000.0);
}

QByteArray colorAttr(const QString &hex, const char *fallback)
{
    static const QRegularExpression six(QStringLiteral("^[0-9A-Fa-f]{6}$"));
    return six.match(hex).hasMatch() ? "#" + hex.toLower().toLatin1() : QByteArray(fallback);
}

// The file's order numbers of drawn objects: a shape behind the text has a negative one (-251658240 and up, or small ones), one in front is 251658240 and up or small ones; the standard's order is the
// distance above the lowest, so that the order among shapes of one side stays.
qint64 zIndexOf(int z)
{
    qint64 v = z;
    if (v <= -100000) v += 251658240;
    else if (v < 0) v += 100000;
    else if (v >= 251658240) v -= 251658240;
    return std::clamp<qint64>(v, 0, 100000);
}

QByteArray inchesText(double points)
{
    return QByteArray::number(points / 72.0, 'f', 5) + "in";
}

// The standard's transform of a box w by h points (set at its own origin) that is turned `turn` degrees with the clock and mirrored, both about its center, so that its center is at (cx, cy): the mirror
// (a scale), the turn (the standard turns against the clock), and where the turned box's top left goes. The functions apply in the order written.
QByteArray turnTransform(double cx, double cy, double w, double h, double turn, bool flipH, bool flipV)
{
    const double a = turn * M_PI / 180.0, c = std::cos(a), s = std::sin(a);
    const double sx = flipH ? -1 : 1, sy = flipV ? -1 : 1;
    // the center of the box, mirrored and turned about its top left
    const double mx = sx * w / 2, my = sy * h / 2;
    const double rx = c * mx - s * my, ry = s * mx + c * my;
    QByteArray x;
    if (flipH || flipV) x += "scale (" + QByteArray::number(sx, 'f', 0) + " " + QByteArray::number(sy, 'f', 0) + ") ";
    if (std::abs(std::fmod(turn, 360.0)) > 0.0001) x += "rotate (" + QByteArray::number(-a, 'f', 8) + ") ";
    x += "translate (" + inchesText(cx - rx) + " " + inchesText(cy - ry) + ")";
    return x;
}

constexpr qint64 kMostShapeXml = qint64(4) << 20;
constexpr int kMostShapesWritten = 256, kMostGroupDepth = 4;

} // namespace

QByteArray Writer::shapesXml(const T &t, int pict, ParaCtx *pc, const QVector<wml::Shape> &shapes)
{
    Q_UNUSED(pict);
    int written = 0;
    return shapeListXml(t, shapes, 0, pc, 0, &written, false, QByteArray());
}

namespace {

// How a group is anchored: in the line when none of its members has a place of its own; to a character when one is placed against a character or a line; else to the paragraph. Its members are
// anchored as it is (section 10.3.15 gives a member no anchor of its own).
template <class List>
void groupNeeds(const List &members, int depth, bool *floating, bool *charRel)
{
    if (depth > 8) return;
    for (const wml::Shape &m : members) {
        if (m.room) {
            groupNeeds(m.parts, depth + 1, floating, charRel);
        } else if (m.floating) {
            *floating = true;
            if (m.hRel == wml::Shape::Character || m.vRel == wml::Shape::LineOf) *charRel = true;
        }
    }
}

} // namespace

QByteArray Writer::shapeListXml(const T &t, const QVector<wml::Shape> &shapes, int from, ParaCtx *pc, int depth, int *written, bool member, const QByteArray &groupAnchor)
{
    QByteArray out;
    for (int i = from; i < shapes.size(); ++i) {
        const wml::Shape &s = shapes[i];
        if (s.hidden) continue;
        if (*written >= kMostShapesWritten) {
            left(QCoreApplication::translate("odt", "drawings, shapes, and charts"));
            break;
        }
        if (s.room) {
            // A group in the line: the parts it keeps, or (the older form's group) the shapes that follow it, are its members.
            QVector<wml::Shape> members;
            for (const wml::Shape &part : s.parts) members.push_back(part);
            const bool following = members.isEmpty();
            if (following) members = shapes.mid(i + 1);
            if (following) i = int(shapes.size());
            if (members.isEmpty()) continue;
            if (depth >= kMostGroupDepth) {
                left(QCoreApplication::translate("odt", "drawings, shapes, and charts"));
                continue;
            }
            // (Section 19.231: the members' order inside a group is their order in the file, so they are written lowest first; the group has the one order number.)
            std::stable_sort(members.begin(), members.end(), [](const wml::Shape &a, const wml::Shape &b) { return a.behind != b.behind ? a.behind : zIndexOf(a.z) < zIndexOf(b.z); });
            QByteArray kind = groupAnchor;
            if (!member) {
                bool floating = false, charRel = false;
                groupNeeds(members, 0, &floating, &charRel);
                kind = !floating ? "as-char" : charRel ? "char" : "paragraph";
            }
            const QByteArray inner = shapeListXml(t, members, 0, pc, depth + 1, written, true, kind);
            if (inner.isEmpty()) {
                left(QCoreApplication::translate("odt", "drawings, shapes, and charts"));
                continue;
            }
            QByteArray group = "<draw:g draw:name=\"" + esc(QStringLiteral("Group%1").arg(++m_frameCount)) + "\"";
            if (!member) group += " text:anchor-type=\"" + kind + "\" draw:z-index=\"" + num(s.z != 0 ? zIndexOf(s.z) : zIndexOf(members.first().z)) + "\"";
            group += ">" + inner + "</draw:g>";
            out += !member && kind == "paragraph" ? "\x01" + group + "\x02" : group;
            continue;
        }
        bool atParagraph = false;
        const QByteArray one = shapeXml(t, s, pc, depth, member, groupAnchor, &atParagraph);
        if (one.isEmpty()) continue;
        out += atParagraph ? "\x01" + one + "\x02" : one;
        ++*written;
    }
    return out;
}

QByteArray Writer::shapeXml(const T &t, const wml::Shape &source, ParaCtx *pc, int depth, bool member, const QByteArray &groupAnchor, bool *paragraphAnchor)
{
    Q_UNUSED(t);
    wml::Shape s = source;
    // A shape that has no form to be written in (text on a path, a chart, a diagram) is left out, and the notes say so.
    if (!s.pathText.isEmpty() || !s.chartEmbed.isEmpty() || !s.diagramEmbed.isEmpty()) {
        left(QCoreApplication::translate("odt", "drawings, shapes, and charts"));
        return QByteArray();
    }
    // A box or an oval filled with a picture keeps the picture as its bitmap fill (as the newer form's shapes do); one whose picture can't be taken in is that picture, stretched over it. A text box with one is kept without it.
    QString fillHref;
    const bool bitmapFill = !s.fillEmbed.isEmpty() && (s.kind == wml::Shape::Rect || s.kind == wml::Shape::Oval) && !imagePart(s.fillEmbed, &fillHref).isEmpty();
    const bool pictureFill = !bitmapFill && !s.fillEmbed.isEmpty() && (s.kind == wml::Shape::Rect || s.kind == wml::Shape::Oval);
    if (pictureFill) {
        s.embed = s.fillEmbed;
        s.kind = wml::Shape::Picture;
    } else if (!s.fillEmbed.isEmpty() && s.kind == wml::Shape::TextBox)
        left(QCoreApplication::translate("odt", "pictures that fill text boxes (the boxes are kept without them)"));
    // What a position is measured from, and how it is aligned.
    auto relH = [](wml::Shape::Rel r) {
        switch (r) {
        case wml::Shape::Page: return "page";
        case wml::Shape::Margin: case wml::Shape::InsideMargin: case wml::Shape::OutsideMargin: return "page-content";
        case wml::Shape::LeftMargin: return "page-start-margin";
        case wml::Shape::RightMargin: return "page-end-margin";
        case wml::Shape::Character: return "char";
        default: return "paragraph";
        }
    };
    auto relV = [](wml::Shape::Rel r) {
        switch (r) {
        case wml::Shape::Page: return "page";
        case wml::Shape::Margin: case wml::Shape::TopMargin: case wml::Shape::BottomMargin: return "page-content";
        case wml::Shape::LineOf: return "line";
        default: return "paragraph";
        }
    };
    const char *hPos = "from-left", *vPos = "from-top";
    switch (s.hAlign) {
    case wml::Shape::Start: hPos = "left"; break;
    case wml::Shape::Center: hPos = "center"; break;
    case wml::Shape::End: hPos = "right"; break;
    case wml::Shape::Inside: hPos = "inside"; break;
    case wml::Shape::Outside: hPos = "outside"; break;
    default: break;
    }
    switch (s.vAlign) {
    case wml::Shape::Start: vPos = "top"; break;
    case wml::Shape::Center: vPos = "middle"; break;
    case wml::Shape::End: vPos = "bottom"; break;
    default: break;
    }
    QByteArray gp;
    QByteArray where = " draw:name=\"" + esc(QStringLiteral("Object%1").arg(++m_frameCount)) + "\"";
    double left0 = s.left, top0 = s.top, width = s.width, height = s.height;
    const bool isLine = s.kind == wml::Shape::Line;
    double x1 = 0, y1 = 0, x2 = 0, y2 = 0;
    if (isLine) {
        x1 = lineEndPoints(s.left + s.x1);
        y1 = lineEndPoints(s.top + s.y1);
        x2 = lineEndPoints(s.left + s.x2);
        y2 = lineEndPoints(s.top + s.y2);
        left0 = std::min(x1, x2);
        top0 = std::min(y1, y2);
        width = std::abs(x2 - x1);
        height = std::abs(y2 - y1);
    }
    // A picture is mirrored by the standard's own property; the turn, and the mirror of the other shapes, are the transform's. A shape that has a transform is placed by it, which holds its place; a line has its
    // turn and mirror in its ends.
    const bool mirrorByStyle = s.kind == wml::Shape::Picture;
    const bool turned = !isLine && (std::abs(std::fmod(s.rotation, 360.0)) > 0.0001 || ((s.flipH || s.flipV) && !mirrorByStyle));
    QByteArray extra;
    // The anchor: a shape in the line is set as a character; one with a place of its own is anchored to the paragraph (written at its start), or to a character when it is placed against a character or a
    // line; a member is anchored as its group is (sections 19.759, 20.299, 20.398).
    QByteArray kind = member ? groupAnchor : QByteArray(s.floating ? "paragraph" : "as-char");
    if (!member && s.floating && (s.hRel == wml::Shape::Character || s.vRel == wml::Shape::LineOf)) kind = "char";
    if (!member && kind == "paragraph" && paragraphAnchor) *paragraphAnchor = true;
    if (!s.floating) {
        QByteArray hArea = "char", vArea = "baseline";
        allowedAreas(kind, &hArea, &vArea);
        gp = " style:vertical-pos=\"top\" style:vertical-rel=\"" + vArea + "\" style:horizontal-pos=\"center\" style:horizontal-rel=\"" + hArea + "\" style:wrap=\"none\"";
        if (s.behind) gp += " style:run-through=\"background\"";
        where += member ? QByteArray() : QByteArray(" text:anchor-type=\"as-char\"");
        if (isLine) where += " svg:x1=\"0in\" svg:y1=\"0in\" svg:x2=\"" + emuLength(pointsEmu(width)) + "\" svg:y2=\"" + emuLength(pointsEmu(height)) + "\"";
        else if (turned) where += " draw:transform=\"" + turnTransform(width / 2, height / 2, width, height, s.rotation, s.flipH && !mirrorByStyle, s.flipV && !mirrorByStyle) + "\"";
    } else {
        QByteArray wrap = "none";
        // (A shape behind the text is run through, whatever its wrap says: it is under the text, which goes over it.)
        if (s.behind) {
            wrap = "run-through";
            extra = " style:run-through=\"background\"";
        } else {
            switch (s.wrap) {
            case wml::Shape::Square:
            case wml::Shape::Tight:
                wrap = s.side == wml::Shape::SideLeft ? "left" : s.side == wml::Shape::SideRight ? "right" : s.side == wml::Shape::SideLargest ? "biggest" : "parallel";
                break;
            case wml::Shape::TopBottom: wrap = "none"; break;
            default:
                wrap = "run-through";
                extra = " style:run-through=\"foreground\"";
                break;
            }
        }
        auto gap = [&](double v) { return emuLength(pointsEmu(std::clamp(v, 0.0, 1584.0))); };
        QByteArray hArea = relH(s.hRel), vArea = relV(s.vRel);
        if (vArea == "line") vArea = "char";
        allowedAreas(kind, &hArea, &vArea);
        gp = " style:vertical-pos=\"" + QByteArray(vPos) + "\" style:vertical-rel=\"" + vArea + "\" style:horizontal-pos=\"" + hPos + "\" style:horizontal-rel=\"" + hArea + "\" style:wrap=\"" + wrap + "\"" + extra +
             " fo:margin-left=\"" + gap(s.gapLeft) + "\" fo:margin-right=\"" + gap(s.gapRight) + "\" fo:margin-top=\"" + gap(s.gapTop) + "\" fo:margin-bottom=\"" + gap(s.gapBottom) + "\"";
        if (!member) where += " text:anchor-type=\"" + kind + "\"";
        if (isLine) where += " svg:x1=\"" + emuLength(pointsEmu(x1)) + "\" svg:y1=\"" + emuLength(pointsEmu(y1)) + "\" svg:x2=\"" + emuLength(pointsEmu(x2)) + "\" svg:y2=\"" + emuLength(pointsEmu(y2)) + "\"";
        else if (turned) where += " draw:transform=\"" + turnTransform(left0 + width / 2, top0 + height / 2, width, height, s.rotation, s.flipH && !mirrorByStyle, s.flipV && !mirrorByStyle) + "\"";
        else where += " svg:x=\"" + emuLength(pointsEmu(left0)) + "\" svg:y=\"" + emuLength(pointsEmu(top0)) + "\"";
    }
    // (Every shape has its place in the order, the one in the line too; a member of a group has none, its order is its place in the group, section 19.231.)
    if (!member) where += " draw:z-index=\"" + num(zIndexOf(s.z)) + "\"";
    const qint64 cx = std::max<qint64>(0, pointsEmu(width)), cy = std::max<qint64>(0, pointsEmu(height));
    // Fill and line.
    QByteArray look = bitmapFill ? " draw:fill=\"bitmap\" draw:fill-image-name=\"" + esc(fillImageName(fillHref)) + "\" style:repeat=\"stretch\""
                      : s.filled ? " draw:fill=\"solid\" draw:fill-color=\"" + colorAttr(s.fillColor, "#ffffff") + "\"" : QByteArray(" draw:fill=\"none\"");
    look += s.stroked ? " draw:stroke=\"solid\" svg:stroke-color=\"" + colorAttr(s.strokeColor, "#000000") + "\" svg:stroke-width=\"" + emuLength(std::max<qint64>(1, pointsEmu(s.strokeWeight))) + "\"" : QByteArray(" draw:stroke=\"none\"");
    // (A line's ends are the standard's marker styles.)
    if (isLine && s.stroked) {
        if (s.arrowStart) look += lineEndAttrs("start", QStringLiteral("triangle"), pointsEmu(s.strokeWeight));
        if (s.arrowEnd) look += lineEndAttrs("end", QStringLiteral("triangle"), pointsEmu(s.strokeWeight));
    }
    if (s.kind == wml::Shape::Picture) {
        QString href;
        if (s.embed.isEmpty() || imagePart(s.embed, &href).isEmpty()) {
            href = linkedImageAddress(s.embed);
            if (href.isEmpty()) {
                left(QCoreApplication::translate("odt", "pictures that can't be read"));
                return QByteArray();
            }
        }
        QByteArray border = " fo:border=\"none\"";
        if (pictureFill && source.stroked) border = " fo:border=\"" + emuLength(std::max<qint64>(1, pointsEmu(source.strokeWeight))) + " solid " + colorAttr(source.strokeColor, "#000000") + "\"";
        const QByteArray mirror = mirrorByStyle && (s.flipH || s.flipV) ? " style:mirror=\"" + QByteArray(s.flipH ? "horizontal" : "") + (s.flipH && s.flipV ? " " : "") + (s.flipV ? "vertical" : "") + "\"" : QByteArray();
        const QString style = m_sink->make("fr", "graphic", " style:parent-style-name=\"Graphics\"", "<style:graphic-properties" + gp + mirror + " fo:padding=\"0in\"" + border + "/>");
        return "<draw:frame draw:style-name=\"" + esc(style) + "\"" + where + " svg:width=\"" + emuLength(std::max<qint64>(9525, cx)) + "\" svg:height=\"" + emuLength(std::max<qint64>(9525, cy)) +
               "\"><draw:image xlink:href=\"" + esc(href) + "\" xlink:type=\"simple\" xlink:show=\"embed\" xlink:actuate=\"onLoad\"/></draw:frame>";
    }
    if (s.kind == wml::Shape::TextBox) {
        QByteArray inner;
        if (!s.textBox.isEmpty() && pc->depth < kMaxNesting - 6) {
            T box;
            if (box.parse(s.textBox, nullptr)) {
                if (box.root() >= 0) emitBlocks(box, box.root(), &inner, pc->depth + 6, false);
            }
        }
        auto ins = [&](int i) { return emuLength(pointsEmu(std::clamp(s.inset[i], 0.0, 1584.0))); };
        const QString style = m_sink->make("fr", "graphic", " style:parent-style-name=\"Frame\"",
                                           "<style:graphic-properties" + gp + look + " fo:padding-left=\"" + ins(0) + "\" fo:padding-top=\"" + ins(1) + "\" fo:padding-right=\"" + ins(2) + "\" fo:padding-bottom=\"" + ins(3) + "\" fo:border=\"none\"/>");
        return "<draw:frame draw:style-name=\"" + esc(style) + "\"" + where + " svg:width=\"" + emuLength(std::max<qint64>(9525, cx)) + "\" svg:height=\"" + emuLength(std::max<qint64>(9525, cy)) + "\"><draw:text-box>" +
               (inner.isEmpty() ? QByteArray("<text:p text:style-name=\"Standard\"/>") : inner) + "</draw:text-box></draw:frame>";
    }
    const QString style = m_sink->make("gr", "graphic", " style:parent-style-name=\"Frame\"", "<style:graphic-properties" + gp + look + " fo:padding=\"0in\" fo:border=\"none\"/>");
    const QByteArray element = isLine ? "draw:line" : s.kind == wml::Shape::Oval ? "draw:ellipse" : "draw:rect";
    const QByteArray size = isLine ? QByteArray() : " svg:width=\"" + emuLength(cx) + "\" svg:height=\"" + emuLength(cy) + "\"";
    const QByteArray descr = s.alt.isEmpty() ? QByteArray() : "<svg:desc>" + esc(s.alt, false) + "</svg:desc>";
    Q_UNUSED(depth);
    return "<" + element + " draw:style-name=\"" + esc(style) + "\"" + where + size + (descr.isEmpty() ? QByteArray("/>") : ">" + descr + "</" + element + ">");
}

QByteArray Writer::noteXml(const T &t, int ref, bool endnote, int depth, const QString &mark)
{
    Q_UNUSED(t);
    const T *tree = endnote ? m_endnotes : m_footnotes;
    if (!tree) return QByteArray();
    const int id = t.attr(ref, "id").toInt();
    int note = -1;
    for (int c = tree->firstChild(tree->root()); c >= 0; c = tree->next(c))
        if (tree->is(c, endnote ? "endnote" : "footnote") && tree->attr(c, "id").toInt() == id) {
            note = c;
            break;
        }
    if (note < 0) return QByteArray();
    const int count = endnote ? ++m_endnoteCount : ++m_noteCount;
    const QString oldSource = m_source;
    const auto rels = m_pkg.relationshipsOfType(m_main, endnote ? QStringLiteral("/endnotes") : QStringLiteral("/footnotes"));
    if (!rels.isEmpty()) m_source = rels.first().target;
    QByteArray inner;
    m_inNote = true;
    m_stripMark = mark;
    m_stripBlank = false;
    emitBlocks(*tree, note, &inner, depth + 4, false);
    m_stripMark.clear();
    m_stripBlank = false;
    m_inNote = false;
    m_source = oldSource;
    if (inner.isEmpty()) inner = "<text:p text:style-name=\"Standard\"/>";
    return "<text:note text:id=\"" + QByteArray(endnote ? "edn" : "ftn") + num(count) + "\" text:note-class=\"" + (endnote ? "endnote" : "footnote") + "\"><text:note-citation" + (mark.isEmpty() ? QByteArray() : " text:label=\"" + esc(mark) + "\"") + ">" + (mark.isEmpty() ? num(count) : esc(mark, false)) +
           "</text:note-citation><text:note-body>" + inner + "</text:note-body></text:note>";
}

QByteArray Writer::commentThreadAttrs(int comment)
{
    const T &t = *m_comments;
    if (!m_commentExtRead) {
        m_commentExtRead = true;
        const auto extended = m_pkg.relationshipsOfType(m_main, QStringLiteral("/commentsExtended"));
        T ext;
        if (!extended.isEmpty() && m_pkg.hasPart(extended.first().target) && ext.parse(m_pkg.part(extended.first().target), nullptr)) {
            for (int c = t.firstChild(t.root()); c >= 0; c = t.next(c)) {
                if (!t.is(c, "comment")) continue;
                QString last;
                for (int p = t.firstChild(c); p >= 0; p = t.next(p))
                    if (t.is(p, "p") && !t.attrAny(p, "paraId").isEmpty()) last = t.attrAny(p, "paraId");
                if (!last.isEmpty() && !m_commentOfPara.contains(last)) m_commentOfPara.insert(last, t.attr(c, "id").toInt());
            }
            for (int c = ext.firstChild(ext.root()); c >= 0; c = ext.next(c)) {
                if (ext.localName(c) != "commentEx" || m_commentExt.size() >= kMaxMadeParts) continue;
                const QString done = ext.attrAny(c, "done");
                m_commentExt.insert(ext.attrAny(c, "paraId"), {ext.attrAny(c, "paraIdParent"), odfthread::isResolved(done)});
            }
        }
    }
    if (m_commentExt.isEmpty()) return QByteArray();
    QString last;
    for (int p = t.firstChild(comment); p >= 0; p = t.next(p))
        if (t.is(p, "p") && !t.attrAny(p, "paraId").isEmpty()) last = t.attrAny(p, "paraId");
    const auto it = m_commentExt.constFind(last);
    if (it == m_commentExt.constEnd()) return QByteArray();
    const auto parent = m_commentOfPara.constFind(it->parentPara);
    const QString name = parent == m_commentOfPara.constEnd() || it->parentPara == last ? QString() : QStringLiteral("cmt") + QString::number(parent.value());
    return odfthread::attributes(name, it->done).toUtf8();
}

QByteArray Writer::commentStart(int id)
{
    if (!m_comments) return QByteArray();
    const T &t = *m_comments;
    int comment = -1;
    for (int c = t.firstChild(t.root()); c >= 0; c = t.next(c))
        if (t.is(c, "comment") && t.attr(c, "id").toInt() == id) {
            comment = c;
            break;
        }
    if (comment < 0 || m_commentsStarted.contains(QString::number(id))) return QByteArray();
    m_commentsStarted.insert(QString::number(id));
    QString date = t.attr(comment, "date");
    if (date.endsWith(QLatin1Char('Z'))) date.chop(1);
    const QString oldSource = m_source;
    const auto rels = m_pkg.relationshipsOfType(m_main, QStringLiteral("/comments"));
    if (!rels.isEmpty()) m_source = rels.first().target;
    QByteArray inner;
    emitBlocks(t, comment, &inner, kMaxNesting - 8, false);
    m_source = oldSource;
    return "<office:annotation office:name=\"cmt" + num(id) + "\"" + commentThreadAttrs(comment) + "><dc:creator>" + esc(t.attr(comment, "author"), false) + "</dc:creator>" + (date.isEmpty() ? QByteArray() : "<dc:date>" + esc(date, false) + "</dc:date>") +
           (t.attr(comment, "initials").isEmpty() ? QByteArray() : "<meta:creator-initials>" + esc(t.attr(comment, "initials"), false) + "</meta:creator-initials>") + inner + "</office:annotation>";
}

void Writer::emitRun(const T &t, int run, ParaCtx *pc, int depth)
{
    const int rPr = t.child(run, "rPr");
    const QString span = spanFor(t, rPr, pc);
    // (The text and marks of the run, made into one span.)
    qsizetype start = pc->xml.size();
    bool spanned = true;
    int markText = -1;   // the child of the run that is the mark of the note the reference before it says follows (the citation has it)
    for (int c = t.firstChild(run); c >= 0; c = t.next(c)) {
        if (c == markText) continue;
        const QByteArray name = t.localName(c);
        if (!pc->fields.isEmpty() && !pc->fields.last().result && name != "fldChar" && name != "instrText" && name != "delInstrText") continue;
        if (name == "t" || name == "delText") {
            QString text = t.text(c);
            if (!m_stripMark.isEmpty()) {
                if (text.startsWith(m_stripMark)) {
                    text = text.mid(m_stripMark.size());
                    m_stripBlank = true;
                }
                m_stripMark.clear();
            }
            if (m_stripBlank && !text.isEmpty()) {
                m_stripBlank = false;
                if (text.startsWith(QLatin1Char(' '))) text = text.mid(1);
            }
            if (!text.isEmpty()) emitText(pc, text, span);
        } else if (name == "footnoteRef" || name == "endnoteRef") {
            // (The note's number is the citation's; the blank that follows it is made again where the note is read, so it is not written twice.)
            if (m_inNote && m_stripMark.isEmpty()) m_stripBlank = true;
        } else if (name == "tab" || name == "ptab") {
            pc->xml += "<text:tab/>";
            pc->lastSpace = true;
            pc->plain += QLatin1Char('\t');
            pc->hasContent = true;
        } else if (name == "br") {
            const QString type = t.attr(c, "type");
            if (type == QLatin1String("page")) {
                // A page break ends the paragraph so far; what follows begins a page.
                if (!pc->fields.isEmpty()) continue;
                const QByteArray content = pc->xml.mid(start);
                const QByteArray all = pc->xml.left(start) + (span.isEmpty() || content.isEmpty() ? content : "<text:span text:style-name=\"" + esc(span) + "\">" + content + "</text:span>");
                pc->xml.clear();
                start = 0;
                if (!all.isEmpty() || !pc->fragments.isEmpty() || pc->hasContent) pc->fragments.push_back({all, pc->pageBreak || pc->firstHasBreak});
                else pc->firstHasBreak = true;
                pc->pageBreak = true;
                pc->hasContent = false;
                pc->lastSpace = true;
                spanned = false;
                // (the span is applied to what is left of the run)
            } else if (type == QLatin1String("column")) {
                // (The format has a column break only as a property of a paragraph that begins a column: ours is kept where it stands, as a line break that says so, which is what other programs show, so that
                // the words on either side are not run together.)
                if (!t.has(c, "clear")) {
                    pc->xml += "<text:line-break jo:column-break=\"true\"/>";
                    pc->lastSpace = true;
                    pc->plain += QLatin1Char('\n');
                    pc->hasContent = true;
                }
            } else {
                const QString clear = t.attr(c, "clear");
                const bool clears = clear == QLatin1String("left") || clear == QLatin1String("right") || clear == QLatin1String("all") || clear == QLatin1String("none");
                pc->xml += clears ? "<text:line-break jo:clear=\"" + clear.toLatin1() + "\"/>" : QByteArray("<text:line-break/>");
                pc->lastSpace = true;
                pc->plain += QLatin1Char('\n');
                pc->hasContent = true;
            }
        } else if (name == "cr") {
            pc->xml += "<text:line-break/>";
            pc->lastSpace = true;
            pc->hasContent = true;
        } else if (name == "noBreakHyphen") emitText(pc, QString(QChar(0x2011)), span);
        else if (name == "softHyphen") emitText(pc, QString(QChar(0x00AD)), span);
        else if (name == "sym") {
            bool ok = false;
            const uint ch = t.attr(c, "char").toUInt(&ok, 16);
            const QString font = t.attr(c, "font");
            const uint low = ch >= 0xF000 && ch <= 0xF0FF ? ch - 0xF000 : ch;
            if (ok && symbolCodeFits(ch)) {
                const qsizetype symbolAt = pc->xml.size();
                // A known symbol font's character is written as the picture it stands for; any other keeps its code and its font on a span of its own.
                const QChar picture = font.isEmpty() ? QChar() : symbolPictureOf(font, ch);
                if (!picture.isNull()) emitText(pc, QString(picture), span);
                else if (font.isEmpty()) emitText(pc, QString(QChar(ushort(low))), span);
                else {
                    const qsizetype before = pc->xml.size();
                    emitText(pc, QString(QChar(ushort(ch))), span);
                    const QByteArray made = pc->xml.mid(before);
                    pc->xml.truncate(before);
                    const QString fs = m_sink->make("T", "text", "", "<style:text-properties style:font-name=\"" + esc(fontNameOf(font)) + "\"/>");
                    pc->xml += "<text:span text:style-name=\"" + esc(fs) + "\">" + made + "</text:span>";
                }
                // (whatever it was written as, the span says which symbol it is, so that it reads back as that symbol and not as a letter)
                if (pc->xml.size() > symbolAt) {
                    const QByteArray written = pc->xml.mid(symbolAt);
                    pc->xml.truncate(symbolAt);
                    pc->xml += "<text:span jo:sym=\"" + QByteArray::number(ch, 16).toUpper() + "\"" + (font.isEmpty() ? QByteArray() : " jo:sym-font=\"" + esc(font) + "\"") + ">" + written + "</text:span>";
                }
            }
        } else if (name == "fldChar") {
            const QString type = t.attr(c, "fldCharType");
            if (type == QLatin1String("begin")) {
                // (A field that begins in the code of another: the format keeps no field in a field's code, so the outer field's result stays as text and the inner field is left out.)
                if ((!pc->fields.isEmpty() && !pc->fields.last().result) || (pc->fields.isEmpty() && !m_codeAcross.isEmpty() && m_codeAcross.last())) left(QCoreApplication::translate("odt", "fields inside the code of another field (the outer field's result is kept as text)"));
                if (pc->fields.size() >= 32) ++pc->skippedFields;
                else {
                    ParaCtx::Field f;
                    f.savedXml = pc->xml;
                    f.savedPlain = pc->plain;
                    readFormData(t, c, &f.form, &f.checked, &f.formText);
                    pc->fields.push_back(f);
                    pc->xml.clear();
                    pc->plain.clear();
                    start = 0;
                }
            } else if (type == QLatin1String("separate")) {
                if (pc->fields.isEmpty() && !m_codeAcross.isEmpty()) m_codeAcross.last() = false;
                if (pc->skippedFields == 0 && !pc->fields.isEmpty()) {
                    pc->fields.last().result = true;
                    pc->fields.last().savedXml += bookmarkTagsOf(pc->xml);
                    pc->xml.clear();
                    pc->plain.clear();
                    start = 0;
                }
            } else if (type == QLatin1String("end")) {
                if (pc->fields.isEmpty() && !m_codeAcross.isEmpty()) m_codeAcross.removeLast();
                if (pc->skippedFields > 0) --pc->skippedFields;
                else fieldEnd(pc);
                start = pc->xml.size();
            }
        } else if (name == "instrText" || name == "delInstrText") {
            if (!pc->fields.isEmpty()) pc->fields.last().instr += t.text(c);
        } else if (name == "footnoteReference" || name == "endnoteReference") {
            if (!pc->inNote) {
                QString mark;
                if (const QString says = t.attr(c, "customMarkFollows"); says == QLatin1String("1") || says == QLatin1String("true") || says == QLatin1String("on"))
                    if (const int next = t.next(c); next >= 0 && t.localName(next) == "t") {
                        mark = t.text(next).left(16);
                        markText = next;
                    }
                const QByteArray note = noteXml(t, c, name == "endnoteReference", depth, mark);
                pc->xml += note;
                pc->hasContent = true;
            }
        } else if (name == "commentReference") {
            const int id = t.attr(c, "id").toInt();
            if (!m_commentsStarted.contains(QString::number(id))) {
                const QByteArray a = commentStart(id);
                if (!a.isEmpty()) pc->xml += a;
            }
        } else if (name == "drawing") {
            bool atParagraph = false;
            const QByteArray d = drawingXml(t, c, pc, depth, &atParagraph);
            if (!d.isEmpty()) {
                pc->xml += atParagraph ? "\x01" + d + "\x02" : d;
                pc->hasContent = true;
                pc->lastSpace = false;
            }
        } else if (name == "AlternateContent") {
            for (int k = t.firstChild(c); k >= 0; k = t.next(k)) {
                if (t.localName(k) != "Choice") continue;
                for (int d = t.firstChild(k); d >= 0; d = t.next(d))
                    if (t.is(d, "drawing")) {
                        bool atParagraph = false;
                        const QByteArray x = drawingXml(t, d, pc, depth, &atParagraph);
                        if (!x.isEmpty()) {
                            pc->xml += atParagraph ? "\x01" + x + "\x02" : x;
                            pc->hasContent = true;
                        }
                    }
                break;
            }
        } else if (name == "pict") {
            // A picture of the older form: its image data and size.
            int image = -1;
            QVector<int> stack{c};
            int guard = 0;
            while (!stack.isEmpty() && guard++ < 2000 && image < 0) {
                const int n = stack.takeLast();
                if (t.localName(n) == "imagedata" && image < 0) image = n;
                for (int k = t.firstChild(n); k >= 0; k = t.next(k)) stack.push_back(k);
            }
            // (read once, and only a drawing no longer than the most one holds)
            const QByteArray rawPict = t.raw(c);
            const QVector<wml::Shape> drawn = rawPict.size() <= kMostShapeXml ? wml::readShapes(rawPict) : QVector<wml::Shape>();
            // (A picture that is not turned or mirrored, and that the file holds, is written as it always was; one that is linked, turned, or mirrored is a shape.)
            QString heldHref;
            const bool onlyPicture = drawn.size() == 1 && drawn[0].kind == wml::Shape::Picture && !drawn[0].floating && std::abs(drawn[0].rotation) < 0.0001 && !drawn[0].flipH && !drawn[0].flipV && !imagePart(t.attr(image, "id", wml::NsR), &heldHref).isEmpty();
            if (image >= 0 && !onlyPicture && !drawn.isEmpty()) {
                const QByteArray x = shapesXml(t, c, pc, drawn);
                if (!x.isEmpty()) {
                    pc->xml += x;
                    pc->hasContent = true;
                    pc->lastSpace = false;
                } else left(QCoreApplication::translate("odt", "drawings, shapes, and charts"));
            } else if (image >= 0) {
                QString href;
                if (!imagePart(t.attr(image, "id", wml::NsR), &href).isEmpty()) {
                    // The size: the shape's style says it (width:...pt;height:...pt).
                    qint64 cx = 914400, cy = 914400;
                    const int shape = t.parent(image);
                    const QString st = t.attrAny(shape, "style");
                    static const QRegularExpression w(QStringLiteral("width:([0-9.]+)(pt|in|cm|mm)")), h(QStringLiteral("height:([0-9.]+)(pt|in|cm|mm)"));
                    auto toEmu = [](const QRegularExpressionMatch &m) {
                        const double v = m.captured(1).toDouble();
                        const QString u = m.captured(2);
                        return qint64(v * (u == QLatin1String("pt") ? 12700 : u == QLatin1String("in") ? 914400 : u == QLatin1String("cm") ? 360000 : 36000));
                    };
                    if (const auto m = w.match(st); m.hasMatch()) cx = std::max<qint64>(9525, toEmu(m));
                    if (const auto m = h.match(st); m.hasMatch()) cy = std::max<qint64>(9525, toEmu(m));
                    const QString style = m_sink->make("fr", "graphic", " style:parent-style-name=\"Graphics\"",
                                                       "<style:graphic-properties style:vertical-pos=\"top\" style:vertical-rel=\"baseline\" style:horizontal-pos=\"center\" style:horizontal-rel=\"char\" style:wrap=\"none\"/>");
                    pc->xml += "<draw:frame draw:style-name=\"" + esc(style) + "\" draw:name=\"Object" + num(++m_frameCount) + "\" text:anchor-type=\"as-char\" svg:width=\"" + emuLength(cx) + "\" svg:height=\"" +
                               emuLength(cy) + "\"><draw:image xlink:href=\"" + esc(href) + "\" xlink:type=\"simple\" xlink:show=\"embed\" xlink:actuate=\"onLoad\"/></draw:frame>";
                    pc->hasContent = true;
                }
            } else {
                const QByteArray x = shapesXml(t, c, pc, drawn);
                if (!x.isEmpty()) {
                    pc->xml += x;
                    pc->hasContent = true;
                    pc->lastSpace = false;
                } else left(QCoreApplication::translate("odt", "drawings, shapes, and charts"));
            }
        } else if (name == "object") {
            const QByteArray frame = objectFrame(t, c);
            if (!frame.isEmpty()) {
                pc->xml += frame;
                pc->hasContent = true;
                pc->lastSpace = false;
            } else if (!m_objectsPastLimit) left(QCoreApplication::translate("odt", "embedded objects"));
        }
    }
    // The span round the run's content.
    const QByteArray content = pc->xml.mid(start);
    pc->xml.truncate(start);
    const int formatChange = rPr >= 0 && !content.isEmpty() ? t.child(rPr, "rPrChange") : -1;
    const QByteArray changeId = formatChange >= 0 ? changeRegion(t, formatChange, "format-change") : QByteArray();
    if (!changeId.isEmpty()) pc->xml += "<text:change-start text:change-id=\"" + changeId + "\"/>";
    if (spanned && !content.isEmpty()) emitSpan(pc, span, content);
    else pc->xml += content;
    if (!changeId.isEmpty()) pc->xml += "<text:change-end text:change-id=\"" + changeId + "\"/>";
}

// A tracked change's place in the list of changes: its person and time, and the kind of change it is. The text:change-start and text:change-end that mark it are the caller's.
QByteArray Writer::changeRegion(const T &t, int node, const char *kind, bool withParagraph)
{
    if (m_sink != &m_content || m_inNote || m_changeCount >= kMaxMadeParts) {
        left(QCoreApplication::translate("odt", "tracked changes in headers, footers, and notes (saved as they stand now)"));
        return QByteArray();
    }
    const QByteArray id = QByteArray("ct") + num(++m_changeCount);
    QString date = t.attr(node, "date");
    if (date.endsWith(QLatin1Char('Z'))) date.chop(1);
    const QByteArray k = kind;
    // A change of a run's look names the earlier look in the extension's form (an automatic text style) when it is known; the standard keeps none.
    // (A record that says the file did not keep the earlier look, and still holds a copy of the run's own, names none.)
    QByteArray earlier;
    if (k == "format-change" && t.localName(node) == "rPrChange") {
        const int old = t.child(node, "rPr");
        const bool unknown = wml::recordSaysOldLookUnknown(t.raw(node)) && wml::recordedLookIsCurrent(t, node);
        if (old >= 0 && !unknown) {
            QString parent;
            const int rs = t.child(old, "rStyle");
            const QString rStyle = rs >= 0 ? t.val(rs) : QString();
            if (!rStyle.isEmpty() && m_dstyles.contains(rStyle) && rStyle != m_defaultCharStyle) parent = m_dstyles[rStyle].odfName;
            earlier = " loext:style-name=\"" + esc(m_sink->make("T", "text", parent.isEmpty() ? QByteArray() : " style:parent-style-name=\"" + esc(parent) + "\"", "<style:text-properties" + textAttrs(t, old) + "/>")) + "\"";
        }
    }
    m_changeRegions += "<text:changed-region xml:id=\"" + id + "\" text:id=\"" + id + "\"><text:" + k + earlier + "><office:change-info><dc:creator>" + esc(t.attr(node, "author"), false) + "</dc:creator>" +
                       (date.isEmpty() ? QByteArray() : "<dc:date>" + esc(date, false) + "</dc:date>") + "</office:change-info>" +
                       (withParagraph ? QByteArray("<text:p text:style-name=\"Standard\"/>") : QByteArray()) + "</text:" + k + "></text:changed-region>";
    return id;
}

void Writer::emitInline(const T &t, int parent, ParaCtx *pc, int depth)
{
    if (depth > kMaxNesting * 2) return;
    for (int c = t.firstChild(parent); c >= 0; c = t.next(c)) {
        const QByteArray name = t.localName(c);
        if (t.ns(c) != wml::NsW) {
            if (isNs(t, c, "oMath", kNsM) || isNs(t, c, "oMathPara", kNsM)) {
                // An equation is a formula object (MathML in a part of its own, with a picture of it); what can't be is kept as the text it holds.
                if (const QByteArray frame = formulaFrame(t, c); !frame.isEmpty()) {
                    pc->xml += frame;
                    pc->hasContent = true;
                    pc->lastSpace = false;
                    continue;
                }
                QString text;
                QVector<int> stack{c};
                int guard = 0;
                QVector<int> order;
                while (!stack.isEmpty() && guard++ < 4000) {
                    const int n = stack.takeLast();
                    if (t.localName(n) == "t" && t.ns(n) == t.ns(c)) text += t.text(n);
                    QVector<int> kids;
                    for (int k = t.firstChild(n); k >= 0; k = t.next(k)) kids.push_back(k);
                    for (int i = kids.size() - 1; i >= 0; --i) stack.push_back(kids[i]);
                }
                emitText(pc, text, QString());
                left(QCoreApplication::translate("odt", "equations that can't be kept as formulas (kept as plain text)"));
            }
            continue;
        }
        if (name == "r") emitRun(t, c, pc, depth + 1);
        else if (name == "hyperlink") {
            const QByteArray saved = pc->xml;
            pc->xml.clear();
            emitInline(t, c, pc, depth + 1);
            const QByteArray inner = pc->xml;
            pc->xml = saved;
            QString href;
            if (t.has(c, "id", wml::NsR)) {
                const Relationship r = m_pkg.relationship(m_source, t.attr(c, "id", wml::NsR));
                if (!r.id.isEmpty()) href = r.target;
            }
            if (t.has(c, "anchor")) href = (href.isEmpty() ? QString() : href) + QLatin1Char('#') + t.attr(c, "anchor");
            if (href.isEmpty() || inner.isEmpty()) pc->xml += inner;
            else pc->xml += "<text:a xlink:type=\"simple\" xlink:href=\"" + esc(href) + "\">" + inner + "</text:a>";
        } else if (name == "fldSimple") {
            if (pc->fields.size() < 32) {   // (a simple field opens and closes here, so past the limit it is only its content)
                ParaCtx::Field f;
                f.instr = t.attr(c, "instr");
                f.result = true;
                f.savedXml = pc->xml;
                f.savedPlain = pc->plain;
                pc->fields.push_back(f);
                pc->xml.clear();
                pc->plain.clear();
                emitInline(t, c, pc, depth + 1);
                fieldEnd(pc);
            } else emitInline(t, c, pc, depth + 1);
        } else if (name == "bookmarkStart") {
            const QString bm = t.attr(c, "name");
            if (!bm.isEmpty()) {
                m_bookmarkNames.insert(t.attr(c, "id").toInt(), bm);
                pc->xml += "<text:bookmark-start text:name=\"" + esc(bm) + "\"/>";
            }
        } else if (name == "bookmarkEnd") {
            const int id = t.attr(c, "id").toInt();
            if (m_bookmarkNames.contains(id)) pc->xml += "<text:bookmark-end text:name=\"" + esc(m_bookmarkNames.value(id)) + "\"/>";
        } else if (name == "commentRangeStart") {
            pc->xml += commentStart(t.attr(c, "id").toInt());
        } else if (name == "commentRangeEnd") {
            const int id = t.attr(c, "id").toInt();
            if (m_commentsStarted.contains(QString::number(id))) pc->xml += "<office:annotation-end office:name=\"cmt" + num(id) + "\"/>";
        } else if ((name == "ins" || name == "moveTo") && m_sink == &m_content && m_changeCount < kMaxMadeParts) {
            const QString id = QStringLiteral("ct%1").arg(++m_changeCount);
            QString date = t.attr(c, "date");
            if (date.endsWith(QLatin1Char('Z'))) date.chop(1);
            m_changeRegions += "<text:changed-region xml:id=\"" + id.toUtf8() + "\" text:id=\"" + id.toUtf8() + "\"><text:insertion><office:change-info><dc:creator>" + esc(t.attr(c, "author"), false) + "</dc:creator>" +
                               (date.isEmpty() ? QByteArray() : "<dc:date>" + esc(date, false) + "</dc:date>") + "</office:change-info></text:insertion></text:changed-region>";
            pc->xml += "<text:change-start text:change-id=\"" + id.toUtf8() + "\"/>";
            emitInline(t, c, pc, depth + 1);
            pc->xml += "<text:change-end text:change-id=\"" + id.toUtf8() + "\"/>";
        } else if ((name == "ins" || name == "moveTo") && m_sink != &m_content) {
            // (A header or a footer has no place for the mark of a change: its words are kept as they stand now, and the person is told, as for deleted words.)
            left(QCoreApplication::translate("odt", "tracked changes in headers, footers, and notes (saved as they stand now)"));
            emitInline(t, c, pc, depth + 1);
        } else if (name == "smartTag" || name == "customXml" || name == "dir" || name == "bdo" || name == "ins" || name == "moveTo") emitInline(t, c, pc, depth + 1);
        else if (name == "sdt") {
            const int content = t.child(c, "sdtContent");
            if (content < 0) continue;
            // A content control that the Page Number gallery marks its numbers with stays as a pair of hidden bookmarks named for the gallery, so that opening the file again makes the control again.
            QByteArray mark;
            if (const int pr = t.child(c, "sdtPr"); pr >= 0)
                if (const int obj = t.child(pr, "docPartObj"); obj >= 0)
                    if (const int gallery = t.child(obj, "docPartGallery"); gallery >= 0) {
                        const QString val = t.attr(gallery, "val");
                        static const QHash<QString, QByteArray> codes = {{QStringLiteral("Page Numbers (Top of Page)"), "Top"}, {QStringLiteral("Page Numbers (Bottom of Page)"), "Bottom"},
                                                                         {QStringLiteral("Page Numbers (Margins)"), "Margins"}, {QStringLiteral("Page Numbers (Current Position)"), "Position"}};
                        if (codes.contains(val)) mark = "_JOPageNumbers_" + codes.value(val) + "_" + QByteArray::number(++m_galleryMarks);
                    }
            if (mark.isEmpty()) left(QCoreApplication::translate("odt", "content controls (the text in them is kept)"));
            if (mark.isEmpty()) leftOfControl(t, c);
            const qsizetype before = pc->xml.size();
            if (!mark.isEmpty()) pc->xml += "<text:bookmark-start text:name=\"" + mark + "\"/>";
            emitInline(t, content, pc, depth + 1);
            if (!mark.isEmpty()) pc->xml += "<text:bookmark-end text:name=\"" + mark + "\"/>";
            // (A mark round shapes that are moved to the paragraph's start goes with them, so that it still holds them.)
            if (!mark.isEmpty() && pc->xml.mid(before).contains('\x01')) {
                QByteArray inside = pc->xml.mid(before), plain = inside;
                QByteArray rest = plain;
                const QByteArray moved = takeAnchoredToParagraph(&rest);
                static const QRegularExpression markup(QStringLiteral("<text:bookmark-(start|end) [^>]*/>"));
                if (QString::fromUtf8(rest).remove(markup).isEmpty()) {
                    pc->xml.truncate(before);
                    pc->xml += "\x01" + QByteArray("<text:bookmark-start text:name=\"") + mark + "\"/>" + moved + "<text:bookmark-end text:name=\"" + mark + "\"/>\x02";
                }
            }
        } else if ((name == "del" || name == "moveFrom") && m_sink == &m_content && m_changeCount < kMaxMadeParts) {
            // The deleted text is kept with the change, and the change is marked where it was.
            ParaCtx dpc;
            dpc.depth = pc->depth;
            dpc.inNote = true;
            emitInline(t, c, &dpc, depth + 1);
            dpc.xml.replace('\x01', "").replace('\x02', "");
            if (!dpc.xml.isEmpty()) {
                const QString id = QStringLiteral("ct%1").arg(++m_changeCount);
                QString date = t.attr(c, "date");
                if (date.endsWith(QLatin1Char('Z'))) date.chop(1);
                m_changeRegions += "<text:changed-region xml:id=\"" + id.toUtf8() + "\" text:id=\"" + id.toUtf8() + "\"><text:deletion><office:change-info><dc:creator>" + esc(t.attr(c, "author"), false) + "</dc:creator>" +
                                   (date.isEmpty() ? QByteArray() : "<dc:date>" + esc(date, false) + "</dc:date>") + "</office:change-info><text:p text:style-name=\"Standard\">" + dpc.xml + "</text:p></text:deletion></text:changed-region>";
                pc->xml += "<text:change text:change-id=\"" + id.toUtf8() + "\"/>";
            }
        } else if (name == "del" || name == "moveFrom") left(QCoreApplication::translate("odt", "tracked changes in headers, footers, and notes (saved as they stand now)"));
        else if (name == "sdtContent") emitInline(t, c, pc, depth + 1);
    }
}

// ---- tables

namespace {

// The rows of a table (or the cells of a row) in order, looking through content controls however deeply they nest.
void collectSdtChildren(const wml::XmlTree &t, int parent, const char *local, QVector<int> *out, int level)
{
    if (level > 32) return;
    for (int c = t.firstChild(parent); c >= 0; c = t.next(c)) {
        if (t.is(c, local)) out->push_back(c);
        else if (t.is(c, "sdt")) {
            const int content = t.child(c, "sdtContent");
            if (content >= 0) collectSdtChildren(t, content, local, out, level + 1);
        } else if (t.is(c, "customXml") || t.is(c, "smartTag") || t.is(c, "ins") || t.is(c, "moveTo"))
            collectSdtChildren(t, c, local, out, level + 1);
    }
}

// Whether a cell holds words, or anything else a person sees, that are not marked deleted.
bool holdsLiveContent(const wml::XmlTree &t, int tc)
{
    QVector<int> todo;
    todo.push_back(tc);
    while (!todo.isEmpty()) {
        const int n = todo.takeLast();
        for (int c = t.firstChild(n); c >= 0; c = t.next(c)) {
            if (t.is(c, "del") || t.is(c, "moveFrom") || t.is(c, "rPr") || t.is(c, "pPr") || t.is(c, "tcPr") || t.is(c, "delText")) continue;
            if (t.is(c, "t")) {
                if (!t.text(c).isEmpty()) return true;
                continue;
            }
            if (t.is(c, "tab") || t.is(c, "br") || t.is(c, "drawing") || t.is(c, "pict") || t.is(c, "object") || t.is(c, "sym")) return true;
            todo.push_back(c);
        }
    }
    return false;
}

} // namespace

// Whether the paragraph takes a frame at its start without that changing where it is read: not one that begins a page or a column, a list item, a table of contents, or the letters of a drop cap.
bool Writer::takesTableFrame(const T &t, int p)
{
    const int pPr = t.child(p, "pPr");
    QString pStyle;
    if (pPr >= 0) {
        if (const int ps = t.child(pPr, "pStyle"); ps >= 0) pStyle = t.val(ps);
        if (const int pb = t.child(pPr, "pageBreakBefore"); pb >= 0 && t.val(pb) != QLatin1String("0") && t.val(pb) != QLatin1String("false")) return false;
    }
    int numId = -1;
    numLevelOf(t, pPr, &numId, pStyle);
    if (numId > 0 && m_numDefs.contains(numId)) return false;
    bool startsToc = false;
    QString instr;
    tocDepthOf(t, p, &startsToc, &instr);
    if (startsToc) return false;
    DropCapPair letters;
    if (dropCapPair(t, p, &letters)) return false;
    QVector<int> todo;
    todo.push_back(p);
    for (int steps = 0; !todo.isEmpty() && steps < 20000; ++steps) {
        ++m_frameScanSteps;
        const int n = todo.takeLast();
        for (int c = t.firstChild(n); c >= 0; c = t.next(c)) {
            if (t.is(c, "br")) {
                const QString type = t.attr(c, "type");
                if (type == QLatin1String("page") || type == QLatin1String("column")) return false;
            }
            if (t.is(c, "pPr") || t.is(c, "rPr")) continue;
            todo.push_back(c);
        }
    }
    return true;
}

// The paragraph that the frame of the table set at a place goes to: the next block that is a paragraph, through other tables set at a place (they go to it too), or -1 when there is none or it does
// not take a frame. What each table of a run of them finds is kept, so a run of k tables is looked through once, not k times.
int Writer::frameParagraphAfter(const T &t, int tbl)
{
    if (const auto it = m_frameParagraph.constFind(tbl); it != m_frameParagraph.constEnd()) return it.value();
    QVector<int> run;
    int found = -1;
    for (int s = t.next(tbl); s >= 0 && run.size() < kMostFrameRun; s = t.next(s)) {
        ++m_frameScanSteps;
        if (t.is(s, "p")) {
            if (takesTableFrame(t, s)) found = s;
            break;
        }
        const int sPr = t.is(s, "tbl") ? t.child(s, "tblPr") : -1;
        if (sPr < 0 || t.child(sPr, "tblpPr") < 0) break;
        run.push_back(s);
    }
    m_frameParagraph.insert(tbl, found);
    for (int s : std::as_const(run)) m_frameParagraph.insert(s, found);
    return found;
}

void Writer::emitTable(const T &t, int tbl, QByteArray *out, int depth, bool body)
{
    if (depth >= kMaxNesting) {
        left(QCoreApplication::translate("odt", "tables nested too deeply"));
        return;
    }
    const int tblPr = t.child(tbl, "tblPr");
    const int grid = t.child(tbl, "tblGrid");
    // A table set at a place (w:tblpPr of its own properties) is written as the frame other programs hold such a table in, anchored to the paragraph after it: only in the text of the page, where a
    // paragraph follows it (through other tables set at a place), and no page break waits to be written on it (a new section's page style goes to the paragraph the frame is in). Else it is in the text, and the file is said to leave the place out.
    const int placeNode = tblPr >= 0 ? t.child(tblPr, "tblpPr") : -1;
    bool asFrame = false;
    if (placeNode >= 0) {
        asFrame = body && depth == 0 && !m_inToc && (m_pendingMaster.isEmpty() || m_sectionIndex == 0) && !m_pendingBreak && frameParagraphAfter(t, tbl) >= 0;
        if (!asFrame) left(QCoreApplication::translate("odt", "text around tables (the tables are saved in the text, with no text around them)"));
    }
    QVector<qint64> cols;
    if (grid >= 0)
        for (int g = t.firstChild(grid); g >= 0 && cols.size() < kMaxColumns; g = t.next(g))
            if (t.is(g, "gridCol")) cols.push_back(std::max<qint64>(0, clampedInt(t.attr(g, "w").toDouble())));
    // The cells of each row, with where each begins in the grid.
    struct Cell {
        int node = -1, col = 0, span = 1, vmerge = 0, rowspan = 1;
    };
    QVector<QVector<Cell>> rows;
    QVector<int> rowNodes;
    QVector<int> rowList;
    collectSdtChildren(t, tbl, "tr", &rowList, 0);
    for (const int row : std::as_const(rowList)) {
        QVector<Cell> cells;
        int col = 0;
        const int trPr = t.child(row, "trPr");
        if (trPr >= 0) {
            const int gb = t.child(trPr, "gridBefore");
            if (gb >= 0) col = std::max(0, std::min(t.val(gb).toInt(), kMaxColumns));
        }
        QVector<int> cellList;
        collectSdtChildren(t, row, "tc", &cellList, 0);
        // How far the row's own cells reach past the grid: while a join of cells waits to be settled, the cells it took out are still in the row after the cell they were joined into.
        int excess = 0;
        if (!cols.isEmpty()) {
            int reach = col;
            for (const int tc : std::as_const(cellList)) {
                const int tp = t.child(tc, "tcPr");
                const int gs = tp >= 0 ? t.child(tp, "gridSpan") : -1;
                reach = std::min(reach + (gs >= 0 ? std::max(1, std::min(t.val(gs).toInt(), kMaxColumns)) : 1), 2 * kMaxColumns);
            }
            excess = std::max(0, reach - int(cols.size()));
        }
        for (const int tc : std::as_const(cellList)) {
            Cell cell;
            cell.node = tc;
            cell.col = col;
            const int tcPr = t.child(tc, "tcPr");
            // A cell that a tracked join took out (cellDel, its words carried into the joined cell or marked deleted) is left out, as far as the row reaches past the grid: an .odt has the
            // table as it is once the join is made. Such a cell that still holds words that are not deleted is written.
            if (tcPr >= 0 && excess > 0 && t.child(tcPr, "cellDel") >= 0 && !holdsLiveContent(t, tc)) {
                const int gs = t.child(tcPr, "gridSpan");
                const int span = gs >= 0 ? std::max(1, std::min(t.val(gs).toInt(), kMaxColumns)) : 1;
                if (span <= excess) {
                    excess -= span;
                    continue;
                }
            }
            if (tcPr >= 0) {
                const int gs = t.child(tcPr, "gridSpan");
                if (gs >= 0) cell.span = std::max(1, std::min(t.val(gs).toInt(), kMaxColumns));
                const int vm = t.child(tcPr, "vMerge");
                if (vm >= 0) cell.vmerge = t.val(vm) == QLatin1String("restart") ? 1 : 2;
            }
            col += cell.span;
            if (col > kMaxColumns) break;
            cells.push_back(cell);
        }
        rows.push_back(cells);
        rowNodes.push_back(row);
        if (rows.size() > 100000) break;
    }
    if (rows.isEmpty()) return;
    int ncols = int(cols.size());
    for (const auto &r : std::as_const(rows))
        for (const Cell &c : r) ncols = std::max(ncols, c.col + c.span);
    while (cols.size() < ncols) cols.push_back(1440);
    // Rows that a cell spans.
    for (int r = 0; r < rows.size(); ++r)
        for (Cell &c : rows[r]) {
            if (c.vmerge != 1) continue;
            int n = 1;
            for (int r2 = r + 1; r2 < rows.size(); ++r2) {
                bool found = false;
                for (const Cell &d : rows[r2])
                    if (d.col == c.col && d.vmerge == 2) found = true;
                if (!found) break;
                ++n;
            }
            c.rowspan = n;
        }
    // The table's borders: its own, or its style's.
    const T *bt = &t;
    int borders = tblPr >= 0 ? t.child(tblPr, "tblBorders") : -1;
    int styleMar = -1;
    const T *styleTree = m_styles;
    if (borders < 0 && tblPr >= 0 && m_styles) {
        const int ts = t.child(tblPr, "tblStyle");
        QString id = ts >= 0 ? t.val(ts) : QString();
        for (int guard = 0; guard < kMaxStyleChain && !id.isEmpty(); ++guard) {
            const auto it = m_dstyles.constFind(id);
            if (it == m_dstyles.constEnd()) break;
            const int sp = m_styles->child(it->node, "tblPr");
            if (sp >= 0) {
                if (borders < 0 && m_styles->child(sp, "tblBorders") >= 0) {
                    borders = m_styles->child(sp, "tblBorders");
                    bt = styleTree;
                }
                if (styleMar < 0) styleMar = m_styles->child(sp, "tblCellMar");
            }
            id = it->basedOn;
        }
    }
    // The fill the table's style gives a cell by its place (the header row, the total row, the first and last columns, the bands), the table's own look options telling which of them show.
    int look = 0x04A0;
    {
        const int tl = tblPr >= 0 ? t.child(tblPr, "tblLook") : -1;
        if (tl >= 0) {
            bool ok = false;
            const int v = t.attr(tl, "val").toInt(&ok, 16);
            if (ok) look = v;
            else {
                look = 0;
                for (const auto &f : {std::make_pair("firstRow", 0x20), std::make_pair("lastRow", 0x40), std::make_pair("firstColumn", 0x80), std::make_pair("lastColumn", 0x100),
                                      std::make_pair("noHBand", 0x200), std::make_pair("noVBand", 0x400)})
                    if (t.attr(tl, f.first) == QLatin1String("1") || t.attr(tl, f.first) == QLatin1String("true")) look |= f.second;
            }
        }
    }
    QStringList styleChain;
    if (tblPr >= 0 && m_styles) {
        const int ts = t.child(tblPr, "tblStyle");
        QString id = ts >= 0 ? t.val(ts) : QString();
        for (int guard = 0; guard < kMaxStyleChain && !id.isEmpty(); ++guard) {
            const auto it = m_dstyles.constFind(id);
            if (it == m_dstyles.constEnd()) break;
            styleChain << id;
            id = it->basedOn;
        }
    }
    auto bandSize = [&](const char *name) {
        for (const QString &id : std::as_const(styleChain)) {
            const int sp = m_styles->child(m_dstyles[id].node, "tblPr");
            const int b = sp >= 0 ? m_styles->child(sp, name) : -1;
            if (b >= 0) return std::clamp(m_styles->attr(b, "val").toInt(), 1, 100);
        }
        return 1;
    };
    const int rowBand = styleChain.isEmpty() ? 1 : bandSize("tblStyleRowBandSize"), columnBand = styleChain.isEmpty() ? 1 : bandSize("tblStyleColBandSize");
    auto stylePartsOf = [&](int r, int rowCount, int col, int colSpan, int columnCount) -> QStringList {
        QStringList parts;   // from the least to the most specific
        if (styleChain.isEmpty()) return parts;
        const bool firstRow = (look & 0x20) && r == 0, lastRow = (look & 0x40) && r == rowCount - 1 && !firstRow;
        const bool firstCol = (look & 0x80) && col == 0, lastCol = (look & 0x100) && col + colSpan >= columnCount;
        if (!(look & 0x400)) parts << ((col - ((look & 0x80) ? 1 : 0)) / columnBand % 2 == 0 ? "band1Vert" : "band2Vert");
        if (!(look & 0x200) && !firstRow && !lastRow) parts << ((r - ((look & 0x20) ? 1 : 0)) / rowBand % 2 == 0 ? "band1Horz" : "band2Horz");
        if (lastCol) parts << "lastCol";
        if (firstCol) parts << "firstCol";
        if (lastRow) parts << "lastRow";
        if (firstRow) parts << "firstRow";
        if (firstRow && firstCol) parts << "nwCell";
        if (firstRow && lastCol) parts << "neCell";
        if (lastRow && firstCol) parts << "swCell";
        if (lastRow && lastCol) parts << "seCell";
        return parts;
    };
    auto styleFill = [&](int r, int rowCount, int col, int colSpan, int columnCount) -> QString {
        const QStringList parts = stylePartsOf(r, rowCount, col, colSpan, columnCount);
        QString fill;
        for (const QString &part : std::as_const(parts))
            for (const QString &id : std::as_const(styleChain)) {   // (the style itself before the styles it is based on)
                bool done = false;
                for (int sp = m_styles->firstChild(m_dstyles[id].node); sp >= 0 && !done; sp = m_styles->next(sp)) {
                    if (!m_styles->is(sp, "tblStylePr") || m_styles->attr(sp, "type") != part) continue;
                    const int tp = m_styles->child(sp, "tcPr");
                    const int shd = tp >= 0 ? m_styles->child(tp, "shd") : -1;
                    if (shd < 0) continue;
                    const QString c = shadeColor(*m_styles, shd);
                    if (!c.isEmpty()) {
                        fill = c;
                        done = true;
                    }
                }
                if (done) break;
            }
        return fill;
    };
    // The text looks the style gives a cell by its place (bold, italic, a color...), as the attributes of a span: the parts from the least to the most specific, each over the styles it is based on.
    auto styleText = [&](int r, int rowCount, int col, int colSpan, int columnCount) -> QByteArray {
        const QStringList parts = stylePartsOf(r, rowCount, col, colSpan, columnCount);
        QMap<QByteArray, QByteArray> attrs;
        static const QRegularExpression attribute(QStringLiteral(" ([A-Za-z:-]+)=\"([^\"]*)\""));
        for (const QString &part : parts)
            for (const QString &id : std::as_const(styleChain)) {
                bool done = false;
                for (int sp = m_styles->firstChild(m_dstyles[id].node); sp >= 0 && !done; sp = m_styles->next(sp)) {
                    if (!m_styles->is(sp, "tblStylePr") || m_styles->attr(sp, "type") != part) continue;
                    const int rp = m_styles->child(sp, "rPr");
                    if (rp < 0) continue;
                    const QString made = QString::fromUtf8(textAttrs(*m_styles, rp));
                    for (auto it = attribute.globalMatch(made); it.hasNext();) {
                        const QRegularExpressionMatch m = it.next();
                        attrs[m.captured(1).toUtf8()] = m.captured(2).toUtf8();
                    }
                    done = !made.isEmpty();
                }
                if (done) break;
            }
        QByteArray out;
        for (auto it = attrs.cbegin(); it != attrs.cend(); ++it) out += " " + it.key() + "=\"" + it.value() + "\"";
        return out;
    };
    auto tableBorder = [&](const char *side) -> QString {
        if (borders < 0) return QString();
        const int s = bt->child(borders, side);
        if (s < 0) return QString();
        int space = 0;
        QString lw;
        return borderValue(*bt, s, &space, &lw);
    };
    // Cell margins: the table's, or its style's, or the usual.
    qint64 mar[4] = {0, 108, 0, 108};   // top, left, bottom, right
    {
        const T *mt = &t;
        int cm = tblPr >= 0 ? t.child(tblPr, "tblCellMar") : -1;
        if (cm < 0 && styleMar >= 0) {
            cm = styleMar;
            mt = styleTree;
        }
        if (cm >= 0) {
            static const char *const names[] = {"top", "left", "bottom", "right"};
            for (int i = 0; i < 4; ++i) {
                int n = mt->child(cm, names[i]);
                if (n < 0 && i == 1) n = mt->child(cm, "start");
                if (n < 0 && i == 3) n = mt->child(cm, "end");
                if (n >= 0) mar[i] = clampedInt(mt->attr(n, "w").toDouble());
            }
        }
    }
    // The table's width and place.
    qint64 gridSum = 0;
    for (qint64 w : std::as_const(cols)) gridSum += w;
    QByteArray tprops;
    QByteArray align = "left";
    qint64 indent = 0;
    bool relWidth = false;
    double rel = 100;
    if (tblPr >= 0) {
        const int jc = t.child(tblPr, "jc");
        if (jc >= 0) {
            const QString v = t.val(jc);
            align = v == QLatin1String("center") ? "center" : (v == QLatin1String("right") || v == QLatin1String("end")) ? "right" : "left";
        }
        const int ind = t.child(tblPr, "tblInd");
        if (ind >= 0) indent = clampedInt(t.attr(ind, "w").toDouble());
        const int tw = t.child(tblPr, "tblW");
        if (tw >= 0 && t.attr(tw, "type") == QLatin1String("pct")) {
            relWidth = true;
            rel = t.attr(tw, "w").endsWith(QLatin1Char('%')) ? t.attr(tw, "w").chopped(1).toDouble() : t.attr(tw, "w").toDouble() / 50.0;
        }
    }
    // (A table in a frame is a share of the frame's width, which is the width of the text, so it is the same share of the text when it is read again.)
    const QByteArray widthAttr = relWidth ? (asFrame ? QByteArray() : QByteArray(" style:width=\"6.5in\"")) + " style:rel-width=\"" + QByteArray::number(std::max(1.0, std::min(rel, 100.0))) + "%\"" : " style:width=\"" + inchesFromTwips(double(gridSum)).toUtf8() + "\"";
    if (align == "left" && indent != 0) tprops = widthAttr + " table:align=\"left\" fo:margin-left=\"" + inchesFromTwips(double(indent)).toUtf8() + "\"";
    else tprops = widthAttr + " table:align=\"" + (align == "left" ? QByteArray("margins") : align) + "\"";
    QByteArray tattrs;
    QByteArray extraBreak;
    if (body && depth == 0 && !m_pendingMaster.isEmpty() && !m_inToc) {
        tattrs += " style:master-page-name=\"" + m_pendingMaster.toUtf8() + "\"";
        m_pendingMaster.clear();
        m_pendingBreak = false;
    } else if (m_pendingBreak) {
        tprops += m_breakSource == kBreakEnded && body && depth == 0 ? " fo:break-before=\"page\" jo:break-carried=\"true\"" : " fo:break-before=\"page\"";
        m_pendingBreak = false;
    }
    const QString tableStyle = m_sink->make("Table", "table", tattrs, "<style:table-properties" + tprops + " table:border-model=\"collapsing\"/>");
    // (Our mark of a table that adds nothing a screen reader should read: an element of our own among the table's properties.)
    bool tableDecorative = false;
    if (tblPr >= 0)
        for (int c = t.firstChild(tblPr); c >= 0 && !tableDecorative; c = t.next(c)) tableDecorative = t.localName(c) == "decorative";
    QByteArray x = "<table:table table:name=\"Table" + num(++m_tableCount) + "\" table:style-name=\"" + esc(tableStyle) + "\"" + (m_tableJoined ? " jo:adjacent=\"true\"" : "") + (tableDecorative ? " jo:decorative=\"true\"" : "") + ">";
    // The table's alt text (a caption and a description in a .docx) is its title and description in the format (the first things in the table).
    if (tblPr >= 0) {
        for (const char *const kind : {"tblCaption", "tblDescription"}) {
            const int e = t.child(tblPr, kind);
            const QString text = e >= 0 ? t.attr(e, "val") : QString();
            if (!text.isEmpty()) x += QByteArray(kind[3] == 'C' ? "<table:title>" : "<table:desc>") + esc(text, false) + (kind[3] == 'C' ? "</table:title>" : "</table:desc>");
        }
    }
    m_tableJoined = false;
    for (int i = 0; i < ncols; ++i) {
        const QString cs = m_sink->make("Col", "table-column", "", "<style:table-column-properties style:column-width=\"" + inchesFromTwips(double(cols[i])).toUtf8() + "\"/>");
        x += "<table:table-column table:style-name=\"" + esc(cs) + "\"/>";
    }
    bool inHeader = false;
    int headerOpen = 0;
    for (int r = 0; r < rows.size(); ++r) {
        const int row = rowNodes[r];
        const int trPr = t.child(row, "trPr");
        bool header = false, cantSplit = false;
        QByteArray rowProps;
        if (trPr >= 0) {
            for (int k = t.firstChild(trPr); k >= 0; k = t.next(k)) {
                if (t.is(k, "tblHeader")) header = onValue(t, k);
                else if (t.is(k, "cantSplit")) cantSplit = onValue(t, k);
                else if (t.is(k, "trHeight")) {
                    const QString rule = t.attr(k, "hRule");
                    const double h = t.attr(k, "val").toDouble();
                    if (h > 0) rowProps += (rule == QLatin1String("exact") ? " style:row-height=\"" : " style:min-row-height=\"") + inchesFromTwips(h).toUtf8() + "\"";
                }
            }
        }
        if (header && r == headerOpen && !inHeader) {
            x += "<table:table-header-rows>";
            inHeader = true;
        } else if (inHeader && !header) {
            x += "</table:table-header-rows>";
            inHeader = false;
            headerOpen = -1;
        }
        if (header && inHeader) headerOpen = r + 1;
        if (cantSplit) rowProps += " fo:keep-together=\"always\"";
        QString rs;
        if (!rowProps.isEmpty()) rs = m_sink->make("Row", "table-row", "", "<style:table-row-properties" + rowProps + "/>");
        x += rs.isEmpty() ? QByteArray("<table:table-row>") : "<table:table-row table:style-name=\"" + esc(rs) + "\">";
        // The grid, column by column.
        QHash<int, int> startAt;
        for (int i = 0; i < rows[r].size(); ++i) startAt.insert(rows[r][i].col, i);
        for (int col = 0; col < ncols;) {
            if (++m_cellsMade > kMaxTableCells) {
                left(QCoreApplication::translate("odt", "a table with more cells than are kept"));
                break;
            }
            if (!startAt.contains(col)) {
                // (A place in the grid the row has no cell for, before its first cell or after its last: an empty cell as the format needs, marked so that it is read as the place it is.)
                x += "<table:table-cell jo:pad=\"true\" office:value-type=\"string\"><text:p text:style-name=\"Standard\"/></table:table-cell>";
                ++col;
                continue;
            }
            const Cell &cell = rows[r][startAt[col]];
            if (cell.vmerge == 2) {
                m_cellsMade += cell.span;
                for (int k = 0; k < cell.span; ++k) x += "<table:covered-table-cell/>";
                col += cell.span;
                continue;
            }
            // The cell's own look.
            const T &ct = t;
            const int tcPr = ct.child(cell.node, "tcPr");
            QByteArray cp;
            {
                // borders: the cell's own, else the table's for the side it is on
                const int cb = tcPr >= 0 ? ct.child(tcPr, "tcBorders") : -1;
                static const struct {
                    const char *side, *odf;
                } sides[] = {{"top", "top"}, {"left", "left"}, {"bottom", "bottom"}, {"right", "right"}};
                for (const auto &s : sides) {
                    QString v;
                    int sideNode = cb >= 0 ? ct.child(cb, s.side) : -1;
                    if (sideNode < 0 && cb >= 0 && std::strcmp(s.side, "left") == 0) sideNode = ct.child(cb, "start");
                    if (sideNode < 0 && cb >= 0 && std::strcmp(s.side, "right") == 0) sideNode = ct.child(cb, "end");
                    QString lw;
                    int space = 0;
                    if (sideNode >= 0) v = borderValue(ct, sideNode, &space, &lw);
                    if (v.isEmpty()) {
                        const bool edge = (std::strcmp(s.side, "top") == 0 && r == 0) || (std::strcmp(s.side, "bottom") == 0 && r + cell.rowspan >= rows.size()) ||
                                          (std::strcmp(s.side, "left") == 0 && cell.col == 0) || (std::strcmp(s.side, "right") == 0 && cell.col + cell.span >= ncols);
                        const bool horizontal = std::strcmp(s.side, "top") == 0 || std::strcmp(s.side, "bottom") == 0;
                        v = tableBorder(edge ? s.side : horizontal ? "insideH" : "insideV");
                    }
                    if (!v.isEmpty()) cp += " fo:border-" + QByteArray(s.odf) + "=\"" + v.toUtf8() + "\"";
                    if (!lw.isEmpty()) cp += " style:border-line-width-" + QByteArray(s.odf) + "=\"" + lw.toUtf8() + "\"";
                }
                if (cb < 0 && borders < 0) cp += "";
                {
                    const int shd = tcPr >= 0 ? ct.child(tcPr, "shd") : -1;
                    QString fill = shd >= 0 ? shadeColor(ct, shd) : QString();
                    if (shd < 0) fill = styleFill(r, int(rows.size()), cell.col, cell.span, ncols);
                    if (!fill.isEmpty()) cp += " fo:background-color=\"" + fill.toUtf8() + "\"";
                }
                if (tcPr >= 0) {
                    const int va = ct.child(tcPr, "vAlign");
                    if (va >= 0) {
                        const QString v = ct.val(va);
                        cp += v == QLatin1String("center") ? " style:vertical-align=\"middle\"" : v == QLatin1String("bottom") ? " style:vertical-align=\"bottom\"" : " style:vertical-align=\"top\"";
                    }
                }
                qint64 m4[4] = {mar[0], mar[1], mar[2], mar[3]};
                const int tm = tcPr >= 0 ? ct.child(tcPr, "tcMar") : -1;
                if (tm >= 0) {
                    static const char *const names[] = {"top", "left", "bottom", "right"};
                    for (int i = 0; i < 4; ++i) {
                        int n = ct.child(tm, names[i]);
                        if (n < 0 && i == 1) n = ct.child(tm, "start");
                        if (n < 0 && i == 3) n = ct.child(tm, "end");
                        if (n >= 0) m4[i] = clampedInt(ct.attr(n, "w").toDouble());
                    }
                }
                cp += " fo:padding-top=\"" + inchesFromTwips(double(m4[0])).toUtf8() + "\" fo:padding-left=\"" + inchesFromTwips(double(m4[1])).toUtf8() + "\" fo:padding-bottom=\"" +
                      inchesFromTwips(double(m4[2])).toUtf8() + "\" fo:padding-right=\"" + inchesFromTwips(double(m4[3])).toUtf8() + "\"";
            }
            const QString cstyle = m_sink->make("Cell", "table-cell", "", "<style:table-cell-properties" + cp + "/>");
            x += "<table:table-cell table:style-name=\"" + esc(cstyle) + "\" office:value-type=\"string\"";
            if (cell.span > 1) x += " table:number-columns-spanned=\"" + num(cell.span) + "\"";
            if (cell.rowspan > 1) x += " table:number-rows-spanned=\"" + num(cell.rowspan) + "\"";
            x += ">";
            QByteArray inner;
            const QByteArray outerCellText = m_cellText;
            m_cellText = styleText(r, int(rows.size()), cell.col, cell.span, ncols);   // (what the table's style gives the words of the cell)
            emitBlocks(ct, cell.node, &inner, depth + 1, false);
            m_cellText = outerCellText;
            if (inner.isEmpty()) inner = "<text:p text:style-name=\"Standard\"/>";
            x += inner + "</table:table-cell>";
            m_cellsMade += cell.span;
            for (int k = 1; k < cell.span; ++k) x += "<table:covered-table-cell/>";
            col += cell.span;
        }
        x += "</table:table-row>";
    }
    if (inHeader) x += "</table:table-header-rows>";
    x += "</table:table>";
    if (asFrame) {
        // (The text's width, for a table that is a share of it: that of the section this paragraph is in, as the page lays it out.)
        qint64 textWidth = 9360;
        if (m_sectionIndex < m_sections.size()) {
            const SectionInfo &sec = m_sections[m_sectionIndex];
            if (sec.pageW - sec.left - sec.right >= 720) textWidth = qint64(sec.pageW - sec.left - sec.right);
        }
        m_pendingTableFrames += tableFrame(t, placeNode, x, relWidth ? textWidth : gridSum);
    }
    else *out += x;
}

} // namespace jp::office::odt
