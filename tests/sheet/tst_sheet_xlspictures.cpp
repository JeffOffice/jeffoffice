// Tests of the pictures the reader of the old binary workbook format finds on a sheet: the shape's place, size, cut, name, and order, the pictures of the drawing group's store (read once each, from
// records that may continue), and what is told of the drawn objects that are not read. Every workbook is built here from records, and every limit has a hostile one.
#include "xlshelpers.h"

#include "office/odraw.h"
#include "sheet/drawing.h"
#include "sheet/notes.h"
#include "io/cfb.h"
#include "io/zip.h"
#include "ole/embedobj.h"
#include "sheet/odsdraw.h"
#include "sheet/xlsdrawing.h"
#include "sheet/xlsxsave.h"

#include <QBuffer>
#include <QImage>
#include <tuple>

using namespace jp::office::sheet;

namespace {

QByteArray pngOf(int shade)
{
    QImage image(6, 4, QImage::Format_RGB32);
    image.fill(QColor(shade, 255 - shade, 40));
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return bytes;
}

// A sheet of one number with the given records after it.
Book bookOf(const QByteArray &sheetRecords, const QList<QByteArray> &files = {pngOf(10)}, int splitAt = 0)
{
    Book b;
    b.after(pictureStore(files, 6, splitAt));
    b.sheet(QStringLiteral("S"), dimensions(40, 8) + sheetRecords);
    return b;
}

// A picture at the given cells (the first six numbers of an anchor are the cell and the part of it; see pictureShape) and the object that follows it.
QByteArray picture(int pib, const QList<int> &anchor, const QList<QPair<int, quint32>> &properties = QList<QPair<int, quint32>>(), int id = 1)
{
    return pictureShape(pib, anchor, properties) + drawnObject(8, id);
}

const QList<int> kWhere = {1, 512, 2, 128, 4, 0, 6, 64};


QByteArray atomOf(int version, int instance, int type, const QByteArray &data) { return W().u16(version | (instance << 4)).u16(type).u32(quint32(data.size())).raw(data); }

// A drawing record of one picture whose shape's properties (the picture's place in the store) lie `levels` containers deep, after `junk` records that say nothing, with the anchor at the shape's own level.
QByteArray shapeWithProperties(int levels, int junk, quint32 pib = 1)
{
    QByteArray props = atomOf(3, 1, 0xF00B, W().u16(0x0104).u32(pib));
    for (int i = 0; i < levels; ++i) props = atomOf(0xF, 0, 0xF003, props);
    QByteArray fill;
    for (int i = 0; i < junk; ++i) fill += atomOf(0, 0, 0xF011, QByteArray());
    const QByteArray shape = atomOf(2, 75, 0xF00A, W().u32(0x400).u32(0x0A00)) + fill + props + atomOf(0, 0, 0xF010, W().u16(0).u16(1).u16(0).u16(2).u16(0).u16(3).u16(0).u16(4).u16(0));
    const QByteArray group = atomOf(0xF, 0, 0xF004, atomOf(1, 0, 0xF009, QByteArray(16, '\0')) + atomOf(2, 0, 0xF00A, W().u32(0x400).u32(5)));
    return rec(0x00EC, atomOf(0xF, 0, 0xF002, atomOf(0, 1, 0xF008, W().u32(2).u32(0x800)) + atomOf(0xF, 0, 0xF003, group + atomOf(0xF, 0, 0xF004, shape))));
}

// The same drawing record with the length of every container made longer than the record: a sheet's containers count the shapes of the records that follow, which are not in this one.
QByteArray withContainersReachingPastTheRecord(QByteArray body, quint32 more = 5000)
{
    qsizetype at = 0;
    while (at + 8 <= body.size()) {
        const quint16 verInst = quint16(quint8(body[at]) | (quint8(body[at + 1]) << 8));
        quint32 length = quint32(quint8(body[at + 4])) | (quint32(quint8(body[at + 5])) << 8) | (quint32(quint8(body[at + 6])) << 16) | (quint32(quint8(body[at + 7])) << 24);
        if ((verInst & 0xF) == 0xF) {
            length += more;
            for (int k = 0; k < 4; ++k) body[at + 4 + k] = char((length >> (8 * k)) & 0xFF);
            at += 8;
        } else {
            at += 8 + qsizetype(length);
        }
    }
    return body;
}

QString texts(const QStringList &list) { return list.join(QStringLiteral("|")); }

// The data of an embedded object's storage as the tests make it (told apart by the number).
QByteArray objectData(quint32 key)
{
    QByteArray out(900, '\0');
    for (int i = 0; i < out.size(); ++i) out[i] = char((quint32(i) * 31u + key * 7u) & 0xFF);
    return out;
}

// A workbook of one sheet that holds one picture for each of the numbers in `keys` (each with an object record that names that number and the class "Package", or the record given for it), and a storage of
// the file for each of the numbers in `stored` (the object's data in a stream). The picture is the same one for all.
QByteArray bookWithObjects(const QList<quint32> &keys, const QList<quint32> &stored, const QList<QByteArray> &records = QList<QByteArray>())
{
    QByteArray cells = dimensions(40, 8);
    for (int i = 0; i < keys.size(); ++i)
        cells += pictureShape(1, {1, 0, 2 + i, 0, 4, 0, 3 + i, 0}) + (i < records.size() ? records[i] : oleObject(1 + i, keys[i], QStringLiteral("Package")));
    Book b;
    b.after(pictureStore({pngOf(10)}));
    b.sheet(QStringLiteral("S"), cells);
    jp::cfb::File f;
    if (!jp::cfb::read(b.file(), &f)) return QByteArray();
    for (const quint32 key : stored) {
        jp::cfb::Entry storage;
        storage.type = jp::cfb::Entry::Storage;
        storage.name = QStringLiteral("MBD%1").arg(key, 8, 16, QLatin1Char('0')).toUpper();
        storage.clsid = QByteArray(16, char(key & 0x7F));
        f.entries << storage;
        const int at = int(f.entries.size()) - 1;
        f.entries[0].children << at;
        jp::cfb::Entry data;
        data.type = jp::cfb::Entry::Stream;
        data.name = QStringLiteral("Contents");
        data.data = objectData(key);
        f.entries << data;
        f.entries[at].children << int(f.entries.size()) - 1;
        // (the program ID is the one the object's own CompObj stream gives: a header, the user type, the clipboard format, and the ID)
        jp::cfb::Entry compObj;
        compObj.type = jp::cfb::Entry::Stream;
        compObj.name = QString(QChar(1)) + QStringLiteral("CompObj");
        compObj.data = QByteArray(28, '\0') + W().u32(7).raw(QByteArray("Object\0", 7)).u32(0).u32(8).raw(QByteArray("Package\0", 8)).bytes();
        f.entries << compObj;
        f.entries[at].children << int(f.entries.size()) - 1;
    }
    return jp::cfb::write(f);
}

} // namespace

class SheetXlsPictureTests : public QObject {
    Q_OBJECT

    static bool read(const Book &b, Workbook *wb, Sheet *s, int index = 0)
    {
        QString why;
        if (!openBook(b, wb, &why)) {
            qWarning("%s", qPrintable(why));
            return false;
        }
        return wb->readSheet(index, s);
    }

private Q_SLOTS:
    // A picture of a sheet is read into the drawing the XML form keeps: its place between two cells, how far into each, and its bytes; and the sheet is no longer said to have pictures that are left out.
    void aPictureIsReadWithItsPlaceAndBytes()
    {
        const QByteArray png = pngOf(10);
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(picture(1, kWhere), {png}), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(1));
        QCOMPARE(s.importedDrawing.media.size(), qsizetype(1));
        QCOMPARE(s.importedDrawing.media[0].bytes, png);
        QCOMPARE(s.importedDrawing.rels.size(), qsizetype(1));
        const NoteGrid grid(s);
        const QString xml = QString::fromUtf8(s.importedDrawing.anchors[0]);
        const auto emu = [](int pixels) { return QString::number(qint64(pixels) * 9525); };
        QVERIFY2(xml.contains(QStringLiteral("<xdr:from><xdr:col>1</xdr:col><xdr:colOff>") + emu(NoteGrid::pixelsOf(512, grid.columnPixels(1), 1024)) + QStringLiteral("</xdr:colOff><xdr:row>2</xdr:row><xdr:rowOff>")
                              + emu(NoteGrid::pixelsOf(128, grid.rowPixels(2), 256))), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("<xdr:to><xdr:col>4</xdr:col><xdr:colOff>0</xdr:colOff><xdr:row>6</xdr:row><xdr:rowOff>") + emu(NoteGrid::pixelsOf(64, grid.rowPixels(6), 256))), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("r:embed=\"") + s.importedDrawing.rels[0].id), qPrintable(xml));
        QVERIFY2(!wb.skippedFeatures().contains(QStringLiteral("pictures and other drawing objects")), qPrintable(texts(wb.skippedFeatures())));
        QVERIFY2(wb.skippedFeatures().isEmpty(), qPrintable(texts(wb.skippedFeatures())));
        QVERIFY(wb.hasImportedPictures(0));
    }

    // The parts of a cell are the sizes the sheet's own columns and rows give: a hidden column or row has none, and a wider one has more.
    void hiddenAndResizedColumnsAndRowsGiveTheOffsets()
    {
        const QByteArray cols = colinfo(1, 1, 0, 0, 1) + colinfo(2, 2, 40 * 256);
        const QByteArray rows = rowRec(2, 0, 0x20 | 0x40) + rowRec(3, 600, 0x40);
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(cols + rows + picture(1, {1, 900, 2, 200, 2, 512, 3, 128})), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(1));
        const NoteGrid grid(s);
        QCOMPARE(grid.columnPixels(1), 0);
        QCOMPARE(grid.rowPixels(2), 0);
        const QString xml = QString::fromUtf8(s.importedDrawing.anchors[0]);
        const auto emu = [](int pixels) { return QString::number(qint64(pixels) * 9525); };
        // (the offsets into the hidden column and row are 0, and into the others are their parts of the sizes they have)
        QVERIFY2(xml.contains(QStringLiteral("<xdr:from><xdr:col>1</xdr:col><xdr:colOff>0</xdr:colOff><xdr:row>2</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:from>")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("<xdr:to><xdr:col>2</xdr:col><xdr:colOff>") + emu(NoteGrid::pixelsOf(512, grid.columnPixels(2), 1024)) + QStringLiteral("</xdr:colOff><xdr:row>3</xdr:row><xdr:rowOff>")
                              + emu(NoteGrid::pixelsOf(128, grid.rowPixels(3), 256))), qPrintable(xml));
        QVERIFY(grid.columnPixels(2) > grid.columnPixels(0));
        QVERIFY(grid.rowPixels(3) > grid.rowPixels(0));
    }

    // The cut, the name, the alternative text, the turn, a flip, and a hidden picture are kept.
    void cutNameAndLookAreKept()
    {
        const QList<QPair<int, quint32>> props = {{0x0100, 0x00004000}, {0x0102, 0x00008000}, {0x0003, 0x0}, {0x0004, 0x005A0000}, {0x03BF, 0x00020002}};
        const QByteArray shape = pictureShape(1, kWhere, props, 0, 0x0A00 | 0x40, QStringLiteral("Logo & \"mark\""), QStringLiteral("A <red> square")) + drawnObject(8);
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(shape), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(1));
        const QString xml = QString::fromUtf8(s.importedDrawing.anchors[0]);
        QVERIFY2(xml.contains(QStringLiteral("<a:srcRect l=\"50000\" t=\"25000\"/>")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("name=\"Logo &amp; &quot;mark&quot;\"")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("descr=\"A &lt;red&gt; square\"")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral(" hidden=\"1\"")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("rot=\"5400000\"")) && xml.contains(QStringLiteral("flipH=\"1\"")), qPrintable(xml));
    }

    // What the picture does when cells change size comes from the record's flag.
    void whatItDoesWhenCellsChangeComesFromTheFlag()
    {
        for (const auto &[flag, text] : QList<QPair<int, QString>>{{0, QString()}, {2, QStringLiteral("editAs=\"oneCell\"")}, {3, QStringLiteral("editAs=\"absolute\"")}}) {
            Workbook wb;
            Sheet s;
            QVERIFY(read(bookOf(pictureShape(1, kWhere, {}, flag) + drawnObject(8)), &wb, &s));
            QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(1));
            const QString xml = QString::fromUtf8(s.importedDrawing.anchors[0]);
            if (text.isEmpty()) QVERIFY2(!xml.contains(QStringLiteral("editAs")), qPrintable(xml));
            else QVERIFY2(xml.contains(text), qPrintable(xml));
        }
    }

    // The pictures are drawn in the order of the file, and one that several shapes name is one file with one relationship.
    void stackingOrderAndSharedPictures()
    {
        const QByteArray a = pngOf(10), b = pngOf(200);
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(picture(2, {0, 0, 0, 0, 1, 0, 1, 0}, {}, 1) + picture(1, {2, 0, 2, 0, 3, 0, 3, 0}, {}, 2) + picture(2, {4, 0, 4, 0, 5, 0, 5, 0}, {}, 3), {a, b}), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(3));
        QCOMPARE(s.importedDrawing.media.size(), qsizetype(2));
        QCOMPARE(s.importedDrawing.rels.size(), qsizetype(2));
        QCOMPARE(s.importedDrawing.media[0].bytes, b);   // (the first shape's picture is entry 2)
        QCOMPARE(s.importedDrawing.media[1].bytes, a);
        const auto col = [&](int k) { return QString::fromUtf8(s.importedDrawing.anchors[k]).section(QStringLiteral("<xdr:col>"), 1, 1).section(QLatin1Char('<'), 0, 0).toInt(); };
        QCOMPARE(QList<int>({col(0), col(1), col(2)}), (QList<int>{0, 2, 4}));
        QCOMPARE(QString::fromUtf8(s.importedDrawing.anchors[0]).section(QStringLiteral("r:embed=\""), 1, 1).section(QLatin1Char('"'), 0, 0), QString::fromUtf8(s.importedDrawing.anchors[2]).section(QStringLiteral("r:embed=\""), 1, 1).section(QLatin1Char('"'), 0, 0));
    }

    // A store entry the shapes name many times is decoded once, and the pictures given out are counted to the total.
    void aStoreEntryNamedManyTimesIsDecodedOnce()
    {
        const QByteArray file = pictureStore({pngOf(10), pngOf(20)});
        XlsPictureStore store(file.mid(4));
        QCOMPARE(store.entries(), 2);
        for (int i = 0; i < 50; ++i) QVERIFY(store.get(2));
        QCOMPARE(store.decoded(), 1);
        QCOMPARE(store.get(2)->bytes, pngOf(20));
        QCOMPARE(store.bytesDecoded(), qint64(pngOf(20).size()));
        XlsPictureStore::Why why;
        QVERIFY(!store.get(0, &why));
        QCOMPARE(int(why), int(XlsPictureStore::Why::NoSuchPicture));
        QVERIFY(!store.get(3, &why));
        QCOMPARE(int(why), int(XlsPictureStore::Why::NoSuchPicture));
        QVERIFY(!store.get(-5, &why));
        QVERIFY(!store.get(0x7FFFFFFF, &why));
        QCOMPARE(store.decoded(), 1);   // (a place that is not there decodes nothing)
    }

    // A record of the drawing group, or of a shape, that goes on in the records that continue it is read whole.
    void continuedRecordsAreRead()
    {
        const QByteArray png = pngOf(10);
        QByteArray shape = pictureShape(1, kWhere, {}, 0, 0x0A00, QStringLiteral("Wide name"));
        const QByteArray body = shape.mid(4);
        // (the shape cut inside its anchor, and the store inside the picture's own bytes)
        const QByteArray split = rec(0x00EC, body.left(body.size() - 9)) + rec(0x003C, body.mid(body.size() - 9));
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(split + drawnObject(8), {png}, 120), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(1));
        QCOMPARE(s.importedDrawing.media[0].bytes, png);
        QVERIFY(QString::fromUtf8(s.importedDrawing.anchors[0]).contains(QStringLiteral("name=\"Wide name\"")));
    }

    // A picture that cannot be read is counted and named, not left out in silence, and does not stop the sheet's others.
    void aPictureThatCannotBeReadIsToldAndTheOthersAreRead()
    {
        // (no place in the store, a place far past it, a shape with no anchor, and an anchor cut short)
        const QByteArray noAnchor = pictureShape(1, {}, {}) + drawnObject(8, 4);
        const QByteArray shortAnchor = pictureShape(1, {1, 0, 1}, {}) + drawnObject(8, 5);
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(picture(0, kWhere, {}, 1) + picture(0x7FFFFFFF, kWhere, {}, 2) + noAnchor + shortAnchor + picture(1, kWhere, {}, 6)), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(1));
        QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("pictures that could not be read; 4 in all")), qPrintable(texts(wb.skippedFeatures())));
        QVERIFY2(!wb.skippedFeatures().contains(QStringLiteral("pictures and other drawing objects")), qPrintable(texts(wb.skippedFeatures())));
    }

    // A store that is cut short (a container longer than its record, an entry that says more than it has) gives no picture, and says so.
    void aCutShortStoreGivesNoPicturesAndIsTold()
    {
        QByteArray store = pictureStore({pngOf(10)});
        // the record's length as it was, with the bytes cut off the end
        QByteArray cut = store.left(store.size() - 30);
        cut[2] = char(quint8(cut.size() - 4));
        cut[3] = char((cut.size() - 4) >> 8);
        Book b;
        b.after(cut);
        b.sheet(QStringLiteral("S"), dimensions(4, 4) + picture(1, kWhere));
        Workbook wb;
        Sheet s;
        QVERIFY(read(b, &wb, &s));
        QVERIFY(s.importedDrawing.isEmpty());
        QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("pictures that could not be read; 1 in all")), qPrintable(texts(wb.skippedFeatures())));
        // an entry whose length is a lie
        QByteArray lie = pictureStore({pngOf(10)});
        lie[4 + 8 + 8 + 16 + 8 + 4] = char(0xFF);   // (the BSE record's length, in the group's store)
        lie[4 + 8 + 8 + 16 + 8 + 5] = char(0xFF);
        lie[4 + 8 + 8 + 16 + 8 + 6] = char(0xFF);
        Book c;
        c.after(lie);
        c.sheet(QStringLiteral("S"), dimensions(4, 4) + picture(1, kWhere));
        Workbook wc;
        Sheet sc;
        QVERIFY(read(c, &wc, &sc));
        QVERIFY(sc.importedDrawing.isEmpty());
    }

    // A compressed metafile that says it is far larger than any picture is not inflated, and a file of more than the most one picture may be is left out: told as past the limits.
    void pastTheLimitsOnOnePictureIsTold()
    {
        {
            // (a metafile record: 16 bytes of its number, the size it says it has, bounds, the compressed size, the method, and the filter)
            QByteArray blipData = QByteArray(16, 'u') + W().u32(0x7FFFFFFF).raw(QByteArray(24, '\0')).u32(10).u8(0).u8(0xFE).raw(QByteArray(10, 'x')).bytes();
            const QByteArray blip = W().u16(0x0000).u16(0xF01A).u32(quint32(blipData.size())).raw(blipData);
            const QByteArray bse = W().u16(0x0002 | (2 << 4)).u16(0xF007).u32(quint32(36 + blip.size())).raw(QByteArray(36, '\0')).raw(blip);
            const QByteArray group = W().u16(0xF).u16(0xF000).u32(quint32(8 + bse.size())).u16(0xF | (1 << 4)).u16(0xF001).u32(quint32(bse.size())).raw(bse);
            XlsPictureStore store(group);
            QCOMPARE(store.entries(), 1);
            XlsPictureStore::Why why;
            QVERIFY(!store.get(1, &why));
            QCOMPARE(int(why), int(XlsPictureStore::Why::TooLarge));   // (told by the size it says, nothing inflated)
            QCOMPARE(store.inflateWork(), qint64(0));
        }
        {
            // (one file past the most a picture may be)
            const QByteArray big(int(kMaxXlsPictureBytes) + 1, 'x');
            const QByteArray group = pictureStore({big}).mid(4);
            XlsPictureStore store(group);
            XlsPictureStore::Why why;
            QVERIFY(!store.get(1, &why));
            QCOMPARE(int(why), int(XlsPictureStore::Why::TooLarge));
            QCOMPARE(store.bytesDecoded(), qint64(0));
        }
        {
            // (the pictures of a workbook together: the second is over the total)
            const QByteArray group = pictureStore({pngOf(1), pngOf(2)}).mid(4);
            XlsPictureStore store(group);
            store.setTotalLimit(pngOf(1).size() + 5);
            XlsPictureStore::Why why;
            QVERIFY(store.get(1, &why));
            QVERIFY(!store.get(2, &why));
            QCOMPARE(int(why), int(XlsPictureStore::Why::OverTotal));
            QVERIFY(store.get(1));   // (the first is still given)
        }
    }

    // One picture on every sheet of a workbook is held once and written once: the saved package has one picture file with a reference from each sheet's drawing, and the saved file reads back with
    // the picture on every sheet.
    void aPictureOnManySheetsIsWrittenOnce()
    {
        const QByteArray a = pngOf(10);
        Book b;
        b.after(pictureStore({a}, 6, 0));
        const int sheets = 5;
        for (int i = 0; i < sheets; ++i) b.sheet(QStringLiteral("S%1").arg(i + 1), dimensions(40, 8) + picture(1, kWhere, {}, 1));
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        QByteArray bytes;
        QVERIFY2(saveXlsx(wb, SaveChanges(), &bytes, &why), qPrintable(why));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(bytes, parts));
        int files = 0, names = 0;
        for (auto it = parts.cbegin(); it != parts.cend(); ++it) {
            if (it.key().startsWith(QLatin1String("xl/media/"))) ++files;
            if (it.key().startsWith(QLatin1String("xl/drawings/_rels/")) && it.value().contains("../media/image1.png")) ++names;
        }
        QCOMPARE(files, 1);
        QCOMPARE(parts.value(QStringLiteral("xl/media/image1.png")), a);
        QCOMPARE(names, sheets);   // (every sheet's drawing names that one file)
    }

    // Many compressed pictures that each say they are as large as one may be: once the workbook's total is spent nothing more is inflated, and the rest are told as past the limits. What is
    // inflated is counted, so the work is what the total allows however many entries the file has.
    void inflatingStopsOnceTheTotalIsSpent()
    {
        QCOMPARE(XlsPictureStore().totalLimit(), kMaxXlsPictureTotal);
        const qint64 size = kMaxXlsPictureBytes;
        const QByteArray packed = qCompress(QByteArray(int(size), '\0'), 9).mid(4);
        const QByteArray blipData = QByteArray(16, 'u') + W().u32(quint32(size)).raw(QByteArray(24, '\0')).u32(quint32(packed.size())).u8(0).u8(0).raw(packed).bytes();
        const QByteArray blip = W().u16(0x0000).u16(0xF01A).u32(quint32(blipData.size())).raw(blipData);
        const QByteArray bse = W().u16(0x0002 | (2 << 4)).u16(0xF007).u32(quint32(36 + blip.size())).raw(QByteArray(36, '\0')).raw(blip);
        const int entries = 12;
        QByteArray all;
        for (int i = 0; i < entries; ++i) all += bse;
        const QByteArray group = W().u16(0xF).u16(0xF000).u32(quint32(8 + all.size())).u16(0xF | (entries << 4)).u16(0xF001).u32(quint32(all.size())).raw(all);
        XlsPictureStore store(group);
        QCOMPARE(store.entries(), entries);
        store.setTotalLimit(size * 2);
        int kept = 0, over = 0;
        for (int i = 1; i <= entries; ++i) {
            XlsPictureStore::Why why;
            if (store.get(i, &why)) ++kept;
            else if (why == XlsPictureStore::Why::OverTotal) ++over;
        }
        QCOMPARE(kept, 2);
        QCOMPARE(over, entries - 2);
        QCOMPARE(store.inflateWork(), size * 2);
        QCOMPARE(store.bytesDecoded(), size * 2);
    }

    // The most pictures a sheet may have: the rest are not kept, and the person is told how many.
    void aSheetKeepsAtMostSomePictures()
    {
        QByteArray records;
        for (int i = 0; i < kMaxXlsPicturesPerSheet + 3; ++i) records += picture(1, {i % 200, 0, i % 60000, 0, i % 200, 0, i % 60000, 0}, {}, i % 60000);
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(records), &wb, &s));
        QCOMPARE(int(s.importedDrawing.anchors.size()), kMaxXlsPicturesPerSheet);
        QCOMPARE(s.importedDrawing.media.size(), qsizetype(1));   // (all of them one picture: decoded once, one file)
        QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("pictures past the limits on their number and size; 3 in all")), qPrintable(texts(wb.skippedFeatures())));
    }

    // All the pictures of a workbook together are bounded too.
    void aWorkbookKeepsAtMostSomePictures()
    {
        const int perSheet = kMaxXlsPicturesPerSheet;
        QByteArray full;
        for (int i = 0; i < perSheet; ++i) full += picture(1, {i % 200, 0, 1, 0, i % 200, 0, 1, 0}, {}, 1 + i % 60000);
        Book b;
        b.after(pictureStore({pngOf(10)}));
        const int sheets = kMaxXlsPicturesPerBook / perSheet;
        for (int i = 0; i < sheets; ++i) b.sheet(QStringLiteral("S%1").arg(i + 1), dimensions(4, 4) + full);
        b.sheet(QStringLiteral("Last"), dimensions(4, 4) + picture(1, kWhere) + picture(1, kWhere, {}, 2));
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        Sheet last;
        QVERIFY(wb.readSheet(sheets, &last));
        QVERIFY(last.importedDrawing.isEmpty());
        QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("pictures past the limits on their number and size; 2 in all")), qPrintable(texts(wb.skippedFeatures())));
        Sheet first;
        QVERIFY(wb.readSheet(0, &first));
        QCOMPARE(int(first.importedDrawing.anchors.size()), perSheet);
    }

    // The objects that are not read are counted and named by kind, each with how many; a drop-down is a control unless the sheet has a filter, whose buttons they are.
    void everyKindOfObjectThatIsNotReadIsCountedAndNamed()
    {
        const QByteArray objects = pictureShape(0, kWhere) + drawnObject(6, 1) + pictureShape(0, kWhere) + drawnObject(6, 2) + pictureShape(0, kWhere) + drawnObject(1, 3) + pictureShape(0, kWhere) + drawnObject(2, 4)
                                   + pictureShape(0, kWhere) + drawnObject(9, 5) + pictureShape(0, kWhere) + drawnObject(7, 6) + pictureShape(0, kWhere) + drawnObject(0, 7) + pictureShape(0, kWhere) + drawnObject(0x14, 8)
                                   + pictureShape(0, kWhere) + drawnObject(0x31, 9);
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(objects), &wb, &s));
        const QStringList told = wb.skippedFeatures();
        QVERIFY2(told.contains(QStringLiteral("text boxes that could not be read; 2 in all")), qPrintable(texts(told)));   // (a picture frame is no text box: the drawing reader makes no box of it)
        QVERIFY2(told.contains(QStringLiteral("shapes; 2 in all")), qPrintable(texts(told)));
        QVERIFY2(told.contains(QStringLiteral("lines; 1 in all")), qPrintable(texts(told)));
        QVERIFY2(told.contains(QStringLiteral("groups of objects; 1 in all")), qPrintable(texts(told)));
        QVERIFY2(told.contains(QStringLiteral("form controls; 2 in all")), qPrintable(texts(told)));   // (the button and the drop-down)
        QVERIFY2(told.contains(QStringLiteral("other drawn objects; 1 in all")), qPrintable(texts(told)));
        QVERIFY2(!told.contains(QStringLiteral("pictures and other drawing objects")), qPrintable(texts(told)));
        QVERIFY(s.importedDrawing.isEmpty());
        // with a filter on the sheet, the drop-down is its button
        Workbook filtered;
        Sheet fs;
        Book plain;   // (no store of pictures: a filter's buttons are all this sheet draws)
        plain.sheet(QStringLiteral("S"), dimensions(4, 4) + rec(0x009D, W().u16(1)) + pictureShape(0, kWhere) + drawnObject(0x14, 1));
        QVERIFY(read(plain, &filtered, &fs));
        QVERIFY2(filtered.skippedFeatures().isEmpty(), qPrintable(texts(filtered.skippedFeatures())));
    }

    // A picture with a link of its own is shown, and the link is said not to be read.
    void aLinkOnAPictureIsTold()
    {
        Workbook wb;
        Sheet s;
        QByteArray link = W().u32(0).bytes();
        QVERIFY(read(bookOf(picture(1, kWhere, {{0x0382, 5}})), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(1));
        QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("links on pictures; 1 in all")), qPrintable(texts(wb.skippedFeatures())));
    }

    // Objects the reader can't tell the kind of (a record too short to have one) are still said to be there in the words they always had, and nothing breaks.
    void aCutShortObjectRecordIsStillSaid()
    {
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(pictureShape(1, kWhere) + rec(0x005D, W().u16(0x15)) + rec(0x005D, QByteArray()) + drawnObject(8, 3)), &wb, &s));
        QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("pictures and other drawing objects")), qPrintable(texts(wb.skippedFeatures())));
    }

    // Pictures in the store that no object of a sheet names are still said to be there.
    void aStoreNoObjectNamesIsStillSaid()
    {
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(QByteArray()), &wb, &s));
        QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("pictures and other drawing objects")), qPrintable(texts(wb.skippedFeatures())));
        QVERIFY(s.importedDrawing.isEmpty());
        QVERIFY(!wb.hasImportedPictures(0));
    }
    // A program may write the frame of a drawing where nothing is drawn: a store that holds no pictures, and on each sheet the root that every drawing begins with. Nothing is left out of such a
    // file, and nothing is said. A shape after the root that has no object is still said, and so is one in the root's place that is not marked as the root.
    void theFrameOfADrawingWithNothingInItIsNotSaid()
    {
        const auto shapeOf = [](quint32 flags) { return atomOf(0xF, 0, 0xF004, atomOf(1, 0, 0xF009, QByteArray(16, '\0')) + atomOf(2, 0, 0xF00A, W().u32(0x400).u32(flags))); };
        const auto drawingOf = [](const QByteArray &shapes) { return rec(0x00EC, atomOf(0xF, 0, 0xF002, atomOf(0, 1, 0xF008, W().u32(1).u32(0x400)) + atomOf(0xF, 0, 0xF003, shapes))); };
        const QByteArray root = shapeOf(5), lone = shapeOf(0xA00);
        const QString said = QStringLiteral("pictures and other drawing objects");
        struct Case {
            const char *what;
            QByteArray sheet;
            QList<QByteArray> files;
            bool isSaid;
        };
        const Case cases[] = {
            {"an empty store", QByteArray(), {}, false},
            {"an empty store and the root alone", drawingOf(root), {}, false},
            {"the root in two records", drawingOf(root) + drawingOf(root), {}, false},
            {"a shape with no object", drawingOf(lone), {}, true},
            {"the root, and a shape with no object", drawingOf(root + lone), {}, true},
            {"the root, and a shape with no object in the next record", drawingOf(root) + rec(0x00EC, lone), {}, true},
            {"a store with a picture no sheet shows", drawingOf(root), {pngOf(10)}, true},
        };
        for (const Case &c : cases) {
            Workbook wb;
            Sheet s;
            QVERIFY2(read(bookOf(c.sheet, c.files), &wb, &s), c.what);
            QVERIFY2(wb.skippedFeatures() == (c.isSaid ? QStringList{said} : QStringList()), qPrintable(QString::fromLatin1(c.what) + QLatin1String(": ") + texts(wb.skippedFeatures())));
        }
        // a store that counts a picture and does not have it is still said
        {
            Book b;
            b.after(rec(0x00EB, atomOf(0xF, 0, 0xF000, atomOf(0xF, 1, 0xF001, QByteArray()))));
            b.sheet(QStringLiteral("S"), number(0, 0, 1));
            Workbook wb;
            Sheet s;
            QVERIFY(read(b, &wb, &s));
            QCOMPARE(wb.skippedFeatures(), QStringList{said});
        }
        // a picture whose drawing follows the root in a record of its own is read, and nothing is said to be left out
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(drawingOf(root) + pictureShape(1, kWhere) + drawnObject(8, 1)), &wb, &s));
        QVERIFY2(wb.skippedFeatures().isEmpty(), qPrintable(texts(wb.skippedFeatures())));
        QVERIFY(wb.hasImportedPictures(0));
    }

    // A store whose container says it has more entries than the limit is read as far as the limit, and no further.
    void aStoreOfAbsurdlyManyEntriesIsKeptToTheLimit()
    {
        QByteArray entries;
        const QByteArray header = W().u8(6).u8(6).raw(QByteArray(16, 'u')).u16(0xFF).u32(0).u32(1).u32(0).u8(0).u8(0).u8(0).u8(0).bytes();
        const QByteArray one = atomOf(2, 6, 0xF007, header);
        entries.reserve(qsizetype(one.size()) * (kMaxXlsStoreEntries + 5));
        for (int i = 0; i < kMaxXlsStoreEntries + 5; ++i) entries += one;
        const QByteArray group = atomOf(0xF, 0, 0xF000, atomOf(0xF, 0xFFF, 0xF001, entries));
        XlsPictureStore store(group);
        QCOMPARE(store.entries(), kMaxXlsStoreEntries);
        XlsPictureStore::Why why;
        QVERIFY(!store.get(kMaxXlsStoreEntries, &why));
        QCOMPARE(int(why), int(XlsPictureStore::Why::Unreadable));
        QVERIFY(!store.get(kMaxXlsStoreEntries + 1, &why));
        QCOMPARE(int(why), int(XlsPictureStore::Why::NoSuchPicture));
    }

    // One picture of more than the most a picture may be is left out and told as past the limits, and the sheet's other picture is read.
    void aPictureOfTooManyBytesIsToldThroughTheWorkbook()
    {
        const QByteArray big(int(kMaxXlsPictureBytes) + 1, 'x');
        Book b;
        b.after(pictureStoreInChunks({big, pngOf(10)}));
        b.sheet(QStringLiteral("S"), dimensions(40, 8) + picture(1, kWhere, {}, 1) + picture(2, kWhere, {}, 2));
        Workbook wb;
        Sheet s;
        QVERIFY(read(b, &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(1));
        QCOMPARE(s.importedDrawing.media.size(), qsizetype(1));
        QCOMPARE(s.importedDrawing.media[0].bytes, pngOf(10));
        QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("pictures past the limits on their number and size; 1 in all")), qPrintable(texts(wb.skippedFeatures())));
        QVERIFY2(!wb.skippedFeatures().contains(QStringLiteral("pictures that could not be read; 1 in all")), qPrintable(texts(wb.skippedFeatures())));
    }

    // A drawing record cut short anywhere gives either the picture or a told one, never both and never neither; and the record after it is read as it always is.
    void aDrawingRecordCutShortAnywhereIsReadOrToldNeverLost()
    {
        const QByteArray whole = shapeWithProperties(0, 0);
        const QByteArray body = whole.mid(4);
        int shown = 0, told = 0;
        for (int cut = 0; cut <= body.size(); cut += 3) {
            Workbook wb;
            Sheet s;
            QVERIFY(read(bookOf(rec(0x00EC, body.left(cut)) + drawnObject(8, 1) + picture(1, kWhere, {}, 2)), &wb, &s));
            const int anchors = int(s.importedDrawing.anchors.size());
            const bool saidUnread = wb.skippedFeatures().contains(QStringLiteral("pictures that could not be read; 1 in all"));
            QVERIFY2(anchors == 1 || anchors == 2, qPrintable(QString::number(cut)));
            QVERIFY2((anchors == 2) != saidUnread, qPrintable(QString::number(cut) + QLatin1Char(' ') + texts(wb.skippedFeatures())));
            anchors == 2 ? ++shown : ++told;
        }
        QVERIFY(shown > 0 && told > 0);
        // (the same record, whole, is the picture)
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(whole + drawnObject(8, 1)), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(1));
    }

    // Lengths that reach past the record or the stream, and counts that say far more than there is, are never followed: the picture is read or told, and the next one is read.
    void lengthsAndCountsPastTheDataAreNotFollowed()
    {
        QByteArray body = shapeWithProperties(0, 0).mid(4);
        // every atom's length (the four bytes after its type) set to the most, one atom at a time
        QList<int> lengthAt;
        for (int at = 0; at + 8 <= body.size(); ++at)
            if ((quint8(body[at + 3]) == 0xF0) && ((quint8(body[at + 2]) >= 0x00 && quint8(body[at + 2]) <= 0x11) && (body[at] & 0x0F) <= 0xF)) lengthAt.append(at);
        QVERIFY(lengthAt.size() >= 6);
        for (int at : std::as_const(lengthAt)) {
            for (const quint32 length : {quint32(0x7FFFFFF0), quint32(0xFFFFFFFF), quint32(body.size())}) {
                QByteArray lie = body;
                for (int k = 0; k < 4; ++k) lie[at + 4 + k] = char((length >> (8 * k)) & 0xFF);
                Workbook wb;
                Sheet s;
                QVERIFY(read(bookOf(rec(0x00EC, lie) + drawnObject(8, 1) + picture(1, kWhere, {}, 2)), &wb, &s));
                const int anchors = int(s.importedDrawing.anchors.size());
                const bool saidUnread = wb.skippedFeatures().contains(QStringLiteral("pictures that could not be read; 1 in all"));
                QVERIFY2(anchors >= 1 && (anchors == 2) != saidUnread, qPrintable(QString::number(at) + QLatin1Char(' ') + texts(wb.skippedFeatures())));
            }
        }
        // a table that says it has 4,095 properties
        QByteArray many = body;
        for (int at = 0; at + 8 <= many.size(); ++at)
            if (quint8(many[at + 2]) == 0x0B && quint8(many[at + 3]) == 0xF0) {
                many[at] = char(0x03 | 0xF0);
                many[at + 1] = char(0xFF);
            }
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(rec(0x00EC, many) + drawnObject(8, 1) + picture(1, kWhere, {}, 2)), &wb, &s));
        QVERIFY(s.importedDrawing.anchors.size() >= 1);
    }

    // The containers inside containers of a shape are followed only so far, and so are the records of one drawing record: past it the shape's properties are not read, and the picture is told.
    void shapesNestedOrCrowdedPastTheLimitsAreTold()
    {
        for (const auto &[levels, junk, shown] : {std::tuple<int, int, bool>{3, 0, true}, {60, 0, false}, {0, 100, true}, {0, 5000, false}}) {
            Workbook wb;
            Sheet s;
            QVERIFY(read(bookOf(shapeWithProperties(levels, junk) + drawnObject(8, 1)), &wb, &s));
            QVERIFY2(int(s.importedDrawing.anchors.size()) == (shown ? 1 : 0), qPrintable(QString::number(levels) + QLatin1Char('/') + QString::number(junk)));
            QCOMPARE(wb.skippedFeatures().contains(QStringLiteral("pictures that could not be read; 1 in all")), !shown);
        }
    }

    // The drawing group and a shape may go on in the records that continue them, cut at any place: the picture is the same.
    void recordsContinuedAtAnyPlaceGiveTheSamePicture()
    {
        const QByteArray png = pngOf(10);
        const int groupSize = pictureStore({png}).size() - 4;
        for (int at = 1; at < groupSize; at += 5) {
            Workbook wb;
            Sheet s;
            QVERIFY2(read(bookOf(picture(1, kWhere), {png}, at), &wb, &s), qPrintable(QString::number(at)));
            QVERIFY2(s.importedDrawing.anchors.size() == 1 && s.importedDrawing.media[0].bytes == png, qPrintable(QString::number(at)));
        }
        const QByteArray body = shapeWithProperties(0, 0).mid(4);
        for (int at = 1; at < body.size(); at += 5) {
            Workbook wb;
            Sheet s;
            QVERIFY2(read(bookOf(rec(0x00EC, body.left(at)) + rec(0x003C, body.mid(at)) + drawnObject(8, 1)), &wb, &s), qPrintable(QString::number(at)));
            QVERIFY2(s.importedDrawing.anchors.size() == 1, qPrintable(QString::number(at)));
        }
    }
    // A picture is drawn from its frame (place and size), so the frame is what the cells it lies between make of it: a hidden column adds nothing, a wider one adds more, and a turned picture keeps its
    // frame and says how far it is turned.
    void theFrameOfAPictureIsWhatItsCellsMakeOfIt()
    {
        const QByteArray cols = colinfo(1, 1, 0, 0, 1) + colinfo(2, 2, 40 * 256);
        const QByteArray rows = rowRec(2, 0, 0x20 | 0x40) + rowRec(3, 600, 0x40);
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(cols + rows + pictureShape(1, {0, 100, 1, 50, 3, 512, 5, 128}, {{0x0004, 0x001E0000}}) + drawnObject(8, 1)), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(1));
        const NoteGrid grid(s);
        const auto x = [&](quint32 col, int part) { qint64 v = 0; for (quint32 c = 0; c < col; ++c) v += grid.columnPixels(c); return (v + NoteGrid::pixelsOf(part, grid.columnPixels(col), 1024)) * 9525; };
        const auto y = [&](quint32 row, int part) { qint64 v = 0; for (quint32 r = 0; r < row; ++r) v += grid.rowPixels(r); return (v + NoteGrid::pixelsOf(part, grid.rowPixels(row), 256)) * 9525; };
        const QString xml = QString::fromUtf8(s.importedDrawing.anchors[0]);
        const QString expected = QStringLiteral("rot=\"1800000\"><a:off x=\"%1\" y=\"%2\"/><a:ext cx=\"%3\" cy=\"%4\"/>").arg(x(0, 100)).arg(y(1, 50)).arg(x(3, 512) - x(0, 100)).arg(y(5, 128) - y(1, 50));
        QVERIFY2(xml.contains(expected), qPrintable(expected + QLatin1Char('\n') + xml));
        QVERIFY(x(3, 512) - x(0, 100) > 0 && y(5, 128) - y(1, 50) > 0);
    }

    // A drawing group longer than a record goes on in a record of its own kind as well as in the records that continue it: the picture after the cut is read.
    void aDrawingGroupContinuedInRecordsOfItsOwnKindIsRead()
    {
        const QByteArray file = pngOf(10) + QByteArray(9000, 'p');
        const QByteArray group = pictureStore({file}).mid(4);
        QVERIFY(group.size() > 8224 + 100);
        for (const int cut : {8224, 8224 + 1}) {
            Book b;
            b.after(rec(0x00EB, group.left(cut)) + rec(0x00EB, group.mid(cut)));
            b.sheet(QStringLiteral("S"), dimensions(40, 8) + picture(1, kWhere));
            Workbook wb;
            Sheet s;
            QVERIFY(read(b, &wb, &s));
            // (only a record as long as a record can be goes on in the next: a shorter one is whole, and what follows it is not part of it)
            QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(cut == 8224 ? 1 : 0));
            if (cut == 8224) QCOMPARE(s.importedDrawing.media[0].bytes, file);
        }
    }

    // The containers of a sheet's drawing records say they hold more than the record does (they count the shapes of the records after it): the shape in the record is still read, as the files of
    // real workbooks have them.
    void containersReachingPastTheirRecordAreStillRead()
    {
        const QByteArray body = shapeWithProperties(0, 0).mid(4);
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(rec(0x00EC, withContainersReachingPastTheRecord(body)) + drawnObject(8, 1) + rec(0x00EC, withContainersReachingPastTheRecord(body)) + drawnObject(8, 2)), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(2));
        QVERIFY2(wb.skippedFeatures().isEmpty(), qPrintable(texts(wb.skippedFeatures())));
    }

    // Some programs write the drawing record of the shapes after the first as a record that continues, after the object before: those pictures are read too, and a record that continues and is
    // not a drawing is not taken for one.
    void aDrawingWrittenAsAContinuingRecordAfterAnObjectIsRead()
    {
        const QByteArray body = shapeWithProperties(0, 0).mid(4);
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(rec(0x00EC, body) + drawnObject(8, 1) + rec(0x003C, body) + drawnObject(8, 2) + rec(0x003C, body) + drawnObject(8, 3)), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(3));
        QVERIFY2(wb.skippedFeatures().isEmpty(), qPrintable(texts(wb.skippedFeatures())));
        // (words of a text box and the like continue too: not a drawing, nothing is read from them)
        Workbook other;
        Sheet t;
        QVERIFY(read(bookOf(rec(0x00EC, body) + drawnObject(8, 1) + rec(0x003C, QByteArray(40, 'z')) + rec(0x003C, QByteArray())), &other, &t));
        QCOMPARE(t.importedDrawing.anchors.size(), qsizetype(1));
    }


    // ---- the embedded objects that pictures show

    // An object record names where its picture's data is: a storage's number and a class for an embedded object, a kind that is only told for a link or a control, none for a plain picture. A record cut short
    // at any place says an object only when it has all of what it needs, and no length is followed past the record.
    void anObjectRecordNamesItsStorageAndEveryCutOfItIsHandled()
    {
        const QByteArray whole = oleObject(1, 0x1234ABCD, QStringLiteral("Package")).mid(4);
        quint32 key = 0;
        QString cls;
        QCOMPARE(int(xlsObjectOle(whole, 0, whole.size(), &key, &cls)), int(XlsOleKind::Embedded));
        QCOMPARE(key, 0x1234ABCDu);
        QCOMPARE(cls, QStringLiteral("Package"));
        // (the number is the last four bytes but for the end of the record's two zero words)
        const int keyEnds = int(whole.size()) - 4;
        for (int cut = 0; cut <= whole.size(); ++cut) {
            const QByteArray part = whole.left(cut);
            const XlsOleKind kind = xlsObjectOle(part, 0, part.size(), &key, &cls);
            if (cut >= keyEnds) QCOMPARE(int(kind), int(XlsOleKind::Embedded));
            else QVERIFY2(kind == XlsOleKind::None, qPrintable(QStringLiteral("cut at %1").arg(cut)));
        }
        // (a length that says more than there is, or a place that is not in the bytes)
        QCOMPARE(int(xlsObjectOle(whole, 0, whole.size() + 1, &key, &cls)), int(XlsOleKind::None));
        QCOMPARE(int(xlsObjectOle(whole, whole.size() + 5, 4, &key, &cls)), int(XlsOleKind::None));
        QCOMPARE(int(xlsObjectOle(whole, -1, 4, &key, &cls)), int(XlsOleKind::None));
        // (the kinds the flags give)
        struct Case {
            int flags;
            XlsOleKind kind;
        };
        for (const Case &c : {Case{0x01, XlsOleKind::Embedded}, Case{0x02, XlsOleKind::Other}, Case{0x10, XlsOleKind::Other}, Case{0x20, XlsOleKind::Other}, Case{0x80, XlsOleKind::None}}) {
            const QByteArray record = oleObject(1, 7, QStringLiteral("Package"), c.flags).mid(4);
            QVERIFY2(xlsObjectOle(record, 0, record.size(), &key, &cls) == c.kind, qPrintable(QStringLiteral("flags %1").arg(c.flags)));
        }
        const QByteArray plain = drawnObject(8, 1).mid(4);
        QCOMPARE(int(xlsObjectOle(plain, 0, plain.size(), &key, &cls)), int(XlsOleKind::None));
        // (the class's characters with no flag byte before them, as real files write them)
        const QByteArray plainClass = oleObject(1, 9, QStringLiteral("Document"), 1, -1, false).mid(4);
        QCOMPARE(int(xlsObjectOle(plainClass, 0, plainClass.size(), &key, &cls)), int(XlsOleKind::Embedded));
        QCOMPARE(cls, QStringLiteral("Document"));
        // (a record with no class is still an embedded object)
        const QByteArray noClass = oleObject(1, 9, QString()).mid(4);
        QCOMPARE(int(xlsObjectOle(noClass, 0, noClass.size(), &key, &cls)), int(XlsOleKind::Embedded));
        QVERIFY(cls.isEmpty());
    }

    // A picture that shows an embedded object whose storage is in the file is made an object of the drawing, once: its bytes (a file of its own that holds the storage), the picture it shows as a PNG, and the
    // frame; the open does not say it is left out.
    void aPictureThatShowsAnEmbeddedObjectIsMadeAnObject()
    {
        Workbook wb;
        QString why;
        QVERIFY2(wb.openBinary(bookWithObjects({0xA1}, {0xA1}), &why), qPrintable(why));
        QVERIFY2(!wb.hasOldObjects(), "the object is told as left out");
        QVERIFY2(!wb.skippedFeatures().contains(QStringLiteral("embedded objects")), qPrintable(texts(wb.skippedFeatures())));
        Sheet s;
        QVERIFY(wb.readSheet(0, &s));
        const ImportedDrawing &d = s.importedDrawing;
        QCOMPARE(d.objects.size(), qsizetype(1));
        QCOMPARE(d.frames.size(), qsizetype(1));
        QCOMPARE(d.objects[0].progId, QStringLiteral("Package"));
        jp::cfb::File inside;
        QVERIFY(jp::cfb::read(d.objects[0].bytes, &inside));
        QCOMPARE(inside.stream(QStringLiteral("Contents")), objectData(0xA1));
        QVERIFY(d.frames[0].media >= 0 && d.frames[0].media < d.media.size());
        QVERIFY(d.media[d.frames[0].media].bytes.startsWith("\x89PNG"));
        QCOMPARE(d.anchors.size(), qsizetype(1));
        QVERIFY(d.anchors[0].contains(odsdraw::kObjectUri));
        // (the frame is the picture's cells)
        QCOMPARE(d.frames[0].fromCol, 1u);
        QCOMPARE(d.frames[0].fromRow, 2u);
        QCOMPARE(d.frames[0].toCol, 4u);
        QCOMPARE(d.frames[0].toRow, 3u);
    }

    // What cannot be made an object is counted, and its picture is a picture as before: a record cut short at any place, a storage past the object core's size, a storage the record does not name, a number a
    // storage does not have. Nothing is made of it and nothing is lost in silence.
    // GUARD: behavior that already worked; it passes with the code that carries objects off, and the tests of the review round are the ones that break with it.
    void anObjectThatCannotBeMadeIsToldAndItsPictureStays()
    {
        struct Reset {
            ~Reset() { jp::office::ole::resetLimits(); }
        } reset;
        const QByteArray whole = oleObject(1, 0xA1, QStringLiteral("Package"));
        for (const int cut : {0, 3, 6, 12, 20, 30, 40, int(whole.size()) - 9, int(whole.size()) - 12}) {
            Workbook wb;
            QString why;
            const QByteArray file = bookWithObjects({0xA1}, {0xA1}, {oleObject(1, 0xA1, QStringLiteral("Package"), 1, cut)});
            QVERIFY(!file.isEmpty());
            if (!wb.openBinary(file, &why)) continue;   // (a record cut so short that the workbook is not one: refused, not read wrong)
            Sheet s;
            QVERIFY(wb.readSheet(0, &s));
            QVERIFY2(s.importedDrawing.objects.isEmpty(), qPrintable(QStringLiteral("cut at %1").arg(cut)));
            QVERIFY2(wb.hasOldObjects(), qPrintable(QStringLiteral("cut at %1").arg(cut)));
        }
        {
            // (a storage past the bound)
            jp::office::ole::Limits small = jp::office::ole::limits();
            small.objectBytes = 400;
            jp::office::ole::setLimits(small);
            Workbook wb;
            QString why;
            QVERIFY2(wb.openBinary(bookWithObjects({0xA1}, {0xA1}), &why), qPrintable(why));
            Sheet s;
            QVERIFY(wb.readSheet(0, &s));
            QVERIFY(s.importedDrawing.objects.isEmpty());
            QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(1));   // (the picture stays)
            QVERIFY(wb.hasOldObjects());
            jp::office::ole::resetLimits();
        }
        // (a storage the picture's record does not name, and a record that names a number no storage has with the storage beside it)
        for (const QPair<QList<quint32>, QList<quint32>> &c : {QPair<QList<quint32>, QList<quint32>>{{0xA1}, {0xB2}}, QPair<QList<quint32>, QList<quint32>>{{0xA1}, {0xA1, 0xB2}}}) {
            Workbook wb;
            QString why;
            QVERIFY2(wb.openBinary(bookWithObjects(c.first, c.second), &why), qPrintable(why));
            Sheet s;
            QVERIFY(wb.readSheet(0, &s));
            QVERIFY(wb.hasOldObjects());   // (a storage no picture shows)
        }
    }

    // The objects of a workbook are bounded: no more than the object core holds, one object for a storage however many pictures name it, and what is past the bound is counted as left out.
    void theObjectsAreBoundedAndAStorageIsOneObject()
    {
        struct Reset {
            ~Reset() { jp::office::ole::resetLimits(); }
        } reset;
        {
            jp::office::ole::Limits two = jp::office::ole::limits();
            two.objects = 2;
            jp::office::ole::setLimits(two);
            Workbook wb;
            QString why;
            QVERIFY2(wb.openBinary(bookWithObjects({1, 2, 3, 4, 5}, {1, 2, 3, 4, 5}), &why), qPrintable(why));
            Sheet s;
            QVERIFY(wb.readSheet(0, &s));
            QCOMPARE(s.importedDrawing.objects.size(), qsizetype(2));
            QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(5));   // (the other three are still pictures)
            QVERIFY(wb.hasOldObjects());
            jp::office::ole::resetLimits();
        }
        {
            Workbook wb;
            QString why;
            QVERIFY2(wb.openBinary(bookWithObjects({7, 7, 7}, {7}), &why), qPrintable(why));
            Sheet s;
            QVERIFY(wb.readSheet(0, &s));
            QCOMPARE(s.importedDrawing.objects.size(), qsizetype(1));
            QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(3));
            QVERIFY2(!wb.hasOldObjects(), "the one storage is carried");
        }
    }
};

JP_TEST_CLASS(SheetXlsPictureTests)
#include "tst_sheet_xlspictures.moc"
