#include "core/imgeffect.h"
#include "office/picturefx_blip.h"
#include "rtf/rtf.h"
#include "rtf/rtfwrite.h"

#include "office/theme.h"

#include <QCoreApplication>
#include <QDateTime>
#include <climits>
#include <functional>
#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <cmath>

namespace jp::office::rtf {

using namespace wml;

namespace {

constexpr int kMostDepth = 8;   // tables inside tables are written down to here; deeper ones are written as their paragraphs


// ---- what a row or a cell says, from its start tag and properties as the .docx writer keeps them (a block of a table that was edited has no parsed marks)
QString attrIn(const QString &xml, const char *element, const char *attr)
{
    const QRegularExpression e(QStringLiteral("<w:%1\\b([^>]*?)/?>").arg(QLatin1String(element)));
    const QRegularExpressionMatch m = e.match(xml);
    if (!m.hasMatch()) return QString();
    const QRegularExpression a(QStringLiteral("\\bw:%1\\s*=\\s*\"([^\"]*)\"").arg(QLatin1String(attr)));
    return a.match(m.captured(1)).captured(1);
}

bool hasElement(const QString &xml, const char *element, bool defaultOn = true)
{
    const QRegularExpression e(QStringLiteral("<w:%1\\b([^>]*?)/?>").arg(QLatin1String(element)));
    const QRegularExpressionMatch m = e.match(xml);
    if (!m.hasMatch()) return false;
    const QString v = attrIn(xml, element, "val");
    return defaultOn && (v.isEmpty() || (v != QLatin1String("0") && v != QLatin1String("false") && v != QLatin1String("off")));
}

TableBorder borderIn(const QString &xml, const char *group, const char *side)
{
    const QRegularExpression g(QStringLiteral("<w:%1\\b[^>]*>(.*?)</w:%1>").arg(QLatin1String(group)), QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpressionMatch m = g.match(xml);
    TableBorder b;
    if (!m.hasMatch()) return b;
    const QString inner = m.captured(1);
    b.val = attrIn(inner, side, "val");
    b.size = attrIn(inner, side, "sz").toInt();
    b.space = attrIn(inner, side, "space").toInt();
    b.color = attrIn(inner, side, "color");
    return b;
}

TableMark rowMarkOf(const Block &b)
{
    if (b.table) return *b.table;
    TableMark m;
    m.kind = TableMark::Row;
    const QString xml = QString::fromUtf8(b.raw);
    m.height = attrIn(xml, "trHeight", "val").toInt();
    m.heightRule = attrIn(xml, "trHeight", "hRule");
    m.header = hasElement(xml, "tblHeader");
    m.cantSplit = hasElement(xml, "cantSplit");
    m.gridBefore = attrIn(xml, "gridBefore", "val").toInt();
    return m;
}

TableMark cellMarkOf(const Block &b)
{
    if (b.table) return *b.table;
    TableMark m;
    m.kind = TableMark::Cell;
    const QString xml = QString::fromUtf8(b.raw);
    m.span = std::max(1, attrIn(xml, "gridSpan", "val").toInt());
    if (xml.contains(QLatin1String("<w:vMerge"))) m.vMerge = attrIn(xml, "vMerge", "val") == QLatin1String("restart") ? QStringLiteral("restart") : QStringLiteral("continue");
    m.vAlign = attrIn(xml, "vAlign", "val");
    m.shdFill = attrIn(xml, "shd", "fill");
    m.cellWidth.type = attrIn(xml, "tcW", "type");
    m.cellWidth.w = attrIn(xml, "tcW", "w").toInt();
    m.top = borderIn(xml, "tcBorders", "top");
    m.left = borderIn(xml, "tcBorders", "left");
    m.bottom = borderIn(xml, "tcBorders", "bottom");
    m.right = borderIn(xml, "tcBorders", "right");
    return m;
}

// What a content control of a kind RTF has no control for loses, by the start tag it was kept as (its words stay).
static void noteControlKinds(const QByteArray &raw, const std::function<void(const QString &)> &note)
{
    if (raw.contains("repeatingSection")) note(QCoreApplication::translate("rtf", "repeating sections (the items stay as paragraphs, without the buttons that add and remove them)"));
    if (raw.contains("<w:picture")) note(QCoreApplication::translate("rtf", "picture controls (the picture stays, but not the control)"));
    if (raw.contains("<w:comboBox")) note(QCoreApplication::translate("rtf", "combo boxes (the chosen words stay, but not the list to choose from)"));
}

// The positioning words of a table that has the text going round it, from the table's own properties (its w:tblpPr and w:tblOverlap, found in the start of the table as it is
// kept); none for a table in the text. The distances are twentieths of a point, as the .docx reader takes them (its limits: 10000 points), and the words are twips.
QByteArray placeWords(const QByteArray &start)
{
    if (!start.contains("tblpPr")) return QByteArray();
    static const QRegularExpression props(QStringLiteral("<(?:[\\w.-]+:)?tblPr\\b[^>]*?(?<!/)>(.*?)</(?:[\\w.-]+:)?tblPr>"), QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression element(QStringLiteral("<(?:[\\w.-]+:)?tblpPr\\b([^>]*)>"));
    static const QRegularExpression attribute(QStringLiteral("\\s(?!xmlns)(?:[\\w.-]+:)?([\\w.-]+)\\s*=\\s*\"([^\"]*)\""));
    static const QRegularExpression never(QStringLiteral("<(?:[\\w.-]+:)?tblOverlap\\b[^>]*\\bval\\s*=\\s*\"never\""));
    QString own = props.match(QString::fromUtf8(start.left(200000))).captured(1);
    if (const qsizetype change = own.indexOf(QLatin1String("tblPrChange")); change >= 0) own.truncate(change);   // (what the table was is not what it is)
    const QRegularExpressionMatch found = element.match(own);
    if (!found.hasMatch()) return QByteArray();
    QHash<QString, QString> at;
    for (auto it = attribute.globalMatch(found.captured(1)); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        at.insert(m.captured(1), m.captured(2));
    }
    auto twips = [&](const char *name, int low) {
        const double v = at.value(QString::fromLatin1(name)).toDouble();
        return std::isfinite(v) ? int(std::lround(std::clamp(v, double(low), 200000.0))) : 0;
    };
    auto anchor = [&](const char *name, const char *margin, const char *page, const char *text) {
        const QString v = at.value(QString::fromLatin1(name));
        return v == QLatin1String("margin") ? margin : v == QLatin1String("page") ? page : text;
    };
    QByteArray o = anchor("horzAnchor", "\\tphmrg", "\\tphpg", "\\tphcol");
    o += anchor("vertAnchor", "\\tpvmrg", "\\tpvpg", "\\tpvpara");
    const QString xs = at.value(QStringLiteral("tblpXSpec")), ys = at.value(QStringLiteral("tblpYSpec"));
    if (xs == QLatin1String("left") || xs == QLatin1String("start")) o += "\\tposxl";
    else if (xs == QLatin1String("center")) o += "\\tposxc";
    else if (xs == QLatin1String("right") || xs == QLatin1String("end")) o += "\\tposxr";
    else if (xs == QLatin1String("inside")) o += "\\tposxi";
    else if (xs == QLatin1String("outside")) o += "\\tposxo";
    else {
        // (The reader takes a number after tposnegx or tposnegy with either sign as the same negative position.)
        const int x = twips("tblpX", -200000);
        o += (x < 0 ? "\\tposnegx" : "\\tposx") + QByteArray::number(x);
    }
    if (ys == QLatin1String("top")) o += "\\tposyt";
    else if (ys == QLatin1String("center")) o += "\\tposyc";
    else if (ys == QLatin1String("bottom")) o += "\\tposyb";
    else if (ys == QLatin1String("inside")) o += "\\tposyin";
    else if (ys == QLatin1String("outside")) o += "\\tposyout";
    else {
        const int y = twips("tblpY", -200000);
        o += (y < 0 ? "\\tposnegy" : "\\tposy") + QByteArray::number(y);
    }
    o += "\\tdfrmtxtLeft" + QByteArray::number(twips("leftFromText", 0)) + "\\tdfrmtxtTop" + QByteArray::number(twips("topFromText", 0)) + "\\tdfrmtxtRight" +
         QByteArray::number(twips("rightFromText", 0)) + "\\tdfrmtxtBottom" + QByteArray::number(twips("bottomFromText", 0));
    if (never.match(own).hasMatch()) o += "\\tabsnoovrlp1";
    return o;
}

struct Writer {
    const Document &doc;
    QStringList lost;
    QSet<QString> lostSeen;
    QVector<QString> fonts;             // the font table, by number
    QHash<QString, int> fontIndex;
    QVector<QString> colors;            // "RRGGBB", by number - 1
    QHash<QString, int> colorIndex;
    QHash<QString, int> styleNumber;    // style id -> the number it has in the file
    QHash<int, int> listNumber;         // numId -> \ls
    QVector<int> listOrder;             // the numIds, in the order of the list override table
    QByteArray pending;                 // the text of the body under construction
    // The notes of the document by kind (0 footnotes, 1 endnotes): read once, on the first reference, with the relationships of their part.
    struct NoteKind {
        bool loaded = false;
        QHash<int, QVector<Block>> byId;
        QSet<int> referenced;   // the ids the text has a reference to
        const QVector<Relationship> *links = nullptr;
    } noteKind[2];
    int notesWritten = 0, noteDepth = 0;
    qsizetype noteBytes = 0, mostNoteBytes = kMostNoteBytes;
    // The comments: read once, on the first mark of one. `built` holds the group of each comment that is to be written (made when its range begins or its mark is met, and used once).
    struct {
        bool loaded = false;
        QHash<int, CommentPart> byId;
        const QVector<Relationship> *links = nullptr;
        QHash<int, QByteArray> built;
        QSet<int> decided, referenced, ranged, inNote;   // (ranged: ids whose range marks are written; inNote: ids whose only mark is in a note)
        int written = 0, depth = 0;
        qsizetype bytes = 0;
    } comment;

    explicit Writer(const Document &d, qsizetype mostNote = kMostNoteBytes) : doc(d), mostNoteBytes(mostNote) {}

    void note(const QString &what)
    {
        if (lostSeen.contains(what)) return;
        lostSeen.insert(what);
        lost << what;
    }

    // ---- text
    static QByteArray text(const QString &s)
    {
        QByteArray out;
        out.reserve(s.size());
        for (const QChar c : s) {
            const ushort u = c.unicode();
            if (u == '\\' || u == '{' || u == '}') {
                out += '\\';
                out += char(u);
            } else if (u == '\t') {
                out += "\\tab ";
            } else if (u == 0x2028 || u == '\n') {
                out += "\\line ";
            } else if (u == 0x0C) {
                out += "\\page ";
            } else if (u == 0x0E) {
                out += "\\column ";
            } else if (u == 0x2011) {
                out += "\\_";
            } else if (u == 0xAD) {
                out += "\\-";
            } else if (u == 0xA0) {
                out += "\\~";
            } else if (u < 0x20) {
                continue;
            } else if (u < 0x80) {
                out += char(u);
            } else {
                out += "\\u" + QByteArray::number(int(qint16(u))) + "?";
            }
        }
        return out;
    }

    // ---- tables of fonts and colors
    QString faceOf(const Fonts &f) const
    {
        auto theme = [&](const QString &name) -> QString {
            if (!doc.hasTheme) return QString();
            if (name.startsWith(QLatin1String("major"))) return doc.theme.majorLatin;
            if (name.startsWith(QLatin1String("minor"))) return doc.theme.minorLatin;
            return QString();
        };
        if (!f.ascii.isEmpty()) return f.ascii;
        if (!f.hAnsi.isEmpty()) return f.hAnsi;
        if (const QString t = theme(f.asciiTheme); !t.isEmpty()) return t;
        return theme(f.hAnsiTheme);
    }
    int font(const QString &face)
    {
        if (face.isEmpty()) return -1;
        const auto it = fontIndex.constFind(face);
        if (it != fontIndex.constEnd()) return it.value();
        if (fonts.size() >= kMaxFonts) return -1;
        fontIndex.insert(face, int(fonts.size()));
        fonts << face;
        return int(fonts.size()) - 1;
    }
    int color(const QString &rgb)
    {
        static const QRegularExpression hex(QStringLiteral("^[0-9A-Fa-f]{6}$"));
        if (!hex.match(rgb).hasMatch()) return 0;
        const QString key = rgb.toUpper();
        const auto it = colorIndex.constFind(key);
        if (it != colorIndex.constEnd()) return it.value();
        if (colors.size() >= 4000) return 0;
        colors << key;
        colorIndex.insert(key, int(colors.size()));
        return int(colors.size());
    }

    // ---- run and paragraph looks
    static QByteArray flag(const char *word, const std::optional<bool> &v)
    {
        if (!v) return QByteArray();
        return QByteArray("\\") + word + (*v ? "" : "0");
    }
    QByteArray run(const RunProps &p, bool inStyle = false)
    {
        QByteArray o;
        if (p.fonts) {
            const int f = font(faceOf(*p.fonts));
            if (f >= 0) o += "\\f" + QByteArray::number(f);
        }
        o += flag("b", p.bold) + flag("i", p.italic) + flag("caps", p.caps) + flag("scaps", p.smallCaps) + flag("strike", p.strike) + flag("v", p.vanish);
        if (p.dstrike) o += *p.dstrike ? "\\striked1" : "\\striked0";
        if (p.underline) {
            static const QHash<QString, QByteArray> kinds = {{"single", "\\ul"}, {"double", "\\uldb"}, {"thick", "\\ulth"}, {"dotted", "\\uld"}, {"dash", "\\uldash"}, {"dotDash", "\\uldashd"},
                                                             {"dotDotDash", "\\uldashdd"}, {"wave", "\\ulwave"}, {"words", "\\ulw"}, {"none", "\\ulnone"},
                                                             {"dottedHeavy", "\\ulthd"}, {"dashedHeavy", "\\ulthdash"}, {"dashLong", "\\ulldash"}, {"dashLongHeavy", "\\ulthldash"},
                                                             {"dashDotHeavy", "\\ulthdashd"}, {"dashDotDotHeavy", "\\ulthdashdd"}, {"wavyHeavy", "\\ulhwave"}, {"wavyDouble", "\\ululdbwave"}};
            o += kinds.value(p.underline->val, QByteArray("\\ul"));
            if (!p.underline->color.isEmpty() && p.underline->color != QLatin1String("auto")) o += "\\ulc" + QByteArray::number(color(p.underline->color));
        }
        if (p.color && !p.color->val.isEmpty()) o += "\\cf" + QByteArray::number(p.color->val == QLatin1String("auto") ? 0 : color(p.color->val));
        if (p.size) o += "\\fs" + QByteArray::number(*p.size);
        if (p.spacing) o += "\\expndtw" + QByteArray::number(*p.spacing);
        if (p.scale) o += "\\charscalex" + QByteArray::number(std::clamp(*p.scale, 1, 600));
        if (p.position) o += (*p.position >= 0 ? "\\up" : "\\dn") + QByteArray::number(std::abs(*p.position));
        if (p.vertAlign == QLatin1String("superscript")) o += "\\super";
        else if (p.vertAlign == QLatin1String("subscript")) o += "\\sub";
        else if (p.vertAlign == QLatin1String("baseline")) o += "\\nosupersub";
        if (!p.highlight.isEmpty()) {
            static const QHash<QString, QString> names = {{"yellow", "FFFF00"},   {"green", "00FF00"},    {"cyan", "00FFFF"},      {"magenta", "FF00FF"}, {"blue", "0000FF"},     {"red", "FF0000"},
                                                          {"darkBlue", "000080"}, {"darkCyan", "008080"}, {"darkGreen", "008000"}, {"darkMagenta", "800080"}, {"darkRed", "800000"}, {"darkYellow", "808000"},
                                                          {"darkGray", "808080"}, {"lightGray", "C0C0C0"}, {"black", "000000"},    {"white", "FFFFFF"}};
            if (p.highlight == QLatin1String("none")) o += "\\highlight0";
            else if (names.contains(p.highlight)) o += "\\highlight" + QByteArray::number(color(names.value(p.highlight)));
        }
        Q_UNUSED(inStyle);
        if (!o.isEmpty()) o += ' ';
        return o;
    }

    QByteArray border(const char *side, const Border &b)
    {
        if (!b.visible()) return QByteArray();
        const QString v = b.val;
        // (The dash-dot and short-dash lines are kept as dashed lines: no control word for them has been checked against the format's description, which is not at hand.)
        if (v == QLatin1String("dotDash") || v == QLatin1String("dotDotDash") || v == QLatin1String("dashSmallGap"))
            note(QStringLiteral("dash-dot and short-dash border lines (saved as dashed lines)"));
        const char *kind = v == QLatin1String("dotDash") || v == QLatin1String("dotDotDash") || v == QLatin1String("dashSmallGap") ? "\\brdrdash" : v == QLatin1String("double") ? "\\brdrdb" : v == QLatin1String("dotted") ? "\\brdrdot" : v == QLatin1String("dashed") ? "\\brdrdash" : v == QLatin1String("thick") ? "\\brdrth" : "\\brdrs";
        QByteArray o = QByteArray("\\brdr") + side + kind + "\\brdrw" + QByteArray::number(std::clamp(b.size * 20 / 8, 5, 75)) + "\\brsp" + QByteArray::number(std::clamp(b.space * 20, 0, 31680));
        if (!b.color.isEmpty() && b.color != QLatin1String("auto")) o += "\\brdrcf" + QByteArray::number(color(b.color));
        return o;
    }

    QByteArray paragraph(const ParaProps &p)
    {
        QByteArray o;
        if (p.jc == QLatin1String("center")) o += "\\qc";
        else if (p.jc == QLatin1String("right") || p.jc == QLatin1String("end")) o += "\\qr";
        else if (p.jc == QLatin1String("both")) o += "\\qj";
        else if (p.jc == QLatin1String("distribute")) o += "\\qd";
        else if (p.jc == QLatin1String("left") || p.jc == QLatin1String("start")) o += "\\ql";
        if (p.indLeft) o += "\\li" + QByteArray::number(*p.indLeft);
        if (p.indRight) o += "\\ri" + QByteArray::number(*p.indRight);
        if (p.indFirst) o += "\\fi" + QByteArray::number(*p.indFirst);
        if (p.before) o += "\\sb" + QByteArray::number(*p.before);
        if (p.after) o += "\\sa" + QByteArray::number(*p.after);
        if (p.line) {
            const bool exact = p.lineRule == QLatin1String("exact");
            o += "\\sl" + QByteArray::number(exact ? -*p.line : *p.line) + (p.lineRule == QLatin1String("exact") || p.lineRule == QLatin1String("atLeast") ? "\\slmult0" : "\\slmult1");
        }
        if (p.keepNext && *p.keepNext) o += "\\keepn";
        if (p.keepLines && *p.keepLines) o += "\\keep";
        if (p.pageBreakBefore && *p.pageBreakBefore) o += "\\pagebb";
        if (p.widowControl) o += *p.widowControl ? "\\widctlpar" : "\\nowidctlpar";
        if (p.outlineLvl && *p.outlineLvl < 9) o += "\\outlinelevel" + QByteArray::number(*p.outlineLvl);
        if (p.tabs)
            for (const TabStop &t : *p.tabs) {
                if (t.val == QLatin1String("clear")) continue;
                if (t.leader == QLatin1String("dot")) o += "\\tldot";
                else if (t.leader == QLatin1String("hyphen")) o += "\\tlhyph";
                else if (t.leader == QLatin1String("underscore")) o += "\\tlul";
                o += t.val == QLatin1String("center") ? "\\tqc" : t.val == QLatin1String("right") ? "\\tqr" : t.val == QLatin1String("decimal") ? "\\tqdec" : t.val == QLatin1String("bar") ? "\\tb" : "";
                o += (t.val == QLatin1String("bar") ? "" : "\\tx") + QByteArray::number(t.pos);
            }
        if (p.borders) {
            o += border("t", p.borders->top ? *p.borders->top : Border()) + border("l", p.borders->left ? *p.borders->left : Border()) + border("b", p.borders->bottom ? *p.borders->bottom : Border()) +
                 border("r", p.borders->right ? *p.borders->right : Border());
        } else {
            // (A paragraph from a document in the program keeps its borders as the w:pBdr the file wrote, ECMA-376 Part 1 section 17.3.1.24: its four sides are written here, and a line between
            // paragraphs, which no verified control word is at hand for, is said as lost.)
            for (const RawChild &c : p.extra) {
                if (!c.xml.startsWith("<w:pBdr")) continue;
                static const QRegularExpression side(QStringLiteral("<w:(top|left|bottom|right|between)\\s([^>]*?)/?>"));
                auto attr = [](const QString &tag, const char *name) {
                    const QRegularExpressionMatch m = QRegularExpression(QStringLiteral("w:%1=\"([^\"]*)\"").arg(QLatin1String(name))).match(tag);
                    return m.hasMatch() ? m.captured(1) : QString();
                };
                QByteArray sides;
                for (QRegularExpressionMatchIterator it = side.globalMatch(QString::fromUtf8(c.xml)); it.hasNext();) {
                    const QRegularExpressionMatch m = it.next();
                    Border b;
                    b.val = attr(m.captured(2), "val");
                    b.size = attr(m.captured(2), "sz").toInt();
                    b.space = attr(m.captured(2), "space").toInt();
                    b.color = attr(m.captured(2), "color");
                    if (m.captured(1) == QLatin1String("between")) {
                        if (b.visible()) note(QStringLiteral("lines between paragraphs"));
                        continue;
                    }
                    sides += border(m.captured(1) == QLatin1String("top") ? "t" : m.captured(1) == QLatin1String("left") ? "l" : m.captured(1) == QLatin1String("bottom") ? "b" : "r", b);
                }
                o += sides;
            }
        }
        if (p.shading && !p.shading->fill.isEmpty() && p.shading->fill != QLatin1String("auto")) o += "\\cbpat" + QByteArray::number(color(p.shading->fill));
        if (!o.isEmpty()) o += ' ';
        return o;
    }

    // ---- styles, lists
    QByteArray styleTable()
    {
        QByteArray o;
        int next = 1;
        bool haveDefault = false;
        for (const Style &s : doc.styles.styles) {
            if (s.type != QLatin1String("paragraph") && s.type != QLatin1String("character")) continue;
            if (s.type == QLatin1String("paragraph") && s.isDefault && !haveDefault) {
                styleNumber.insert(s.id, 0);
                haveDefault = true;
            } else {
                styleNumber.insert(s.id, next++);
            }
        }
        // The text the document has when nothing is said is its defaults: the first font is the file's default (\deff0), and the style numbered 0 carries the rest.
        font(faceOf(doc.styles.defaultRun.fonts.value_or(Fonts())));
        if (!haveDefault) {
            RunProps r = doc.styles.defaultRun;
            o += "{\\s0" + paragraph(doc.styles.defaultPara) + run(r, true) + "Normal;}\n";
        }
        for (const Style &s : doc.styles.styles) {
            if (!styleNumber.contains(s.id)) continue;
            const int n = styleNumber.value(s.id);
            const bool character = s.type == QLatin1String("character");
            RunProps r = s.rPr;
            ParaProps pp = s.pPr;
            if (n == 0) {
                r = doc.styles.defaultRun;
                r.overlay(s.rPr);
                pp = doc.styles.defaultPara;
                pp.overlay(s.pPr);
            }
            o += "{";
            if (character) o += "\\*\\cs" + QByteArray::number(n);
            else o += "\\s" + QByteArray::number(n);
            if (!s.basedOn.isEmpty() && styleNumber.contains(s.basedOn)) o += "\\sbasedon" + QByteArray::number(styleNumber.value(s.basedOn));
            else if (!character && n != 0) o += "\\sbasedon0";
            if (!character && !s.next.isEmpty() && styleNumber.contains(s.next)) o += "\\snext" + QByteArray::number(styleNumber.value(s.next));
            if (s.qFormat) o += "\\sqformat";
            if (s.semiHidden) o += "\\shidden";
            if (!character) o += paragraph(pp);
            o += run(r, true);
            o += text(s.name) + ";}\n";
        }
        return o;
    }

    static QByteArray numberFormat(const QString &f)
    {
        if (f == QLatin1String("bullet")) return "23";
        if (f == QLatin1String("lowerRoman")) return "2";
        if (f == QLatin1String("upperRoman")) return "1";
        if (f == QLatin1String("lowerLetter")) return "4";
        if (f == QLatin1String("upperLetter")) return "3";
        if (f == QLatin1String("ordinal")) return "5";
        if (f == QLatin1String("decimalZero")) return "22";
        if (f == QLatin1String("none")) return "255";
        return "0";
    }

    QByteArray listTables()
    {
        QSet<int> usedAbstract;
        QByteArray lists, overrides;
        for (const int numId : listOrder) {
            const Num *num = doc.numbering.num(numId);
            const AbstractNum *abs = doc.numbering.abstractOf(numId);
            if (!num || !abs) continue;
            const int def = doc.numbering.definitionOf(numId);
            const int id = 1000 + def;
            if (!usedAbstract.contains(def)) {
                usedAbstract.insert(def);
                lists += "{\\list\\listtemplateid" + QByteArray::number(id) + "\n";
                for (int l = 0; l < 9; ++l) {
                    const Level *lv = doc.numbering.levelOf(numId, l);
                    if (!lv) continue;
                    // The level's text as the format has it: a length byte, then each character; a place for a level's number is that level's number (from 0), and \levelnumbers
                    // says where in the text those places are (from 1).
                    QByteArray places, textBytes;
                    qsizetype count = 0;
                    auto add = [&](int byte) {
                        textBytes += QByteArray("\\'") + QByteArray::number(byte, 16).rightJustified(2, '0');
                        ++count;
                    };
                    for (qsizetype i = 0; i < lv->text.size(); ++i) {
                        const QChar c = lv->text[i];
                        if (c == QLatin1Char('%') && i + 1 < lv->text.size() && lv->text[i + 1].isDigit()) {
                            places += QByteArray("\\'") + QByteArray::number(int(count) + 1, 16).rightJustified(2, '0');
                            add(std::clamp(lv->text[i + 1].digitValue() - 1, 0, 8));
                            ++i;
                        } else {
                            // (a bullet in the symbol font is the character after U+F000)
                            add(c.unicode() >= 0xF000 && c.unicode() <= 0xF0FF ? int(c.unicode() & 0xFF) : c.unicode() < 256 ? int(c.unicode()) : 63);
                        }
                    }
                    lists += "{\\listlevel\\levelnfc" + numberFormat(lv->numFmt) + "\\leveljc" + (lv->jc == QLatin1String("right") ? "2" : lv->jc == QLatin1String("center") ? "1" : "0") + "\\levelstartat" +
                             QByteArray::number(lv->start) + "\\levelfollow" + (lv->suff == QLatin1String("space") ? "1" : lv->suff == QLatin1String("nothing") ? "2" : "0") + "{\\leveltext\\'" +
                             QByteArray::number(int(count), 16).rightJustified(2, '0') + textBytes + ";}{\\levelnumbers" + places + ";}";
                    if (lv->pPr.indFirst) lists += "\\fi" + QByteArray::number(*lv->pPr.indFirst);
                    if (lv->pPr.indLeft) lists += "\\li" + QByteArray::number(*lv->pPr.indLeft);
                    lists += run(lv->rPr, true);
                    lists += "}\n";
                }
                lists += "\\listid" + QByteArray::number(id) + "}\n";
            }
            overrides += "{\\listoverride\\listid" + QByteArray::number(id) + "\\listoverridecount0\\ls" + QByteArray::number(listNumber.value(numId)) + "}\n";
        }
        if (lists.isEmpty()) return QByteArray();
        return "{\\*\\listtable\n" + lists + "}\n{\\*\\listoverridetable\n" + overrides + "}\n";
    }

    // ---- a picture of a run
    const QVector<Relationship> noLinks;               // a part with no relationships: its ids name nothing
    const QVector<Relationship> *ownLinks = nullptr;   // the relationships of the header, footer, or note being written (none: the body's)
    bool picture(const QByteArray &raw, QByteArray *out)
    {
        static const QRegularExpression embed(QStringLiteral("r:embed\\s*=\\s*\"([^\"]+)\"")), extent(QStringLiteral("<wp:extent\\s+cx\\s*=\\s*\"(\\d+)\"\\s+cy\\s*=\\s*\"(\\d+)\""));
        const QString xml = QString::fromUtf8(raw);
        const QRegularExpressionMatch e = embed.match(xml), x = extent.match(xml);
        if (!e.hasMatch()) return false;
        QString target;
        // (A picture of a header or footer names a relationship of that part's own, not of the body's.)
        const QVector<Relationship> &links = ownLinks ? *ownLinks : doc.mainRelationships;
        for (const Relationship &r : links)
            if (r.id == e.captured(1) && !r.external) target = r.target;
        const KeptPart *part = nullptr;
        for (const KeptPart &p : doc.parts)
            if (p.name.compare(target, Qt::CaseInsensitive) == 0 || p.name.endsWith(QLatin1Char('/') + target, Qt::CaseInsensitive)) part = &p;
        if (!part || part->data.isEmpty()) return false;
        const QByteArray &d = part->data;
        const char *kind = d.startsWith("\x89PNG") ? "\\pngblip" : d.startsWith("\xFF\xD8") ? "\\jpegblip" : (d.size() > 44 && d.mid(40, 4) == " EMF") ? "\\emfblip" : nullptr;
        if (!kind) {
            note(QStringLiteral("pictures that are not PNG, JPEG, or EMF"));
            return true;
        }
        // (A header or footer picture that floats or sits behind the words is written in line with them: its place and its wrap are not kept.)
        if (ownLinks && xml.contains(QLatin1String("<wp:anchor"))) {
            if (noteDepth > 0) note(QCoreApplication::translate("rtf", "pictures in a note that float or sit behind the text (they come back in line with the words, with no wrap)"));
            else note(QCoreApplication::translate("rtf", "pictures in a header or footer that float or sit behind the text (they come back in line with the words, with no wrap)"));
        }
        static const QRegularExpression flipped(QStringLiteral("\\bflip[HV]\\s*=\\s*\"(1|true)\""));
        if (flipped.match(xml).hasMatch()) note(QStringLiteral("pictures that are flipped (saved as they were before the flip)"));
        if (xml.contains(QLatin1String(office::pictureFxExtensionUri())) || !jp::artisticImgEffectsIn(xml).isEmpty()) note(QCoreApplication::translate("rtf", "pictures with sharpen, soften, color temperature, or an artistic effect (saved as the finished picture, and the effect can't be changed or taken off again)"));
        const qint64 cx = x.hasMatch() ? x.captured(1).toLongLong() : 0, cy = x.hasMatch() ? x.captured(2).toLongLong() : 0;
        const int w = int(std::clamp<qint64>(cx / 635, 20, 31680)), h = int(std::clamp<qint64>(cy / 635, 20, 31680));
        // The cut edges: the picture's whole size less the cuts is the size shown, and the cuts are twips of the whole picture (a negative cut is room round it).
        QByteArray crop;
        {
            static const QRegularExpression srcRect(QStringLiteral("<a:srcRect\\b([^>]*)>"));
            const QRegularExpressionMatch m = srcRect.match(xml);
            if (m.hasMatch()) {
                auto share = [&](const char *name) {
                    const QRegularExpressionMatch v = QRegularExpression(QStringLiteral("\\b%1\\s*=\\s*\"(-?\\d+)\"").arg(QLatin1String(name))).match(m.captured(1));
                    return v.hasMatch() ? std::clamp(v.captured(1).toDouble() / 100000.0, -1.0, 0.95) : 0.0;
                };
                const double l = share("l"), t = share("t"), r = share("r"), b = share("b");
                if ((l || t || r || b) && l + r < 0.99 && t + b < 0.99) {
                    const double wholeW = double(w) / (1.0 - l - r), wholeH = double(h) / (1.0 - t - b);
                    crop = "\\piccropl" + QByteArray::number(qint64(std::llround(l * wholeW))) + "\\piccropt" + QByteArray::number(qint64(std::llround(t * wholeH))) + "\\piccropr" +
                           QByteArray::number(qint64(std::llround(r * wholeW))) + "\\piccropb" + QByteArray::number(qint64(std::llround(b * wholeH)));
                }
            }
        }
        QByteArray o = "{\\pict" + QByteArray(kind) + "\\picw" + QByteArray::number(w / 15) + "\\pich" + QByteArray::number(h / 15) + "\\picwgoal" + QByteArray::number(w) + "\\pichgoal" +
                       QByteArray::number(h) + crop + "\n";
        const QByteArray hex = d.toHex();
        for (qsizetype i = 0; i < hex.size(); i += 128) o += hex.mid(i, 128) + "\n";
        o += "}";
        *out = o;
        return true;
    }

    // The instruction of a field from the runs that make it (the text of each w:instrText, joined).
    // (`trim` false keeps the spaces at the ends of the code as they are held.)
    static QString instructionOf(const QByteArray &raw, bool trim = true)
    {
        static const QRegularExpression instr(QStringLiteral("<w:instrText[^>]*>([^<]*)</w:instrText>"));
        QString code;
        for (auto it = instr.globalMatch(QString::fromUtf8(raw)); it.hasNext();) code += it.next().captured(1);
        code.replace(QStringLiteral("&amp;"), QStringLiteral("&")).replace(QStringLiteral("&lt;"), QStringLiteral("<")).replace(QStringLiteral("&gt;"), QStringLiteral(">")).replace(QStringLiteral("&quot;"), QStringLiteral("\""));
        return trim ? code.trimmed() : code;
    }

    // Whether a field mark (or a field group's runs) is kept locked: w:fldLock set on the mark that begins the field.
    static bool lockedMark(const QByteArray &raw)
    {
        const qsizetype at = raw.indexOf("fldChar");
        if (at < 0) return false;
        static const QRegularExpression lock(QStringLiteral("fldLock\\s*=\\s*\"(1|true|on)\""));
        return lock.match(QString::fromUtf8(raw.mid(at, raw.indexOf('>', at) < 0 ? 400 : int(raw.indexOf('>', at) - at)))).hasMatch();
    }
    static QByteArray fieldOpen(bool locked) { return locked ? "{\\field\\fldlock{\\*\\fldinst " : "{\\field{\\*\\fldinst "; }

    static qsizetype firstNonSpace(const QString &s)
    {
        qsizetype i = 0;
        while (i < s.size() && s[i].isSpace()) ++i;
        return i;
    }
    static qsizetype afterLastNonSpace(const QString &s)
    {
        qsizetype i = s.size();
        while (i > 0 && s[i - 1].isSpace()) --i;
        return i;
    }

    // ---- paragraphs
    // A group of text with its looks (and the character style it has).
    QByteArray group(const RunProps &props, const QString &words)
    {
        QByteArray o = "{";
        if (!props.style.isEmpty() && styleNumber.contains(props.style)) o += "\\cs" + QByteArray::number(styleNumber.value(props.style));
        return o + run(props) + (o.size() > 1 && run(props).isEmpty() ? " " : "") + text(words) + "}";
    }

    // ---- notes
    static bool marksFollow(const QByteArray &raw)
    {
        static const QRegularExpression on(QStringLiteral("customMarkFollows\\s*=\\s*\"(?:1|true|on)\""));
        return on.match(QString::fromUtf8(raw)).hasMatch();
    }

    void loadNotes(int kind)
    {
        NoteKind &k = noteKind[kind];
        if (k.loaded) return;
        k.loaded = true;
        const QLatin1String suffix(kind ? "/endnotes" : "/footnotes");
        QString target;
        for (const Relationship &r : doc.mainRelationships)
            if (!r.external && r.type.endsWith(suffix)) target = r.target;
        if (target.isEmpty()) return;
        for (const KeptPart &p : doc.parts) {
            if (p.name.compare(target, Qt::CaseInsensitive) != 0 && !p.name.endsWith(QLatin1Char('/') + target, Qt::CaseInsensitive)) continue;
            QVector<NotePart> notes;
            if (!readNotes(p.data, &notes)) break;
            for (NotePart &n : notes)
                if (n.type.isEmpty()) k.byId.insert(n.id, std::move(n.blocks));
            for (auto links = doc.partRelationships.cbegin(); links != doc.partRelationships.cend(); ++links)
                if (links.key().compare(p.name, Qt::CaseInsensitive) == 0) k.links = &links.value();
            break;
        }
    }

    // A note where its reference stands: the group holding the note's paragraphs. The mark is the automatic number (\chftn, here and at the head of the words) or the reference's own words.
    QByteArray noteGroup(int kind, const QByteArray &raw, const QString &mark, const RunProps &props)
    {
        static const QRegularExpression idIn(QStringLiteral("\\bw:id\\s*=\\s*\"(-?\\d+)\""));
        const QRegularExpressionMatch m = idIn.match(QString::fromUtf8(raw));
        loadNotes(kind);
        NoteKind &k = noteKind[kind];
        if (m.hasMatch()) k.referenced.insert(m.captured(1).toInt());
        const auto found = m.hasMatch() ? k.byId.constFind(m.captured(1).toInt()) : k.byId.cend();
        if (found == k.byId.cend()) {
            note(QCoreApplication::translate("rtf", "notes whose words could not be found in the file"));
            return QByteArray();
        }
        if (noteDepth > 0) {
            note(QCoreApplication::translate("rtf", "notes inside notes (the mark stays, the words do not)"));
            return mark.isEmpty() ? "{\\super\\chftn}" : "{\\super " + text(mark) + "}";
        }
        if (notesWritten >= kMaxNotes) {
            note(QCoreApplication::translate("rtf", "notes past the most that are saved (their words are left out)"));
            return QByteArray();
        }
        const QVector<Relationship> *const outerLinks = ownLinks;
        ownLinks = k.links ? k.links : &noLinks;   // (a note's ids never name the body's targets)
        ++noteDepth;
        QByteArray words = blocksText(found.value(), 1);
        --noteDepth;
        ownLinks = outerLinks;
        if (words.isEmpty()) words = "\\pard \\par\n";
        if (noteBytes + words.size() > mostNoteBytes) {   // (what the note adds is checked before it is added)
            note(QCoreApplication::translate("rtf", "notes past the most that are saved (their words are left out)"));
            return QByteArray();
        }
        ++notesWritten;
        noteBytes += words.size();
        const QByteArray cs = !props.style.isEmpty() && styleNumber.contains(props.style) ? "\\cs" + QByteArray::number(styleNumber.value(props.style)) : QByteArray();
        const QByteArray body = "{\\footnote" + QByteArray(kind ? "\\ftnalt" : "") + " " + words + "}";
        if (mark.isEmpty()) return "{" + cs + "\\super\\chftn" + body + "}";
        return "{" + cs + "\\super " + text(mark) + body + "}";
    }

    void loadComments()
    {
        if (comment.loaded) return;
        comment.loaded = true;
        QString target;
        for (const Relationship &r : doc.mainRelationships)
            if (!r.external && r.type.endsWith(QLatin1String("/comments"))) target = r.target;
        if (target.isEmpty()) return;
        for (const KeptPart &p : doc.parts) {
            if (p.name.compare(target, Qt::CaseInsensitive) != 0 && !p.name.endsWith(QLatin1Char('/') + target, Qt::CaseInsensitive)) continue;
            QVector<CommentPart> all;
            if (!readComments(p.data, &all)) break;
            for (CommentPart &c : all) comment.byId.insert(c.id, std::move(c));
            for (auto links = doc.partRelationships.cbegin(); links != doc.partRelationships.cend(); ++links)
                if (links.key().compare(p.name, Qt::CaseInsensitive) == 0) comment.links = &links.value();
            break;
        }
    }

    // The date as the file keeps it ("2026-03-05T10:20:00Z"), in the packed form of the format: minutes, hours, day, month, and years since 1900 in the bits of one number (the weekday bits stay 0, so that it is a positive number in 32 bits). 0 for none.
    static qint64 packedDate(const QString &iso)
    {
        const QDateTime t = QDateTime::fromString(iso, Qt::ISODate).toUTC();
        if (!t.isValid() || t.date().year() < 1900 || t.date().year() > 2411) return 0;
        const QDate d = t.date();
        return t.time().minute() | (t.time().hour() << 6) | (d.day() << 11) | (d.month() << 16) | ((d.year() - 1900) << 20);
    }

    static int commentIdIn(const QByteArray &raw)
    {
        static const QRegularExpression idIn(QStringLiteral("\\bw:id\\s*=\\s*\"(-?\\d+)\""));
        const QRegularExpressionMatch m = idIn.match(QString::fromUtf8(raw));
        return m.hasMatch() ? m.captured(1).toInt() : INT_MIN;
    }

    // Whether the comment of that Id is written, deciding once: its group is made now, checked against the limits before it is added, and kept for the place of its mark.
    bool commentWanted(int id)
    {
        if (id == INT_MIN) return false;
        if (comment.decided.contains(id)) return comment.built.contains(id);
        comment.decided.insert(id);
        loadComments();
        const auto found = comment.byId.constFind(id);
        if (found == comment.byId.cend()) {
            note(QCoreApplication::translate("rtf", "comments whose words could not be found in the file"));
            return false;
        }
        if (noteDepth > 0 || comment.depth > 0) {
            note(QCoreApplication::translate("rtf", "comments inside notes (the words stay, the comments do not)"));
            return false;
        }
        const QVector<Relationship> *const outerLinks = ownLinks;
        ownLinks = comment.links ? comment.links : &noLinks;   // (a comment's ids never name the body's targets)
        ++comment.depth;
        QByteArray words = blocksText(found.value().blocks, 1);
        --comment.depth;
        ownLinks = outerLinks;
        if (words.isEmpty()) words = "\\pard \\par\n";
        if (comment.bytes + words.size() > mostNoteBytes) {   // (what the comment adds is checked before it is added)
            note(QCoreApplication::translate("rtf", "comments past the most that are saved (they are left out)"));
            return false;
        }
        ++comment.written;
        comment.bytes += words.size();
        const CommentPart &c = found.value();
        QByteArray g;
        if (!c.initials.isEmpty()) g += "{\\*\\atnid " + text(c.initials) + "}";
        if (!c.author.isEmpty()) g += "{\\*\\atnauthor " + text(c.author) + "}";
        g += "\\chatn{\\*\\annotation{\\*\\atnref " + QByteArray::number(id) + "}";
        if (const qint64 d = packedDate(c.date)) g += "{\\*\\atndate " + QByteArray::number(d) + "}";
        g += words + "}";
        comment.built.insert(id, g);
        return true;
    }

    // A range is written only with its comment: the marks of those whose comment was not written (no reference met, or only in a note) are taken out of the finished text, in one pass.
    void dropRangesWithoutComment(QByteArray &o)
    {
        QSet<int> gone;
        for (const int id : std::as_const(comment.ranged)) {
            if (comment.referenced.contains(id)) continue;
            gone.insert(id);
            if (!comment.inNote.contains(id)) note(QCoreApplication::translate("rtf", "comments with no place in the text (they are left out)"));
        }
        if (gone.isEmpty()) return;
        static const QByteArray mark = "{\\*\\atrf";
        QByteArray kept;
        kept.reserve(o.size());
        qsizetype from = 0, at = 0;
        for (qsizetype i = o.indexOf(mark); i >= 0; i = o.indexOf(mark, at)) {
            const qsizetype close = o.indexOf('}', i), space = o.indexOf(' ', i);
            if (close < 0 || space < 0 || space > close) { at = i + mark.size(); continue; }
            at = close + 1;
            if (!gone.contains(o.mid(space + 1, close - space - 1).toInt())) continue;
            kept += o.mid(from, i - from);
            from = at;
        }
        kept += o.mid(from);
        o = kept;
    }

    QByteArray inlines(const Paragraph &p)
    {
        QByteArray o;
        QVector<bool> links;   // for each open link, whether it is a field (closed with one more brace)
        struct LooseField {
            QString code;                // the pieces of the code, each trimmed
            QString exact;               // the pieces as held, not yet written (the spaces between a piece and an inner field are the code's)
            bool inResult = false;
            bool locked = false;   // the mark that begins it holds w:fldLock
            bool open = false;   // a field inside its code began: its group and the code before it are written, the rest of the code follows the inner field
        };
        QVector<LooseField> fields;   // the fields whose marks are separate pieces of the paragraph
        int markSkip = 0;             // the letters of the next run of text that are a note's mark (written with the note)
        for (qsizetype index = 0; index < p.content.size(); ++index) {
            const Inline &in = p.content[index];
            if (in.kind == Inline::Text) {
                const QString words = markSkip ? in.text.mid(markSkip) : in.text;
                markSkip = 0;
                if (!words.isEmpty()) o += group(in.props, words);
                continue;
            }
            if (in.kind == Inline::ParaAtom) {
                if (in.tag == QLatin1String("hyperlink")) {
                    if (in.role == Inline::Open) {
                        static const QRegularExpression rid(QStringLiteral("r:id\\s*=\\s*\"([^\"]+)\""), QRegularExpression::CaseInsensitiveOption), anchor(QStringLiteral("anchor\\s*=\\s*\"([^\"]+)\""));
                        const QString tag = QString::fromUtf8(in.raw);
                        QString link;
                        if (const auto m = rid.match(tag); m.hasMatch())
                            for (const Relationship &r : (ownLinks ? *ownLinks : doc.mainRelationships))
                                if (r.id == m.captured(1)) link = r.target;
                        if (link.isEmpty())
                            if (const auto m = anchor.match(tag); m.hasMatch()) link = QStringLiteral("#") + m.captured(1);
                        if (link.startsWith(QLatin1Char('#'))) note(QCoreApplication::translate("rtf", "bookmarks, and the links that go to them (the words stay)"));
                        if (!link.isEmpty()) o += "{\\field{\\*\\fldinst HYPERLINK \"" + text(link) + "\"}{\\fldrslt ";
                        else o += "{";
                        links << !link.isEmpty();
                    } else if (in.role == Inline::Close && !links.isEmpty()) {
                        o += links.takeLast() ? "}}" : "}";
                    }
                    continue;
                }
                if (in.tag == QLatin1String(kFieldGroupTag.data())) {
                    const QString code = instructionOf(in.raw);
                    if (!code.isEmpty()) o += fieldOpen(lockedMark(in.raw)) + text(code) + "}{\\fldrslt " + (in.display.isEmpty() ? QByteArray() : group(in.props, in.display)) + "}}";
                    else if (!in.display.isEmpty()) o += group(in.props, in.display);
                    continue;
                }
                if (in.tag == QLatin1String("bookmarkStart")) {
                    // (a bookmark with a name that starts with an underscore is one the program keeps for itself: not the person's)
                    static const QRegularExpression named(QStringLiteral("w:name\\s*=\\s*\"([^_\"][^\"]*)\""));
                    if (named.match(QString::fromUtf8(in.raw)).hasMatch()) note(QCoreApplication::translate("rtf", "bookmarks, and the links that go to them (the words stay)"));
                    else if (in.raw.contains("w:name=\"_EnvFeed_")) note(QCoreApplication::translate("rtf", "how an envelope goes into the printer (the page stays as it is laid)"));
                    continue;
                }
                if (in.tag == QLatin1String("bookmarkEnd") || in.tag == QLatin1String("proofErr")) continue;
                if (in.tag == QLatin1String("sdt") || in.tag == QLatin1String("sdtContent")) {
                    note(QCoreApplication::translate("rtf", "content controls (the text in them is kept)"));
                    noteControlKinds(in.raw, [&](const QString &what) { note(what); });
                    continue;
                }
                if (in.tag == QLatin1String("oMath") || in.tag == QLatin1String("oMathPara")) note(QStringLiteral("equations (their text is kept)"));
                if (in.tag == QLatin1String("commentRangeStart") || in.tag == QLatin1String("commentRangeEnd")) {
                    const int id = commentIdIn(in.raw);
                    if (commentWanted(id)) {
                        o += (in.tag == QLatin1String("commentRangeStart") ? "{\\*\\atrfstart " : "{\\*\\atrfend ") + QByteArray::number(id) + "}";
                        comment.ranged.insert(id);
                    }
                    continue;
                }
                if (in.tag == QLatin1String("ins") || in.tag == QLatin1String("del") || in.tag == QLatin1String("moveFrom") || in.tag == QLatin1String("moveTo")) {
                    note(QStringLiteral("tracked changes (the text is kept as it stands)"));
                    continue;
                }
                if (!in.display.isEmpty()) o += group(in.props, in.display);
                continue;
            }
            // a RunAtom: a picture, a field mark, a note reference...
            if (in.raw.contains("w:fldChar")) {
                static const QRegularExpression kind(QStringLiteral("fldCharType\\s*=\\s*\"(\\w+)\""));
                const QString type = kind.match(QString::fromUtf8(in.raw)).captured(1);
                if (type == QLatin1String("begin")) {
                    // (A field that begins in the code of another is written inside that code, as far as the depth the reader keeps.)
                    if (!fields.isEmpty() && !fields.last().inResult && fields.size() < kMaxFieldDepth) {
                        LooseField &outer = fields.last();
                        if (!outer.open) o += fieldOpen(outer.locked) + text(outer.exact.sliced(firstNonSpace(outer.exact)));
                        else o += text(outer.exact);
                        outer.open = true;
                        outer.exact.clear();
                    }
                    fields.push_back({});
                    fields.last().locked = lockedMark(in.raw);
                } else if (type == QLatin1String("separate") && !fields.isEmpty()) {
                    LooseField &f = fields.last();
                    o += (f.open ? text(f.exact.left(afterLastNonSpace(f.exact))) : fieldOpen(f.locked) + text(f.code.trimmed())) + "}{\\fldrslt ";
                    f.inResult = true;
                } else if (type == QLatin1String("end") && !fields.isEmpty()) {
                    const LooseField f = fields.takeLast();
                    if (f.inResult) o += "}}";
                    else if (f.open) o += text(f.exact.left(afterLastNonSpace(f.exact))) + "}}";
                    else o += fieldOpen(f.locked) + text(f.code.trimmed()) + "}}";
                }
                continue;
            }
            if (in.raw.contains("instrText")) {
                if (!fields.isEmpty()) {
                    fields.last().code += instructionOf(in.raw);
                    fields.last().exact += instructionOf(in.raw, false);
                }
                continue;
            }
            if (in.raw.contains("<w:drawing") || in.raw.contains("<w:pict")) {
                QByteArray pic;
                if (picture(in.raw, &pic)) o += "{" + pic + "}";
                else note(QStringLiteral("drawings, shapes, and text boxes"));
                continue;
            }
            if (in.tag == QLatin1String("footnoteRef") || in.tag == QLatin1String("endnoteRef")) {
                // (the automatic mark at the head of a note's words)
                o += "{" + (!in.props.style.isEmpty() && styleNumber.contains(in.props.style) ? "\\cs" + QByteArray::number(styleNumber.value(in.props.style)) : QByteArray()) + "\\super\\chftn}";
                continue;
            }
            if (in.raw.contains("footnoteReference") || in.raw.contains("endnoteReference")) {
                // (a reference that says its mark follows has the mark in the text after it: written with the note, and not again as text)
                QString mark;
                if (!in.display.isEmpty() && index + 1 < p.content.size() && p.content[index + 1].kind == Inline::Text && p.content[index + 1].text.startsWith(in.display) && marksFollow(in.raw)) {
                    mark = in.display;
                    markSkip = int(mark.size());
                }
                o += noteGroup(in.raw.contains("endnoteReference") ? 1 : 0, in.raw, mark, in.props);
                continue;
            }
            if (in.raw.contains("commentReference")) {
                const int id = commentIdIn(in.raw);
                if (commentWanted(id) && comment.built.contains(id)) {
                    if (noteDepth > 0 || comment.depth > 0) {   // (its range was met in the body: the comment is not written, and the range is taken out at the end)
                        comment.built.remove(id);
                        comment.inNote.insert(id);
                        note(QCoreApplication::translate("rtf", "comments inside notes (the words stay, the comments do not)"));
                    } else {
                        o += comment.built.take(id);   // (once: a second mark of the same comment writes nothing)
                        comment.referenced.insert(id);
                    }
                }
                continue;
            }
            if (in.raw.contains("oMath")) note(QStringLiteral("equations (their text is kept)"));
            if (!in.display.isEmpty()) o += group(in.props, in.display);
        }
        // (A field the paragraph ends in keeps its groups closed: one opened for an inner field closes its code as it stands, and the rest write nothing.)
        while (!fields.isEmpty()) {
            const LooseField f = fields.takeLast();
            o += f.inResult ? QByteArray("}}") : f.open ? text(f.exact.left(afterLastNonSpace(f.exact))) + "}}" : QByteArray();
        }
        while (!links.isEmpty()) o += links.takeLast() ? "}}" : "}";
        return o;
    }

    QByteArray para(const Paragraph &p, const QByteArray &ending, bool inTable = false)
    {
        QByteArray o = inTable ? "\\pard\\intbl" : "\\pard";
        int style = 0;
        if (!p.props.style.isEmpty() && styleNumber.contains(p.props.style)) style = styleNumber.value(p.props.style);
        else if (const QString d = doc.styles.defaultId(QStringLiteral("paragraph")); styleNumber.contains(d)) style = styleNumber.value(d);
        o += "\\s" + QByteArray::number(style);
        if (p.props.numId && *p.props.numId > 0) {
            const int numId = *p.props.numId;
            if (!listNumber.contains(numId) && doc.numbering.num(numId)) {
                listNumber.insert(numId, int(listNumber.size()) + 1);
                listOrder << numId;
            }
            if (listNumber.contains(numId)) o += "\\ls" + QByteArray::number(listNumber.value(numId)) + "\\ilvl" + QByteArray::number(std::clamp(p.props.ilvl.value_or(0), 0, 8));
        }
        o += paragraph(p.props);
        // (the paragraph mark's own looks, for the paragraph's last run)
        if (!o.endsWith(' ')) o += ' ';
        return o + inlines(p) + ending;
    }

    // ---- sections
    QByteArray sectionHead(const SectionProps &s)
    {
        QByteArray o = "\\sectd";
        const QString t = s.type;
        o += t == QLatin1String("continuous") ? "\\sbkcont" : t == QLatin1String("evenPage") ? "\\sbkeven" : t == QLatin1String("oddPage") ? "\\sbkodd" : t == QLatin1String("nextColumn") ? "\\sbkcol" : "\\sbkpage";
        const bool landscape = s.orient == QLatin1String("landscape");
        o += "\\pgwsxn" + QByteArray::number(s.pageW) + "\\pghsxn" + QByteArray::number(s.pageH) + (landscape ? "\\lndscpsxn" : "") + "\\marglsxn" + QByteArray::number(s.left) + "\\margrsxn" +
             QByteArray::number(s.right) + "\\margtsxn" + QByteArray::number(s.top) + "\\margbsxn" + QByteArray::number(s.bottom) + "\\guttersxn" + QByteArray::number(s.gutter) + "\\headery" +
             QByteArray::number(s.header) + "\\footery" + QByteArray::number(s.footer);
        if (s.titlePg) o += "\\titlepg";
        // (the printer's paper source: a tray that is not a whole number is not written)
        if (const std::optional<int> tray = paperSourceOf(s, true)) o += "\\binfsxn" + QByteArray::number(*tray);
        if (const std::optional<int> tray = paperSourceOf(s, false)) o += "\\binsxn" + QByteArray::number(*tray);
        if (s.cols > 1) o += "\\cols" + QByteArray::number(s.cols) + "\\colsx" + QByteArray::number(s.colSpace);
        if (s.pageStart) o += "\\pgnstarts" + QByteArray::number(*s.pageStart) + "\\pgnrestart";
        if (s.pageFormat == QLatin1String("lowerRoman")) o += "\\pgnlcrm";
        else if (s.pageFormat == QLatin1String("upperRoman")) o += "\\pgnucrm";
        else if (s.pageFormat == QLatin1String("lowerLetter")) o += "\\pgnlcltr";
        else if (s.pageFormat == QLatin1String("upperLetter")) o += "\\pgnucltr";
        else if (s.pageFormat == QLatin1String("decimal") || s.pageFormat.isEmpty()) o += "\\pgndec";
        return o + "\n";
    }

    QByteArray headerParts(const SectionProps &s, int depth)
    {
        QByteArray o;
        const HeaderRefs refs = headerRefsOf(s);
        static const char *header[3] = {"\\headerr", "\\headerf", "\\headerl"};
        static const char *footer[3] = {"\\footerr", "\\footerf", "\\footerl"};
        for (int footerKind = 0; footerKind < 2; ++footerKind)
            for (int slot = 0; slot < 3; ++slot) {
                const QString id = footerKind ? refs.footer[slot] : refs.header[slot];
                if (id.isEmpty()) continue;
                QString target;
                for (const Relationship &r : doc.mainRelationships)
                    if (r.id == id && !r.external) target = r.target;
                for (const KeptPart &p : doc.parts) {
                    if (p.name.compare(target, Qt::CaseInsensitive) != 0 && !p.name.endsWith(QLatin1Char('/') + target, Qt::CaseInsensitive)) continue;
                    QVector<Block> blocks;
                    if (!readBlocks(p.data, &blocks, true)) break;
                    ownLinks = &noLinks;
                    for (auto links = doc.partRelationships.cbegin(); links != doc.partRelationships.cend(); ++links)
                        if (links.key().compare(p.name, Qt::CaseInsensitive) == 0) ownLinks = &links.value();
                    QByteArray body = blocksText(blocks, depth + 1);
                    ownLinks = nullptr;
                    if (body.isEmpty()) body = "\\pard \\par\n";
                    o += "{" + QByteArray(footerKind ? footer[slot] : header[slot]) + " " + body + "}\n";
                    break;
                }
            }
        return o;
    }

    // ---- tables
    QByteArray cellBorders(const TableMark &c, const TableMark &table, bool firstRow, bool lastRow, bool firstCol, bool lastCol)
    {
        auto side = [&](const char *name, const TableBorder &own, const TableBorder &fallback) {
            const TableBorder &b = own.stated() ? own : fallback;
            if (!b.stated() || b.val == QLatin1String("nil") || b.val == QLatin1String("none") || b.size <= 0) return QByteArray();
            Border x;
            x.val = b.val;
            x.size = b.size;
            x.space = b.space;
            x.color = b.color;
            return QByteArray("\\clbrdr") + name + border("", x).mid(5);   // (the cell's border words are the paragraph's with "clbrdr" in front)
        };
        return side("t", c.top, firstRow ? table.top : table.insideH) + side("l", c.left, firstCol ? table.left : table.insideV) + side("b", c.bottom, lastRow ? table.bottom : table.insideH) +
               side("r", c.right, lastCol ? table.right : table.insideV);
    }

    QByteArray tableText(const QVector<Block> &blocks, qsizetype from, qsizetype to, int depth)
    {
        // The table's own marks, with its style's borders where it states none.
        TableMark table = *blocks[from].table;
        const TableStyleDef &def = doc.styles.tableStyle(table.style);
        auto fill = [](TableBorder *own, const TableBorder &style) {
            if (!own->stated()) *own = style;
        };
        fill(&table.top, def.base.tbl.top);
        fill(&table.left, def.base.tbl.left);
        fill(&table.bottom, def.base.tbl.bottom);
        fill(&table.right, def.base.tbl.right);
        fill(&table.insideH, def.base.tbl.insideH);
        fill(&table.insideV, def.base.tbl.insideV);
        // The rows: where each starts and ends.
        QByteArray o;
        QVector<qsizetype> rowFrom, rowTo;
        int level = 0;
        for (qsizetype i = from + 1; i < to; ++i) {
            const Block &b = blocks[i];
            if (b.isRaw && b.tag == QLatin1String("tbl")) level += b.role == Inline::Open ? 1 : b.role == Inline::Close ? -1 : 0;
            if (level == 0 && b.isRaw && b.tag == QLatin1String("tr")) {
                if (b.role == Inline::Open) rowFrom << i;
                else if (b.role == Inline::Close && rowTo.size() < rowFrom.size()) rowTo << i;
            }
        }
        const int rows = int(std::min(rowFrom.size(), rowTo.size()));
        // (Each row of a table that has the text going round it says where the table is; a table in a table does not.)
        const QByteArray placeText = depth == 0 ? placeWords(table.original.isEmpty() ? blocks[from].raw : table.original) : QByteArray();
        for (int r = 0; r < rows; ++r) {
            const TableMark row = rowMarkOf(blocks[rowFrom[r]]);
            struct Cell {
                TableMark mark;
                qsizetype from, to;
            };
            QVector<Cell> cells;
            int nest = 0;
            for (qsizetype i = rowFrom[r] + 1; i < rowTo[r]; ++i) {
                const Block &b = blocks[i];
                if (!b.isRaw) continue;
                if (b.tag == QLatin1String("tbl")) nest += b.role == Inline::Open ? 1 : b.role == Inline::Close ? -1 : 0;
                if (nest == 0 && b.tag == QLatin1String("tc")) {
                    if (b.role == Inline::Open) cells.push_back({cellMarkOf(b), i + 1, i + 1});
                    else if (b.role == Inline::Close && !cells.isEmpty()) cells.last().to = i;
                }
            }
            QByteArray head = "\\trowd\\trgaph108";
            if (table.indent.isDxa() && table.indent.w) head += "\\trleft" + QByteArray::number(table.indent.w);
            if (table.jc == QLatin1String("center")) head += "\\trqc";
            else if (table.jc == QLatin1String("right") || table.jc == QLatin1String("end")) head += "\\trqr";
            if (row.height) head += "\\trrh" + QByteArray::number(row.heightRule == QLatin1String("exact") ? -row.height : row.height);
            if (!placeText.isEmpty()) head += placeText;
            if (row.header) head += "\\trhdr";
            if (row.cantSplit) head += "\\trkeep";
            int edge = table.indent.isDxa() ? table.indent.w : 0;
            for (int g = 0; g < row.gridBefore && g < table.grid.size(); ++g) edge += table.grid[g];
            int col = row.gridBefore;
            QByteArray defs;
            for (int c = 0; c < cells.size(); ++c) {
                const TableMark &m = cells[c].mark;
                const int span = std::max(1, m.span);
                // (a cell across several columns is the first of that many cells, joined: \clmgf, then \clmrg for the rest, each with its column's edge)
                for (int k = 0; k < span; ++k) {
                    int width = col + k < table.grid.size() ? table.grid[col + k] : 0;
                    if (width == 0) width = span == 1 && m.cellWidth.isDxa() && m.cellWidth.w ? m.cellWidth.w : 1440;
                    edge += width;
                    if (span > 1) defs += k == 0 ? "\\clmgf" : "\\clmrg";
                    if (m.vMerge == QLatin1String("restart")) defs += "\\clvmgf";
                    else if (m.vMerge == QLatin1String("continue")) defs += "\\clvmrg";
                    if (m.vAlign == QLatin1String("center")) defs += "\\clvertalc";
                    else if (m.vAlign == QLatin1String("bottom")) defs += "\\clvertalb";
                    defs += cellBorders(m, table, r == 0, r == rows - 1, c == 0 && k == 0, c == cells.size() - 1 && k == span - 1);
                    if (!m.shdFill.isEmpty() && m.shdFill != QLatin1String("auto")) defs += "\\clcbpat" + QByteArray::number(color(m.shdFill));
                    defs += "\\cellx" + QByteArray::number(edge);
                }
                col += span;
            }
            o += head + defs + "\n";
            for (const Cell &c : std::as_const(cells)) {
                QByteArray inner = blocksText(blocks, c.from, c.to, depth + 1, true);
                if (inner.isEmpty()) inner = "\\pard\\intbl \\par\n";
                o += inner + "\\cell\n";
                for (int k = 1; k < std::max(1, c.mark.span); ++k) o += "\\pard\\intbl \\cell\n";
            }
            o += "\\row\n";
        }
        return o;
    }

    QByteArray blocksText(const QVector<Block> &blocks, int depth) { return blocksText(blocks, 0, blocks.size(), depth, false); }

    // The blocks [from, to) of a story. A paragraph that ends a section ends it with \sect; `inCell` paragraphs are in a table cell.
    QByteArray blocksText(const QVector<Block> &blocks, qsizetype from, qsizetype to, int depth, bool inCell)
    {
        QByteArray o;
        for (qsizetype i = from; i < to; ++i) {
            const Block &b = blocks[i];
            if (b.isRaw) {
                if (b.role == Inline::Open && b.tag == QLatin1String("tbl") && b.table && depth < kMostDepth) {
                    // to the table's end
                    int level = 0;
                    qsizetype end = i;
                    for (qsizetype k = i; k < to; ++k) {
                        if (blocks[k].isRaw && blocks[k].tag == QLatin1String("tbl")) level += blocks[k].role == Inline::Open ? 1 : blocks[k].role == Inline::Close ? -1 : 0;
                        if (level == 0) {
                            end = k;
                            break;
                        }
                    }
                    if (end > i) {
                        o += tableText(blocks, i, end, depth);
                        i = end;
                        continue;
                    }
                }
                if (b.role == Inline::Open && b.tag == QLatin1String("sdt") && !b.raw.contains("docPartGallery")) {
                    note(QCoreApplication::translate("rtf", "content controls (the text in them is kept)"));
                    noteControlKinds(b.raw, [&](const QString &what) { note(what); });
                }
                if (b.role == Inline::Single && !b.display.isEmpty()) o += "\\pard " + text(b.display) + "\\par\n";
                continue;
            }
            o += para(b.para, "\\par\n", inCell);
        }
        return o;
    }
};

} // namespace

QByteArray writeRtf(const Document &doc, QStringList *notKept, QString *error, qsizetype mostNoteBytes)
{
    Q_UNUSED(error);
    Writer w(doc, mostNoteBytes);
    // The styles first (they number what the text refers to); then the text, which asks the tables for the fonts, colors, and lists it uses.
    const QByteArray styles = w.styleTable();
    // A section's formatting leads its text; its last paragraph carries the section's end.
    QVector<SectionProps> sections;
    for (const Block &b : doc.body)
        if (!b.isRaw && b.para.props.section) sections << *b.para.props.section;
    sections << doc.lastSection;
    QByteArray body;
    int section = 0;
    body += w.sectionHead(sections[0]) + w.headerParts(sections[0], 0);
    // (walked a block at a time so that a section's end can follow its last paragraph)
    qsizetype start = 0;
    QByteArray chunk;
    for (qsizetype i = 0; i < doc.body.size(); ++i) {
        const Block &b = doc.body[i];
        if (b.isRaw || !b.para.props.section) continue;
        // a section's blocks, its last paragraph written with \sect
        QVector<Block> part = doc.body.mid(start, i - start + 1);
        Paragraph last = part.last().para;
        part.removeLast();
        chunk = w.blocksText(part, 0);
        chunk += w.para(last, "\\sect\n");
        body += chunk;
        start = i + 1;
        ++section;
        if (section < sections.size()) body += w.sectionHead(sections[section]) + w.headerParts(sections[section], 0);
    }
    if (start < doc.body.size()) body += w.blocksText(doc.body.mid(start), 0);
    else body += "\\pard \\par\n";
    const QByteArray lists = w.listTables();
    QByteArray o = "{\\rtf1\\ansi\\ansicpg1252\\uc1\\deff0\\deftab" + QByteArray::number(doc.defaultTabStop) + "\n{\\fonttbl";
    if (w.fonts.isEmpty()) w.font(QStringLiteral("Times New Roman"));
    for (int i = 0; i < w.fonts.size(); ++i) o += "{\\f" + QByteArray::number(i) + "\\fnil " + Writer::text(w.fonts[i]) + ";}";
    o += "}\n{\\colortbl;";
    for (const QString &c : std::as_const(w.colors)) {
        bool ok = false;
        const uint v = c.toUInt(&ok, 16);
        o += "\\red" + QByteArray::number((v >> 16) & 255) + "\\green" + QByteArray::number((v >> 8) & 255) + "\\blue" + QByteArray::number(v & 255) + ";";
    }
    o += "}\n{\\stylesheet\n" + styles + "}\n" + lists + body + "}\n";
    for (int kind = 0; kind < 2; ++kind) {
        w.loadNotes(kind);
        for (auto n = w.noteKind[kind].byId.cbegin(); n != w.noteKind[kind].byId.cend(); ++n)
            if (!w.noteKind[kind].referenced.contains(n.key())) w.note(QCoreApplication::translate("rtf", "notes with no place in the text (their words are left out)"));
    }
    w.dropRangesWithoutComment(o);
    w.loadComments();
    for (auto c = w.comment.byId.cbegin(); c != w.comment.byId.cend(); ++c)
        if (!w.comment.decided.contains(c.key())) w.note(QCoreApplication::translate("rtf", "comments with no place in the text (they are left out)"));
    if (w.comment.written > 0) {
        // (The file has no place for who a comment answers, or whether it is settled: each is written as a comment of its own, still open.)
        for (const Relationship &r : doc.mainRelationships) {
            if (r.external || !r.type.endsWith(QLatin1String("/commentsExtended"))) continue;
            for (const KeptPart &p : doc.parts) {
                if (p.name.compare(r.target, Qt::CaseInsensitive) != 0 && !p.name.endsWith(QLatin1Char('/') + r.target, Qt::CaseInsensitive)) continue;
                if (p.data.contains("paraIdParent")) w.note(QCoreApplication::translate("rtf", "which comments are replies (each is saved as a comment of its own)"));
                if (p.data.contains("done=\"1\"") || p.data.contains("done=\"true\"")) w.note(QCoreApplication::translate("rtf", "which comments are resolved (they are saved as open)"));
            }
        }
    }
    if (notKept) *notKept = w.lost;
    return o;
}

bool writesTablePlace(const QByteArray &tableStart)
{
    return !placeWords(tableStart).isEmpty();
}

} // namespace jp::office::rtf
