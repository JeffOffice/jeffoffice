// Format of the picture or shape that is picked: fill, outline, rotation, crop, and the text in a shape. The element the drawing holds for the object is copied, changed, and put back as
// the object (the old one taken away and the new one made in its place, with its name, alternative text, place, and order among the objects), as one step of Undo. What a file's object holds
// that these commands do not touch stays in the copy as it was.
#include <algorithm>
#include <memory>
#include <QXmlStreamWriter>
#include <QTextDocument>
#include <QTextCursor>
#include <QTextBlock>
#include <QTimer>
#include <QApplication>
#include "office/drawingml_write.h"
#include "render/svgscan.h"
#include "office/drawingml.h"
#include "office/drawingml_color.h"
#include "app/shapetextedit.h"
#include "core/document.h"
#include "app/bodyoptionsdialog.h"
#include "office/bodyoptions.h"
#include "app/spelling.h"
#include "app/settings.h"
#include "app/clipboardpicture.h"
#include "app/crunchwindow.h"
#include "core/cellstyles.h"

#include "app/compresspictures.h"
#include "app/picturetools.h"
#include "app/shapestyletools.h"
#include "core/presets.h"
#include "core/picturestyles.h"
#include "core/picturecrop.h"
#include "core/svg.h"
#include "app/objectpicker.h"
#include "office/drawingml_geometry.h"
#include "app/icons.h"
#include "app/plaintext.h"
#include "app/ribbonbuilder.h"
#include "core/objectclip.h"
#include "core/sheetobjects.h"

#include <QAction>
#include <QComboBox>
#include <QBuffer>
#include <QDialog>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QImageReader>
#include <QStandardPaths>
#include <QDialogButtonBox>
#include <QDomDocument>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QMenu>
#include <QPlainTextEdit>
#include <QSpinBox>
#include <QTextStream>
#include <QUndoStack>
#include <QVBoxLayout>

#include <atomic>
#include <cmath>
#include <utility>
#include <vector>

namespace jp {

using namespace jp::office::sheet;

namespace {

const QString kA = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/main");
const QString kXdr = QStringLiteral("http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing");
const QString kR = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships");

QDomElement childNamed(const QDomElement &e, const QString &local)
{
    for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement())
        if (c.localName() == local) return c;
    return QDomElement();
}

bool isOneOf(const QDomElement &e, std::initializer_list<const char *> names)
{
    for (const char *n : names)
        if (e.localName() == QLatin1String(n)) return true;
    return false;
}

QDomElement newA(QDomDocument &doc, const char *name) { return doc.createElementNS(kA, QStringLiteral("a:") + QLatin1String(name)); }

// Puts `e` in `parent` after the last child named in `after` (first of all if there is none).
void insertAfterLast(QDomElement &parent, const QDomElement &e, std::initializer_list<const char *> after)
{
    QDomNode last;
    for (QDomElement c = parent.firstChildElement(); !c.isNull(); c = c.nextSiblingElement())
        if (isOneOf(c, after)) last = c;
    if (last.isNull()) parent.insertBefore(e, parent.firstChild());
    else parent.insertAfter(e, last);
}

// The same color (as `colorElement` says it) as the text of the element alone.
QByteArray colorElementText(const QString &hex)
{
    if (!hex.contains(QLatin1Char('/'))) return "<a:srgbClr val=\"" + hex.toUpper().toLatin1() + "\"/>";
    const QStringList parts = hex.split(QLatin1Char('/'));
    const int mod = parts.value(1).toInt(), off = parts.value(2).toInt();
    QByteArray text = "<a:schemeClr val=\"" + parts.value(0).toLatin1() + "\">";
    if (mod != 100) text += "<a:lumMod val=\"" + QByteArray::number(mod * 1000) + "\"/>";
    if (off > 0) text += "<a:lumOff val=\"" + QByteArray::number(off * 1000) + "\"/>";
    return text + "</a:schemeClr>";
}

QDomElement spPrOf(const QDomElement &object) { return childNamed(object, QStringLiteral("spPr")); }

// A color as a drawing says it: six hex digits, or (written "name/mod/off") a color of the theme by its name, made lighter or darker as lumMod and lumOff, in percent (section 20.1.2.3 of the first part of the standard).
QDomElement colorElement(QDomDocument &doc, const QString &hex)
{
    QDomElement fill = newA(doc, "solidFill");
    if (hex.contains(QLatin1Char('/'))) {
        const QStringList parts = hex.split(QLatin1Char('/'));
        QDomElement c = newA(doc, "schemeClr");
        c.setAttribute(QStringLiteral("val"), parts.value(0));
        const int mod = parts.value(1).toInt(), off = parts.value(2).toInt();
        if (mod != 100) {
            QDomElement m = newA(doc, "lumMod");
            m.setAttribute(QStringLiteral("val"), mod * 1000);
            c.appendChild(m);
        }
        if (off > 0) {
            QDomElement o = newA(doc, "lumOff");
            o.setAttribute(QStringLiteral("val"), off * 1000);
            c.appendChild(o);
        }
        fill.appendChild(c);
        return fill;
    }
    QDomElement c = newA(doc, "srgbClr");
    c.setAttribute(QStringLiteral("val"), hex.toUpper());
    fill.appendChild(c);
    return fill;
}

void removeFills(QDomElement &parent, bool all)
{
    QList<QDomElement> go;
    for (QDomElement c = parent.firstChildElement(); !c.isNull(); c = c.nextSiblingElement())
        if (isOneOf(c, {"noFill", "solidFill", "gradFill", "pattFill"}) || (all && isOneOf(c, {"blipFill", "grpFill"}))) go << c;
    for (QDomElement &c : go) parent.removeChild(c);
}

// The fill of the shape: a color (6 hex digits), or none (empty `hex`).
bool setFill(QDomElement &object, const QString &hex)
{
    QDomElement spPr = spPrOf(object);
    if (spPr.isNull() || object.localName() != QLatin1String("sp")) return false;
    removeFills(spPr, true);
    QDomDocument doc = spPr.ownerDocument();
    insertAfterLast(spPr, hex.isEmpty() ? newA(doc, "noFill") : colorElement(doc, hex), {"xfrm", "custGeom", "prstGeom"});
    return true;
}

QDomElement lineOf(QDomElement &spPr)
{
    QDomElement ln = childNamed(spPr, QStringLiteral("ln"));
    if (ln.isNull()) {
        QDomDocument doc = spPr.ownerDocument();
        ln = newA(doc, "ln");
        insertAfterLast(spPr, ln, {"xfrm", "custGeom", "prstGeom", "noFill", "solidFill", "gradFill", "blipFill", "pattFill", "grpFill"});
    }
    return ln;
}

// The outline: its color (6 hex digits; empty with `none` for no line), its weight in points (0: as it is), and its dash ("" as it is, "solid", "dash", "sysDot").
bool setLine(QDomElement &object, const QString &hex, bool none, double weightPoints, const QString &dash)
{
    QDomElement spPr = spPrOf(object);
    if (spPr.isNull()) return false;
    QDomDocument doc = spPr.ownerDocument();
    QDomElement ln = lineOf(spPr);
    if (none || !hex.isEmpty()) {
        removeFills(ln, false);
        ln.insertBefore(none ? newA(doc, "noFill") : colorElement(doc, hex), ln.firstChild());
    }
    if (weightPoints > 0) ln.setAttribute(QStringLiteral("w"), qint64(std::llround(weightPoints * 12700)));
    if (!dash.isEmpty()) {
        QDomElement old = childNamed(ln, QStringLiteral("prstDash"));
        if (!old.isNull()) ln.removeChild(old);
        QDomElement d = newA(doc, "prstDash");
        d.setAttribute(QStringLiteral("val"), dash);
        insertAfterLast(ln, d, {"noFill", "solidFill", "gradFill", "pattFill"});
    }
    return true;
}

bool rotate(QDomElement &object, int quarterTurns, bool flipH, bool flipV)
{
    QDomElement spPr = spPrOf(object);
    if (spPr.isNull()) return false;
    QDomElement xfrm = childNamed(spPr, QStringLiteral("xfrm"));
    if (xfrm.isNull()) {
        QDomDocument doc = spPr.ownerDocument();
        xfrm = newA(doc, "xfrm");
        spPr.insertBefore(xfrm, spPr.firstChild());
    }
    if (quarterTurns) {
        qint64 rot = xfrm.attribute(QStringLiteral("rot"), QStringLiteral("0")).toLongLong() + qint64(quarterTurns) * 5400000;
        rot = ((rot % 21600000) + 21600000) % 21600000;
        if (rot) xfrm.setAttribute(QStringLiteral("rot"), rot);
        else xfrm.removeAttribute(QStringLiteral("rot"));
    }
    auto toggle = [&](const char *name) {
        const QString key = QLatin1String(name);
        if (xfrm.attribute(key) == QLatin1String("1") || xfrm.attribute(key) == QLatin1String("true")) xfrm.removeAttribute(key);
        else xfrm.setAttribute(key, QStringLiteral("1"));
    };
    if (flipH) toggle("flipH");
    if (flipV) toggle("flipV");
    return true;
}

// The part of the picture that shows, as the share cut off each side in thousandths of a percent.
struct Crop {
    qint64 l = 0, t = 0, r = 0, b = 0;
};

Crop cropOf(const QDomElement &pic)
{
    Crop c;
    const QDomElement blip = childNamed(pic, QStringLiteral("blipFill"));
    const QDomElement src = blip.isNull() ? QDomElement() : childNamed(blip, QStringLiteral("srcRect"));
    if (!src.isNull()) {
        c.l = src.attribute(QStringLiteral("l"), QStringLiteral("0")).toLongLong();
        c.t = src.attribute(QStringLiteral("t"), QStringLiteral("0")).toLongLong();
        c.r = src.attribute(QStringLiteral("r"), QStringLiteral("0")).toLongLong();
        c.b = src.attribute(QStringLiteral("b"), QStringLiteral("0")).toLongLong();
    }
    c.l = std::clamp<qint64>(c.l, 0, 90000);
    c.r = std::clamp<qint64>(c.r, 0, 90000 - c.l);
    c.t = std::clamp<qint64>(c.t, 0, 90000);
    c.b = std::clamp<qint64>(c.b, 0, 90000 - c.t);
    return c;
}

bool setCrop(QDomElement &pic, const Crop &c)
{
    QDomElement blip = childNamed(pic, QStringLiteral("blipFill"));
    if (blip.isNull() || pic.localName() != QLatin1String("pic")) return false;
    QDomElement old = childNamed(blip, QStringLiteral("srcRect"));
    if (!old.isNull()) blip.removeChild(old);
    if (c.l || c.t || c.r || c.b) {
        QDomDocument doc = pic.ownerDocument();
        QDomElement src = newA(doc, "srcRect");
        if (c.l) src.setAttribute(QStringLiteral("l"), c.l);
        if (c.t) src.setAttribute(QStringLiteral("t"), c.t);
        if (c.r) src.setAttribute(QStringLiteral("r"), c.r);
        if (c.b) src.setAttribute(QStringLiteral("b"), c.b);
        insertAfterLast(blip, src, {"blip"});
    }
    return true;
}

Crop cropOfShares(const CropShares &c)
{
    Crop out;
    out.l = std::clamp<qint64>(std::llround(c.left * 100000.0), 0, 90000);
    out.r = std::clamp<qint64>(std::llround(c.right * 100000.0), 0, 90000 - out.l);
    out.t = std::clamp<qint64>(std::llround(c.top * 100000.0), 0, 90000);
    out.b = std::clamp<qint64>(std::llround(c.bottom * 100000.0), 0, 90000 - out.t);
    return out;
}

// The words of a paragraph (a line break inside it is a new line).
QString paragraphText(const QDomElement &p)
{
    QString line;
    for (QDomElement r = p.firstChildElement(); !r.isNull(); r = r.nextSiblingElement()) {
        if (r.localName() == QLatin1String("br")) line += QLatin1Char('\n');
        else if (r.localName() == QLatin1String("r") || r.localName() == QLatin1String("fld")) line += childNamed(r, QStringLiteral("t")).text();
    }
    return line;
}

QString textOf(const QDomElement &sp)
{
    const QDomElement body = childNamed(sp, QStringLiteral("txBody"));
    QStringList paragraphs;
    for (QDomElement p = body.firstChildElement(); !p.isNull(); p = p.nextSiblingElement())
        if (p.localName() == QLatin1String("p")) paragraphs << paragraphText(p);
    return paragraphs.join(QLatin1Char('\n'));
}

QDomElement firstNamed(const QDomElement &e, const QString &local, int depth = 0)
{
    if (e.localName() == local) return e;
    if (depth > 8) return QDomElement();
    for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) {
        const QDomElement f = firstNamed(c, local, depth + 1);
        if (!f.isNull()) return f;
    }
    return QDomElement();
}

// How the box of Edit Text shows a shape's words: the words, and the look of the first of them.
CrunchWindow::ShapeTextChoices choicesOf(const QDomElement &sp)
{
    CrunchWindow::ShapeTextChoices c;
    c.text = textOf(sp);
    const QDomElement body = childNamed(sp, QStringLiteral("txBody"));
    const QDomElement bodyPr = body.isNull() ? QDomElement() : childNamed(body, QStringLiteral("bodyPr"));
    if (!bodyPr.isNull()) {
        const QString anchor = bodyPr.attribute(QStringLiteral("anchor"));
        c.vertical = anchor == QLatin1String("ctr") ? 1 : anchor == QLatin1String("b") ? 2 : 0;
        c.wrap = bodyPr.attribute(QStringLiteral("wrap")) != QLatin1String("none");
    }
    const QDomElement p = body.isNull() ? QDomElement() : childNamed(body, QStringLiteral("p"));
    if (p.isNull()) return c;
    const QDomElement pPr = childNamed(p, QStringLiteral("pPr"));
    const QString algn = pPr.isNull() ? QString() : pPr.attribute(QStringLiteral("algn"));
    c.horizontal = algn == QLatin1String("ctr") ? 1 : algn == QLatin1String("r") ? 2 : 0;
    QDomElement rPr = firstNamed(p, QStringLiteral("rPr"));
    if (rPr.isNull()) rPr = firstNamed(p, QStringLiteral("endParaRPr"));
    if (rPr.isNull()) return c;
    const int sz = rPr.attribute(QStringLiteral("sz")).toInt();
    if (sz >= 100) c.sizePoints = sz / 100;
    c.bold = rPr.attribute(QStringLiteral("b")) == QLatin1String("1");
    const QDomElement clr = firstNamed(rPr, QStringLiteral("srgbClr"));
    if (!clr.isNull()) c.colorHex = clr.attribute(QStringLiteral("val"));
    return c;
}

// A line of a shape's words and the look of each of its letters: `looks` are the run settings (a:rPr), and `look` has the one of each letter.
struct LookedLine {
    QString text;
    QList<QDomElement> looks;
    QList<int> look;
    // A field (a slide number, a date) that lies in the line whole: where its words begin, how many letters they have, and the field.
    struct Field {
        qsizetype at = 0, length = 0;
        QDomElement element;
    };
    QList<Field> fields;
    QDomElement end;         // the settings at the end of its paragraph (a:endParaRPr), those an empty line has
};

// The lines of a paragraph (a line break inside it begins another).
QList<LookedLine> linesOf(const QDomElement &p)
{
    QList<LookedLine> out{LookedLine()};
    const QDomElement end = childNamed(p, QStringLiteral("endParaRPr"));
    for (QDomElement r = p.firstChildElement(); !r.isNull(); r = r.nextSiblingElement()) {
        if (r.localName() == QLatin1String("br")) {
            out << LookedLine();
        } else if (r.localName() == QLatin1String("r") || r.localName() == QLatin1String("fld")) {
            QDomElement look = childNamed(r, QStringLiteral("rPr"));
            if (look.isNull()) {
                QDomDocument doc = r.ownerDocument();
                look = newA(doc, "rPr");   // (words with no settings of their own go on having none)
            }
            // (a new line inside a run's own words is a line too)
            const QStringList parts = childNamed(r, QStringLiteral("t")).text().split(QLatin1Char('\n'));
            for (qsizetype i = 0; i < parts.size(); ++i) {
                if (i > 0) out << LookedLine();
                LookedLine &line = out.last();
                line.looks << look;
                if (parts.size() == 1 && r.localName() == QLatin1String("fld")) line.fields << LookedLine::Field{line.text.size(), parts[i].size(), r};
                line.text += parts[i];
                line.look.resize(line.text.size(), int(line.looks.size()) - 1);
            }
        }
    }
    for (LookedLine &line : out) line.end = end;
    return out;
}

// A line cut in words and what is between them.
QStringList wordsOf(const QString &line)
{
    QStringList out;
    for (const QChar c : line) {
        if (!out.isEmpty() && !c.isSpace() && !out.last().back().isSpace()) out.last() += c;
        else out << QString(c);
    }
    return out;
}

// What the comparisons of one edit may still cost, over all its lines: pairs of words held against each other, and letters read. An edit of a file made to be slow stops being compared word by
// word, and then letter by letter, and is finished all the same.
struct CompareBudget {
    qint64 pairs = CrunchWindow::kShapeTextWordPairs, letters = CrunchWindow::kShapeTextLetters;
};
std::atomic<qint64> g_pairsCompared{0};

// Where each letter of a line comes from, for the line that `was` was changed to: `look` is an index into was.looks (-1: none), and `source` is the letter of `was` that it is (-1: a new one).
struct LetterOrigins {
    QList<int> look;
    QList<qsizetype> source;
    void add(int l, qsizetype s) { look << l; source << s; }
};

// The words that the two lines share, in order, keep their own letters' looks. Where words were changed, the letters shared at the beginning and at the end keep theirs, letters put in the place of
// others take the look of the first they replace, and letters only added that of the letter before.
LetterOrigins originsOf(const LookedLine &was, const QString &now, CompareBudget *budget)
{
    LetterOrigins out;
    if (was.look.isEmpty()) {
        for (qsizetype i = 0; i < now.size(); ++i) out.add(-1, -1);
        return out;
    }
    const qint64 letters = qint64(was.text.size()) + now.size();
    if (letters > budget->letters) {
        for (qsizetype i = 0; i < now.size(); ++i) out.add(was.look.first(), -1);
        return out;
    }
    budget->letters -= letters;
    if (now == was.text) {
        for (qsizetype i = 0; i < now.size(); ++i) out.add(was.look[i], i);
        return out;
    }
    const QStringList a = wordsOf(was.text), b = wordsOf(now);
    qsizetype first = 0, n = a.size(), m = b.size();
    // (the words shared at each end need no table)
    while (first < std::min(n, m) && a[first] == b[first]) ++first;
    while (n > first && m > first && a[n - 1] == b[m - 1]) {
        --n;
        --m;
    }
    QList<std::pair<qsizetype, qsizetype>> same;
    for (qsizetype i = 0; i < first; ++i) same << std::pair(i, i);
    // (the longest list of words in both, by the usual table; past the budget what lies between the shared ends is one change)
    const qsizetype rows = n - first, columns = m - first;
    if (rows > 0 && columns > 0 && qint64(rows) * columns <= budget->pairs) {
        budget->pairs -= qint64(rows) * columns;
        g_pairsCompared.fetch_add(qint64(rows) * columns, std::memory_order_relaxed);
        std::vector<int> best(size_t((rows + 1) * (columns + 1)), 0);
        const auto at = [&](qsizetype i, qsizetype j) -> int & { return best[size_t((i - first) * (columns + 1) + (j - first))]; };
        for (qsizetype i = n - 1; i >= first; --i)
            for (qsizetype j = m - 1; j >= first; --j) at(i, j) = a[i] == b[j] ? at(i + 1, j + 1) + 1 : std::max(at(i + 1, j), at(i, j + 1));
        for (qsizetype i = first, j = first; i < n && j < m;) {
            if (a[i] == b[j]) same << std::pair(i++, j++);
            else if (at(i + 1, j) >= at(i, j + 1)) ++i;
            else ++j;
        }
    }
    for (qsizetype i = n, j = m; i < a.size(); ++i, ++j) same << std::pair(i, j);
    same << std::pair(a.size(), b.size());
    qsizetype i = 0, j = 0, from = 0, to = 0;   // (the words done, and the letters)
    for (const auto &[si, sj] : std::as_const(same)) {
        qsizetype oldEnd = from, newEnd = to;
        for (; i < si; ++i) oldEnd += a[i].size();
        for (; j < sj; ++j) newEnd += b[j].size();
        qsizetype head = 0, tail = 0;
        const qsizetype shorter = std::min(oldEnd - from, newEnd - to);
        while (head < shorter && was.text[from + head] == now[to + head]) ++head;
        while (tail < shorter - head && was.text[oldEnd - 1 - tail] == now[newEnd - 1 - tail]) ++tail;
        // (the two halves of a letter past the first plane stay together)
        if (head > 0 && now[to + head - 1].isHighSurrogate()) --head;
        if (tail > 0 && now[newEnd - tail].isLowSurrogate()) --tail;
        for (qsizetype k = from; k < from + head; ++k) out.add(was.look[k], k);
        const bool replaces = oldEnd - from > head + tail;
        const qsizetype like = replaces ? from + head : std::max<qsizetype>(0, from + head - 1);
        for (qsizetype k = head; k < newEnd - to - tail; ++k) out.add(was.look[std::min(like, was.look.size() - 1)], -1);
        for (qsizetype k = oldEnd - tail; k < oldEnd; ++k) out.add(was.look[k], k);
        from = oldEnd;
        to = newEnd;
        if (si < a.size()) {
            for (qsizetype k = from; k < from + a[si].size(); ++k) out.add(was.look[k], k);
            from += a[si].size();
            to += b[sj].size();
            i = si + 1;
            j = sj + 1;
        }
    }
    return out;
}

bool setText(QDomElement &sp, const CrunchWindow::ShapeTextChoices &c)
{
    if (sp.localName() != QLatin1String("sp")) return false;
    const CrunchWindow::ShapeTextChoices shown = choicesOf(sp);
    sp.removeAttribute(QStringLiteral("textlink"));   // (words typed in a shape take it off its cell, as the original does)
    QDomDocument doc = sp.ownerDocument();
    QDomElement body = childNamed(sp, QStringLiteral("txBody"));
    if (body.isNull()) {
        body = doc.createElementNS(kXdr, QStringLiteral("xdr:txBody"));
        sp.appendChild(body);
    }
    QDomElement props = childNamed(body, QStringLiteral("bodyPr"));
    if (props.isNull()) {
        props = newA(doc, "bodyPr");
        body.insertBefore(props, body.firstChild());
    }
    props.setAttribute(QStringLiteral("anchor"), c.vertical == 0 ? QStringLiteral("t") : c.vertical == 1 ? QStringLiteral("ctr") : QStringLiteral("b"));
    props.setAttribute(QStringLiteral("wrap"), c.wrap ? QStringLiteral("square") : QStringLiteral("none"));
    QList<QDomElement> go;
    for (QDomElement e = body.firstChildElement(); !e.isNull(); e = e.nextSiblingElement())
        if (e.localName() == QLatin1String("p")) go << e;
    // The settings each paragraph has (line spacing, room before and after, indents, tabs, bullets) stay with it: the words are what the person changed. The old and the new lines are matched by
    // what they say, not by their number: the lines the two share at the top and at the bottom keep their own settings, lines between them take each other's in order, and a line that is new
    // takes those of the line above it (the line below, when it is the first). The alignment is set only when the person chose another than the first paragraph has (the box shows it as left,
    // center, or right).
    // The looks of the words (weight, color, size, typeface) stay with the words in the same way, and the size, the weight, and the color are set only when the person chose others than the box showed.
    QList<QDomElement> settings;   // (a settings element for each line the old words had; a line break inside a paragraph is a line with its paragraph's)
    QStringList oldLines;
    QList<LookedLine> looked;
    QList<qsizetype> paragraphOf, firstLineOf;   // (the paragraph of each old line, and the first line of each paragraph)
    for (const QDomElement &e : std::as_const(go)) {
        const QDomElement old = childNamed(e, QStringLiteral("pPr"));
        firstLineOf << oldLines.size();
        for (const LookedLine &line : linesOf(e)) {
            oldLines << line.text;
            looked << line;
            paragraphOf << firstLineOf.size() - 1;
            settings << (old.isNull() ? QDomElement() : old.cloneNode(true).toElement());
        }
    }
    const QStringList newLines = c.text.split(QLatin1Char('\n'));
    const qsizetype oldN = oldLines.size(), newN = newLines.size();
    qsizetype top = 0, bottom = 0;
    while (top < std::min(oldN, newN) && oldLines[top] == newLines[top]) ++top;
    while (bottom < std::min(oldN, newN) - top && oldLines[oldN - 1 - bottom] == newLines[newN - 1 - bottom]) ++bottom;
    QList<qsizetype> from(newN, -1);   // (the old line each new line takes its settings from)
    for (qsizetype i = 0; i < top; ++i) from[i] = i;
    for (qsizetype i = 0; i < bottom; ++i) from[newN - 1 - i] = oldN - 1 - i;
    for (qsizetype i = 0; i < std::min(oldN - top - bottom, newN - top - bottom); ++i) from[top + i] = top + i;
    for (qsizetype i = 0; i < newN; ++i)
        if (from[i] < 0) {
            qsizetype j = i + 1;
            while (i == 0 && j < newN && from[j] < 0) ++j;
            from[i] = i > 0 ? from[i - 1] : j < newN ? from[j] : oldN > 0 ? 0 : -1;
        }
    const QString algn = c.horizontal == 0 ? QStringLiteral("l") : c.horizontal == 1 ? QStringLiteral("ctr") : QStringLiteral("r");
    const bool alignChosen = go.isEmpty() || c.horizontal != shown.horizontal;
    const bool sizeChosen = c.sizePoints != shown.sizePoints, boldChosen = c.bold != shown.bold, colorChosen = c.colorHex != shown.colorHex;
    // What was chosen for the size, the weight, and the color, put in the settings of a run or of the end of a paragraph.
    auto applyChosen = [&](QDomElement r) {
        if (sizeChosen) r.setAttribute(QStringLiteral("sz"), qint64(std::clamp(c.sizePoints, 1, 400)) * 100);
        if (boldChosen) r.setAttribute(QStringLiteral("b"), c.bold ? QStringLiteral("1") : QStringLiteral("0"));
        if (colorChosen) {
            removeFills(r, true);
            if (!c.colorHex.isEmpty()) insertAfterLast(r, colorElement(doc, c.colorHex), {"ln"});
        }
    };
    const bool lookChosen = sizeChosen || boldChosen || colorChosen;
    // The same for a run, a field, or a line break: one with no settings gets them only when something was chosen.
    auto applyToRun = [&](QDomElement run) {
        if (!lookChosen) return;
        QDomElement r = childNamed(run, QStringLiteral("rPr"));
        if (r.isNull()) {
            r = newA(doc, "rPr");
            run.insertBefore(r, run.firstChild());
        }
        applyChosen(r);
    };
    for (QDomElement &e : go) body.removeChild(e);
    if (childNamed(body, QStringLiteral("lstStyle")).isNull()) body.insertAfter(newA(doc, "lstStyle"), props);
    CompareBudget budget;
    QList<bool> taken(go.size(), false);
    // The old paragraph that the lines from `at` on are, every word of it (-1: none; each is given once).
    auto unchangedAt = [&](qsizetype at) -> qsizetype {
        if (from[at] < 0) return -1;
        const qsizetype which = paragraphOf[from[at]], start = firstLineOf[which], end = which + 1 < firstLineOf.size() ? firstLineOf[which + 1] : oldN;
        if (taken[which] || start != from[at] || at + (end - start) > newN) return -1;
        for (qsizetype i = 0; i < end - start; ++i)
            if (from[at + i] != start + i || newLines[at + i] != oldLines[start + i]) return -1;
        return which;
    };
    for (qsizetype lineNumber = 0; lineNumber < newN;) {
        // (a paragraph whose words are what they were stays as the file has it: its fields, its line breaks, and runs with no settings of their own)
        if (const qsizetype which = unchangedAt(lineNumber); which >= 0) {
            taken[which] = true;
            QDomElement p = go[which];
            if (alignChosen) {
                QDomElement pPr = childNamed(p, QStringLiteral("pPr"));
                if (pPr.isNull()) {
                    pPr = newA(doc, "pPr");
                    p.insertBefore(pPr, p.firstChild());
                }
                pPr.setAttribute(QStringLiteral("algn"), algn);
            }
            for (QDomElement r = p.firstChildElement(); !r.isNull(); r = r.nextSiblingElement())
                if (r.localName() == QLatin1String("r") || r.localName() == QLatin1String("fld") || r.localName() == QLatin1String("br")) applyToRun(r);
            if (QDomElement end = childNamed(p, QStringLiteral("endParaRPr")); !end.isNull()) {
                applyChosen(end);
            } else if (lookChosen && paragraphText(p).isEmpty()) {
                end = newA(doc, "endParaRPr");
                applyChosen(end);
                p.appendChild(end);
            }
            body.appendChild(p);
            lineNumber += (which + 1 < firstLineOf.size() ? firstLineOf[which + 1] : oldN) - firstLineOf[which];
            continue;
        }
        const QString &line = newLines[lineNumber];
        QDomElement p = newA(doc, "p");
        const qsizetype source = from[lineNumber++];
        const QDomElement kept = source < 0 ? QDomElement() : settings[source];
        QDomElement pPr = kept.isNull() ? newA(doc, "pPr") : kept.cloneNode(true).toElement();
        if (alignChosen || kept.isNull()) pPr.setAttribute(QStringLiteral("algn"), algn);
        p.appendChild(pPr);
        // The settings of a run or of the end of the paragraph: those the words had with what was chosen, or all of the box's where they had none to keep.
        auto runProps = [&](const char *name, const QDomElement &had) {
            QDomElement r = newA(doc, name);
            if (had.isNull()) {
                r.setAttribute(QStringLiteral("lang"), QStringLiteral("en-US"));
                r.setAttribute(QStringLiteral("sz"), qint64(std::clamp(c.sizePoints, 1, 400)) * 100);
                if (c.bold) r.setAttribute(QStringLiteral("b"), QStringLiteral("1"));
                if (!c.colorHex.isEmpty()) r.appendChild(colorElement(doc, c.colorHex));
                return r;
            }
            const QDomNamedNodeMap attributes = had.attributes();
            for (int i = 0; i < attributes.count(); ++i) r.setAttributeNode(attributes.item(i).cloneNode(true).toAttr());
            for (QDomElement e = had.firstChildElement(); !e.isNull(); e = e.nextSiblingElement()) r.appendChild(e.cloneNode(true));
            applyChosen(r);
            return r;
        };
        const LookedLine was = source < 0 ? LookedLine() : looked[source];
        const LetterOrigins origins = originsOf(was, line, &budget);
        // The field that the letters from `at` on are the whole of, each in its place (each field is given once, also when its line was cut in two).
        QList<LookedLine::Field> none;
        QList<LookedLine::Field> &fields = source < 0 ? none : looked[source].fields;
        qsizetype nextField = 0;
        auto fieldAt = [&](qsizetype at) -> LookedLine::Field * {
            const qsizetype letter = origins.source[at];
            if (letter < 0) return nullptr;
            while (nextField < fields.size() && (fields[nextField].at < letter || fields[nextField].length == 0 || fields[nextField].element.isNull())) ++nextField;
            if (nextField >= fields.size() || fields[nextField].at != letter) return nullptr;
            LookedLine::Field &f = fields[nextField];
            for (qsizetype k = 0; k < f.length; ++k)
                if (at + k >= line.size() || origins.source[at + k] != letter + k) return nullptr;
            return &f;
        };
        auto giveField = [&](LookedLine::Field &f) {
            QDomElement field = f.element.cloneNode(true).toElement();
            applyToRun(field);
            p.appendChild(field);
            f.element = QDomElement();
        };
        // (a field that shows no words yet has its place before the letter that followed it, or at the end)
        qsizetype nextEmpty = 0;
        auto emptyBefore = [&](qsizetype letter) {
            while (nextEmpty < fields.size() && (fields[nextEmpty].length > 0 || fields[nextEmpty].element.isNull())) ++nextEmpty;
            return nextEmpty < fields.size() && letter >= fields[nextEmpty].at;
        };
        for (qsizetype start = 0, stop = 0; start < line.size(); start = stop) {
            while (emptyBefore(origins.source[start])) giveField(fields[nextEmpty]);
            if (LookedLine::Field *f = fieldAt(start)) {
                stop = start + f->length;
                giveField(*f);
                continue;
            }
            ++stop;
            while (stop < line.size() && origins.look[stop] == origins.look[start] && !fieldAt(stop) && !emptyBefore(origins.source[stop])) ++stop;
            QDomElement run = newA(doc, "r");
            // (words in a line that had none look as the end of its paragraph does; words that had no settings go on having none)
            const QDomElement look = runProps("rPr", origins.look[start] < 0 ? was.end : was.looks[origins.look[start]]);
            if (look.hasAttributes() || look.hasChildNodes()) run.appendChild(look);
            QDomElement t = newA(doc, "t");
            t.appendChild(doc.createTextNode(line.mid(start, stop - start)));
            run.appendChild(t);
            p.appendChild(run);
        }
        while (emptyBefore(was.text.size())) giveField(fields[nextEmpty]);
        if (line.isEmpty() || !was.end.isNull()) p.appendChild(runProps("endParaRPr", !was.end.isNull() || was.looks.isEmpty() ? was.end : was.looks.last()));
        body.appendChild(p);
    }
    return true;
}

QString hexOf(const QColor &c) { return c.name().mid(1).toUpper(); }

// Whether the words of a text body are only what the editor reads and writes back: paragraphs of runs, line breaks, and fields, as many as it reads. Anything else (an equation in an
// alternate-content element, say) would be lost when the paragraphs are written again, and so is not edited here.
bool wordsFitTheEditor(const QDomElement &body)
{
    int paragraphs = 0, runs = 0;
    for (QDomElement e = body.firstChildElement(); !e.isNull(); e = e.nextSiblingElement()) {
        const QString name = e.localName();
        if (name == QLatin1String("bodyPr") || name == QLatin1String("lstStyle")) continue;
        if (name != QLatin1String("p") || ++paragraphs > 10000) return false;
        for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) {
            const QString n = c.localName();
            if (n == QLatin1String("r") || n == QLatin1String("fld") || n == QLatin1String("br")) {
                if (++runs > 20000) return false;
                // (a run that links somewhere has a relationship that the copy of the shape does not carry)
                if (!firstNamed(c, QStringLiteral("hlinkClick")).isNull() || !firstNamed(c, QStringLiteral("hlinkMouseOver")).isNull()) return false;
            } else if (n != QLatin1String("pPr") && n != QLatin1String("endParaRPr")) {
                return false;
            }
        }
    }
    return true;
}

// The color the shape's style gives its words (the style's font reference), read as the workbook's theme gives it; invalid when it gives none.
QColor styleTextColor(const QDomElement &sp, const jp::office::Theme &theme)
{
    const QDomElement ref = firstNamed(childNamed(sp, QStringLiteral("style")), QStringLiteral("fontRef"));
    if (ref.isNull()) return QColor();
    const QDomElement clr = ref.firstChildElement();
    if (clr.isNull()) return QColor();
    const QString v = clr.attribute(QStringLiteral("val"));
    if (clr.localName() == QLatin1String("srgbClr")) return QColor(QLatin1Char('#') + v);
    static const QHash<QString, int> index = {{QStringLiteral("dk1"), 0}, {QStringLiteral("lt1"), 1}, {QStringLiteral("dk2"), 2}, {QStringLiteral("lt2"), 3}, {QStringLiteral("accent1"), 4}, {QStringLiteral("accent2"), 5},
                                              {QStringLiteral("accent3"), 6}, {QStringLiteral("accent4"), 7}, {QStringLiteral("accent5"), 8}, {QStringLiteral("accent6"), 9}, {QStringLiteral("hlink"), 10},
                                              {QStringLiteral("folHlink"), 11}, {QStringLiteral("tx1"), 0}, {QStringLiteral("bg1"), 1}, {QStringLiteral("tx2"), 2}, {QStringLiteral("bg2"), 3}};
    const auto it = index.constFind(v);
    return it == index.cend() ? QColor() : theme.colors[it.value()];
}

// The words of a shape's text body written back as its paragraphs (the body's properties and list styles stay): the shape's txBody is made if it has none.
bool setTextStory(QDomElement &sp, QTextDocument *story, const jp::office::Theme &theme)
{
    if (sp.localName() != QLatin1String("sp")) return false;
    sp.removeAttribute(QStringLiteral("textlink"));   // (words typed in a shape take it off its cell, as the original does)
    QDomDocument doc = sp.ownerDocument();
    QDomElement body = childNamed(sp, QStringLiteral("txBody"));
    if (body.isNull()) {
        body = doc.createElementNS(kXdr, QStringLiteral("xdr:txBody"));
        sp.appendChild(body);
    }
    QDomElement props = childNamed(body, QStringLiteral("bodyPr"));
    if (props.isNull()) {
        props = newA(doc, "bodyPr");
        body.insertBefore(props, body.firstChild());
    }
    if (childNamed(body, QStringLiteral("lstStyle")).isNull()) body.insertAfter(newA(doc, "lstStyle"), props);
    // (a size every run says: the sheet draws the words as it reads them, at the size they say)
    const double base = story->defaultFont().pointSizeF() > 0 ? story->defaultFont().pointSizeF() : 11;
    QVector<std::pair<int, int>> unsized;   // (collected first: a changed format can merge neighboring fragments)
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment fr = it.fragment();
            if (fr.charFormat().hasProperty(QTextFormat::FontPointSize)) continue;
            unsized.append({fr.position(), fr.position() + fr.length()});
        }
    for (const auto &r : std::as_const(unsized)) {
        QTextCursor c(story);
        c.setPosition(r.first);
        c.setPosition(r.second, QTextCursor::KeepAnchor);
        QTextCharFormat f;
        f.setFontPointSize(base);
        c.mergeCharFormat(f);
    }
    QByteArray xml;
    {
        QXmlStreamWriter w(&xml);
        jp::office::DrawingWriteContext ctx;
        ctx.theme = theme;   // (a color of the workbook's theme is written as that color of the theme, not as the color it is today)
        jp::office::writeParagraphs(w, story, ctx);
    }
    QDomDocument made;
    if (!made.setContent("<w xmlns:a=\"" + kA.toUtf8() + "\">" + xml + "</w>", QDomDocument::ParseOption::UseNamespaceProcessing)) return false;
    // The colors the words had as colors of the theme (the text engine holds the color they come to): each, by what it comes to, to be put back as the theme color it was.
    QHash<QString, QDomElement> themed;
    {
        QList<QDomElement> pending{body};
        for (int steps = 0; !pending.isEmpty() && steps < 100000; ++steps) {
            const QDomElement e = pending.takeLast();
            if (e.localName() == QLatin1String("schemeClr") && e.parentNode().toElement().localName() == QLatin1String("solidFill")) {
                const QColor c = jp::office::readColor(e.parentNode().toElement(), theme, jp::office::ColorMap());
                if (c.isValid() && !themed.contains(c.name().toUpper())) themed.insert(c.name().toUpper(), e.cloneNode(true).toElement());
            }
            for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) pending << c;
        }
    }
    QList<QDomElement> go;
    for (QDomElement e = body.firstChildElement(); !e.isNull(); e = e.nextSiblingElement())
        if (e.localName() == QLatin1String("p")) go << e;
    for (QDomElement &e : go) body.removeChild(e);
    bool any = false;
    for (QDomElement p = made.documentElement().firstChildElement(); !p.isNull(); p = p.nextSiblingElement()) {
        QDomElement imported = doc.importNode(p, true).toElement();
        QList<QDomElement> walk{imported};
        QList<QDomElement> plain;
        for (int steps = 0; !walk.isEmpty() && steps < 100000; ++steps) {
            const QDomElement e = walk.takeLast();
            if (e.localName() == QLatin1String("srgbClr") && e.parentNode().toElement().localName() == QLatin1String("solidFill") && e.childNodes().isEmpty()) plain << e;
            for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) walk << c;
        }
        for (const QDomElement &e : plain) {
            const auto it = themed.constFind((QLatin1Char('#') + e.attribute(QStringLiteral("val"))).toUpper());
            if (it != themed.cend()) e.parentNode().replaceChild(doc.importNode(it.value(), true), e);
        }
        body.appendChild(imported);
        any = true;
    }
    if (!any) body.appendChild(newA(doc, "p"));
    return true;
}

} // namespace

// Changes the element of the picked object with `edit` (which may also read what the object is, and says false when there is nothing to change), and puts the result in its place.
bool CrunchWindow::restyleObject(const QString &stepText, const std::function<bool(QDomElement &, grid::ObjectBox *)> &edit, bool pictureOnly, int forId, const std::function<void(crunch::ObjectClip &)> &withClip)
{
    const int id = forId >= 0 ? forId : pickedObject();
    if (id < 0 || !m_session || !m_objects || m_chartSheetShown) return false;
    const ObjectKind kind = m_objects->kindOf(m_sheet, id);
    if (kind != ObjectKind::Picture && kind != ObjectKind::Shape && kind != ObjectKind::Connector) {
        notice(stepText, tr("This can be done to a picture, a shape, or a text box. Pick one first."));
        return false;
    }
    if (pictureOnly && kind != ObjectKind::Picture) return false;
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active || !editingAllowed()) return false;
    QString why;
    if (!m_objects->canDelete(m_sheet, id, &why)) {
        notice(stepText, why);
        return false;
    }
    // (a locked object on a protected sheet is refused here, before a step is begun: a refused change leaves nothing in Undo and does not mark the workbook changed)
    if (m_objects->lockedOf(m_sheet, id) && !m_session->allows(m_sheet, crunch::EditSession::Allow::Objects, &why)) {
        notice(stepText, why);
        return false;
    }
    crunch::ObjectClip clip;
    if (!m_objects->copyElement(m_sheet, id, &clip, &why)) {
        notice(stepText, why);
        return false;
    }
    if (withClip) withClip(clip);
    const QByteArray wrapped = "<w xmlns:xdr=\"" + kXdr.toUtf8() + "\" xmlns:a=\"" + kA.toUtf8() + "\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"" + clip.namespaces
                               + ">" + clip.elementXml + "</w>";
    QDomDocument doc;
    if (!doc.setContent(wrapped, QDomDocument::ParseOption::UseNamespaceProcessing)) {
        notice(stepText, tr("This object can't be changed here."));
        return false;
    }
    QDomElement el = doc.documentElement().firstChildElement();
    if (el.isNull()) return false;
    grid::ObjectBox box = m_objects->layer()->boxNow(id);
    if (!edit(el, &box)) return false;
    QDomElement props = firstNamed(el, QStringLiteral("cNvPr"));
    if (!props.isNull()) {
        props.setAttribute(QStringLiteral("name"), m_objects->nameOf(m_sheet, id));
        const QString d = m_objects->descriptionOf(m_sheet, id);
        if (d.isEmpty()) props.removeAttribute(QStringLiteral("descr"));
        else props.setAttribute(QStringLiteral("descr"), d);
    }
    QString text;
    {
        QTextStream ts(&text);
        el.save(ts, -1);
    }
    clip.elementXml = text.toUtf8();
    clip.width = std::clamp(box.w, 4.0, 20000.0);
    clip.height = std::clamp(box.h, 1.0, 20000.0);
    const DrawingAnchor was = m_objects->anchorOf(m_sheet, id);
    DrawingAnchor anchor = was;
    m_objects->layer()->attach(&m_view->sheet().layout());
    if (!m_objects->layer()->anchorAtBox(box, was.kind, &anchor)) anchor = was;
    anchor.editAs = was.editAs;
    const crunch::ObjectState stateWas = m_objects->stateOf(m_sheet, id);
    const int order = stateWas.order;
    QUndoStack *u = undoStack();
    u->beginMacro(stepText);
    deleteObject(id);
    bool done = false;
    if (m_objects->isDeleted(m_sheet, id)) done = placeObjectClip(clip, stepText, &anchor, order, &stateWas);
    u->endMacro();
    if (!done && m_objects->isDeleted(m_sheet, id) && u->canUndo()) u->undo();
    return done;
}

bool CrunchWindow::setObjectFill(const QColor &color, bool none)
{
    const QString hex = none ? QString() : hexOf(color);
    return restyleObject(none ? tr("No Fill") : tr("Shape Fill"), [&](QDomElement &el, grid::ObjectBox *) { return setFill(el, hex); });
}

bool CrunchWindow::setObjectOutline(const QColor &color, bool none)
{
    const QString hex = none ? QString() : hexOf(color);
    return restyleObject(none ? tr("No Outline") : tr("Outline"), [&](QDomElement &el, grid::ObjectBox *) { return setLine(el, hex, none, 0, QString()); });
}

// A color picked, as a drawing keeps it: a color of the theme (with its tint) stays that color of the theme, so that it follows a theme the workbook is given later and is drawn as the swatch
// showed it; any other is the color it comes to.
QString CrunchWindow::objectColorText(const ColorRef &c) const
{
    if (c.kind() == ColorRef::Scheme && m_loaded && m_loaded->book && m_loaded->book->hasTheme() && crunch::themeIndexOfSlot(c.slot()) >= 0) {
        static const char *const names[] = {"tx1", "accent1", "accent2", "accent3", "accent4", "accent5", "hlink", "folHlink"};
        if (c.slot() >= Main && c.slot() < SlotCount && c.slot() <= Followed) {
            const int mod = c.lighten() > 0 ? 100 - c.lighten() : c.darken() > 0 ? 100 - c.darken() : 100;
            return QStringLiteral("%1/%2/%3").arg(QLatin1String(names[c.slot()])).arg(mod).arg(std::max(0, c.lighten()));
        }
    }
    return hexOf(c.resolve(workbookColors()));
}

bool CrunchWindow::setObjectFill(const ColorRef &c)
{
    const QString text = c.isNone() ? QString() : objectColorText(c);
    return restyleObject(c.isNone() ? tr("No Fill") : tr("Shape Fill"), [&](QDomElement &el, grid::ObjectBox *) { return setFill(el, text); });
}

bool CrunchWindow::setObjectOutline(const ColorRef &c)
{
    const QString text = c.isNone() ? QString() : objectColorText(c);
    return restyleObject(c.isNone() ? tr("No Outline") : tr("Outline"), [&](QDomElement &el, grid::ObjectBox *) { return setLine(el, text, c.isNone(), 0, QString()); });
}

bool CrunchWindow::setObjectOutlineStyle(double weightPoints, const QString &dash)
{
    return restyleObject(tr("Outline"), [&](QDomElement &el, grid::ObjectBox *) { return setLine(el, QString(), false, weightPoints, dash); });
}

namespace {

// The elements of `xml` (the drawing format's, as text) put in the shape properties in place of those named `names`, after the elements of the kinds that come before them in the schema's
// order (a list of what comes before: the geometry, the fills, the line, and the effects).
void putElements(QDomElement &spPr, std::initializer_list<const char *> names, const QByteArray &xml, std::initializer_list<const char *> after)
{
    QList<QDomElement> go;
    for (QDomElement c = spPr.firstChildElement(); !c.isNull(); c = c.nextSiblingElement())
        if (isOneOf(c, names)) go << c;
    for (QDomElement &c : go) spPr.removeChild(c);
    if (xml.isEmpty()) return;
    QDomDocument tmp;
    if (!tmp.setContent("<x xmlns:a=\"" + kA.toUtf8() + "\">" + xml + "</x>", QDomDocument::ParseOption::UseNamespaceProcessing)) return;
    QDomDocument target = spPr.ownerDocument();
    for (QDomElement c = tmp.documentElement().firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) {
        QDomElement copy = target.importNode(c, true).toElement();
        insertAfterLast(spPr, copy, after);
    }
}

constexpr std::initializer_list<const char *> kBeforeLine = {"xfrm", "custGeom", "prstGeom", "noFill", "solidFill", "gradFill", "blipFill", "pattFill", "grpFill"};

int effectRank(const QString &local)
{
    static const QStringList order = {QStringLiteral("blur"), QStringLiteral("fillOverlay"), QStringLiteral("glow"), QStringLiteral("innerShdw"), QStringLiteral("outerShdw"), QStringLiteral("prstShdw"),
                                      QStringLiteral("reflection"), QStringLiteral("softEdge")};
    const int i = int(order.indexOf(local));
    return i < 0 ? int(order.size()) : i;
}

// The effect list of the shape properties with the kinds the menus set taken out and those of `made` (an a:effectLst as text, or empty) put in; the list's other effects stay, all in the schema's order.
// `keepEmpty`: the effects were the shape's style's, so a list with nothing in it is kept (it is what takes them off; with no list the style gives them again).
void mergeEffectList(QDomElement &spPr, const QByteArray &made, bool keepEmpty = false)
{
    QList<QDomElement> kept;
    QDomElement old = childNamed(spPr, QStringLiteral("effectLst"));
    QDomDocument target = spPr.ownerDocument();
    for (QDomElement c = old.firstChildElement(); !c.isNull(); c = c.nextSiblingElement())
        if (!isOneOf(c, {"glow", "innerShdw", "outerShdw", "reflection", "softEdge"})) kept << c.cloneNode(true).toElement();
    QList<QDomElement> fresh;
    if (!made.isEmpty()) {
        QDomDocument tmp;
        if (tmp.setContent("<x xmlns:a=\"" + kA.toUtf8() + "\">" + made + "</x>", QDomDocument::ParseOption::UseNamespaceProcessing))
            for (QDomElement c = tmp.documentElement().firstChildElement().firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) fresh << target.importNode(c, true).toElement();
    }
    QList<QDomElement> all = kept + fresh;
    if (!old.isNull()) spPr.removeChild(old);
    if (all.isEmpty() && !keepEmpty) return;
    std::stable_sort(all.begin(), all.end(), [](const QDomElement &a, const QDomElement &b) { return effectRank(a.localName()) < effectRank(b.localName()); });
    QDomElement list = newA(target, "effectLst");
    for (QDomElement &c : all) list.appendChild(c);
    insertAfterLast(spPr, list, {"xfrm", "custGeom", "prstGeom", "noFill", "solidFill", "gradFill", "blipFill", "pattFill", "grpFill", "ln"});
}

bool flatEffectsDiffer(Effects a, Effects b)
{
    a.bevel = b.bevel = BevelFx();
    a.rot3d = b.rot3d = Rotation3D();
    return a.toJson() != b.toJson();
}

bool solidEffectsDiffer(const Effects &a, const Effects &b)
{
    return a.bevel.type != b.bevel.type || a.bevel.width != b.bevel.width || a.bevel.height != b.bevel.height || a.rot3d.x != b.rot3d.x || a.rot3d.y != b.rot3d.y ||
           a.rot3d.perspective != b.rot3d.perspective;
}

// Puts the effects that changed from `was` in the picture's shape properties: the effect list for the flat ones, the scene and the solid for a bevel or a turn.
bool putEffects(QDomElement &spPr, const Effects &fx, const Effects &was, const ColorScheme &colors, bool fromStyle = false)
{
    const office::EffectElements made = office::writeEffectElements(fx, colors);
    bool changed = false;
    if (flatEffectsDiffer(fx, was)) {
        mergeEffectList(spPr, made.list, fromStyle);
        changed = true;
    }
    if (solidEffectsDiffer(fx, was)) {
        putElements(spPr, {"scene3d"}, made.scene, {"xfrm", "custGeom", "prstGeom", "noFill", "solidFill", "gradFill", "blipFill", "pattFill", "grpFill", "ln", "effectLst", "effectDag"});
        putElements(spPr, {"sp3d"}, made.solid, {"xfrm", "custGeom", "prstGeom", "noFill", "solidFill", "gradFill", "blipFill", "pattFill", "grpFill", "ln", "effectLst", "effectDag", "scene3d"});
        changed = true;
    }
    return changed;
}

Effects effectsOfPicture(const QDomElement &spPr)
{
    office::DrawingContext ctx;
    return office::readEffects(spPr, QDomElement(), ctx);
}

} // namespace

bool CrunchWindow::applyPictureStyle(int style)
{
    PictureItem look;
    if (!jp::applyPictureStyle(&look, style)) return false;
    const ColorScheme colors = workbookColors();
    return restyleObject(tr("Picture Style"), [&](QDomElement &el, grid::ObjectBox *) {
        QDomElement spPr = spPrOf(el);
        if (spPr.isNull() || el.localName() != QLatin1String("pic")) return false;
        QDomDocument doc = spPr.ownerDocument();
        // The shape the picture is cut to.
        const QString preset = office::presetForShape(look.maskShape).isEmpty() ? QStringLiteral("rect") : office::presetForShape(look.maskShape);
        putElements(spPr, {"prstGeom", "custGeom"}, "<a:prstGeom prst=\"" + preset.toUtf8() + "\"><a:avLst/></a:prstGeom>", {"xfrm"});
        // The border.
        const QColor c = look.stroke.isNone() ? QColor() : look.stroke.color.resolve(colors);
        QByteArray line = "<a:ln><a:noFill/></a:ln>";
        if (c.isValid() && look.stroke.width > 0) {
            static const char *const dashes[] = {"solid", "dot", "sysDot", "dash", "dashDot", "lgDash", "lgDashDot", "lgDashDotDot"};
            line = "<a:ln w=\"" + QByteArray::number(qint64(std::llround(look.stroke.width * 12700))) + "\"" + (look.stroke.compound == Stroke::Double ? " cmpd=\"dbl\"" : "") + "><a:solidFill><a:srgbClr val=\"" +
                   c.name(QColor::HexRgb).mid(1).toUpper().toLatin1() + "\"/></a:solidFill>" + (look.stroke.dash != Stroke::SolidLine ? "<a:prstDash val=\"" + QByteArray(dashes[std::clamp(int(look.stroke.dash), 0, 7)]) + "\"/>" : "") + "</a:ln>";
        }
        putElements(spPr, {"ln"}, line, kBeforeLine);
        putEffects(spPr, look.fx, effectsOfPicture(spPr), colors);
        return true;
    }, true);
}

bool CrunchWindow::setPictureEffects(const std::function<void(Effects &)> &change)
{
    const ColorScheme colors = workbookColors();
    return restyleObject(tr("Picture Effects"), [&](QDomElement &el, grid::ObjectBox *) {
        QDomElement spPr = spPrOf(el);
        if (spPr.isNull() || el.localName() != QLatin1String("pic")) return false;
        const Effects was = effectsOfPicture(spPr);
        Effects fx = was;
        change(fx);
        if (fx.toJson() == was.toJson()) return false;
        return putEffects(spPr, fx, was, colors);
    }, true);
}

bool CrunchWindow::setShapeEffects(const std::function<void(Effects &)> &change)
{
    const ColorScheme colors = workbookColors();
    const int id = pickedObject();
    return restyleObject(tr("Shape Effects"), [&](QDomElement &el, grid::ObjectBox *) {
        QDomElement spPr = spPrOf(el);
        if (spPr.isNull() || el.localName() != QLatin1String("sp")) return false;
        // The effects the shape shows: its own list, or, with none, the ones its style takes from the theme. "No Shadow" turns off a shadow the style gives, and a change of one kind keeps the others.
        const bool ownList = !childNamed(spPr, QStringLiteral("effectLst")).isNull();
        Effects was = effectsOfPicture(spPr);
        if (!ownList && m_objects) was = m_objects->shapeEffectsOf(m_sheet, id);
        // (Where the style gives effects, a list with nothing in it is what keeps them off.)
        const QDomElement ref = childNamed(childNamed(el, QStringLiteral("style")), QStringLiteral("effectRef"));
        const bool styleGives = !ref.isNull() && ref.attribute(QStringLiteral("idx")).toInt() > 0;
        Effects fx = was;
        change(fx);
        if (fx.toJson() == was.toJson()) return false;
        return putEffects(spPr, fx, was, colors, styleGives);
    });
}

bool CrunchWindow::resetPicture(bool andSize)
{
    QSize pixels;
    return restyleObject(andSize ? tr("Reset Picture & Size") : tr("Reset Picture"), [&](QDomElement &el, grid::ObjectBox *box) {
        QDomElement spPr = spPrOf(el);
        if (spPr.isNull() || el.localName() != QLatin1String("pic")) return false;
        // The shape, the border, and the effects go; the crop goes, and the frame shows the whole picture.
        putElements(spPr, {"prstGeom", "custGeom"}, "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom>", {"xfrm"});
        putElements(spPr, {"ln", "effectLst", "effectDag", "scene3d", "sp3d"}, QByteArray(), {});
        const Crop now = cropOf(el);
        const double showW = 1.0 - double(now.l + now.r) / 100000.0, showH = 1.0 - double(now.t + now.b) / 100000.0;
        box->w = box->w / std::max(0.1, showW);
        box->h = box->h / std::max(0.1, showH);
        setCrop(el, Crop());
        if (andSize && !pixels.isEmpty()) {
            box->w = pixels.width();
            box->h = pixels.height();
        }
        box->w = std::clamp(std::round(box->w), 4.0, 20000.0);
        box->h = std::clamp(std::round(box->h), 4.0, 20000.0);
        return true;
    }, true, -1, [&](crunch::ObjectClip &clip) {
        if (clip.media.size() != 1) return;
        QBuffer in(&clip.media[0].bytes);
        in.open(QIODevice::ReadOnly);
        pixels = jp::svg::imageSizeOf(clip.media[0].bytes);
    });
}

bool CrunchWindow::changePictureFromFile(const QString &path)
{
    if (pickedObject() < 0 || !m_objects || m_objects->kindOf(m_sheet, pickedObject()) != ObjectKind::Picture) return false;
    const QString title = tr("Change Picture");
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > crunch::kMaxClipMediaBytes) {
        notice(title, tr("\"%1\" is not a picture JeffCrunch can read, or it is too large.").arg(QFileInfo(path).fileName()));
        return false;
    }
    return changePictureTo(file.read(crunch::kMaxClipMediaBytes + 1), QFileInfo(path).fileName());
}

// Change Picture > From Clipboard: the picture on the clipboard takes the place of the picked one, as a file's does.
bool CrunchWindow::changePictureFromClipboard()
{
    if (pickedObject() < 0 || !m_objects || m_objects->kindOf(m_sheet, pickedObject()) != ObjectKind::Picture) return false;
    bool tooLarge = false;
    // (As a picture from a file is held to: no more than a workbook keeps of one, with the notice the other pictures' routes give.)
    const QByteArray png = jp::clipboardPicturePng(&tooLarge, crunch::kMaxClipMediaBytes);
    if (png.isEmpty()) {
        notice(tr("Change Picture"), tooLarge ? tr("That picture is larger than %1 MB, which is as much as JeffCrunch keeps in a workbook.").arg(crunch::kMaxClipMediaBytes >> 20) : tr("There is no picture on the clipboard."));
        return false;
    }
    return changePictureTo(png, QStringLiteral("clipboard.png"));
}

bool CrunchWindow::changePictureTo(const QByteArray &bytes, const QString &name)
{
    const QString title = tr("Change Picture");
    crunch::ObjectClip fresh;
    if (!pictureClip(bytes, name, 0, 0, QString(), &fresh) || fresh.media.size() != 1 || fresh.width <= 0 || fresh.height <= 0) return false;
    return restyleObject(title, [&](QDomElement &el, grid::ObjectBox *box) {
        if (el.localName() != QLatin1String("pic")) return false;
        // A picture of the old proportions keeps the cut and the size; any other has no cut, keeps its width, and takes the new proportions.
        const Crop now = cropOf(el);
        const double showW = std::max(0.02, 1.0 - double(now.l + now.r) / 100000.0), showH = std::max(0.02, 1.0 - double(now.t + now.b) / 100000.0);
        const double oldRatio = (box->w / showW) / std::max(1.0, box->h / showH), newRatio = fresh.width / std::max(1.0, fresh.height);
        if (std::abs(oldRatio - newRatio) > 0.02 * newRatio) {
            setCrop(el, Crop());
            box->h = std::clamp(std::round(box->w * fresh.height / fresh.width), 4.0, 20000.0);
        }
        return true;
    }, true, -1, [&](crunch::ObjectClip &clip) {
        if (clip.media.size() != 1) return;
        fresh.media[0].token = clip.media[0].token;
        clip.media[0] = fresh.media[0];
    });
}

bool CrunchWindow::rotateObject(int quarterTurns, bool flipH, bool flipV)
{
    return restyleObject(flipH || flipV ? tr("Flip") : tr("Rotate"), [&](QDomElement &el, grid::ObjectBox *) { return rotate(el, quarterTurns, flipH, flipV); });
}

// Crop to a shape of the picture's window (width : height): the sides or the top and bottom are cut, from the middle of what shows now, and the picture is as large as what is left. 0 : 0
// shows all of it again.
bool CrunchWindow::cropObject(int width, int height)
{
    return restyleObject(width > 0 ? tr("Crop") : tr("Reset Crop"), [&](QDomElement &el, grid::ObjectBox *box) {
        const Crop now = cropOf(el);
        const double showW = 1.0 - double(now.l + now.r) / 100000.0, showH = 1.0 - double(now.t + now.b) / 100000.0;
        Crop next;
        if (width <= 0 || height <= 0) {
            box->w = box->w / std::max(0.1, showW);
            box->h = box->h / std::max(0.1, showH);
        } else {
            const CropShares was{double(now.l) / 100000.0, double(now.t) / 100000.0, double(now.r) / 100000.0, double(now.b) / 100000.0};
            const CropPlan plan = planCropAspect(QSizeF(box->w, std::max(1.0, box->h)), was, width, height);
            if (!plan.valid) return false;
            next = cropOfShares(plan.shares);
            box->w = plan.frame.width();
            box->h = plan.frame.height();
        }
        box->w = std::max(4.0, std::round(box->w));
        box->h = std::max(4.0, std::round(box->h));
        return setCrop(el, next);
    }, true);
}

// Crop With Handles: the picked picture shows the crop handles (ObjectPicker::setCrop); a drag of a handle or of the picture inside its frame is one step, made when the button is let go. A turned
// or mirrored picture is left to the crop commands of the menu (its handles would not lie on its sides), and a picture the sheet can't change is told.
bool CrunchWindow::startCropDrag()
{
    const int id = pickedObject();
    if (id < 0 || !m_session || !m_objects || !m_picker || m_chartSheetShown || m_objects->kindOf(m_sheet, id) != ObjectKind::Picture) return false;
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active || !editingAllowed()) return false;
    QString why;
    crunch::ObjectClip clip;
    if (!m_objects->canDelete(m_sheet, id, &why) || !m_objects->copyElement(m_sheet, id, &clip, &why)) {
        notice(tr("Crop"), why.isEmpty() ? tr("This picture can't be changed here.") : why);
        return false;
    }
    const QByteArray wrapped = "<w xmlns:xdr=\"" + kXdr.toUtf8() + "\" xmlns:a=\"" + kA.toUtf8() + "\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"" + clip.namespaces
                               + ">" + clip.elementXml + "</w>";
    QDomDocument doc;
    if (!doc.setContent(wrapped, QDomDocument::ParseOption::UseNamespaceProcessing)) {
        notice(tr("Crop"), tr("This picture can't be changed here."));
        return false;
    }
    const QDomElement el = doc.documentElement().firstChildElement();
    const QDomElement xfrm = el.isNull() ? QDomElement() : childNamed(spPrOf(el), QStringLiteral("xfrm"));
    const auto on = [&](const char *name) { const QString v = xfrm.attribute(QLatin1String(name)); return v == QLatin1String("1") || v == QLatin1String("true"); };
    if (el.isNull() || childNamed(el, QStringLiteral("blipFill")).isNull()) return false;
    if (!xfrm.isNull() && (xfrm.attribute(QStringLiteral("rot"), QStringLiteral("0")).toLongLong() != 0 || on("flipH") || on("flipV"))) {
        notice(tr("Crop"), tr("A turned or flipped picture can't be cropped with handles. Turn it back to upright first, or use the choices in the Crop menu."));
        return false;
    }
    const Crop now = cropOf(el);
    const jp::CropShares shares{double(now.l) / 100000.0, double(now.t) / 100000.0, double(now.r) / 100000.0, double(now.b) / 100000.0};
    QImage whole;
    if (clip.media.size() == 1 && !jp::svg::startsLikeSvg(clip.media[0].bytes)) whole = QImage::fromData(clip.media[0].bytes);
    m_picker->setCrop(id, shares, whole);
    return true;
}

// A drag of the crop ended: the picture is made again with the crop and the frame the drag left (one step), and the crop goes on with it.
bool CrunchWindow::applyCropDrag(int id, const jp::CropShares &shares, const QRectF &frame)
{
    if (!m_picker || m_picker->cropId() != id) return false;
    const Crop next = cropOfShares(shares);
    const bool done = restyleObject(tr("Crop"), [&](QDomElement &el, grid::ObjectBox *box) {
        box->x = frame.x();
        box->y = frame.y();
        box->w = std::max(4.0, frame.width());
        box->h = std::max(4.0, frame.height());
        return setCrop(el, next);
    }, true, id);
    const int again = pickedObject();
    if (again >= 0 && done) {
        const jp::CropShares kept{double(next.l) / 100000.0, double(next.t) / 100000.0, double(next.r) / 100000.0, double(next.b) / 100000.0};
        QImage whole;
        crunch::ObjectClip clip;
        QString why;
        if (m_objects->copyElement(m_sheet, again, &clip, &why) && clip.media.size() == 1 && !jp::svg::startsLikeSvg(clip.media[0].bytes)) whole = QImage::fromData(clip.media[0].bytes);
        m_picker->setCrop(again, kept, whole);
    }
    return done;
}

// Fill (the frame stays, the picture covers it) and Fit (the whole picture shows, and the frame takes its shape), worked out from the picture's size in its file.
bool CrunchWindow::fillOrFitObject(bool fill)
{
    QSizeF whole;
    return restyleObject(fill ? tr("Fill") : tr("Fit"), [&](QDomElement &el, grid::ObjectBox *box) {
        if (whole.isEmpty()) return false;
        const QSizeF frame(box->w, std::max(1.0, box->h));
        const CropPlan plan = fill ? planCropFill(frame, whole) : planCropFit(frame, whole, false);
        if (!plan.valid) return false;
        box->w = std::max(4.0, std::round(plan.frame.width()));
        box->h = std::max(4.0, std::round(plan.frame.height()));
        return setCrop(el, cropOfShares(plan.shares));
    }, true, -1, [&](crunch::ObjectClip &clip) {
        if (clip.media.size() != 1) return;
        QByteArray bytes = clip.media[0].bytes;
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::ReadOnly);
        whole = jp::svg::imageSizeOf(bytes);
    });
}

// Crop to a shape: the picture's own shape geometry (a preset of the gallery), as a picture style sets it.
bool CrunchWindow::cropObjectToShape(const QString &shapeId)
{
    const QString preset = office::presetForShape(shapeId);
    if (preset.isEmpty()) return false;
    return restyleObject(tr("Crop to Shape"), [&](QDomElement &el, grid::ObjectBox *) {
        QDomElement spPr = spPrOf(el);
        if (spPr.isNull() || el.localName() != QLatin1String("pic")) return false;
        const QDomElement now = childNamed(spPr, QStringLiteral("prstGeom"));
        if (!now.isNull() && now.attribute(QStringLiteral("prst")) == preset) return false;
        putElements(spPr, {"prstGeom", "custGeom"}, "<a:prstGeom prst=\"" + preset.toUtf8() + "\"><a:avLst/></a:prstGeom>", {"xfrm"});
        return true;
    }, true);
}

// Compress Pictures: each picture of the sheet (or the picked ones) is made again, as the Crop commands make one, with its file made smaller as the target asks for the size it is shown at
// (and, as asked, with what its crop cuts away taken out of the file and the crop gone). The pictures taken away and the pictures made in their place are one step of Undo, each new one with
// the old one's name, alternative text, place, and order. The bytes saved. (A picture is only on the sheet shown: the sheets are measured when they are shown.)
qint64 CrunchWindow::compressPictures(double ppi, bool all, bool deleteCropped, QString *problems)
{
    if (problems) problems->clear();
    if (!m_session || !m_objects || m_chartSheetShown) return 0;
    if (m_edit.active) commitEdit(CellEditor::Way::Stay);
    if (m_edit.active || !editingAllowed()) return 0;
    const QString stepText = tr("Compress Pictures");
    const std::vector<int> ids = all ? m_objects->idsOf(m_sheet) : pickedObjects();
    std::vector<crunch::ObjectEdit> edits;
    std::vector<int> made;
    int skipped = 0;
    QString skippedWhy;   // (the first reason: the pictures left out for a reason a person can act on)
    std::vector<std::pair<int, int>> replaced;   // (the picture taken away, the one made in its place)
    const int picked = pickedObject();
    qint64 saved = 0;
    for (const int id : ids) {
        if (m_objects->kindOf(m_sheet, id) != ObjectKind::Picture || !m_objects->canDelete(m_sheet, id)) continue;
        crunch::ObjectClip clip;
        if (!m_objects->copyElement(m_sheet, id, &clip, nullptr) || clip.media.size() != 1) continue;
        const QByteArray wrapped = "<w xmlns:xdr=\"" + kXdr.toUtf8() + "\" xmlns:a=\"" + kA.toUtf8() + "\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"" + clip.namespaces
                                   + ">" + clip.elementXml + "</w>";
        QDomDocument doc;
        if (!doc.setContent(wrapped, QDomDocument::ParseOption::UseNamespaceProcessing)) continue;
        QDomElement el = doc.documentElement().firstChildElement();
        const QDomElement blipFill = el.isNull() ? QDomElement() : childNamed(el, QStringLiteral("blipFill"));
        const QDomElement blip = blipFill.isNull() ? QDomElement() : childNamed(blipFill, QStringLiteral("blip"));
        // (A picture with a second picture in it, or one that is only linked, is left as it is.)
        if (blip.isNull() || !childNamed(blip, QStringLiteral("extLst")).isNull() || blip.hasAttributeNS(kR, QStringLiteral("link")) || blip.attributeNS(kR, QStringLiteral("embed")) != clip.media[0].token) continue;
        const QDomElement src = childNamed(blipFill, QStringLiteral("srcRect"));
        auto share = [&](const char *name) { return src.isNull() ? 0.0 : src.attribute(QLatin1String(name), QStringLiteral("0")).toDouble() / 100000.0; };
        const double l = share("l"), t = share("t"), r = share("r"), b = share("b");
        const bool cut = l + t + r + b > 0.000005;
        const bool drop = deleteCropped && cut && l >= 0 && t >= 0 && r >= 0 && b >= 0;
        const double wholeShare = 1.0 - l - r;
        if (wholeShare < 0.02 || clip.width <= 0) continue;
        // (The grid's unit is a pixel at 100%: three quarters of a point.)
        const double shown = clip.width * 0.75 / wholeShare;
        const QRectF keep = drop ? QRectF(l, t, 1.0 - l - r, 1.0 - t - b) : QRectF(0, 0, 1, 1);
        QByteArray bytes, format;
        QString reason;
        if (!compressedPictureFile(clip.media[0].bytes, shown, ppi, keep, &bytes, &format, &reason)) {
            if (!reason.isEmpty()) {
                ++skipped;
                if (skippedWhy.isEmpty()) skippedWhy = reason;
            }
            continue;
        }
        const qint64 gain = clip.media[0].bytes.size() - bytes.size();
        clip.media[0].bytes = bytes;
        clip.media[0].extension = format == "jpg" ? QStringLiteral("jpeg") : QStringLiteral("png");
        clip.media[0].contentType = format == "jpg" ? QStringLiteral("image/jpeg") : QStringLiteral("image/png");
        if (drop) {
            Crop none;
            setCrop(el, none);
        }
        QDomElement props = firstNamed(el, QStringLiteral("cNvPr"));
        if (!props.isNull()) {
            props.setAttribute(QStringLiteral("name"), m_objects->nameOf(m_sheet, id));
            const QString d = m_objects->descriptionOf(m_sheet, id);
            if (d.isEmpty()) props.removeAttribute(QStringLiteral("descr"));
            else props.setAttribute(QStringLiteral("descr"), d);
        }
        QString text;
        {
            QTextStream ts(&text);
            el.save(ts, -1);
        }
        clip.elementXml = text.toUtf8();
        const DrawingAnchor was = m_objects->anchorOf(m_sheet, id);
        QString why;
        const int fresh = m_objects->makeElement(m_sheet, clip, was, &why);
        if (fresh < 0) {
            ++skipped;
            if (skippedWhy.isEmpty()) skippedWhy = why;
            continue;
        }
        made.push_back(fresh);
        replaced.push_back({id, fresh});
        // The old one is taken away (with what writes it back if Undo is used after a save), and the new one is there in its place.
        crunch::ObjectEdit gone;
        gone.sheet = m_sheet;
        gone.id = id;
        gone.before = m_objects->stateOf(m_sheet, id);
        gone.after = gone.before;
        gone.after.deleted = true;
        gone.after.revive = m_objects->captureRevive(m_sheet, id);
        gone.before.revive = gone.after.revive;
        crunch::ObjectEdit put;
        put.sheet = m_sheet;
        put.id = fresh;
        put.before = m_objects->stateOf(m_sheet, fresh);
        put.after = put.before;
        put.after.deleted = false;
        put.after.order = gone.before.order;
        edits.push_back(gone);
        edits.push_back(put);
        saved += gain;
    }
    if (problems && skipped > 0) *problems = skipped == 1 ? tr("1 picture could not be made smaller: %1").arg(skippedWhy) : tr("%1 pictures could not be made smaller: %2").arg(skipped).arg(skippedWhy);
    if (edits.empty()) return 0;
    const crunch::EditSession::Outcome o = m_session->changeObjects(edits, stepText);
    if (!o.ok) {
        for (const int id : made) m_objects->discardMade(m_sheet, id);
        notice(stepText, o.problem);
        return 0;
    }
    // (the picture that was picked is the new one in its place)
    for (const auto &r : replaced)
        if (r.first == picked) m_objects->layer()->select(r.second);
    return saved;
}

void CrunchWindow::compressPicturesDialog()
{
    if (!m_session || !m_objects || m_chartSheetShown) return;
    CompressChoices choices;
    if (!askCompressPictures(this, tr("Apply to all pictures on this sheet"), &choices)) return;
    QString problems;
    const qint64 saved = compressPictures(choices.ppi, choices.all, choices.deleteCropped, &problems);
    if (!problems.isEmpty()) notice(tr("Compress Pictures"), problems);
    tellCompressSaved(this, saved);
}

namespace {

// A text box of a drawing (not another shape that has words): its words are laid out turned, and the page paints them so.
bool isTextBoxElement(const QDomElement &sp)
{
    return sp.localName() == QLatin1String("sp") && childNamed(childNamed(sp, QStringLiteral("nvSpPr")), QStringLiteral("cNvSpPr")).attribute(QStringLiteral("txBox")) == QLatin1String("1");
}

TextDirection directionOfBody(const QDomElement &sp)
{
    const QDomElement props = childNamed(childNamed(sp, QStringLiteral("txBody")), QStringLiteral("bodyPr"));
    return textDirectionFromVert(props.attribute(QStringLiteral("vert"))).value_or(TextDirection::Horizontal);
}

bool fitShapeToWords(crunch::SheetObjects *objects, QDomElement &sp, grid::ObjectBox *box, bool typing = false);

} // namespace

bool CrunchWindow::pickedTextBoxDirection(TextDirection *direction)
{
    const int id = pickedObject();
    if (id < 0 || !m_objects || pickedObjects().size() != 1 || m_objects->kindOf(m_sheet, id) != ObjectKind::Shape) return false;
    crunch::ObjectClip clip;
    if (!m_objects->copyElement(m_sheet, id, &clip, nullptr)) return false;
    const QByteArray wrapped = "<w xmlns:xdr=\"" + kXdr.toUtf8() + "\" xmlns:a=\"" + kA.toUtf8() + "\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"" + clip.namespaces + ">" + clip.elementXml + "</w>";
    QDomDocument doc;
    if (!doc.setContent(wrapped, QDomDocument::ParseOption::UseNamespaceProcessing)) return false;
    const QDomElement sp = doc.documentElement().firstChildElement();
    if (!isTextBoxElement(sp) || childNamed(childNamed(sp, QStringLiteral("txBody")), QStringLiteral("bodyPr")).isNull()) return false;
    if (direction) *direction = directionOfBody(sp);
    return true;
}

bool CrunchWindow::setTextBoxDirection(TextDirection direction)
{
    return restyleObject(tr("Text Direction"), [&](QDomElement &el, grid::ObjectBox *box) {
        if (!isTextBoxElement(el)) return false;
        QDomElement props = childNamed(childNamed(el, QStringLiteral("txBody")), QStringLiteral("bodyPr"));
        if (props.isNull()) return false;
        // (a value that is none of ours reads as across and is kept until a direction is picked; picking one, across too, writes it, as in the other apps)
        const QString vert = props.attribute(QStringLiteral("vert"));
        if (direction == TextDirection::Horizontal) {
            if (!props.hasAttribute(QStringLiteral("vert")) || vert == QLatin1String("horz")) return false;
            props.removeAttribute(QStringLiteral("vert"));
        } else {
            if (directionOfBody(el) == direction && vert == QLatin1String(textDirectionVert(direction))) return false;
            props.setAttribute(QStringLiteral("vert"), QString::fromLatin1(textDirectionVert(direction)));
        }
        fitShapeToWords(m_objects.get(), el, box);
        return true;
    });
}

namespace {

// A shape that holds words (a line or a connector holds none, and Text Art's words are bent into its shape): its body, where it has one.
bool takesTextOptions(const QDomElement &sp)
{
    if (sp.localName() != QLatin1String("sp") || !firstNamed(sp, QStringLiteral("prstTxWarp")).isNull()) return false;
    const QString prst = firstNamed(childNamed(sp, QStringLiteral("spPr")), QStringLiteral("prstGeom")).attribute(QStringLiteral("prst"));
    return !prst.contains(QLatin1String("Connector")) && prst != QLatin1String("line");
}

// The drawn size of the shape, as the box says it (so the words are not stretched into a new box).
void putShapeSize(QDomElement &sp, const grid::ObjectBox &box)
{
    QDomDocument doc = sp.ownerDocument();
    QDomElement spPr = childNamed(sp, QStringLiteral("spPr"));
    if (spPr.isNull()) return;
    QDomElement xfrm = childNamed(spPr, QStringLiteral("xfrm"));
    if (xfrm.isNull()) {
        xfrm = newA(doc, "xfrm");
        spPr.insertBefore(xfrm, spPr.firstChild());
    }
    QDomElement ext = childNamed(xfrm, QStringLiteral("ext"));
    if (ext.isNull()) {
        ext = newA(doc, "ext");
        xfrm.appendChild(ext);
    }
    ext.setAttribute(QStringLiteral("cx"), qint64(box.w * 9525));
    ext.setAttribute(QStringLiteral("cy"), qint64(box.h * 9525));
}

// A shape that says "resize shape to fit text" is made as tall as its words need (as wide, for words that run turned), by the one measure every app sets a shape's words by. Its drawn size
// is put in the shape too, so the words are not stretched into the new box. Nothing changes for a shape that does not say it, or whose size is already right.
bool fitShapeToWords(crunch::SheetObjects *objects, QDomElement &sp, grid::ObjectBox *box, bool typing)
{
    if (!objects || !box || !takesTextOptions(sp)) return false;
    const QDomElement props = childNamed(childNamed(sp, QStringLiteral("txBody")), QStringLiteral("bodyPr"));
    if (props.isNull()) return false;
    const jp::office::TextBodyOptions options = jp::office::readTextBodyOptions(props);
    if (options.fit != jp::office::TextBodyOptions::Fit::Grow) return false;
    const double need = objects->wordsNeed(sp, box->w, box->h) / 0.75;   // (the grid's unit is three quarters of a point)
    if (!(need > 0)) return false;
    const bool turned = directionOfBody(sp) != TextDirection::Horizontal;
    double &side = turned ? box->w : box->h;
    const double fitted = std::clamp(need, 4.0, 20000.0);
    if (std::abs(fitted - side) <= 0.5) return false;
    // (Typed words: the shape grows away from where its words are anchored; a turned or flipped shape keeps its top, since the turn is about its center. Any other fit keeps the top.)
    const QDomElement xfrm = childNamed(childNamed(sp, QStringLiteral("spPr")), QStringLiteral("xfrm"));
    const bool flipped = xfrm.attribute(QStringLiteral("flipV")) == QLatin1String("1") || xfrm.attribute(QStringLiteral("flipV")) == QLatin1String("true");
    if (typing && !turned && !flipped && xfrm.attribute(QStringLiteral("rot")).toLongLong() == 0) box->y = jp::office::topAfterFit(box->y, box->h, fitted, options.anchor, 0);
    side = fitted;
    putShapeSize(sp, *box);
    return true;
}

} // namespace

bool CrunchWindow::pickedTextOptions(jp::office::TextBodyOptions *options)
{
    const int id = pickedObject();
    if (id < 0 || !m_objects || pickedObjects().size() != 1 || m_objects->kindOf(m_sheet, id) != ObjectKind::Shape) return false;
    crunch::ObjectClip clip;
    if (!m_objects->copyElement(m_sheet, id, &clip, nullptr)) return false;
    const QByteArray wrapped = "<w xmlns:xdr=\"" + kXdr.toUtf8() + "\" xmlns:a=\"" + kA.toUtf8() + "\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"" + clip.namespaces + ">" + clip.elementXml + "</w>";
    QDomDocument doc;
    if (!doc.setContent(wrapped, QDomDocument::ParseOption::UseNamespaceProcessing)) return false;
    const QDomElement sp = doc.documentElement().firstChildElement();
    if (!takesTextOptions(sp)) return false;
    if (options) {
        *options = jp::office::readTextBodyOptions(childNamed(childNamed(sp, QStringLiteral("txBody")), QStringLiteral("bodyPr")));
        options->direction = int(directionOfBody(sp));
    }
    return true;
}

bool CrunchWindow::setTextOptions(const jp::office::TextBodyOptions &options)
{
    return restyleObject(tr("Text Options"), [&](QDomElement &el, grid::ObjectBox *box) {
        if (!takesTextOptions(el)) return false;
        QDomDocument doc = el.ownerDocument();
        QDomElement body = childNamed(el, QStringLiteral("txBody"));
        if (body.isNull()) {
            // (a shape with no words yet: its body is made, as Edit Text makes it, and holds one empty paragraph)
            body = doc.createElementNS(kXdr, QStringLiteral("xdr:txBody"));
            body.appendChild(newA(doc, "bodyPr"));
            body.appendChild(newA(doc, "lstStyle"));
            body.appendChild(newA(doc, "p"));
            el.appendChild(body);
        }
        QDomElement props = childNamed(body, QStringLiteral("bodyPr"));
        if (props.isNull()) {
            props = newA(doc, "bodyPr");
            body.insertBefore(props, body.firstChild());
        }
        bool changed = jp::office::applyTextBodyOptions(props, options, [&](const QString &name) { return doc.createElementNS(kA, QStringLiteral("a:") + name); });
        // (the direction of the words goes in the same step, for a shape as for a text box; a value that is none of ours reads as across and stays until a direction is picked)
        if (options.direction != int(directionOfBody(el))) {
            const TextDirection direction = TextDirection(std::clamp(options.direction, 0, 2));
            if (direction == TextDirection::Horizontal) props.removeAttribute(QStringLiteral("vert"));
            else props.setAttribute(QStringLiteral("vert"), QString::fromLatin1(textDirectionVert(direction)));
            changed = true;
        }
        if (changed) fitShapeToWords(m_objects.get(), el, box);
        return changed;
    });
}

void CrunchWindow::editTextOptions()
{
    jp::office::TextBodyOptions options;
    if (!pickedTextOptions(&options)) {
        notice(tr("Text Options"), tr("Text goes in a shape or a text box. Pick one first."));
        return;
    }
    if (m_shapeEditor) endShapeTextEdit(true);
    jp::TextOptionsAbilities can;
    can.inUnits = false;   // (this program sizes its objects in points)
    if (!jp::textOptionsDialog(this, &options, can)) return;
    setTextOptions(options);
}

bool CrunchWindow::setObjectText(const ShapeTextChoices &choices)
{
    return restyleObject(tr("Edit Text"), [&](QDomElement &el, grid::ObjectBox *) { return setText(el, choices); });
}

bool CrunchWindow::beginShapeTextEdit(int id, const QString &typed)
{
    if (m_shapeEditor || !m_session || !m_objects || !m_view || m_chartSheetShown || m_edit.active || !editingAllowed()) return false;
    if (id < 0 || id != pickedObject() || pickedObjects().size() != 1 || m_objects->kindOf(m_sheet, id) != ObjectKind::Shape || pickedIsTextArt()) return false;
    crunch::ObjectClip clip;
    QString why;
    // (a locked shape on a protected sheet keeps its words: the editor does not open to lose them)
    if (m_objects->lockedOf(m_sheet, id) && !m_session->allows(m_sheet, crunch::EditSession::Allow::Objects, &why)) {
        if (typed.isEmpty()) {
            m_shapeTextRefused = true;
            notice(tr("Edit Text"), why);
        }
        return false;
    }
    // (what can't be told is told when the person asked for the edit; a key typed that does not begin one goes on to the cells)
    auto refuse = [&](const QString &text) {
        if (typed.isEmpty()) {
            m_shapeTextRefused = true;
            notice(tr("Edit Text"), text);
        }
        return false;
    };
    if (!m_objects->copyElement(m_sheet, id, &clip, &why)) return refuse(why.isEmpty() ? tr("This shape's text can't be edited here.") : why);
    const QByteArray wrapped = "<w xmlns:xdr=\"" + kXdr.toUtf8() + "\" xmlns:a=\"" + kA.toUtf8() + "\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"" + clip.namespaces
                               + ">" + clip.elementXml + "</w>";
    QDomDocument dom;
    if (!dom.setContent(wrapped, QDomDocument::ParseOption::UseNamespaceProcessing)) return false;
    const QDomElement sp = dom.documentElement().firstChildElement();
    if (sp.localName() != QLatin1String("sp")) return false;
    if (!childNamed(sp, QStringLiteral("txBody")).isNull() && !wordsFitTheEditor(childNamed(sp, QStringLiteral("txBody")))) return refuse(tr("This shape's text can't be edited here: it holds more than the editor can keep (a link, an equation, or very many paragraphs)."));
    const QDomElement geometry = firstNamed(sp, QStringLiteral("prstGeom"));
    static const QStringList linear{QStringLiteral("line"), QStringLiteral("straightConnector1")};
    if (!geometry.isNull() && (linear.contains(geometry.attribute(QStringLiteral("prst"))) || geometry.attribute(QStringLiteral("prst")).contains(QLatin1String("Connector")))) return false;
    const QRect frame = m_objects->layer()->deviceRect(id, grid::Pane::Body);
    if (frame.isEmpty()) return false;
    auto story = std::make_unique<QTextDocument>();
    QFont base = story->defaultFont();
    base.setPointSizeF(11);
    story->setDefaultFont(base);
    const QDomElement body = childNamed(sp, QStringLiteral("txBody"));
    ShapeTextLook look;
    const double zoom = m_view->zoom();
    const QDomElement props = body.isNull() ? QDomElement() : childNamed(body, QStringLiteral("bodyPr"));
    // (A shape with no text body, or no properties for it, has the usual room round its words, as the sheet sets them.)
    auto inset = [&](const char *name, double points) {
        const QString v = props.isNull() ? QString() : props.attribute(QString::fromLatin1(name));
        return (v.isEmpty() ? points : std::clamp(v.toDouble() / 12700.0, 0.0, 1000.0)) * zoom * 96.0 / 72.0;
    };
    look.insets = QMarginsF(inset("lIns", 7.2), inset("tIns", 3.6), inset("rIns", 7.2), inset("bIns", 3.6));
    if (!body.isNull()) {
        jp::office::DrawingContext context;
        context.theme = m_objects->theme();   // (the workbook's own colors: a theme color stays one)
        jp::office::readTextBody(body, story.get(), context);
    }
    if (!props.isNull()) {
        const QString anchor = props.attribute(QStringLiteral("anchor"));
        look.anchor = anchor == QLatin1String("ctr") ? Qt::AlignVCenter : anchor == QLatin1String("b") ? Qt::AlignBottom : Qt::AlignTop;
        look.wrap = props.attribute(QStringLiteral("wrap")) != QLatin1String("none");
        look.autofit = !childNamed(props, QStringLiteral("normAutofit")).isNull();
        // (The columns the sheet sets the words in, and the space between them in points.)
        look.columns = std::clamp(props.attribute(QStringLiteral("numCol")).toInt(), 1, jp::office::kMaxBodyColumns);
        look.columnGap = std::clamp(props.attribute(QStringLiteral("spcCol")).toDouble() / 12700.0, 0.0, 1000.0);
        // (Words that run turned are typed turned: the editor lays them out and paints them as the page does.)
        look.quarterTurns = textDirectionQuarterTurns(directionOfBody(sp));
    }
    look.zoom = zoom;
    look.env = std::make_shared<const jp::LayoutEnv>(m_objects->textEnv());   // (the lines are set as the sheet sets them)
    // (The words sit in the outline's text rectangle, as the sheet sets them.)
    if (!geometry.isNull()) {
        const QString prst = geometry.attribute(QStringLiteral("prst"));
        const QString library = jp::office::shapeForPreset(prst);
        if (!library.isEmpty()) {
            const grid::ObjectBox box = m_objects->layer()->boxNow(id);
            look.shape = library;
            look.adj = jp::office::libraryAdjustments(prst, jp::office::readAdjustments(childNamed(geometry, QStringLiteral("avLst"))), QSizeF(box.w * 0.75, box.h * 0.75));
        }
    }
    // (The shape's own turn and flips: the words are typed turned as the sheet draws them.)
    {
        const QDomElement xfrm = firstNamed(sp, QStringLiteral("xfrm"));
        auto on = [&](const char *name) {
            const QString v = xfrm.attribute(QString::fromLatin1(name));
            return v == QLatin1String("1") || v == QLatin1String("true");
        };
        look.angle = std::fmod(std::clamp(xfrm.attribute(QStringLiteral("rot")).toDouble(), -2.0e9, 2.0e9) / 60000.0, 360.0);
        look.flipAcross = on("flipH");
        look.flipDown = on("flipV");
        const QString upright = props.isNull() ? QString() : props.attribute(QStringLiteral("upright"));
        look.flipTurnsV = jp::Document::TextPolicy::sheet().shapeFlipVTurns && upright != QLatin1String("1") && upright != QLatin1String("true");
    }
    look.textColor = styleTextColor(sp, m_objects->theme());
    m_shapeEditor = new ShapeTextEdit(m_view->viewport());
    if (jp::spellAsYouType()) m_shapeEditor->setSpellCheck([](QTextDocument *d) { return jp::misspellings(d); });
    connect(m_shapeEditor, &ShapeTextEdit::formatChanged, this, [this] { reflectShapeEditor(); });
    m_shapeEditorId = id;
    m_shapeGrows = !props.isNull() && jp::office::readTextBodyOptions(props).fit == jp::office::TextBodyOptions::Fit::Grow;
    connect(m_shapeEditor, &ShapeTextEdit::formatChanged, this, [this] { growShapeWithWords(); });
    connect(m_shapeEditor, &ShapeTextEdit::finished, this, [this] { endShapeTextEdit(true); });
    connect(m_shapeEditor, &ShapeTextEdit::focusLeft, this, [this] {
        // (A click on the cells puts the words in the shape; a box or a button of the ribbon does not, since its command is for the words.)
        QTimer::singleShot(0, this, [this] {
            const QWidget *now = QApplication::focusWidget();
            if (m_shapeEditor && now && (now == m_view || now == m_view->viewport())) endShapeTextEdit(true);
        });
    });
    m_shapeEditor->begin(std::move(story), frame, look, typed);
    m_shapeWordsSize = m_shapeEditor->document()->size();
    reflectShapeEditor();
    return true;
}

void CrunchWindow::endShapeTextEdit(bool keep)
{
    if (!m_shapeEditor) return;
    ShapeTextEdit *editor = m_shapeEditor;
    const bool changed = editor->changed();
    // (The words as they are now size the shape once more, and the step of the edit gives the saved shape the size on the sheet then: the one the typing showed, not another measured from the first.)
    const bool grows = m_shapeGrows && keep && changed;
    if (grows) growShapeWithWords(true);
    std::unique_ptr<QTextDocument> story = editor->take();
    m_shapeEditor = nullptr;
    const int id = m_shapeEditorId;
    m_shapeEditorId = -1;
    const bool wasGrowing = m_shapeGrows;
    m_shapeGrows = false;
    editor->disconnect(this);
    editor->deleteLater();
    // (the words go in the shape they were typed in, whatever is picked by now: the click that ended the edit picked something else, or nothing, and that stays so)
    bool done = false;
    if (keep && changed && story && id >= 0 && m_objects && !m_objects->isDeleted(m_sheet, id)) {
        const int pickedNow = pickedObject();
        const jp::office::Theme &theme = m_objects->theme();
        const grid::ObjectBox shown = m_objects->layer()->boxNow(id);
        done = restyleObject(tr("Edit Text"), [&](QDomElement &el, grid::ObjectBox *box) {
            if (!setTextStory(el, story.get(), theme)) return false;
            if (grows) {
                putShapeSize(el, shown);
                *box = shown;
            } else {
                fitShapeToWords(m_objects.get(), el, box, true);
            }
            return true;
        }, false, id);
        if (pickedNow != id && m_objects->layer()->selectedId() != pickedNow) m_objects->layer()->select(pickedNow);
    }
    // (A shape that was made taller or shorter as the words were typed, and is not given the words, goes back to the size the workbook has it.)
    if (wasGrowing && !done && m_objects && id >= 0 && !m_objects->isDeleted(m_sheet, id)) m_objects->layer()->setAnchor(id, m_objects->anchorOf(m_sheet, id));
    m_view->setFocus(Qt::OtherFocusReason);
    m_view->viewport()->update();
}

// The look of the words being typed in a shape, on the ribbon's buttons and boxes (not the look of the cell under the shape).
void CrunchWindow::growShapeWithWords(bool force)
{
    if (!m_shapeEditor || !m_shapeGrows || m_growingShape || !m_shapeEditor->changed() || !m_objects || m_shapeEditorId < 0) return;
    // (The shape's size follows the words' height, so only a change of it is worth the work, unless the words are asked to be measured again.)
    const QSizeF size = m_shapeEditor->document()->size();
    if (size == m_shapeWordsSize && !force) return;
    m_shapeWordsSize = size;
    const int id = m_shapeEditorId;
    crunch::ObjectClip clip;
    if (!m_objects->copyElement(m_sheet, id, &clip, nullptr)) return;
    const QByteArray wrapped = "<w xmlns:xdr=\"" + kXdr.toUtf8() + "\" xmlns:a=\"" + kA.toUtf8() + "\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"" + clip.namespaces + ">" + clip.elementXml + "</w>";
    QDomDocument dom;
    if (!dom.setContent(wrapped, QDomDocument::ParseOption::UseNamespaceProcessing)) return;
    QDomElement sp = dom.documentElement().firstChildElement();
    // (The words as they are now, measured by the one measure that the finished edit sizes the shape by.)
    const std::unique_ptr<QTextDocument> words = m_shapeEditor->snapshot();
    if (!words || !setTextStory(sp, words.get(), m_objects->theme())) return;   // (no words: the editor is being taken down)
    m_growingShape = true;
    grid::ObjectBox box = m_objects->layer()->boxNow(id);
    if (fitShapeToWords(m_objects.get(), sp, &box, true)) {
        const DrawingAnchor was = m_objects->anchorOf(m_sheet, id);
        DrawingAnchor anchor = was;
        if (m_objects->layer()->anchorAtBox(box, was.kind, &anchor)) {
            anchor.editAs = was.editAs;
            m_objects->layer()->setAnchor(id, anchor);
            const QRect frame = m_objects->layer()->deviceRect(id, grid::Pane::Body);
            if (!frame.isEmpty()) m_shapeEditor->setFrame(frame);
        }
    }
    m_growingShape = false;
}

void CrunchWindow::reflectShapeEditor()
{
    if (!m_shapeEditor) return;
    const QTextCharFormat cf = m_shapeEditor->charFormat();
    auto check = [this](const char *id, bool on) {
        if (QAction *a = act(QString::fromLatin1(id))) a->setChecked(on);
    };
    check("fmt.bold", cf.fontWeight() >= QFont::DemiBold);
    check("fmt.italic", cf.fontItalic());
    check("fmt.underline", cf.underlineStyle() != QTextCharFormat::NoUnderline);
    const Qt::Alignment al = m_shapeEditor->textCursor().block().blockFormat().alignment() & Qt::AlignHorizontal_Mask;
    check("fmt.alignLeft", al == Qt::AlignLeft || al == 0 || al == Qt::AlignLeading);
    check("fmt.alignCenter", al == Qt::AlignHCenter);
    check("fmt.alignRight", al == Qt::AlignRight || al == Qt::AlignTrailing);
    const double size = m_shapeEditor->fontSizePt();
    QString family = cf.fontFamilies().toStringList().value(0);
    if (family.isEmpty()) family = m_shapeEditor->document()->defaultFont().family();
    for (const auto &c : m_fontCombos)
        if (c) c->setCurrentFamily(family);
    for (const auto &c : m_sizeCombos)
        if (c) c->setSize(size > 0 ? size : 11);
}

void CrunchWindow::focusText()
{
    if (m_shapeEditor) m_shapeEditor->setFocus(Qt::OtherFocusReason);
    else m_view->setFocus();
}

// Edit Text: the words in the shape or text box, how they sit, and their size and color.
qint64 CrunchWindow::shapeTextPairsForTest() { return g_pairsCompared.load(std::memory_order_relaxed); }

void CrunchWindow::editObjectText()
{
    const int id = pickedObject();
    if (id < 0 || !m_objects) return;
    const ObjectKind kind = m_objects->kindOf(m_sheet, id);
    if (kind != ObjectKind::Shape) {
        notice(tr("Edit Text"), tr("Text goes in a shape or a text box. Pick one first."));
        return;
    }
    if (editTextArtText()) return;
    // (a locked shape on a protected sheet keeps its words: nothing is asked, so nothing typed is thrown away)
    QString refusal;
    if (m_objects->lockedOf(m_sheet, id) && !m_session->allows(m_sheet, crunch::EditSession::Allow::Objects, &refusal)) {
        notice(tr("Edit Text"), refusal);
        return;
    }
    m_shapeTextRefused = false;
    if (!m_shapeTextAsker && beginShapeTextEdit(id)) return;   // (the words are typed in place, over the shape; a window with its own way of asking, as a test's, is asked)
    if (!m_shapeTextAsker && m_shapeTextRefused) return;   // (refused with a notice: the box is not opened on words that would be thrown away)
    ShapeTextChoices c;
    crunch::ObjectClip clip;
    if (m_objects->copyElement(m_sheet, id, &clip, nullptr)) {
        const QByteArray wrapped = "<w xmlns:xdr=\"" + kXdr.toUtf8() + "\" xmlns:a=\"" + kA.toUtf8() + "\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"" + clip.namespaces
                                   + ">" + clip.elementXml + "</w>";
        QDomDocument doc;
        if (doc.setContent(wrapped, QDomDocument::ParseOption::UseNamespaceProcessing)) {
            c = choicesOf(doc.documentElement().firstChildElement());
        }
    }
    const ShapeTextChoices shown = c;
    if (m_shapeTextAsker) {
        if (!m_shapeTextAsker(&c)) return;
    } else {
        QDialog dialog(this);
        dialog.setWindowTitle(tr("Edit Text"));
        auto *layout = new QVBoxLayout(&dialog);
        auto *edit = new QPlainTextEdit(c.text, &dialog);
        edit->setObjectName(QStringLiteral("shapeText"));
        edit->setAccessibleName(tr("Text"));
        edit->setMinimumSize(320, 120);
        layout->addWidget(edit);
        auto *form = new QFormLayout;
        auto *horizontal = new QComboBox(&dialog);
        horizontal->addItems({tr("Left"), tr("Center"), tr("Right")});
        horizontal->setCurrentIndex(c.horizontal);
        horizontal->setAccessibleName(tr("Across"));
        form->addRow(tr("Across"), horizontal);
        auto *vertical = new QComboBox(&dialog);
        vertical->addItems({tr("Top"), tr("Middle"), tr("Bottom")});
        vertical->setCurrentIndex(c.vertical);
        vertical->setAccessibleName(tr("Up and down"));
        form->addRow(tr("Up and down"), vertical);
        auto *size = new QSpinBox(&dialog);
        size->setRange(1, 400);
        size->setValue(c.sizePoints);
        size->setSuffix(tr(" pt"));
        size->setAccessibleName(tr("Size"));
        form->addRow(tr("Size"), size);
        auto *bold = new QComboBox(&dialog);
        bold->addItems({tr("Regular"), tr("Bold")});
        bold->setCurrentIndex(c.bold ? 1 : 0);
        bold->setAccessibleName(tr("Weight"));
        form->addRow(tr("Weight"), bold);
        auto *wrap = new QComboBox(&dialog);
        wrap->addItems({tr("Wrap to the shape"), tr("One line")});
        wrap->setCurrentIndex(c.wrap ? 0 : 1);
        wrap->setAccessibleName(tr("Lines"));
        form->addRow(tr("Lines"), wrap);
        layout->addLayout(form);
        auto *buttons = new jp::ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
        layout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        const int sizeShown = size->value();
        if (dialog.exec() != QDialog::Accepted) return;
        // (the letters as they are: the plain text of the box has a common space for each one that does not break)
        c.text = edit->document()->toRawText();
        c.text.replace(QChar::ParagraphSeparator, QLatin1Char('\n')).replace(QChar::LineSeparator, QLatin1Char('\n'));
        c.horizontal = horizontal->currentIndex();
        c.vertical = vertical->currentIndex();
        if (size->value() != sizeShown) c.sizePoints = size->value();   // (a size the box can't show is not taken for a choice)
        c.bold = bold->currentIndex() == 1;
        c.wrap = wrap->currentIndex() == 0;
    }
    if (c == shown) return;   // (nothing was changed: no step, and a shape that shows a cell goes on showing it)
    setObjectText(c);
}

// The Selection Pane: the sheet's objects by name, the one in front first. Choosing a row picks the object; a row's box hides or shows it (a hidden object is not drawn, printed, or picked, and
// stays in the list); the buttons move it in front of or behind its neighbor (the shared pane, selectionpane.h; a sheet's objects have no renaming here, so the pane shows none).
// Hides or shows the objects (those that already are so are left): one step of Undo. A sheet that is protected keeps its locked objects as they are, and says so.
void CrunchWindow::setObjectsHidden(const std::vector<int> &ids, bool hidden)
{
    if (!m_objects || !m_session || m_edit.active || !editingAllowed()) return;
    std::vector<crunch::ObjectEdit> edits;
    for (const int id : ids) {
        if (m_objects->hiddenOf(m_sheet, id) == hidden) continue;
        crunch::ObjectEdit e;
        e.sheet = m_sheet;
        e.id = id;
        e.before = m_objects->stateOf(m_sheet, id);
        e.after = m_objects->stateWithHidden(m_sheet, id, hidden);
        edits.push_back(e);
    }
    if (edits.empty()) return;
    if (m_shapeEditor) endShapeTextEdit(true);
    const QString text = ids.size() > 1 ? (hidden ? tr("Hide All Objects") : tr("Show All Objects")) : (hidden ? tr("Hide Object") : tr("Show Object"));
    const crunch::EditSession::Outcome o = m_session->changeObjects(edits, text);
    if (!o.ok) notice(tr("Selection Pane"), o.problem);
    if (m_selectionPane) m_selectionPane->requestRefresh();
}

void CrunchWindow::showSelectionPane()
{
    if (!m_objects || !m_session) return;
    if (!m_selectionPane) {
        SelectionPane::Source src;
        src.rows = [this] {
            QVector<SelectionPane::Row> rows;
            if (!m_objects) return rows;
            const std::vector<int> ids = m_objects->idsOf(m_sheet);
            const int picked = pickedObject();
            for (int i = int(ids.size()) - 1; i >= 0; --i) rows.push_back({m_objects->nameOf(m_sheet, ids[size_t(i)]), !m_objects->hiddenOf(m_sheet, ids[size_t(i)]), ids[size_t(i)] == picked});
            return rows;
        };
        auto pickRow = [this](int r) {
            if (!m_objects) return;
            const std::vector<int> ids = m_objects->idsOf(m_sheet);
            const int at = int(ids.size()) - 1 - r;
            if (at >= 0 && at < int(ids.size())) m_objects->layer()->select(ids[size_t(at)]);
        };
        src.pick = pickRow;
        src.show = [this](int r, bool shown) {
            if (!m_objects || !m_session) return;
            const std::vector<int> ids = m_objects->idsOf(m_sheet);
            const int at = int(ids.size()) - 1 - r;
            if (at >= 0 && at < int(ids.size())) setObjectsHidden({ids[size_t(at)]}, !shown);
        };
        src.showAll = [this](bool shown) {
            if (m_objects && m_session) setObjectsHidden(m_objects->idsOf(m_sheet), !shown);
        };
        src.move = [this, pickRow](int from, int to) {
            pickRow(from);
            for (int step = std::abs(from - to); step > 0; --step) reorderObject(to < from ? 1 : -1);
        };
        auto *pane = new SelectionPane(this, src);
        m_selectionPane = pane;
        connect(m_objects->layer(), &jp::grid::ObjectLayer::selectionChanged, pane, [pane](int) { pane->refresh(); });
        connect(undoStack(), &QUndoStack::indexChanged, pane, [pane] { pane->requestRefresh(); });   // (a hide, a show, or their Undo)
    }
    m_selectionPane->refresh();
    m_selectionPane->show();
    m_selectionPane->raise();
}

// A look of the Shape Styles gallery for the picked shape: its fill, outline, and the shadow the look carries, as one step of Undo. Colors of the theme stay colors of the theme.
bool CrunchWindow::applyShapeStyle(int row, int slot)
{
    if (row < 0 || row >= kShapeStyleRows || slot < 0 || slot >= kShapeStyleSlots || pickedObject() < 0 || !m_session) return false;
    const ColorScheme colors = workbookColors();
    return restyleObject(tr("Shape Style"), [&](QDomElement &el, grid::ObjectBox *) {
        QDomElement spPr = spPrOf(el);
        if (spPr.isNull() || el.localName() != QLatin1String("sp")) return false;
        QDomDocument doc = spPr.ownerDocument();
        const QDomElement geometry = childNamed(spPr, QStringLiteral("prstGeom"));
        const ShapeStyleEdit edit = shapeStyleEdit(row, slot, geometry.attribute(QStringLiteral("prst")) == QLatin1String("line") ? StyledItem::Line : StyledItem::Shape);
        if (edit.fill) {
            const Fill &fill = edit.fillValue;
            if (fill.type == Fill::Gradient) {
                double turn = std::fmod(fill.angle, 360.0);
                if (turn < 0) turn += 360;
                const QByteArray xml = "<a:gradFill rotWithShape=\"1\"><a:gsLst><a:gs pos=\"0\">" + colorElementText(objectColorText(fill.color)) + "</a:gs><a:gs pos=\"100000\">" + colorElementText(objectColorText(fill.color2)) +
                                       "</a:gs></a:gsLst><a:lin ang=\"" + QByteArray::number(qint64(std::llround(turn * 60000.0)) % 21600000) + "\" scaled=\"0\"/></a:gradFill>";
                removeFills(spPr, true);
                putElements(spPr, {"gradFill"}, xml, {"xfrm", "custGeom", "prstGeom"});
            } else {
                setFill(el, fill.isNone() ? QString() : objectColorText(fill.color));
            }
        }
        if (edit.outline) {
            // (The outline keeps its dash and what else it has, and the transparency of its color; the look gives the color, and a shape the weight and compound.)
            QString alpha;
            if (const QDomElement oldLn = childNamed(spPr, QStringLiteral("ln")); !oldLn.isNull())
                if (const QDomElement oldFill = childNamed(oldLn, QStringLiteral("solidFill")); !oldFill.isNull())
                    alpha = childNamed(oldFill.firstChildElement(), QStringLiteral("alpha")).attribute(QStringLiteral("val"));
            setLine(el, edit.outlineNone ? QString() : objectColorText(edit.outlineColor), edit.outlineNone, edit.outlineShape && !edit.outlineNone ? edit.outlineWidth : 0, QString());
            if (QDomElement ln = childNamed(spPr, QStringLiteral("ln")); !ln.isNull()) {
                if (edit.outlineShape && !edit.outlineNone) {
                    if (edit.compound == Stroke::Double) ln.setAttribute(QStringLiteral("cmpd"), QStringLiteral("dbl"));
                    else ln.removeAttribute(QStringLiteral("cmpd"));
                }
                if (QDomElement color = childNamed(ln, QStringLiteral("solidFill")).firstChildElement(); !color.isNull() && !alpha.isEmpty()) {
                    QDomElement a = newA(doc, "alpha");
                    a.setAttribute(QStringLiteral("val"), alpha);
                    color.appendChild(a);
                }
            }
        }
        if (edit.shadow) {
            const Effects was = effectsOfPicture(spPr);
            Effects now = was;
            applyShapeStyleEdit(edit, nullptr, nullptr, &now);
            putEffects(spPr, now, was, colors);
        }
        return true;
    });
}

void CrunchWindow::enableShapeStyles(bool on)
{
    setProperty("shapeStylesOn", on);   // (a tab made later takes it from here)
    if (auto *g = findChild<Gallery *>(QStringLiteral("shapeStyles"))) g->setEnabled(on);
}

void CrunchWindow::createObjectFormatActions()
{
    mk("object.selectionPane", tr("Selection Pane"), "layers", QKeySequence(), [this] { showSelectionPane(); });
    m_opsActions << QStringLiteral("object.selectionPane");
    auto mkObject = [this](const char *id, const QString &text, const char *icon, const std::function<void()> &fn) { mk(QString::fromLatin1(id), text, icon, QKeySequence(), fn, false, false); };
    mkObject("object.compress", tr("Compress Pictures…"), "minimize-2", [this] { compressPicturesDialog(); });
    mkObject("object.changePicture", tr("Change Picture…"), "image-up", [this] {
        const QString dir = Settings::get().value(QStringLiteral("dirs/pictures"), QStandardPaths::writableLocation(QStandardPaths::PicturesLocation)).toString();
        const QString path = QFileDialog::getOpenFileName(this, tr("Change Picture"), dir, tr("Pictures (*.png *.jpg *.jpeg *.gif *.bmp *.tif *.tiff *.webp *.svg *.wmf *.emf)") + QStringLiteral(";;") + tr("All Files (*)"));
        if (path.isEmpty()) return;
        Settings::get().setValue(QStringLiteral("dirs/pictures"), QFileInfo(path).absolutePath());
        changePictureFromFile(path);
    });
    mkObject("object.changePictureClipboard", tr("From Clipboard"), "clipboard-paste", [this] { changePictureFromClipboard(); });
    jp::watchClipboard(this, [this] { updateChartState(); });
    mkObject("object.resetPicture", tr("Reset Picture"), "rotate-ccw", [this] { resetPicture(false); });
    mkObject("object.resetPictureSize", tr("Reset Picture & Size"), "rotate-ccw", [this] { resetPicture(true); });
    mkObject("object.editText", tr("Edit Text…"), "text-cursor-input", [this] { editObjectText(); });
    mkObject("object.textOptions", tr("Text Options…"), "sliders-horizontal", [this] { editTextOptions(); });
    {
        static const std::pair<const char *, TextDirection> directions[] = {{"object.dir.horz", TextDirection::Horizontal}, {"object.dir.r90", TextDirection::Rotate90}, {"object.dir.r270", TextDirection::Rotate270}};
        for (const auto &d : directions) {
            const TextDirection direction = d.second;
            mk(QString::fromLatin1(d.first), textDirectionName(direction), direction == TextDirection::Horizontal ? "text" : "rotate-cw", QKeySequence(), [this, direction] { setTextBoxDirection(direction); }, true, false);
        }
    }
    mkObject("object.rotateRight", tr("Rotate Right 90°"), "rotate-cw", [this] { rotateObject(1, false, false); });
    mkObject("object.rotateLeft", tr("Rotate Left 90°"), "rotate-ccw", [this] { rotateObject(-1, false, false); });
    mkObject("object.flipH", tr("Flip Horizontal"), "flip-horizontal", [this] { rotateObject(0, true, false); });
    mkObject("object.flipV", tr("Flip Vertical"), "flip-vertical", [this] { rotateObject(0, false, true); });
    mkObject("object.cropDrag", tr("Crop With Handles"), "crop", [this] { startCropDrag(); });
    mkObject("object.cropSquare", tr("Square (1:1)"), "crop", [this] { cropObject(1, 1); });
    mkObject("object.crop43", tr("Landscape 4:3"), "crop", [this] { cropObject(4, 3); });
    mkObject("object.crop34", tr("Portrait 3:4"), "crop", [this] { cropObject(3, 4); });
    mkObject("object.crop169", tr("Wide 16:9"), "crop", [this] { cropObject(16, 9); });
    mkObject("object.crop916", tr("Tall 9:16"), "crop", [this] { cropObject(9, 16); });
    mkObject("object.cropFill", tr("Fill"), "expand", [this] { fillOrFitObject(true); });
    mkObject("object.cropFit", tr("Fit"), "shrink", [this] { fillOrFitObject(false); });
    mkObject("object.cropReset", tr("Show the Whole Picture"), "crop", [this] { cropObject(0, 0); });
    createTextArtActions();
}

void CrunchWindow::objectFormatRibbonParts(RibbonParts &parts)
{
    auto fillButton = [this](const char *name, const QString &tip, const QString &none, bool fill) {
        auto *b = new ColorButton(QStringLiteral("paint-bucket"), tip, true, none);
        b->setObjectName(QString::fromLatin1(name));
        b->setCurrent(ColorRef::rgb(fill ? QColor(0xBD, 0xD7, 0xEE) : QColor(0x2E, 0x75, 0xB6)));
        connect(b, &ColorButton::colorPicked, this, [this, b, fill](const ColorRef &c) {
            b->setCurrent(c);
            if (fill) setObjectFill(c);
            else setObjectOutline(c);
        });
        return b;
    };
    parts.widgets[QStringLiteral("shapeFill")] = [fillButton]() -> QWidget * { return fillButton("object.fillColor", CrunchWindow::tr("Shape Fill"), CrunchWindow::tr("No Fill"), true); };
    parts.widgets[QStringLiteral("cropToShapeButton")] = [this]() -> QWidget * { return cropToShapeButton([this](const QString &id) { cropObjectToShape(id); }, QStringLiteral("cropToShapeButton")); };
    parts.widgets[QStringLiteral("pictureBorder")] = [fillButton]() -> QWidget * { return fillButton("object.pictureBorder", CrunchWindow::tr("Picture Border"), CrunchWindow::tr("No Outline"), false); };
    parts.widgets[QStringLiteral("shapeOutline")] = [fillButton]() -> QWidget * { return fillButton("object.outlineColor", CrunchWindow::tr("Shape Outline"), CrunchWindow::tr("No Outline"), false); };
    parts.widgets[QStringLiteral("shapeStyles")] = [this]() -> QWidget * {
        auto *gal = makeShapeStyleGallery([this] { return workbookColors(); }, [this](int row, int slot) { applyShapeStyle(row, slot); });
        gal->setEnabled(property("shapeStylesOn").toBool());
        return gal;
    };
    parts.widgets[QStringLiteral("pictureStyleGallery")] = [this]() -> QWidget * {
        auto *gal = new Gallery(QSize(60, 46), 6);
        gal->setObjectName(QStringLiteral("pictureStyleGallery"));
        gal->setTitle(tr("Picture Styles"));
        gal->setItemsProvider([this] { return pictureStyleItems(workbookColors()); });
        gal->setDrawnWith([this] { return schemeKey(workbookColors()); });
        connect(gal, &Gallery::activated, this, [this](const QString &id) { applyPictureStyle(id.toInt()); });
        return gal;
    };
    parts.menus[QStringLiteral("pictureEffects")] = [this](QWidget *owner) {
        auto *menu = new QMenu(owner);
        menu->setObjectName(QStringLiteral("pictureEffectsMenu"));
        fillPictureEffectsMenu(menu, [this](const QString &, const EffectChange &change) { setPictureEffects(change); });
        return menu;
    };
    parts.menus[QStringLiteral("shapeEffects")] = [this](QWidget *owner) {
        auto *menu = new QMenu(owner);
        menu->setObjectName(QStringLiteral("shapeEffectsMenu"));
        fillShapeEffectsMenu(menu, true, [this](const QString &, const EffectChange &change) { setShapeEffects(change); });
        return menu;
    };
    parts.menus[QStringLiteral("outlineStyle")] = [this](QWidget *owner) {
        auto *menu = new QMenu(owner);
        menu->setObjectName(QStringLiteral("outlineStyleMenu"));
        QMenu *weights = menu->addMenu(tr("Weight"));
        for (const double w : {0.5, 1.0, 1.5, 2.25, 3.0, 4.5, 6.0}) {
            QAction *a = weights->addAction(tr("%1 pt").arg(QLocale().toString(w)));
            connect(a, &QAction::triggered, this, [this, w] { setObjectOutlineStyle(w, QString()); });
        }
        QMenu *dashes = menu->addMenu(tr("Dashes"));
        const struct {
            const char *name;
            const char *value;
        } kinds[] = {{QT_TR_NOOP("Solid"), "solid"}, {QT_TR_NOOP("Dashed"), "dash"}, {QT_TR_NOOP("Dotted"), "sysDot"}};
        for (const auto &k : kinds) {
            QAction *a = dashes->addAction(tr(k.name));
            const QString value = QString::fromLatin1(k.value);
            connect(a, &QAction::triggered, this, [this, value] { setObjectOutlineStyle(0, value); });
        }
        return menu;
    };
    textArtRibbonParts(parts);
    parts.colors[QStringLiteral("pictureFormat")] = QColor(0x8A, 0x4B, 0x08);
    parts.colors[QStringLiteral("shapeFormat")] = QColor(0x6B, 0x2D, 0x8E);
}

} // namespace jp
