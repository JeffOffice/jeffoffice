// The text boxes of a worksheet in the old binary format (xlsdrawing.h). Each box's shape goes through the drawing reader the other old formats share (office/odraw.h), which gives its place,
// fill, outline, insets, direction, and turn; its words (with the fonts of their runs) become a story; and the writer of the shapes (office/drawingml_write.h) makes the element of the sheet's
// drawing that a text box of the XML form is, so that it is shown, edited, and saved as one.

#include "sheet/xlsdrawing.h"

#include "core/items.h"
#include "core/shapetypes.h"
#include "office/drawingml_write.h"
#include "office/odraw.h"
#include "office/odraw_read.h"
#include "office/package.h"
#include "sheet/drawingadd.h"
#include "text/textprops.h"

#include <QBuffer>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QXmlStreamWriter>

#include <algorithm>
#include <memory>

namespace jp::office::sheet {

namespace {

constexpr double kEmuPerPoint = 12700;

QColor schemeColorOf(const XlsTextBoxContext &cx, int index)
{
    // (the places of the palette; then the colors the program gives the system's: the text and the background of a window, the note's yellow)
    if (index >= 0 && index < 64 && index < cx.palette.size()) return QColor::fromRgb(cx.palette[index]);
    switch (index) {
    case 0x40: return QColor(0, 0, 0);
    case 0x41: return QColor(255, 255, 255);
    case 0x50: return QColor(0xFF, 0xFF, 0xE1);
    case 0x51: return QColor(0, 0, 0);
    default: return QColor();
    }
}

QTextCharFormat formatOf(const XlsTextBoxContext &cx, quint32 font)
{
    if (font >= quint32(cx.fonts.size())) font = 0;
    QTextCharFormat cf;
    if (font >= quint32(cx.fonts.size())) {
        cf.setFontPointSize(10);
        return cf;
    }
    const FontSpec &f = cx.fonts[int(font)];
    if (!f.name.isEmpty()) cf.setFontFamilies({f.name});
    cf.setFontPointSize(f.size >= 1 && f.size <= 4000 ? f.size : 10);
    cf.setFontWeight(f.bold ? QFont::Bold : QFont::Normal);
    cf.setFontItalic(f.italic);
    cf.setFontStrikeOut(f.strike);
    if (f.underline != Underline::None) {
        cf.setUnderlineStyle(QTextCharFormat::SingleUnderline);
        if (f.underline == Underline::Double || f.underline == Underline::DoubleAccounting) cf.setProperty(tp::UnderlineKind, 1);
    }
    if (f.vertAlign == 1) cf.setVerticalAlignment(QTextCharFormat::AlignSuperScript);
    else if (f.vertAlign == 2) cf.setVerticalAlignment(QTextCharFormat::AlignSubScript);
    cf.setForeground(QBrush(QColor::fromRgb(font < quint32(cx.fontColors.size()) ? cx.fontColors[int(font)] : 0)));
    return cf;
}

// The words as paragraphs, each run in its font. A line ends at a line feed (or a carriage return, with or without the line feed after it).
std::unique_ptr<QTextDocument> storyOf(const XlsTextBox &box, const XlsTextBoxContext &cx)
{
    auto doc = std::make_unique<QTextDocument>();
    doc->setUndoRedoEnabled(false);   // (nothing here is undone: the history only costs)
    QString words = box.words;
    words.replace(QStringLiteral("\r\n"), QStringLiteral("\n")).replace(QLatin1Char('\r'), QLatin1Char('\n'));
    QTextBlockFormat block;
    switch ((box.flags >> 1) & 7) {
    case 2: block.setAlignment(Qt::AlignHCenter); break;
    case 3: block.setAlignment(Qt::AlignRight); break;
    case 4: case 7: block.setAlignment(Qt::AlignJustify); break;
    default: block.setAlignment(Qt::AlignLeft); break;
    }
    QVector<QPair<quint32, quint32>> runs = box.runs;
    std::stable_sort(runs.begin(), runs.end(), [](const QPair<quint32, quint32> &a, const QPair<quint32, quint32> &b) { return a.first < b.first; });
    QTextCursor cur(doc.get());
    cur.beginEditBlock();   // (one change for all the runs: each insert on its own is a change the document tells of)
    cur.setBlockFormat(block);
    qsizetype pos = 0, next = 0;   // `next`: the first run that begins after `pos`
    quint32 font = 0;
    while (pos < words.size()) {
        while (next < runs.size() && qsizetype(runs[next].first) <= pos) font = runs[next++].second;
        const qsizetype end = next < runs.size() ? std::min<qsizetype>(qsizetype(runs[next].first), words.size()) : words.size();
        const QTextCharFormat cf = formatOf(cx, font);
        const QString piece = words.mid(pos, end - pos);
        qsizetype from = 0;
        while (from <= piece.size()) {
            const qsizetype nl = piece.indexOf(QLatin1Char('\n'), from);
            const QString part = piece.mid(from, nl < 0 ? -1 : nl - from);
            if (!part.isEmpty()) cur.insertText(part, cf);
            if (nl < 0) break;
            cur.insertBlock(block, cf);
            from = nl + 1;
        }
        pos = end;
    }
    cur.endEditBlock();
    return doc;
}

// The shape's container with the property that hides it cleared (the drawing reader leaves a hidden shape out, and a hidden box is the person's to show again); `hidden` says it was set.
QByteArray shownContainer(const QByteArray &container, bool *hidden)
{
    QByteArray out = container;
    *hidden = false;
    qint64 at = 8;
    while (at + 8 <= out.size()) {
        const quint16 verInst = odraw::u16(out, at), type = odraw::u16(out, at + 2);
        const qint64 length = odraw::u32(out, at + 4), end = at + 8 + length;
        if (end > out.size()) break;
        if ((verInst & 0x0F) == 3 && (type == 0xF00B || type == 0xF121 || type == 0xF122))
            for (qint64 i = 0; i < (verInst >> 4) && 6 * (i + 1) <= length; ++i) {
                const qint64 entry = at + 8 + 6 * i;
                if ((odraw::u16(out, entry) & 0x3FFF) != 0x03BF) continue;
                const quint32 value = odraw::u32(out, entry + 2);
                if ((value & 0x00020002) != 0x00020002) continue;
                *hidden = true;
                const quint32 cleared = value & ~quint32(0x0002);
                for (int k = 0; k < 4; ++k) out[qsizetype(entry + 2 + k)] = char((cleared >> (8 * k)) & 0xFF);
            }
        at = end;
    }
    return out;
}

// The element of the drawing for one text box in a frame of `rect` points. False if the drawing reader makes no box of its shape.
bool makeBox(const XlsTextBox &box, const XlsTextBoxContext &cx, const QRectF &rect, int id, bool withWords, quint8 *loss, QByteArray *xml, qint64 *xmlBytes = nullptr)
{
    OdrawContext oc;
    OdrawBudget budget;
    budget.left = 1;   // (one shape: a container that holds more is not a text box)
    oc.budget = &budget;
    oc.defaults = cx.defaults;
    oc.clientAnchor = [rect](const QByteArray &) { return rect; };
    oc.schemeColor = [&cx](int index) { return schemeColorOf(cx, index); };
    bool hidden = false;
    ItemList items = readOdrawShapes(shownContainer(box.shape, &hidden), oc);
    if (items.size() != 1 || budget.refused || !items[0]) return false;
    ItemPtr held = items[0];
    // what the box says of its fill and its words, from the shape's own properties and the text record
    const XlsShape shape = readXlsShape(box.shape);
    const bool plainBox = box.kind == XlsObjectKind::TextBox;
    if (!plainBox) {
        // A shape or a line. The drawing reader makes a text box of a rectangle that has words (a shape with words is a shape with text, so it is made one again); a line is a line; anything else it makes
        // (a picture frame, a shape with a text effect) is not read here, and neither is a shape of a kind it has no preset for and no points of: it would be drawn as a rectangle.
        if (held->type() == ItemType::Text) {
            const auto &text = static_cast<const TextItem &>(*held);
            auto made = std::make_shared<ShapeItem>();
            static_cast<Item &>(*made) = static_cast<const Item &>(text);
            made->insets = text.insets;
            made->valign = text.valign;
            made->noWrap = text.noWrap;
            made->vertical = text.vertical;
            made->turnedBack = text.turnedBack;
            made->growsBox = text.autofit == TextItem::GrowBox;
            made->shape = QStringLiteral("rect");
            held = made;
        } else if (held->type() == ItemType::Shape) {
            const auto &form = static_cast<const ShapeItem &>(*held);
            if (presetForDrawingShapeType(shape.type).isEmpty() && form.customPath.isEmpty()) return false;
        } else if (held->type() != ItemType::Line) {
            return false;
        }
    }
    Item &item = *held;
    item.hidden = hidden;
    quint8 lost = LossNone;
    const bool filled = shape.props.flag(0x01BF, 0x10, false);
    const quint32 fillType = shape.props.value(0x0180, 0);
    if (filled && fillType >= 1 && fillType <= 3) lost |= LossFill;
    if (box.turn == 1) lost |= LossTurn;
    const quint16 vertical = (box.flags >> 4) & 7;
    if (vertical == 4 || vertical == 7) lost |= LossVertical;
    if (!item.hyperlink.isEmpty()) {
        lost |= LossLink;
        item.hyperlink.clear();   // (a link needs a relationship of the drawing, which this does not make)
    }
    const jp::VAlign valign = vertical == 2 ? jp::VAlign::Middle : vertical == 3 ? jp::VAlign::Bottom : jp::VAlign::Top;
    const bool turned = box.turn == 2 || box.turn == 3;
    std::unique_ptr<QTextDocument> story;
    if (withWords && !box.words.isEmpty()) story = storyOf(box, cx);
    // (what is asked without the words only finds out whether a box is made: the words are the same box's, and are made into text when its sheet is shown)
    const QString storyId = story ? QStringLiteral("t1") : QString();
    if (item.type() == ItemType::Text) {
        auto &t = static_cast<TextItem &>(item);
        t.storyId = storyId;
        t.valign = valign;
        if (turned) t.vertical = true, t.turnedBack = box.turn == 2;
    } else if (item.type() == ItemType::Shape) {
        auto &s = static_cast<ShapeItem &>(item);
        s.storyId = storyId;
        // (a shape that has a text record says where its words sit; one with none keeps the shape reader's own place for them)
        if (box.hasText) s.valign = valign;
        if (turned) s.vertical = true, s.turnedBack = box.turn == 2;
    } else if (item.type() == ItemType::Line) {
        if (plainBox) return false;   // (a text box that is a line is no box)
        if (!box.words.isEmpty()) lost |= LossWords;   // (a line has no room for words)
    } else {
        return false;
    }
    PackageWriter writer;
    DrawingWriteContext ctx;
    ctx.package = &writer;
    ctx.part = QStringLiteral("/xl/drawings/drawing1.xml");
    ctx.nextShapeId = id;
    ctx.storyDoc = [&story](const QString &) -> const QTextDocument * { return story.get(); };
    QByteArray element;
    QBuffer buffer(&element);
    buffer.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&buffer);
    writeShape(w, item, ctx);
    buffer.close();
    if (element.isEmpty()) return false;
    if (xmlBytes) *xmlBytes = element.size();
    element.replace("<p:", "<xdr:").replace("</p:", "</xdr:");
    element.replace("<xdr:nvPr/>", "");
    *xml = element;
    if (loss) *loss = lost;
    return true;
}

} // namespace

QByteArray xlsClosedShape(const QByteArray &container)
{
    if (container.size() < 8) return container;
    QByteArray out = container;
    // (the marker of a box's words, an empty atom, as the file ends the container with)
    static const char marker[8] = {0x00, 0x00, 0x0D, char(0xF0), 0x00, 0x00, 0x00, 0x00};
    out.append(marker, 8);
    const quint32 length = quint32(out.size() - 8);
    for (int i = 0; i < 4; ++i) out[4 + i] = char((length >> (8 * i)) & 0xFF);
    return out;
}

qint64 xlsParagraphsOf(const QString &words)
{
    if (words.isEmpty()) return 0;
    qint64 n = 1;
    for (qsizetype i = 0; i < words.size(); ++i) {
        const QChar c = words[i];
        if (c == QLatin1Char('\r') && i + 1 < words.size() && words[i + 1] == QLatin1Char('\n')) ++i;
        if (c == QLatin1Char('\r') || c == QLatin1Char('\n')) ++n;
    }
    return n;
}

QByteArray xlsDrawingDefaults(const QByteArray &group)
{
    QByteArray out;
    for (const OdrawRecord &k : odrawRecords(group, 0, group.size())) {
        if (k.type != 0xF000) continue;
        for (const OdrawRecord &c : odrawRecords(group, k.offset, qsizetype(qint64(k.offset) + k.length)))
            if (c.type == 0xF00B || c.type == 0xF121 || c.type == 0xF122) out += group.mid(qsizetype(c.offset) - 8, qsizetype(8 + qint64(c.length)));
    }
    return out;
}

bool xlsTextBoxReadable(const XlsTextBox &box, const XlsTextBoxContext &context, quint8 *loss, qint64 *xmlBytes)
{
    QByteArray xml;
    return makeBox(box, context, QRectF(0, 0, 100, 100), 1, false, loss, &xml, xmlBytes);
}

int xlsTextBoxesToDrawing(const Sheet &sheet, const QVector<XlsTextBox> &boxes, const QVector<int> &pictureSeqs, const XlsTextBoxContext &context, ImportedDrawing *out, QVector<qint64> *failedByKind)
{
    if (failedByKind) failedByKind->fill(0, int(XlsObjectKind::Other) + 1);
    if (boxes.isEmpty()) return 0;
    quint32 lastCol = 0, lastRow = 0;
    for (const XlsTextBox &b : boxes) {
        lastCol = std::max(lastCol, std::min<quint32>(std::max(b.anchor.col1, b.anchor.col2), kMaxColumns - 1));
        lastRow = std::max(lastRow, std::min<quint32>(std::max(b.anchor.row1, b.anchor.row2), kMaxRows - 1));
    }
    const XlsFrames frames(sheet, lastCol, lastRow);
    QVector<QByteArray> made;
    QVector<int> seqs;
    // (past the numbers of the pictures; the boxes keep the numbers they have always had, whatever shapes are among them, and the shapes' are past the most boxes a sheet keeps)
    int failed = 0, boxId = 20000, shapeId = 40000;
    for (const XlsTextBox &b : boxes) {
        const DrawingAnchor anchor = frames.anchor(b.anchor);
        qint64 x1, y1, x2, y2;
        frames.frame(anchor, &x1, &y1, &x2, &y2);
        const QRectF rect(double(x1) / kEmuPerPoint, double(y1) / kEmuPerPoint, double(std::max<qint64>(0, x2 - x1)) / kEmuPerPoint, double(std::max<qint64>(0, y2 - y1)) / kEmuPerPoint);
        QByteArray xml;
        if (!makeBox(b, context, rect, b.kind == XlsObjectKind::TextBox ? ++boxId : ++shapeId, true, nullptr, &xml)) {
            ++failed;
            if (failedByKind) ++(*failedByKind)[int(b.kind)];
            continue;
        }
        made.append(objectAnchorXml(anchor, QByteArray(), xml));
        seqs.append(b.seq);
    }
    // (in the order they are drawn: a picture and a box that follow each other in the file stay so)
    QVector<QByteArray> all;
    qsizetype i = 0, j = 0;
    const qsizetype pictures = std::min<qsizetype>(out->anchors.size(), pictureSeqs.size());
    while (i < out->anchors.size() || j < made.size()) {
        const bool picture = i < out->anchors.size() && (j >= made.size() || i >= pictures || pictureSeqs[i] <= seqs[j]);
        all.append(picture ? out->anchors[i++] : made[j++]);
    }
    out->anchors = all;
    return failed;
}

} // namespace jp::office::sheet
