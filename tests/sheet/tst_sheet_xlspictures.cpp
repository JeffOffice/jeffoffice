// Tests of the pictures the reader of the old binary workbook format finds on a sheet: the shape's place, size, cut, name, and order, the pictures of the drawing group's store (read once each, from
// records that may continue), and what is told of the drawn objects that are not read. Every workbook is built here from records, and every limit has a hostile one.
#include "xlshelpers.h"

#include "office/odraw.h"
#include "sheet/drawing.h"
#include "sheet/notes.h"
#include "sheet/xlsdrawing.h"

#include <QBuffer>
#include <QImage>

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

QString texts(const QStringList &list) { return list.join(QStringLiteral("|")); }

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
            QCOMPARE(int(why), int(XlsPictureStore::Why::Unreadable));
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
        QVERIFY2(told.contains(QStringLiteral("text boxes; 2 in all")), qPrintable(texts(told)));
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
};

JP_TEST_CLASS(SheetXlsPictureTests)
#include "tst_sheet_xlspictures.moc"
