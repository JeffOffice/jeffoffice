// Putting changed cells into a sheet's XML without disturbing the rest of it: the XML is streamed through, every byte is passed on as it was, except in the rows that have a change,
// where the cells that changed are written anew and the others are copied. A shared formula whose first cell was changed is written out for the cells that shared it, so no cell
// loses its formula. See xlsxsave.h.

#include "office/xml.h"
#include "sheet/cellref.h"
#include "sheet/xlsxbase.h"
#include "sheet/xlsxsave.h"
#include "sheet/xmlscan.h"

#include <QCoreApplication>
#include <QHash>
#include <QIODevice>
#include <QRegularExpression>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <list>
#include <set>
#include <unordered_map>

namespace jp::office::sheet {

namespace {

using xmlscan::Tag;

constexpr qsizetype kChunk = 1 << 20;


// ---- a cell, as the file writes it

QByteArray numberText(double v)
{
    if (!std::isfinite(v)) return QByteArray("0");
    if (v == std::floor(v) && std::fabs(v) < 1e15) return QByteArray::number(qlonglong(v));
    for (int digits = 15; digits <= 17; ++digits) {
        const QByteArray text = QByteArray::number(v, 'g', digits);
        if (text.toDouble() == v || digits == 17) return text;
    }
    return QByteArray::number(v, 'g', 17);
}

bool needsPreserve(const QString &text)
{
    return text.isEmpty() ? false : (text.front().isSpace() || text.back().isSpace() || text.contains(QLatin1Char('\n')) || text.contains(QLatin1Char('\t')) || text.contains(QLatin1String("  ")));
}

// The type attribute and the content of the value of a cell (what follows the formula): the attribute with its leading space, or nothing for a number.
struct ValueXml {
    QByteArray type;      // ` t="b"` ...
    QByteArray content;   // `<v>1</v>` or `<is>...</is>`; empty for none
};

ValueXml valueXml(const SavedValue &v, bool formula, bool hasShared, const QByteArray &p)
{
    const QByteArray vo = "<" + p + "v>", vc = "</" + p + "v>";
    ValueXml x;
    switch (v.kind) {
    case SavedValue::Kind::Empty:
        if (formula) x.content = vo + "0" + vc;
        break;
    case SavedValue::Kind::Number: x.content = vo + numberText(v.number) + vc; break;
    case SavedValue::Kind::Bool:
        x.type = " t=\"b\"";
        x.content = vo + (v.number != 0 ? "1" : "0") + vc;
        break;
    case SavedValue::Kind::Error:
        x.type = " t=\"e\"";
        x.content = vo + errorText(CellError(int(v.number))).toUtf8() + vc;
        break;
    case SavedValue::Kind::Text:
        if (formula) {
            x.type = " t=\"str\"";
            x.content = vo + xmlscan::escapeText(v.text) + vc;
        } else if (v.sharedString >= 0 && hasShared) {
            x.type = " t=\"s\"";
            x.content = vo + QByteArray::number(v.sharedString) + vc;
        } else if (!v.richRuns.isEmpty() && p.isEmpty()) {   // (a sheet whose elements have a prefix has the text written plain)
            x.type = " t=\"inlineStr\"";
            x.content = "<is>" + richRunsXml(v.text, v.richRuns, v.richFonts) + "</is>";
        } else {
            x.type = " t=\"inlineStr\"";
            x.content = "<" + p + "is><" + p + "t" + (needsPreserve(v.text) ? " xml:space=\"preserve\"" : "") + ">" + xmlscan::escapeText(v.text) + "</" + p + "t></" + p + "is>";
        }
        break;
    }
    return x;
}

QByteArray addressOf(quint32 row, quint32 col) { return columnName(col).toLatin1() + QByteArray::number(qulonglong(row) + 1); }

// A cell the person changed: nothing at all when it holds nothing and has no format of its own.
QByteArray cellXml(const QByteArray &prefix, const SavedCell &c, bool hasShared)
{
    const bool empty = !c.isFormula && c.value.kind == SavedValue::Kind::Empty;
    if (empty && c.style == 0) return {};
    QByteArray out = "<" + prefix + "c r=\"" + addressOf(c.row, c.col) + "\"";
    if (c.style != 0) out += " s=\"" + QByteArray::number(c.style) + "\"";
    if (empty) return out + "/>";
    const ValueXml v = valueXml(c.value, c.isFormula, hasShared, prefix);
    out += v.type;
    if (c.isFormula && c.dynamic && c.cm > 0 && !c.arrayRef.isEmpty()) out += " cm=\"" + QByteArray::number(c.cm) + "\"";
    out += ">";
    if (c.isFormula) {
        QString f = c.formula;
        if (f.startsWith(QLatin1Char('='))) f.remove(0, 1);
        out += "<" + prefix + "f" + (c.arrayRef.isEmpty() ? QByteArray() : " t=\"array\" ref=\"" + c.arrayRef.toLatin1() + "\"") + ">" + xmlscan::escapeText(f) + "</" + prefix + "f>";
        if (c.hasResult) out += v.content;
    } else {
        out += v.content;
    }
    return out + "</" + prefix + "c>";
}

// ---- reading the cells of the old XML

// Where the first child element with the name is in a cell's bytes: [start, end).
bool findChild(QByteArrayView cell, qsizetype from, QByteArrayView local, qsizetype *start, qsizetype *end)
{
    Tag t;
    int depth = 0;
    qsizetype pos = from;
    while (xmlscan::nextTag(cell, pos, &t)) {
        pos = t.end;
        if (t.closing) {
            if (--depth < 0) return false;
            continue;
        }
        if (depth == 0 && t.local == local) {
            *start = t.start;
            if (t.selfClosing) {
                *end = t.end;
                return true;
            }
            Tag close;
            qsizetype p = t.end;
            while (xmlscan::nextTag(cell, p, &close)) {
                p = close.end;
                if (close.closing && close.local == local) {
                    *end = close.end;
                    return true;
                }
            }
            return false;
        }
        if (!t.selfClosing) ++depth;
    }
    return false;
}

struct SharedMaster {
    quint32 row = 0, col = 0;
    QString text;
};

struct Item {
    quint32 col = 0;
    const SavedCell *cell = nullptr;
    const SavedResult *result = nullptr;
};

struct RowEdits {
    quint32 row = 0;
    std::vector<Item> items;   // sorted by column
    const RowProps *props = nullptr;   // its height or that it is hidden, changed
};

// Sets an attribute in a tag's bytes (a start tag): its value replaced, or the attribute put in before the end of the tag.
void setAttr(QByteArray *tag, const char *name, const QByteArray &value)
{
    qsizetype vs = 0, ve = 0;
    if (xmlscan::attributeValue(*tag, name, &vs, &ve)) {
        tag->replace(vs, ve - vs, value);
        return;
    }
    qsizetype at = tag->size() - 1;   // the ">"
    if (at > 0 && (*tag)[at - 1] == '/') --at;
    tag->insert(at, QByteArray(" ") + name + "=\"" + value + "\"");
}

bool isSpaceByte(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

// Takes an attribute, and the white space before it, out of a tag's bytes.
void dropAttr(QByteArray *tag, const char *name)
{
    qsizetype vs = 0, ve = 0;
    if (!xmlscan::attributeValue(*tag, name, &vs, &ve)) return;
    qsizetype n = vs - 2;
    while (n >= 0 && isSpaceByte((*tag)[n])) --n;
    if (n >= 0 && (*tag)[n] == '=') --n;
    while (n >= 0 && isSpaceByte((*tag)[n])) --n;
    qsizetype nameStart = n;
    while (nameStart > 0 && !isSpaceByte((*tag)[nameStart - 1])) --nameStart;
    qsizetype a = nameStart;
    while (a > 0 && isSpaceByte((*tag)[a - 1])) --a;
    tag->remove(a, ve + 1 - a);
}

void setFlag(QByteArray *tag, const char *name, bool on)
{
    if (on) setAttr(tag, name, "1");
    else dropAttr(tag, name);
}

void applyRowProps(QByteArray *tag, const RowProps &p)
{
    if (p.height >= 0) setAttr(tag, "ht", numberText(p.height));
    setFlag(tag, "customHeight", p.customHeight && p.height >= 0);
    setFlag(tag, "hidden", p.hidden);
    if (p.styleKnown) {
        if (p.customFormat && p.style != 0) setAttr(tag, "s", QByteArray::number(p.style));
        else dropAttr(tag, "s");
        setFlag(tag, "customFormat", p.customFormat && p.style != 0);
    }
    if (p.outlineKnown) {
        if (p.outline > 0) setAttr(tag, "outlineLevel", QByteArray::number(int(p.outline)));
        else dropAttr(tag, "outlineLevel");
        setFlag(tag, "collapsed", p.collapsed);
    }
}

// The columns' element of a sheet's head (the bytes before sheetData) made from the runs of columns the sheet has: in place of the file's, or before sheetData if the file has none.
QByteArray columnsFromRuns(const QByteArray &head, const std::vector<ColumnSpan> &runs, const QByteArray &defaultPrefix)
{
    qsizetype colsStart = -1, colsEnd = -1;
    QByteArray prefix = defaultPrefix;
    Tag t;
    qsizetype pos = 0;
    while (xmlscan::nextTag(head, pos, &t)) {
        pos = t.end;
        if (t.closing || t.local != "cols") continue;
        colsStart = t.start;
        colsEnd = t.end;
        prefix = QByteArray(xmlscan::prefixOf(t.name));
        if (!t.selfClosing) {
            Tag inner;
            qsizetype p = t.end;
            while (xmlscan::nextTag(head, p, &inner)) {
                p = inner.end;
                if (inner.closing && inner.local == "cols") {
                    colsEnd = inner.end;
                    break;
                }
            }
        }
        break;
    }
    QByteArray out;
    if (!runs.empty()) {
        out = "<" + prefix + "cols>";
        for (const ColumnSpan &c : runs) {
            QByteArray tag = "<" + prefix + "col min=\"" + QByteArray::number(c.first + 1) + "\" max=\"" + QByteArray::number(c.last + 1) + "\"";
            if (c.width >= 0) tag += " width=\"" + numberText(c.width) + "\"";
            if (c.style != 0) tag += " style=\"" + QByteArray::number(c.style) + "\"";
            if (c.hidden) tag += " hidden=\"1\"";
            if (c.bestFit) tag += " bestFit=\"1\"";
            if (c.customWidth) tag += " customWidth=\"1\"";
            if (c.phonetic) tag += " phonetic=\"1\"";
            if (c.outline > 0) tag += " outlineLevel=\"" + QByteArray::number(int(c.outline)) + "\"";
            if (c.collapsed) tag += " collapsed=\"1\"";
            out += tag + "/>";
        }
        out += "</" + prefix + "cols>";
    }
    if (colsStart >= 0) return head.left(colsStart) + out + head.mid(colsEnd);
    return head + out;
}

// The head of a sheet with its `sheetFormatPr` made to say the sheet's default sizes: the file's element with those attributes changed (what else it says stays), or one made before the
// columns (or before the cells) if the file has none.
QByteArray formatFromChange(const QByteArray &head, const SheetFormat &f, const QByteArray &defaultPrefix, bool outlineLevels)
{
    Tag t;
    qsizetype pos = 0, found = -1, foundEnd = -1, colsAt = -1;
    QByteArray prefix = defaultPrefix;
    while (xmlscan::nextTag(head, pos, &t)) {
        pos = t.end;
        if (t.closing) continue;
        if (t.local == "sheetFormatPr" && found < 0) {
            found = t.start;
            foundEnd = t.end;
            prefix = QByteArray(xmlscan::prefixOf(t.name));
        } else if (t.local == "cols" && colsAt < 0) {
            colsAt = t.start;
        }
    }
    auto apply = [&](QByteArray *tag) {
        setAttr(tag, "defaultRowHeight", numberText(f.defaultRowHeight));
        setFlag(tag, "customHeight", f.customHeight);
        if (f.defaultColWidth > 0) setAttr(tag, "defaultColWidth", numberText(f.defaultColWidth));
        else dropAttr(tag, "defaultColWidth");
        // (the deepest levels of the outline, when the change says them: the buttons in the margins show that many)
        if (outlineLevels) {
            if (f.outlineLevelRow > 0) setAttr(tag, "outlineLevelRow", QByteArray::number(f.outlineLevelRow));
            else dropAttr(tag, "outlineLevelRow");
            if (f.outlineLevelCol > 0) setAttr(tag, "outlineLevelCol", QByteArray::number(f.outlineLevelCol));
            else dropAttr(tag, "outlineLevelCol");
        }
    };
    if (found >= 0) {
        QByteArray tag = head.mid(found, foundEnd - found);
        apply(&tag);
        return head.left(found) + tag + head.mid(foundEnd);
    }
    QByteArray tag = "<" + prefix + "sheetFormatPr baseColWidth=\"" + QByteArray::number(f.baseColWidth) + "\"/>";
    apply(&tag);
    const qsizetype at = colsAt >= 0 ? colsAt : head.size();
    return head.left(at) + tag + head.mid(at);
}

// The head of a sheet with the color of its tab made: the file's `tabColor` replaced (or taken out, for no color), or one put first in `sheetPr` (which is made, first in the sheet, if the
// file has none).
QByteArray tabColorFromChange(const QByteArray &head, const ColorSpec &color, const QByteArray &defaultPrefix)
{
    Tag t;
    qsizetype pos = 0, rootEnd = -1, sheetPrStart = -1, sheetPrEnd = -1, closeStart = -1, closeEnd = -1, tabStart = -1, tabEnd = -1;
    bool sheetPrSelf = false;
    QByteArray prefix = defaultPrefix;
    int depth = 0;
    while (xmlscan::nextTag(head, pos, &t)) {
        pos = t.end;
        if (rootEnd < 0 && !t.closing) {
            rootEnd = t.end;
            prefix = QByteArray(xmlscan::prefixOf(t.name));
            if (t.selfClosing) break;
            continue;
        }
        if (t.closing) {
            --depth;
            if (sheetPrStart >= 0 && closeStart < 0 && t.local == "sheetPr") {
                closeStart = t.start;
                closeEnd = t.end;
            }
            continue;
        }
        if (t.local == "sheetPr" && sheetPrStart < 0) {
            sheetPrStart = t.start;
            sheetPrEnd = t.end;
            sheetPrSelf = t.selfClosing;
        } else if (t.local == "tabColor" && sheetPrStart >= 0 && closeStart < 0 && tabStart < 0) {
            tabStart = t.start;
            tabEnd = t.end;
        }
        if (!t.selfClosing) ++depth;
        if (t.local == "sheetData") break;
    }
    if (rootEnd < 0) return head;
    QByteArray element = colorXml("tabColor", color);
    if (!element.isEmpty() && !prefix.isEmpty()) element.replace("<tabColor", "<" + prefix + "tabColor");
    if (sheetPrStart < 0) {
        if (element.isEmpty()) return head;
        return head.left(rootEnd) + "<" + prefix + "sheetPr>" + element + "</" + prefix + "sheetPr>" + head.mid(rootEnd);
    }
    if (sheetPrSelf) {
        if (element.isEmpty()) return head;
        QByteArray open = head.mid(sheetPrStart, sheetPrEnd - sheetPrStart);
        open.chop(2);
        while (!open.isEmpty() && isSpaceByte(open.back())) open.chop(1);
        return head.left(sheetPrStart) + open + ">" + element + "</" + prefix + "sheetPr>" + head.mid(sheetPrEnd);
    }
    if (tabStart >= 0) return head.left(tabStart) + element + head.mid(tabEnd);
    if (element.isEmpty()) return head;
    return head.left(sheetPrEnd) + element + head.mid(sheetPrEnd);
}

// The head of a sheet with the places of its outline's summary lines (`summaryBelow` and `summaryRight` of `outlinePr`) said: the attributes of the file's element set (a head that already
// says so is not touched), or the element put in `sheetPr` after the tab color (which is made, first in the sheet, if the file has none).
QByteArray outlinePrFromChange(const QByteArray &head, bool below, bool right, bool applyStyles, const QByteArray &defaultPrefix)
{
    Tag t;
    qsizetype pos = 0, rootEnd = -1, sheetPrStart = -1, sheetPrEnd = -1, outStart = -1, outEnd = -1, tabEnd = -1;
    bool sheetPrSelf = false, inPr = false, firstPr = false;
    int depth = 0;
    QByteArray prefix = defaultPrefix;
    // (the reader takes every `outlinePr` that is a child of a `sheetPr`, the last one saying: that is the one to change; the element is made only if the file has none)
    while (xmlscan::nextTag(head, pos, &t)) {
        pos = t.end;
        if (t.closing) {
            if (depth == 2 && t.local == "sheetPr") inPr = false;
            --depth;
            continue;
        }
        ++depth;
        if (depth == 1) {
            rootEnd = t.end;
            prefix = QByteArray(xmlscan::prefixOf(t.name));
            if (t.selfClosing) break;
        } else if (depth == 2 && t.local == "sheetPr") {
            inPr = true;
            firstPr = sheetPrStart < 0;
            if (firstPr) {
                sheetPrStart = t.start;
                sheetPrEnd = t.end;
                sheetPrSelf = t.selfClosing;
            }
        } else if (depth == 3 && inPr && t.local == "outlinePr") {
            outStart = t.start;
            outEnd = t.end;
        } else if (depth == 3 && inPr && firstPr && !sheetPrSelf && t.local == "tabColor" && tabEnd < 0) {
            tabEnd = t.end;
        } else if (depth == 2 && t.local == "sheetData") {
            break;
        }
        if (t.selfClosing) {
            if (depth == 2 && t.local == "sheetPr") inPr = false;
            --depth;
        }
    }
    if (rootEnd < 0) return head;
    if (outStart >= 0) {
        QByteArray tag = head.mid(outStart, outEnd - outStart);
        qsizetype vs = 0, ve = 0;
        auto says = [&](const char *name) {
            if (!xmlscan::attributeValue(tag, name, &vs, &ve)) return true;   // (not said: the default, which is yes)
            const QString v = QString::fromUtf8(tag.mid(vs, ve - vs)).trimmed();
            return v.isEmpty() || jp::office::parseBool(v);   // (as the reader takes it)
        };
        auto styled = [&] {
            if (!xmlscan::attributeValue(tag, "applyStyles", &vs, &ve)) return false;   // (not said: no)
            return jp::office::parseBool(QString::fromUtf8(tag.mid(vs, ve - vs)).trimmed());
        };
        if (says("summaryBelow") == below && says("summaryRight") == right && styled() == applyStyles) return head;
        if (styled() != applyStyles) setAttr(&tag, "applyStyles", applyStyles ? "1" : "0");   // (an element that does not say it is not made to)
        setAttr(&tag, "summaryBelow", below ? "1" : "0");
        setAttr(&tag, "summaryRight", right ? "1" : "0");
        return head.left(outStart) + tag + head.mid(outEnd);
    }
    QByteArray element = "<" + prefix + "outlinePr summaryBelow=\"" + (below ? "1" : "0") + "\" summaryRight=\"" + (right ? "1" : "0") + "\"" + (applyStyles ? " applyStyles=\"1\"" : "") + "/>";
    if (sheetPrStart < 0) return head.left(rootEnd) + "<" + prefix + "sheetPr>" + element + "</" + prefix + "sheetPr>" + head.mid(rootEnd);
    if (sheetPrSelf) {
        QByteArray open = head.mid(sheetPrStart, sheetPrEnd - sheetPrStart);
        open.chop(2);
        while (!open.isEmpty() && isSpaceByte(open.back())) open.chop(1);
        return head.left(sheetPrStart) + open + ">" + element + "</" + prefix + "sheetPr>" + head.mid(sheetPrEnd);
    }
    const qsizetype at = tabEnd >= 0 ? tabEnd : sheetPrEnd;
    return head.left(at) + element + head.mid(at);
}

// The head of a sheet with its first view said to be the one that is open (`tabSelected`), or not: the attribute put on or taken off the first `sheetView`; for a sheet that is to be
// open and has no view, one made before the sizes of its columns (or before the cells).
QByteArray tabSelectedFromChange(const QByteArray &head, bool selected, const QByteArray &defaultPrefix)
{
    Tag t;
    qsizetype pos = 0, viewAt = -1, viewEnd = -1, insertAt = -1;
    QByteArray prefix = defaultPrefix;
    bool first = true;
    while (xmlscan::nextTag(head, pos, &t)) {
        pos = t.end;
        if (t.closing) continue;
        if (first) {
            first = false;
            prefix = QByteArray(xmlscan::prefixOf(t.name));
            continue;
        }
        if (t.local == "sheetView" && viewAt < 0) {
            viewAt = t.start;
            viewEnd = t.end;
        } else if ((t.local == "sheetFormatPr" || t.local == "cols" || t.local == "sheetData") && insertAt < 0) {
            insertAt = t.start;
        }
    }
    if (viewAt >= 0) {
        QByteArray tag = head.mid(viewAt, viewEnd - viewAt);
        setFlag(&tag, "tabSelected", selected);
        return head.left(viewAt) + tag + head.mid(viewEnd);
    }
    if (!selected) return head;
    const qsizetype at = insertAt >= 0 ? insertAt : head.size();
    return head.left(at) + "<" + prefix + "sheetViews><" + prefix + "sheetView tabSelected=\"1\" workbookViewId=\"0\"/></" + prefix + "sheetViews>" + head.mid(at);
}

// The head of a sheet with its first view shown as `kind` says (0 normal: the `view` attribute is taken off; 1 the page breaks: pageBreakPreview; 2 the pages: pageLayout) at `zoom` percent
// (0: the file's zoom stays): the zoom is put in as the zoom of that kind of view too. A sheet with no view is given one before the sizes of its columns (or before the cells).
QByteArray viewKindFromChange(const QByteArray &head, int kind, int zoom, int normalZoom, const QByteArray &defaultPrefix)
{
    Tag t;
    qsizetype pos = 0, viewAt = -1, viewEnd = -1, insertAt = -1;
    QByteArray prefix = defaultPrefix;
    bool first = true;
    while (xmlscan::nextTag(head, pos, &t)) {
        pos = t.end;
        if (t.closing) continue;
        if (first) {
            first = false;
            prefix = QByteArray(xmlscan::prefixOf(t.name));
            continue;
        }
        if (t.local == "sheetView" && viewAt < 0) {
            viewAt = t.start;
            viewEnd = t.end;
        } else if ((t.local == "sheetFormatPr" || t.local == "cols" || t.local == "sheetData") && insertAt < 0) {
            insertAt = t.start;
        }
    }
    auto apply = [&](QByteArray *tag) {
        if (kind == 1) setAttr(tag, "view", "pageBreakPreview");
        else if (kind == 2) setAttr(tag, "view", "pageLayout");
        else dropAttr(tag, "view");
        if (zoom > 0) {
            setAttr(tag, "zoomScale", QByteArray::number(zoom));
            if (kind == 0) setAttr(tag, "zoomScaleNormal", QByteArray::number(zoom));
            else setAttr(tag, kind == 1 ? "zoomScaleSheetLayoutView" : "zoomScalePageLayoutView", QByteArray::number(zoom));
        }
        // (the zoom of the cells as they are is its own, whichever view is shown)
        if (normalZoom > 0 && kind != 0) setAttr(tag, "zoomScaleNormal", QByteArray::number(normalZoom));
    };
    if (viewAt >= 0) {
        QByteArray tag = head.mid(viewAt, viewEnd - viewAt);
        apply(&tag);
        return head.left(viewAt) + tag + head.mid(viewEnd);
    }
    if (kind == 0 && (zoom <= 0 || zoom == 100)) return head;
    QByteArray tag = "<" + prefix + "sheetView workbookViewId=\"0\"/>";
    apply(&tag);
    const qsizetype at = insertAt >= 0 ? insertAt : head.size();
    return head.left(at) + "<" + prefix + "sheetViews>" + tag + "</" + prefix + "sheetViews>" + head.mid(at);
}

// The head of a sheet without the selection a pivot table keeps in its view (`pivotSelection`): it points at lines and items of the table as it was, and the original program refuses a
// sheet whose selection lies outside the table that is there now. (Only the view of the table is lost; the program makes it again.)
QByteArray withoutPivotSelections(const QByteArray &head)
{
    QByteArray out = head;
    for (;;) {
        qsizetype at = -1;
        Tag t;
        qsizetype pos = 0;
        while (xmlscan::nextTag(out, pos, &t)) {
            pos = t.end;
            if (!t.closing && t.local == "pivotSelection") {
                at = t.start;
                break;
            }
        }
        if (at < 0) return out;
        qsizetype end = t.end;
        if (!t.selfClosing) {
            int depth = 1;
            Tag c;
            qsizetype p = t.end;
            while (depth > 0 && xmlscan::nextTag(out, p, &c)) {
                p = c.end;
                if (c.local != "pivotSelection") continue;
                if (c.closing) --depth;
                else if (!c.selfClosing) ++depth;
                end = c.end;
            }
        }
        out.remove(at, end - at);
    }
}

// The head of a sheet with the panes of its first view made from `v` (frozen or not, and the cell the cursor is on): the view's `pane` and `selection` elements are put in place of the
// file's (what else the view holds, such as the selection of a pivot table, stays as it is), and its `topLeftCell` is where the held part begins. A sheet with no view is given one.
QByteArray paneFromChange(const QByteArray &head, const SheetView &v, const QByteArray &defaultPrefix)
{
    Tag t;
    qsizetype pos = 0, viewAt = -1, viewTagEnd = -1, viewEnd = -1, closeAt = -1, insertAt = -1;
    bool selfClosing = false;
    QByteArray prefix = defaultPrefix;
    bool first = true;
    while (xmlscan::nextTag(head, pos, &t)) {
        pos = t.end;
        if (t.closing) continue;
        if (first) {
            first = false;
            prefix = QByteArray(xmlscan::prefixOf(t.name));
            continue;
        }
        if (t.local == "sheetView" && viewAt < 0) {
            viewAt = t.start;
            viewTagEnd = t.end;
            selfClosing = t.selfClosing;
            break;
        }
        if ((t.local == "sheetFormatPr" || t.local == "cols" || t.local == "sheetData") && insertAt < 0) insertAt = t.start;
    }
    QByteArray others;
    if (viewAt >= 0 && !selfClosing) {
        qsizetype p = viewTagEnd, childStart = -1;
        QByteArray childName;
        int depth = 0;
        auto finish = [&](qsizetype end) {
            if (childName != "pane" && childName != "selection") others += head.mid(childStart, end - childStart);
            childStart = -1;
        };
        Tag c;
        while (xmlscan::nextTag(head, p, &c)) {
            p = c.end;
            if (c.closing) {
                if (depth == 0) {
                    closeAt = c.start;
                    viewEnd = c.end;
                    break;
                }
                if (--depth == 0) finish(c.end);
                continue;
            }
            if (depth == 0) {
                childStart = c.start;
                childName = QByteArray(c.local);
                if (c.selfClosing) finish(c.end);
                else depth = 1;
            } else if (!c.selfClosing) {
                ++depth;
            }
        }
        if (viewEnd < 0) return head;   // (a view never closed: left as it is)
    }
    const bool frozen = v.frozen && (v.frozenRows || v.frozenCols);
    const bool split = !frozen && v.split && (v.splitX || v.splitY);
    auto cell = [](quint32 r, quint32 c) { return cellName(r, c).toLatin1(); };
    auto sel = [&](const QByteArray &pane, const QByteArray &at) {
        QByteArray e = "<" + prefix + "selection";
        if (!pane.isEmpty()) e += " pane=\"" + pane + "\"";
        return e + " activeCell=\"" + at + "\" sqref=\"" + at + "\"/>";
    };
    QByteArray inner;
    if (split) {
        const QByteArray active = v.splitX && v.splitY ? "bottomRight" : v.splitY ? "bottomLeft" : "topRight";
        inner += "<" + prefix + "pane";
        if (v.splitX) inner += " xSplit=\"" + QByteArray::number(v.splitX) + "\"";
        if (v.splitY) inner += " ySplit=\"" + QByteArray::number(v.splitY) + "\"";
        inner += " topLeftCell=\"" + cell(v.paneRow, v.paneCol) + "\" activePane=\"" + active + "\" state=\"split\"/>";
        if (v.splitX && v.splitY) {
            inner += sel("topRight", cell(v.topRow, v.paneCol));
            inner += sel("bottomLeft", cell(v.paneRow, v.leftCol));
        }
        inner += sel(active, cell(v.activeRow, v.activeCol));
    } else if (frozen) {
        const QByteArray active = v.frozenRows && v.frozenCols ? "bottomRight" : v.frozenRows ? "bottomLeft" : "topRight";
        inner += "<" + prefix + "pane";
        if (v.frozenCols) inner += " xSplit=\"" + QByteArray::number(v.frozenCols) + "\"";
        if (v.frozenRows) inner += " ySplit=\"" + QByteArray::number(v.frozenRows) + "\"";
        inner += " topLeftCell=\"" + cell(v.paneRow, v.paneCol) + "\" activePane=\"" + active + "\" state=\"frozen\"/>";
        if (v.frozenRows && v.frozenCols) {
            inner += sel("topRight", cell(v.topRow, v.paneCol));
            inner += sel("bottomLeft", cell(v.paneRow, v.leftCol));
        }
        inner += sel(active, cell(v.activeRow, v.activeCol));
    } else {
        inner += sel(QByteArray(), cell(v.activeRow, v.activeCol));
    }
    inner += others;
    auto startTag = [&](QByteArray tag) {
        if (v.topRow || v.leftCol) setAttr(&tag, "topLeftCell", cell(v.topRow, v.leftCol));
        else dropAttr(&tag, "topLeftCell");
        if (v.rightToLeft) setAttr(&tag, "rightToLeft", "1");
        else dropAttr(&tag, "rightToLeft");
        if (!v.showZeros) setAttr(&tag, "showZeros", "0");
        else dropAttr(&tag, "showZeros");
        if (!v.showGridLines) setAttr(&tag, "showGridLines", "0");
        else dropAttr(&tag, "showGridLines");
        if (!v.showHeadings) setAttr(&tag, "showRowColHeaders", "0");
        else dropAttr(&tag, "showRowColHeaders");
        return tag;
    };
    if (viewAt >= 0) {
        QByteArray tag = head.mid(viewAt, viewTagEnd - viewAt);
        if (selfClosing) {
            tag.chop(2);
            while (!tag.isEmpty() && isSpaceByte(tag.back())) tag.chop(1);
            tag += ">";
        }
        tag = startTag(tag);
        const qsizetype end = selfClosing ? viewTagEnd : viewEnd;
        return head.left(viewAt) + tag + inner + "</" + prefix + "sheetView>" + head.mid(end);
    }
    if (!frozen && !split && !v.rightToLeft && v.showZeros && v.showGridLines && v.showHeadings) return head;
    const QByteArray tag = startTag("<" + prefix + "sheetView workbookViewId=\"0\">");
    const qsizetype at = insertAt >= 0 ? insertAt : head.size();
    return head.left(at) + "<" + prefix + "sheetViews>" + tag + inner + "</" + prefix + "sheetView></" + prefix + "sheetViews>" + head.mid(at);
}

// What follows a sheet's cells (from after "</sheetData>" to the end) with its merged ranges made from `merges`: in place of the element the file has, or where the format puts it.
QByteArray tailWithMerges(const QByteArray &after, const std::vector<CellRange> &merges, const QByteArray &prefix)
{
    QByteArray generated;
    if (!merges.empty()) {
        generated = "<" + prefix + "mergeCells count=\"" + QByteArray::number(qulonglong(merges.size())) + "\">";
        for (const CellRange &m : merges) generated += "<" + prefix + "mergeCell ref=\"" + rangeName(m).toLatin1() + "\"/>";
        generated += "</" + prefix + "mergeCells>";
    }
    static const QList<QByteArray> later = {"phoneticPr", "conditionalFormatting", "dataValidations", "hyperlinks", "printOptions", "pageMargins", "pageSetup", "headerFooter", "rowBreaks", "colBreaks",
                                            "customProperties", "cellWatches", "ignoredErrors", "smartTags", "drawing", "legacyDrawing", "legacyDrawingHF", "drawingHF", "picture", "oleObjects",
                                            "controls", "webPublishItems", "tableParts", "extLst"};
    Tag t;
    qsizetype pos = 0, existingStart = -1, existingEnd = -1, insertAt = -1;
    int depth = 0;
    while (xmlscan::nextTag(after, pos, &t)) {
        pos = t.end;
        if (t.closing) {
            if (--depth < 0) {
                if (insertAt < 0) insertAt = t.start;   // </worksheet>
                break;
            }
            if (depth == 0 && existingStart >= 0 && existingEnd < 0 && t.local == "mergeCells") existingEnd = t.end;
            continue;
        }
        if (depth == 0) {
            if (t.local == "mergeCells" && existingStart < 0) {
                existingStart = t.start;
                if (t.selfClosing) existingEnd = t.end;
            } else if (insertAt < 0 && later.contains(QByteArray(t.local))) {
                insertAt = t.start;
            }
        }
        if (!t.selfClosing) ++depth;
    }
    if (existingStart >= 0 && existingEnd >= 0) return after.left(existingStart) + generated + after.mid(existingEnd);
    if (generated.isEmpty() || insertAt < 0) return after;
    return after.left(insertAt) + generated + after.mid(insertAt);
}

// What follows a sheet's cells with its rules of validation made from `rules`: in place of the element the file has, or where the format puts it. (Only for a sheet whose main namespace has
// no prefix, which the writer of the rules does not use; with a prefix the file's element is left as it is.)
QByteArray tailWithValidations(const QByteArray &after, const QVector<Validation> &rules, const QByteArray &prefix)
{
    if (!prefix.isEmpty()) return after;
    const QByteArray generated = validationsXml(rules);
    static const QList<QByteArray> later = {"hyperlinks", "printOptions", "pageMargins", "pageSetup", "headerFooter", "rowBreaks", "colBreaks", "customProperties", "cellWatches", "ignoredErrors",
                                            "smartTags", "drawing", "legacyDrawing", "legacyDrawingHF", "drawingHF", "picture", "oleObjects", "controls", "webPublishItems", "tableParts", "extLst"};
    Tag t;
    qsizetype pos = 0, existingStart = -1, existingEnd = -1, insertAt = -1;
    int depth = 0;
    while (xmlscan::nextTag(after, pos, &t)) {
        pos = t.end;
        if (t.closing) {
            if (--depth < 0) {
                if (insertAt < 0) insertAt = t.start;   // </worksheet>
                break;
            }
            if (depth == 0 && existingStart >= 0 && existingEnd < 0 && t.local == "dataValidations") existingEnd = t.end;
            continue;
        }
        if (depth == 0) {
            if (t.local == "dataValidations" && existingStart < 0) {
                existingStart = t.start;
                if (t.selfClosing) existingEnd = t.end;
            } else if (insertAt < 0 && later.contains(QByteArray(t.local))) {
                insertAt = t.start;
            }
        }
        if (!t.selfClosing) ++depth;
    }
    if (existingStart >= 0 && existingEnd >= 0) return after.left(existingStart) + generated + after.mid(existingEnd);
    if (generated.isEmpty() || insertAt < 0) return after;
    return after.left(insertAt) + generated + after.mid(insertAt);
}

// What follows a sheet's cells with its ignored errors made from `rules`: in place of the element the file has, or where the format puts it. (Only for a sheet whose main namespace has
// no prefix, which the writer of the rules does not use; with a prefix the file's element is left as it is.)
QByteArray tailWithIgnoredErrors(const QByteArray &after, const QVector<IgnoredError> &list, const QByteArray &prefix)
{
    if (!prefix.isEmpty()) return after;
    QByteArray generated;
    if (!list.isEmpty()) {
        static const struct { const char *name; quint16 bit; } names[] = {{"evalError", 1}, {"twoDigitTextYear", 2}, {"numberStoredAsText", 4}, {"formula", 8}, {"formulaRange", 16},
                                                                           {"unlockedFormula", 32}, {"emptyCellReference", 64}, {"listDataValidation", 128}, {"calculatedColumn", 256}};
        generated = "<ignoredErrors>";
        for (const IgnoredError &e : list) {
            QByteArray where;
            for (const CellRange &r : e.ranges) where += (where.isEmpty() ? "" : " ") + (r.row1 == r.row2 && r.col1 == r.col2 ? cellName(r.row1, r.col1) : rangeName(r)).toLatin1();
            if (where.isEmpty() || !e.kinds) continue;
            generated += "<ignoredError sqref=\"" + where + "\"";
            for (const auto &n : names)
                if (e.kinds & n.bit) generated += QByteArray(" ") + n.name + "=\"1\"";
            generated += "/>";
        }
        generated += "</ignoredErrors>";
        if (generated == "<ignoredErrors></ignoredErrors>") generated.clear();
    }
    static const QList<QByteArray> later = {"smartTags", "drawing", "legacyDrawing", "legacyDrawingHF", "drawingHF", "picture", "oleObjects", "controls", "webPublishItems", "tableParts", "extLst"};
    Tag t;
    qsizetype pos = 0, existingStart = -1, existingEnd = -1, insertAt = -1;
    int depth = 0;
    while (xmlscan::nextTag(after, pos, &t)) {
        pos = t.end;
        if (t.closing) {
            if (--depth < 0) {
                if (insertAt < 0) insertAt = t.start;   // </worksheet>
                break;
            }
            if (depth == 0 && existingStart >= 0 && existingEnd < 0 && t.local == "ignoredErrors") existingEnd = t.end;
            continue;
        }
        if (depth == 0) {
            if (t.local == "ignoredErrors" && existingStart < 0) {
                existingStart = t.start;
                if (t.selfClosing) existingEnd = t.end;
            } else if (insertAt < 0 && later.contains(QByteArray(t.local))) {
                insertAt = t.start;
            }
        }
        if (!t.selfClosing) ++depth;
    }
    if (existingStart >= 0 && existingEnd >= 0) return after.left(existingStart) + generated + after.mid(existingEnd);
    if (generated.isEmpty() || insertAt < 0) return after;
    return after.left(insertAt) + generated + after.mid(insertAt);
}

QByteArray tailWithElement(const QByteArray &after, const char *name, const QByteArray &element, const QList<QByteArray> &later);

// What follows a sheet's cells with its scenarios made from `list`: in place of the element the file has, or where the format puts it (after the protection, before the filter). (Only for
// a sheet whose main namespace has no prefix, as for the ignored errors.)
QByteArray tailWithScenarios(const QByteArray &after, const ScenarioList &list, const QByteArray &prefix)
{
    if (!prefix.isEmpty()) return after;
    const QByteArray generated = scenariosXml(list);
    static const QList<QByteArray> later = {"autoFilter", "sortState", "dataConsolidate", "customSheetViews", "mergeCells", "phoneticPr", "conditionalFormatting", "dataValidations", "hyperlinks",
                                            "printOptions", "pageMargins", "pageSetup", "headerFooter", "rowBreaks", "colBreaks", "customProperties", "cellWatches", "ignoredErrors", "smartTags", "drawing",
                                            "legacyDrawing", "legacyDrawingHF", "drawingHF", "picture", "oleObjects", "controls", "webPublishItems", "tableParts", "extLst"};
    return tailWithElement(after, "scenarios", generated, later);
}

// A filter as the element the file has it: the conditions of its columns, in order of column, and its sort state (as the file had it).
QByteArray autoFilterElementOf(const AutoFilter &f, const QByteArray &prefix)
{
    auto name = [&](const char *local) { return "<" + prefix + local; };
    auto close = [&](const char *local) { return "</" + prefix + local + ">"; };
    auto text = [](const QString &value) { return xmlscan::escapeAttribute(value); };
    if (!f.ref.valid) return QByteArray();
    QByteArray out = name("autoFilter") + " ref=\"" + rangeName(f.ref).toLatin1() + "\">";
    QVector<FilterColumn> columns = f.columns;
    std::stable_sort(columns.begin(), columns.end(), [](const FilterColumn &a, const FilterColumn &b) { return a.column < b.column; });
    for (const FilterColumn &c : columns) {
        if (c.kind == FilterColumn::Kind::None && !c.hideButton && !c.iconBad) continue;
        if (c.kind == FilterColumn::Kind::Color && c.dxf < 0) continue;   // (a color the file has no format for cannot be written)
        out += name("filterColumn") + " colId=\"" + QByteArray::number(c.column) + "\"" + (c.hideButton ? " hiddenButton=\"1\"" : "");
        if (c.kind == FilterColumn::Kind::None && c.iconBad) {
            out += ">" + name("iconFilter") + (c.badIconSet.isNull() ? QByteArray() : " iconSet=\"" + text(c.badIconSet) + "\"") + (c.badIconId.isNull() ? QByteArray() : " iconId=\"" + text(c.badIconId) + "\"") + "/>" + close("filterColumn");
            continue;
        }
        if (c.kind == FilterColumn::Kind::None) {
            out += "/>";
            continue;
        }
        out += ">";
        switch (c.kind) {
        case FilterColumn::Kind::Values:
            out += name("filters") + (c.blank ? " blank=\"1\"" : "") + ">";
            for (const QString &v : c.values) out += name("filter") + " val=\"" + text(v) + "\"/>";
            for (const FilterColumn::DateGroup &g : c.dates) {
                using U = FilterColumn::DateGroup::Unit;
                out += name("dateGroupItem") + " year=\"" + QByteArray::number(g.year) + "\"";
                if (g.unit != U::Year) out += " month=\"" + QByteArray::number(g.month) + "\"";
                if (g.unit == U::Day || g.unit == U::Hour || g.unit == U::Minute || g.unit == U::Second) out += " day=\"" + QByteArray::number(g.day) + "\"";
                if (g.unit == U::Hour || g.unit == U::Minute || g.unit == U::Second) out += " hour=\"" + QByteArray::number(g.hour) + "\"";
                if (g.unit == U::Minute || g.unit == U::Second) out += " minute=\"" + QByteArray::number(g.minute) + "\"";
                if (g.unit == U::Second) out += " second=\"" + QByteArray::number(g.second) + "\"";
                out += QByteArray(" dateTimeGrouping=\"") + (g.unit == U::Year ? "year" : g.unit == U::Month ? "month" : g.unit == U::Day ? "day" : g.unit == U::Hour ? "hour" : g.unit == U::Minute ? "minute" : "second") + "\"/>";
            }
            out += close("filters");
            break;
        case FilterColumn::Kind::Custom:
            out += name("customFilters") + (c.both ? " and=\"1\"" : "") + ">";
            for (const FilterColumn::Condition &cond : c.conditions) {
                using O = FilterColumn::Op;
                const char *op = cond.op == O::NotEqual ? "notEqual" : cond.op == O::Greater ? "greaterThan" : cond.op == O::GreaterEqual ? "greaterThanOrEqual" : cond.op == O::Less ? "lessThan"
                                 : cond.op == O::LessEqual ? "lessThanOrEqual" : nullptr;
                out += name("customFilter") + (op ? QByteArray(" operator=\"") + op + "\"" : QByteArray()) + " val=\"" + text(cond.value) + "\"/>";
            }
            out += close("customFilters");
            break;
        case FilterColumn::Kind::Top10:
            out += name("top10") + (c.top ? "" : " top=\"0\"") + (c.percent ? " percent=\"1\"" : "") + " val=\"" + numberText(c.count) + "\"" + (c.hasLimit ? " filterVal=\"" + numberText(c.limit) + "\"" : "") + "/>";
            break;
        case FilterColumn::Kind::Dynamic:
            out += name("dynamicFilter") + " type=\"" + text(c.dynamic) + "\"" + (c.hasDynVal ? " val=\"" + numberText(c.dynVal) + "\" maxVal=\"" + numberText(c.dynMax) + "\"" : "") + "/>";
            break;
        case FilterColumn::Kind::Color:
            out += name("colorFilter") + (c.dxf >= 0 ? " dxfId=\"" + QByteArray::number(c.dxf) + "\"" : "") + (c.fontColor ? " cellColor=\"0\"" : "") + "/>";
            break;
        case FilterColumn::Kind::Icon:
            out += name("iconFilter") + " iconSet=\"" + text(c.iconSet.isEmpty() ? QStringLiteral("NoIcons") : c.iconSet) + "\" iconId=\"" + QByteArray::number(c.iconId) + "\"/>";
            break;
        case FilterColumn::Kind::None: break;
        }
        out += close("filterColumn");
    }
    if (!f.sortState.isEmpty()) {
        QByteArray sort = f.sortState.toUtf8();
        sort.replace("<sortState", name("sortState")).replace("</sortState>", close("sortState")).replace("<sortCondition", name("sortCondition"));
        out += sort;
    }
    out += close("autoFilter");
    return out;
}

// What follows a sheet's cells with its filter made from `filter`: in place of the element the file has, or where the format puts it; none (not valid) takes the file's away.
QByteArray tailWithFilter(const QByteArray &after, const AutoFilter &filter, const QByteArray &prefix)
{
    const QByteArray generated = autoFilterElementOf(filter, prefix);
    static const QList<QByteArray> later = {"sortState", "dataConsolidate", "customSheetViews", "mergeCells", "phoneticPr", "conditionalFormatting", "dataValidations", "hyperlinks", "printOptions",
                                            "pageMargins", "pageSetup", "headerFooter", "rowBreaks", "colBreaks", "customProperties", "cellWatches", "ignoredErrors", "smartTags", "drawing",
                                            "legacyDrawing", "legacyDrawingHF", "drawingHF", "picture", "oleObjects", "controls", "webPublishItems", "tableParts", "extLst"};
    Tag t;
    qsizetype pos = 0, existingStart = -1, existingEnd = -1, insertAt = -1;
    int depth = 0;
    while (xmlscan::nextTag(after, pos, &t)) {
        pos = t.end;
        if (t.closing) {
            if (--depth < 0) {
                if (insertAt < 0) insertAt = t.start;   // </worksheet>
                break;
            }
            if (depth == 0 && existingStart >= 0 && existingEnd < 0 && t.local == "autoFilter") existingEnd = t.end;
            continue;
        }
        if (depth == 0) {
            if (t.local == "autoFilter" && existingStart < 0) {
                existingStart = t.start;
                if (t.selfClosing) existingEnd = t.end;
            } else if (insertAt < 0 && later.contains(QByteArray(t.local))) {
                insertAt = t.start;
            }
        }
        if (!t.selfClosing) ++depth;
    }
    if (existingStart >= 0 && existingEnd >= 0) return after.left(existingStart) + generated + after.mid(existingEnd);
    if (generated.isEmpty() || insertAt < 0) return after;
    return after.left(insertAt) + generated + after.mid(insertAt);
}

// The head of a sheet with `filterMode` on its `sheetPr` (the sheet is filtered) set or taken off; the element is made, first in the sheet, when the file has none and the mode is on.
QByteArray filterModeFromChange(const QByteArray &head, bool on, const QByteArray &defaultPrefix)
{
    Tag t;
    qsizetype pos = 0, rootEnd = -1, start = -1, end = -1;
    QByteArray prefix = defaultPrefix;
    bool self = false;
    while (xmlscan::nextTag(head, pos, &t)) {
        pos = t.end;
        if (rootEnd < 0 && !t.closing) {
            rootEnd = t.end;
            prefix = QByteArray(xmlscan::prefixOf(t.name));
            if (t.selfClosing) break;
            continue;
        }
        if (!t.closing && t.local == "sheetPr") {
            start = t.start;
            end = t.end;
            self = t.selfClosing;
            break;
        }
        if (t.local == "sheetData") break;
    }
    if (rootEnd < 0) return head;
    if (start < 0) {
        if (!on) return head;
        return head.left(rootEnd) + "<" + prefix + "sheetPr filterMode=\"1\"/>" + head.mid(rootEnd);
    }
    QByteArray tag = head.mid(start, end - start);
    setFlag(&tag, "filterMode", on);
    (void)self;
    return head.left(start) + tag + head.mid(end);
}

// What follows a sheet's cells with the element that names its drawing put in, where the format has it (after the page setup and the header and footer, before the elements that come
// after the drawing); not if the sheet has one.
QByteArray tailWithDrawing(const QByteArray &after, const QByteArray &relId, const QByteArray &prefix)
{
    static const QList<QByteArray> later = {"legacyDrawing", "legacyDrawingHF", "drawingHF", "picture", "oleObjects", "controls", "webPublishItems", "tableParts", "extLst"};
    Tag t;
    qsizetype pos = 0, insertAt = -1;
    int depth = 0;
    while (xmlscan::nextTag(after, pos, &t)) {
        pos = t.end;
        if (t.closing) {
            if (--depth < 0) {
                if (insertAt < 0) insertAt = t.start;   // </worksheet>
                break;
            }
            continue;
        }
        if (depth == 0) {
            if (t.local == "drawing") {
                // the sheet names a drawing that its relationships do not (or whose part is not there): the element names the one made now
                QByteArray tag = after.mid(t.start, t.end - t.start);
                static const QRegularExpression idAttr(QStringLiteral("(\\s[A-Za-z_][\\w.-]*:id\\s*=\\s*)(\"[^\"]*\"|'[^']*')"));
                const QString text = QString::fromUtf8(tag);
                const QRegularExpressionMatch m = idAttr.match(text);
                if (!m.hasMatch()) return after;
                const QString fixed = text.left(m.capturedStart(2)) + QLatin1Char('"') + QString::fromLatin1(xmlscan::escapeAttribute(QString::fromLatin1(relId))) + QLatin1Char('"') + text.mid(m.capturedEnd(2));
                return after.left(t.start) + fixed.toUtf8() + after.mid(t.end);
            }
            if (insertAt < 0 && later.contains(QByteArray(t.local))) insertAt = t.start;
            else if (insertAt < 0 && t.local == "AlternateContent" && !t.selfClosing) {
                // (the controls are often inside one: the element goes before it)
                Tag c;
                qsizetype p2 = t.end;
                int d2 = 1;
                while (d2 > 0 && xmlscan::nextTag(after, p2, &c)) {
                    p2 = c.end;
                    if (c.closing) --d2;
                    else {
                        if (c.local == "controls") {
                            insertAt = t.start;
                            break;
                        }
                        if (!c.selfClosing) ++d2;
                    }
                }
            }
        }
        if (!t.selfClosing) ++depth;
    }
    if (insertAt < 0) return after;
    const QByteArray element = "<" + prefix + "drawing xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" r:id=\"" + xmlscan::escapeAttribute(QString::fromLatin1(relId)) + "\"/>";
    return after.left(insertAt) + element + after.mid(insertAt);
}

// What follows a sheet's cells with the element that names its header and footer pictures' drawing (`legacyDrawingHF`) made to name `relId` (taken out when it is empty): in place of the
// one the sheet has, or where the format puts it (after the drawings, before the controls and the table parts).
QByteArray tailWithHeaderDrawing(const QByteArray &after, const QByteArray &relId, const QByteArray &prefix)
{
    static const QList<QByteArray> later = {"drawingHF", "picture", "oleObjects", "controls", "webPublishItems", "tableParts", "extLst"};
    Tag t;
    qsizetype pos = 0, insertAt = -1, existingStart = -1, existingEnd = -1;
    int depth = 0;
    while (xmlscan::nextTag(after, pos, &t)) {
        pos = t.end;
        if (t.closing) {
            if (--depth < 0) {
                if (insertAt < 0) insertAt = t.start;   // </worksheet>
                break;
            }
            continue;
        }
        if (depth == 0) {
            if (t.local == "legacyDrawingHF" && existingStart < 0) {
                existingStart = t.start;
                existingEnd = t.end;
                if (!t.selfClosing) {
                    Tag close;
                    qsizetype p2 = t.end;
                    int d2 = 1;
                    while (d2 > 0 && xmlscan::nextTag(after, p2, &close)) {
                        p2 = close.end;
                        if (close.closing) --d2;
                        else if (!close.selfClosing) ++d2;
                    }
                    existingEnd = p2;
                    pos = p2;
                    continue;
                }
            }
            if (insertAt < 0 && later.contains(QByteArray(t.local))) insertAt = t.start;
            else if (insertAt < 0 && t.local == "AlternateContent" && !t.selfClosing) {
                // (the controls are often inside one: the element goes before it)
                Tag c;
                qsizetype p2 = t.end;
                int d2 = 1;
                while (d2 > 0 && xmlscan::nextTag(after, p2, &c)) {
                    p2 = c.end;
                    if (c.closing) --d2;
                    else {
                        if (c.local == "controls") {
                            insertAt = t.start;
                            break;
                        }
                        if (!c.selfClosing) ++d2;
                    }
                }
            }
        }
        if (!t.selfClosing) ++depth;
    }
    QByteArray element;
    if (!relId.isEmpty())
        element = "<" + prefix + "legacyDrawingHF xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" r:id=\"" + xmlscan::escapeAttribute(QString::fromLatin1(relId)) + "\"/>";
    if (existingStart >= 0) return after.left(existingStart) + element + after.mid(existingEnd);
    if (element.isEmpty() || insertAt < 0) return after;
    return after.left(insertAt) + element + after.mid(insertAt);
}

// A tag with the id of its relationship set to `id` (the one it has, whatever its prefix; or one put in, with the namespace declared with it).
QByteArray tagWithRelationshipId(const QByteArray &tag, const QByteArray &id)
{
    static const QRegularExpression idAttr(QStringLiteral("(\\s[A-Za-z_][\\w.-]*:id\\s*=\\s*)(\"[^\"]*\"|'[^']*')"));
    const QString text = QString::fromUtf8(tag);
    const QRegularExpressionMatch m = idAttr.match(text);
    const QByteArray value = xmlscan::escapeAttribute(QString::fromLatin1(id));
    if (m.hasMatch()) return (text.left(m.capturedStart(2)) + QLatin1Char('"') + QString::fromLatin1(value) + QLatin1Char('"') + text.mid(m.capturedEnd(2))).toUtf8();
    const qsizetype close = tag.endsWith("/>") ? tag.size() - 2 : tag.size() - 1;
    return tag.left(close) + " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" r:id=\"" + value + "\"" + tag.mid(close);
}

// An embedded object's element, in the form other spreadsheet programs write: the `oleObject` with its picture and place for a program that reads `x14`, and a plain `oleObject` for one that does
// not (its shape is in the legacy drawing, by the same number).
QByteArray oleObjectElement(const OleTailEdit::Add &a, const QByteArray &prefix)
{
    auto point = [](const char *name, const AnchorPoint &p) {
        return QByteArray("<xdr:") + name + "><xdr:col>" + QByteArray::number(p.col) + "</xdr:col><xdr:colOff>" + QByteArray::number(p.colOff) + "</xdr:colOff><xdr:row>" + QByteArray::number(p.row) +
               "</xdr:row><xdr:rowOff>" + QByteArray::number(p.rowOff) + "</xdr:rowOff></xdr:" + name + ">";
    };
    const QByteArray head = "<" + prefix + "oleObject progId=\"" + xmlscan::escapeAttribute(a.progId) + "\" shapeId=\"" + QByteArray::number(a.shapeId) + "\" r:id=\"" + xmlscan::escapeAttribute(a.objectRel) + "\"";
    QByteArray out = "<mc:AlternateContent xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\" xmlns:x14=\"http://schemas.microsoft.com/office/spreadsheetml/2009/9/main\" "
                     "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" xmlns:xdr=\"http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing\">"
                     "<mc:Choice Requires=\"x14\">" + head + "><" + prefix + "objectPr defaultSize=\"0\"";
    if (!a.pictureRel.isEmpty()) out += " r:id=\"" + xmlscan::escapeAttribute(a.pictureRel) + "\"";
    out += "><" + prefix + "anchor moveWithCells=\"1\">" + point("from", a.anchor.from) + point("to", a.anchor.to) + "</" + prefix + "anchor></" + prefix + "objectPr></" + prefix + "oleObject></mc:Choice><mc:Fallback>" + head
           + "/></mc:Fallback></mc:AlternateContent>";
    return out;
}

// A child of the `oleObjects` with the relationships of its object and its picture changed: the tags of its `oleObject` elements get the object's, its `objectPr` the picture's.
QByteArray oleChildWithRelationships(const QByteArray &raw, const QString &objectRel, const QString &pictureRel)
{
    QByteArray out;
    qsizetype copied = 0, pos = 0;
    Tag t;
    while (xmlscan::nextTag(raw, pos, &t)) {
        pos = t.end;
        if (t.closing) continue;
        const bool object = t.local == "oleObject", picture = t.local == "objectPr" && !pictureRel.isEmpty();
        if (!object && !picture) continue;
        out += raw.mid(copied, t.start - copied);
        out += tagWithRelationshipId(raw.mid(t.start, t.end - t.start), (object ? objectRel : pictureRel).toLatin1());
        copied = t.end;
    }
    return out + raw.mid(copied);
}

// A child of the `oleObjects` with its place changed and nothing else: the numbers in the `from` and `to` of the `anchor` of its `objectPr` are written over, where the file has them (its own
// prefixes, attributes, and whatever else is around them are kept).
QByteArray oleChildWithAnchor(const QByteArray &raw, const DrawingAnchor &anchor)
{
    QByteArray out;
    qsizetype copied = 0, pos = 0;
    Tag t;
    int inPoint = 0;   // 1: in `from`, 2: in `to`
    bool inAnchor = false;
    while (xmlscan::nextTag(raw, pos, &t)) {
        pos = t.end;
        if (t.local == "anchor") {
            inAnchor = !t.closing && !t.selfClosing;
            continue;
        }
        if (!inAnchor) continue;
        if (t.local == "from" || t.local == "to") {
            inPoint = t.closing ? 0 : (t.local == "from" ? 1 : 2);
            continue;
        }
        if (t.closing || t.selfClosing || !inPoint) continue;
        const AnchorPoint &p = inPoint == 1 ? anchor.from : anchor.to;
        qint64 value = 0;
        if (t.local == "col") value = p.col;
        else if (t.local == "colOff") value = p.colOff;
        else if (t.local == "row") value = p.row;
        else if (t.local == "rowOff") value = p.rowOff;
        else continue;
        Tag end;
        if (!xmlscan::nextTag(raw, t.end, &end) || !end.closing) continue;
        out += raw.mid(copied, t.end - copied) + QByteArray::number(value);
        copied = end.start;
        pos = end.start;
    }
    return out + raw.mid(copied);
}

// What follows a sheet's cells with the children of its `oleObjects` that are named taken out, the relationships of some changed (a replaced object's bytes and picture), and new objects at the
// end. The children that are not named are kept as the file has them, byte for byte. The element is put where the format has it (before the controls and the table parts) when the sheet had
// none, and taken out when nothing is left in it.
QByteArray tailWithOleObjects(const QByteArray &after, const OleTailEdit &edit, const QByteArray &prefix)
{
    static const QList<QByteArray> later = {"controls", "webPublishItems", "tableParts", "extLst"};
    Tag t;
    qsizetype pos = 0, insertAt = -1, start = -1, end = -1;
    QByteArray name;
    int depth = 0;
    while (xmlscan::nextTag(after, pos, &t)) {
        pos = t.end;
        if (t.closing) {
            if (--depth < 0) {
                if (insertAt < 0) insertAt = t.start;   // </worksheet>
                break;
            }
            continue;
        }
        if (depth == 0) {
            if (t.local == "oleObjects" && start < 0) {
                start = t.start;
                name = QByteArray(t.name);
                end = t.end;
                if (!t.selfClosing) {
                    Tag c;
                    qsizetype p2 = t.end;
                    int d2 = 1;
                    while (d2 > 0 && xmlscan::nextTag(after, p2, &c)) {
                        p2 = c.end;
                        if (c.closing) --d2;
                        else if (!c.selfClosing) ++d2;
                    }
                    end = p2;
                    pos = p2;
                }
                continue;
            }
            if (insertAt < 0 && later.contains(QByteArray(t.local))) insertAt = t.start;
            else if (insertAt < 0 && t.local == "AlternateContent" && !t.selfClosing) {
                // (the controls are often inside one: the element goes before it)
                Tag c;
                qsizetype p2 = t.end;
                int d2 = 1;
                while (d2 > 0 && xmlscan::nextTag(after, p2, &c)) {
                    p2 = c.end;
                    if (c.closing) --d2;
                    else {
                        if (c.local == "controls") {
                            insertAt = t.start;
                            break;
                        }
                        if (!c.selfClosing) ++d2;
                    }
                }
            }
        }
        if (!t.selfClosing) ++depth;
    }
    if (start < 0 && insertAt < 0) return after;
    QByteArray body;
    if (start >= 0) {
        const std::vector<OleChild> children = oleChildrenOf(after);
        for (size_t i = 0; i < children.size(); ++i) {
            if (edit.remove.count(int(i))) continue;
            QByteArray raw = after.mid(children[i].begin, children[i].end - children[i].begin);
            if (const auto changed = edit.retarget.find(int(i)); changed != edit.retarget.end()) raw = oleChildWithRelationships(raw, changed->second.first, changed->second.second);
            if (const auto moved = edit.reanchor.find(int(i)); moved != edit.reanchor.end()) raw = oleChildWithAnchor(raw, moved->second);
            body += raw;
        }
    }
    for (const OleTailEdit::Add &a : edit.add) body += oleObjectElement(a, prefix);
    if (body.isEmpty()) return start < 0 ? after : after.left(start) + after.mid(end);
    if (start < 0) {
        const QByteArray element = "<" + prefix + "oleObjects>" + body + "</" + prefix + "oleObjects>";
        return after.left(insertAt) + element + after.mid(insertAt);
    }
    const QByteArray element = "<" + name + ">" + body + "</" + name + ">";
    return after.left(start) + element + after.mid(end);
}

// What follows a sheet's cells with the element that names its background picture (`picture`) made to name `relId` (taken out when it is empty): in place of the one the sheet has, or
// where the format puts it (after the headers' drawing, before the embedded objects and the table parts).
QByteArray tailWithBackground(const QByteArray &after, const QByteArray &relId, const QByteArray &prefix)
{
    static const QList<QByteArray> later = {"oleObjects", "controls", "webPublishItems", "tableParts", "extLst"};
    Tag t;
    qsizetype pos = 0, insertAt = -1, existingStart = -1, existingEnd = -1;
    int depth = 0;
    while (xmlscan::nextTag(after, pos, &t)) {
        pos = t.end;
        if (t.closing) {
            if (--depth < 0) {
                if (insertAt < 0) insertAt = t.start;   // </worksheet>
                break;
            }
            continue;
        }
        if (depth == 0) {
            if (t.local == "picture" && existingStart < 0) {
                existingStart = t.start;
                existingEnd = t.end;
                if (!t.selfClosing) {
                    Tag close;
                    qsizetype p2 = t.end;
                    int d2 = 1;
                    while (d2 > 0 && xmlscan::nextTag(after, p2, &close)) {
                        p2 = close.end;
                        if (close.closing) --d2;
                        else if (!close.selfClosing) ++d2;
                    }
                    existingEnd = p2;
                    pos = p2;
                    continue;
                }
            }
            if (insertAt < 0 && later.contains(QByteArray(t.local))) insertAt = t.start;
            else if (insertAt < 0 && t.local == "AlternateContent" && !t.selfClosing) {
                // (the controls are often inside one: the element goes before it)
                Tag c;
                qsizetype p2 = t.end;
                int d2 = 1;
                while (d2 > 0 && xmlscan::nextTag(after, p2, &c)) {
                    p2 = c.end;
                    if (c.closing) --d2;
                    else {
                        if (c.local == "controls") {
                            insertAt = t.start;
                            break;
                        }
                        if (!c.selfClosing) ++d2;
                    }
                }
            }
        }
        if (!t.selfClosing) ++depth;
    }
    QByteArray element;
    if (!relId.isEmpty())
        element = "<" + prefix + "picture xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" r:id=\"" + xmlscan::escapeAttribute(QString::fromLatin1(relId)) + "\"/>";
    if (existingStart >= 0) return after.left(existingStart) + element + after.mid(existingEnd);
    if (element.isEmpty() || insertAt < 0) return after;
    return after.left(insertAt) + element + after.mid(insertAt);
}

// A top-level element of the tail (from after "</sheetData>"): where it is, whole, or -1; and where one that comes after it in the format starts (or the sheet's end).
struct TopElement {
    qsizetype start = -1, end = -1, insertAt = -1;
};

TopElement findTopElement(const QByteArray &after, const char *name, const QList<QByteArray> &later)
{
    TopElement e;
    Tag t;
    qsizetype pos = 0;
    int depth = 0;
    while (xmlscan::nextTag(after, pos, &t)) {
        pos = t.end;
        if (t.closing) {
            if (--depth < 0) {
                if (e.insertAt < 0) e.insertAt = t.start;   // </worksheet>
                break;
            }
            if (depth == 0 && e.start >= 0 && e.end < 0) e.end = t.end;
            continue;
        }
        if (depth == 0) {
            if (t.local == name && e.start < 0) {
                e.start = t.start;
                if (t.selfClosing) e.end = t.end;
            } else if (e.insertAt < 0 && later.contains(QByteArray(t.local))) {
                e.insertAt = t.start;
            }
        }
        if (!t.selfClosing) ++depth;
    }
    return e;
}

// The tail with a top-level element made, replaced, or (when `element` is empty) taken out.
QByteArray tailWithElement(const QByteArray &after, const char *name, const QByteArray &element, const QList<QByteArray> &later)
{
    const TopElement e = findTopElement(after, name, later);
    if (e.start >= 0 && e.end >= 0) return after.left(e.start) + element + after.mid(e.end);
    if (e.start >= 0 || element.isEmpty() || e.insertAt < 0) return after;
    return after.left(e.insertAt) + element + after.mid(e.insertAt);
}

const QList<QByteArray> &afterProtection()
{
    static const QList<QByteArray> later = {"protectedRanges", "scenarios", "autoFilter", "sortState", "dataConsolidate", "customSheetViews", "mergeCells", "phoneticPr", "conditionalFormatting",
                                            "dataValidations", "hyperlinks", "printOptions", "pageMargins", "pageSetup", "headerFooter", "rowBreaks", "colBreaks", "customProperties", "cellWatches",
                                            "ignoredErrors", "smartTags", "drawing", "legacyDrawing", "legacyDrawingHF", "drawingHF", "picture", "oleObjects", "controls", "webPublishItems", "tableParts", "extLst"};
    return later;
}

QByteArray tailWithProtection(const QByteArray &after, const SheetProtection &protection, const QByteArray &prefix)
{
    const QByteArray withProtection = tailWithElement(after, "sheetProtection", sheetProtectionElement(protection, prefix), afterProtection());
    static const QList<QByteArray> afterRanges = [] {
        QList<QByteArray> l = afterProtection();
        l.removeAll("protectedRanges");
        return l;
    }();
    return tailWithElement(withProtection, "protectedRanges", protectedRangesElement(protection, prefix), afterRanges);
}

// The element that names the drawing of the notes (`legacyDrawing`), where the format has it (after the drawing, before the header and footer pictures); not if the sheet has one.
QByteArray tailWithLegacyDrawing(const QByteArray &after, const QByteArray &relId, const QByteArray &prefix)
{
    static const QList<QByteArray> later = {"legacyDrawingHF", "drawingHF", "picture", "oleObjects", "controls", "webPublishItems", "tableParts", "extLst"};
    const TopElement e = findTopElement(after, "legacyDrawing", later);
    if (e.start >= 0 || e.insertAt < 0 || relId.isEmpty()) return after;
    const QByteArray element = "<" + prefix + "legacyDrawing xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" r:id=\"" + xmlscan::escapeAttribute(QString::fromLatin1(relId)) + "\"/>";
    return after.left(e.insertAt) + element + after.mid(e.insertAt);
}

// The tail without the entries of the sheet's `controls` for the shapes given (the whole element when none is left).
QByteArray tailWithoutControls(const QByteArray &after, const std::vector<qint64> &shapeIds)
{
    const TopElement e = findTopElement(after, "controls", {});
    if (e.start < 0 || e.end < 0 || shapeIds.empty()) return after;
    const QByteArray whole = after.mid(e.start, e.end - e.start);
    Tag open;
    if (!xmlscan::nextTag(whole, 0, &open) || open.selfClosing) return after;
    // the direct children, each with the shape numbers its `control` elements name
    QByteArray kept;
    int depth = 0, children = 0, keptCount = 0;
    qsizetype childStart = 0, closeAt = whole.size();
    bool drop = false;
    Tag t;
    qsizetype pos = open.end;
    while (xmlscan::nextTag(whole, pos, &t)) {
        pos = t.end;
        if (t.closing) {
            if (depth == 0) {
                closeAt = t.start;
                break;
            }
            if (--depth == 0) {
                ++children;
                if (!drop) {
                    kept += whole.mid(childStart, t.end - childStart);
                    ++keptCount;
                }
            }
            continue;
        }
        if (depth == 0) {
            childStart = t.start;
            drop = false;
        }
        if (t.local == "control") {
            bool has = false;
            const QByteArrayView id = xmlscan::attribute(QByteArrayView(whole).sliced(t.start, t.end - t.start), "shapeId", &has);
            if (has && std::find(shapeIds.begin(), shapeIds.end(), QByteArray(id).toLongLong()) != shapeIds.end()) drop = true;
        }
        if (t.selfClosing) {
            if (depth == 0) {
                ++children;
                if (!drop) {
                    kept += whole.mid(childStart, t.end - childStart);
                    ++keptCount;
                }
            }
        } else {
            ++depth;
        }
    }
    if (keptCount == children) return after;
    const QByteArray element = keptCount == 0 ? QByteArray() : whole.left(open.end) + kept + whole.mid(closeAt);
    return after.left(e.start) + element + after.mid(e.end);
}

// Generated elements (written with no prefix) in the sheet's own: "<cfRule" becomes "<x:cfRule" when the sheet's elements have the prefix "x:".
QByteArray withPrefix(const QByteArray &xml, const QByteArray &prefix)
{
    if (prefix.isEmpty()) return xml;
    static const QRegularExpression name(QStringLiteral("<(/?)([A-Za-z_][A-Za-z0-9_]*)(?=[\\s/>])"));
    return QString::fromUtf8(xml).replace(name, QStringLiteral("<\\1") + QString::fromUtf8(prefix) + QStringLiteral("\\2")).toUtf8();
}

namespace {

struct Child {
    qsizetype start = 0, end = 0;
    QByteArray local;
};

// The direct children of the element that is `element` (whole, with its tags).
std::vector<Child> childrenOf(const QByteArray &element, qsizetype *openEnd, qsizetype *closeStart)
{
    std::vector<Child> out;
    Tag t;
    qsizetype pos = 0;
    *openEnd = 0;
    *closeStart = element.size();
    if (!xmlscan::nextTag(element, pos, &t)) return out;
    *openEnd = t.end;
    if (t.selfClosing) return out;
    pos = t.end;
    int depth = 0;
    while (xmlscan::nextTag(element, pos, &t)) {
        pos = t.end;
        if (t.closing) {
            if (depth == 0) {
                *closeStart = t.start;
                break;
            }
            if (--depth == 0) out.back().end = t.end;
            continue;
        }
        if (depth == 0) {
            Child c;
            c.start = t.start;
            c.local = QByteArray(t.local);
            c.end = t.selfClosing ? t.end : -1;
            out.push_back(c);
        }
        if (!t.selfClosing) ++depth;
    }
    return out;
}

// The element with each of its children replaced by what `f` makes of it (nothing: taken out); the text between them stays.
template <typename F>
QByteArray rebuilt(const QByteArray &element, F f)
{
    qsizetype openEnd = 0, closeStart = 0;
    const std::vector<Child> kids = childrenOf(element, &openEnd, &closeStart);
    QByteArray out = element.left(openEnd);
    qsizetype at = openEnd;
    for (const Child &k : kids) {
        if (k.end < 0) continue;
        out += element.mid(at, k.start - at);
        at = k.end;
        out += f(k, element.mid(k.start, k.end - k.start));
    }
    return out + element.mid(at);
}

QByteArray withAttr(const QByteArray &element, const char *name, const QByteArray &value)
{
    Tag t;
    if (!xmlscan::nextTag(element, 0, &t)) return element;
    QByteArray open = element.left(t.end);
    setAttr(&open, name, value);
    return open + element.mid(t.end);
}

// The attribute of an element's first tag (found says whether it has it).
QString attrOf(const QByteArray &element, const char *name, bool *found = nullptr)
{
    Tag t;
    bool ok = false;
    QString out;
    if (xmlscan::nextTag(element, 0, &t)) {
        const QByteArrayView v = xmlscan::attribute(QByteArrayView(element).sliced(t.start, t.end - t.start), name, &ok);
        if (ok) out = xmlscan::unescape(v);
    }
    if (found) *found = ok;
    return out;
}

// The opening tag of an element, and the tag that closes it.
QByteArray openTagOf(const QByteArray &element)
{
    Tag t;
    return xmlscan::nextTag(element, 0, &t) ? element.left(t.end) : QByteArray();
}
QByteArray closeTagFor(const QByteArray &element)
{
    Tag t;
    return xmlscan::nextTag(element, 0, &t) ? QByteArray("</") + QByteArray(t.name) + ">" : QByteArray();
}

// The cells of a list of ranges as sorted names; `ok` is false when a part of it is not a range (the list is then left as it is).
QStringList sortedRanges(const QString &sqref, bool *ok = nullptr)
{
    QStringList out;
    if (ok) *ok = true;
    for (const QString &part : sqref.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
        CellRange r;
        if (parseRangeRef(part, &r)) {
            out << rangeName(r);
        } else {
            if (ok) *ok = false;
            out << part;
        }
    }
    out.sort();
    return out;
}

QStringList sortedRanges(const QVector<CellRange> &ranges)
{
    QStringList out;
    for (const CellRange &r : ranges) out << rangeName(r);
    out.sort();
    return out;
}

QString rangeText(const QVector<CellRange> &ranges)
{
    QStringList out;
    for (const CellRange &r : ranges) out << rangeName(r);
    return out.join(QLatin1Char(' '));
}

// The id an extension gives a rule of the main list (`x14:id` in the rule's extension list), or empty.
QString extensionIdOf(const QByteArray &rule)
{
    Tag t;
    qsizetype pos = 0;
    while (xmlscan::nextTag(rule, pos, &t)) {
        pos = t.end;
        if (t.closing || t.local != "id") continue;
        const qsizetype close = rule.indexOf('<', t.end);
        return close < 0 ? QString() : xmlscan::unescape(QByteArrayView(rule).sliced(t.end, close - t.end)).trimmed();
    }
    return QString();
}

// The text of an element (its first child's text, such as the cells of `xm:sqref`), and the element with it replaced.
QString textOfElement(const QByteArray &element)
{
    const qsizetype gt = element.indexOf('>'), lt = element.lastIndexOf('<');
    return gt > 0 && lt > gt ? xmlscan::unescape(QByteArrayView(element).sliced(gt + 1, lt - gt - 1)) : QString();
}
QByteArray withText(const QByteArray &element, const QString &text)
{
    const qsizetype gt = element.indexOf('>'), lt = element.lastIndexOf('<');
    return gt > 0 && lt > gt ? element.left(gt + 1) + xmlscan::escapeAttribute(text) + element.mid(lt) : element;
}

const char *kX14Uri = "78C0D931";

// What the numbering of a sheet's rules came to (see numberCondRules): the priority each rule has now.
struct CondNumbers {
    std::map<int, int> file;      // a rule of the main list that is kept: its priority in the file, to its priority now
    std::map<int, int> x14Only;   // a 2010 rule that has no rule of the main list: the same
    std::vector<int> made, restored;
};

// The elements of the tail named `local` that are children of the worksheet, each as its first and last byte.
std::vector<std::pair<qsizetype, qsizetype>> topLevelElements(const QByteArray &after, const char *local)
{
    std::vector<std::pair<qsizetype, qsizetype>> out;
    Tag t;
    qsizetype pos = 0;
    int depth = 0;
    while (xmlscan::nextTag(after, pos, &t)) {
        pos = t.end;
        if (t.closing) {
            if (--depth < 0) break;
            continue;
        }
        if (depth == 0 && t.local == local) {
            qsizetype end = t.end;
            if (!t.selfClosing) {
                qsizetype p = t.end;
                int d = 1;
                Tag c;
                while (d > 0 && xmlscan::nextTag(after, p, &c)) {
                    p = c.end;
                    if (c.closing) --d;
                    else if (!c.selfClosing) ++d;
                    end = c.end;
                }
                pos = end;
            }
            out.push_back({t.start, end});
            continue;
        }
        if (!t.selfClosing) ++depth;
    }
    return out;
}

// The rules of the main list the tail has: each one's priority and the id that ties it to its 2010 entry (empty for none).
std::vector<std::pair<int, QString>> mainRulesOf(const QByteArray &after)
{
    std::vector<std::pair<int, QString>> out;
    for (const auto &extent : topLevelElements(after, "conditionalFormatting")) {
        const QByteArray element = after.mid(extent.first, extent.second - extent.first);
        qsizetype openEnd = 0, closeStart = 0;
        for (const Child &k : childrenOf(element, &openEnd, &closeStart)) {
            if (k.local != "cfRule" || k.end < 0) continue;
            const QByteArray rule = element.mid(k.start, k.end - k.start);
            out.push_back({attrOf(rule, "priority").toInt(), extensionIdOf(rule)});
        }
    }
    return out;
}

// The priorities of the 2010 rules that have a priority and no rule of the main list (`ids` are the ids of those that have one).
std::vector<int> x14OnlyPriorities(const QByteArray &after, const std::set<QString> &ids)
{
    std::vector<int> out;
    for (const auto &extent : topLevelElements(after, "extLst")) {
        const QByteArray list = after.mid(extent.first, extent.second - extent.first);
        rebuilt(list, [&](const Child &k, const QByteArray &part) -> QByteArray {
            if (k.local != "ext" || !attrOf(part, "uri").contains(QLatin1String(kX14Uri))) return part;
            return rebuilt(part, [&](const Child &c, const QByteArray &container) -> QByteArray {
                if (c.local != "conditionalFormattings") return container;
                return rebuilt(container, [&](const Child &, const QByteArray &element) -> QByteArray {
                    return rebuilt(element, [&](const Child &r, const QByteArray &rule) -> QByteArray {
                        bool has = false;
                        const int p = attrOf(rule, "priority", &has).toInt();
                        if (r.local == "cfRule" && has && p > 0 && !ids.count(attrOf(rule, "id"))) out.push_back(p);
                        return rule;
                    });
                });
            });
        });
    }
    return out;
}

// Gives every rule of the sheet its priority, one to each: the file's rules in the order they had, but for the ones the person moved (see SheetChanges::condOrder). The rules of the list that did not move
// (the longest run that keeps the file's order) stay where they are among all the file's rules, those the list does not hold too; a rule that moved goes right after the rule before it in the list (before
// the next one that did not move, when it is the first), and a rule made or brought back goes after the rule before it, or first.
CondNumbers numberCondRules(const SheetChanges &edit, const std::vector<std::pair<int, QString>> &mainRules, const std::vector<int> &x14Only)
{
    enum Kind : quint64 { FileKind, X14Kind, MadeKind, RestoredKind };
    auto key = [](Kind kind, int n) { return (quint64(kind) << 32) | quint32(n); };
    std::vector<std::pair<std::pair<int, int>, quint64>> file;   // ((priority, main list first), the rule)
    std::set<int> inMain;
    for (const auto &r : mainRules)
        if (r.first > 0 && inMain.insert(r.first).second) file.push_back({{r.first, 0}, key(FileKind, r.first)});
    for (const int p : std::set<int>(x14Only.begin(), x14Only.end())) file.push_back({{p, 1}, key(X14Kind, p)});
    std::sort(file.begin(), file.end());
    std::map<int, int> madeFor;   // the rule of the file an edit took the place of: the rule made in its place
    for (const CondSlot &s : edit.condOrder)
        if (s.kind == CondSlot::Kind::Made && s.replaces > 0 && inMain.count(s.replaces) && edit.condRemoved.count(s.replaces)) madeFor.emplace(s.replaces, s.key);
    std::list<quint64> seq;
    std::unordered_map<quint64, std::list<quint64>::iterator> where;
    auto put = [&](std::list<quint64>::iterator at, quint64 k) { where[k] = seq.insert(at, k); };
    for (const auto &f : file) {
        const int p = f.first.first;
        if (f.first.second == 0 && edit.condRemoved.count(p)) {
            const auto in = madeFor.find(p);
            if (in != madeFor.end()) put(seq.end(), key(MadeKind, in->second));
        } else {
            put(seq.end(), f.second);
        }
    }
    // the list as the person has it, and which of its rules are in the file's sequence
    std::vector<quint64> list;
    for (const CondSlot &s : edit.condOrder)
        list.push_back(key(s.kind == CondSlot::Kind::File ? FileKind : s.kind == CondSlot::Kind::Made ? MadeKind : RestoredKind, s.key));
    std::unordered_map<quint64, qsizetype> placeInFile;
    {
        qsizetype n = 0;
        for (const quint64 k : seq) placeInFile[k] = n++;
    }
    // the rules of the list that did not move: the longest run of them that is in the file's order
    std::vector<qsizetype> inList;   // the places in the list of the rules that are in the sequence
    std::vector<qsizetype> filePlaces;
    for (qsizetype i = 0; i < qsizetype(list.size()); ++i) {
        const auto in = placeInFile.find(list[size_t(i)]);
        if (in == placeInFile.end()) continue;
        inList.push_back(i);
        filePlaces.push_back(in->second);
    }
    std::vector<qsizetype> tails, before(filePlaces.size(), -1);
    for (qsizetype i = 0; i < qsizetype(filePlaces.size()); ++i) {
        const auto at = std::lower_bound(tails.begin(), tails.end(), filePlaces[size_t(i)], [&](qsizetype t, qsizetype v) { return filePlaces[size_t(t)] < v; });
        before[size_t(i)] = at == tails.begin() ? -1 : *(at - 1);
        if (at == tails.end()) tails.push_back(i);
        else *at = i;
    }
    std::vector<bool> stays(list.size(), false);
    for (qsizetype i = tails.empty() ? -1 : tails.back(); i >= 0; i = before[size_t(i)]) stays[size_t(inList[size_t(i)])] = true;
    std::vector<bool> wasInFile(list.size(), false);
    for (const qsizetype i : inList) {
        wasInFile[size_t(i)] = true;
        if (!stays[size_t(i)]) {
            seq.erase(where[list[size_t(i)]]);
            where.erase(list[size_t(i)]);
        }
    }
    // the rules that moved, and those made or brought back, go in after the rule before them in the list
    bool havePrev = false;
    quint64 prev = 0;
    for (qsizetype i = 0; i < qsizetype(list.size()); ++i) {
        const quint64 k = list[size_t(i)];
        if (stays[size_t(i)]) {
            prev = k;
            havePrev = true;
            continue;
        }
        if (where.count(k)) continue;   // (a rule the list names twice: the first place it has)
        std::list<quint64>::iterator at = seq.begin();
        if (havePrev) {
            at = where.at(prev);
            ++at;
        } else if (wasInFile[size_t(i)]) {
            at = seq.end();
            for (qsizetype j = i + 1; j < qsizetype(list.size()); ++j)
                if (stays[size_t(j)]) {
                    at = where.at(list[size_t(j)]);
                    break;
                }
        }
        put(at, k);
        prev = k;
        havePrev = true;
    }
    // (made or brought back and not in the list: last)
    for (qsizetype i = 0; i < edit.condNew.size(); ++i)
        if (!where.count(key(MadeKind, int(i)))) put(seq.end(), key(MadeKind, int(i)));
    for (size_t i = 0; i < edit.condRestore.size(); ++i)
        if (!where.count(key(RestoredKind, int(i)))) put(seq.end(), key(RestoredKind, int(i)));
    CondNumbers out;
    out.made.assign(size_t(edit.condNew.size()), 0);
    out.restored.assign(edit.condRestore.size(), 0);
    int number = 0;
    for (const quint64 k : seq) {
        ++number;
        const int n = int(k & 0xFFFFFFFF);
        switch (Kind(k >> 32)) {
        case FileKind: out.file[n] = number; break;
        case X14Kind: out.x14Only[n] = number; break;
        case MadeKind:
            if (size_t(n) < out.made.size()) out.made[size_t(n)] = number;
            break;
        case RestoredKind:
            if (size_t(n) < out.restored.size()) out.restored[size_t(n)] = number;
            break;
        }
    }
    return out;
}

// One 2010 element (`x14:conditionalFormatting`) edited: its rules whose ids are in `gone` are taken out (and kept in `raw`), a rule's own priority (if it has one) goes up by the shift, and
// the cells follow the rule of the main list the id ties it to when that rule was trimmed. Empty when no rule is left.
QByteArray extensionElementEdited(const QByteArray &element, const SheetChanges &edit, const CondNumbers &numbers, const std::map<QString, int> &idToFilePriority, const std::set<QString> &gone, std::map<int, CondRaw> *raw)
{
    int rules = 0, left = 0;
    QVector<CellRange> ranges;
    bool haveRanges = false;
    QByteArray sqrefElement;
    std::vector<int> goneHere;
    const QByteArray open = openTagOf(element);
    QByteArray out = rebuilt(element, [&](const Child &k, const QByteArray &part) -> QByteArray {
        if (k.local == "sqref") {
            sqrefElement = part;
            return part;
        }
        if (k.local != "cfRule") return part;
        ++rules;
        const QString id = attrOf(part, "id");
        const auto owner = idToFilePriority.find(id);
        if (gone.count(id)) {
            if (raw && owner != idToFilePriority.end()) {
                CondRaw &r = (*raw)[owner->second];
                r.id = id;
                r.x14Open = open;
                r.x14Rule = part;
                goneHere.push_back(owner->second);
            }
            return QByteArray();
        }
        ++left;
        if (owner != idToFilePriority.end()) {
            const auto kept = edit.condRanges.find(owner->second);
            if (kept != edit.condRanges.end() && !haveRanges) {   // (the cells of the first of its rules that has some)
                ranges = kept->second;
                haveRanges = true;
            }
        }
        bool has = false;
        const int own = attrOf(part, "priority", &has).toInt();
        if (!has) return part;
        // (a rule tied to one of the main list has that rule's priority; the others are numbered with the rest)
        const auto tied = owner == idToFilePriority.end() ? numbers.file.end() : numbers.file.find(owner->second);
        const auto alone = numbers.x14Only.find(own);
        return withAttr(part, "priority", QByteArray::number(tied != numbers.file.end() ? tied->second : alone != numbers.x14Only.end() ? alone->second : own));
    });
    if (raw)
        for (const int p : goneHere) (*raw)[p].x14Sqref = sqrefElement;
    if (rules > 0 && left == 0) return QByteArray();
    if (haveRanges && !sqrefElement.isEmpty()) {
        bool ok = true;
        const QStringList now = sortedRanges(textOfElement(sqrefElement), &ok);
        if (ok && now != sortedRanges(ranges)) {
            // (the cells of the element are the trimmed cells of its rule)
            const qsizetype at = out.indexOf(sqrefElement);
            if (at >= 0) out = out.left(at) + withText(sqrefElement, rangeText(ranges)) + out.mid(at + sqrefElement.size());
        }
    }
    return out;
}

// The sheet's extension list edited: the 2010 rules as above, the ones brought back put in, and what is left empty taken out. Empty when the list goes.
QByteArray extensionListEdited(const QByteArray &extLst, const SheetChanges &edit, const CondNumbers &numbers, const std::map<QString, int> &idToFilePriority, const std::set<QString> &gone, std::map<int, CondRaw> *raw, const QByteArray &newX14 = QByteArray())
{
    // the entries brought back, as elements
    QByteArray back;
    for (size_t at = 0; at < edit.condRestore.size(); ++at) {
        const auto &r = edit.condRestore[at];
        if (r.second.x14Rule.isEmpty() || r.second.x14Open.isEmpty()) continue;
        bool has = false;
        attrOf(r.second.x14Rule, "priority", &has);
        QByteArray rule = has ? withAttr(r.second.x14Rule, "priority", QByteArray::number(numbers.restored[at])) : r.second.x14Rule;
        back += r.second.x14Open + rule + withText(r.second.x14Sqref, rangeText(r.first)) + closeTagFor(r.second.x14Open);
    }
    // (the 2010 entries of the rules made here: each carries its own declaration of the prefix, so that it reads in a container that has another)
    back += newX14;
    bool sawX14 = false;
    int exts = 0;
    QByteArray out = rebuilt(extLst, [&](const Child &k, const QByteArray &part) -> QByteArray {
        if (k.local != "ext" || !attrOf(part, "uri").contains(QLatin1String(kX14Uri))) {
            ++exts;
            return part;
        }
        sawX14 = true;
        int alive = 0;
        QByteArray ext = rebuilt(part, [&](const Child &c, const QByteArray &container) -> QByteArray {
            if (c.local != "conditionalFormattings") return container;
            QByteArray made = rebuilt(container, [&](const Child &, const QByteArray &element) -> QByteArray {
                const QByteArray now = extensionElementEdited(element, edit, numbers, idToFilePriority, gone, raw);
                if (!now.isEmpty()) ++alive;
                return now;
            });
            if (!back.isEmpty()) {
                const qsizetype close = made.lastIndexOf("</");
                if (close > 0) {
                    made = made.left(close) + back + made.mid(close);
                    ++alive;
                }
            }
            return alive ? made : QByteArray();
        });
        if (!alive) return QByteArray();   // (no 2010 rule is left: the extension goes)
        ++exts;
        return ext;
    });
    if (!sawX14 && !back.isEmpty()) {
        // (the file had none: the extension is made, with the prefix of the entries brought back)
        const QByteArray prefix = edit.condRestore.empty() ? QByteArray("x14:") : openTagOf(edit.condRestore.front().second.x14Open).mid(1, openTagOf(edit.condRestore.front().second.x14Open).indexOf(':'));
        const QByteArray ext = "<ext uri=\"{78C0D931-6437-407d-A8EE-F0AAD7539E65}\" xmlns:" + prefix.left(prefix.size() - 1) + "=\"http://schemas.microsoft.com/office/spreadsheetml/2009/9/main\"><" + prefix + "conditionalFormattings>"
                               + back + "</" + prefix + "conditionalFormattings></ext>";
        const qsizetype close = out.lastIndexOf("</");
        if (close > 0) {
            out = out.left(close) + ext + out.mid(close);
            ++exts;
        }
    }
    return exts ? out : QByteArray();
}

} // namespace

QByteArray dropEmptyExtensionRulesImpl(const QByteArray &extLst)
{
    // (an entry whose `sqref` has no cells in it goes, and what that leaves empty)
    int exts = 0;
    const QByteArray out = rebuilt(extLst, [&](const Child &k, const QByteArray &part) -> QByteArray {
        if (k.local == "ext" && attrOf(part, "uri").contains(QLatin1String("CCE6A557"))) {
            // (the 2010 rules of validation: an entry with no cells left goes, and the list and the extension with it when nothing is left)
            int validations = 0;
            const QByteArray ext = rebuilt(part, [&](const Child &c, const QByteArray &container) -> QByteArray {
                if (c.local != "dataValidations") return container;
                int left = 0;
                const QByteArray made = rebuilt(container, [&](const Child &, const QByteArray &entry) -> QByteArray {
                    qsizetype oe = 0, cs = 0;
                    for (const Child &e : childrenOf(entry, &oe, &cs))
                        if (e.local == "sqref" && (e.end < 0 || textOfElement(entry.mid(e.start, e.end - e.start)).trimmed().isEmpty())) return QByteArray();
                    ++left;
                    return entry;
                });
                validations += left;
                return left ? withAttr(made, "count", QByteArray::number(left)) : QByteArray();
            });
            if (!validations) return QByteArray();
            ++exts;
            return ext;
        }
        if (k.local != "ext" || !attrOf(part, "uri").contains(QLatin1String(kX14Uri))) {
            ++exts;
            return part;
        }
        int alive = 0;
        const QByteArray ext = rebuilt(part, [&](const Child &c, const QByteArray &container) -> QByteArray {
            if (c.local != "conditionalFormattings") return container;
            const QByteArray made = rebuilt(container, [&](const Child &, const QByteArray &element) -> QByteArray {
                bool emptyCells = false;
                qsizetype oe = 0, cs = 0;
                for (const Child &e : childrenOf(element, &oe, &cs))
                    if (e.local == "sqref" && e.end > 0 && textOfElement(element.mid(e.start, e.end - e.start)).trimmed().isEmpty()) emptyCells = true;
                if (emptyCells) return QByteArray();
                ++alive;
                return element;
            });
            return alive ? made : QByteArray();
        });
        if (!alive) return QByteArray();
        ++exts;
        return ext;
    });
    return exts ? out : QByteArray();
}

namespace {

// Generated elements need nothing here: see tailWithCondEdit.

} // namespace

// The tail with the rules of conditional formatting edited as `edit` says (see SheetChanges::condEdit): the file's elements kept as they are, apart from the priorities, the trimmed cells, and the
// rules taken away (kept in `edit.condRawOut` as they were); the rules made here and those brought back put in first; the 2010 rules of the extension list the same way.
QByteArray tailWithCondEdit(const QByteArray &after, const SheetChanges &edit, const QByteArray &prefix)
{
    static const QList<QByteArray> later = {"dataValidations", "hyperlinks", "printOptions", "pageMargins", "pageSetup", "headerFooter", "rowBreaks", "colBreaks", "customProperties", "cellWatches",
                                            "ignoredErrors", "smartTags", "drawing", "legacyDrawing", "legacyDrawingHF", "drawingHF", "picture", "oleObjects", "controls", "webPublishItems", "tableParts", "extLst"};
    // (every rule of the sheet gets its priority from one numbering: what the extension list and the main list say of each other must agree)
    std::vector<std::pair<int, QString>> mainRules = mainRulesOf(after);
    std::set<QString> mainIds;
    for (const auto &r : mainRules)
        if (!r.second.isEmpty()) mainIds.insert(r.second);
    const CondNumbers numbers = numberCondRules(edit, mainRules, x14OnlyPriorities(after, mainIds));
    if (edit.condFinalOut) {
        edit.condFinalOut->file = numbers.file;
        edit.condFinalOut->made = numbers.made;
        edit.condFinalOut->restored = numbers.restored;
    }
    QByteArray generated, newX14;
    if (!edit.condNew.isEmpty()) {
        // (the ids that tie a data bar to its 2010 entry go on from the highest one of ours the file has)
        int idBase = 0;
        for (qsizetype at = after.indexOf("{00000000-0000-4000-8000-"); at >= 0; at = after.indexOf("{00000000-0000-4000-8000-", at + 1))
            idBase = std::max(idBase, after.mid(at + 25, 12).toInt(nullptr, 16));
        QByteArray extensions;
        QVector<CondRule> made = edit.condNew;
        for (qsizetype i = 0; i < made.size(); ++i) made[i].priority = numbers.made[size_t(i)];
        generated = withPrefix(conditionalFormatsXml(made, &extensions, idBase), prefix);
        const QByteArray open = "<x14:conditionalFormattings>", close = "</x14:conditionalFormattings>";
        const qsizetype from = extensions.indexOf(open), to = extensions.lastIndexOf(close);
        if (from >= 0 && to > from) {
            newX14 = extensions.mid(from + open.size(), to - from - open.size());
            newX14.replace("<x14:conditionalFormatting ", "<x14:conditionalFormatting xmlns:x14=\"http://schemas.microsoft.com/office/spreadsheetml/2009/9/main\" ");
        }
    }
    for (size_t at = 0; at < edit.condRestore.size(); ++at) {
        const auto &r = edit.condRestore[at];
        QByteArray o = r.second.open;
        setAttr(&o, "sqref", xmlscan::escapeAttribute(rangeText(r.first)));
        generated += o + withAttr(r.second.rule, "priority", QByteArray::number(numbers.restored[at])) + closeTagFor(r.second.open);
    }
    std::map<int, CondRaw> rawLocal;
    std::map<QString, int> idToFilePriority;   // the id of the 2010 entry of a rule of the main list, to the rule's priority in the file
    std::set<QString> goneIds;
    QByteArray out;
    qsizetype copied = 0, insertAt = -1, firstAt = -1;
    Tag t;
    qsizetype pos = 0;
    int depth = 0;
    bool haveExt = false;
    while (xmlscan::nextTag(after, pos, &t)) {
        pos = t.end;
        if (t.closing) {
            if (--depth < 0) {
                if (insertAt < 0) insertAt = t.start;
                break;
            }
            continue;
        }
        if (depth == 0 && (t.local == "conditionalFormatting" || t.local == "extLst") && !t.selfClosing) {
            qsizetype p = t.end, end = t.end;
            int d = 1;
            Tag c;
            while (d > 0 && xmlscan::nextTag(after, p, &c)) {
                p = c.end;
                if (c.closing) --d;
                else if (!c.selfClosing) ++d;
                end = c.end;
            }
            pos = end;
            if (t.local == "extLst") {
                haveExt = true;
                if (insertAt < 0) insertAt = t.start;
                continue;   // (edited below, once the ids of the main list are known)
            }
            const QByteArray element = after.mid(t.start, end - t.start);
            const QByteArray open = openTagOf(element);
            const QStringList here = sortedRanges(attrOf(open, "sqref"));
            struct Kept {
                QByteArray rule;
                int filePriority;
                QStringList ranges;
                QVector<CellRange> now;
                bool trimmed;
            };
            std::vector<Kept> kept;
            qsizetype openEnd = 0, closeStart = 0;
            const std::vector<Child> kids = childrenOf(element, &openEnd, &closeStart);
            for (const Child &k : kids) {
                if (k.local != "cfRule" || k.end < 0) continue;
                const QByteArray rule = element.mid(k.start, k.end - k.start);
                const int filePriority = attrOf(rule, "priority").toInt();
                const QString id = extensionIdOf(rule);
                if (!id.isEmpty()) idToFilePriority[id] = filePriority;
                if (edit.condRemoved.count(filePriority)) {
                    CondRaw &r = rawLocal[filePriority];
                    r.priority = filePriority;
                    r.open = open;
                    r.rule = rule;
                    r.id = id;
                    if (!id.isEmpty()) goneIds.insert(id);
                    continue;
                }
                const auto now = edit.condRanges.find(filePriority);
                const QStringList mine = now == edit.condRanges.end() ? here : sortedRanges(now->second);
                const auto numbered = numbers.file.find(filePriority);
                kept.push_back({withAttr(rule, "priority", QByteArray::number(numbered != numbers.file.end() ? numbered->second : filePriority)), filePriority, mine, now == edit.condRanges.end() ? QVector<CellRange>() : now->second, mine != here});
            }
            QByteArray made;
            bool allSame = true;
            for (const Kept &k : kept) allSame = allSame && !k.trimmed;
            if (kept.empty()) {
                made.clear();
            } else if (allSame) {
                // (the element as it was, its rules with their new priorities)
                size_t next = 0;
                made = rebuilt(element, [&](const Child &k, const QByteArray &part) -> QByteArray {
                    if (k.local != "cfRule") return part;
                    if (edit.condRemoved.count(attrOf(part, "priority").toInt())) return QByteArray();
                    return kept[next++].rule;
                });
            } else {
                // (rules whose cells are not the element's go in elements of their own, in the same form: one rule, one list of cells; bounded by what a clear may make)
                const QByteArray close = closeTagFor(element);
                for (const Kept &k : kept) {
                    QByteArray o = open;
                    if (k.trimmed) setAttr(&o, "sqref", xmlscan::escapeAttribute(rangeText(k.now)));
                    made += o + k.rule + close;
                }
            }
            if (firstAt < 0) firstAt = out.size() + (t.start - copied);
            out += after.mid(copied, t.start - copied) + made;
            copied = end;
            continue;
        }
        if (depth == 0 && insertAt < 0 && later.contains(QByteArray(t.local))) insertAt = t.start;
        if (!t.selfClosing) ++depth;
    }
    QByteArray result = out + after.mid(copied);
    // the extension list: found again (the elements above moved what follows them)
    std::map<int, CondRaw> rawX14;
    bool restoreX14 = false;
    for (const auto &r : edit.condRestore) restoreX14 = restoreX14 || !r.second.x14Rule.isEmpty();
    {
        Tag e;
        qsizetype q = 0;
        int dd = 0;
        bool done = false;
        while (!done && xmlscan::nextTag(result, q, &e)) {
            q = e.end;
            if (e.closing) {
                if (--dd < 0) {
                    if ((restoreX14 || !newX14.isEmpty()) && !haveExt) {
                        // (no extension list in the file: one is made at the end, for the 2010 entries brought back or made here)
                        const QByteArray list = extensionListEdited("<extLst></extLst>", edit, numbers, idToFilePriority, goneIds, &rawX14, newX14);
                        result = result.left(e.start) + list + result.mid(e.start);
                    }
                    break;
                }
                continue;
            }
            if (dd == 0 && e.local == "extLst" && !e.selfClosing) {
                qsizetype p = e.end, end = e.end;
                int d = 1;
                Tag c;
                while (d > 0 && xmlscan::nextTag(result, p, &c)) {
                    p = c.end;
                    if (c.closing) --d;
                    else if (!c.selfClosing) ++d;
                    end = c.end;
                }
                const QByteArray list = result.mid(e.start, end - e.start);
                result = result.left(e.start) + extensionListEdited(list, edit, numbers, idToFilePriority, goneIds, &rawX14, newX14) + result.mid(end);
                done = true;
                continue;
            }
            if (!e.selfClosing) ++dd;
        }
    }
    // what was taken away is told to whoever asked, with the 2010 parts that went with each rule
    if (edit.condRawOut) {
        for (auto &entry : rawX14) {
            CondRaw &r = rawLocal[entry.first];
            r.id = entry.second.id;
            r.x14Open = entry.second.x14Open;
            r.x14Rule = entry.second.x14Rule;
            r.x14Sqref = entry.second.x14Sqref;
        }
        for (const auto &entry : rawLocal) (*edit.condRawOut)[entry.first] = entry.second;
    }
    if (generated.isEmpty()) return result;
    if (firstAt >= 0) return result.left(firstAt) + generated + result.mid(firstAt);
    // no element of the file: where the format has them (before what comes after in the schema)
    const TopElement top = findTopElement(result, "conditionalFormatting", later);
    if (top.insertAt < 0) return result;
    return result.left(top.insertAt) + generated + result.mid(top.insertAt);
}

// The links of the tail: those with the ranges in `unlinks` taken out, `links` put in at the end of the container (made, where the format has it, if the file has none, and taken out when
// nothing is left in it).
QByteArray tailWithLinks(const QByteArray &after, const std::vector<CellRange> &unlinks, const std::vector<LinkSpec> &links, const QByteArray &prefix)
{
    static const QList<QByteArray> later = {"printOptions", "pageMargins", "pageSetup", "headerFooter", "rowBreaks", "colBreaks", "customProperties", "cellWatches", "ignoredErrors", "smartTags",
                                            "drawing", "legacyDrawing", "legacyDrawingHF", "drawingHF", "picture", "oleObjects", "controls", "webPublishItems", "tableParts", "extLst"};
    QByteArray added;
    for (const LinkSpec &l : links) {
        added += "<" + prefix + "hyperlink ref=\"" + rangeName(l.range).toLatin1() + "\"";
        if (!l.relId.isEmpty()) added += " xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" r:id=\"" + xmlscan::escapeAttribute(l.relId) + "\"";
        if (!l.location.isEmpty()) added += " location=\"" + xmlscan::escapeAttribute(l.location) + "\"";
        if (!l.tip.isEmpty()) added += " tooltip=\"" + xmlscan::escapeAttribute(l.tip) + "\"";
        if (!l.display.isEmpty()) added += " display=\"" + xmlscan::escapeAttribute(l.display) + "\"";
        added += "/>";
    }
    const TopElement e = findTopElement(after, "hyperlinks", later);
    if (e.start < 0 || e.end < 0) {
        if (added.isEmpty() || e.insertAt < 0 || e.start >= 0) return after;
        return after.left(e.insertAt) + "<" + prefix + "hyperlinks>" + added + "</" + prefix + "hyperlinks>" + after.mid(e.insertAt);
    }
    // the container: its links, those not taken out kept as they are
    const QByteArray container = after.mid(e.start, e.end - e.start);
    Tag open;
    if (!xmlscan::nextTag(container, 0, &open)) return after;
    QByteArray kept;
    qint64 count = 0;
    if (!open.selfClosing) {
        Tag t;
        qsizetype pos = open.end;
        int depth = 0;
        while (xmlscan::nextTag(container, pos, &t)) {
            pos = t.end;
            if (t.closing) {
                if (--depth < 0) break;
                continue;
            }
            if (depth == 0 && t.local == "hyperlink") {
                qsizetype end = t.end;
                if (!t.selfClosing) {
                    Tag c;
                    qsizetype p2 = t.end;
                    int d2 = 1;
                    while (d2 > 0 && xmlscan::nextTag(container, p2, &c)) {
                        p2 = c.end;
                        if (c.closing) --d2;
                        else if (!c.selfClosing) ++d2;
                    }
                    end = p2;
                    pos = p2;
                }
                CellRange r;
                bool found = false;
                const QByteArrayView ref = xmlscan::attribute(QByteArrayView(container).sliced(t.start, t.end - t.start), "ref", &found);
                const bool gone = found && parseRangeRef(xmlscan::unescape(ref), &r) && std::find(unlinks.begin(), unlinks.end(), r) != unlinks.end();
                if (!gone) {
                    kept += container.mid(t.start, end - t.start);
                    ++count;
                }
                continue;
            }
            if (!t.selfClosing) ++depth;
        }
    }
    if (kept.isEmpty() && added.isEmpty()) return after.left(e.start) + after.mid(e.end);
    (void)count;
    return after.left(e.start) + "<" + prefix + "hyperlinks>" + kept + added + "</" + prefix + "hyperlinks>" + after.mid(e.end);
}

// What follows a sheet's cells with the links to its tables' parts changed: the ones with these relationship ids taken out, the ones in `add` put in (the element and its count are made if
// the sheet has none, where the format has it: after everything but the extension list, and gone when no table is left).
QByteArray tailWithTableParts(const QByteArray &after, const std::vector<QString> &add, const std::vector<QString> &remove, const QByteArray &prefix)
{
    Tag t;
    qsizetype pos = 0, existingStart = -1, existingEnd = -1, insertAt = -1;
    int depth = 0;
    QByteArray openTag;
    QByteArrayList kept;
    while (xmlscan::nextTag(after, pos, &t)) {
        pos = t.end;
        if (t.closing) {
            if (--depth < 0) {
                if (insertAt < 0) insertAt = t.start;   // </worksheet>
                break;
            }
            if (depth == 0 && existingStart >= 0 && existingEnd < 0 && t.local == "tableParts") existingEnd = t.end;
            continue;
        }
        if (depth == 0) {
            if (t.local == "tableParts" && existingStart < 0) {
                existingStart = t.start;
                openTag = after.mid(t.start, t.end - t.start);
                if (t.selfClosing) existingEnd = t.end;
            } else if (insertAt < 0 && t.local == "extLst") {
                insertAt = t.start;
            }
        } else if (depth == 1 && existingStart >= 0 && existingEnd < 0 && t.local == "tablePart") {
            const QByteArray tag = after.mid(t.start, t.end - t.start);
            static const QRegularExpression idAttr(QStringLiteral("\\s[A-Za-z_][\\w.-]*:id\\s*=\\s*(?:\"([^\"]*)\"|'([^']*)')"));
            const QRegularExpressionMatch m = idAttr.match(QString::fromUtf8(tag));
            const QString id = m.hasMatch() ? (m.captured(1).isEmpty() ? m.captured(2) : m.captured(1)) : QString();
            if (std::find(remove.begin(), remove.end(), xmlscan::unescape(id.toUtf8())) == remove.end()) kept.push_back(tag);
        }
        if (!t.selfClosing) ++depth;
    }
    for (const QString &id : add)
        kept.push_back("<" + prefix + "tablePart xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" r:id=\"" + xmlscan::escapeAttribute(id) + "\"/>");
    QByteArray generated;
    if (!kept.isEmpty()) {
        generated = "<" + prefix + "tableParts count=\"" + QByteArray::number(qulonglong(kept.size())) + "\">";
        for (const QByteArray &k : kept) generated += k;
        generated += "</" + prefix + "tableParts>";
    }
    if (existingStart >= 0 && existingEnd >= 0) return after.left(existingStart) + generated + after.mid(existingEnd);
    if (generated.isEmpty() || insertAt < 0) return after;
    return after.left(insertAt) + generated + after.mid(insertAt);
}

// The tail with the sparklines' extension made, replaced, or taken out (the extension list is made, where the format has it, when there is none, and goes when nothing is left in it).
// (`ext` is the entry, whole; `uri` names the one the file has, and `childName`, when there is one, names a child that makes an entry of another uri the same kind.)
QByteArray tailWithExtensionEntry(const QByteArray &after, QByteArray ext, const QByteArray &prefix, const QByteArray &uri, const QByteArray &childName)
{
    if (!prefix.isEmpty()) {
        ext.replace("<ext ", "<" + prefix + "ext ");
        ext.replace("</ext>", "</" + prefix + "ext>");
    }
    Tag t;
    qsizetype pos = 0, listStart = -1, listEnd = -1, listClose = -1, worksheetClose = -1, openExt = -1;
    bool openIsMine = false;
    std::vector<std::pair<qsizetype, qsizetype>> mine;   // the sparklines' extensions (a file may have more than one: the first takes the groups, the others go)
    int depth = 0;
    bool listSelfClosing = false;
    while (xmlscan::nextTag(after, pos, &t)) {
        pos = t.end;
        if (t.closing) {
            if (--depth < 0) {
                worksheetClose = t.start;
                break;
            }
            if (depth == 0 && t.local == "extLst" && listStart >= 0 && listEnd < 0) {
                listEnd = t.end;
                listClose = t.start;
            }
            if (depth == 1 && t.local == "ext" && openExt >= 0) {
                if (openIsMine) mine.push_back({openExt, t.end});
                openExt = -1;
                openIsMine = false;
            }
            continue;
        }
        if (depth == 0 && t.local == "extLst" && listStart < 0) {
            listStart = t.start;
            if (t.selfClosing) {
                listEnd = t.end;
                listSelfClosing = true;
            }
        } else if (depth == 1 && listStart >= 0 && listEnd < 0 && t.local == "ext" && openExt < 0) {
            const QByteArray tag = after.mid(t.start, t.end - t.start);
            const bool named = tag.contains(uri);
            if (t.selfClosing) {
                if (named) mine.push_back({t.start, t.end});
            } else {
                openExt = t.start;
                openIsMine = named;
            }
        } else if (depth == 2 && openExt >= 0 && !childName.isEmpty() && t.local == childName) {
            openIsMine = true;
        }
        if (!t.selfClosing) ++depth;
    }
    if (!mine.empty()) {
        QByteArray out = after;
        for (int i = int(mine.size()) - 1; i >= 0; --i) out = out.left(mine[size_t(i)].first) + (i == 0 ? ext : QByteArray()) + out.mid(mine[size_t(i)].second);
        // (an extension list with nothing left in it is taken out)
        if (ext.isEmpty() && listStart >= 0) {
            Tag in;
            qsizetype p = listStart;
            int children = 0, d = 0;
            bool started = false;
            while (xmlscan::nextTag(out, p, &in)) {
                p = in.end;
                if (in.closing) {
                    if (--d <= 0) break;
                    continue;
                }
                if (started && d == 1) ++children;
                started = true;
                if (!in.selfClosing) ++d;
                else if (d == 0) break;
            }
            if (children == 0) {
                const QByteArray closeTag = "</" + prefix + "extLst>";
                const qsizetype closeAt = out.indexOf(closeTag, listStart);
                if (closeAt >= 0) return out.left(listStart) + out.mid(closeAt + closeTag.size());
            }
        }
        return out;
    }
    if (ext.isEmpty()) return after;
    if (listStart >= 0 && listEnd >= 0 && !listSelfClosing) return after.left(listClose) + ext + after.mid(listClose);
    const QByteArray list = "<" + prefix + "extLst>" + ext + "</" + prefix + "extLst>";
    if (listSelfClosing) return after.left(listStart) + list + after.mid(listEnd);
    if (worksheetClose < 0) return after;
    return after.left(worksheetClose) + list + after.mid(worksheetClose);
}

// The tail with the sparklines' extension made, replaced, or taken out.
QByteArray tailWithSparklines(const QByteArray &after, const QVector<SparklineGroup> &groups, const QByteArray &prefix)
{
    return tailWithExtensionEntry(after, sparklineExtensionXml(groups), prefix, sparklineExtensionUri(), QByteArray());
}

// The tail with the extension entry that holds the rules of validation that read other sheets made from `rules`, replaced, or taken out.
QByteArray tailWithValidationExtension(const QByteArray &after, const QVector<Validation> &rules, const QByteArray &prefix)
{
    if (!prefix.isEmpty()) return after;   // (as for the main list)
    QByteArray ext = validationsExtensionXml(rules);
    // (what the file's own container says besides the count, such as a window position, is kept: the plain attributes of the first one, up to a fixed length)
    const qsizetype at = after.indexOf("<x14:dataValidations ");
    if (at >= 0 && !ext.isEmpty()) {
        const qsizetype open = at, close = after.indexOf('>', at);
        QByteArray carried;
        if (open >= 0 && close > open) {
            const QByteArray tag = after.mid(at, close - at);
            qsizetype i = tag.indexOf(' ');
            while (i >= 0 && i < tag.size() && carried.size() < 1000) {
                while (i < tag.size() && (tag[i] == ' ' || tag[i] == '\t' || tag[i] == '\n' || tag[i] == '\r')) ++i;
                const qsizetype eq = tag.indexOf('=', i);
                if (eq < 0 || tag.mid(eq + 1, 1) != "\"") break;
                const qsizetype end = tag.indexOf('"', eq + 2);
                if (end < 0) break;
                const QByteArray name = tag.mid(i, eq - i).trimmed(), value = tag.mid(eq + 2, end - eq - 2);
                bool plain = !name.isEmpty() && name != "count";
                for (const char c : name) plain = plain && (std::isalnum(static_cast<unsigned char>(c)) || c == '_');
                if (plain && value.size() < 200) carried += " " + name + "=\"" + value + "\"";
                i = end + 1;
            }
        }
        ext.replace("<x14:dataValidations ", "<x14:dataValidations" + carried + " ");
    }
    return tailWithExtensionEntry(after, ext, prefix, "{CCE6A557-97BC-4b89-ADB6-D9C93CAAB3DF}", "dataValidations");
}

class Patcher {
public:
    Patcher(QIODevice *in, PartSink *out, const SheetChanges &changes, bool hasShared, const std::atomic<bool> *cancel) : m_in(in), m_out(out), m_hasShared(hasShared), m_cancel(cancel)
    {
        // by row
        for (const SavedCell &c : changes.cells) {
            RowEdits &r = rowFor(c.row);
            r.items.push_back({c.col, &c, nullptr});
            m_cells.push_back(&c);
        }
        for (const SavedResult &c : changes.results) {
            RowEdits &r = rowFor(c.row);
            r.items.push_back({c.col, nullptr, &c});
        }
        for (const RowProps &p : changes.rows) rowFor(p.row).props = &p;
        if (changes.replaceColumns) m_columns = &changes.columns;
        if (changes.replaceMerges) m_merges = &changes.merges;
        if (changes.replaceValidations) m_validations = &changes.validations;
        m_validationExtension = changes.replaceValidations && changes.replaceValidationExtension;
        if (changes.replaceIgnoredErrors) m_ignored = &changes.ignoredErrors;
        if (changes.replaceScenarios) m_scenarios = &changes.scenarios;
        if (changes.setPage) m_page = &changes.page;
        m_drawingId = changes.drawingRelId.toLatin1();
        m_addTables = &changes.addTableRels;
        m_removeTables = &changes.removeTableRels;
        if (changes.replaceFormat) m_format = &changes.format;
        m_formatOutline = changes.formatOutline;
        if (changes.replaceTabColor) m_tabColor = &changes.tabColor;
        if (changes.replaceAutoFilter) m_filter = &changes.autoFilter;
        m_showRows = changes.showRows;
        m_showFirst = changes.showFirst;
        m_showLast = changes.showLast;
        m_filterMode = changes.filterMode;
        m_tabSelected = changes.tabSelected;
        m_viewKind = changes.viewKind;
        if (changes.setPane) m_pane = &changes.pane;
        m_dropPivotSelection = changes.dropPivotSelection;
        m_hfSet = changes.hfSet;
        m_hfRel = changes.hfRel.toLatin1();
        m_bgSet = changes.bgSet;
        m_bgRel = changes.bgRel.toLatin1();
        if (changes.oleSet) m_ole = &changes.ole;
        if (changes.replaceSparklines) m_sparklines = &changes.sparklines;
        if (changes.condEdit) m_cond = &changes;
        m_legacyId = changes.legacyRelId.toLatin1();
        for (const FormControl &c : changes.controlsNow)
            if (c.removed && !c.isNew) m_dropControls.push_back(c.shapeId);
        if (!changes.unlinks.empty() || !changes.links.empty()) {
            m_unlinks = &changes.unlinks;
            m_links = &changes.links;
        }
        if (changes.setProtection) m_protection = &changes.protection;
        m_viewZoom = changes.viewZoom;
        m_viewNormalZoom = changes.viewNormalZoom;
        for (RowEdits &r : m_rows) {
            std::stable_sort(r.items.begin(), r.items.end(), [](const Item &a, const Item &b) { return a.col < b.col; });
            // (one item for a cell: a changed cell stands over a result)
            std::vector<Item> merged;
            for (const Item &it : r.items) {
                if (!merged.empty() && merged.back().col == it.col) {
                    if (it.cell) merged.back() = it;
                } else {
                    merged.push_back(it);
                }
            }
            r.items = std::move(merged);
        }
        std::sort(m_rows.begin(), m_rows.end(), [](const RowEdits &a, const RowEdits &b) { return a.row < b.row; });
    }

    bool run(QString *error)
    {
        m_error = error;
        if (!head()) return false;
        if (!rows()) return false;
        return tail();
    }

private:
    RowEdits &rowFor(quint32 row)
    {
        if (!m_rows.empty() && m_rows.back().row == row) return m_rows.back();
        const auto found = m_rowAt.find(row);
        if (found != m_rowAt.end()) return m_rows[found->second];
        m_rowAt.emplace(row, m_rows.size());
        m_rows.push_back(RowEdits{row, {}});
        return m_rows.back();
    }

    bool fail(const QString &why)
    {
        if (m_error && m_error->isEmpty()) *m_error = why;
        return false;
    }

    // ---- the buffer: [0, m_written) is done with, [m_written, m_cur) is passed on as it is (and not yet written), the rest is not yet looked at
    bool fill()
    {
        if (m_eof) return false;
        const qsizetype old = m_buf.size();
        m_buf.resize(old + kChunk);
        const qint64 n = m_in->read(m_buf.data() + old, kChunk);
        if (n <= 0) {
            m_buf.resize(old);
            m_eof = true;
            if (n < 0) m_failed = true;
            return false;
        }
        m_buf.resize(old + qsizetype(n));
        return true;
    }

    void flushPending()
    {
        if (m_cur > m_written) {
            m_out->write(m_buf.constData() + m_written, m_cur - m_written);
            m_written = m_cur;
        }
    }

    // Lets go of what is done with (at a place where no position into the buffer is kept).
    void compact()
    {
        if (m_written < kChunk) return;
        m_buf.remove(0, m_written);
        m_cur -= m_written;
        m_written = 0;
    }

    void put(const QByteArray &bytes)
    {
        flushPending();
        if (!bytes.isEmpty()) m_out->write(bytes.constData(), bytes.size());
    }

    bool nextTag(qsizetype from, Tag *tag)
    {
        for (;;) {
            if (xmlscan::nextTag(m_buf, from, tag)) return true;
            if (!fill()) return false;
        }
    }

    bool find(const QByteArray &what, qsizetype from, qsizetype *at)
    {
        for (;;) {
            const qsizetype i = m_buf.indexOf(what, from);
            if (i >= 0) {
                *at = i;
                return true;
            }
            from = std::max(from, qsizetype(m_buf.size()) - what.size() + 1);
            if (!fill()) return false;
        }
    }

    // The closing tag of an element that begins (its open tag ends) at `from`, the first that is a tag: one inside a comment or a CDATA section is not. The plain search is exact unless
    // a comment or a CDATA section begins before the tag it found, and then the tags are walked (the pieces the sections hold are passed over). `at` is where the tag begins.
    bool closeOfElement(const QByteArray &closeTag, QByteArrayView local, qsizetype from, qsizetype *at)
    {
        if (!find(closeTag, from, at)) return false;
        if (QByteArrayView(m_buf).mid(from, *at - from).indexOf("<!") < 0) return true;
        qsizetype pos = from;
        Tag t;
        for (;;) {
            if (!nextTag(pos, &t)) return false;
            pos = t.end;
            if (t.closing && t.local == local) {
                *at = t.start;
                return true;
            }
        }
    }

    bool cancelled() const { return m_cancel && m_cancel->load(std::memory_order_relaxed); }

    // ---- the part before the rows
    bool head()
    {
        qsizetype pos = 0;
        Tag t;
        qsizetype dimStart = -1, dimEnd = -1;
        for (;;) {
            if (!nextTag(pos, &t)) return fail(m_failed ? QCoreApplication::translate("jp::office::sheet::Save", "The sheet's part is damaged.") : QCoreApplication::translate("jp::office::sheet::Save", "The sheet's file has no place for cells in it, so it can't be saved."));
            pos = t.end;
            if (t.closing) continue;
            if (t.local == "dimension" && dimStart < 0) {
                dimStart = t.start;
                dimEnd = t.end;
            }
            if (t.local == "sheetData") break;
        }
        m_prefix = QByteArray(xmlscan::prefixOf(t.name));
        const qsizetype dataStart = t.start;
        const bool selfClosed = t.selfClosing;
        const qsizetype dataEnd = t.end;
        QByteArray before = m_buf.left(dataStart);
        if (dimStart >= 0 && !m_cells.empty()) before = withDimension(before, dimStart, dimEnd);
        if (m_tabColor) before = tabColorFromChange(before, *m_tabColor, m_prefix);
        if (m_format && m_format->summaryEdited) before = outlinePrFromChange(before, m_format->summaryBelow, m_format->summaryRight, m_format->applyStyles, m_prefix);
        if (m_filterMode >= 0) before = filterModeFromChange(before, m_filterMode != 0, m_prefix);
        if (m_tabSelected >= 0) before = tabSelectedFromChange(before, m_tabSelected != 0, m_prefix);
        if (m_viewKind >= 0) before = viewKindFromChange(before, m_viewKind, m_viewZoom, m_viewNormalZoom, m_prefix);
        if (m_pane) before = paneFromChange(before, *m_pane, m_prefix);
        if (m_dropPivotSelection && before.contains("pivotSelection")) before = withoutPivotSelections(before);
        if (m_format) before = formatFromChange(before, *m_format, m_prefix, m_formatOutline);
        if (m_columns) before = columnsFromRuns(before, *m_columns, m_prefix);
        if (m_page) before = patchFitToPageHead(before, *m_page);
        put(before);
        m_written = m_cur = dataStart;
        if (selfClosed) {
            // an empty sheetData: opened, given its rows, and closed
            QByteArray open = m_buf.mid(dataStart, dataEnd - dataStart);
            open.chop(2);
            while (!open.isEmpty() && (open.back() == ' ' || open.back() == '\t' || open.back() == '\n' || open.back() == '\r')) open.chop(1);
            put(open + ">");
            m_written = m_cur = dataEnd;
            if (!newRowsFrom(0, 0xFFFFFFFFu)) return false;
            put("</" + m_prefix + "sheetData>");
            m_afterData = true;
            m_dataClosed = true;
        } else {
            m_cur = dataEnd;
        }
        return true;
    }

    QByteArray withDimension(const QByteArray &before, qsizetype tagStart, qsizetype tagEnd)
    {
        const QByteArray tag = before.mid(tagStart, tagEnd - tagStart);
        qsizetype vs = 0, ve = 0;
        if (!xmlscan::attributeValue(tag, "ref", &vs, &ve)) return before;
        const QString ref = QString::fromLatin1(tag.mid(vs, ve - vs));
        CellRange range;
        if (!parseRangeRef(ref, &range)) return before;
        CellRange now = range;
        for (const SavedCell *c : m_cells) {
            if (c->value.kind == SavedValue::Kind::Empty && !c->isFormula && c->style == 0) continue;
            now.row1 = std::min(now.row1, c->row);
            now.row2 = std::max(now.row2, c->row);
            now.col1 = std::min<quint32>(now.col1, c->col);
            now.col2 = std::max<quint32>(now.col2, c->col);
        }
        if (now == range) return before;
        QByteArray out = before;
        out.replace(tagStart + vs, ve - vs, rangeName(now).toLatin1());
        return out;
    }

    // ---- the rows
    bool rows()
    {
        if (m_afterData) return true;
        quint32 lastRow = 0;   // the row number (from 1) of the last row element
        size_t next = 0;       // the first of the changed rows not yet written
        for (;;) {
            if (cancelled()) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The save was stopped."));
            if (m_cur - m_written > kChunk) flushPending();
            compact();
            Tag t;
            if (!nextTag(m_cur, &t)) return fail(m_failed ? QCoreApplication::translate("jp::office::sheet::Save", "The sheet's part is damaged.") : QCoreApplication::translate("jp::office::sheet::Save", "The sheet's cells are cut short."));
            if (t.closing) {
                if (t.local == "sheetData") {
                    m_cur = t.start;
                    if (!newRowsFrom(next, 0xFFFFFFFFu)) return false;
                    m_afterData = true;
                    return true;
                }
                return fail(QCoreApplication::translate("jp::office::sheet::Save", "The sheet's cells are not in the form this program changes."));
            }
            if (t.local != "row") return fail(QCoreApplication::translate("jp::office::sheet::Save", "The sheet's cells are not in the form this program changes."));
            // the row's number
            const QByteArray tagBytes = m_buf.mid(t.start, t.end - t.start);
            bool haveR = false;
            const QByteArrayView rAttr = xmlscan::attribute(tagBytes, "r", &haveR);
            quint32 rowIdx = lastRow;   // (from 0: the next row)
            if (haveR) {
                bool ok = false;
                const qulonglong n = QByteArray(rAttr).toULongLong(&ok);
                if (ok && n >= 1 && n <= kMaxRows) rowIdx = quint32(n - 1);
            }
            lastRow = rowIdx + 1;
            const qsizetype start = t.start;
            const bool selfClosing = t.selfClosing;
            qsizetype rowEnd = t.end;
            // rows that did not exist, which come before this one
            if (next < m_rows.size() && m_rows[next].row < rowIdx) {
                m_cur = start;
                if (!newRowsFrom(next, rowIdx)) return false;
                while (next < m_rows.size() && m_rows[next].row < rowIdx) ++next;
            }
            const RowEdits *edits = nullptr;
            if (next < m_rows.size() && m_rows[next].row == rowIdx) edits = &m_rows[next++];
            const bool slow = edits || (!m_dropped.isEmpty() && rowIdx <= m_sharedUntil) || (m_showRows && rowIdx >= m_showFirst && rowIdx <= m_showLast);
            if (!selfClosing) {
                const QByteArray closeTag = "</" + m_prefix + "row>";
                qsizetype close = 0;
                if (!closeOfElement(closeTag, "row", rowEnd, &close)) return fail(m_failed ? QCoreApplication::translate("jp::office::sheet::Save", "The sheet's part is damaged.") : QCoreApplication::translate("jp::office::sheet::Save", "The sheet's cells are cut short."));
                // (the end of the closing tag: it may have a space before its ">")
                Tag closing;
                if (!nextTag(close, &closing) || closing.start != close) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The sheet's cells are cut short."));
                rowEnd = closing.end;
            }
            if (!slow) {
                m_cur = rowEnd;
                continue;
            }
            m_cur = start;
            const QByteArray row = m_buf.mid(start, rowEnd - start);
            QByteArray rewritten;
            if (!rewriteRow(row, rowIdx, edits, &rewritten)) return false;
            put(rewritten);
            m_cur = m_written = rowEnd;
        }
    }

    // Writes the rows from m_rows[from] up to (not including) the row `before`, which are new, at m_cur.
    bool newRowsFrom(size_t from, quint32 before)
    {
        QByteArray out;
        for (size_t i = from; i < m_rows.size() && m_rows[i].row < before; ++i) {
            QByteArray cells;
            for (const Item &it : m_rows[i].items)
                if (it.cell) cells += cellXml(m_prefix, *it.cell, m_hasShared);
            if (cells.isEmpty() && !m_rows[i].props) continue;
            QByteArray open = "<" + m_prefix + "row r=\"" + QByteArray::number(qulonglong(m_rows[i].row) + 1) + "\">";
            if (m_rows[i].props) applyRowProps(&open, *m_rows[i].props);
            out += open + cells + "</" + m_prefix + "row>";
        }
        put(out);
        return true;
    }

    // One row, with the changes: the cells that changed written anew, the new cells put in their places, the others as they were.
    bool rewriteRow(const QByteArray &row, quint32 rowIdx, const RowEdits *edits, QByteArray *out)
    {
        Tag open;
        if (!xmlscan::nextTag(row, 0, &open)) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The sheet's cells are cut short."));
        QByteArray body;
        QByteArray rest;
        quint32 minCol = 0xFFFFFFFFu, maxCol = 0;
        auto widen = [&](quint32 col) {
            minCol = std::min(minCol, col);
            maxCol = std::max(maxCol, col);
        };
        size_t e = 0;
        const size_t n = edits ? edits->items.size() : 0;
        auto writeNewUntil = [&](quint32 col, bool inclusive) {
            while (e < n && (edits->items[e].col < col || (inclusive && edits->items[e].col == col))) {
                const Item &it = edits->items[e++];
                if (it.cell) {
                    const QByteArray x = cellXml(m_prefix, *it.cell, m_hasShared);
                    if (!x.isEmpty()) {
                        body += x;
                        widen(it.col);
                    }
                }
                // (a result for a cell that is not in the file has nowhere to go)
            }
        };
        if (!open.selfClosing) {
            qsizetype pos = open.end;
            qint64 prevCol = -1;
            Tag t;
            for (;;) {
                if (!xmlscan::nextTag(row, pos, &t)) {
                    rest = "</" + m_prefix + "row>";
                    break;
                }
                if (t.closing || t.local != "c") {
                    rest = row.mid(t.start);
                    break;
                }
                // the cell: its bytes, and where it is
                qsizetype cellEnd = t.end;
                if (!t.selfClosing) {
                    // (the first closing tag of the cell that is a tag: a "</c>" in a CDATA section or a comment in it is not)
                    const QByteArray closeTag = "</" + m_prefix + "c>";
                    qsizetype close = row.indexOf(closeTag, t.end);
                    if (close >= 0 && QByteArrayView(row).mid(t.end, close - t.end).indexOf("<!") >= 0) {
                        close = -1;
                        qsizetype at = t.end;
                        Tag inner;
                        while (xmlscan::nextTag(row, at, &inner)) {
                            at = inner.end;
                            if (inner.closing && inner.local == "c") {
                                close = inner.start;
                                cellEnd = inner.end - closeTag.size();   // (kept as the end below)
                                break;
                            }
                        }
                    }
                    if (close < 0) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The sheet's cells are cut short."));
                    cellEnd = close + closeTag.size();
                }
                const QByteArray cell = row.mid(t.start, cellEnd - t.start);
                pos = cellEnd;
                const QByteArray openTag = row.mid(t.start, t.end - t.start);
                quint32 col = quint32(prevCol + 1);
                bool haveR = false;
                const QByteArrayView r = xmlscan::attribute(openTag, "r", &haveR);
                if (haveR) {
                    quint32 rr = 0, cc = 0;
                    if (xmlscan::parseAddress(r, &rr, &cc)) col = cc;
                }
                prevCol = col;
                writeNewUntil(col, false);
                const Item *item = nullptr;
                if (e < n && edits->items[e].col == col) item = &edits->items[e++];
                if (item && item->cell) {
                    noteSharedMaster(cell, rowIdx, col, true);
                    const QByteArray x = cellXml(m_prefix, *item->cell, m_hasShared);
                    if (!x.isEmpty()) {
                        body += x;
                        widen(col);
                    }
                } else if (item && item->result) {
                    // (a cell that shares the formula of a cell that was changed has its own formula written out, and then its result)
                    const bool shared = !m_dropped.isEmpty() && rowIdx <= m_sharedUntil;
                    body += resultCell(shared ? sharedChild(cell, rowIdx, col) : cell, openTag, t.selfClosing, *item->result);
                } else if (!m_dropped.isEmpty() && rowIdx <= m_sharedUntil) {
                    body += sharedChild(cell, rowIdx, col);
                } else {
                    body += cell;
                }
            }
        } else {
            rest = "</" + m_prefix + "row>";
        }
        writeNewUntil(0xFFFFFFFFu, true);
        // the row's tag, its spans widened to the cells put in
        QByteArray openTag = row.left(open.end);
        if (edits && edits->props) applyRowProps(&openTag, *edits->props);
        else if (m_showRows && rowIdx >= m_showFirst && rowIdx <= m_showLast) setFlag(&openTag, "hidden", false);   // (a row of the range that has no properties of its own is shown)
        if (open.selfClosing) {
            openTag.chop(2);
            while (!openTag.isEmpty() && (openTag.back() == ' ' || openTag.back() == '\t' || openTag.back() == '\n' || openTag.back() == '\r')) openTag.chop(1);
            if (body.isEmpty()) {
                *out = openTag + "/>";
                return true;
            }
            openTag += ">";
        }
        if (minCol != 0xFFFFFFFFu) {
            qsizetype vs = 0, ve = 0;
            if (xmlscan::attributeValue(openTag, "spans", &vs, &ve)) {
                const QList<QByteArray> parts = openTag.mid(vs, ve - vs).split(':');
                bool ok1 = false, ok2 = false;
                const int a = parts.size() == 2 ? parts[0].toInt(&ok1) : 0, b = parts.size() == 2 ? parts[1].toInt(&ok2) : 0;
                if (ok1 && ok2) {
                    const int na = std::min<int>(a, int(minCol) + 1), nb = std::max<int>(b, int(maxCol) + 1);
                    if (na != a || nb != b) openTag.replace(vs, ve - vs, QByteArray::number(na) + ":" + QByteArray::number(nb));
                }
            }
        }
        *out = openTag + body + rest;
        return true;
    }

    static bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

    // Takes an attribute, and the white space before it, out of a tag's bytes.
    static void removeAttribute(QByteArray *tag, const char *name)
    {
        qsizetype vs = 0, ve = 0;
        if (!xmlscan::attributeValue(*tag, name, &vs, &ve)) return;
        qsizetype n = vs - 2;   // (before the quote, the "=")
        while (n >= 0 && isSpace((*tag)[n])) --n;
        // n is the "=" or the white space before it; the name ends before it
        if (n >= 0 && (*tag)[n] == '=') --n;
        while (n >= 0 && isSpace((*tag)[n])) --n;
        qsizetype nameStart = n;
        while (nameStart > 0 && !isSpace((*tag)[nameStart - 1])) --nameStart;
        qsizetype a = nameStart;
        while (a > 0 && isSpace((*tag)[a - 1])) --a;
        tag->remove(a, ve + 1 - a);
    }

    // A formula cell with another result: its tag with the new type, its formula as it was, and the new value.
    QByteArray resultCell(const QByteArray &cell, const QByteArray &openTag, bool selfClosing, const SavedResult &r)
    {
        QByteArray tag = openTag;
        tag.chop(selfClosing ? 2 : 1);
        removeAttribute(&tag, "t");
        while (!tag.isEmpty() && (tag.back() == ' ' || tag.back() == '\t' || tag.back() == '\n' || tag.back() == '\r')) tag.chop(1);
        QByteArray formula;
        if (!selfClosing) {
            qsizetype fs = 0, fe = 0;
            const qsizetype from = openTag.size();
            if (findChild(QByteArrayView(cell), from, "f", &fs, &fe)) formula = cell.mid(fs, fe - fs);
        }
        const ValueXml v = valueXml(r.value, true, m_hasShared, m_prefix);
        return tag + v.type + ">" + formula + v.content + "</" + m_prefix + "c>";
    }

    // If the cell (being replaced) holds the text of a shared formula, the cells that share it are to get theirs written out.
    void noteSharedMaster(const QByteArray &cell, quint32 row, quint32 col, bool)
    {
        if (cell.indexOf("shared") < 0) return;
        qsizetype fs = 0, fe = 0;
        Tag open;
        Tag t;
        if (!xmlscan::nextTag(cell, 0, &t)) return;
        if (!findChild(QByteArrayView(cell), t.end, "f", &fs, &fe)) return;
        const QByteArray f = cell.mid(fs, fe - fs);
        if (!xmlscan::nextTag(f, 0, &open)) return;
        const QByteArray fTag = f.left(open.end);
        bool found = false;
        const QByteArrayView type = xmlscan::attribute(fTag, "t", &found);
        if (!found || type != "shared" || open.selfClosing) return;
        const QByteArrayView si = xmlscan::attribute(fTag, "si", &found);
        if (!found) return;
        const qsizetype close = f.lastIndexOf('<');
        const QString text = xmlscan::unescape(QByteArrayView(f).sliced(open.end, close - open.end));
        if (text.isEmpty()) return;
        SharedMaster m;
        m.row = row;
        m.col = col;
        m.text = text;
        m_dropped.insert(QByteArray(si), m);
        const QByteArrayView ref = xmlscan::attribute(fTag, "ref", &found);
        CellRange range;
        if (found && parseRangeRef(QString::fromLatin1(ref.data(), ref.size()), &range)) m_sharedUntil = std::max(m_sharedUntil, range.row2);
        else m_sharedUntil = std::max(m_sharedUntil, row);
    }

    // A cell that shares a formula whose first cell was changed: its formula written out.
    QByteArray sharedChild(const QByteArray &cell, quint32 row, quint32 col)
    {
        if (cell.indexOf("shared") < 0) return cell;
        Tag t;
        if (!xmlscan::nextTag(cell, 0, &t) || t.selfClosing) return cell;
        qsizetype fs = 0, fe = 0;
        if (!findChild(QByteArrayView(cell), t.end, "f", &fs, &fe)) return cell;
        const QByteArray f = cell.mid(fs, fe - fs);
        Tag open;
        if (!xmlscan::nextTag(f, 0, &open)) return cell;
        const QByteArray fTag = f.left(open.end);
        bool found = false;
        const QByteArrayView type = xmlscan::attribute(fTag, "t", &found);
        if (!found || type != "shared") return cell;
        const QByteArrayView si = xmlscan::attribute(fTag, "si", &found);
        if (!found) return cell;
        const auto master = m_dropped.constFind(QByteArray(si));
        if (master == m_dropped.constEnd()) return cell;
        if (!open.selfClosing) {
            const qsizetype close = f.lastIndexOf('<');
            if (close > open.end) return cell;   // (it has its own text: it is not a child)
        }
        const QString text = shiftFormula(master->text, int(row) - int(master->row), int(col) - int(master->col));
        const QByteArray explicitF = "<" + m_prefix + "f>" + xmlscan::escapeText(text) + "</" + m_prefix + "f>";
        QByteArray out = cell;
        out.replace(fs, fe - fs, explicitF);
        return out;
    }

    // ---- what follows the rows
    bool tail()
    {
        if (m_merges || m_validations || m_ignored || m_scenarios || m_page || m_filter || !m_drawingId.isEmpty() || m_hfSet || m_bgSet || m_ole || !m_legacyId.isEmpty() || m_links || m_protection || m_sparklines || m_cond || !m_dropControls.empty() || !m_addTables->empty() || !m_removeTables->empty()) {
            // (what follows the cells is held whole to change its merged ranges, its filter, its page setup, and its drawing)
            while (fill()) {
                if (cancelled()) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The save was stopped."));
            }
            if (m_failed) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The sheet's part is damaged."));
            m_cur = m_written;
            const QByteArray rest = m_buf.mid(m_written);
            Tag close;
            auto tailOf = [&](const QByteArray &rest) {
                QByteArray tail = rest;
                if (m_protection) tail = tailWithProtection(tail, *m_protection, m_prefix);
                if (m_filter) tail = tailWithFilter(tail, *m_filter, m_prefix);
                if (m_merges) tail = tailWithMerges(tail, *m_merges, m_prefix);
                if (m_validations) tail = tailWithValidations(tail, *m_validations, m_prefix);
                if (m_validations && m_validationExtension) tail = tailWithValidationExtension(tail, *m_validations, m_prefix);
                if (m_scenarios) tail = tailWithScenarios(tail, *m_scenarios, m_prefix);
                if (m_ignored) tail = tailWithIgnoredErrors(tail, *m_ignored, m_prefix);
                if (m_page) tail = patchPageSetupTail(tail, *m_page, m_prefix);
                if (!m_drawingId.isEmpty()) tail = tailWithDrawing(tail, m_drawingId, m_prefix);
                if (!m_legacyId.isEmpty()) tail = tailWithLegacyDrawing(tail, m_legacyId, m_prefix);
                if (m_links) tail = tailWithLinks(tail, *m_unlinks, *m_links, m_prefix);
                if (m_hfSet) tail = tailWithHeaderDrawing(tail, m_hfRel, m_prefix);
                if (m_bgSet) tail = tailWithBackground(tail, m_bgRel, m_prefix);
                if (m_ole) tail = tailWithOleObjects(tail, *m_ole, m_prefix);
                if (!m_addTables->empty() || !m_removeTables->empty()) tail = tailWithTableParts(tail, *m_addTables, *m_removeTables, m_prefix);
                if (!m_dropControls.empty()) tail = tailWithoutControls(tail, m_dropControls);
                if (m_cond) tail = tailWithCondEdit(tail, *m_cond, m_prefix);
                if (m_sparklines) tail = tailWithSparklines(tail, *m_sparklines, m_prefix);
                return tail;
            };
            if (m_dataClosed) put(tailOf(rest));   // (an empty sheetData was given its closing tag with its rows: what is left follows it)
            else if (xmlscan::nextTag(rest, 0, &close) && close.closing && close.local == "sheetData") put(rest.left(close.end) + tailOf(rest.mid(close.end)));
            else put(rest);
            m_buf.clear();
            m_cur = m_written = 0;
            return true;
        }
        for (;;) {
            m_cur = m_buf.size();
            flushPending();
            m_buf.clear();
            m_cur = m_written = 0;
            if (cancelled()) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The save was stopped."));
            if (!fill()) break;
        }
        if (m_failed) return fail(QCoreApplication::translate("jp::office::sheet::Save", "The sheet's part is damaged."));
        return true;
    }

    QIODevice *m_in;
    PartSink *m_out;
    bool m_hasShared;
    const std::atomic<bool> *m_cancel;
    QString *m_error = nullptr;
    std::vector<RowEdits> m_rows;
    std::unordered_map<quint32, size_t> m_rowAt;
    std::vector<const SavedCell *> m_cells;
    QByteArray m_buf;
    qsizetype m_written = 0;   // [0, m_written) has been written, or dropped
    qsizetype m_cur = 0;       // [m_written, m_cur) is passed on as it is, and not yet written
    bool m_eof = false, m_failed = false, m_afterData = false, m_dataClosed = false;
    QByteArray m_prefix;
    QHash<QByteArray, SharedMaster> m_dropped;
    quint32 m_sharedUntil = 0;
    const std::vector<ColumnSpan> *m_columns = nullptr;
    const std::vector<CellRange> *m_merges = nullptr;
    const QVector<Validation> *m_validations = nullptr;
    bool m_validationExtension = false;   // the extension entry of the rules is made from them too
    const QVector<IgnoredError> *m_ignored = nullptr;
    const ScenarioList *m_scenarios = nullptr;
    const PageSetup *m_page = nullptr;
    QByteArray m_drawingId;
    const QVector<SparklineGroup> *m_sparklines = nullptr;
    const SheetChanges *m_cond = nullptr;
    const std::vector<QString> *m_addTables = nullptr;
    const std::vector<QString> *m_removeTables = nullptr;
    const SheetFormat *m_format = nullptr;
    const ColorSpec *m_tabColor = nullptr;
    const AutoFilter *m_filter = nullptr;
    bool m_showRows = false;
    quint32 m_showFirst = 0, m_showLast = 0;
    int m_filterMode = -1;
    int m_tabSelected = -1;
    int m_viewKind = -1, m_viewZoom = 0, m_viewNormalZoom = 0;
    const SheetView *m_pane = nullptr;
    bool m_dropPivotSelection = false;
    bool m_formatOutline = false;
    bool m_hfSet = false;
    QByteArray m_hfRel;
    bool m_bgSet = false;
    QByteArray m_bgRel;
    const OleTailEdit *m_ole = nullptr;
    QByteArray m_legacyId;
    std::vector<qint64> m_dropControls;
    const std::vector<CellRange> *m_unlinks = nullptr;
    const std::vector<LinkSpec> *m_links = nullptr;
    const SheetProtection *m_protection = nullptr;
};

} // namespace

QByteArray autoFilterElement(const AutoFilter &filter, const QByteArray &prefix) { return autoFilterElementOf(filter, prefix); }

bool patchSheet(QIODevice *in, PartSink *out, const SheetChanges &changes, bool hasSharedStrings, QString *error, const std::atomic<bool> *cancel)
{
    if (error) error->clear();
    QString why;
    Patcher p(in, out, changes, hasSharedStrings, cancel);
    if (p.run(&why)) return true;
    if (error) *error = why.isEmpty() ? QCoreApplication::translate("jp::office::sheet::Save", "The sheet could not be saved.") : why;
    return false;
}

QByteArray dropEmptyExtensionRules(const QByteArray &extLst) { return dropEmptyExtensionRulesImpl(extLst); }

} // namespace jp::office::sheet
