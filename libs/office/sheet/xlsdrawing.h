#pragma once
// The drawn objects of a worksheet in the old binary format. A sheet's objects are records of two kinds that go together: a drawing record (the shape: where it sits, its properties) and the
// object record after it (what kind of object it is). The pictures the shapes name are in the workbook's drawing group, one store for the whole file. This reads a shape out of a drawing
// record, and the store's pictures once each, with the same readers the drawing records of the other old formats use (office/odraw.h); a picture becomes an anchor of the drawing part the
// XML form keeps (sheet/drawing.h), so that it is shown and written as a picture of an .xlsx workbook is.
//
// All of it comes from a stranger's file: every length is checked against its record, the pictures kept are at most kMaxXlsPicturesPerSheet to a sheet and kMaxXlsPicturesPerBook to a
// workbook, one at most kMaxXlsPictureBytes and all together kMaxXlsPictureTotal, and the store is decoded once however often it is named. What is past a limit is counted, not kept.

#include "office/odraw.h"
#include "office/odraw_props.h"
#include "sheet/sheetmodel.h"
#include "sheet/xlschart.h"

#include <QByteArray>
#include <QHash>
#include <QString>
#include <QVector>

namespace jp::office::sheet {

// The pictures one sheet may have, and one workbook: real files have at most a few hundred to a sheet (the survey's largest is far below), and the XML form reads 10,000 anchors to a part and 50,000
// objects to a workbook.
constexpr int kMaxXlsPicturesPerSheet = 10000;
constexpr int kMaxXlsPicturesPerBook = 50000;
// One picture's bytes once read (a compressed metafile is inflated to this at most), and all the pictures of a workbook (the XML form's limits, as the other old formats keep them).
constexpr qint64 kMaxXlsPictureBytes = qint64(32) << 20;
constexpr qint64 kMaxXlsPictureTotal = qint64(256) << 20;
// The pictures of the store that are looked at, whatever the file says it holds (the store's reader keeps to the same number).
constexpr int kMaxXlsStoreEntries = 100000;

// The last shape of a drawing record (the record before an object holds that object's shape; the first of a sheet also begins the drawing, with its group).
struct XlsShape {
    bool found = false;
    XlsAnchor anchor;
    bool haveAnchor = false;
    odraw::Props props;
    quint16 flags = 0;   // the shape atom's flags (turned over, and so on)
};
XlsShape readXlsShape(const QByteArray &record);

// What a picture's shape says of it.
struct XlsPictureShape {
    XlsAnchor anchor;
    int store = 0;                   // its place in the workbook's picture store, from 1 (0: none)
    double crop[4] = {0, 0, 0, 0};   // the part cut off the left, top, right, and bottom, as a part of the picture
    qint64 turn = 0;                 // the turn, in sixty-thousandths of a degree (0 to 21,599,999)
    bool flipH = false, flipV = false;
    bool hidden = false;
    bool hasLink = false;            // the picture is a link (a hyperlink of its own): not read
    QString name, description;
};
// A picture's shape from the drawing record's shape; false if it has no anchor to put the picture at.
bool pictureOfShape(const XlsShape &shape, XlsPictureShape *out);

// The pictures of a workbook's store, each decoded once the first time it is asked for.
class XlsPictureStore {
public:
    XlsPictureStore() = default;
    // The store's entries (from the drawing group's record, joined with its continuations); at most kMaxXlsStoreEntries are kept.
    explicit XlsPictureStore(const QByteArray &drawingGroup);

    struct Picture {
        QByteArray bytes;
        QString extension;   // "png", "jpeg", "bmp", "tiff", "emf", "wmf"
    };
    enum class Why { Fine, NoSuchPicture, Unreadable, TooLarge, OverTotal };
    // The picture at `place` (from 1), decoded at the first ask; `why` says why there is none. The bytes of the pictures given out are counted to kMaxXlsPictureTotal.
    const Picture *get(int place, Why *why = nullptr);
    int entries() const { return int(m_entries.size()); }
    // How many pictures were decoded (a test counts them: one named many times is decoded once).
    int decoded() const { return m_decoded; }
    qint64 bytesDecoded() const { return m_bytes; }
    // What the compressed pictures asked for were allowed to inflate to, together (never more than the total limit): the work of the inflating, kept or not.
    qint64 inflateWork() const { return m_inflateWork; }
    // The most the decoded pictures may come to in all (kMaxXlsPictureTotal unless a test makes it less).
    void setTotalLimit(qint64 limit) { m_totalLimit = limit; }
    qint64 totalLimit() const { return m_totalLimit; }

private:
    struct Slot {
        bool done = false;
        Why why = Why::Fine;
        Picture picture;
    };
    QVector<OdrawStoreEntry> m_entries;
    QHash<int, Slot> m_slots;
    qint64 m_pictureWork = 0;   // what the pictures of the file have used of the work the slow kinds may do together (odraw.h)
    qint64 m_bytes = 0;
    qint64 m_inflateWork = 0;
    qint64 m_totalLimit = kMaxXlsPictureTotal;
    int m_decoded = 0;
};

// A picture of a sheet as it is kept between the open and the read of the sheet: its shape, and the place in the sheet's pictures of the bytes it shows (one picture named by several shapes
// is one place).
struct XlsSheetPicture {
    XlsPictureShape shape;
    int media = 0;   // the place among the book's decoded pictures of the sheet
};

// The object kinds the format's object record names (the kind of the object, not the shape).
enum class XlsObjectKind : quint8 { Picture, TextBox, Line, Shape, Group, FormControl, DropDown, Other };
XlsObjectKind xlsObjectKind(quint16 objectType);

// The drawing of a sheet made of its pictures: each anchor (as the XML form writes one), the relationships to the pictures, and the picture files. `pictures` are in the order they are drawn;
// `media` are the files they name by `media`. The columns and rows of `sheet` give the sizes the anchor's parts of a cell are parts of.
void xlsPicturesToDrawing(const Sheet &sheet, const QVector<XlsSheetPicture> &pictures, const QVector<XlsPictureStore::Picture> &media, ImportedDrawing *out);

} // namespace jp::office::sheet
