// Filling the story from the body of a file: paragraphs and runs become blocks and formatted text, lists become Qt lists, and what is kept
// as XML becomes the pieces of writeprops.h.

#include "render/pictureguard.h"
#include "core/barcodeitem.h"
#include "core/fonts.h"
#include "core/items.h"
#include "core/svg.h"
#include "core/pictureops.h"
#include "office/barcodemarker.h"
#include "core/fieldops.h"
#include "core/writedoc.h"
#include "core/tableops.h"
#include "office/package.h"

#include "core/drawnitems.h"
#include "office/chart.h"
#include "office/diagram.h"
#include "render/diagramdrawing.h"
#include "office/theme.h"
#include "core/tablemodel.h"
#include "core/wordformat.h"
#include "core/writeprops.h"
#include "text/textengine.h"
#include "wml/wmlmathsvg.h"
#include "text/textprops.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFileInfo>
#include <QHash>
#include <QJsonDocument>
#include <QSet>
#include <QFontDatabase>
#include <QRegularExpression>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextList>
#include <atomic>

using namespace jp::office;
using namespace jp::office::wml;

namespace jp::write {

QString shownCharacterStyle(const StyleSheet &sheet, const QString &paragraphStyle, const QString &characterStyle)
{
    if (characterStyle.isEmpty()) return characterStyle;
    const Style *paragraph = sheet.find(paragraphStyle), *character = sheet.find(characterStyle);
    if (paragraph && character && paragraph->name.startsWith(QLatin1String("toc "), Qt::CaseInsensitive) && character->name.compare(QLatin1String("Hyperlink"), Qt::CaseInsensitive) == 0) return QString();
    return characterStyle;
}

namespace {

// The Qt lists of one numbering id, by level: the items go on in the one that is open, and a deeper level's list is closed by an item of a shallower level.
struct NumState {
    QTextList *list[9];
    NumState()
    {
        for (int i = 0; i < 9; ++i) list[i] = nullptr;
    }
};

} // namespace

void WriteDoc::buildStory(const QVector<Block> &body)
{
    m_letteringShapes = m_letteringLetters = m_boxTableCells = m_groupParts = 0;
    m_diagramPictures.clear();
    m_diagramsSeen.clear();
    m_diagramPackages.clear();
    m_diagramImages.clear();
    m_diagramBytes = m_diagramImageBytes = 0;
    m_endnoteRefs.clear();
    fillStory(story(), body, false);
    appendEndnotes();
}

// The most fields that nest in one another that a header or footer shows live (deeper ones show what they last read).
constexpr int kMostFieldNesting = 8;
constexpr int kMostFieldNestingMarked = 32;   // the fields open at once whose runs are marked for Show Field Codes (what is deeper is left unmarked)

// The most paragraphs of a header or footer that are read (the rest is left out).
constexpr int kMostHeaderParagraphs = 400;
// The most objects set at places that a file's pages have, and the most pictures (a file with more has the rest left out).
constexpr int kMostObjects = 20000;
constexpr int kMostImages = 2000;
// The most parts that the groups set in the text have in all (a group's file may hold ten thousand: the parts past this many, over every group of the document, are left out).
constexpr int kMostGroupParts = 20000;
// The most cells of the tables of text boxes that a document has laid out in its boxes (a box whose tables would go over it keeps them as stand-ins).
constexpr int kMostBoxTableCells = 2000;
// The most endnotes that are set after the text (the rest are left out: a reference to one shows only its number), as many as the footnotes that are made into stories.

namespace {
bool drawnTag(const QString &tag)
{
    return tag == QLatin1String("pict") || tag == QLatin1String("drawing") || tag == QLatin1String("AlternateContent") || tag == QLatin1String("object");
}
} // namespace

namespace {

// What an instruction of a field asks to be shown as the flowing document's own: the code of the text engine's field for the page's number
// (in the format the instruction gives, or the section's), the document's page count, or the section's; none for the rest, which show what they read.
QString liveFieldOf(const QString &instruction)
{
    const QStringList words = instruction.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
    if (words.isEmpty()) return QString();
    const QString kind = words.first().toUpper();
    if (kind == QLatin1String("NUMPAGES")) return QStringLiteral("pages");
    if (kind == QLatin1String("SECTIONPAGES")) return QStringLiteral("sectionpages");
    if (kind == QLatin1String("STYLEREF")) {
        // The style's name (quoted or not) and the switches that matter to what is shown; the result the file has is added after them, where the field is made.
        QString name, switches;
        int i = instruction.indexOf(QRegularExpression(QStringLiteral("STYLEREF"), QRegularExpression::CaseInsensitiveOption)) + 8;
        while (i < instruction.size() && instruction[i].isSpace()) ++i;
        if (i < instruction.size() && instruction[i] == QLatin1Char('"')) {
            const int close = instruction.indexOf(QLatin1Char('"'), i + 1);
            name = instruction.mid(i + 1, close < 0 ? -1 : close - i - 1);
            i = close < 0 ? int(instruction.size()) : close + 1;
        } else {
            const int start = i;
            while (i < instruction.size() && !instruction[i].isSpace() && instruction[i] != QLatin1Char('\\')) ++i;
            name = instruction.mid(start, i - start);
        }
        for (; i + 1 < instruction.size(); ++i)
            if (instruction[i] == QLatin1Char('\\')) {
                const QChar letter = instruction[i + 1].toLower();
                if (QStringLiteral("lnwrpt").contains(letter) && !switches.contains(letter)) switches += letter;
                ++i;
            }
        name = name.trimmed().left(256);
        return name.isEmpty() ? QString() : QStringLiteral("styleref:") + switches + QChar(0x1f) + name;
    }
    if (kind != QLatin1String("PAGE")) return QString();
    for (int i = 1; i + 1 < words.size(); ++i)
        if (words[i] == QLatin1String("\\*")) {
            const QString format = words[i + 1];
            if (format == QLatin1String("roman") || format == QLatin1String("ROMAN") || format == QLatin1String("alphabetic") || format == QLatin1String("ALPHABETIC"))
                return QStringLiteral("page:") + (format.startsWith(QLatin1String("alpha"), Qt::CaseInsensitive) ? (format == QLatin1String("alphabetic") ? QStringLiteral("alpha") : QStringLiteral("ALPHA")) : format);
            if (format.compare(QLatin1String("arabic"), Qt::CaseInsensitive) == 0) return QStringLiteral("page:arabic");
        }
    return QStringLiteral("page");
}

// The text an XML text stands for: its character references decoded, the five named (&lt; &gt; &quot; &apos; &amp;) and the numeric ones (&#233; and &#xE9;), each once (the text
// "&amp;#233;" is "&#233;"). A reference to something that is not a character the format allows is left as it was written.
QString unescapedXml(const QString &text)
{
    if (!text.contains(QLatin1Char('&'))) return text;
    static const QRegularExpression reference(QStringLiteral("&(?:#[xX]([0-9A-Fa-f]{1,8})|#([0-9]{1,10})|(lt|gt|quot|apos|amp));"));
    QString out;
    qsizetype last = 0;
    for (auto it = reference.globalMatch(text); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        out += QStringView(text).mid(last, m.capturedStart() - last);
        last = m.capturedEnd();
        if (!m.captured(3).isEmpty()) {
            const QString name = m.captured(3);
            out += name == QLatin1String("lt") ? QLatin1Char('<') : name == QLatin1String("gt") ? QLatin1Char('>') : name == QLatin1String("quot") ? QLatin1Char('"') : name == QLatin1String("apos") ? QLatin1Char('\'') : QLatin1Char('&');
            continue;
        }
        bool ok = false;
        const uint code = m.captured(1).isEmpty() ? m.captured(2).toUInt(&ok, 10) : m.captured(1).toUInt(&ok, 16);
        const bool allowed = ok && (code == 0x9 || code == 0xA || code == 0xD || (code >= 0x20 && code <= 0x10FFFF)) && !(code >= 0xD800 && code <= 0xDFFF) && code != 0xFFFE && code != 0xFFFF;
        if (allowed) out += QString::fromUcs4(reinterpret_cast<const char32_t *>(&code), 1);
        else out += m.captured(0);
    }
    out += QStringView(text).mid(last);
    return out;
}

// The text inside an element kept as written (an instruction's words).
QString textOfXml(const QByteArray &xml)
{
    QString text = QString::fromUtf8(xml);
    text.remove(QRegularExpression(QStringLiteral("<[^>]*>")));
    return unescapedXml(text);
}

// How many expressions the attributes of tags have been looked for with since the program began (one for each name), for a test of the cost of reading a file.
std::atomic<qint64> s_attributeExpressions{0}, s_frameExpressionRuns{0};

// The attribute of a start tag kept as written.
QString attributeOfTag(const QByteArray &xml, const QString &name)
{
    // (The expression of each name is made once: a file can have hundreds of thousands of elements that are asked their attributes.)
    thread_local QHash<QString, QRegularExpression> expressions;
    auto it = expressions.constFind(name);
    if (it == expressions.constEnd()) {
        it = expressions.insert(name, QRegularExpression(QStringLiteral("[\\s:]%1\\s*=\\s*\"([^\"]*)\"").arg(QRegularExpression::escape(name))));
        ++s_attributeExpressions;
    }
    return it->match(QString::fromUtf8(xml.left(4000))).captured(1);
}

// Where an absolute position tab (w:ptab) takes the text after it, as tp::AlignTab says it: "alignment:relativeTo:leader" (right at the margin with no leader when the file says
// nothing: the alignment and the leader are read, as the engine knows them, and nothing else is kept).
QString alignTabOf(const QByteArray &ptab)
{
    const QString alignment = attributeOfTag(ptab, QStringLiteral("alignment")), relativeTo = attributeOfTag(ptab, QStringLiteral("relativeTo")), leader = attributeOfTag(ptab, QStringLiteral("leader"));
    return (alignment == QLatin1String("center") || alignment == QLatin1String("left") ? alignment : QStringLiteral("right")) + QLatin1Char(':') +
           (relativeTo == QLatin1String("indent") ? relativeTo : QStringLiteral("margin")) + QLatin1Char(':') +
           (leader == QLatin1String("dot") || leader == QLatin1String("hyphen") || leader == QLatin1String("underscore") || leader == QLatin1String("middleDot") ? leader : QStringLiteral("none"));
}

// Whether a font a symbol names is a symbol font (its characters are pictures of its own).
bool isSymbolFontName(const QString &font)
{
    const QString lower = font.toLower();
    return lower == QLatin1String("symbol") || lower.contains(QLatin1String("dings")) || lower.contains(QLatin1String("marlett")) || lower.contains(QLatin1String("mt extra"));
}

// Whether a note's reference says its mark follows it as text, in the run (w:customMarkFollows): it shows no number of its own and takes none.
// How an equation or a styled letter is set where its format does not say (layout only, never written): an equation's letters italic, bold, or neither as most of them are, the
// letters of the mathematical alphanumeric block as the style they stand for, and a double-struck one in the bundled face that has it.
void setMathLook(QTextCharFormat *format, const Inline &in)
{
    const bool equation = in.kind == Inline::ParaAtom && (in.tag == QLatin1String("oMath") || in.tag == QLatin1String("oMathPara"));
    const bool styled = in.kind == Inline::RunAtom && in.tag == QLatin1String("t");
    if ((!equation && !styled) || in.key.isEmpty()) return;
    if (in.key == QLatin1String("d")) format->setProperty(tp::DisplayFamily, QStringLiteral("DejaVu Sans"));
    else format->setProperty(tp::DisplayStyle, in.key);
}

// The alignment of a paragraph that holds nothing but equations that are paragraphs of their own (m:oMathPara): the group is centered unless its properties say left or right;
// -1 for any other paragraph. (Blanks, bookmarks, and the like beside them do not count.)
int displayMathAlignment(const Paragraph &p)
{
    bool found = false;
    QString jc;
    for (const Inline &in : p.content) {
        if (in.kind == Inline::Text) {
            if (!in.text.trimmed().isEmpty()) return -1;
        } else if (in.kind == Inline::RunAtom) {
            return -1;
        } else if (in.tag == QLatin1String("oMathPara")) {
            found = true;
            static const QRegularExpression align(QStringLiteral("<(?:[\\w.-]+:)?oMathParaPr>\\s*<(?:[\\w.-]+:)?jc\\s[^>]*?val=\"(\\w+)\""));
            if (jc.isEmpty()) jc = align.match(QString::fromUtf8(in.raw.left(600))).captured(1);
        } else if (in.tag == QLatin1String("oMath")) {
            return -1;
        }
    }
    if (!found) return -1;
    return jc == QLatin1String("left") ? int(Qt::AlignLeft) : jc == QLatin1String("right") ? int(Qt::AlignRight) : int(Qt::AlignHCenter);
}

// What a legacy form field shows where its result has no text of its own, from its begin mark's XML (the field's w:ffData): a check box its box (checked or not; as large as the
// text, whatever size it states: the run's own size is what is written back), a text field its default text, a drop-down the entry it has chosen (the `result` the file kept, else its `default`, else the first).
struct FormShown {
    QString text;
    bool box = false;
};

FormShown formShownOf(const QByteArray &begin)
{
    FormShown shown;
    if (!begin.contains("ffData")) return shown;
    auto unescaped = [](const QString &text) { return unescapedXml(text); };
    // (A list's entry is an element named listEntry, with or without a prefix; one whose name only begins so, listEntryNote, is not.)
    static const QRegularExpression entry(QStringLiteral("<(?:[\\w.-]+:)?listEntry(?=[\\s/>])[^>]*?[\\s:]val\\s*=\\s*\"([^\"]*)\"")), resultAt(QStringLiteral("<w:result[^>]*?[\\s:]val\\s*=\\s*\"(-?\\d+)\"")),
        defaultAt(QStringLiteral("<w:default[^>]*?[\\s:]val\\s*=\\s*\"([^\"]*)\"")), checkedAt(QStringLiteral("<w:checked\\b([^>]*)>")),
        valueOf(QStringLiteral("[\\s:]val\\s*=\\s*\"([^\"]*)\""));
    const QString raw = QString::fromUtf8(begin);
    if (begin.contains("ddList")) {
        QStringList entries;
        for (auto m = entry.globalMatch(raw); m.hasNext() && entries.size() < 4000;) entries << m.next().captured(1);
        if (entries.isEmpty()) return shown;
        const QRegularExpressionMatch result = resultAt.match(raw), def = defaultAt.match(raw);
        const int chosen = result.hasMatch() ? result.captured(1).toInt() : def.hasMatch() ? std::max(def.captured(1).toInt(), 0) : 0;
        shown.text = unescaped(entries.value(std::clamp(chosen, 0, int(entries.size()) - 1)));
    } else if (begin.contains("checkBox")) {
        // (A `checked` element is the state, whatever the default says; it is on unless it says off.)
        bool checked = false;
        if (const QRegularExpressionMatch m = checkedAt.match(raw); m.hasMatch()) {
            const QRegularExpressionMatch v = valueOf.match(m.captured(1));
            const QString value = v.captured(1).toLower();
            checked = !(v.hasMatch() && (value == QLatin1String("0") || value == QLatin1String("false") || value == QLatin1String("off")));
        } else if (const QRegularExpressionMatch d = defaultAt.match(raw); d.hasMatch()) {
            const QString value = d.captured(1).toLower();
            checked = value == QLatin1String("1") || value == QLatin1String("true") || value == QLatin1String("on");
        }
        shown.text = QString(QChar(checked ? 0x2612 : 0x2610));
        shown.box = true;
    } else if (begin.contains("textInput")) {
        if (const QRegularExpressionMatch m = defaultAt.match(raw); m.hasMatch()) shown.text = unescaped(m.captured(1)).left(4000);
    }
    return shown;
}

// How a form field's shown text is set: a box in the bundled face that has it.
void setFormLook(QTextCharFormat *format, const FormShown &shown)
{
    if (!shown.box) return;
    format->setProperty(tp::DisplayFamily, QStringLiteral("DejaVu Sans"));
}

bool markFollows(const QByteArray &reference)
{
    const QString value = attributeOfTag(reference, QStringLiteral("customMarkFollows"));
    return !value.isEmpty() && value != QLatin1String("0") && value != QLatin1String("false") && value != QLatin1String("off");
}

// Whether a tracked change deleted (or moved away) what an element is: `tag` is a revision container's name.
bool isDeletedRevision(const QString &tag) { return tag == QLatin1String("del") || tag == QLatin1String("moveFrom"); }

// A paragraph's mark that a tracked change deleted (a revision child of the mark's run properties).
bool markIsDeleted(const ParaProps &p)
{
    if (!p.markRun) return false;
    static const QRegularExpression deleted(QStringLiteral("^<[^\\s:>/]+:(del|moveFrom)[\\s/>]"));
    for (const RawChild &ch : p.markRun->extra)
        if (deleted.match(QString::fromUtf8(ch.xml.left(60))).hasMatch()) return true;
    return false;
}

// What a format is for text that a tracked change deleted: left out of the lines as hidden text is, but still the story's (the file keeps it). The format
// says whether it hid the text already (the file's own w:vanish, or its style's): that is what is written back, and the hiding that deleting adds is not.
QTextCharFormat asDeleted(QTextCharFormat format)
{
    format.setProperty(prop::TrackedDeleted, format.boolProperty(tp::HiddenText) ? prop::HiddenAlready : prop::HiddenByDeletion);
    format.setProperty(tp::HiddenText, true);
    return format;
}

// A format with the look of the tracked change it is in (tp::Revision: 1 inserted, 2 deleted, 3 moved away, 4 moved here; `author` is a place in the document's list of people), for the lines
// to mark. Text the file itself hides (w:vanish) is no text of the lines when the deletion is shown, and keeps no mark.
QTextCharFormat inRevision(QTextCharFormat f, int kind, int author, bool alsoInserted = false)
{
    if (kind <= 0) return f;
    if ((kind == 2 || kind == 3) && f.intProperty(prop::TrackedDeleted) == prop::HiddenAlready) return f;
    f.setProperty(tp::Revision, kind);
    f.setProperty(tp::RevisionAuthor, author);
    if (alsoInserted && (kind == 2 || kind == 3)) f.setProperty(tp::RevisionInserted, true);
    return f;
}

// The kind of tracked change a revision container's name is (see inRevision), 0 for any other element.
int revisionKindOf(const QString &tag)
{
    return tag == QLatin1String("ins") ? 1 : tag == QLatin1String("del") ? 2 : tag == QLatin1String("moveFrom") ? 3 : tag == QLatin1String("moveTo") ? 4 : 0;
}

// A paragraph of a header or footer in the form it is edited in: each field that begins and ends in it is one atom (kFieldGroupTag) of the runs that make it, written back as they
// were, which the story shows as one character with the result the field has (its live code where the pages answer it). A field whose pieces stand among tags that begin or end
// outside it, or one the paragraph ends inside, is left as the atoms it is.
Block withFieldsAsAtoms(const Block &block, int *styleRefs)
{
    const QVector<Inline> &c = block.para.content;
    bool any = false;
    for (const Inline &in : c)
        if ((in.kind == Inline::RunAtom && in.tag == QLatin1String("fldChar")) || (in.kind == Inline::ParaAtom && in.tag == QLatin1String("fldSimple"))) {
            any = true;
            break;
        }
    if (!any) return block;
    Block out = block;
    out.para.content.clear();
    auto isMark = [](const Inline &x, const char *key) { return x.kind == Inline::RunAtom && x.tag == QLatin1String("fldChar") && x.key == QLatin1String(key); };
    auto isSimple = [](const Inline &x, Inline::Role role) { return x.kind == Inline::ParaAtom && x.tag == QLatin1String("fldSimple") && x.role == role; };
    for (int i = 0; i < c.size();) {
        if (!isMark(c[i], "begin") && !isSimple(c[i], Inline::Open)) {
            out.para.content.push_back(c[i]);
            ++i;
            continue;
        }
        int depth = 0, end = -1;
        for (int k = i; k < c.size() && end < 0; ++k) {
            if (isMark(c[k], "begin") || isSimple(c[k], Inline::Open)) ++depth;
            else if ((isMark(c[k], "end") || isSimple(c[k], Inline::Close)) && --depth <= 0) end = k;
        }
        const bool ended = end >= 0;
        if (!ended) end = int(c.size()) - 1;
        // The tags inside it must come in pairs.
        bool paired = ended;
        QStringList open;
        for (int k = i; k <= end && paired; ++k) {
            const Inline &x = c[k];
            if (x.kind != Inline::ParaAtom || x.tag == QLatin1String("fldSimple")) continue;
            if (x.role == Inline::Open) {
                open << x.tag;
            } else if (x.role == Inline::Close) {
                if (open.isEmpty() || open.last() != x.tag) paired = false;
                else open.removeLast();
            }
        }
        if (!open.isEmpty()) paired = false;
        if (!paired) {
            for (int k = i; k <= end; ++k) out.para.content.push_back(c[k]);
            i = end + 1;
            continue;
        }
        // What the field is: its code (the instruction of the outermost), the text of its result, and the properties of the first of that text.
        QString instruction, result;
        RunProps look = c[i].props;
        bool separated = isSimple(c[i], Inline::Open), looked = false;
        int nesting = 0;
        if (separated)
            instruction = QString(attributeOfTag(c[i].raw, QStringLiteral("instr"))).replace(QLatin1String("&quot;"), QLatin1String("\"")).replace(QLatin1String("&apos;"), QLatin1String("'")).replace(QLatin1String("&lt;"), QLatin1String("<")).replace(QLatin1String("&gt;"), QLatin1String(">")).replace(QLatin1String("&amp;"), QLatin1String("&"));
        QVector<Inline> runs;
        for (int k = i; k <= end; ++k) {
            const Inline &x = c[k];
            if (isMark(x, "begin") || isSimple(x, Inline::Open)) ++nesting;
            else if (isMark(x, "end") || isSimple(x, Inline::Close)) --nesting;
            else if (isMark(x, "separate") && nesting == 1) separated = true;
            else if (x.kind == Inline::RunAtom && x.tag == QLatin1String("instrText") && nesting == 1 && !separated) instruction += textOfXml(x.raw);
            else if (x.kind == Inline::Text && separated && !x.text.isEmpty()) {
                result += x.text;
                if (!looked && !x.text.trimmed().isEmpty()) {
                    look = x.props;
                    looked = true;
                }
            }
            runs.push_back(x);   // (each run keeps the properties it has: a field's runs need not look alike)
        }
        Inline group;
        group.kind = Inline::ParaAtom;
        group.role = Inline::Single;
        group.tag = kFieldGroupTag;
        group.props = look;
        group.raw = inlinesXml(runs, 0, runs.size());
        group.display = result;
        QString live = liveFieldOf(instruction);
        if (live.startsWith(QLatin1String("styleref:"))) live += QChar(0x1f) + result.left(1000) + QChar(0x1f) + QString::number(++*styleRefs);
        group.key = live;
        if (live.isEmpty() && result.trimmed().isEmpty() && isMark(c[i], "begin"))
            if (const FormShown form = formShownOf(c[i].raw); !form.text.isEmpty()) group.display = form.text;
        out.para.content.push_back(group);
        i = end + 1;
    }
    return out;
}

// The blocks of a header or footer part that the program shows (kMostHeaderParagraphs paragraphs, those of the cells of a table counted), and the rest of the part as elements kept as
// written. A table is cut between its rows: the rows past the limit are one piece kept as XML, among the pieces kept between the rows (so they go back where they were); a table whose
// first row would pass the limit is kept whole. The paragraph that follows a cut table is shown too (what is kept after it goes after a paragraph that is not in its cells). The page
// shows this and so does the form the part is edited in: what is shown does not change as the part is opened for editing.
void boundedBlocks(const QVector<Block> &in, QVector<Block> *shown, QVector<Block> *kept)
{
    struct Row {
        qsizetype last;
        int paragraphs;
    };
    const qsizetype n = in.size();
    int paragraphs = 0;
    bool over = false, wantParagraph = false;
    auto keep = [&](const Block &b) {
        Block k = b;
        if (!b.isRaw) {
            k = Block();
            k.isRaw = true;
            k.raw = blockXml(b);
        }
        kept->push_back(k);
    };
    auto isStructure = [](const Block &b) {
        return b.isRaw && b.role != Inline::Single && (b.tag == QLatin1String("tbl") || b.tag == QLatin1String("tr") || b.tag == QLatin1String("tc"));
    };
    for (qsizetype i = 0; i < n; ++i) {
        const Block &b = in[i];
        if (over) {
            keep(b);
            continue;
        }
        if (!(isStructure(b) && b.tag == QLatin1String("tbl") && b.role == Inline::Open)) {
            if (!b.isRaw) {
                if (wantParagraph) {
                    over = true;   // (this one, and no more)
                } else if (paragraphs >= kMostHeaderParagraphs) {
                    over = true;
                    keep(b);
                    continue;
                }
                ++paragraphs;
                wantParagraph = false;
            }
            shown->push_back(b);
            continue;
        }
        // A table: where it ends, and its rows (a row has the paragraphs of its cells, and of the tables in them).
        qsizetype end = n - 1;
        QVector<Row> rows;
        int tables = 0, parts = 0;
        for (qsizetype k = i; k < n; ++k) {
            const Block &x = in[k];
            if (isStructure(x)) {
                const int step = x.role == Inline::Open ? 1 : -1;
                if (x.tag == QLatin1String("tbl")) tables += step;
                else if (x.tag == QLatin1String("tr") && tables == 1 && x.role == Inline::Open) rows.push_back({k, 0});
                else if (x.tag == QLatin1String("tr") && tables == 1 && !rows.isEmpty()) rows.last().last = k;
                parts += step;
                if (tables == 0) {
                    end = k;
                    break;
                }
            } else if (!x.isRaw && !rows.isEmpty()) {
                ++rows.last().paragraphs;
            }
        }
        const bool closed = tables == 0 && parts == 0;
        int fit = 0, sum = paragraphs;
        while (closed && fit < rows.size() && sum + rows[fit].paragraphs <= kMostHeaderParagraphs) sum += rows[fit++].paragraphs;
        if (!closed || (fit == 0 && !rows.isEmpty())) {
            for (qsizetype k = i; k <= end; ++k) keep(in[k]);
            over = true;
            continue;
        }
        if (fit == rows.size()) {
            for (qsizetype k = i; k <= end; ++k) shown->push_back(in[k]);
            paragraphs = sum;
            i = end;
            continue;
        }
        // Cut after row `fit - 1`: the rows from there to the table's end are kept, in the table.
        for (qsizetype k = i; k <= rows[fit - 1].last; ++k) shown->push_back(in[k]);
        Block rest;
        rest.isRaw = true;
        for (qsizetype k = rows[fit - 1].last + 1; k < end; ++k) rest.raw += blockXml(in[k]);
        shown->push_back(rest);
        shown->push_back(in[end]);
        paragraphs = sum;
        wantParagraph = true;
        i = end;
    }
}

// The blocks of a header or footer part for the form it is edited in: those the page shows, with the fields of their paragraphs as atoms; the rest, kept as written, goes back after the
// last of the paragraphs.
void blocksForEditing(const QVector<Block> &in, QVector<Block> *out, QVector<Block> *overflow)
{
    QVector<Block> shown;
    boundedBlocks(in, &shown, overflow);
    int styleRefs = 0;
    for (const Block &b : shown) out->push_back(b.isRaw ? b : withFieldsAsAtoms(b, &styleRefs));
}

// The properties of a frame (w:framePr, an element of a paragraph's properties kept as written), by their local names; empty for something that is not one.
QHash<QString, QString> framePropertiesOf(const QVector<RawChild> &extra, QByteArray *xml)
{
    static const QRegularExpression isFrame(QStringLiteral("^<(?:[\\w.-]+:)?framePr[\\s/>]"));
    static const QRegularExpression attribute(QStringLiteral("\\s(?!xmlns)(?:[\\w.-]+:)?([\\w.-]+)\\s*=\\s*\"([^\"]*)\""));
    QHash<QString, QString> out;
    for (const RawChild &ch : extra) {
        if (!ch.xml.contains("framePr")) continue;   // (the usual child has none: no need of the expression)
        const QString head = QString::fromUtf8(ch.xml.left(3000));
        ++s_frameExpressionRuns;
        if (!isFrame.match(head).hasMatch()) continue;
        *xml = ch.xml;
        const int close = head.indexOf(QLatin1Char('>'));
        auto it = attribute.globalMatch(head.left(close < 0 ? head.size() : close));
        while (it.hasNext()) {
            const QRegularExpressionMatch m = it.next();
            out.insert(m.captured(1), m.captured(2));
        }
        break;
    }
    return out;
}

// The frame properties a paragraph style has (its own and those of the styles it is based on, the nearer over the others, attribute by attribute): made once for a style.
struct StyleFrame {
    QHash<QString, QString> attributes;
    bool present = false;   // (some style of the chain has a frame, whatever it says)
};

StyleFrame styleFrameOf(const StyleSheet &sheet, const QString &styleId)
{
    QVector<const Style *> chain;
    for (QString at = styleId; !at.isEmpty() && chain.size() < 32;) {
        const Style *st = sheet.find(at);
        if (!st || chain.contains(st)) break;
        chain.push_back(st);
        at = st->basedOn;
    }
    StyleFrame out;
    for (int i = int(chain.size()) - 1; i >= 0; --i) {
        QByteArray here;
        const QHash<QString, QString> at = framePropertiesOf(chain[i]->pPr.extra, &here);
        if (here.isEmpty()) continue;
        out.present = true;
        for (auto it = at.cbegin(); it != at.cend(); ++it) out.attributes.insert(it.key(), it.value());
    }
    return out;
}

// The properties of the frame a paragraph is in: those of its style with its own over them, attribute by attribute. A paragraph of a style that sets a frame is in one
// whether or not it says so. `key` is what the properties come to (the paragraphs next to one another with the same are one frame); empty for a paragraph that is in none.
// `styles` has what each style gives, as they are asked for.
QHash<QString, QString> frameOfParagraph(const StyleSheet &sheet, const QString &styleId, const QVector<RawChild> &direct, QByteArray *key, QHash<QString, StyleFrame> *styles)
{
    auto found = styles->find(styleId);
    if (found == styles->end()) found = styles->insert(styleId, styleFrameOf(sheet, styleId));
    QHash<QString, QString> merged = found->attributes;
    QByteArray own;
    const QHash<QString, QString> mine = framePropertiesOf(direct, &own);
    for (auto it = mine.cbegin(); it != mine.cend(); ++it) merged.insert(it.key(), it.value());
    if (!found->present && own.isEmpty()) {
        key->clear();
        return {};
    }
    QStringList names = merged.keys();
    names.sort();
    key->clear();
    for (const QString &n : names) *key += n.toUtf8() + '=' + merged.value(n).toUtf8() + ';';
    if (key->isEmpty()) *key = "frame";
    return merged;
}

// The object a frame is, from its properties: where it is set (from the text, the margin, or the page, by an offset or at the start, middle, or end), how wide and how tall,
// the room round it, and how the text goes round it.
flow::FloatingObject frameObjectOf(const QHash<QString, QString> &at)
{
    using FO = flow::FloatingObject;
    auto points = [&](const char *name) { return std::clamp(std::isfinite(at.value(QString::fromLatin1(name)).toDouble()) ? at.value(QString::fromLatin1(name)).toDouble() / 20.0 : 0.0, -10000.0, 10000.0); };
    FO o;
    o.item = std::make_shared<TextItem>();
    o.frameWidth = std::max(0.0, points("w"));
    // (A height that is given is at least that, unless the frame says its height is the text's, or exactly that.)
    const QString rule = at.value(QStringLiteral("hRule"));
    o.frameHeight = rule == QLatin1String("auto") ? 0.0 : std::max(0.0, points("h"));
    o.frameExactHeight = rule == QLatin1String("exact");
    const QString hAnchor = at.value(QStringLiteral("hAnchor")), vAnchor = at.value(QStringLiteral("vAnchor"));
    o.hRel = hAnchor == QLatin1String("margin") ? FO::Rel::Margin : hAnchor == QLatin1String("page") ? FO::Rel::Page : FO::Rel::Column;
    o.vRel = vAnchor == QLatin1String("margin") ? FO::Rel::Margin : vAnchor == QLatin1String("page") ? FO::Rel::Page : FO::Rel::Paragraph;
    o.dx = points("x");
    o.dy = points("y");
    const QString xAlign = at.value(QStringLiteral("xAlign")), yAlign = at.value(QStringLiteral("yAlign"));
    // (Across, inside and outside are the side of the binding and the side away from it, by the page's number; down, inside is the top and outside the foot.)
    o.hAlign = xAlign == QLatin1String("center") ? FO::Align::Center : xAlign == QLatin1String("right") ? FO::Align::End : xAlign == QLatin1String("left") ? FO::Align::Start
               : xAlign == QLatin1String("outside") ? FO::Align::Outside : xAlign == QLatin1String("inside") ? FO::Align::Inside : FO::Align::None;
    o.vAlign = yAlign == QLatin1String("center") ? FO::Align::Center : yAlign == QLatin1String("bottom") || yAlign == QLatin1String("outside") ? FO::Align::End
               : yAlign == QLatin1String("top") || yAlign == QLatin1String("inside") ? FO::Align::Start : FO::Align::None;
    const double hSpace = std::max(0.0, points("hSpace")), vSpace = std::max(0.0, points("vSpace"));
    o.gap = QMarginsF(hSpace, vSpace, hSpace, vSpace);
    const QString wrap = at.value(QStringLiteral("wrap"));
    o.wrap = wrap == QLatin1String("none") ? FO::Wrap::None : wrap == QLatin1String("notBeside") ? FO::Wrap::TopBottom : FO::Wrap::Square;
    // A drop cap is a frame at the start of its paragraph, which the text goes round.
    if (!at.value(QStringLiteral("dropCap")).isEmpty() && at.value(QStringLiteral("dropCap")) != QLatin1String("none")) {
        o.hRel = FO::Rel::Column;
        o.vRel = FO::Rel::Paragraph;
        o.dx = o.dy = 0;
        o.hAlign = FO::Align::Start;
        o.vAlign = FO::Align::None;
        o.wrap = FO::Wrap::Square;
        o.frameShrinks = true;
    }
    return o;
}

} // namespace

QString liveFieldFor(const QString &instruction) { return liveFieldOf(instruction); }

qint64 attributeExpressionsMadeForTest() { return s_attributeExpressions.load(); }
qint64 frameExpressionRunsForTest() { return s_frameExpressionRuns.load(); }

// Fills `story` from the elements of a body or of a header or footer. A header's or footer's (`header`) fields for the page's number and the page
// counts are live fields of the text engine, its tables and pictures are left out, and a paragraph in a frame is set aligned as the frame is.
void WriteDoc::fillStory(QTextDocument *story, const QVector<Block> &bodyIn, bool header, const QString &part, bool headerFooter, bool append, int insertAt, bool editable)
{
    story->setProperty(kTableStoreProperty, QVariant::fromValue(quintptr(&m_flow->tables)));   // (the cells' records are the document's, whichever story the cells are in)
    if (story == this->story() && !m_refreshingCopies) m_endnoteSeqValid = false;   // (the story is made anew: the references are looked for again; a copy of a note set again alone has none)
    QVector<Block> prepared, overflow;
    // (A header's or footer's: the page shows, and the form it is edited in has, the same first part of it.)
    if (editable && append) {
        // (The endnotes the pages set are in the form the text is in, and no more than the pages set of them: what is shown is bounded by the most endnote paragraphs, not by a header's.)
        int styleRefs = 0;
        for (const Block &b : bodyIn) prepared.push_back(b.isRaw ? b : withFieldsAsAtoms(b, &styleRefs));
    } else if (editable) {
        blocksForEditing(bodyIn, &prepared, &overflow);
    }
    else if (headerFooter && !append) boundedBlocks(bodyIn, &prepared, &overflow);
    const QVector<Block> &body = editable || (headerFooter && !append) ? prepared : bodyIn;
    const StyleSheet &sheet = m_wml.styles;
    const Theme *thm = theme();
    const QString defaultStyle = defaultParagraphStyle();

    QTextCursor c(story);
    c.beginEditBlock();
    bool firstBlock = true;
    if (append) {
        if (insertAt >= 0) c.setPosition(std::min(insertAt, story->characterCount() - 1));   // (the end of a section's last paragraph, for its endnotes)
        else c.movePosition(QTextCursor::End);
        firstBlock = false;
    }
    auto startBlock = [&](const QTextBlockFormat &bf, const QTextCharFormat &cf) {
        if (firstBlock) {
            c.setBlockFormat(bf);
            c.setBlockCharFormat(cf);
            firstBlock = false;
        } else {
            c.insertBlock(bf, cf);
        }
    };

    // (The changes of a header, a footer, or a note are marked when it is in the form it is edited in: as the text's are, for Show Markup and the views of Display for Review.)
    const bool markRevisions = !header || editable;
    QHash<QByteArray, QTextCharFormat> formats;
    const TableLayer *layer = nullptr;   // what the style of the table that the paragraphs are in gives them
    auto formatOf = [&](const QString &paraStyle, const RunProps &props) {
        const QByteArray key = paraStyle.toUtf8() + '\x01' + runPropsXml(props) + (layer ? '\x02' + layer->key.toUtf8() : QByteArray());
        auto it = formats.constFind(key);
        if (it != formats.constEnd()) return it.value();
        const QString characterStyle = shownCharacterStyle(sheet, paraStyle, props.style);
        RunProps resolved = sheet.run(paraStyle, characterStyle, layer);
        resolved.overlay(props);
        resolved.extra = props.extra;
        resolved.style = props.style;
        QTextCharFormat f = charFormatOf(resolved, thm, &props);
        // (A border the run has, w:bdr: the run's own, else its character style's, else its paragraph's style's (and the styles they are based on): style, width in eighths of a
        // point (twelve points at most), room (thirty-one at most), and color.)
        {
            QByteArray xml;
            auto of = [&](const QVector<RawChild> &extra) {
                for (const RawChild &ch : extra)
                    if (ch.xml.startsWith("<w:bdr")) return ch.xml;
                return QByteArray();
            };
            xml = of(props.extra);
            for (const QString &styleId : {characterStyle, paraStyle}) {
                QString id = styleId;
                for (int depth = 0; xml.isEmpty() && !id.isEmpty() && depth < 20; ++depth) {
                    const Style *st = sheet.find(id);
                    if (!st) break;
                    xml = of(st->rPr.extra);
                    id = st->basedOn;
                }
            }
            const QString style = attributeOfTag(xml, QStringLiteral("val")), color = attributeOfTag(xml, QStringLiteral("color"));
            if (!style.isEmpty() && style != QLatin1String("nil") && style != QLatin1String("none"))
                f.setProperty(tp::RunBorder, style + QLatin1Char(';') + QString::number(std::clamp(attributeOfTag(xml, QStringLiteral("sz")).toInt(), 1, 96)) + QLatin1Char(';') +
                                                 QString::number(std::clamp(attributeOfTag(xml, QStringLiteral("space")).toInt(), 0, 31)) + QLatin1Char(';') + (color.compare(QLatin1String("auto"), Qt::CaseInsensitive) == 0 ? QString() : color));
        }
        if (!f.hasProperty(tp::Language))
            if (const QString language = styleLanguage(paraStyle, props.style); !language.isEmpty() && language != proofingLanguage()) f.setProperty(tp::Language, language);
        formats.insert(key, f);
        return f;
    };

    QHash<int, NumState> numbering;
    QHash<QString, StyleFrame> styleFrames;   // (the frame each paragraph style gives, made when first asked)
    QHash<QString, ParaProps> baselines;
    QVector<Block> pending;   // body elements kept as XML that wait for the next paragraph
    TableBuilder tables(m_flow.get(), &sheet, m_wml.compatMode, body);

    // The paragraphs that end a section whose next one is continuous.
    QVector<bool> continuousAfter(header ? 0 : int(body.size()), false);
    if (!header) {
        bool nextContinuous = m_wml.lastSection.type == QLatin1String("continuous");
        for (int i = int(body.size()) - 1; i >= 0; --i)
            if (!body[i].isRaw && body[i].para.props.section) {
                continuousAfter[i] = nextContinuous;
                // (A section of this one paragraph that begins a page of its own keeps its line: it is the page's first, and the section after it goes on below it. A table between is text.)
                if (continuousAfter[i] && body[i].para.props.section->type != QLatin1String("continuous")) {
                    int before = i - 1;
                    while (before >= 0 && body[before].isRaw && body[before].tag.isEmpty()) --before;
                    if (before >= 0 && !body[before].isRaw && body[before].para.props.section) continuousAfter[i] = false;
                }
                nextContinuous = body[i].para.props.section->type == QLatin1String("continuous");
            }
    }
    // The width of the text of the section each paragraph is in (the paragraph that ends a section is in it, and those before it are): what a rule that is a share of the text's is a
    // share of, less its paragraph's indents.
    QVector<double> sectionText(int(body.size()), 0.0);
    {
        double next = sectionTextWidth(m_tailSection ? *m_tailSection : m_wml.lastSection);
        for (int i = int(body.size()) - 1; i >= 0; --i) {
            if (!body[i].isRaw && body[i].para.props.section) next = sectionTextWidth(*body[i].para.props.section);
            sectionText[i] = next;
        }
    }
    int paragraphsMade = 0, endnoteNumber = m_endnoteStart - 1, blockNumber = -1;
    int fieldsNumbered = 0;   // (the fields of the text are numbered in the order they come, so that the same file always fills the same story)
    const int mostParagraphs = append ? kMostEndnoteParagraphs : kMostHeaderParagraphs;
    int styleRefsMade = 0;   // (each field that shows a paragraph style's text has a number in its code: two next to one another in one format would be one fragment of the text)
    // The format the endnote references of each paragraph are numbered in: its section's own (w:endnotePr of the section), else the settings'. Found as sectionText is, from
    // the sections as the file has them, for the story of the text alone.
    // (And whether its notes are set at the end of the section, which the section says (w:pos), else the settings.)
    QVector<QString> endnoteFormats;
    QVector<bool> endnotesAtSectionEnd;
    if (!header) {
        endnoteFormats.resize(int(body.size()));
        endnotesAtSectionEnd.resize(int(body.size()));
        auto numberingOf = [&](const office::wml::SectionProps &section) {
            office::wml::NoteNumbering own = office::wml::noteNumberingOf(section, "endnotePr");
            if (own.format.isEmpty()) own.format = m_endnoteFormat;
            if (own.position.isEmpty()) own.position = m_endnotePosition;
            return own;
        };
        office::wml::NoteNumbering next = numberingOf(m_wml.lastSection);
        bool anyAtEnd = next.position == QLatin1String("sectEnd");
        for (int i = int(body.size()) - 1; i >= 0; --i) {
            if (!body[i].isRaw && body[i].para.props.section) next = numberingOf(*body[i].para.props.section);
            endnoteFormats[i] = next.format;
            endnotesAtSectionEnd[i] = next.position == QLatin1String("sectEnd");
            anyAtEnd = anyAtEnd || endnotesAtSectionEnd[i];
        }
        if (!append) m_endnotesAtSectionEnds = anyAtEnd;
    }
    int sectionNo = 0;   // (the sections that have ended so far: the one the paragraph is in)
    auto lineWidth = [&]() {
        const double cell = tables.cellWidth();
        const QTextBlockFormat now = c.blockFormat();
        return std::max(1.0, (cell > 0 ? cell : sectionText.value(blockNumber, 468.0)) - now.leftMargin() - now.rightMargin());
    };
    // The frame of the paragraph before (its properties as written, and its key): the paragraphs next to one another that have the same properties are one frame.
    QByteArray lastFrameXml;
    int lastFrameKey = 0;
    for (const Block &blk : body) {
        ++blockNumber;
        // (A header's or footer's tables are laid out as the body's are: the parts of one are the blocks that make the cells; other raw elements are left out.)
        if (header && !editable && ((blk.isRaw && !tables.isStructural(blk)) || (!(headerFooter && !append) && (paragraphsMade >= mostParagraphs || (!blk.isRaw && ++paragraphsMade > mostParagraphs))))) continue;
        if (tables.isStructural(blk) || blk.isRaw) lastFrameKey = 0;
        if (tables.isStructural(blk)) {
            // The parts of a table (its start, rows, and cells) become the records of the cells that its paragraphs are given. What was kept after a cell's last
            // paragraph goes after it; for a cell that ends in a table, with the cell.
            if (blk.role == Inline::Close && blk.tag == QLatin1String("tc") && !pending.isEmpty()) {
                if (c.blockFormat().intProperty(flow::fp::Cell) == tables.key() && tables.key() != 0) {
                    QTextBlockFormat last = c.blockFormat();
                    setStored(last, prop::RawAfter, packBlocks(pending));
                    c.setBlockFormat(last);
                } else {
                    tables.addTail(pending);
                }
                pending.clear();
            }
            tables.setTextWidth(sectionText.value(blockNumber, 468.0));
            tables.take(blk, &pending);
            layer = tables.layer();
            continue;
        }
        if (blk.isRaw) {
            if (blk.display.isEmpty()) {
                pending.push_back(blk);
                continue;
            }
            // An element kept as XML that is shown: a stand-in paragraph that can't be edited.
            QTextBlockFormat pf;
            pf.setAlignment(Qt::AlignHCenter);
            pf.setTopMargin(6);
            pf.setBottomMargin(6);
            if (tables.key()) pf.setProperty(flow::fp::Cell, tables.key());
            setStored(pf, prop::RawBlock, packBlocks({blk}));
            if (!pending.isEmpty()) {
                setStored(pf, prop::RawBefore, packBlocks(pending));
                pending.clear();
            }
            QTextCharFormat pc;
            pc.setFontPointSize(10);
            pc.setFontItalic(true);
            pc.setForeground(QBrush(QColor(0x80, 0x80, 0x80)));
            pc.setProperty(tp::ThemeFont, QStringLiteral("minor"));
            pc.setProperty(tp::Field, QStringLiteral("raw:") + blk.display);
            startBlock(pf, pc);
            c.insertText(QString(QChar::ObjectReplacementCharacter), pc);
            continue;
        }

        const Paragraph &p = blk.para;
        const ParaProps &direct = p.props;
        const QString styleId = direct.style.isEmpty() ? defaultStyle : direct.style;
        const ParaProps base = sheet.paragraph(styleId, layer);
        int numId = direct.numId ? *direct.numId : base.numId.value_or(0);
        const int level = std::clamp(direct.ilvl ? *direct.ilvl : base.ilvl.value_or(0), 0, 8);
        if (numId > 0 && !m_wml.numbering.levelOf(numId, level)) numId = 0;
        // (The list's indents are the style's to override when the style says the paragraph is numbered, and the paragraph's own numbering
        // overrides its style's.)
        const bool numberedByItself = direct.numId.has_value();
        ParaProps resolved = numId > 0 ? baselineParagraph(styleId, numId, level, numberedByItself, &baselines, layer) : base;
        resolved.overlay(direct);
        // (What the paragraph keeps as written is its own, not its style's.)
        resolved.extra = direct.extra;
        resolved.spacingAttrs = direct.spacingAttrs;
        resolved.indAttrs = direct.indAttrs;
        resolved.numExtra = direct.numExtra;
        resolved.style = styleId;
        resolved.numId = numId;
        resolved.ilvl = level;
        QTextBlockFormat bf = paragraphFormatOf(resolved);
        // (A paragraph that named no style, in a file that flags none as its default: it is saved as it was, naming none.)
        if (direct.style.isEmpty() && sheet.defaultId(QStringLiteral("paragraph")).isEmpty()) bf.setProperty(prop::NoStyleRef, true);
        // (Line numbers: the paragraph's own element says, else its style's; an element that says off turns it off.)
        {
            auto suppresses = [](const QVector<RawChild> &extra, bool *stated) {
                bool on = false;
                for (const RawChild &child : extra) {
                    static const QRegularExpression element(QStringLiteral("^<(?:[\\w.-]+:)?suppressLineNumbers\\b([^>]*)>"));
                    const QRegularExpressionMatch m = element.match(QString::fromUtf8(child.xml.left(200)));
                    if (!m.hasMatch()) continue;
                    *stated = true;
                    on = !(m.captured(1).contains(QLatin1String("=\"0\"")) || m.captured(1).contains(QLatin1String("=\"false\"")) || m.captured(1).contains(QLatin1String("=\"off\"")));
                }
                return on;
            };
            bool stated = false;
            bool suppressed = suppresses(direct.extra, &stated);
            // (The style's, or the nearest style it is based on that says.)
            QString at = styleId;
            for (int depth = 0; !stated && !at.isEmpty() && depth < 32; ++depth) {
                const Style *style = sheet.find(at);
                if (!style) break;
                suppressed = suppresses(style->pPr.extra, &stated);
                at = style->basedOn;
            }
            if (suppressed) bf.setProperty(flow::fp::SuppressLineNumbers, true);
        }
        if (tables.key()) bf.setProperty(flow::fp::Cell, tables.key());
        // A paragraph of a frame in the body is set apart from the text: no lines and no room there, and a text box where the frame asks, at the paragraph after it.
        // (A header's or a footer's frame is a text box too where it is set at a place on the page: its logo, its page number at the page's top. One set beside the text, by its
        // alignment, is a paragraph of the story that takes no room, below.)
        QByteArray frameXml;
        QHash<QString, QString> frameAt;
        if (headerFooter && !tables.key()) frameAt = frameOfParagraph(sheet, styleId, direct.extra, &frameXml, &styleFrames);
        const bool headerFrame = headerFooter && !frameXml.isEmpty() && frameAt.value(QStringLiteral("vAnchor")) == QLatin1String("page");
        if ((!header || headerFrame) && !tables.key()) {
            if (!header) frameAt = frameOfParagraph(sheet, styleId, direct.extra, &frameXml, &styleFrames);
            if (frameXml.isEmpty()) {
                lastFrameKey = 0;
                lastFrameXml.clear();
            } else {
                if (lastFrameKey == 0 || frameXml != lastFrameXml) {
                    lastFrameKey = 0;
                    if (m_flow->objects.size() < kMostObjects) {
                        m_flow->objects.push_back(frameObjectOf(frameAt));
                        const int id = int(m_flow->objects.size());
                        m_flow->objects[id - 1].frame = int(m_flow->frames.size()) + 1;
                        m_flow->frames.push_back(id);
                        lastFrameKey = int(m_flow->frames.size());
                    }
                    lastFrameXml = frameXml;
                }
                if (lastFrameKey > 0) {
                    bf.setProperty(flow::fp::Frame, lastFrameKey);
                    bf.setProperty(tp::OutOfLayout, true);
                }
            }
        } else {
            lastFrameKey = 0;
        }
        // An empty paragraph that is a continuous section break takes no room (it is where the text before it ends: the first paragraph of the document has none, and keeps its line).
        if (!header && !firstBlock && blockNumber < continuousAfter.size() && continuousAfter[blockNumber] && p.content.isEmpty()) bf.setProperty(tp::OutOfFlow, true);
        if (header) {
            // A paragraph in a frame (the page number's, set to the side or the middle) is set that way, where the next paragraph begins, taking no room.
            for (const RawChild &ch : direct.extra) {
                if (!ch.xml.contains("framePr")) continue;
                const QString at = attributeOfTag(ch.xml, QStringLiteral("xAlign"));
                if (at == QLatin1String("center")) bf.setAlignment(Qt::AlignHCenter);
                else if (at == QLatin1String("right")) bf.setAlignment(Qt::AlignRight);
                else if (at == QLatin1String("left")) bf.setAlignment(Qt::AlignLeft);
                else if (at == QLatin1String("outside") || at == QLatin1String("inside")) bf.setProperty(tp::PageSideAlign, at == QLatin1String("outside") ? 1 : 2);   // (the page's number says which side)
                // (One that text wraps around, as the attribute's default says, takes no room either where it has no side set: the text lines up beside it.)
                const QString wrap = attributeOfTag(ch.xml, QStringLiteral("wrap"));
                const bool textBeside = wrap != QLatin1String("notBeside") && wrap != QLatin1String("none");
                // (One set at the text's own place, in a header or a footer, over an empty paragraph, takes none either, though text is kept from beside it: the number of a footer that has an empty
                // line after it is drawn at that line, and the footer is not as tall as both. Over text, the text goes below it.)
                const bool atText = attributeOfTag(ch.xml, QStringLiteral("vAnchor")) == QLatin1String("text") && !textBeside && blockNumber + 1 < body.size() && !body[blockNumber + 1].isRaw && body[blockNumber + 1].para.content.isEmpty();
                if ((!at.isEmpty() || textBeside || atText) && attributeOfTag(ch.xml, QStringLiteral("vAnchor")) != QLatin1String("page")) bf.setProperty(tp::OutOfFlow, true);
            }
        }
        if (!p.attrs.isEmpty()) setStored(bf, prop::ParaAttrs, p.attrs);
        // A paragraph that says it is numbered as its style says: that it said so is kept, for it changes whose indents win.
        if (numId > 0 && numberedByItself && base.numId.value_or(0) == numId) bf.setProperty(prop::NumDirect, true);
        // The tab stops of its own that the engine has no kind for (the list tab) are kept beside the others (a bar is the layout's own property, tp::BarTabs).
        if (direct.tabs) {
            QVector<TabStop> odd;
            for (const TabStop &t : *direct.tabs)
                if (t.val == QLatin1String("num")) odd.push_back(t);
            if (!odd.isEmpty()) setStored(bf, prop::OddTabs, packTabs(odd));
        }
        if (!pending.isEmpty()) {
            setStored(bf, prop::RawBefore, packBlocks(pending));
            pending.clear();
        }
        RunProps mark = sheet.run(styleId, direct.markRun ? direct.markRun->style : QString(), layer);   // (a character style on the mark counts)
        if (direct.markRun) {
            mark.overlay(*direct.markRun);
            mark.extra = direct.markRun->extra;
            mark.style = direct.markRun->style;
        }
        // (A header's or a footer's paragraph that has no style, in a file that defines no Header or Footer style, is the built-in one, which has no size of its own: the mark is the
        // document's default size, and not the Normal style's, as the empty lines of such a header are.)
        if (headerFooter && !append && direct.style.isEmpty() && !(direct.markRun && direct.markRun->size) && !sheet.find(part.contains(QLatin1String("footer"), Qt::CaseInsensitive) ? QStringLiteral("Footer") : QStringLiteral("Header")))
            mark.size = sheet.defaultRun.size.value_or(20);
        QTextCharFormat markFormat = charFormatOf(mark, thm, direct.markRun ? &*direct.markRun : nullptr);
        // A paragraph whose mark a tracked change deleted is joined to the next as the text stands (and ends no section).
        if (!direct.section && markIsDeleted(direct)) {
            markFormat = asDeleted(markFormat);
            if (markRevisions) {
                QString who;
                for (const RawChild &ch : direct.markRun->extra)
                    if (ch.xml.startsWith("<w:del") || ch.xml.startsWith("<w:moveFrom")) who = attributeOfTag(ch.xml, QStringLiteral("author"));
                markFormat = inRevision(markFormat, 2, reviewerIndex(who));
            }
        } else if (markRevisions && !direct.section && direct.markRun) {
            // (A mark that a change inserted shows only where what the change made is shown.)
            for (const RawChild &ch : direct.markRun->extra)
                if (ch.xml.startsWith("<w:ins") || ch.xml.startsWith("<w:moveTo")) markFormat = inRevision(markFormat, ch.xml.startsWith("<w:ins") ? 1 : 4, reviewerIndex(attributeOfTag(ch.xml, QStringLiteral("author"))));
        }

        // A list: the items of a numbering id are in Qt lists of their own, by level (a shallower level's item ends the deeper levels' lists). The numbers they show are Qt's own
        // count, or, where that is not the file's, a marker of their own that renumberLists gives them when the story is filled.
        QTextListFormat lf;
        bool newList = false;
        QTextList *continuing = nullptr;
        if (numId > 0) {
            NumState &st = numbering[numId];
            for (int i = level + 1; i < 9; ++i) st.list[i] = nullptr;
            lf = listFormat(numId, level);
            continuing = st.list[level];
            newList = !continuing;
        }

        if (append) {
            // (The pages' copy of an endnote: it takes no part in what the document's paragraphs are, by their styles, outlines, or saved forms.)
            bf.setProperty(prop::EndnoteBlock, true);
            bf.clearProperty(prop::Outline);
            bf.clearProperty(tp::StyleName);
            if (editable) {
                // (A note's paragraph says which copy of its note it is of, and what its style is, which the copy does not carry: it is written back from those.)
                bf.setProperty(prop::EndnoteStyle, styleId);
                if (const int copy = blk.key.toInt()) bf.setProperty(prop::EndnoteNote, copy);
            }
            // The file's separator for the endnotes (w:separator, in a paragraph of nothing else) is a rule two inches long, as the footnote separator is: the paragraph's lower edge, over the
            // first 144 points of the column.
            bool separator = false, text = false;
            for (const Inline &in : p.content) {
                separator = separator || (in.kind == Inline::RunAtom && in.tag == QLatin1String("separator"));
                text = text || (in.kind == Inline::Text && !in.text.trimmed().isEmpty());
            }
            if (separator && !text) {
                const SectionProps &place = m_tailSection ? *m_tailSection : m_last;
                const int columns = std::max(1, place.cols);
                const double wide = (std::max(0, place.pageW - std::max(0, place.left + place.gutter) - std::max(0, place.right)) - (columns - 1) * std::max(0, place.colSpace)) / 20.0 / columns;
                tp::ParaBox box;
                box.bottom = tp::BoxSide{QStringLiteral("single"), 4, 0, QColor()};
                bf.setProperty(tp::Borders, box.spec());
                bf.setRightMargin(std::max(0.0, wide - 144.0));
            }
        }
        // (An equation alone in its paragraph is centered by the pages; what is written back is the paragraph as the file has it.)
        if (const int look = displayMathAlignment(p); look >= 0) bf.setProperty(tp::DisplayAlignment, look);
        startBlock(bf, markFormat);
        if (numId > 0) {
            NumState &st = numbering[numId];
            if (newList) st.list[level] = c.createList(lf);
            else continuing->add(c.block());
        }

        if (header && !editable) {
            // A field's instruction and result: the result (the text between its separator and its end) shows, or, for the page's number and the
            // page counts, one live field takes its place.
            struct Field {
                QString instruction;
                bool inResult = false;
                QTextCharFormat begin;
                QByteArray beginRaw;   // (the begin mark as written, with a form field's data)
                QVector<std::pair<QString, QTextCharFormat>> result;
            };
            QVector<Field> fields;
            int tooDeep = 0;   // (the fields opened past the most kept: their ends close nothing that is open)
            auto put = [&](const QString &text, const QTextCharFormat &format) {
                if (fields.isEmpty()) c.insertText(text, format);
                else if (fields.last().inResult) fields.last().result.push_back({text, format});
            };
            auto finish = [&] {
                const Field f = fields.takeLast();
                QString live = liveFieldOf(f.instruction);
                if (live.startsWith(QLatin1String("styleref:"))) {
                    // (The result the file has is kept in the code, for a page that shows no paragraph of the style, or a layout that is of no page.)
                    QString kept;
                    for (const auto &r : f.result) kept += r.first;
                    live += QChar(0x1f) + kept.left(1000) + QChar(0x1f) + QString::number(++styleRefsMade);
                }
                if (!live.isEmpty()) {
                    QTextCharFormat ff = f.result.isEmpty() ? f.begin : f.result.first().second;
                    ff.setProperty(tp::Field, live);
                    put(QString(QChar::ObjectReplacementCharacter), ff);
                } else {
                    // (A form field whose result has no text shows what it would: its box, its default text, the entry it has chosen.)
                    bool text = false;
                    for (const auto &r : f.result) text = text || !r.first.trimmed().isEmpty();
                    const FormShown form = text ? FormShown() : formShownOf(f.beginRaw);
                    if (!form.text.isEmpty()) {
                        QTextCharFormat ff = f.begin;
                        setFormLook(&ff, form);
                        put(form.text, ff);
                    } else {
                        // (A reference whose result is nothing but blanks, to a form field that has none of its own: the word processor shows the text it refers to, and the blanks are no part of a
                        // line's height. They are shown as the file has them.)
                        const bool blank = !text && f.instruction.trimmed().startsWith(QLatin1String("REF "), Qt::CaseInsensitive);
                        for (const auto &r : f.result) {
                            QTextCharFormat shown = r.second;
                            if (blank) shown.setProperty(tp::BlankFieldResult, true);
                            put(r.first, shown);
                        }
                    }
                }
            };
            for (const Inline &in : p.content) {
                if (in.kind == Inline::Text) {
                    if (!in.text.isEmpty()) put(in.text, formatOf(styleId, in.props));
                } else if (in.kind == Inline::RunAtom && in.tag == QLatin1String("fldChar")) {
                    if (in.key == QLatin1String("begin") && fields.size() < kMostFieldNesting) {
                        fields.push_back(Field());
                        fields.last().begin = formatOf(styleId, in.props);
                        fields.last().beginRaw = in.raw;
                    } else if (in.key == QLatin1String("begin")) {
                        ++tooDeep;   // (its end is no end of a field that is kept)
                    } else if (in.key == QLatin1String("separate") && tooDeep == 0 && !fields.isEmpty()) {
                        fields.last().inResult = true;
                    } else if (in.key == QLatin1String("end") && tooDeep > 0) {
                        --tooDeep;
                    } else if (in.key == QLatin1String("end") && !fields.isEmpty()) {
                        finish();
                    }
                } else if (in.kind == Inline::RunAtom && (in.tag == QLatin1String("footnoteRef") || in.tag == QLatin1String("endnoteRef"))) {
                    // (The mark that begins a note's text shows the note's number: the pages give it.)
                    QTextCharFormat mark = formatOf(styleId, in.props);
                    mark.setProperty(tp::Field, append && in.tag == QLatin1String("endnoteRef") ? QStringLiteral("raw:") + in.display : QStringLiteral("notemark"));
                    put(QString(QChar::ObjectReplacementCharacter), mark);
                } else if (in.kind == Inline::RunAtom && in.tag == QLatin1String("sym") && !in.display.isEmpty() && isSymbolFontName(attributeOfTag(in.raw, QStringLiteral("font")))) {
                    // (A symbol of a symbol font, as the text has it: shown in that font. Where it is a blank, as an older program's mark of a note begins its text, it shows
                    // nothing, but its font and its raised stand count for the line.)
                    QTextCharFormat symbol = formatOf(styleId, in.props);
                    symbol.setProperty(tp::DisplayFamily, attributeOfTag(in.raw, QStringLiteral("font")));
                    symbol.setProperty(tp::Field, QStringLiteral("raw:") + in.display);
                    put(QString(QChar::ObjectReplacementCharacter), symbol);
                } else if (in.kind == Inline::RunAtom && in.tag == QLatin1String("pgNum")) {
                    // (The page's number, as the run's own element has it.)
                    QTextCharFormat number = formatOf(styleId, in.props);
                    number.setProperty(tp::Field, liveFieldOf(QStringLiteral("PAGE")));
                    put(QString(QChar::ObjectReplacementCharacter), number);
                } else if (in.kind == Inline::RunAtom && drawnTag(in.tag)) {
                    QTextCharFormat object = formatOf(styleId, in.props);
                    if (drawnObjects(in, part, &object, lineWidth(), &p.content)) put(QString(QChar::ObjectReplacementCharacter), object);
                } else if (!in.display.isEmpty() && ((in.kind == Inline::ParaAtom && (in.tag == QLatin1String("oMath") || in.tag == QLatin1String("oMathPara"))) || (in.kind == Inline::RunAtom && in.tag == QLatin1String("t")))) {
                    // (An equation, or a styled letter of the mathematical alphanumeric block: the line of text, or the letter it is a style of.)
                    QTextCharFormat shown = formatOf(styleId, in.props);
                    setMathLook(&shown, in);
                    put(in.display, shown);
                } else if (in.kind == Inline::RunAtom && in.tag == QLatin1String("ruby") && !in.display.isEmpty()) {
                    // (Ruby text, as in the text: its base, and the ruby after it in brackets.)
                    put(in.display, formatOf(styleId, in.props));
                } else if (in.kind == Inline::RunAtom && in.tag == QLatin1String("ptab")) {
                    // (An absolute position tab: a tab that goes where it says, whatever the paragraph's stops.)
                    QTextCharFormat tab = formatOf(styleId, in.props);
                    tab.setProperty(tp::AlignTab, alignTabOf(in.raw));
                    put(QStringLiteral("\t"), tab);
                } else if (in.kind == Inline::RunAtom && in.tag == QLatin1String("instrText")) {
                    if (tooDeep == 0 && !fields.isEmpty() && !fields.last().inResult) fields.last().instruction += textOfXml(in.raw);
                } else if (in.kind == Inline::ParaAtom && in.tag == QLatin1String("fldSimple") && in.role == Inline::Open) {
                    if (fields.size() >= kMostFieldNesting) ++tooDeep;
                    else {
                        fields.push_back(Field());
                        fields.last().instruction = QString(attributeOfTag(in.raw, QStringLiteral("instr"))).replace(QLatin1String("&quot;"), QLatin1String("\"")).replace(QLatin1String("&apos;"), QLatin1String("'")).replace(QLatin1String("&lt;"), QLatin1String("<")).replace(QLatin1String("&gt;"), QLatin1String(">")).replace(QLatin1String("&amp;"), QLatin1String("&"));
                        fields.last().inResult = true;
                    }
                } else if (in.kind == Inline::ParaAtom && in.tag == QLatin1String("fldSimple") && in.role == Inline::Close) {
                    if (tooDeep > 0) --tooDeep;
                    else if (!fields.isEmpty()) finish();
                }
            }
            while (!fields.isEmpty()) finish();   // (a field the paragraph ended inside of shows what it read)
            continue;
        }
        // A legacy form field whose result has no text shows what it would (formShownOf): a drop-down the entry it has chosen, a check box its box, a text field its default text. By the
        // position of its begin mark in the paragraph's content. (One pass over the elements: the fields open at a time are a stack, each remembering whether its separator has come and
        // whether its result has text.)
        QHash<int, FormShown> formShown;
        QSet<int> blankResult;   // (the pieces of text that are the result of a reference that is nothing but blanks: they are no part of a line's height)
        {
            struct Open {
                int at = 0;
                bool separated = false, hasText = false;
                QString instruction;
                QVector<int> pieces;
            };
            QVector<Open> open;
            auto close = [&](const Open &field) {
                if (field.hasText) return;
                if (field.instruction.trimmed().startsWith(QLatin1String("REF "), Qt::CaseInsensitive))
                    for (const int piece : field.pieces) blankResult.insert(piece);
                const FormShown shown = formShownOf(p.content[field.at].raw);
                if (!shown.text.isEmpty()) formShown.insert(field.at, shown);
            };
            for (int at = 0; at < p.content.size(); ++at) {
                ++m_dropDownSteps;
                const Inline &in = p.content[at];
                if (in.kind == Inline::Text) {
                    if (!open.isEmpty() && open.last().separated) {
                        if (!in.text.trimmed().isEmpty()) open.last().hasText = true;
                        else if (open.last().pieces.size() < 64 && in.text.size() >= 2) open.last().pieces << at;
                    }
                    continue;
                }
                if (in.kind == Inline::RunAtom && in.tag == QLatin1String("instrText")) {
                    if (!open.isEmpty() && !open.last().separated && open.last().instruction.size() < 64) open.last().instruction += textOfXml(in.raw);
                    continue;
                }
                if (in.kind != Inline::RunAtom || in.tag != QLatin1String("fldChar")) continue;
                if (in.key == QLatin1String("begin")) open.push_back({at, false, false});
                else if (in.key == QLatin1String("separate") && !open.isEmpty()) open.last().separated = true;
                else if (in.key == QLatin1String("end") && !open.isEmpty()) {
                    close(open.last());
                    open.pop_back();
                }
            }
            for (const Open &field : open) close(field);   // (a field the paragraph ended inside of)
        }
        // The results of the paragraph's page references (PAGEREF, without a switch that asks for a place or a paragraph's number): the text of a result is one fragment that the pages
        // show the number of the page the bookmark is on in place of (the file's own result is what is kept in the story, as it was). `refOf` says a field's first piece of text, and
        // `refRest` the later pieces of its result, which are joined to the first.
        QHash<int, QString> refOf;
        QVector<bool> refRest(p.content.size(), false);
        {
            struct Open {
                QString instruction, name;
                bool inResult = false;
                int first = -1;
            };
            QVector<Open> open;
            int tooDeep = 0;   // (the fields opened past the most kept: their ends close nothing that is open)
            int deleting = 0;
            auto nameOf = [](const QString &instruction) -> QString {
                const QStringList words = instruction.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
                if (words.size() < 2 || words[0].compare(QLatin1String("PAGEREF"), Qt::CaseInsensitive) != 0) return QString();
                for (int i = 2; i < words.size(); ++i)
                    if (words[i] == QLatin1String("\\p") || words[i] == QLatin1String("\\n") || words[i] == QLatin1String("\\r") || words[i] == QLatin1String("\\w")) return QString();
                QString name = words[1];
                name.remove(QLatin1Char('"'));
                return name;
            };
            for (int i = 0; i < p.content.size(); ++i) {
                const Inline &in = p.content[i];
                if (in.kind == Inline::ParaAtom && isDeletedRevision(in.tag)) deleting = std::max(0, deleting + (in.role == Inline::Open ? 1 : in.role == Inline::Close ? -1 : 0));
                if (in.kind == Inline::RunAtom && in.tag == QLatin1String("fldChar")) {
                    if (in.key == QLatin1String("begin") && open.size() < kMostFieldNesting) open.push_back(Open());
                    else if (in.key == QLatin1String("begin")) ++tooDeep;
                    else if (in.key == QLatin1String("separate") && tooDeep == 0 && !open.isEmpty()) {
                        open.last().inResult = true;
                        open.last().name = nameOf(open.last().instruction);
                    } else if (in.key == QLatin1String("end") && tooDeep > 0) --tooDeep;
                    else if (in.key == QLatin1String("end") && !open.isEmpty()) open.pop_back();
                } else if (in.kind == Inline::RunAtom && in.tag == QLatin1String("instrText")) {
                    if (tooDeep == 0 && !open.isEmpty() && !open.last().inResult) open.last().instruction += textOfXml(in.raw);
                } else if (in.kind == Inline::ParaAtom && in.tag == QLatin1String("fldSimple") && in.role == Inline::Open) {
                    if (open.size() >= kMostFieldNesting) ++tooDeep;
                    else {
                        Open field;
                        field.inResult = true;
                        field.name = nameOf(QString(attributeOfTag(in.raw, QStringLiteral("instr"))).replace(QLatin1String("&quot;"), QLatin1String("\"")));
                        open.push_back(field);
                    }
                } else if (in.kind == Inline::ParaAtom && in.tag == QLatin1String("fldSimple") && in.role == Inline::Close) {
                    if (tooDeep > 0) --tooDeep;
                    else if (!open.isEmpty()) open.pop_back();
                } else if (in.kind == Inline::Text && !in.text.isEmpty() && deleting == 0 && !open.isEmpty() && open.last().inResult && !open.last().name.isEmpty()) {
                    Open &field = open.last();
                    if (field.first < 0) {
                        field.first = i;
                        refOf.insert(i, field.name + QChar(0x1f) + in.text);
                    } else {
                        refRest[i] = true;
                        refOf[field.first] += in.text;
                    }
                }
            }
        }
        int deletedDepth = 0;   // (inside the content a tracked change deleted)
        QVector<std::pair<int, int>> inChanges;   // (the tracked changes the content is inside, outermost first: their kinds, and who made them)
        int changeKind = 0, changeAuthor = 0;     // (and the one that marks it: a deletion over an insertion)
        bool changeInserted = false;              // (a deletion that is inside an insertion too)
        // The fields open as the content goes by, for Show Field Codes: the runs of a field's result carry its number (the outermost field's, for everything inside it), and the mark that
        // stands for its code carries the code, to be shown in its place.
        struct OpenField {
            int id;
            bool separated;
            QString code;
            bool merge = false;   // a mail merge field
        };
        QVector<OpenField> openFields;
        int fieldsTooDeep = 0;   // (the fields opened past the most that are marked: their ends close nothing that is open)
        const bool markFields = !header && !append;
        auto insideResult = [&] { return markFields && !openFields.isEmpty() && openFields.first().separated; };
        double advanceTop = -1;   // (a field that sets the text after it at a place from the page's top, ADVANCE with \\y: the paragraph is no higher than that)
        for (int inAt = 0; inAt < p.content.size(); ++inAt) {
            const Inline &in = p.content[inAt];
            if (in.kind == Inline::ParaAtom && isDeletedRevision(in.tag)) deletedDepth = std::max(0, deletedDepth + (in.role == Inline::Open ? 1 : in.role == Inline::Close ? -1 : 0));
            if (in.kind == Inline::ParaAtom && markRevisions && revisionKindOf(in.tag) > 0 && in.role != Inline::Single) {
                if (in.role == Inline::Open && inChanges.size() < 64) inChanges.push_back({revisionKindOf(in.tag), reviewerIndex(attributeOfTag(in.raw, QStringLiteral("author")))});
                else if (in.role == Inline::Close && !inChanges.isEmpty()) inChanges.pop_back();
                changeKind = changeAuthor = 0;
                changeInserted = false;
                for (const auto &ch : std::as_const(inChanges)) {
                    changeInserted = changeInserted || ch.first == 1 || ch.first == 4;
                    if ((changeKind == 2 || changeKind == 3) && ch.first != 2 && ch.first != 3) continue;   // (a deletion marks what is inside it, over an insertion)
                    changeKind = ch.first;
                    changeAuthor = ch.second;
                }
            }
            const bool deleted = deletedDepth > 0 && !(in.kind == Inline::ParaAtom && in.role != Inline::Single && isDeletedRevision(in.tag));
            if (in.kind == Inline::Text) {
                if (refRest[inAt]) continue;   // (its text is in the first piece of the result)
                if (const auto ref = refOf.constFind(inAt); ref != refOf.constEnd() && !deleted) {
                    QTextCharFormat shown = formatOf(styleId, in.props);
                    shown.setProperty(tp::Field, QStringLiteral("pageref:") + ref->section(QChar(0x1f), 0, 0));
                    if (insideResult()) {
                        shown.setProperty(tp::FieldId, openFields.first().id);
                        if (openFields.first().merge) shown.setProperty(tp::MergeField, true);
                    }
                    c.insertText(ref->section(QChar(0x1f), 1), shown);
                    continue;
                }
                if (!in.text.isEmpty()) {
                    QTextCharFormat shown = deleted ? asDeleted(formatOf(styleId, in.props)) : formatOf(styleId, in.props);
                    if (blankResult.contains(inAt)) shown.setProperty(tp::BlankFieldResult, true);
                    if (markRevisions) {
                        shown = inRevision(shown, changeKind, changeAuthor, changeInserted);
                        for (const RawChild &ch : in.props.extra)
                            if (ch.xml.startsWith("<w:rPrChange")) shown.setProperty(tp::RevisionFormat, true);
                    }
                    if (insideResult()) {
                        shown.setProperty(tp::FieldId, openFields.first().id);
                        if (openFields.first().merge) shown.setProperty(tp::MergeField, true);
                    }
                    c.insertText(in.text, shown);
                }
                continue;
            }
            // (The rule of the notes' separator is its paragraph's border: the mark in it is no character of the pages' copy, which is not written back.)
            if (append && in.kind == Inline::RunAtom && (in.tag == QLatin1String("separator") || in.tag == QLatin1String("continuationSeparator"))) continue;
            if (!deleted && advanceTop < 0)
                if (const std::optional<double> asked = advanceTopOf(in)) advanceTop = *asked;
            QTextCharFormat af = formatOf(styleId, in.props);
            if (deleted) af = asDeleted(af);
            if (markRevisions && !(in.kind == Inline::ParaAtom && revisionKindOf(in.tag) > 0)) af = inRevision(af, changeKind, changeAuthor, changeInserted);
            if (markFields) {
                const bool inside = insideResult();
                if (in.kind == Inline::RunAtom && in.tag == QLatin1String("fldChar")) {
                    if (in.key == QLatin1String("begin")) {
                        if (inside) af.setProperty(tp::FieldId, openFields.first().id);
                        if (openFields.size() < kMostFieldNestingMarked) openFields.push_back({++fieldsNumbered, false, QString(), false});
                        else ++fieldsTooDeep;
                    } else if (in.key == QLatin1String("separate") && fieldsTooDeep == 0 && !openFields.isEmpty()) {
                        if (openFields.size() == 1 && !openFields.first().separated) {
                            openFields.first().separated = true;
                            openFields.first().merge = isMergeFieldCode(openFields.first().code);
                            af.setProperty(tp::FieldId, openFields.first().id);
                            af.setProperty(tp::FieldCodeText, QStringLiteral("{ ") + openFields.first().code.trimmed() + QStringLiteral(" }"));
                        } else if (inside) {
                            af.setProperty(tp::FieldId, openFields.first().id);
                        }
                    } else if (in.key == QLatin1String("end") && fieldsTooDeep > 0) {
                        --fieldsTooDeep;
                        if (inside) af.setProperty(tp::FieldId, openFields.first().id);
                    } else if (in.key == QLatin1String("end") && !openFields.isEmpty()) {
                        if (inside && openFields.size() > 1) af.setProperty(tp::FieldId, openFields.first().id);
                        openFields.removeLast();
                    }
                } else if (in.kind == Inline::RunAtom && in.tag == QLatin1String("instrText")) {
                    if (openFields.size() == 1 && !openFields.first().separated) openFields.first().code += textOfXml(in.raw);
                    else if (inside) af.setProperty(tp::FieldId, openFields.first().id);
                } else if (in.kind == Inline::ParaAtom && in.tag == QLatin1String("fldSimple")) {
                    if (in.role == Inline::Open) {
                        if (inside) {
                            af.setProperty(tp::FieldId, openFields.first().id);
                        }
                        const bool outermost = openFields.isEmpty();
                        const int id = ++fieldsNumbered;
                        if (openFields.size() < kMostFieldNestingMarked) openFields.push_back({id, true, QString(), false});
                        else ++fieldsTooDeep;
                        if (outermost) {
                            const QString code = QString(attributeOfTag(in.raw, QStringLiteral("instr"))).replace(QLatin1String("&quot;"), QLatin1String("\"")).replace(QLatin1String("&apos;"), QLatin1String("'")).replace(QLatin1String("&lt;"), QLatin1String("<")).replace(QLatin1String("&gt;"), QLatin1String(">")).replace(QLatin1String("&amp;"), QLatin1String("&"));
                            if (!openFields.isEmpty()) openFields.last().merge = isMergeFieldCode(code);
                            af.setProperty(tp::FieldId, id);
                            af.setProperty(tp::FieldCodeText, QStringLiteral("{ ") + code.trimmed() + QStringLiteral(" }"));
                        }
                    } else if (in.role == Inline::Close && fieldsTooDeep > 0) {
                        --fieldsTooDeep;
                        if (inside) af.setProperty(tp::FieldId, openFields.first().id);
                    } else if (in.role == Inline::Close && !openFields.isEmpty()) {
                        if (inside && openFields.size() > 1) af.setProperty(tp::FieldId, openFields.first().id);
                        openFields.removeLast();
                    }
                } else if (inside) {
                    af.setProperty(tp::FieldId, openFields.first().id);
                }
            }
            Inline packed = in;
            if (in.kind == Inline::ParaAtom && in.tag == kFieldGroupTag) packed.look = runPropsXml(runPropsWritten(af, styleId, layer));   // (what writing the story gives it, to tell it formatted)
            setStored(af, prop::Atom, packAtom(packed));
            setMathLook(&af, in);
            // A reference to a footnote of the file is the note's (the pages lay it out at their foot); one to an endnote shows its number, in the format
            // the settings give (lower case roman numerals, a word processor's own).
            QString field = in.kind == Inline::RunAtom && in.tag == QLatin1String("pgNum") ? liveFieldOf(QStringLiteral("PAGE")) : QStringLiteral("raw:") + (formShown.contains(inAt) ? formShown.value(inAt).text : in.display);
            if (formShown.contains(inAt)) setFormLook(&af, formShown.value(inAt));
            if (in.raw.contains("HYPERLINK") || in.raw.contains("hyperlink")) af.setProperty(tp::LinkResult, true);   // (a link's address: no line breaks after its slashes)
            // (The mark that begins a note's text shows the number the pages give it.)
            if (in.kind == Inline::RunAtom && in.tag == QLatin1String("footnoteRef") && !append) field = QStringLiteral("notemark");
            if (in.kind == Inline::ParaAtom && in.tag == kFieldGroupTag && !in.key.isEmpty()) field = in.key;   // (a field the pages answer: the page's number, the count of pages...)
            // A symbol of a font that isn't a symbol font (and isn't on the machine) is its character, in that font's stand-in.
            if (in.kind == Inline::RunAtom && in.tag == QLatin1String("sym")) {
                const QString font = attributeOfTag(in.raw, QStringLiteral("font"));
                bool ok = false;
                const uint code = attributeOfTag(in.raw, QStringLiteral("char")).toUInt(&ok, 16);
                const bool symbols = isSymbolFontName(font);
                // A symbol of a symbol font is set in that font whatever font the run is in, as its character is (where the machine lacks the font the page shows the picture the
                // character stands for, as wide as the font makes it).
                if (!font.isEmpty() && symbols) af.setProperty(tp::DisplayFamily, font);
                if (ok && !font.isEmpty() && !symbols && !jp::familyInstalled(font)) {
                    const uint ch = code >= 0xF000 && code <= 0xF0FF ? code - 0xF000 : code;
                    if (ch >= 0x20 && ch <= 0xFFFF) {
                        field = QStringLiteral("raw:") + QString(QChar(char16_t(ch)));
                        af.setProperty(tp::DisplayFamily, font);   // (the page's: the run as the file has it is kept as it is)
                    }
                }
            }
            if (in.kind == Inline::RunAtom && in.tag == QLatin1String("ptab") && !deleted) {
                // (An absolute position tab shows as a tab that goes where it says; the file's element is kept as it is.)
                field = QStringLiteral("raw:\t");
                af.setProperty(tp::AlignTab, alignTabOf(in.raw));
            } else if (in.kind == Inline::RunAtom && !deleted && drawnTag(in.tag) && drawnObjects(in, part, &af, lineWidth(), &p.content)) field = QStringLiteral("raw:");
            else if (in.tag == QLatin1String("footnoteReference") && m_noteBlocks.contains(QStringLiteral("fn") + in.key)) {
                field = QStringLiteral("footnote:fn") + in.key;
                if (!header && !append) m_footnotesCitedAtOpen.insert(in.key.toInt());
                if (markFollows(in.raw)) af.setProperty(tp::NoteMarkCustom, true);
            }
            else if (in.tag == QLatin1String("endnoteReference")) {
                const QString shown = markFollows(in.raw) ? QString() : noteNumberText(endnoteFormats.value(blockNumber, m_endnoteFormat), deleted ? endnoteNumber + 1 : ++endnoteNumber);   // (a deleted one takes no number)
                field = QStringLiteral("raw:") + shown;
                if (!header && !deleted && m_endnoteRefs.size() < kMostEndnotes) m_endnoteRefs.push_back({in.key, shown, sectionNo, endnotesAtSectionEnd.value(blockNumber)});
                if (!header && !append && m_endnoteBlocks.contains(in.key)) m_endnotesCitedAtOpen.insert(in.key.toInt());
            }
            // (An endnote's reference whose run names no style and says nothing of raising is shown raised on the page, as a note's mark is; the run is written as the file has it.)
            if (in.tag == QLatin1String("endnoteReference") && af.verticalAlignment() == QTextCharFormat::AlignNormal && af.stringProperty(tp::CharStyle).isEmpty()) af.setProperty(tp::RaisedRef, true);
            af.setProperty(tp::Field, field);
            if (in.kind == Inline::ParaAtom && !deleted && changeKind == 0 && (in.tag == QLatin1String("oMath") || in.tag == QLatin1String("oMathPara"))) equationPicture(in, &af);
            c.insertText(QString(QChar::ObjectReplacementCharacter), af);
        }
        if (advanceTop >= 0) {
            QTextBlockFormat asked = c.blockFormat();
            asked.setProperty(flow::fp::AdvanceTop, advanceTop);
            c.setBlockFormat(asked);
        }
        if (direct.section) {
            // (The text's sections end at their paragraphs. A note, a header, or a footer has none: the properties a producer put in one of its paragraphs are kept with it, as they were
            // read, and written back.)
            const bool ends = !header && !append;
            QTextBlockFormat last = c.blockFormat();
            if (ends) last.setProperty(flow::fp::SectionBreakAfter, true);
            setStored(last, prop::SectionData, packSection(*direct.section));
            c.setBlockFormat(last);
            if (ends) {
                ++sectionNo;
                if (m_endnoteRestartSections) endnoteNumber = m_endnoteStart - 1;
            }
        }
    }
    if (!header && !append) m_endnoteSections = sectionNo + 1;
    if (!header && !append) m_mayHaveFields = fieldsNumbered > 0;

    if (firstBlock) {
        // Nothing in the body: one empty paragraph in the default style.
        startBlock(styleBlockFormat(defaultStyle), styleCharFormat(defaultStyle));
    }
    if (headerFooter) {
        // A frame of more paragraphs than a frame has is paragraphs of the text, as the body's is (the pages make a text box of each frame, once for the story).
        for (QTextBlock b = story->begin(); b.isValid();) {
            const int key = b.blockFormat().intProperty(flow::fp::Frame);
            if (key <= 0) {
                b = b.next();
                continue;
            }
            QTextBlock e = b;
            int paragraphs = 1;
            while (e.next().isValid() && e.next().blockFormat().intProperty(flow::fp::Frame) == key) {
                e = e.next();
                ++paragraphs;
            }
            if (paragraphs > flow::kMostFrameParagraphs)
                for (QTextBlock t = b;; t = t.next()) {
                    QTextBlockFormat bf = t.blockFormat();
                    bf.clearProperty(flow::fp::Frame);
                    bf.clearProperty(tp::OutOfLayout);
                    QTextCursor(t).setBlockFormat(bf);
                    if (t == e) break;
                }
            b = e.next();
        }
    }
    if (header) {
        if (editable) {
            // What stands after the last paragraph (elements kept as XML, and the paragraphs past the limit) is kept with it.
            for (const Block &b : overflow) pending.push_back(b);
            // (What stands after a table that ends the shown part goes after a paragraph of the story itself, not in the cell that the last paragraph is in.)
            if (!pending.isEmpty() && c.blockFormat().intProperty(flow::fp::Cell) != 0) startBlock(styleBlockFormat(defaultStyle), styleCharFormat(defaultStyle));
            if (!pending.isEmpty()) {
                QTextBlockFormat bf = c.blockFormat();
                setStored(bf, prop::RawAfter, packBlocks(pending));
                c.setBlockFormat(bf);
            }
            if (!m_refreshingCopies) {   // (a copy of a note set again alone leaves the story's first paragraph as it is)
                QTextCursor first(story->begin());
                QTextBlockFormat bf = story->begin().blockFormat();
                setStored(bf, prop::MarkFormat, packFormat(story->begin().charFormat()));
                first.setBlockFormat(bf);
            }
        }
        c.endEditBlock();
        if (!m_refreshingCopies) renumberLists(story);   // (and counts its own list items, if it has any: the story's are not looked through again for it)
        return;
    }
    if (!pending.isEmpty()) {
        QTextBlockFormat bf = c.blockFormat();
        setStored(bf, prop::RawAfter, packBlocks(pending));
        c.setBlockFormat(bf);
    }
    // The last section's properties are the first paragraph's (prop::LastSection).
    {
        QTextCursor first(story->begin());
        QTextBlockFormat bf = story->begin().blockFormat();
        setStored(bf, prop::LastSection, packSection(m_last));
        setStored(bf, prop::MarkFormat, packFormat(story->begin().charFormat()));   // (and its mark's format, which the engine can't undo a change of)
        first.setBlockFormat(bf);
    }
    c.endEditBlock();
    renumberLists(story);
}

namespace {
constexpr int kMostObjectRecords = 100000;   // the forms the program made of pictures that the text and the history hold, all together
}

bool WriteDoc::makeDrawnFormat(const Inline &atom, QTextCharFormat *format, const QString &part)
{
    const QByteArray drawingKey = part.isEmpty() ? atom.raw : part.toUtf8() + '\0' + atom.raw;
    flow::FlowDocument &f = *m_flow;
    auto touch = [&](int head) {
        for (int id = head, steps = 0; id > 0 && id <= f.objects.size() && steps < 64; id = f.objects[id - 1].next, ++steps) {
            m_objectHeld[id] = 0;
            m_objectPending.push_back(id);
        }
    };
    // The same drawing again is the form made for it before, while that is held.
    if (const auto found = m_objectsByDrawing.constFind(drawingKey); found != m_objectsByDrawing.constEnd()) {
        const int head = found.value();
        if (head > 0 && head <= f.objects.size() && f.objects[head - 1].item && m_objectHeld.contains(head)) {
            format->setProperty(flow::fp::AnchorId, head);
            format->setProperty(tp::Field, QStringLiteral("raw:"));
            touch(head);
            return true;
        }
    }
    if (m_objectHeld.size() >= kMostObjectRecords) {
        collectObjectRecords();
        if (m_objectHeld.size() >= kMostObjectRecords) return false;
    }
    if (!drawnObjects(atom, part, format)) return false;
    if (const int head = format->intProperty(flow::fp::AnchorId); head > 0) {
        touch(head);
        m_objectsByDrawing.insert(drawingKey, head);
    }
    return true;
}

void WriteDoc::retireDrawnForm(const QTextCharFormat &before)
{
    const flow::FlowDocument &f = *m_flow;
    for (int id = before.intProperty(flow::fp::AnchorId), steps = 0; id > 0 && id <= f.objects.size() && steps < 64; id = f.objects[id - 1].next, ++steps)
        if (m_objectHeld.contains(id)) {
            m_objectHeld[id] = 0;
            m_objectPending.push_back(id);
        }
}

void WriteDoc::keepObjectsForTheHistory()
{
    if (!m_objectPending.isEmpty() && nextStepSerial() > m_objectsSeen) {
        m_objectsSeen = nextStepSerial();
        if (const quint64 last = lastStepSerial()) {
            for (int id : std::as_const(m_objectPending))
                if (m_objectHeld.contains(id)) m_objectHeld[id] = last;
            m_objectPending.clear();
        }
    }
    if (m_objectHeld.size() >= m_collectAt) collectObjectRecords();
}

void WriteDoc::collectObjectRecords()
{
    flow::FlowDocument &f = *m_flow;
    QSet<int> inText;
    for (QTextBlock b = story()->begin(); b.isValid(); b = b.next())
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it)
            for (int id = it.fragment().charFormat().intProperty(flow::fp::AnchorId), steps = 0; id > 0 && id <= f.objects.size() && steps < 64; id = f.objects[id - 1].next, ++steps) inText.insert(id);
    const QSet<quint64> steps = stepSerials();
    QVector<int> gone;
    for (auto it = m_objectHeld.cbegin(); it != m_objectHeld.cend(); ++it)
        if (it.value() != 0 && !steps.contains(it.value()) && !inText.contains(it.key())) gone << it.key();
    if (!gone.isEmpty()) {
        QSet<int> freed(gone.cbegin(), gone.cend());
        for (int id : gone) {
            f.objects[id - 1] = flow::FloatingObject();
            m_freeObjects.push_back(id);
            m_objectHeld.remove(id);
        }
        for (auto it = m_objectsByDrawing.begin(); it != m_objectsByDrawing.end();) it = freed.contains(it.value()) ? m_objectsByDrawing.erase(it) : std::next(it);
    }
    m_collectAt = std::max<qsizetype>(2000, 2 * m_objectHeld.size());
}

QByteArray WriteDoc::diagramPicture(const QString &part, const QVector<Relationship> &links, const QString &dataId, double width, double height)
{
    // The drawing the data link leads to is looked for once (the data part is read to find it).
    const QString linkKey = part + QLatin1Char('|') + dataId;
    auto found = m_diagramDrawingOf.constFind(linkKey);
    if (found == m_diagramDrawingOf.cend()) found = m_diagramDrawingOf.insert(linkKey, diagramDrawingPartOf(links, [this](const QString &name) { return partData(name); }, dataId));
    const QString drawing = found.value();
    if (drawing.isEmpty()) return {};
    const QString key = QStringLiteral("%1|%2x%3").arg(drawing).arg(width).arg(height);
    const auto kept = m_diagramPictures.constFind(key);
    if (kept != m_diagramPictures.cend()) return kept.value();
    // (What is counted is the diagrams, not the sizes they are drawn at: a diagram sized again and again is the one diagram.)
    if (!m_diagramsSeen.contains(drawing) && m_diagramsSeen.size() >= kMostDiagramsDrawn) return {};
    if (m_diagramBytes > (qint64(128) << 20)) return {};
    QString type;
    const QByteArray xml = partData(drawing, &type);
    if (xml.isEmpty() || xml.size() > kMostDiagramDrawingBytes) return {};
    m_diagramsSeen.insert(drawing);
    // The pictures the drawing names (its fills) are in a package of their own for the shapes' reader, made once for the drawing; each picture part is copied once for the document, however
    // many drawings name it, and the copies come to no more than a cap.
    std::shared_ptr<Package> package = m_diagramPackages.value(drawing);
    if (!package) {
        PackageWriter w;
        w.addPart(drawing, xml, type);
        int pictures = 0;
        for (const Relationship &r : m_wml.partRelationships.value(drawing)) {
            if (r.external || !r.type.endsWith(QLatin1String("/image")) || ++pictures > 64) continue;
            const qint64 size = m_diagramImages.contains(r.target) ? 0 : qint64(partData(r.target).size());
            if (m_diagramImageBytes + size > (qint64(64) << 20)) continue;
            QString contentType;
            const QByteArray bytes = partData(r.target, &contentType);
            if (bytes.isEmpty()) continue;
            if (size > 0) {
                m_diagramImageBytes += size;
                m_diagramImages.insert(r.target);
            }
            w.addPart(r.target, bytes, contentType);
            w.addRelationshipWithId(drawing, r.id, r.type, r.target);
        }
        package = std::make_shared<Package>();
        package->read(w.finish());
        m_diagramPackages.insert(drawing, package);
    }
    const QByteArray svg = diagramDrawingSvg(xml, drawing, package.get(), theme() ? *theme() : defaultTheme(), QSizeF(), QSizeF(width, height));
    if (m_diagramPictures.size() > 4 * kMostDiagramsDrawn) {
        m_diagramPictures.clear();
        m_diagramBytes = 0;
    }
    m_diagramBytes += svg.size();
    m_diagramPictures.insert(key, svg);
    return svg;
}

// An equation set in the text as the picture of its two-dimensional layout, on the baseline of its line (what hangs below it is the run's InlineHangBelow); the line of text it
// stands for stays the character's field text, for finding, copying, and reading aloud. An equation that is cut short, or past what the document may hold of them (a count of its
// own, so that the pictures after them still have room; the bytes and layout elements they come to, in all), keeps its line, and the format has no picture.
void WriteDoc::equationPicture(const Inline &atom, QTextCharFormat *format)
{
    flow::FlowDocument &f = *m_flow;
    format->clearProperty(tp::InlineObject);
    format->clearProperty(tp::InlineHangBelow);
    const double points = format->fontPointSize() > 0 ? format->fontPointSize() : format->font().pointSizeF() > 0 ? format->font().pointSizeF() : 11;
    const QColor color = format->foreground().style() != Qt::NoBrush && format->foreground().color().alpha() > 0 ? format->foreground().color() : QColor(Qt::black);
    const office::wml::EquationSvg eq = office::wml::equationSvg(atom.raw, points, color);
    if (!eq.valid()) return;
    const QByteArray key = QCryptographicHash::hash(eq.svg, QCryptographicHash::Sha1);
    int image = m_equationImages.value(key, -1);
    if (image < 0 || image >= f.images.size() || f.images[image].bytes != eq.svg) {
        // (What counts against the limits is the pictures the text still uses: the ones an edit left behind are let go from the count, when a limit would be passed. They stay in the
        // document's pictures for its history, so the pictures ever made have a limit of their own.)
        auto over = [&]() { return m_equationCount >= m_mostEquationImages || m_equationBytes + eq.svg.size() > m_mostEquationBytes || m_equationElements + eq.elements > m_mostEquationElements; };
        if (m_equationPushed >= 10 * m_mostEquationImages) return;
        if (over() && m_recountAt != m_equationPushed) {
            m_recountAt = m_equationPushed;
            recountEquations();
        }
        if (over()) return;
        flow::FlowImage made;
        made.bytes = eq.svg;
        made.format = QStringLiteral("svg");
        made.graphic = true;
        f.images.push_back(made);
        image = int(f.images.size()) - 1;
        m_equationImages.insert(key, image);
        ++m_equationCount;
        ++m_equationPushed;
        m_equationBytes += eq.svg.size();
        m_equationElements += eq.elements;
        m_equationElementsOf.insert(image, int(eq.elements));
    }
    auto pic = std::make_shared<PictureItem>();
    pic->rect = QRectF(0, 0, eq.size.width(), eq.size.height());
    pic->imgRect = pic->rect;
    pic->imageId = QStringLiteral("flow-img:%1").arg(image);
    pic->wrap.left = pic->wrap.right = pic->wrap.top = pic->wrap.bottom = 0;
    pic->altText = atom.display;
    format->setProperty(tp::InlineObject, QString::fromUtf8(QJsonDocument(pic->toJson()).toJson(QJsonDocument::Compact)));
    format->setProperty(tp::InlineHangBelow, std::clamp(eq.size.height() - eq.ascent, 0.0, 1000.0));
}

// The pictures of equations the text uses, counted again: the count, bytes, and layout elements of the distinct ones its runs name.
void WriteDoc::recountEquations()
{
    QSet<int> live;
    const QString prefix = QStringLiteral("flow-img:");
    for (QTextBlock b = story()->begin(); b.isValid(); b = b.next())
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextCharFormat cf = it.fragment().charFormat();
            if (!cf.hasProperty(tp::InlineObject) || !cf.hasProperty(prop::Atom)) continue;
            const QString json = cf.stringProperty(tp::InlineObject);
            const int at = json.indexOf(prefix);
            if (at < 0) continue;
            int end = at + prefix.size();
            while (end < json.size() && json[end].isDigit()) ++end;
            const int image = json.mid(at + prefix.size(), end - at - prefix.size()).toInt();
            if (m_equationElementsOf.contains(image)) live.insert(image);
        }
    m_equationCount = 0;
    m_equationBytes = m_equationElements = 0;
    for (int image : std::as_const(live)) {
        if (image >= m_flow->images.size()) continue;
        ++m_equationCount;
        m_equationBytes += m_flow->images[image].bytes.size();
        m_equationElements += m_equationElementsOf.value(image);
    }
}

void WriteDoc::setEquationLimits(int images, qint64 bytes, qint64 elements)
{
    m_mostEquationImages = images;
    m_mostEquationBytes = bytes;
    m_mostEquationElements = elements;
}

bool WriteDoc::drawnObjects(const Inline &atom, const QString &part, QTextCharFormat *format, double lineWidth, const QVector<Inline> *content)
{
    const QVector<Shape> shapes = readShapes(atom.raw);
    if (shapes.isEmpty()) return false;
    flow::FlowDocument &f = *m_flow;
    // A form takes a place that a form let go left, else one at the end.
    auto placeObject = [&](const flow::FloatingObject &form) {
        if (!m_freeObjects.isEmpty()) {
            const int at = m_freeObjects.takeLast();
            f.objects[at - 1] = form;
            return at;
        }
        f.objects.push_back(form);
        return int(f.objects.size());
    };
    // The picture of a shape: its bytes (from the part the run is in), kept once for the document.
    // Lettering on a path is bounded in how many shapes and how many letters (each is outlined letter by letter): what a file asks for past that is left out.
    auto letteringFits = [&](const Shape &s) {
        if (m_letteringShapes >= kMostLetteringShapes || m_letteringLetters + int(s.pathText.size()) > kMostLetteringCharacters) return false;
        ++m_letteringShapes;
        m_letteringLetters += int(s.pathText.size());
        return true;
    };
    bool shownMissing = false;   // (the picture the last call made is the mark of a picture that cannot be shown)
    bool shownFiltered = true;   // (the picture the last call made is the original of a filtered picture, or one with no filters: false where the original is not in the file and the blip's own picture is shown)
    std::function<int(const Shape &)> pictureOf = [&](const Shape &s) -> int {
        shownMissing = false;
        shownFiltered = true;
        // A barcode of ours is drawn from the settings its marker holds (as vectors), not from the picture beside it that other programs show, when the pictures in the file are the ones
        // the marker was written with (not another picture put in their place), and the document does not hold as many barcode pictures as are honored.
        if (!s.barcode.isEmpty() && otherImages() < kMostImages) {
            const QVector<Relationship> &barcodeLinks = part.isEmpty() ? m_wml.mainRelationships : m_wml.partRelationships.value(part);
            auto bytesOf = [&](const QString &rId) {
                for (const Relationship &r : barcodeLinks)
                    if (r.id == rId && !r.external && !rId.isEmpty()) return partData(r.target);
                return QByteArray();
            };
            const QByteArray svgPart = bytesOf(s.svgEmbed);
            if (barcodePicturesMatch(BarcodeMarker{s.barcode, s.barcodePngHash, s.barcodeSvgHash}, bytesOf(s.embed), s.svgEmbed.isEmpty() ? nullptr : &svgPart)) {
                if (const ItemPtr code = barcodeFromSettings(s.barcode, QPointF()); code && code->type() == ItemType::Group) {
                    const QByteArray svg = barcodeSvg(static_cast<const GroupItem &>(*code));
                    if (!svg.isEmpty()) {
                        for (int i = 0; i < f.images.size(); ++i)
                            if (f.images[i].bytes == svg) return i;
                        if (m_barcodePictures < kMostBarcodesHonored) {
                            ++m_barcodePictures;
                            flow::FlowImage image;
                            image.bytes = svg;
                            image.format = QStringLiteral("svg");
                            f.images.push_back(image);
                            return int(f.images.size()) - 1;
                        }
                    }
                }
            }
        }
        // A diagram is drawn from the drawing its file keeps (at the size of its frame), kept with the document's pictures; one with no drawing is the picture the older form of the
        // object holds, or else a box that says what it is.
        if (s.embed.isEmpty() && !s.diagramEmbed.isEmpty()) {
            if (otherImages() >= kMostImages || s.width <= 0 || s.height <= 0) return -1;
            const QVector<Relationship> &diagramLinks = part.isEmpty() ? m_wml.mainRelationships : m_wml.partRelationships.value(part);
            QByteArray svg = diagramPicture(part, diagramLinks, s.diagramEmbed, s.width, s.height);
            if (svg.isEmpty()) {
                for (const Shape &older : readFallbackShapes(atom.raw)) {
                    if (older.kind != Shape::Picture || older.embed.isEmpty()) continue;
                    Shape stand = s;
                    stand.diagramEmbed.clear();
                    stand.embed = older.embed;
                    stand.pictEmbed = older.pictEmbed;
                    const int image = pictureOf(stand);
                    if (image >= 0) return image;
                }
                svg = diagramPlaceholderSvg(QSizeF(s.width, s.height));
            }
            if (svg.isEmpty()) return -1;
            for (int i = 0; i < f.images.size(); ++i)
                if (f.images[i].bytes == svg) return i;
            flow::FlowImage image;
            image.bytes = svg;
            image.format = QStringLiteral("svg");
            f.images.push_back(image);
            return int(f.images.size()) - 1;
        }
        // A chart is drawn as the picture its part makes (at the size of its frame), kept with the document's pictures.
        if (s.embed.isEmpty() && !s.chartEmbed.isEmpty()) {
            if (otherImages() >= kMostImages || s.width <= 0 || s.height <= 0) return -1;
            QString chartTarget;
            const QVector<Relationship> &chartLinks = part.isEmpty() ? m_wml.mainRelationships : m_wml.partRelationships.value(part);
            for (const Relationship &r : chartLinks)
                if (r.id == s.chartEmbed && !r.external) chartTarget = r.target;
            const QByteArray chartXml = chartTarget.isEmpty() ? QByteArray() : partData(chartTarget);
            office::Chart chart;
            if (chartXml.isEmpty() || !office::readChart(chartXml, theme() ? *theme() : office::defaultTheme(), office::ColorMap(), &chart)) return -1;
            const QByteArray svg = office::chartSvg(chart, QSizeF(s.width, s.height));
            if (svg.isEmpty()) return -1;
            for (int i = 0; i < f.images.size(); ++i)
                if (f.images[i].bytes == svg) return i;
            flow::FlowImage image;
            image.bytes = svg;
            image.format = QStringLiteral("svg");
            f.images.push_back(image);
            return int(f.images.size()) - 1;
        }
        if (s.embed.isEmpty() || otherImages() >= kMostImages) return -1;
        QString target;
        const QVector<Relationship> &links = part.isEmpty() ? m_wml.mainRelationships : m_wml.partRelationships.value(part);
        // A picture the filters made is drawn from its original, with the filters worked out over it (the blip is the finished picture, for the programs that don't read them).
        if (!s.filters.isEmpty()) {
            for (const Relationship &r : links)
                if (r.id == s.filterEmbed && !r.external && !partData(r.target).isEmpty()) target = r.target;
            shownFiltered = !target.isEmpty();
        }
        for (const Relationship &r : links)
            if (target.isEmpty() && r.id == s.embed && !r.external) target = r.target;
        if (target.isEmpty()) return -1;
        QByteArray bytes = partData(target);
        // (A picture whose other form is one that is not drawn is shown as a picture that cannot be.)
        bool missing = false;
        for (const Relationship &r : links)
            if (!s.pictEmbed.isEmpty() && r.id == s.pictEmbed && !r.external && isUndrawnPictureTarget(r.target) && s.width > 0 && s.height > 0) {
                bytes = missingPictureMarkPng();
                missing = true;
            }
        // A picture whose header says that decoding it would take more than a picture may (render/pictureguard.h) is shown as a picture that cannot be; its bytes stay in the file as they were.
        if (!missing && !bytes.isEmpty() && jp::checkPictureBytes(bytes) != jp::PictureRefusal::None) {
            bytes = missingPictureMarkPng();
            missing = true;
        }
        shownMissing = missing;
        if (bytes.isEmpty()) return -1;
        // A graphic (a picture with an SVG of its own, its blip's svgBlip) is drawn from the SVG, as vectors, where the SVG is one that may be drawn; else from the PNG beside it.
        if (!missing && s.barcode.isEmpty()) {
            QByteArray svgBytes;
            for (const Relationship &r : links)
                if (!s.svgEmbed.isEmpty() && r.id == s.svgEmbed && !r.external) svgBytes = partData(r.target);
            if (svgBytes.isEmpty() && svg::startsLikeSvg(bytes)) svgBytes = bytes;
            if (!svgBytes.isEmpty() && svg::startsLikeSvg(svgBytes) && graphicDrawable(svgBytes)) {
                for (int i = 0; i < f.images.size(); ++i)
                    if (f.images[i].bytes == svgBytes) return i;
                flow::FlowImage image;
                image.bytes = svgBytes;
                image.format = QStringLiteral("svg");
                image.graphic = true;
                f.images.push_back(image);
                return int(f.images.size()) - 1;
            }
        }
        for (int i = 0; i < f.images.size(); ++i)
            if (f.images[i].bytes == bytes) return i;
        flow::FlowImage image;
        image.bytes = bytes;
        image.format = missing ? QStringLiteral("png") : QFileInfo(target).suffix().toLower();
        f.images.push_back(image);
        return int(f.images.size()) - 1;
    };
    auto colorOf = [](const QString &rgb) { return ColorRef::rgb(QColor(QLatin1Char('#') + rgb)); };
    int firstObject = 0, lastObject = 0;
    bool inlinePicture = false, sawHidden = false;
    for (const Shape &s : shapes) {
        // An object the file hides (wp:docPr's hidden) takes no room and is not drawn; it stays in the story's drawing element, which is what is saved.
        // (A text box that is in a chain of linked boxes stays, so that the boxes after it keep the words that run on from it: it is set with no room and is not drawn.)
        if (s.hidden && !(s.kind == Shape::TextBox && s.linkId >= 0)) {
            sawHidden = true;
            continue;
        }
        // Lettering on a path and a horizontal rule that are not set at a place are set in the line, as a picture is.
        const bool lettering = !s.rule && !s.pathText.isEmpty() && s.kind != Shape::Picture;
        if (!s.floating && !inlinePicture && (s.rule || lettering)) {
            const ItemPtr set = s.rule ? ruleItem(s, lineWidth, resolveCharFormat(*format, f.env).font(), content && holdsOnlyObjects(*content)) : (letteringFits(s) ? letteringItem(s) : nullptr);
            if (set) {
                if (!s.rule) set->wrap.left = set->wrap.right = set->wrap.top = set->wrap.bottom = 0;
                format->setProperty(tp::InlineObject, QString::fromUtf8(QJsonDocument(set->toJson()).toJson(QJsonDocument::Compact)));
                inlinePicture = true;
                continue;
            }
            if (lettering) continue;   // (past the bounds it is left out, not drawn as the box it is)
        }
        if (s.room && !inlinePicture) {
            auto room = std::make_shared<ShapeItem>();
            room->rect = QRectF(0, 0, s.width, s.height);
            room->fill = Fill::none();
            room->stroke = Stroke::none();
            room->wrap.left = room->wrap.right = room->wrap.top = room->wrap.bottom = 0;
            ItemPtr inlineItem = room;
            if (!s.parts.empty()) {
                // A group in the line: its parts, from its corner, set in the line as one object (so the line is as tall as the group and the parts move with it).
                auto group = std::make_shared<GroupItem>();
                int made = 0;
                for (const Shape &part : s.parts) {
                    if (m_groupParts >= kMostGroupParts) break;
                    ++m_groupParts;
                    ItemPtr child;
                    if (part.kind == Shape::Picture) {
                        const int image = pictureOf(part);
                        if (image < 0 || part.width <= 0 || part.height <= 0) continue;
                        auto pic = std::make_shared<PictureItem>();
                        pic->rect = QRectF(0, 0, part.width, part.height);
                        dressPicture(*pic, part, theme(), shownFiltered);
                        pic->imageId = QStringLiteral("flow-img:%1").arg(image);
                        pic->altText = part.alt;
                        child = pic;
                    } else {
                        child = wspItem(part, theme());
                        if (!child) {
                            auto box = std::make_shared<ShapeItem>();
                            box->rect = QRectF(0, 0, part.width, part.height);
                            box->fill = Fill::none();
                            box->stroke = Stroke::none();
                            child = box;
                        }
                        child->altText = part.alt;
                    }
                    if (child->type() == ItemType::Line) child->moveBy(part.left, part.top);
                    else child->rect = QRectF(part.left, part.top, part.width, part.height);
                    group->children.push_back(child);
                    ++made;
                }
                // The group is as large as its frame says, whatever its parts cover (a graphic turned into shapes has parts that stop short of its corners): where they do not cover the frame, an empty
                // part of the frame's size is the first, so that the line sets the frame and the parts are where the frame puts them.
                const QRectF covered = group->bounds(), whole(0, 0, s.width, s.height);
                if (made > 0 && (std::abs(covered.left()) > 0.01 || std::abs(covered.top()) > 0.01 || std::abs(covered.width() - whole.width()) > 0.01 || std::abs(covered.height() - whole.height()) > 0.01)) {
                    auto frame = std::make_shared<ShapeItem>();
                    frame->rect = whole;
                    frame->fill = Fill::none();
                    frame->stroke = Stroke::none();
                    frame->wrap.left = frame->wrap.right = frame->wrap.top = frame->wrap.bottom = 0;
                    group->children.insert(group->children.begin(), frame);
                }
                group->rect = whole;
                group->wrap.left = group->wrap.right = group->wrap.top = group->wrap.bottom = 0;
                if (made > 0) inlineItem = group;
            }
            format->setProperty(tp::InlineObject, QString::fromUtf8(QJsonDocument(inlineItem->toJson()).toJson(QJsonDocument::Compact)));
            inlinePicture = true;
            continue;
        }
        if (s.kind == Shape::Picture && !s.floating && !inlinePicture) {
            const int image = pictureOf(s);
            if (image < 0 || s.width <= 0 || s.height <= 0) continue;
            // A picture in the line: an object set in the text, with no room round it of its own.
            auto pic = std::make_shared<PictureItem>();
            pic->rect = QRectF(0, 0, s.width, s.height);
            dressPicture(*pic, s, theme(), shownFiltered);
            if (shownMissing) showAsMissing(*pic);
            pic->imageId = QStringLiteral("flow-img:%1").arg(image);
            pic->wrap.left = pic->wrap.right = pic->wrap.top = pic->wrap.bottom = 0;
            pic->altText = s.alt;
            format->setProperty(tp::InlineObject, QString::fromUtf8(QJsonDocument(pic->toJson()).toJson(QJsonDocument::Compact)));
            inlinePicture = true;
            continue;
        }
        if (f.objects.size() - m_freeObjects.size() - m_objectHeld.size() >= kMostObjects) break;
        flow::FloatingObject o;
        using Rel = flow::FloatingObject::Rel;
        // (Across, a position measured from the paragraph or the line is from the column; down, one from the column is from the paragraph, and one from a character is from the line.)
        auto relOf = [](Shape::Rel r, bool across) {
            switch (r) {
            case Shape::Margin: return Rel::Margin;
            case Shape::Page: return Rel::Page;
            case Shape::Character: return across ? Rel::Character : Rel::Line;
            case Shape::LineOf: return across ? Rel::Column : Rel::Line;
            case Shape::LeftMargin: return Rel::LeftMargin;
            case Shape::RightMargin: return Rel::RightMargin;
            case Shape::TopMargin: return Rel::TopMargin;
            case Shape::BottomMargin: return Rel::BottomMargin;
            case Shape::InsideMargin: return Rel::InsideMargin;
            case Shape::OutsideMargin: return Rel::OutsideMargin;
            default: return across ? Rel::Column : Rel::Paragraph;
            }
        };
        o.hRel = relOf(s.hRel, true);
        o.vRel = relOf(s.vRel, false);
        auto align = [](Shape::Align a) { return a == Shape::Start ? flow::FloatingObject::Align::Start : a == Shape::Center ? flow::FloatingObject::Align::Center
                                                                : a == Shape::End ? flow::FloatingObject::Align::End : a == Shape::Inside ? flow::FloatingObject::Align::Inside
                                                                : a == Shape::Outside ? flow::FloatingObject::Align::Outside : flow::FloatingObject::Align::None; };
        o.hAlign = align(s.hAlign);
        o.vAlign = align(s.vAlign);
        o.dx = s.left;
        o.dy = s.top;
        o.behind = s.behind;
        o.z = s.z;
        o.wrap = s.wrap == Shape::Square ? flow::FloatingObject::Wrap::Square : s.wrap == Shape::Tight ? flow::FloatingObject::Wrap::Tight
                 : s.wrap == Shape::TopBottom ? flow::FloatingObject::Wrap::TopBottom : flow::FloatingObject::Wrap::None;
        o.side = s.side == Shape::SideLeft ? flow::FloatingObject::Side::Left : s.side == Shape::SideRight ? flow::FloatingObject::Side::Right
                 : s.side == Shape::SideLargest ? flow::FloatingObject::Side::Largest : flow::FloatingObject::Side::Both;
        o.gap = QMarginsF(s.gapLeft, s.gapTop, s.gapRight, s.gapBottom);
        if (o.wrap == flow::FloatingObject::Wrap::Tight) o.outline = s.wrapOutline;
        if (s.hidden) o.wrap = flow::FloatingObject::Wrap::None;
        if (lettering) {
            if (!letteringFits(s)) continue;
            o.item = letteringItem(s);
        } else if (s.kind == Shape::Picture) {
            const int image = pictureOf(s);
            if (image < 0) continue;
            auto pic = std::make_shared<PictureItem>();
            pic->rect = QRectF(0, 0, s.width, s.height);
            dressPicture(*pic, s, theme(), shownFiltered);
            if (shownMissing) showAsMissing(*pic);
            pic->altText = s.alt;
            o.item = pic;
            o.image = image;
        } else if (const ItemPtr wspLine = s.kind != Shape::Line && s.kind != Shape::TextBox && !s.wsp.isEmpty() ? wspItem(s, theme()) : nullptr; wspLine && wspLine->type() == ItemType::Line) {
            wspLine->altText = s.alt;
            o.item = wspLine;
        } else if (const ItemPtr art = textArtItem(s)) {
            // Text Art: the words bent into the warp the shape's text names, stretched to its frame.
            art->rect = QRectF(0, 0, s.width, s.height);
            art->altText = s.alt;
            if (const ItemPtr ref = wspItem(s, theme())) {
                art->rotation = ref->rotation;
                art->flipH = ref->flipH;
                art->flipV = ref->flipV;
            }
            o.item = art;
        } else if (s.kind == Shape::Line) {
            auto line = std::make_shared<LineItem>();
            line->p1 = QPointF(s.x1, s.y1);
            line->p2 = QPointF(s.x2, s.y2);
            line->stroke = Stroke::line(colorOf(s.strokeColor), std::max(0.25, s.strokeWeight));
            if (s.arrowEnd) line->stroke.endArrow = Arrow::Triangle;
            if (s.arrowStart) line->stroke.startArrow = Arrow::Triangle;
            o.item = line;
        } else {
            std::shared_ptr<Item> item;
            if (s.kind == Shape::TextBox) {
                QVector<Block> blocks;
                bool read = readBlocks(s.textBox, &blocks, true);   // (its tables are laid out in the box, within the cells a document's boxes have in all)
                if (read) {
                    int cells = 0;
                    for (const Block &blk : blocks) cells += blk.isRaw && blk.role == Inline::Open && blk.tag == QLatin1String("tc");
                    if (m_boxTableCells + cells > kMostBoxTableCells) {
                        blocks.clear();
                        read = readBlocks(s.textBox, &blocks);
                    } else {
                        m_boxTableCells += cells;
                    }
                }
                if (read) {
                    auto story = std::make_shared<QTextDocument>();
                    story->setDocumentMargin(0);
                    story->setDefaultFont(this->story()->defaultFont());
                    story->setUndoRedoEnabled(false);
                    fillStory(story.get(), blocks, true, part);
                    o.story = story;
                }
                auto box = std::make_shared<TextItem>();
                box->upright = jp::Document::TextPolicy::wordPage().shapeUpright;   // (as drawnitems.cpp: the word page's policy decides)
                box->uprightTurnsV = jp::Document::TextPolicy::wordPage().shapeFlipVTurns;
                box->rect = QRectF(0, 0, s.width, s.height);
                box->vertical = s.textFlow != 0;
                box->turnedBack = s.textFlow == 2;
                o.insets = QMarginsF(s.inset[0], s.inset[1], s.inset[2], s.inset[3]);
                o.linkId = s.linkId;
                o.linkSeq = s.linkSeq;
                item = box;
            } else {
                auto shape = std::make_shared<ShapeItem>();
                shape->rect = QRectF(0, 0, s.width, s.height);
                shapeOfKind(*shape, s);
                item = shape;
            }
            // (A shape that says it has no fill or no line has none: a shape's own are a color and a line that it was not given.)
            item->fill = s.filled && !s.fillColor.isEmpty() ? Fill::solid(colorOf(s.fillColor), 1 - s.fillOpacity) : Fill::none();
            item->stroke = s.stroked && s.strokeWeight > 0 ? Stroke::line(colorOf(s.strokeColor), s.strokeWeight) : Stroke::none();
            // (A picture that fills it is its fill, stretched over it: it keeps its text and its outline.)
            if (!s.fillEmbed.isEmpty()) {
                Shape filling = s;
                filling.embed = s.fillEmbed;
                filling.pictEmbed.clear();
                const int image = pictureOf(filling);
                if (image >= 0 && !shownMissing) o.fillImage = image;
            }
            item->rotation = s.rotation;
            item->flipH = s.flipH;
            item->flipV = s.flipV;
            item->altText = s.alt;
            item->hidden = s.hidden;
            // A shape of the drawing format's own has its look from the shared reader: its geometry, fill, line, effects, and turn.
            if (const ItemPtr ref = wspItem(s, theme())) {
                if (item->type() == ItemType::Text) applyDrawnLook(static_cast<TextItem &>(*item), *ref, s);
                item->fill = ref->fill;
                item->stroke = ref->stroke;
                item->fx = ref->fx;
                item->rotation = ref->rotation;
                item->flipH = ref->flipH;
                item->flipV = ref->flipV;
                if (item->type() == ItemType::Shape && ref->type() == ItemType::Shape) {
                    auto &to = static_cast<ShapeItem &>(*item);
                    const auto &from = static_cast<const ShapeItem &>(*ref);
                    to.shape = from.shape;
                    to.adj = from.adj;
                    to.customPath = from.customPath;
                }
            }
            o.item = item;
        }
        if (!o.item) continue;
        const int id = placeObject(o);
        if (lastObject > 0) f.objects[lastObject - 1].next = id;
        else firstObject = id;
        lastObject = id;
        // The sides of a picture's border that are lines beside it (a picture set by offsets: one that is aligned is not drawn with them).
        if (s.kind == Shape::Picture && s.hAlign == Shape::NoAlign && s.vAlign == Shape::NoAlign)
            for (const auto &line : borderLines(s)) {
                if (f.objects.size() - m_freeObjects.size() - m_objectHeld.size() >= kMostObjects) break;
                flow::FloatingObject lo = o;
                lo.item = line;
                lo.image = flow::FloatingObject().image;
                lo.wrap = flow::FloatingObject::Wrap::None;
                const int lid = placeObject(lo);
                f.objects[lastObject - 1].next = lid;
                lastObject = lid;
            }
    }
    // An object set in the line stands as far above or below its baseline as the run's position says (w:position, in half points; a lowered object hangs below the baseline).
    if (inlinePicture && !format->hasProperty(tp::InlineHangBelow) && format->intProperty(prop::Raised) != 0)
        format->setProperty(tp::InlineHangBelow, std::clamp(-format->intProperty(prop::Raised) / 2.0, -1000.0, 1000.0));
    if (firstObject > 0) format->setProperty(flow::fp::AnchorId, firstObject);
    if (firstObject > 0 || inlinePicture || sawHidden) format->setProperty(tp::Field, QStringLiteral("raw:"));   // (the anchor shows nothing of its own)
    return firstObject > 0 || inlinePicture || sawHidden;
}

} // namespace jp::write
