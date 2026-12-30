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
#include "sheet/drawing.h"
#include "sheet/notes.h"
#include "sheet/sheetmodel.h"
#include "sheet/xlschart.h"
#include "sheet/xlsole.h"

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
constexpr quint16 kXlsRootShape = 0x0004;   // the flag of the root of a sheet's drawing, the group all its shapes lie in
struct XlsShape {
    bool found = false;
    XlsAnchor anchor;
    bool haveAnchor = false;
    odraw::Props props;
    quint16 flags = 0;   // the shape atom's flags (turned over, and so on)
    quint16 type = 0;    // the shape atom's instance: the number of the shape's type (1 rectangle, 20 line, 202 text box, ...)
    bool childAnchor = false;                          // it has a child anchor (0xF00F): it lies in a group, whose coordinates the anchor is in
    qsizetype containerAt = 0, containerLength = 0;   // where the shape's own container (with its header) lies in the record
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
    int seq = 0;                     // its place among the sheet's drawn objects, pictures and text boxes together (the order they are drawn in)
    // The picture is what an embedded object (another program's document in the sheet) shows: the number its object record gives the object's storage, and the class name the record has.
    bool ole = false;
    quint32 oleKey = 0;
    QString oleClass;
};

// What an object record says of the picture's object. Embedded: the data is in a storage of the file (named from `key`), and `className` is the class the record gives (may be empty). Kept as a
// picture only: a link, a control, or data in the controls stream, which this program cannot carry (`Other`). None: the object is a plain picture, or the record is too short or damaged to say.
// Every length is checked against the record.
enum class XlsOleKind { None, Embedded, Other };
XlsOleKind xlsObjectOle(const QByteArray &data, qsizetype pos, qsizetype length, quint32 *key, QString *className);
// Most characters of a class name that are read (real ones are at most a few dozen).
constexpr int kMaxXlsOleClassChars = 255;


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

// A sheet's text boxes, shapes, and lines, as read at the open (a shape or a line is kept the way a text box is, and is told apart by `kind`; a shape with words is a shape with text, not a text box): the shape (the shape's own container of the drawing record, which the shared drawing reader reads the look from), where it sits, and its words with the
// formatting runs and the box's own settings from the text record after the object. The numbers of fonts are the file's.
struct XlsTextBox {
    XlsAnchor anchor;
    XlsObjectKind kind = XlsObjectKind::TextBox;   // the object record's kind: a text box, a shape (rectangle, oval, ...), or a line
    QByteArray shape;                           // the shape's container, header included
    QString words;
    QVector<QPair<quint32, quint32>> runs;      // the character each run begins at and its font, in the file's order
    quint16 flags = 0;                          // the text record's flags: alignment across (bits 1 to 3) and up and down (bits 4 to 6)
    quint16 turn = 0;                           // how the text is turned inside the box: 0 not, 1 stacked, 2 up, 3 down
    int seq = 0;                                // its place among the sheet's drawn objects, with the pictures
    bool cut = false;                           // some of its words or runs were not read
    bool hasText = false;                       // the text record after the object was there (a box that is really empty has one that says no characters)
};

// What a sheet's text boxes may come to. Real files (a survey of 7,221 boxes in 357 practice workbooks) have at most 1,465 text boxes to a sheet, 10,611 characters in one and 23,759 in a workbook, 81 runs
// of formatting in one box and 1,410 in a workbook, a shape of 4,459 bytes and 91,214 in a workbook; the format's own count of characters is 65,535 and of runs 8,191. A sheet's pictures and text boxes
// together are at most kMaxXlsPicturesPerSheet (the XML form's own limit of the anchors of one drawing).
constexpr int kMaxXlsTextBoxesPerSheet = 10000;
constexpr int kMaxXlsTextBoxesPerBook = 50000;
constexpr qint64 kMaxXlsTextCharsPerSheet = qint64(8) << 20;
constexpr qint64 kMaxXlsTextCharsPerBook = qint64(32) << 20;
constexpr qint64 kMaxXlsTextBoxShapeBytes = qint64(128) << 10;          // one shape's container (real ones are a few hundred bytes)
constexpr qint64 kMaxXlsTextBoxShapeBytesPerBook = qint64(8) << 20;    // all of them (real files: under 400 KB)
constexpr int kMaxXlsTextRunsPerBox = 4096;
constexpr qint64 kMaxXlsTextRunsPerBook = qint64(64) << 10;   // (real files: at most a few thousand)
// The paragraphs of a box (each line end makes one, and each is written as an element of its own, about 180 bytes of drawing XML, so the characters alone do not bound what is built: 65,535 line ends
// are 11 MB). Real files have at most 70 line ends in a box and 451 in a workbook (and 1,465 boxes, each one paragraph at least).
constexpr qint64 kMaxXlsTextParagraphsPerBox = 1024;
constexpr qint64 kMaxXlsTextParagraphsPerBook = qint64(64) << 10;
// The paragraphs a box's words make (none for no words): a line ends at a line feed, a carriage return, or both together.
qint64 xlsParagraphsOf(const QString &words);

// A shape's container as the drawing record holds it, made whole: a text box's container says it holds the client text box marker (its last atom), which a sheet's file writes in the record after the
// object, so the container is longer than the record has. The copy says what it holds, and ends with the marker.
QByteArray xlsClosedShape(const QByteArray &container);

// The drawing group's default properties (the property records of its container, headers included), for the drawing reader.
QByteArray xlsDrawingDefaults(const QByteArray &drawingGroup);

// What a text box needs from the workbook to be made into an object of the sheet: its fonts (as the file numbers them) with their colors, and the places of the palette's colors.
struct XlsTextBoxContext {
    QVector<FontSpec> fonts;
    QVector<quint32> fontColors;   // 0xRRGGBB for each font
    QVector<quint32> palette;      // 0xRRGGBB for each place of the palette (64 of them)
    QByteArray defaults;           // the drawing group's default properties
};
// What a text box comes to, without its place: whether the shared drawing reader makes a box of it, and what of it is not read (see XlsTextBoxLoss).
// (LossWords: a line that has words, which it cannot show.) `xmlBytes`, if given, is what the shape's own element of the drawing comes to without its words.
enum XlsTextBoxLoss : quint8 { LossNone = 0, LossFill = 1, LossTurn = 2, LossVertical = 4, LossLink = 8, LossWords = 16 };
bool xlsTextBoxReadable(const XlsTextBox &box, const XlsTextBoxContext &context, quint8 *loss, qint64 *xmlBytes = nullptr);
// What a shape's own element of the drawing may come to (a freeform's points make most of it: real shapes are a few hundred bytes to a few thousand; the format's own reach is more than
// 30 times a shape's bytes), one shape's and all of a workbook's. A shape past either is left out and told.
constexpr qint64 kMaxXlsShapeXmlBytes = qint64(512) << 10;
constexpr qint64 kMaxXlsShapeXmlPerBook = qint64(16) << 20;

// Where each column and row of a sheet begins (in pixels, as far as `lastCol` and `lastRow` reach), to turn the cells an object sits between into the anchor the XML form keeps and the frame they make.
class XlsFrames {
public:
    XlsFrames(const Sheet &sheet, quint32 lastCol, quint32 lastRow);
    DrawingAnchor anchor(const XlsAnchor &a) const;
    // The frame of an anchor's cells in EMU (hidden and resized columns and rows counted).
    void frame(const DrawingAnchor &anchor, qint64 *x1, qint64 *y1, qint64 *x2, qint64 *y2) const;

private:
    NoteGrid m_grid;
    QVector<qint64> m_colStart, m_rowStart;
};

// Adds the sheet's text boxes to `out` as anchors of its drawing (xdr:sp with the words, as a text box of the XML form is), among the anchors already there by their place among the drawn
// objects (`seq`; pictures first when they have the same). Returns the number it could not make an object of (none, when xlsTextBoxReadable said yes for each); `failedByKind`, if given, is
// resized to the number of kinds and holds that number for each kind (by XlsObjectKind), so that each can be told.
int xlsTextBoxesToDrawing(const Sheet &sheet, const QVector<XlsTextBox> &boxes, const QVector<int> &pictureSeqs, const XlsTextBoxContext &context, ImportedDrawing *out, QVector<qint64> *failedByKind = nullptr);

// The PNG an embedded object keeps for the picture it shows: the picture itself if it is a PNG within the object core's caps, else empty (the object then keeps the picture as the file had it).
QByteArray xlsObjectPreviewPng(const XlsPictureStore::Picture &picture);

// The drawing of a sheet made of its pictures: each anchor (as the XML form writes one), the relationships to the pictures, and the picture files. `pictures` are in the order they are drawn;
// `media` are the files they name by `media`. The columns and rows of `sheet` give the sizes the anchor's parts of a cell are parts of.
// A picture that shows an embedded object whose storage is in `storages` is also made an object of the drawing (the object's bytes, the picture it shows as a PNG, and the frame it fills, marked as
// sheet/odsdraw.h marks them), once for each storage; the others are pictures as before.
void xlsPicturesToDrawing(const Sheet &sheet, const QVector<XlsSheetPicture> &pictures, const QVector<XlsPictureStore::Picture> &media, ImportedDrawing *out, QVector<int> *seqs = nullptr,
                          const XlsOleStorages *storages = nullptr);

} // namespace jp::office::sheet
