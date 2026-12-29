#include "core/textboxops.h"

#include "core/editops.h"
#include "core/writedoc.h"
#include "core/writeprops.h"
#include "flow/flowdocument.h"
#include "office/bodyoptions.h"
#include "text/textprops.h"
#include "wml/wml.h"

#include <QCoreApplication>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>

#include <algorithm>
#include <cmath>

namespace jp::write {

using namespace office::wml;

std::pair<QPointF, QPointF> textBoxDragEnds(const QPointF &from, const QPointF &to, bool keepProportions)
{
    const QSizeF usual = textBoxDesigns().first().size;
    return jp::textBoxDragEnds(from, to, keepProportions, usual);
}

PictureResult insertTextBoxAt(WriteDoc &doc, QTextCursor &c, const QPointF &from, const QPointF &to, bool keepProportions)
{
    if (!std::isfinite(from.x()) || !std::isfinite(from.y()) || !std::isfinite(to.x()) || !std::isfinite(to.y())) return PictureResult::Refused;
    const auto [a, b] = textBoxDragEnds(from, to, keepProportions);
    const WriteDoc::StepGroup step(doc);
    const int at = c.hasSelection() ? c.selectionStart() : c.position();
    TextBoxDesign design = textBoxDesigns().first();
    design.wrap = PictureWrap::InFrontOfText;
    design.size = QSizeF(std::abs(b.x() - a.x()), std::abs(b.y() - a.y()));
    // (In a header or a footer the box is in line with the words, as large as the drag, where the caret is: it has no place on the page to be set at.)
    const bool inSide = c.document() != doc.story();
    if (inSide) design.wrap = PictureWrap::Inline;
    const PictureResult result = insertTextBox(doc, c, design);
    if (result != PictureResult::Ok || inSide) return result;
    if (!setPictureBox(doc, at, design.size.width(), design.size.height(), a)) {
        // (The box was put in and could not be set at its place: it is taken out again, so nothing is left behind.)
        QTextCursor remove(doc.story());
        remove.setPosition(at);
        remove.setPosition(at + 1, QTextCursor::KeepAnchor);
        remove.removeSelectedText();
        doc.pictureNotice = QCoreApplication::translate("jp::write::Pictures", "A text box can't be put here.");
        return PictureResult::Refused;
    }
    return PictureResult::Ok;
}

namespace {

// The drawing (or older-format picture) the character after `position` holds. A shape that a newer program wrote with a fallback for older ones is the choice that names the shape format
// (the fallback goes when it is changed, as it does for every other change of a drawn object).
bool drawnAtomAt(const QTextDocument *story, int position, Inline *atom)
{
    if (!story || position < 0 || position + 1 > story->characterCount() - 1) return false;
    const QTextCharFormat cf = charFormatAt(story, position);
    if (!cf.hasProperty(prop::Atom) || cf.hasProperty(prop::TrackedDeleted)) return false;
    const QByteArray bytes = storedBytes(cf, prop::Atom);
    if (!bytes.contains("drawing") && !bytes.contains("pict")) return false;
    const Inline a = unpackAtom(bytes);
    if (a.kind != Inline::RunAtom) return false;
    if (a.tag == QLatin1String("AlternateContent")) {
        const qsizetype fallback = a.raw.indexOf("Fallback");
        const qsizetype from = a.raw.indexOf("<w:drawing");
        const qsizetype to = a.raw.lastIndexOf("</w:drawing>", fallback >= 0 ? fallback : -1);
        if (from < 0 || to < from) return false;
        if (fallback >= 0 && fallback < from) return false;
        Inline drawing = a;
        drawing.tag = QStringLiteral("drawing");
        drawing.raw = a.raw.mid(from, to + 12 - from);
        *atom = drawing;
        return true;
    }
    if (a.tag != QLatin1String("drawing") && a.tag != QLatin1String("pict")) return false;
    *atom = a;
    return true;
}

// Where the end of the start tag that begins at `from` is (past quoted values), or -1.
qsizetype endOfTag(const QByteArray &x, qsizetype from)
{
    char quote = 0;
    for (qsizetype i = from; i < x.size(); ++i) {
        const char ch = x[i];
        if (quote) quote = ch == quote ? 0 : quote;
        else if (ch == '"' || ch == '\'') quote = ch;
        else if (ch == '>') return i;
    }
    return -1;
}

// The start tag of the shape's own body (wps:bodyPr), not one of a shape inside its words: [begin, end] of the tag, or -1 for none.
struct Tag {
    qsizetype begin = -1, end = -1;
};

Tag ownBodyTag(const QByteArray &x)
{
    qsizetype at = 0;
    for (int steps = 0; steps < 100000; ++steps) {
        const qsizetype body = x.indexOf("<wps:bodyPr", at), words = x.indexOf("<w:txbxContent", at);
        if (body < 0) return {};
        if (words < 0 || body < words) {
            const char next = body + 11 < x.size() ? x[body + 11] : 0;
            if (next == ' ' || next == '/' || next == '>') return {body, endOfTag(x, body)};
            at = body + 11;
            continue;
        }
        // (Past the words: the content may hold drawings of its own.)
        int depth = 0;
        qsizetype i = words;
        while (i < x.size()) {
            const qsizetype open = x.indexOf("<w:txbxContent", i), close = x.indexOf("</w:txbxContent>", i);
            if (close < 0) return {};
            if (open >= 0 && open < close) {
                ++depth;
                i = open + 14;
            } else {
                --depth;
                i = close + 16;
                if (depth == 0) break;
            }
        }
        at = i;
    }
    return {};
}

const char *vertWord(TextDirection d) { return jp::textDirectionVert(d); }

// An attribute of the start tag [tagBegin, tagEnd], either quoted way: where its value is, or valueBegin -1 for none.
struct Attr {
    qsizetype valueBegin = -1, valueEnd = -1;
    char quote = 0;
};

Attr findAttr(const QByteArray &x, qsizetype tagBegin, qsizetype tagEnd, const QByteArray &name)
{
    auto space = [](char ch) { return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n'; };
    qsizetype i = tagBegin + 1;
    while (i < tagEnd && !space(x[i]) && x[i] != '/' && x[i] != '>') ++i;
    while (i < tagEnd) {
        while (i < tagEnd && space(x[i])) ++i;
        const qsizetype nameBegin = i;
        while (i < tagEnd && !space(x[i]) && x[i] != '=' && x[i] != '/' && x[i] != '>') ++i;
        if (i == nameBegin) {
            ++i;
            continue;
        }
        const QByteArray found = x.mid(nameBegin, i - nameBegin);
        while (i < tagEnd && space(x[i])) ++i;
        if (i >= tagEnd || x[i] != '=') continue;
        ++i;
        while (i < tagEnd && space(x[i])) ++i;
        if (i >= tagEnd || (x[i] != '"' && x[i] != '\'')) continue;
        const char quote = x[i];
        const qsizetype end = x.indexOf(quote, i + 1);
        if (end < 0 || end > tagEnd) return {};
        if (found == name) return {i + 1, end, quote};
        i = end + 1;
    }
    return {};
}

TextDirection directionOfDrawing(const QByteArray &raw)
{
    const Tag t = ownBodyTag(raw);
    if (t.begin < 0 || t.end < 0) return TextDirection::Horizontal;
    const Attr a = findAttr(raw, t.begin, t.end, "vert");
    const QByteArray v = a.valueBegin >= 0 ? raw.mid(a.valueBegin, a.valueEnd - a.valueBegin) : QByteArray();
    return jp::textDirectionFromVert(QString::fromLatin1(v)).value_or(TextDirection::Horizontal);
}

// A box of the older format: its words' style says how they flow (layout-flow, and mso-layout-flow-alt for the turn the other way).
struct Flow {
    qsizetype begin = -1, end = -1;   // the value of the style attribute of v:textbox (or, with none, where one goes)
    bool has = false;
};

Flow flowStyle(const QByteArray &raw)
{
    const qsizetype tag = raw.indexOf("<v:textbox");
    if (tag < 0) return {};
    const qsizetype close = endOfTag(raw, tag);
    if (close < 0) return {};
    const Attr a = findAttr(raw, tag, close, "style");
    if (a.valueBegin < 0) return {tag + 10, tag + 10, false};
    return {a.valueBegin, a.valueEnd, true};
}

TextDirection directionOfPict(const QByteArray &raw)
{
    const Flow f = flowStyle(raw);
    if (f.begin < 0 || f.end < f.begin) return TextDirection::Horizontal;
    const QByteArray style = raw.mid(f.begin, f.end - f.begin);
    if (!style.contains("layout-flow:vertical")) return TextDirection::Horizontal;
    return style.contains("mso-layout-flow-alt:bottom-to-top") ? TextDirection::Rotate270 : TextDirection::Rotate90;
}

QByteArray pictWithDirection(const QByteArray &raw, TextDirection d)
{
    const Flow f = flowStyle(raw);
    if (f.begin < 0) return raw;
    QStringList keep;
    if (f.has)
        for (const QString &part : QString::fromUtf8(raw.mid(f.begin, f.end - f.begin)).split(QLatin1Char(';'), Qt::SkipEmptyParts))
            if (!part.trimmed().startsWith(QLatin1String("layout-flow")) && !part.trimmed().startsWith(QLatin1String("mso-layout-flow-alt"))) keep << part.trimmed();
    if (d != TextDirection::Horizontal) keep << QStringLiteral("layout-flow:vertical");
    if (d == TextDirection::Rotate270) keep << QStringLiteral("mso-layout-flow-alt:bottom-to-top");
    const QByteArray style = keep.join(QLatin1Char(';')).toUtf8();
    if (f.has) return raw.left(f.begin) + style + raw.mid(f.end);
    if (style.isEmpty()) return raw;
    return raw.left(f.begin) + " style=\"" + style + "\"" + raw.mid(f.begin);
}

QByteArray drawingWithDirection(const QByteArray &raw, TextDirection d)
{
    const Tag t = ownBodyTag(raw);
    const QByteArray value = vertWord(d);
    if (t.begin < 0) {
        const qsizetype wsp = raw.lastIndexOf("</wps:wsp>");
        if (wsp < 0) return raw;
        return raw.left(wsp) + "<wps:bodyPr vert=\"" + value + "\"/>" + raw.mid(wsp);
    }
    if (t.end < 0) return raw;
    const Attr a = findAttr(raw, t.begin, t.end, "vert");
    if (a.valueBegin >= 0) return raw.left(a.valueBegin) + value + raw.mid(a.valueEnd);
    return raw.left(t.begin + 11) + " vert=\"" + value + "\"" + raw.mid(t.begin + 11);
}

// The element of the shape's own body, from its start tag to its end tag: [begin, end) of its bytes, or -1.
struct Span {
    qsizetype begin = -1, end = -1;
};

Span ownBodyElement(const QByteArray &x)
{
    const Tag t = ownBodyTag(x);
    if (t.begin < 0 || t.end < 0) return {};
    if (x[t.end - 1] == '/') return {t.begin, t.end + 1};
    const qsizetype close = x.indexOf("</wps:bodyPr>", t.end);
    return close < 0 ? Span() : Span{t.begin, close + 13};
}

// Whether the drawing is a shape of the drawing format's own that holds words of its own kind.
bool takesBodyOptions(const Inline &atom)
{
    if (atom.tag == QLatin1String("pict") || atom.raw.contains("<wpg:wgp") || atom.raw.contains("<c:chart") || atom.raw.contains("<pic:pic") || !atom.raw.contains("<wps:wsp") || atom.raw.contains("<a:prstTxWarp")) return false;
    return !atom.raw.contains("<wps:cNvCnPr") && !atom.raw.contains("prst=\"line\"") && !atom.raw.contains("Connector");
}

} // namespace

bool textBoxTakesOptions(const WriteDoc &doc, int position)
{
    Inline atom;
    return drawnAtomAt(doc.story(), position, &atom) && takesBodyOptions(atom);
}

office::TextBodyOptions textBoxOptions(const WriteDoc &doc, int position)
{
    Inline atom;
    if (!drawnAtomAt(doc.story(), position, &atom) || !takesBodyOptions(atom)) return {};
    const Span s = ownBodyElement(atom.raw);
    return s.begin < 0 ? office::TextBodyOptions() : office::readTextBodyOptionsFromXml(atom.raw.mid(s.begin, s.end - s.begin));
}

bool setTextBoxOptions(WriteDoc &doc, int position, const office::TextBodyOptions &options)
{
    QTextDocument *story = doc.story();
    Inline atom;
    if (!drawnAtomAt(story, position, &atom) || isLocked(story->findBlock(position)) || !takesBodyOptions(atom)) return false;
    const WriteDoc::StepGroup step(doc);   // (the size that follows the words is one step with the choice)
    const QByteArray before = atom.raw;
    Span s = ownBodyElement(atom.raw);
    if (s.begin < 0) {
        // (a shape with no body yet: an empty one is put in at the end of the shape, where the schema has it)
        if (ownBodyTag(atom.raw).begin >= 0) return false;
        const qsizetype wsp = atom.raw.lastIndexOf("</wps:wsp>");
        if (wsp < 0) return false;
        atom.raw = atom.raw.left(wsp) + "<wps:bodyPr/>" + atom.raw.mid(wsp);
        s = ownBodyElement(atom.raw);
        if (s.begin < 0) return false;
    }
    const QByteArray changed = office::applyTextBodyOptionsToXml(atom.raw.mid(s.begin, s.end - s.begin), options);
    if (changed.isEmpty()) return false;
    atom.raw = atom.raw.left(s.begin) + changed + atom.raw.mid(s.end);
    if (atom.raw == before) return false;
    QTextCharFormat cf = charFormatAt(story, position);
    cf.clearProperty(flow::fp::AnchorId);
    cf.clearProperty(tp::InlineObject);
    setStored(cf, prop::Atom, packAtom(atom));
    if (!doc.makeDrawnFormat(atom, &cf)) return false;
    QTextCursor edit(story);
    edit.setPosition(position);
    edit.setPosition(position + 1, QTextCursor::KeepAnchor);
    const QTextCharFormat was = charFormatAt(story, position);
    edit.setCharFormat(cf);
    doc.retireDrawnForm(was);
    doc.keepObjectsForTheHistory();
    fitTextBoxToWords(doc, position);
    return true;
}

bool fitTextBoxToWords(WriteDoc &doc, int position, bool typing)
{
    QTextDocument *story = doc.story();
    Inline atom;
    if (doc.pictureStory() != story || !drawnAtomAt(story, position, &atom) || !takesBodyOptions(atom) || isLocked(story->findBlock(position))) return false;
    const Span s = ownBodyElement(atom.raw);
    if (s.begin < 0 || office::readTextBodyOptionsFromXml(atom.raw.mid(s.begin, s.end - s.begin)).fit != office::TextBodyOptions::Fit::Grow) return false;
    // The words are measured where the page sets them: by the shared function that JeffPub and JeffDeck size their shapes by.
    const double need = flow::boxWordsNeed(doc.flow(), charFormatAt(story, position).intProperty(flow::fp::AnchorId));
    if (!(need > 0)) return false;
    const PictureInfo info = pictureAt(doc, story, position);
    if (!info.valid || !info.editable) return false;
    // (Turned words run along the shape's height, so what they need is its width.)
    const bool turned = textBoxDirection(doc, position) != TextDirection::Horizontal;
    if (std::abs(need - (turned ? info.width : info.height)) <= 0.5) return false;
    // (Typed words: a shape grows away from where its words are anchored; one that is turned or flipped keeps its top, since the turn is about its center.)
    double raise = 0;
    if (typing && !turned && info.rotation == 0 && !info.flipV && info.floating) {
        const QString anchor = textBoxLook(doc, position).anchor;
        const int where = anchor == QLatin1String("b") ? 2 : anchor == QLatin1String("ctr") ? 1 : 0;
        raise = -(office::topAfterFit(0, info.height, need, where, -1e9));
        // (Never above the top of the page, whatever the place is measured from: where the shape is on its page says how far it can rise; where that is not known, it does not rise.)
        if (raise > 0) {
            const std::optional<double> onPage = pictureTopOnPage(doc, position);
            raise = onPage ? std::min(raise, std::max(*onPage, 0.0)) : 0;
        }
    }
    return setPictureBox(doc, position, turned ? need : info.width, turned ? info.height : need, std::nullopt, false, raise);
}

TextDirection textBoxDirection(const WriteDoc &doc, int position, const QTextDocument *in)
{
    Inline atom;
    if (!drawnAtomAt(in ? in : doc.story(), position, &atom)) return TextDirection::Horizontal;
    return atom.tag == QLatin1String("pict") ? directionOfPict(atom.raw) : directionOfDrawing(atom.raw);
}

bool setTextBoxDirection(WriteDoc &doc, int position, TextDirection direction)
{
    QTextDocument *story = doc.story();
    Inline atom;
    if (!drawnAtomAt(story, position, &atom) || isLocked(story->findBlock(position))) return false;
    // (A group is not one box; a chart or a picture takes no words.)
    if (atom.raw.contains("<wpg:wgp") || atom.raw.contains("<c:chart") || atom.raw.contains("<pic:pic")) return false;
    const bool pict = atom.tag == QLatin1String("pict");
    if ((pict ? directionOfPict(atom.raw) : directionOfDrawing(atom.raw)) == direction) return false;
    if (!pict && !atom.raw.contains("<wps:wsp")) return false;
    const WriteDoc::StepGroup step(doc);
    const QByteArray before = atom.raw;
    atom.raw = pict ? pictWithDirection(atom.raw, direction) : drawingWithDirection(atom.raw, direction);
    if (atom.raw == before) return false;   // (nothing in it takes a direction: no step)
    QTextCharFormat cf = charFormatAt(story, position);
    cf.clearProperty(flow::fp::AnchorId);
    cf.clearProperty(tp::InlineObject);
    setStored(cf, prop::Atom, packAtom(atom));
    if (!doc.makeDrawnFormat(atom, &cf)) return false;
    QTextCursor edit(story);
    edit.setPosition(position);
    edit.setPosition(position + 1, QTextCursor::KeepAnchor);
    const QTextCharFormat was = charFormatAt(story, position);
    edit.setCharFormat(cf);
    doc.retireDrawnForm(was);
    doc.keepObjectsForTheHistory();
    fitTextBoxToWords(doc, position);
    return true;
}

} // namespace jp::write
