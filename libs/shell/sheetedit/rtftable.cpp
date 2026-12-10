#include "sheetedit/rtftable.h"

#include "rtf/rtf.h"
#include "sheet/entry.h"
#include "wml/wml.h"

#include <QCoreApplication>
#include <QMimeData>
#include <QStringList>

#include <algorithm>
#include <cstring>
#include <optional>

namespace jp::crunch {

using jp::office::sheet::CellRange;
using jp::office::sheet::FormatChange;
namespace sh = jp::office::sheet;

QByteArray rtfOfClipboard(const QMimeData *mime)
{
    if (!mime) return {};
    static const QStringList names = {QStringLiteral("text/rtf"), QStringLiteral("application/rtf"), QStringLiteral("text/richtext"),
                                      QStringLiteral("application/x-qt-windows-mime;value=\"Rich Text Format\"")};
    const QStringList have = mime->formats();
    for (const QString &name : names) {
        if (!have.contains(name)) continue;
        const QByteArray bytes = mime->data(name);
        if (bytes.size() <= kMostPastedRtf && jp::office::rtf::looksLikeRtf(bytes)) return bytes;
    }
    return {};
}

bool rtfTooLarge(const QMimeData *mime)
{
    if (!mime) return false;
    static const QStringList names = {QStringLiteral("text/rtf"), QStringLiteral("application/rtf"), QStringLiteral("text/richtext"),
                                      QStringLiteral("application/x-qt-windows-mime;value=\"Rich Text Format\"")};
    const QStringList have = mime->formats();
    for (const QString &name : names)
        if (have.contains(name) && mime->data(name).size() > kMostPastedRtf) return true;
    return false;
}

bool hasRtfFormat(const QMimeData *mime)
{
    return !rtfOfClipboard(mime).isEmpty();
}

namespace {

namespace wml = jp::office::wml;

// What a run of text or an atom (a picture, a field mark, a link) of a paragraph is, for what the paste says it left out.
enum class AtomKind { Quiet, Picture, Field, Other };

AtomKind kindOfAtom(const wml::Inline &in)
{
    const QString &t = in.tag;
    if (t == QLatin1String("drawing") || t == QLatin1String("pict") || t == QLatin1String("object") || t == QLatin1String("AlternateContent")) return AtomKind::Picture;
    if (t == QLatin1String("fldChar") || t == QLatin1String("instrText") || t == QLatin1String("fldSimple") || t == QLatin1String("hyperlink")) return AtomKind::Field;
    if (t.isEmpty() || t == QLatin1String("bookmarkStart") || t == QLatin1String("bookmarkEnd") || t == QLatin1String("proofErr") || t == QLatin1String("lastRenderedPageBreak") || t == QLatin1String("tab")
        || t == QLatin1String("br") || t == QLatin1String("noBreakHyphen") || t == QLatin1String("softHyphen") || t == QLatin1String("permStart") || t == QLatin1String("permEnd"))
        return AtomKind::Quiet;
    return AtomKind::Other;
}

// A color "RRGGBB" as the sheet's; none for "auto" or nothing.
std::optional<sh::ColorSpec> colorOf(const QString &hex)
{
    if (hex.size() != 6) return std::nullopt;
    bool ok = false;
    const quint32 rgb = hex.toUInt(&ok, 16);
    if (!ok) return std::nullopt;
    return sh::ColorSpec::fromRgb(rgb);
}

// A border of a cell (or, where the cell says none, of its table) as the sheet's.
std::optional<sh::BorderSide> borderOf(const wml::TableBorder &own, const wml::TableBorder &table)
{
    const wml::TableBorder &b = own.stated() ? own : table;
    if (!b.stated()) return std::nullopt;
    sh::BorderSide side;
    const QString &v = b.val;
    if (v == QLatin1String("nil") || v == QLatin1String("none") || b.size <= 0) return std::nullopt;
    if (v == QLatin1String("double")) side.style = sh::BorderStyle::Double;
    else if (v == QLatin1String("dotted")) side.style = sh::BorderStyle::Dotted;
    else if (v.startsWith(QLatin1String("dash"))) side.style = sh::BorderStyle::Dashed;
    else if (v == QLatin1String("thick") || b.size >= 18) side.style = sh::BorderStyle::Thick;
    else if (b.size >= 9) side.style = sh::BorderStyle::Medium;
    else if (b.size <= 1) side.style = sh::BorderStyle::Hair;
    else side.style = sh::BorderStyle::Thin;
    if (const auto c = colorOf(b.color)) side.color = *c;
    return side;
}

// Everything that goes in the cell as it is read.
struct CellPart {
    QStringList paragraphs;
    std::optional<FormatChange> look;      // from the first run that has words
    bool lookTaken = false;
};

class Walker
{
public:
    Walker(const wml::Document &doc, RichTable *out) : m_doc(doc), m_out(out) {}

    void run()
    {
        const wml::RunProps base = m_doc.styles.run(m_doc.styles.defaultId(QStringLiteral("paragraph")), QString());
        m_base = base;
        int depth = 0, tables = 0;
        bool inFirst = false;
        for (const wml::Block &b : m_doc.body) {
            if (b.isRaw) {
                if (b.tag == QLatin1String("tbl")) {
                    if (b.role == wml::Inline::Open) {
                        ++depth;
                        if (depth == 1) {
                            ++tables;
                            inFirst = tables == 1;
                            if (inFirst) m_table = b.table;
                            else m_out->otherTables = true;
                        } else {
                            m_out->nestedTables = true;
                        }
                    } else if (b.role == wml::Inline::Close) {
                        if (depth == 1) inFirst = false;
                        if (depth > 0) --depth;
                    }
                } else if (depth == 1 && inFirst) {
                    if (b.tag == QLatin1String("tr")) {
                        if (b.role == wml::Inline::Open) startRow(b.table);
                        else endRow();
                    } else if (b.tag == QLatin1String("tc")) {
                        if (b.role == wml::Inline::Open) startCell(b.table);
                        else endCell();
                    }
                }
                continue;
            }
            if (depth == 0) {
                if (m_chars >= kMaxRtfChars) {   // (the paragraphs themselves are held by the reader, to 450,000)
                    m_out->tooMuch = true;
                    continue;
                }
                CellPart part;
                paragraph(b.para, &part, false);
                const QString text = part.paragraphs.value(0);
                m_chars += text.size() + 1;
                // (a row each, above and below the table's rows in the order of the document, as the text of a copied page with a table is pasted)
                m_out->rows.append(QStringList{text});
                m_out->lookAt.append(QVector<qint32>{-1});
                ++m_rowNo;
                m_looseEnd = text.isEmpty() ? m_looseEnd + 1 : 0;
            } else if (depth == 1 && inFirst && m_inCell) {
                if (m_cellChars >= jp::office::sheet::kMaxCellChars) {   // (a cell holds no more: the rest of its paragraphs are not read)
                    m_out->cellsCut = true;
                    continue;
                }
                const qsizetype had = m_cell.paragraphs.size();
                paragraph(b.para, &m_cell, true);
                if (m_cell.paragraphs.size() > had) m_cellChars += m_cell.paragraphs.last().size() + 1;
            } else if (depth > 1) {
                m_out->nestedTables = true;   // (the words of a table in a cell are left out with it)
            }
        }
        if (m_rowOpen) endRow();
        // (the empty paragraphs at the end are dropped)
        while (m_looseEnd > 0 && !m_out->rows.isEmpty()) {
            m_out->rows.removeLast();
            m_out->lookAt.removeLast();
            --m_looseEnd;
        }
        if (tables > 0) finishTable();
    }

private:
    // ---- the table
    void startRow(const std::shared_ptr<const wml::TableMark> &mark)
    {
        if (m_rowOpen) endRow();
        m_rowOpen = true;
        m_row = QStringList();
        m_rowLooks = QVector<qint32>();
        m_col = 0;
        if (mark && mark->gridBefore > 0) {
            const int pad = std::min(mark->gridBefore, wml::kMaxTableColumns);
            for (int i = 0; i < pad; ++i) {
                m_row << QString();
                m_rowLooks << -1;
            }
            m_col = pad;
        }
    }

    void endRow()
    {
        if (!m_rowOpen) return;
        m_rowOpen = false;
        m_out->rows.append(m_row);
        m_out->lookAt.append(m_rowLooks);
        ++m_rowNo;
        m_looseEnd = 0;
    }

    void startCell(const std::shared_ptr<const wml::TableMark> &mark)
    {
        if (!m_rowOpen) startRow(nullptr);
        m_inCell = true;
        m_cell = CellPart();
        m_cellChars = 0;
        m_cellMark = mark;
    }

    void endCell()
    {
        if (!m_inCell) return;
        m_inCell = false;
        const int span = std::clamp(m_cellMark ? m_cellMark->span : 1, 1, wml::kMaxTableColumns);
        const QString vMerge = m_cellMark ? m_cellMark->vMerge : QString();
        const quint32 row = quint32(m_rowNo), col = quint32(m_col);
        // (what a vertical merge continues is the cell above it: the words of the cell that continues it are joined to that cell's, after a line break, as the merged cell shows the first cell's)
        const bool continues = vMerge == QLatin1String("continue") && m_open.contains(m_col);
        while (!m_cell.paragraphs.isEmpty() && m_cell.paragraphs.last().isEmpty()) m_cell.paragraphs.removeLast();
        QString text = m_cell.paragraphs.join(QLatin1Char('\n'));
        cutToACell(&text);
        if (continues) {
            const VMerge &v = m_open[m_col];
            if (!text.isEmpty() && v.row1 < quint32(m_out->rows.size()) && v.col1 < quint32(m_out->rows[int(v.row1)].size())) {
                QString &above = m_out->rows[int(v.row1)][int(v.col1)];
                above += (above.isEmpty() ? QString() : QStringLiteral("\n")) + text;
                cutToACell(&above);
            }
            text.clear();
        }
        qint32 look = -1;
        if (!continues) {
            if (m_cell.look) {
                look = lookIndex(*m_cell.look);
            } else {
                FormatChange f;   // (a cell with no words has its own shading and borders)
                cellLook(&f);
                look = lookIndex(f);
            }
        }
        // the cell, and the cells a span of columns stands for
        for (int i = 0; i < span; ++i) {
            m_row << (i == 0 ? text : QString());
            m_rowLooks << (i == 0 ? look : qint32(-1));
        }
        // merges: a span of columns, a vertical merge that restarts or continues
        if (continues) {
            VMerge &v = m_open[m_col];
            v.row2 = row;
        } else {
            closeVertical(m_col);
            if (vMerge == QLatin1String("restart")) m_open.insert(m_col, VMerge{row, quint32(m_col), row, quint32(m_col + span - 1)});
            else if (span > 1) m_merges.push_back(CellRange{row, col, row, quint32(col + span - 1), true});
        }
        m_col += span;
    }

    // A cell holds up to kMaxCellChars characters (the limit typing in a cell has): what is longer is cut, and the paste says so.
    void cutToACell(QString *text)
    {
        if (text->size() <= jp::office::sheet::kMaxCellChars) return;
        text->truncate(jp::office::sheet::kMaxCellChars);
        m_out->cellsCut = true;
    }

    // A merge that ran down from a cell ends at the cell that does not continue it: it is a merge if it covers more than the one cell.
    void closeVertical(int col)
    {
        const auto it = m_open.constFind(col);
        if (it == m_open.constEnd()) return;
        const VMerge v = it.value();
        m_open.remove(col);
        if (v.row2 > v.row1 || v.col2 > v.col1) m_merges.push_back(CellRange{v.row1, v.col1, v.row2, v.col2, true});
    }

    void finishTable()
    {
        const QList<int> cols = m_open.keys();
        for (int col : cols) closeVertical(col);
        m_out->merges = m_merges;
        m_out->fromTable = true;
    }

    // ---- a paragraph of a cell (or outside): its words, and the look of its first words
    void paragraph(const wml::Paragraph &p, CellPart *part, bool inCell)
    {
        QString text;
        bool firstWords = false;
        for (const wml::Inline &in : p.content) {
            if (in.kind == wml::Inline::Text) {
                if (m_chars >= kMaxRtfChars) {
                    m_out->tooMuch = true;
                    break;
                }
                QString piece = in.text;
                piece.replace(QLatin1Char('\t'), QLatin1Char(' '));
                piece.replace(QChar(0x2028), QLatin1Char('\n'));
                piece.remove(QChar(0x000E)).remove(QChar(0x000C)).remove(QChar(0));
                if (piece.isEmpty()) continue;
                if (!firstWords && inCell && !part->lookTaken && !piece.trimmed().isEmpty()) {
                    firstWords = true;
                    part->lookTaken = true;
                    part->look = lookOf(p, in);
                }
                const qint64 room = std::max<qint64>(0, kMaxRtfChars - m_chars);
                if (piece.size() > room) {
                    piece.truncate(int(room));
                    m_out->tooMuch = true;
                }
                text += piece;
                m_chars += piece.size();
                continue;
            }
            switch (kindOfAtom(in)) {
            case AtomKind::Picture: m_out->pictures = true; break;
            case AtomKind::Field: m_out->fields = true; break;
            case AtomKind::Other: m_out->otherThings = true; break;
            case AtomKind::Quiet: break;
            }
        }
        if (text.size() > jp::office::sheet::kMaxCellChars) {
            text.truncate(jp::office::sheet::kMaxCellChars);
            m_out->tooMuch = true;
        }
        ++m_chars;
        part->paragraphs << text;
    }

    // The look the first words of a cell carry that a sheet cell holds: what differs from the document's own plain text (its default face, size, and color), the weights, the underline, the
    // alignment of its paragraph, and what the cell says of shading and borders.
    FormatChange lookOf(const wml::Paragraph &p, const wml::Inline &in) const
    {
        FormatChange f = textLook(p, in);
        cellLook(&f);
        return f;
    }

    FormatChange textLook(const wml::Paragraph &p, const wml::Inline &in) const
    {
        FormatChange f;
        const QString paraStyle = p.props.style.isEmpty() ? m_doc.styles.defaultId(QStringLiteral("paragraph")) : p.props.style;
        wml::RunProps r = m_doc.styles.run(paraStyle, in.props.style);
        r.overlay(in.props);
        const QString face = r.fonts ? (r.fonts->ascii.isEmpty() ? r.fonts->hAnsi : r.fonts->ascii) : QString();
        const QString baseFace = m_base.fonts ? (m_base.fonts->ascii.isEmpty() ? m_base.fonts->hAnsi : m_base.fonts->ascii) : QString();
        if (!face.isEmpty() && face != baseFace && face.size() <= sh::kMaxFontNameFileChars) f.fontName = face;
        if (r.size && r.size != m_base.size && *r.size >= 2 && *r.size <= 8190) f.fontSize = *r.size / 2.0;
        if (r.bold.value_or(false)) f.bold = true;
        if (r.italic.value_or(false)) f.italic = true;
        if (r.strike.value_or(false)) f.strike = true;
        if (r.underline && !r.underline->val.isEmpty() && r.underline->val != QLatin1String("none")) f.underline = r.underline->val == QLatin1String("double") ? sh::Underline::Double : sh::Underline::Single;
        if (r.color && r.color->val != QLatin1String("auto")) {
            const std::optional<sh::ColorSpec> c = colorOf(r.color->val);
            const bool same = m_base.color && m_base.color->val == r.color->val;
            if (c && !same) f.fontColor = *c;
        }
        // (the alignment: left is what a sheet does for words, so it says nothing)
        wml::ParaProps pp = m_doc.styles.paragraph(paraStyle);
        pp.overlay(p.props);
        if (pp.jc == QLatin1String("center")) f.horizontal = sh::HAlign::Center;
        else if (pp.jc == QLatin1String("right") || pp.jc == QLatin1String("end")) f.horizontal = sh::HAlign::Right;
        else if (pp.jc == QLatin1String("both") || pp.jc == QLatin1String("distribute")) f.horizontal = sh::HAlign::Justify;
        return f;
    }

    // What the cell itself says: its shading and its borders (the table's, where the cell has none of its own).
    void cellLook(FormatChange *out) const
    {
        FormatChange &f = *out;
        if (m_cellMark) {
            const wml::TableMark &c = *m_cellMark;
            if (!c.shdFill.isEmpty() && c.shdFill != QLatin1String("auto") && c.shdVal != QLatin1String("nil")) {
                if (const auto fill = colorOf(c.shdFill)) {
                    sh::FillSpec spec;
                    spec.pattern = sh::PatternKind::Solid;
                    spec.fg = *fill;
                    f.fill = spec;
                }
            }
            const wml::TableMark none;
            const wml::TableMark &t = m_table ? *m_table : none;
            if (const auto b = borderOf(c.top, t.top)) f.top = *b;
            if (const auto b = borderOf(c.left, t.left)) f.left = *b;
            if (const auto b = borderOf(c.bottom, t.bottom)) f.bottom = *b;
            if (const auto b = borderOf(c.right, t.right)) f.right = *b;
        }
    }

    // The place of a look among those the paste keeps (the same look once); -1 for none or when there are too many.
    qint32 lookIndex(const FormatChange &f)
    {
        const bool any = f.fontName || f.fontSize || f.bold || f.italic || f.strike || f.underline || f.fontColor || f.fill || f.horizontal || f.top || f.left || f.bottom || f.right;
        if (!any) return -1;
        const QString key = keyOf(f);
        const auto found = m_lookAt.constFind(key);
        if (found != m_lookAt.constEnd()) return found.value();
        if (m_out->looks.size() >= size_t(kMaxClipLooks)) {
            m_out->looksLeftOut = true;
            return -1;
        }
        m_out->looks.push_back(std::make_shared<const FormatChange>(f));
        m_lookAt.insert(key, qint32(m_out->looks.size() - 1));
        return qint32(m_out->looks.size() - 1);
    }

    static QString keyOf(const FormatChange &f)
    {
        auto color = [](const std::optional<sh::ColorSpec> &c) { return c ? QString::number(c->rgb) : QString(); };
        auto side = [](const std::optional<sh::BorderSide> &b) { return b ? QString::number(int(b->style)) + QLatin1Char('/') + QString::number(b->color.rgb) : QString(); };
        QStringList k;
        k << f.fontName.value_or(QString()) << (f.fontSize ? QString::number(*f.fontSize) : QString()) << (f.bold ? QStringLiteral("b") : QString()) << (f.italic ? QStringLiteral("i") : QString())
          << (f.strike ? QStringLiteral("s") : QString()) << (f.underline ? QString::number(int(*f.underline)) : QString()) << color(f.fontColor)
          << (f.fill ? QString::number(f.fill->fg.rgb) : QString()) << (f.horizontal ? QString::number(int(*f.horizontal)) : QString()) << side(f.top) << side(f.left) << side(f.bottom) << side(f.right);
        return k.join(QLatin1Char('|'));
    }

    struct VMerge {
        quint32 row1, col1, row2, col2;
    };

    const wml::Document &m_doc;
    RichTable *m_out;
    wml::RunProps m_base;
    std::shared_ptr<const wml::TableMark> m_table, m_cellMark;
    bool m_rowOpen = false, m_inCell = false;
    QStringList m_row;
    QVector<qint32> m_rowLooks;
    int m_col = 0;
    qint64 m_rowNo = 0;
    CellPart m_cell;
    QHash<int, VMerge> m_open;
    std::vector<CellRange> m_merges;
    QHash<QString, qint32> m_lookAt;
    qint64 m_chars = 0;
    qint64 m_cellChars = 0;  // the characters the cell being read holds so far
    qint64 m_looseEnd = 0;   // the empty paragraphs outside a table at the end of the rows so far
};

}   // namespace

// The paragraph and cell ends in the bytes (\par, \cell, \nestcell, \row: one more than there are paragraphs read, at most), counted without reading anything; stops past `most`.
static qint64 paragraphEnds(const QByteArray &rtf, qint64 most)
{
    qint64 n = 0;
    const char *d = rtf.constData();
    const qsizetype size = rtf.size();
    auto word = [&](qsizetype at, const char *w, qsizetype len) {
        if (at + 1 + len > size || memcmp(d + at + 1, w, size_t(len)) != 0) return false;
        const char next = at + 1 + len < size ? d[at + 1 + len] : ' ';
        return !((next >= 'a' && next <= 'z') || (next >= 'A' && next <= 'Z'));
    };
    for (qsizetype i = 0; i < size && n <= most; ++i) {
        if (d[i] != '\\') continue;
        if (word(i, "par", 3) || word(i, "cell", 4) || word(i, "nestcell", 8) || word(i, "row", 3)) ++n;
    }
    return n;
}

bool parseRtfTable(const QByteArray &rtf, RichTable *out)
{
    *out = RichTable();
    if (rtf.size() > kMostPastedRtf || !jp::office::rtf::looksLikeRtf(rtf)) return false;
    if (paragraphEnds(rtf, kMostPastedParagraphs) > kMostPastedParagraphs) {
        out->refused = true;
        return false;
    }
    jp::office::wml::Document doc;
    jp::office::wml::ReadNotes notes;
    QString error;
    // (the reader's sentences about its own limits, as it says them in this language)
    const QString tableLimit = QCoreApplication::translate("jp::office::rtf", "A table is larger than the limit, so part of it was left out.");
    const QStringList limits = {QCoreApplication::translate("jp::office::rtf", "The document is larger than the limit, so the rest of it was left out."), tableLimit,
                                QCoreApplication::translate("jp::office::rtf", "The text is longer than the limit, so the rest of it was left out."),
                                QCoreApplication::translate("jp::office::rtf", "The document has more paragraphs than the limit, so the rest of it was left out."),
                                QCoreApplication::translate("jp::office::rtf", "Some text is nested more deeply than the limit, and was left out.")};
    const bool read = jp::office::rtf::readRtf(rtf, &doc, &error, &notes);
    QStringList told;
    for (const QString &n : notes.notes)
        if (limits.contains(n) && !told.contains(n)) told << n;
    if (read) Walker(doc, out).run();
    const bool none = out->rows.isEmpty();
    const bool tableCut = !out->fromTable && told.contains(tableLimit);
    if (none) *out = RichTable();
    out->limitNotes = told;
    out->refused = !read || none || tableCut;
    return !none;
}

}   // namespace jp::crunch
