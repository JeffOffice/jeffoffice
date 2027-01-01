// Writing the story back: blocks become paragraphs, formatted text becomes runs whose properties are what differs from their styles', and
// the pieces kept as XML go back where they were.

#include "core/writedoc.h"
#include "core/boxlinks.h"
#include "rtf/rtfwrite.h"
#include "odt/odt.h"
#include "office/macroparts.h"
#include "office/privacy.h"
#include "wml/wmlhtml.h"

#include "core/dropcapops.h"
#include "text/dropcaplength.h"
#include "core/editops.h"
#include "core/fontops.h"
#include "core/fontfiles.h"
#include "core/fonts.h"
#include "core/permranges.h"
#include "core/reviewops.h"
#include "core/tablemodel.h"
#include "core/tableops.h"
#include "core/wordformat.h"
#include "core/writeprops.h"
#include "text/textprops.h"

#include <QCoreApplication>
#include <QFile>
#include <QSet>
#include <limits>
#include <QTextBlock>
#include <cctype>
#include <cmath>
#include <algorithm>
#include <QTextCursor>
#include <QTextDocument>

using namespace jp::office;
using namespace jp::office::wml;

namespace jp::write {

namespace {

// The text engine's formats hold one kind of capitals and one kind of strike-through: a run in capitals has no small capitals in its format, and one struck twice is not
// struck once. What a run in capitals says of small capitals, or a double strike of the single, is then what its style says (the capitals and the double strike win
// where both are on), not an "off" that the file never said. And a run with no typeface of its own, in a file that names none, is set in the body font of the theme:
// that is no typeface said, not a theme font said.
void settleKinds(RunProps *run, const RunProps &base)
{
    if (run->caps.value_or(false)) run->smallCaps = base.smallCaps;
    if (run->dstrike.value_or(false)) run->strike = base.strike;
    const Fonts none;
    const Fonts &b = base.fonts ? *base.fonts : none;
    if (run->fonts && run->fonts->ascii.isEmpty() && run->fonts->hAnsi.isEmpty() && run->fonts->asciiTheme == QLatin1String("minorHAnsi") && run->fonts->hAnsiTheme == QLatin1String("minorHAnsi") &&
        b.ascii.isEmpty() && b.hAnsi.isEmpty() && b.asciiTheme.isEmpty() && b.hAnsiTheme.isEmpty()) {
        run->fonts->asciiTheme.clear();
        run->fonts->hAnsiTheme.clear();
    }
}

} // namespace

RunProps WriteDoc::runPropsWritten(const QTextCharFormat &format, const QString &styleId, const TableLayer *layer) const
{
    RunProps run = runPropsOf(format);
    const RunProps base = m_wml.styles.run(styleId, shownCharacterStyle(m_wml.styles, styleId, run.style), layer);
    settleKinds(&run, base);
    RunProps diff = run.differences(base);
    diff.style = run.style;
    return diff;
}

// A drop cap the paragraph has (the text engine's, set by Insert > Drop Cap): its first letters become a paragraph of their own, a frame set as a drop cap, in front of the rest, which is how
// the file holds one. `size` is the paragraph's text size in points. Nothing is made, and the paragraph kept whole, where it does not begin with text.
static bool takeDropCap(Paragraph *p, const ParaProps &direct, int lines, int chars, const QString &font, double size, Paragraph *cap)
{
    if (p->content.isEmpty() || p->content.first().kind != Inline::Text || lines <= 0) return false;
    Inline &first = p->content.first();
    // `chars` counts letters the way the page's layout does (one count, in text/dropcaplength.h).
    const qsizetype n = jp::tp::dropCapLength(first.text, std::clamp(chars, 1, kMostDropCapChars));
    if (n <= 0) return false;
    Inline letters = first;
    letters.text = first.text.left(n);
    first.text.remove(0, n);
    if (first.text.isEmpty()) p->content.removeFirst();
    const int half = std::clamp(int(std::lround(lines * size * 1.745 * 2)), 2, 4000);
    letters.props.size = half;
    letters.props.position = -int(std::lround(half * 0.09));
    if (!font.isEmpty()) {
        Fonts f = letters.props.fonts.value_or(Fonts());
        f.ascii = f.hAnsi = font;
        letters.props.fonts = f;
    }
    cap->content.push_back(letters);
    cap->props.style = direct.style;
    cap->props.keepNext = true;
    cap->props.before = 0;
    cap->props.after = 0;
    cap->props.line = int(std::lround(lines * size * 1.52 * 20));
    cap->props.lineRule = QStringLiteral("exact");
    RawChild frame, baseline;
    frame.rank = paraChildRank("framePr");
    frame.xml = "<w:framePr w:dropCap=\"drop\" w:lines=\"" + QByteArray::number(lines) + "\" w:wrap=\"around\" w:vAnchor=\"text\" w:hAnchor=\"text\"/>";
    baseline.rank = paraChildRank("textAlignment");
    baseline.xml = "<w:textAlignment w:val=\"baseline\"/>";
    cap->props.extra << frame << baseline;
    return true;
}

void WriteDoc::exportBody(QVector<Block> *out)
{
    VectorSink sink(out);
    exportInto(sink);
}

void WriteDoc::exportInto(BlockSink &sink, QTextDocument *whose, QTextBlock first, QTextBlock last, bool asNote)
{
    QTextDocument *story = whose ? whose : this->story();
    const StyleSheet &sheet = m_wml.styles;
    const QString defaultStyle = defaultParagraphStyle();
    int sectionIndex = 0;
    QHash<QString, ParaProps> baselines;
    TableExporter tables(m_flow.get());
    // (A table is never the last thing in a body: a paragraph follows it, so what the last block was is known.)
    bool lastClosesTable = false;
    struct Tap : BlockSink {
        BlockSink &to;
        bool &lastClosesTable;
        Tap(BlockSink &t, bool &l) : to(t), lastClosesTable(l) {}
        void add(Block &&block) override {
            lastClosesTable = block.isRaw && block.role == Inline::Close && block.tag == QLatin1String("tbl");
            to.add(std::move(block));
        }
        void tableOpened(TablePart *p) override { to.tableOpened(p); }
        void tableClosed(TablePart *p) override { to.tableClosed(p); }
    } out(sink, lastClosesTable);

    const int lastAt = last.isValid() ? last.position() : std::numeric_limits<int>::max();
    for (QTextBlock b = first.isValid() ? first : story->begin(); b.isValid() && b.position() <= lastAt;) {
        const QTextBlockFormat bf = b.blockFormat();
        tables.moveTo(bf.intProperty(flow::fp::Cell), out);   // (the end of the tables the paragraph is not in, and the start of those it is)
        if (bf.hasProperty(prop::EndnoteBlock) && !asNote) {   // (the endnotes the pages show after the text: they are written from the notes, not with the text)
            b = b.next();
            continue;
        }
        if (bf.hasProperty(prop::RawBefore))
            for (const Block &r : unpackBlocks(storedBytes(bf, prop::RawBefore))) out.add(Block(r));
        if (bf.hasProperty(prop::RawBlock)) {
            for (const Block &r : unpackBlocks(storedBytes(bf, prop::RawBlock))) out.add(Block(r));
            if (bf.hasProperty(prop::RawAfter))
                for (const Block &r : unpackBlocks(storedBytes(bf, prop::RawAfter))) out.add(Block(r));
            b = b.next();
            continue;
        }

        // The paragraph, and the paragraphs that a page break cut from it.
        ParaProps full = paraPropsOf(bf);
        if (asNote && bf.hasProperty(prop::EndnoteStyle)) full.style = bf.stringProperty(prop::EndnoteStyle);   // (the pages' copy of an endnote carries it apart from the document's styles)
        const QString styleId = full.style.isEmpty() ? defaultStyle : full.style;
        const int numId = full.numId.value_or(0), level = full.ilvl.value_or(0);
        const bool numberedByItself = numId > 0 && bf.boolProperty(prop::NumDirect);
        const TableLayer *layer = tableLayerOf(bf.intProperty(flow::fp::Cell));   // (what the table's style gives the paragraphs of the cell)
        ParaProps direct = full.differences(baselineParagraph(styleId, numId, level, numberedByItself, &baselines, layer));
        if (numberedByItself && sheet.paragraph(styleId, layer).numId.value_or(0) == numId) {
            direct.numId = numId;   // (said again, as the file had it)
            direct.ilvl = level;
        }
        // (A file that flags a default style has it left out of its paragraphs. One that flags none has paragraphs that say Normal, which the program takes for the default:
        // they are saved saying it, since a reader that doesn't would give them another look.)
        direct.style = styleId == defaultStyle && (!sheet.defaultId(QStringLiteral("paragraph")).isEmpty() || !sheet.find(styleId) || bf.boolProperty(prop::NoStyleRef)) ? QString() : styleId;
        if (bf.hasProperty(prop::OddTabs)) {
            QVector<TabStop> tabs = direct.tabs.value_or(QVector<TabStop>());
            tabs += unpackTabs(storedBytes(bf, prop::OddTabs));
            std::stable_sort(tabs.begin(), tabs.end(), [](const TabStop &a, const TabStop &b) { return a.pos < b.pos; });
            direct.tabs = tabs;
        }
        if (numId == 0 && !sheet.paragraph(styleId, layer).numId.value_or(0)) {
            direct.numId.reset();
            direct.ilvl.reset();
        }
        Block blk;
        Paragraph &p = blk.para;
        if (bf.hasProperty(prop::ParaAttrs)) p.attrs = storedBytes(bf, prop::ParaAttrs);

        const QTextBlock lastPart = b;
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment f = it.fragment();
            const QTextCharFormat cf = f.charFormat();
            const QString text = f.text();
            RunProps run = runPropsOf(cf);
            const RunProps base = sheet.run(styleId, shownCharacterStyle(sheet, styleId, run.style), layer);
            settleKinds(&run, base);
            RunProps diff = run.differences(base);
            diff.style = run.style;
            if (cf.hasProperty(prop::Atom)) {
                Inline a = unpackAtom(storedBytes(cf, prop::Atom));
                a.props = diff;
                for (const QChar ch : text)
                    if (ch == QChar::ObjectReplacementCharacter) p.content.push_back(a);
                continue;
            }
            QString clean = text;
            clean.remove(QChar::ObjectReplacementCharacter);
            if (clean.isEmpty()) continue;
            if (!p.content.isEmpty() && p.content.last().kind == Inline::Text && p.content.last().props == diff) {
                p.content.last().text += clean;
            } else {
                Inline t;
                t.props = diff;
                t.text = clean;
                p.content.push_back(t);
            }
        }

        // The paragraph mark's own formatting: the last paragraph's.
        {
            RunProps mark = runPropsOf(markFormat(lastPart));
            RunProps base = sheet.run(styleId, shownCharacterStyle(sheet, styleId, mark.style), layer);
            // (A header's or a footer's paragraph with no style, in a file that has no Header or Footer style, has the document's default size as its mark: the pages gave it that, as
            // the built-in paragraph has none of its own, and it is not written back as a size the file never had.)
            for (const HeaderPart &hp : m_headerParts)
                if (hp.story.get() == story && !asNote && styleId == defaultStyle && !sheet.find(hp.footer ? QStringLiteral("Footer") : QStringLiteral("Header"))) {
                    base.size = sheet.defaultRun.size.value_or(20);
                    break;
                }
            settleKinds(&mark, base);
            RunProps diff = mark.differences(base);
            diff.style = mark.style;
            if (!runPropsXml(diff).isEmpty()) direct.markRun = diff;
        }
        // (A section whose endnotes the pages set at its end has its break on the last of them in the story: it is the paragraph before them that ends the section in the file.)
        const bool ofText = !asNote && story == this->story();   // (a note, a header, and a footer have no sections of their own)
        bool endsSection = ofText && lastPart.blockFormat().boolProperty(flow::fp::SectionBreakAfter);
        for (QTextBlock n = lastPart.next(); ofText && !endsSection && n.isValid() && n.blockFormat().hasProperty(prop::EndnoteBlock); n = n.next()) endsSection = n.blockFormat().boolProperty(flow::fp::SectionBreakAfter);
        if (endsSection && sectionIndex + 1 < int(m_sections.size()))
            direct.section = std::make_shared<SectionProps>(m_sections[sectionIndex++]);
        // (What a producer put in a paragraph of a note, a header, or a footer is written as it was read. A section's break that the pages moved onto the last of the endnotes at its end is
        // the text's, not the note's: it has SectionBreakAfter, and is written on the paragraph before the notes.)
        if (!ofText && lastPart.blockFormat().hasProperty(prop::SectionData) && !lastPart.blockFormat().boolProperty(flow::fp::SectionBreakAfter))
            direct.section = std::make_shared<SectionProps>(unpackSection(storedBytes(lastPart.blockFormat(), prop::SectionData)));
        p.props = direct;
        if (const int dropLines = bf.intProperty(tp::DropCapLines); dropLines > 0 && !asNote) {
            double size = sheet.run(styleId, QString(), layer).size.value_or(sheet.defaultRun.size.value_or(22)) / 2.0;
            if (!p.content.isEmpty() && p.content.first().props.size) size = *p.content.first().props.size / 2.0;
            Block capBlock;
            if (takeDropCap(&p, direct, dropLines, bf.intProperty(tp::DropCapChars), bf.stringProperty(tp::DropCapFont), size, &capBlock.para)) out.add(std::move(capBlock));
        }
        out.add(std::move(blk));
        const QTextBlockFormat lastFormat = lastPart.blockFormat();
        if (lastFormat.hasProperty(prop::RawAfter))
            for (const Block &r : unpackBlocks(storedBytes(lastFormat, prop::RawAfter))) out.add(Block(r));
        b = b.next();
    }
    tables.finish(out);
    if (lastClosesTable) out.add(Block());
}

// The pictures' parts the program added that nothing in the file names any more (a picture taken back by Undo, or deleted) are not written: the document keeps them for the steps of
// the history that can bring a picture back, and only the file leaves them out.
void WriteDoc::pruneUnusedMedia(office::wml::Document *out) const
{
    if (m_madeMedia.isEmpty() && m_madePartMedia.isEmpty() && m_madeLinks.isEmpty() && m_madePartLinks.isEmpty() && m_ownedParts.isEmpty()) return;
    QSet<QString> named;
    // (Every quoted value is a candidate, in either quote character, each closed by the same one: a relationship's Id is whatever the file chose, "rId7" or 'img1', and the attribute that
    // names it is the format's, not ours to list.)
    auto collect = [&named](const QByteArray &bytes) {
        for (qsizetype at = 0; at < bytes.size(); ++at) {
            const char quote = bytes[at];
            if (quote != '"' && quote != '\'') continue;
            qsizetype before = at;
            while (before > 0 && std::isspace(uchar(bytes[before - 1]))) --before;
            if (before == 0 || bytes[before - 1] != '=') continue;   // (only a value: an apostrophe in a text is not the start of one)
            const qsizetype end = bytes.indexOf(quote, at + 1);
            if (end < 0) break;
            if (end - at - 1 <= 64) named.insert(QString::fromLatin1(bytes.mid(at + 1, end - at - 1)));
            at = end;
        }
    };


    for (QTextBlock b = story()->begin(); b.isValid(); b = b.next()) {
        // (the endnotes' paragraphs are in this story, but their Ids are the endnotes part's own: an endnote's "rId5" names nothing of the main part's)
        if (endnoteIdOf(b)) continue;
        const QTextBlockFormat bf = b.blockFormat();
        for (const int key : {int(prop::RawBefore), int(prop::RawBlock), int(prop::RawAfter)})
            if (bf.hasProperty(key)) collect(storedBytes(bf, key));
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextCharFormat cf = it.fragment().charFormat();
            if (cf.hasProperty(prop::Atom)) collect(storedBytes(cf, prop::Atom));
        }
    }
    for (const office::wml::KeptPart &part : std::as_const(out->parts))
        // (A chart's Ids are those of its own relationships, a workbook's and a drawing's: they name nothing of the main part's.)
        // (A part with relationships of its own, a header's, a footer's, or the notes', names those and not the main part's: its Ids are its own, and a picture of the body must not be kept for a header's "rId5".)
        if (part.contentType.contains(QLatin1String("xml")) && !part.contentType.contains(QLatin1String("drawingml.chart+xml")) && out->partRelationships.value(part.name).isEmpty()) collect(part.data);
    // (An address a link was made to and then taken back, or never used, is no relationship of the file.)
    for (const QString &id : std::as_const(m_madeLinks)) {
        if (named.contains(id)) continue;
        for (qsizetype i = 0; i < out->mainRelationships.size(); ++i)
            if (out->mainRelationships[i].id == id && out->mainRelationships[i].external) {
                out->mainRelationships.removeAt(i);
                break;
            }
    }
    // (the same for the links of a header, a footer, or the footnotes: their Ids are their own, so each is looked for in its own story)
    for (const auto &[part, id] : std::as_const(m_madePartLinks)) {
        bool stillNamed = false;
        auto namesIt = [&](const QTextDocument *story, bool onlyEndnotes) {
            for (QTextBlock b = story->begin(); b.isValid() && !stillNamed; b = b.next()) {
                if (onlyEndnotes && !endnoteIdOf(b)) continue;
                for (QTextBlock::iterator it = b.begin(); !it.atEnd() && !stillNamed; ++it) {
                    const QTextCharFormat cf = it.fragment().charFormat();
                    if (cf.hasProperty(prop::Atom) && storedBytes(cf, prop::Atom).contains(id.toLatin1())) stillNamed = true;
                }
            }
        };
        for (const QTextDocument *side : sideStories())
            if (storyPartName(side).compare(part, Qt::CaseInsensitive) == 0) namesIt(side, false);
        if (part.compare(QStringLiteral("/word/endnotes.xml"), Qt::CaseInsensitive) == 0) namesIt(this->story(), true);
        if (stillNamed) continue;
        for (auto rel = out->partRelationships.begin(); rel != out->partRelationships.end(); ++rel) {
            if (rel.key().compare(part, Qt::CaseInsensitive) != 0) continue;
            for (qsizetype i = rel.value().size() - 1; i >= 0; --i)
                if (rel.value()[i].id == id && rel.value()[i].external) rel.value().removeAt(i);
        }
    }
    // (the pictures of a header, a footer, or the notes: the Ids are the part's own, so each is looked for in its own story, and its picture's part goes when no relationship of any part names it)
    for (const auto &[part, id] : std::as_const(m_madePartMedia)) {
        bool stillNamed = false;
        const QByteArray quoted = "\"" + id.toUtf8() + "\"";
        auto namesIt = [&](const QTextDocument *story, bool onlyEndnotes) {
            for (QTextBlock b = story->begin(); b.isValid() && !stillNamed; b = b.next()) {
                if (onlyEndnotes && !endnoteIdOf(b)) continue;
                for (QTextBlock::iterator it = b.begin(); !it.atEnd() && !stillNamed; ++it) {
                    const QTextCharFormat cf = it.fragment().charFormat();
                    if (cf.hasProperty(prop::Atom) && storedBytes(cf, prop::Atom).contains(quoted)) stillNamed = true;
                }
            }
        };
        for (const QTextDocument *side : sideStories())
            if (storyPartName(side).compare(part, Qt::CaseInsensitive) == 0) namesIt(side, false);
        if (part.compare(QStringLiteral("/word/endnotes.xml"), Qt::CaseInsensitive) == 0) namesIt(this->story(), true);
        if (stillNamed) continue;
        QString target;
        for (auto rel = out->partRelationships.begin(); rel != out->partRelationships.end(); ++rel) {
            if (rel.key().compare(part, Qt::CaseInsensitive) != 0) continue;
            for (qsizetype i = rel.value().size() - 1; i >= 0; --i)
                if (rel.value()[i].id == id && !rel.value()[i].external && rel.value()[i].type.endsWith(QLatin1String("/image"))) {
                    target = rel.value()[i].target;
                    rel.value().removeAt(i);
                }
        }
        if (target.isEmpty()) continue;
        auto targets = [&target](const QVector<office::Relationship> &rels) {
            for (const office::Relationship &r : rels)
                if (!r.external && r.target.compare(target, Qt::CaseInsensitive) == 0) return true;
            return false;
        };
        bool held = targets(out->mainRelationships) || targets(out->packageRelationships);
        for (auto r = out->partRelationships.cbegin(); !held && r != out->partRelationships.cend(); ++r) held = targets(r.value());
        if (held) continue;
        for (qsizetype i = 0; i < out->parts.size(); ++i)
            if (out->parts[i].name.compare(target, Qt::CaseInsensitive) == 0) {
                out->parts.removeAt(i);
                break;
            }
    }
    for (auto it = m_madeMedia.cbegin(); it != m_madeMedia.cend(); ++it) {
        if (named.contains(it.key())) continue;
        const QString target = it.value();
        for (qsizetype i = 0; i < out->mainRelationships.size(); ++i)
            if (out->mainRelationships[i].id == it.key()) {
                out->mainRelationships.removeAt(i);
                break;
            }
        auto targets = [&target](const QVector<office::Relationship> &rels) {
            for (const office::Relationship &r : rels)
                if (!r.external && r.target.compare(target, Qt::CaseInsensitive) == 0) return true;
            return false;
        };
        bool held = targets(out->mainRelationships) || targets(out->packageRelationships);
        for (auto r = out->partRelationships.cbegin(); !held && r != out->partRelationships.cend(); ++r) held = targets(r.value());
        if (held) continue;
        for (qsizetype i = 0; i < out->parts.size(); ++i)
            if (out->parts[i].name.compare(target, Qt::CaseInsensitive) == 0) {
                out->partRelationships.remove(out->parts[i].name);   // (a part made from another has the relationships of its own)
                out->parts.removeAt(i);
                break;
            }
    }
    // The workbooks of charts that were put in another part (or taken back) are left out when no part's relationships name them any more.
    for (const QString &owned : std::as_const(m_ownedParts)) {
        auto targets = [&owned](const QVector<office::Relationship> &rels) {
            for (const office::Relationship &r : rels)
                if (!r.external && r.target.compare(owned, Qt::CaseInsensitive) == 0) return true;
            return false;
        };
        bool held = targets(out->mainRelationships) || targets(out->packageRelationships);
        for (auto r = out->partRelationships.cbegin(); !held && r != out->partRelationships.cend(); ++r) held = targets(r.value());
        if (held) continue;
        for (qsizetype i = 0; i < out->parts.size(); ++i)
            if (out->parts[i].name.compare(owned, Qt::CaseInsensitive) == 0) {
                out->parts.removeAt(i);
                break;
            }
    }
}

namespace {

// Whether a table of the text has a style of its own (not the document's default table style): the formats that keep no table styles save such a table without it.
bool aTableHasItsOwnStyle(WriteDoc &doc)
{
    const QString plain = doc.styleSheet().defaultId(QStringLiteral("table"));
    for (QTextBlock b = doc.story()->begin(); b.isValid(); b = b.next()) {
        if (!b.blockFormat().hasProperty(flow::fp::Cell)) continue;
        const QString style = tablePropsAt(doc, QTextCursor(b)).style;
        if (!style.isEmpty() && style != plain) return true;
    }
    return false;
}

// Whether a table of the text has the text going round it (it is set at a place) by its paragraphs' frame settings, not by properties of its own: the .odt the program writes holds the place
// of a table's own properties (as a frame round it; the writer says itself what it could not), not this one, so such a table is saved in the text. The .rtf
// holds the place the table's own properties give it; `notInRtf` asks for the tables that have a place it does not write (placed by their paragraphs' frames, in a table, or with no place of their own).
bool aTableHasTextAroundIt(WriteDoc &doc, bool notInRtf = false, bool byFramesOnly = false)
{
    int lastKey = 0;
    for (QTextBlock b = doc.story()->begin(); b.isValid(); b = b.next()) {
        const int key = b.blockFormat().intProperty(flow::fp::Cell);
        if (!key || key == lastKey) continue;
        lastKey = key;
        const TableProps props = tablePropsAt(doc, QTextCursor(b));
        if (props.wrapAround && (!notInRtf || props.placeLeftOutOfRtf) && (!byFramesOnly || props.placedByFrames)) return true;
    }
    return false;
}

// Whether some text states the language it is checked in, or is marked "do not check spelling": the .rtf the program writes holds neither.
bool aRunHasALanguageOrNoProof(WriteDoc &doc)
{
    for (QTextBlock b = doc.story()->begin(); b.isValid(); b = b.next())
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextCharFormat f = it.fragment().charFormat();
            if (!f.stringProperty(tp::Language).isEmpty() || f.boolProperty(tp::NoProof)) return true;
        }
    return false;
}

// Whether the text has a part that people may edit when the document is protected: the formats that keep no such marks save the text without them.
bool aPartIsLeftOpen(WriteDoc &doc)
{
    const PermRanges ranges = permRangesOf(doc.story());
    return !ranges.open.isEmpty() || !ranges.held.isEmpty() || !ranges.marks.isEmpty();
}

// The old places of the tracked moves that hold a comment (the start or end of its range, or the mark that refers to it).
QVector<Revision> movesHoldingAComment(WriteDoc &doc)
{
    QVector<Revision> out;
    for (const Revision &r : revisionsIn(doc.story())) {
        if (r.kind != Revision::MovedFrom) continue;
        bool holds = false;
        for (QTextBlock b = doc.story()->findBlock(r.from); b.isValid() && b.position() <= r.to && !holds; b = b.next())
            for (QTextBlock::iterator it = b.begin(); !it.atEnd() && !holds; ++it) {
                const QTextCharFormat cf = it.fragment().charFormat();
                holds = cf.hasProperty(prop::Atom) && storedBytes(cf, prop::Atom).contains("comment");
            }
        if (holds) out.push_back(r);
    }
    return out;
}

} // namespace

QByteArray WriteDoc::toOdt(QString *error, QStringList *notes)
{
    // An .odt can't hold the old place of a move for a comment (Reject would take the comment out with the moved text): a move of text that holds comments is saved as already made, from a copy, so
    // that this document keeps its tracked move.
    if (!movesHoldingAComment(*this).isEmpty()) {
        std::unique_ptr<WriteDoc> applied = fromDocx(toDocx(error), error, nullptr, false);
        if (applied) {
            resolveRevisions(*applied, applied->story(), movesHoldingAComment(*applied), true);
            if (movesHoldingAComment(*applied).isEmpty()) {
                if (notes) *notes << QCoreApplication::translate("odt", "tracked moves of text that holds comments (saved as already moved)");
                return applied->toOdt(error, notes);
            }
        }
    }
    const QByteArray docx = toDocx(error);
    if (docx.isEmpty()) return QByteArray();
    const QByteArray odt = office::odt::fromDocxPackage(docx, error, notes);
    if (notes) {
        if (noteSettings(false).columns > 1) *notes << QCoreApplication::translate("odt", "footnote columns (the footnotes are saved in one column)");
        if (aTableHasItsOwnStyle(*this)) *notes << QCoreApplication::translate("odt", "table styles (the tables are saved without their style)");
        // (A table of its own place is written as a frame, or said by the writer when it can't be; the same words are not said twice.)
        const QString around = QCoreApplication::translate("odt", "text around tables (the tables are saved in the text, with no text around them)");
        if (aTableHasTextAroundIt(*this, false, true) && !notes->contains(around)) *notes << around;
        if (aPartIsLeftOpen(*this)) *notes << QCoreApplication::translate("odt", "the parts everyone may edit when the document is protected (the text is saved without them)");
    }
    return odt;
}

QByteArray WriteDoc::toHtml(bool singleFile, const QString &title, const QString &language)
{
    office::wml::Document out;
    if (!exportDocument(&out, false, false)) return QByteArray();
    office::wml::HtmlOptions options;
    options.singleFile = singleFile;
    options.title = title;
    options.language = language;
    return office::wml::documentToHtml(out, options);
}

void WriteDoc::pruneLookNumbering(office::wml::Document *out) const
{
    if (m_lookNums.isEmpty()) return;
    // The ids that something uses: a paragraph of the body, a style, or the text of any other part (headers, notes) that names it.
    QSet<int> used;
    for (const office::wml::Block &b : std::as_const(out->body))
        if (!b.isRaw && b.para.props.numId) used.insert(*b.para.props.numId);
    for (const office::wml::Style &s : std::as_const(out->styles.styles))
        if (s.pPr.numId) used.insert(*s.pPr.numId);
    static const QRegularExpression ref(QStringLiteral("numId\\s+[A-Za-z]*:?val=\"(\\d+)\""));
    auto scan = [&](const QByteArray &bytes) {
        if (!bytes.contains("numId")) return;
        QRegularExpressionMatchIterator it = ref.globalMatch(QString::fromUtf8(bytes));
        while (it.hasNext()) used.insert(it.next().captured(1).toInt());
    };
    for (const office::wml::Block &b : std::as_const(out->body)) {
        scan(b.raw);
        if (!b.isRaw)
            for (const office::wml::RawChild &c : std::as_const(b.para.props.extra))   // (the old list a paragraph's record of its changed properties keeps)
                scan(c.xml);
        if (!b.isRaw)
            for (const office::wml::Inline &in : b.para.content)   // (the words of a text box are inside its drawing)
                if (in.kind == office::wml::Inline::RunAtom && in.raw.contains("numId")) scan(in.raw);
    }
    for (const auto &part : std::as_const(out->parts)) scan(part.data);
    office::wml::Numbering &n = out->numbering;
    bool changed = false;
    for (int i = int(n.nums.size()) - 1; i >= 0; --i)
        if (m_lookNums.contains(n.nums[i].id) && !used.contains(n.nums[i].id)) {
            n.nums.removeAt(i);
            changed = true;
        }
    for (int i = int(n.abstracts.size()) - 1; i >= 0; --i) {
        const int id = n.abstracts[i].id;
        if (!m_lookAbstracts.contains(id)) continue;
        bool taken = false;
        for (const office::wml::Num &num : std::as_const(n.nums)) taken = taken || num.abstractId == id;
        if (!taken) {
            n.abstracts.removeAt(i);
            changed = true;
        }
    }
    if (changed) n.modified = true;
}

bool WriteDoc::exportDocument(office::wml::Document *result, bool template_, bool macros)
{
    if (m_flushHook) m_flushHook();
    syncSections();
    office::wml::Document out = m_wml;
    exportBody(&out.body);
    // A chain of linked text boxes whose first box was taken away is boxes of their own: no member is written with a number no box holds.
    {
        QVector<QByteArray *> drawings;
        for (office::wml::Block &b : out.body)
            if (!b.isRaw)
                for (office::wml::Inline &in : b.para.content)
                    if (in.kind == office::wml::Inline::RunAtom && in.tag == QLatin1String("drawing") && in.raw.contains("xbx")) drawings.push_back(&in.raw);
        repairBoxChains(drawings);
    }
    makeChangeIdsUnique(*this, &out.body);
    // The built-in table styles that tables made have are part of the file while a table has one (and a style they are based on): a table taken back by Undo takes its style with it.
    if (!m_addedTableStyles.isEmpty()) {
        QSet<QString> wanted;
        for (const office::wml::Block &b : std::as_const(out.body))
            if (b.isRaw && b.role == office::wml::Inline::Open && b.tag == QLatin1String("tbl") && b.table) wanted.insert(b.table->style);
        for (bool grew = true; grew;) {
            grew = false;
            for (const office::wml::Style &s : std::as_const(m_addedTableStyles))
                if (wanted.contains(s.id) && !s.basedOn.isEmpty() && !wanted.contains(s.basedOn)) {
                    wanted.insert(s.basedOn);
                    grew = true;
                }
        }
        for (const office::wml::Style &s : std::as_const(m_addedTableStyles))
            if (wanted.contains(s.id) && !out.styles.find(s.id)) out.styles.add(s);
    }
    out.lastSection = m_last;
    out.lastSectionStated = true;
    writeHeaderParts(&out);
    writeReviewSettings(&out);
    writeRulerGuides(&out);
    writeSourcesPart(&out);
    writeNoteSettings(&out);
    writeMailSettings(&out);
    writeCommentParts(&out);
    writeNoteParts(&out);
    writeEndnoteParts(&out);
    dropHeaderStyles(&out);
    pruneLookNumbering(&out);
    // Styles a document that had none got when one was applied: the part, and the link to it.
    if (out.stylesName.isEmpty() && !out.styles.styles.isEmpty()) {
        out.stylesName = QStringLiteral("/word/styles.xml");
        int id = 1;
        for (bool taken = true; taken;) {
            taken = false;
            for (const office::Relationship &r : std::as_const(out.mainRelationships)) taken = taken || r.id == QStringLiteral("rId%1").arg(id);
            if (taken) ++id;
        }
        out.mainRelationships.push_back(office::Relationship{QStringLiteral("rId%1").arg(id), QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles"), out.stylesName, false});
    }
    // Macros are kept only in a .docm or .dotm, as they were and never run; in any other file they are left out (the project, its signature, the
    // data it has, and the links to them).
    QSet<QString> gone;
    for (int i = int(out.parts.size()) - 1; !macros && i >= 0; --i) {
        const QString &type = out.parts[i].contentType;
        if (office::isMacroContentType(type)) {
            gone.insert(out.parts[i].name.toLower());
            out.partRelationships.remove(out.parts[i].name);
            out.parts.removeAt(i);
        }
    }
    auto dropMacroLinks = [&](QVector<office::Relationship> *rels) {
        rels->erase(std::remove_if(rels->begin(), rels->end(), [&](const office::Relationship &r) {
                        return office::isMacroRelationshipType(r.type) || (!r.external && gone.contains(r.target.toLower()));
                    }),
                    rels->end());
    };
    if (!macros) {
        dropMacroLinks(&out.mainRelationships);
        dropMacroLinks(&out.packageRelationships);
        for (auto it = out.partRelationships.begin(); it != out.partRelationships.end(); ++it) dropMacroLinks(&it.value());
    }
    pruneUnusedMedia(&out);
    out.mainContentType = office::macroMainType(office::MacroProgram::Document, template_ ? office::MacroKind::Template : office::MacroKind::Plain, macros);
    *result = std::move(out);
    return true;
}

// The faces the document's text uses, in the four styles each (what a font family has is for the source to say): the families named outright, and the theme's two fonts
// when text follows them.
static QVector<office::wml::FontToEmbed> facesUsedBy(WriteDoc &doc)
{
    QVector<office::wml::FontToEmbed> out;
    QSet<QString> seen;
    auto add = [&](const QString &name) {
        const QString family = interchangeFontName(name.trimmed());   // (never the open font that stands for a standard one)
        if (family.isEmpty() || seen.contains(family.toLower())) return;
        seen.insert(family.toLower());
        for (int style = 0; style < 4; ++style) out.push_back({family, bool(style & 1), bool(style & 2)});
    };
    const QVector<FontUse> used = fontsUsed(doc);
    const office::Theme *theme = doc.theme();
    for (const FontUse &u : used) {
        if (!u.theme) add(u.key);
        else if (theme) add(u.key == QLatin1String("+Heading") ? theme->majorLatin : theme->minorLatin);
    }
    return out;
}

static QByteArray bundledFontFileBytes(const QString &family, bool bold, bool italic)
{
    const BundledFontFile file = bundledFontFile(family, bold, italic);
    if (file.path.isEmpty()) return QByteArray();
    QFile f(file.path);
    QByteArray font = f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    if (italic) {
        // Letters that slant under flags that say upright are embedded with the flags right.
        if (const QByteArray fixed = fontWithItalicFlags(font); !fixed.isEmpty()) font = fixed;
    }
    return font;
}

QByteArray WriteDoc::toDocx(QString *error, bool template_, bool macros, DocxFonts *fonts)
{
    office::wml::Document out;
    if (!exportDocument(&out, template_, macros)) return QByteArray();
    if (fonts && fonts->embed) {
        const office::wml::FontsEmbedded done = office::wml::embedFontsInDocx(&out, facesUsedBy(*this), fonts->source ? fonts->source : office::wml::FontFileSource(bundledFontFileBytes));
        fonts->notes = done.notes;
    }
    return writeDocx(out, error);
}

bool WriteDoc::docxSnapshot(office::wml::Document *out, bool macros)
{
    if (!exportDocument(out, false, macros)) return false;
    for (office::wml::Block &b : out->body)
        if (b.para.props.section) b.para.props.section = std::make_shared<office::wml::SectionProps>(*b.para.props.section);
    return true;
}

QByteArray WriteDoc::toRtf(QString *error, QStringList *notes, bool namesOut, QStringList *namesProblems)
{
    office::wml::Document out;
    if (!exportDocument(&out, false, false)) return QByteArray();
    if (namesOut) {
        // (The names on comments and changes are taken out the way a .docx's are, before the file is written: the words stay.)
        const QByteArray clean = office::removePersonalFromPackage(writeDocx(out, error), nullptr, namesProblems);
        office::wml::Document again;
        if (clean.isEmpty() || !office::wml::readDocx(clean, &again)) return QByteArray();
        out = std::move(again);
    }
    const QByteArray rtf = office::rtf::writeRtf(out, notes, error);
    if (notes && !rtf.isEmpty()) {
        if (aTableHasItsOwnStyle(*this)) *notes << QCoreApplication::translate("rtf", "table styles (the tables are saved without their style)");
        if (aTableHasTextAroundIt(*this, true)) *notes << QCoreApplication::translate("rtf", "text around tables (the tables are saved in the text, with no text around them)");
        if (!listStyleEntries().isEmpty()) *notes << QCoreApplication::translate("rtf", "list styles (the lists are saved without their style)");
        // (The file has no place for what limits editing, so it opens with no protection, and a password does not stay.)
        if (m_protection && m_protection->enforced) *notes << QCoreApplication::translate("rtf", "document protection (restricted editing and its password)");
        if (aPartIsLeftOpen(*this)) *notes << QCoreApplication::translate("rtf", "the parts everyone may edit when the document is protected (the text is saved without them)");
        if (aRunHasALanguageOrNoProof(*this)) *notes << QCoreApplication::translate("rtf", "the language text is checked in, and the \"do not check spelling\" marks (the text is saved without them)");
    }
    return rtf;
}

} // namespace jp::write
