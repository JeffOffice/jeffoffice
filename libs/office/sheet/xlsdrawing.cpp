// The drawn objects of a worksheet in the old binary format (xlsdrawing.h).

#include "sheet/xlsdrawing.h"

#include "sheet/drawing.h"
#include "sheet/drawingadd.h"
#include "sheet/notes.h"

#include "office/odraw_read.h"
#include "ole/embedobj.h"
#include "render/metafile.h"
#include "sheet/odsdraw.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QImage>
#include <QImageReader>
#include <QSet>

#include <algorithm>
#include <cmath>

namespace jp::office::sheet {

namespace {

constexpr int kMaxShapeDepth = 16;     // the containers inside containers of one drawing record (real ones are 4 deep)
constexpr int kMaxShapeRecords = 4096; // the records of one drawing record looked at

struct ShapeWalk {
    const QByteArray &data;
    XlsShape *out;
    int records = 0;
};

void walk(ShapeWalk &w, qsizetype from, qsizetype to, int depth, bool inShape)
{
    // (not odrawRecords: the containers of a sheet's drawing records count the shapes of the records after them, so one reaches past the record it begins in, and is followed as far as the record goes)
    qsizetype at = from;
    while (at >= 0 && at + 8 <= to) {
        OdrawRecord r;
        const quint16 verInst = odraw::u16(w.data, at);
        r.version = verInst & 0x0F;
        r.instance = verInst >> 4;
        r.type = odraw::u16(w.data, qint64(at) + 2);
        r.length = odraw::u32(w.data, qint64(at) + 4);
        r.offset = at + 8;
        const qint64 end = qint64(r.offset) + r.length;
        if (r.version != 0xF && end > to) return;   // (an atom cut short by the record's end)
        at = qsizetype(std::min<qint64>(end, to));
        if (++w.records > kMaxShapeRecords) return;
        if (r.version == 0xF) {
            if (depth >= kMaxShapeDepth) continue;
            const bool shape = r.type == 0xF004;
            if (shape) {
                // (a shape container begins the shape: the last one of the record is the one it is for)
                *w.out = XlsShape();
                w.out->found = true;
                w.out->containerAt = qsizetype(qint64(r.offset) - 8);
                w.out->containerLength = qsizetype(std::min<qint64>(end, to) - (qint64(r.offset) - 8));
            }
            walk(w, r.offset, qsizetype(std::min<qint64>(end, to)), depth + 1, shape || inShape);
            continue;
        }
        if (!inShape || !w.out->found) continue;
        if (r.type == 0xF00F) w.out->childAnchor = true;
        if (r.type == 0xF00A && r.length >= 8) { w.out->flags = odraw::u16(w.data, qint64(r.offset) + 4); w.out->type = quint16(r.instance); }
        else if (r.type == 0xF00B || r.type == 0xF121 || r.type == 0xF122) w.out->props.add(w.data, r);
    }
}

// A property's fraction of a picture cut off, kept to the picture (a negative one is room around it, which is not read).
double cropOf(const odraw::Props &p, quint16 id) { return std::clamp(p.fixed(id, 0.0), 0.0, 1.0); }

} // namespace

XlsShape readXlsShape(const QByteArray &record)
{
    XlsShape shape;
    ShapeWalk w{record, &shape};
    walk(w, 0, record.size(), 0, false);
    if (shape.found) {
        XlsAnchor a;
        if (readXlsAnchor(record, 0, record.size(), &a)) {
            shape.anchor = a;
            shape.haveAnchor = true;
        }
    }
    return shape;
}

bool pictureOfShape(const XlsShape &shape, XlsPictureShape *out)
{
    if (!shape.found || !shape.haveAnchor) return false;
    const odraw::Props &p = shape.props;
    XlsPictureShape pic;
    pic.anchor = shape.anchor;
    pic.store = int(std::min<quint32>(p.value(0x0104, 0), quint32(kMaxXlsStoreEntries)));
    pic.crop[0] = cropOf(p, 0x0102);   // left
    pic.crop[1] = cropOf(p, 0x0100);   // top
    pic.crop[2] = cropOf(p, 0x0103);   // right
    pic.crop[3] = cropOf(p, 0x0101);   // bottom
    // (a cut that takes the whole picture, or more, is no crop)
    if (pic.crop[0] + pic.crop[2] >= 1.0) pic.crop[0] = pic.crop[2] = 0;
    if (pic.crop[1] + pic.crop[3] >= 1.0) pic.crop[1] = pic.crop[3] = 0;
    const double degrees = std::fmod(p.fixed(0x0004, 0.0), 360.0);
    if (std::isfinite(degrees)) pic.turn = qint64(std::llround((degrees < 0 ? degrees + 360.0 : degrees) * 60000.0)) % 21600000;
    pic.flipH = shape.flags & 0x40;
    pic.flipV = shape.flags & 0x80;
    pic.hidden = p.flag(0x03BF, 0x2, false);
    pic.hasLink = p.has(0x0382);
    pic.name = p.text(0x0380).left(255);
    pic.description = p.text(0x0381).left(1000);
    *out = pic;
    return true;
}

XlsObjectKind xlsObjectKind(quint16 t)
{
    switch (t) {
    case 0x08: return XlsObjectKind::Picture;
    case 0x06: return XlsObjectKind::TextBox;
    case 0x01: return XlsObjectKind::Line;
    case 0x02: case 0x03: case 0x04: case 0x09: case 0x1E: return XlsObjectKind::Shape;
    case 0x00: return XlsObjectKind::Group;
    case 0x07: case 0x0B: case 0x0C: case 0x0D: case 0x0E: case 0x0F: case 0x10: case 0x11: case 0x12: case 0x13: return XlsObjectKind::FormControl;
    case 0x14: return XlsObjectKind::DropDown;
    default: return XlsObjectKind::Other;
    }
}

XlsOleKind xlsObjectOle(const QByteArray &d, qsizetype pos, qsizetype length, quint32 *key, QString *className)
{
    if (pos < 0 || length < 0 || qint64(pos) + length > d.size()) return XlsOleKind::None;
    const qsizetype end = pos + length;
    const auto u8 = [&](qsizetype o) -> quint32 { return o >= pos && o < end ? quint8(d[o]) : 0; };
    const auto u16 = [&](qsizetype o) -> quint32 { return o >= pos && o + 2 <= end ? quint32(quint8(d[o])) | (quint32(quint8(d[o + 1])) << 8) : 0; };
    // the sub-records, each a kind and a length (the object record has a dozen at the most: the walk stops at 64)
    quint32 type = 0xFFFF, flags = 0;
    bool haveFlags = false;
    qsizetype formula = -1, formulaLength = 0;
    qsizetype at = pos;
    for (int steps = 0; at + 4 <= end && steps < 64; ++steps) {
        const quint32 kind = u16(at), size = u16(at + 2);
        if (kind == 0) break;
        if (qint64(at) + 4 + size > end) break;
        if (kind == 0x15 && size >= 2 && type == 0xFFFF) type = u16(at + 4);
        else if (kind == 0x08 && size >= 2 && !haveFlags) {
            flags = u16(at + 4);
            haveFlags = true;
        } else if (kind == 0x09 && formula < 0) {
            formula = at + 4;
            formulaLength = qsizetype(size);
        }
        at += 4 + qsizetype(size);
    }
    // (a picture, with its flags and a formula: the flags say where the data is. A picture of cells is a picture.)
    if (type != 8 || !haveFlags || formula < 0 || (flags & 0x80)) return XlsOleKind::None;
    if (flags & (0x02 | 0x10 | 0x20)) return XlsOleKind::Other;   // (a link, a control, or data in the controls stream)
    // the formula: its length, then its tokens (a table token and four bytes), then what the embedded kinds have (the class), then the number of the storage
    if (formulaLength < 2) return XlsOleKind::None;
    const qsizetype cbFmla = qsizetype(u16(formula));
    if (cbFmla < 11 || cbFmla > formulaLength - 2 || cbFmla + 2 + 4 > formulaLength) return XlsOleKind::None;
    const qsizetype tokens = formula + 2;
    if ((u16(tokens) & 0x7FFF) != 5 || u8(tokens + 6) != 0x02) return XlsOleKind::None;
    if (key) *key = u16(formula + 2 + cbFmla) | (u16(formula + 2 + cbFmla + 2) << 16);
    if (className) {
        className->clear();
        const qsizetype info = tokens + 11;
        if (cbFmla >= 11 + 3 && u8(info) == 3) {
            const qsizetype cbClass = qsizetype(u8(info + 1));
            const qsizetype room = std::min<qsizetype>(cbClass, cbFmla - 11 - 3);
            if (room >= 1) {
                // (the format says a flag byte comes first; files of the real kind put the characters first, one byte each: a first byte of 0 or 1 is taken as the flag)
                const bool flagged = u8(info + 3) <= 1;
                const bool wide = flagged && (u8(info + 3) & 1);
                const qsizetype first = info + 3 + (flagged ? 1 : 0), available = room - (flagged ? 1 : 0);
                const qsizetype chars = std::min<qsizetype>(wide ? available / 2 : available, kMaxXlsOleClassChars);
                QString name;
                for (qsizetype i = 0; i < chars; ++i) name += QChar(wide ? ushort(u16(first + 2 * i)) : ushort(u8(first + i)));
                *className = name.section(QChar(0), 0, 0).trimmed();
            }
        }
    }
    return XlsOleKind::Embedded;
}

// ---- the store

XlsPictureStore::XlsPictureStore(const QByteArray &group)
{
    // The group's container holds the store's container; the entries of the store are read as the other old formats read theirs.
    for (const OdrawRecord &k : odrawRecords(group, 0, group.size())) {
        if (k.type != 0xF000) continue;
        for (const OdrawRecord &c : odrawRecords(group, k.offset, qsizetype(qint64(k.offset) + k.length)))
            if (c.type == 0xF001) {
                m_entries = odrawStore(group.mid(qsizetype(c.offset) - 8, qsizetype(8 + qint64(c.length))));   // (it keeps at most kMaxXlsStoreEntries: its own limit is the same)
                return;
            }
    }
}

const XlsPictureStore::Picture *XlsPictureStore::get(int place, Why *why)
{
    auto say = [&](Why w) {
        if (why) *why = w;
    };
    if (place < 1 || place > m_entries.size()) {
        say(Why::NoSuchPicture);
        return nullptr;
    }
    auto it = m_slots.find(place);
    if (it == m_slots.end()) {
        Slot slot;
        slot.done = true;
        QString format;
        QByteArray bytes;
        const QByteArray &blip = m_entries[place - 1].embedded;
        if (blip.isEmpty()) {
            slot.why = Why::Unreadable;
        } else {
            // a compressed picture is refused by the size it says before anything is inflated, and what the file has made us inflate is counted whether the picture is kept or not
            const qint64 claimed = odrawBlipInflatedSize(blip);
            if (claimed > kMaxXlsPictureBytes) slot.why = Why::TooLarge;
            else if (m_inflateWork + claimed > m_totalLimit || m_bytes + claimed > m_totalLimit) slot.why = Why::OverTotal;
            else m_inflateWork += claimed;
            if (slot.why == Why::Fine) {
                bytes = odrawBlip(blip, &format, &m_pictureWork);
                if (bytes.isEmpty() || format.isEmpty()) slot.why = Why::Unreadable;
                else if (bytes.size() > kMaxXlsPictureBytes) slot.why = Why::TooLarge;
                else if (m_bytes + bytes.size() > m_totalLimit) slot.why = Why::OverTotal;
            }
        }
        if (slot.why == Why::Fine) {
            m_bytes += bytes.size();
            slot.picture.bytes = bytes;
            slot.picture.extension = format;
        }
        ++m_decoded;
        it = m_slots.insert(place, slot);
    }
    say(it->why);
    return it->why == Why::Fine ? &it->picture : nullptr;
}

// ---- the drawing

namespace {

QByteArray number(qint64 v) { return QByteArray::number(v); }

QByteArray escaped(const QString &text)
{
    QByteArray out;
    for (const QChar c : text) {
        const ushort u = c.unicode();
        if (u < 0x20 && u != 9 && u != 10 && u != 13) continue;   // (a control character is not allowed in XML)
        if (u == '&') out += "&amp;";
        else if (u == '<') out += "&lt;";
        else if (u == '>') out += "&gt;";
        else if (u == '"') out += "&quot;";
        else if (u >= 0xD800 && u <= 0xDFFF) continue;
        else out += QString(c).toUtf8();
    }
    return out;
}

} // namespace

XlsFrames::XlsFrames(const Sheet &sheet, quint32 lastCol, quint32 lastRow) : m_grid(sheet)
{
    lastCol = std::min<quint32>(lastCol, kMaxColumns - 1);
    lastRow = std::min<quint32>(lastRow, kMaxRows - 1);
    m_colStart.resize(qsizetype(lastCol) + 1);
    m_rowStart.resize(qsizetype(lastRow) + 1);
    for (quint32 c = 1; c <= lastCol; ++c) m_colStart[c] = m_colStart[c - 1] + m_grid.columnPixels(c - 1);
    for (quint32 r = 1; r <= lastRow; ++r) m_rowStart[r] = m_rowStart[r - 1] + m_grid.rowPixels(r - 1);
}

DrawingAnchor XlsFrames::anchor(const XlsAnchor &a) const
{
    DrawingAnchor anchor;
    anchor.from.col = std::min<quint32>(a.col1, kMaxColumns - 1);
    anchor.from.row = std::min<quint32>(a.row1, kMaxRows - 1);
    anchor.to.col = std::min<quint32>(a.col2, kMaxColumns - 1);
    anchor.to.row = std::min<quint32>(a.row2, kMaxRows - 1);
    anchor.from.colOff = qint64(NoteGrid::pixelsOf(std::min<quint32>(a.dx1, 1023), m_grid.columnPixels(anchor.from.col), 1024)) * kEmuPerPixel;
    anchor.from.rowOff = qint64(NoteGrid::pixelsOf(std::min<quint32>(a.dy1, 255), m_grid.rowPixels(anchor.from.row), 256)) * kEmuPerPixel;
    anchor.to.colOff = qint64(NoteGrid::pixelsOf(std::min<quint32>(a.dx2, 1023), m_grid.columnPixels(anchor.to.col), 1024)) * kEmuPerPixel;
    anchor.to.rowOff = qint64(NoteGrid::pixelsOf(std::min<quint32>(a.dy2, 255), m_grid.rowPixels(anchor.to.row), 256)) * kEmuPerPixel;
    // (the far corner is never before the near one)
    if (anchor.to.col < anchor.from.col) anchor.to.col = anchor.from.col, anchor.to.colOff = anchor.from.colOff;
    if (anchor.to.row < anchor.from.row) anchor.to.row = anchor.from.row, anchor.to.rowOff = anchor.from.rowOff;
    if (anchor.to.col == anchor.from.col && anchor.to.colOff < anchor.from.colOff) anchor.to.colOff = anchor.from.colOff;
    if (anchor.to.row == anchor.from.row && anchor.to.rowOff < anchor.from.rowOff) anchor.to.rowOff = anchor.from.rowOff;
    anchor.editAs = a.mode == 2 ? AnchorKind::OneCell : a.mode == 3 ? AnchorKind::Absolute : AnchorKind::TwoCell;
    return anchor;
}

void XlsFrames::frame(const DrawingAnchor &anchor, qint64 *x1, qint64 *y1, qint64 *x2, qint64 *y2) const
{
    const auto col = [&](quint32 c) { return m_colStart[qsizetype(std::min<qsizetype>(qsizetype(c), m_colStart.size() - 1))]; };
    const auto row = [&](quint32 r) { return m_rowStart[qsizetype(std::min<qsizetype>(qsizetype(r), m_rowStart.size() - 1))]; };
    *x1 = col(anchor.from.col) * kEmuPerPixel + anchor.from.colOff;
    *y1 = row(anchor.from.row) * kEmuPerPixel + anchor.from.rowOff;
    *x2 = col(anchor.to.col) * kEmuPerPixel + anchor.to.colOff;
    *y2 = row(anchor.to.row) * kEmuPerPixel + anchor.to.rowOff;
}

namespace {

// The picture an embedded object shows, as the PNG the object core keeps: a PNG as it is, a picture of another kind read and written again, a metafile drawn. Empty if it is none of these, a side is past the
// object core's, or the result is past its byte cap (the picture is then the file's own, shown as a box that names the object).
QByteArray previewPngOf(const XlsPictureStore::Picture &picture)
{
    if (picture.bytes.isEmpty() || picture.bytes.size() > ole::limits().pictureBytes * 4) return QByteArray();
    const ole::Limits &limit = ole::limits();
    if (picture.extension == QLatin1String("emf") || picture.extension == QLatin1String("wmf")) {
        // (a metafile is drawn with the program's fonts: a program with no windowing system, a tool of the command line, has none to draw it with, and the picture stays the file's own)
        if (!qobject_cast<QGuiApplication *>(QCoreApplication::instance())) return QByteArray();
        Metafile metafile;
        if (!metafile.load(picture.bytes) || !metafile.isValid()) return QByteArray();
        return ole::pngOf(metafile.toImage(std::min(1600, limit.pictureSide)));
    }
    QByteArray bytes = picture.bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    const QSize size = reader.size();
    if (!size.isValid() || size.width() > limit.pictureSide || size.height() > limit.pictureSide || qint64(size.width()) * size.height() > qint64(limit.pictureSide) * 1024) return QByteArray();
    if (picture.extension == QLatin1String("png") && picture.bytes.size() <= limit.pictureBytes) return picture.bytes;
    return ole::pngOf(reader.read());
}

} // namespace

void xlsPicturesToDrawing(const Sheet &sheet, const QVector<XlsSheetPicture> &pictures, const QVector<XlsPictureStore::Picture> &media, ImportedDrawing *out, QVector<int> *seqs, const XlsOleStorages *storages)
{
    *out = ImportedDrawing();
    if (seqs) seqs->clear();
    if (pictures.isEmpty()) return;
    // where each column and row begins, in pixels, as far as the pictures reach: the frame of a picture (its place and size, which a picture is drawn from) is what its cells make of it
    quint32 lastCol = 0, lastRow = 0;
    for (const XlsSheetPicture &sp : pictures) {
        lastCol = std::max(lastCol, std::min<quint32>(std::max(sp.shape.anchor.col1, sp.shape.anchor.col2), kMaxColumns - 1));
        lastRow = std::max(lastRow, std::min<quint32>(std::max(sp.shape.anchor.row1, sp.shape.anchor.row2), kMaxRows - 1));
    }
    const XlsFrames frames(sheet, lastCol, lastRow);
    // the pictures, as the file names them: a file for each that a shape uses
    QVector<int> relOfMedia(media.size(), -1);
    int shapeId = 1000;   // (past the numbers of the sheet's charts, which a save of the sheet writes in the same drawing)
    QSet<quint32> objectsMade;   // (an object is made once from each storage, whatever number of pictures name it)
    for (const XlsSheetPicture &sp : pictures) {
        if (sp.media < 0 || sp.media >= media.size()) continue;
        const XlsPictureShape &s = sp.shape;
        if (relOfMedia[sp.media] < 0) {
            ImportedMedia m;
            m.name = QStringLiteral("image%1.%2").arg(out->media.size() + 1).arg(media[sp.media].extension);
            m.bytes = media[sp.media].bytes;
            relOfMedia[sp.media] = int(out->rels.size());
            ImportedRel rel;
            rel.id = QStringLiteral("rIdP%1").arg(out->rels.size() + 1);
            rel.media = int(out->media.size());
            out->media.append(m);
            out->rels.append(rel);
        }
        const QString relId = out->rels[relOfMedia[sp.media]].id;
        const DrawingAnchor anchor = frames.anchor(s.anchor);
        ++shapeId;
        const QString name = s.name.isEmpty() ? QStringLiteral("Picture %1").arg(shapeId - 1000) : s.name;
        QByteArray xml = "<xdr:pic><xdr:nvPicPr><xdr:cNvPr id=\"" + number(shapeId) + "\" name=\"" + escaped(name) + "\"";
        if (!s.description.isEmpty()) xml += " descr=\"" + escaped(s.description) + "\"";
        if (s.hidden) xml += " hidden=\"1\"";
        // an embedded object this picture shows: its bytes, the picture as a PNG, and the frame (the drawing marks the picture as sheet/odsdraw.h does, so that a window that holds the objects takes it out)
        QByteArray mark;
        const DrawingAnchor frameAnchor = anchor;
        if (storages && s.ole && !objectsMade.contains(s.oleKey) && storages->contains(s.oleKey) && !s.hidden && out->objects.size() < ole::limits().objects) {
            const XlsOleStorage &stored = (*storages)[s.oleKey];
            objectsMade.insert(s.oleKey);
            ImportedObject object;
            object.progId = stored.progId;
            object.bytes = stored.bytes;
            const int objectIndex = int(out->objects.size());
            out->objects.append(object);
            const QByteArray png = previewPngOf(media[sp.media]);
            ImportedFrame frame;
            frame.object = objectIndex;
            if (!png.isEmpty()) {
                ImportedMedia m;
                m.name = QStringLiteral("oleimage%1.png").arg(objectIndex + 1);
                m.bytes = png;
                frame.media = int(out->media.size());
                out->media.append(m);
            } else {
                frame.media = out->rels[relOfMedia[sp.media]].media;
            }
            frame.fromCol = frameAnchor.from.col;
            frame.fromRow = frameAnchor.from.row;
            frame.fromColOff = frameAnchor.from.colOff;
            frame.fromRowOff = frameAnchor.from.rowOff;
            frame.toCol = frameAnchor.to.col;
            frame.toRow = frameAnchor.to.row;
            frame.toColOff = frameAnchor.to.colOff;
            frame.toRowOff = frameAnchor.to.rowOff;
            out->frames.append(frame);
            ImportedRel rel;
            rel.id = QStringLiteral("rIdO%1").arg(objectIndex + 1);
            rel.object = objectIndex;
            out->rels.append(rel);
            mark = "<a:extLst><a:ext uri=\"" + QByteArray(odsdraw::kObjectUri) + "\"><jo:object xmlns:jo=\"" + QByteArray(odsdraw::kObjectNs) + "\" r:id=\"" + rel.id.toUtf8() + "\" progId=\"" + escaped(stored.progId) + "\"/></a:ext></a:extLst>";
        }
        xml += mark.isEmpty() ? QByteArray("/>") : ">" + mark + "</xdr:cNvPr>";
        xml += "<xdr:cNvPicPr><a:picLocks noChangeAspect=\"1\"/></xdr:cNvPicPr></xdr:nvPicPr><xdr:blipFill><a:blip r:embed=\"" + relId.toUtf8() + "\"/>";
        if (s.crop[0] > 0 || s.crop[1] > 0 || s.crop[2] > 0 || s.crop[3] > 0) {
            xml += "<a:srcRect";
            if (s.crop[0] > 0) xml += " l=\"" + number(qRound64(s.crop[0] * 100000)) + "\"";
            if (s.crop[1] > 0) xml += " t=\"" + number(qRound64(s.crop[1] * 100000)) + "\"";
            if (s.crop[2] > 0) xml += " r=\"" + number(qRound64(s.crop[2] * 100000)) + "\"";
            if (s.crop[3] > 0) xml += " b=\"" + number(qRound64(s.crop[3] * 100000)) + "\"";
            xml += "/>";
        }
        xml += "<a:stretch><a:fillRect/></a:stretch></xdr:blipFill><xdr:spPr><a:xfrm";
        if (s.turn > 0) xml += " rot=\"" + number(s.turn) + "\"";
        if (s.flipH) xml += " flipH=\"1\"";
        if (s.flipV) xml += " flipV=\"1\"";
        // (a picture that is turned is still the frame the cells give: it is turned about the middle of it)
        qint64 x1, y1, x2, y2;
        frames.frame(anchor, &x1, &y1, &x2, &y2);
        xml += "><a:off x=\"" + number(x1) + "\" y=\"" + number(y1) + "\"/><a:ext cx=\"" + number(std::max<qint64>(0, x2 - x1)) + "\" cy=\"" + number(std::max<qint64>(0, y2 - y1)) + "\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></xdr:spPr></xdr:pic>";
        out->anchors.append(objectAnchorXml(anchor, QByteArray(), xml));
        if (seqs) seqs->append(s.seq);
    }
}

} // namespace jp::office::sheet
