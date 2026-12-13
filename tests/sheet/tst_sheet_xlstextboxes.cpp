// Tests of the text boxes the reader of the old binary workbook format finds on a sheet: the box's place, its words with the fonts of their runs, its fill, outline, insets, alignment, and
// direction (read by the drawing reader the other old formats share), and what is told of the boxes that are not read or are read in part. Every workbook is built here from records, and every
// limit has a hostile one.
#include "xlshelpers.h"

#include "sheet/drawing.h"
#include "sheet/notes.h"
#include "sheet/xlsdrawing.h"

#include <QBuffer>
#include <QImage>
#include <QRegularExpression>

using namespace jp::office::sheet;

namespace {

QByteArray atomOf(int version, int instance, int type, const QByteArray &data) { return W().u16(version | (instance << 4)).u16(type).u32(quint32(data.size())).raw(data); }

// A sheet of one number with the given records after it.
Book bookOf(const QByteArray &sheetRecords, const QByteArray &globals = QByteArray())
{
    Book b;
    b.globals(globals);
    b.sheet(QStringLiteral("S"), dimensions(40, 8) + sheetRecords);
    return b;
}

const QList<int> kWhere = {1, 512, 2, 128, 4, 0, 6, 64};

QString texts(const QStringList &list) { return list.join(QStringLiteral("|")); }

// The records of a drawing cut into records of 8,224 bytes at most, the first its own kind and the rest continuing it.
QByteArray chunked(const QByteArray &drawing)
{
    QByteArray out;
    for (qsizetype at = 0; at < drawing.size(); at += 8224) out += rec(at == 0 ? 0x00EC : 0x003C, drawing.mid(at, 8224));
    return out;
}

// A text box whose shape holds a name of `nameChars` characters, so that its shape is as large as that asks.
QByteArray boxWithAShapeOf(int nameChars)
{
    QByteArray name;
    for (int i = 0; i < nameChars; ++i) name += W().u16('n');
    name += W().u16(0);
    const QByteArray table = W().u16(0x0380 | 0x8000).u32(quint32(name.size()));
    const QByteArray shape = atomOf(2, 202, 0xF00A, W().u32(0x401).u32(0x0A00)) + atomOf(3, 1, 0xF00B, table + name) + atomOf(0, 0, 0xF010, W().u16(0).u16(1).u16(0).u16(2).u16(0).u16(3).u16(0).u16(4).u16(0));
    const QByteArray drawing = atomOf(0xF, 0, 0xF004, shape);
    return chunked(drawing) + drawnObject(6, 1) + textBoxWords(QStringLiteral("x"));
}

// A freeform shape (kind 0) of `points` vertices that a sheet's object of `objectType` follows, at the cells kWhere: its shape's container is whole (a shape with no words has no end marker).
QByteArray freeformShapeOf(int points, int objectType = 30, int id = 1)
{
    QByteArray data = W().u16(points).u16(points).u16(4);
    for (int i = 0; i < points; ++i) data += W().u16((i * 7919) % 21600).u16((i * 104729) % 21600);
    const QByteArray table = W().u16(0x0145 | 0x8000).u32(quint32(data.size()));
    const QByteArray anchor = W().u16(0).u16(1).u16(0).u16(2).u16(0).u16(4).u16(0).u16(6).u16(0);
    const QByteArray shape = atomOf(2, 0, 0xF00A, W().u32(0x400 + quint32(id)).u32(0x0A00)) + atomOf(3, 1, 0xF00B, table + data) + atomOf(0, 0, 0xF010, anchor) + atomOf(0, 0, 0xF011, QByteArray());
    return chunked(atomOf(0xF, 0, 0xF004, shape)) + drawnObject(objectType, id);
}

} // namespace

class SheetXlsTextBoxTests : public QObject {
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
    static QString xmlOf(const Sheet &s, int i = 0) { return QString::fromUtf8(s.importedDrawing.anchors.value(i)); }
    static int count(const QString &text, const QString &what) { return int(text.count(what)); }

private Q_SLOTS:
    // A text box of a sheet is read into the drawing the XML form keeps, as a text box of it: its place between two cells, and its words; and the sheet is no longer said to have objects that are left out.
    void aTextBoxIsReadWithItsPlaceAndItsWords()
    {
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(textBox(kWhere, QStringLiteral("Hello there"))), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(1));
        QVERIFY(wb.hasImportedPictures(0));
        const QString xml = xmlOf(s);
        QVERIFY2(xml.contains(QStringLiteral("<xdr:sp")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("txBox=\"1\"")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("Hello there")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("<xdr:from><xdr:col>1</xdr:col>")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("<xdr:to><xdr:col>4</xdr:col>")), qPrintable(xml));
        QVERIFY2(wb.skippedFeatures().isEmpty(), qPrintable(texts(wb.skippedFeatures())));
        // (and the shared reader of a drawing part finds a shape with the words in it)
        QVERIFY(xmlOf(s).contains(QStringLiteral("<a:t>Hello there</a:t>")));
    }

    // The characters of a box in the wide form, a line that ends, and a box with no words at all.
    void wideCharactersLinesAndNoWords()
    {
        Workbook wb;
        Sheet s;
        const QString words = QStringLiteral("one\ntwo é中\r\nthree");
        QVERIFY(read(bookOf(textBox(kWhere, words) + textBox({1, 0, 8, 0, 3, 0, 10, 0}, QString(), {}, {}, 0x0212, 0, 2)), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(2));
        const QString xml = xmlOf(s);
        QCOMPARE(count(xml, QStringLiteral("<a:p>")) + count(xml, QStringLiteral("<a:p ")), 3);
        QVERIFY2(xml.contains(QStringLiteral("two é中")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("three")), qPrintable(xml));
        QVERIFY2(xmlOf(s, 1).contains(QStringLiteral("<xdr:sp")), qPrintable(xmlOf(s, 1)));
        QVERIFY2(wb.skippedFeatures().isEmpty(), qPrintable(texts(wb.skippedFeatures())));
    }

    // The words keep the fonts of their runs: the face, the size, bold, italic, underline, and the color; the characters before the first run, and those of a run whose font the file lacks, are in the first font.
    void wordsKeepTheFontsOfTheirRuns()
    {
        const QByteArray fonts = font(QStringLiteral("Courier"), 14, 700, true, false, 1, 10) + font(QStringLiteral("Serif"), 8, 400, false, true, 0, 12);
        // (the file's fonts 0 to 3 and 5 are the defaults; the first added is 6)
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(textBox(kWhere, QStringLiteral("AABBCCDD"), {{2, 6}, {4, 7}, {6, 400}}), fonts), &wb, &s));
        const QString xml = xmlOf(s);
        QCOMPARE(count(xml, QStringLiteral("<a:r>")), 4);
        QVERIFY2(xml.contains(QStringLiteral("typeface=\"Courier\"")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("sz=\"1400\"")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("b=\"1\"")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("i=\"1\"")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("u=\"sng\"")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("FF0000")), qPrintable(xml));   // (the palette's third color)
        QVERIFY2(xml.contains(QStringLiteral("typeface=\"Serif\"")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("strike=\"sngStrike\"")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("sz=\"800\"")), qPrintable(xml));
        QVERIFY(xml.indexOf(QStringLiteral("AA")) < xml.indexOf(QStringLiteral("BB")));
        QVERIFY(xml.indexOf(QStringLiteral("BB")) < xml.indexOf(QStringLiteral("CC")));
    }

    // The fill, the outline, the insets, the alignment across and up and down, and the direction of the words are the box's.
    void fillOutlineInsetsAlignmentAndDirection()
    {
        const QList<QPair<int, quint32>> props = {{0x0181, 0x0000FF}, {0x01BF, 0x00100010}, {0x01C0, 0xFF0000}, {0x01CB, 25400}, {0x01FF, 0x00080008}, {0x0081, 127000}, {0x0082, 63500}, {0x0083, 190500}, {0x0084, 254000}, {0x00BF, 0x00080000}};
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(textBox(kWhere, QStringLiteral("Words"), {}, props, 0x24, 2)), &wb, &s));
        const QString xml = xmlOf(s);
        QVERIFY2(xml.contains(QStringLiteral("<a:solidFill><a:srgbClr val=\"FF0000\"/></a:solidFill>")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("<a:ln w=\"25400\"")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("0000FF")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("lIns=\"127000\"")) && xml.contains(QStringLiteral("tIns=\"63500\"")) && xml.contains(QStringLiteral("rIns=\"190500\"")) && xml.contains(QStringLiteral("bIns=\"254000\"")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("anchor=\"ctr\"")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("<a:pPr marL=\"0\" indent=\"0\" algn=\"ctr\"/>")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("vert=\"vert270\"")), qPrintable(xml));
        // (and a box that is not filled and has no outline says so)
        Sheet plain;
        Workbook wb2;
        QVERIFY(read(bookOf(textBox(kWhere, QStringLiteral("Words"), {}, {{0x01BF, 0x00100000}, {0x01FF, 0x00080000}}, 0x0212, 3)), &wb2, &plain));
        QVERIFY2(xmlOf(plain).contains(QStringLiteral("<a:noFill/>")), qPrintable(xmlOf(plain)));
        QVERIFY2(xmlOf(plain).contains(QStringLiteral("vert=\"vert\"")), qPrintable(xmlOf(plain)));
        QVERIFY2(xmlOf(plain).contains(QStringLiteral("<a:pPr marL=\"0\" indent=\"0\" algn=\"l\"/>")), qPrintable(xmlOf(plain)));
        QVERIFY2(xmlOf(plain).contains(QStringLiteral("anchor=\"t\"")), qPrintable(xmlOf(plain)));
    }

    // A box turned and flipped keeps the turn; a box with a name keeps its name.
    void aTurnAndANameAreKept()
    {
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(textBoxShape(kWhere, {{0x0004, 30u << 16}}, 202, 1, QStringLiteral("Title box")) + drawnObject(6, 1) + textBoxWords(QStringLiteral("t"))), &wb, &s));
        const QString xml = xmlOf(s);
        QVERIFY2(xml.contains(QStringLiteral("rot=\"1800000\"")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("name=\"Title box\"")), qPrintable(xml));
    }

    // Pictures and text boxes are drawn in the order the file has them.
    void boxesAndPicturesKeepTheirOrder()
    {
        Book b;
        QByteArray png;
        {
            QImage image(4, 4, QImage::Format_RGB32);
            image.fill(Qt::blue);
            QBuffer buffer(&png);
            buffer.open(QIODevice::WriteOnly);
            image.save(&buffer, "PNG");
        }
        b.after(pictureStore({png}, 6, 0));
        const QByteArray records = pictureShape(1, kWhere) + drawnObject(8, 1) + textBox(kWhere, QStringLiteral("middle"), {}, {}, 0x0212, 0, 2) + pictureShape(1, kWhere) + drawnObject(8, 3);
        b.sheet(QStringLiteral("S"), dimensions(40, 8) + records);
        Workbook wb;
        Sheet s;
        QVERIFY(read(b, &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(3));
        QVERIFY2(xmlOf(s, 0).contains(QStringLiteral("<xdr:pic>")), qPrintable(xmlOf(s, 0)));
        QVERIFY2(xmlOf(s, 1).contains(QStringLiteral("middle")), qPrintable(xmlOf(s, 1)));
        QVERIFY2(xmlOf(s, 2).contains(QStringLiteral("<xdr:pic>")), qPrintable(xmlOf(s, 2)));
    }

    // A box in a hidden column and a resized row sits where the sheet's own sizes put it: its frame is what its cells make.
    void theFrameOfABoxIsWhatItsCellsMakeOfIt()
    {
        const QByteArray cols = colinfo(2, 2, 40 * 256);
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(cols + textBox({1, 0, 1, 0, 3, 0, 4, 0}, QStringLiteral("x"))), &wb, &s));
        const NoteGrid grid(s);
        qint64 width = 0, height = 0;
        for (int c = 1; c < 3; ++c) width += grid.columnPixels(c);
        for (int r = 1; r < 4; ++r) height += grid.rowPixels(r);
        const QString xml = xmlOf(s);
        QVERIFY2(xml.contains(QStringLiteral("<a:ext cx=\"") + QString::number(width * 9525) + QStringLiteral("\" cy=\"") + QString::number(height * 9525) + QStringLiteral("\"/>")), qPrintable(xml));
    }

    // What is not read of a box is told once for the box, in the words of the open: a stacked turn, a picture fill, a justified vertical alignment, and words cut short.
    void whatOfABoxIsNotReadIsToldWithItsCount()
    {
        Workbook wb;
        Sheet s;
        const QByteArray cutWords = textBoxShape(kWhere) + drawnObject(6, 4) + rec(0x00EC, atomOf(0, 0, 0xF00D, QByteArray())) + rec(0x01B6, W().u16(0x0212).u16(0).u16(0).u32(0).u16(500).u16(0).u32(0)) + rec(0x003C, W().u8(0).raw("short"));
        const QByteArray records = textBox(kWhere, QStringLiteral("a"), {}, {}, 0x0212, 1, 1) + textBox(kWhere, QStringLiteral("b"), {}, {{0x0180, 3}, {0x01BF, 0x00100010}}, 0x0212, 0, 2)
                                   + textBox(kWhere, QStringLiteral("c"), {}, {}, 0x0242, 0, 3) + cutWords + textBox(kWhere, QStringLiteral("fine"), {}, {}, 0x0212, 0, 5);
        QVERIFY(read(bookOf(records), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(5));
        QCOMPARE(wb.skippedFeatures().size(), 1);
        QCOMPARE(wb.skippedFeatures()[0], QStringLiteral("text boxes with settings that are not read; 4 in all"));
    }

    // A box whose text record is cut short, or has no shape with a place, cannot be read and is counted; the others are read.
    void aBoxThatCannotBeReadIsToldAndTheOthersAreRead()
    {
        Workbook wb;
        Sheet s;
        // (a text record of nine bytes; a drawing record with no shape at all before the object)
        const QByteArray noWords = textBoxShape(kWhere) + drawnObject(6, 1) + rec(0x01B6, QByteArray(9, '\0'));
        const QByteArray noShape = drawnObject(6, 2) + textBoxWords(QStringLiteral("lost"));
        QVERIFY(read(bookOf(noWords + noShape + textBox(kWhere, QStringLiteral("kept"), {}, {}, 0x0212, 0, 3)), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(1));
        QVERIFY2(xmlOf(s).contains(QStringLiteral("kept")), qPrintable(xmlOf(s)));
        QCOMPARE(wb.skippedFeatures().size(), 1);
        QCOMPARE(wb.skippedFeatures()[0], QStringLiteral("text boxes that could not be read; 2 in all"));
    }

    // A shape the drawing reader makes no text box of (a line) is counted as not read, not drawn as a box.
    void aShapeThatIsNoBoxIsToldNotDrawn()
    {
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(textBoxShape(kWhere, {}, 20) + drawnObject(6, 1) + textBoxWords(QStringLiteral("x"))), &wb, &s));
        QVERIFY(s.importedDrawing.isEmpty());
        QCOMPARE(wb.skippedFeatures().size(), 1);
        QCOMPARE(wb.skippedFeatures()[0], QStringLiteral("text boxes that could not be read; 1 in all"));
    }

    // The containers of a record nested past the limit hold no shape that is found: the box is told as not read.
    void shapesNestedTooDeepAreTold()
    {
        const QByteArray props = atomOf(3, 0, 0xF00B, QByteArray());
        const QByteArray one = atomOf(2, 202, 0xF00A, W().u32(0x401).u32(0x0A00)) + props + atomOf(0, 0, 0xF010, W().u16(0).u16(1).u16(0).u16(2).u16(0).u16(3).u16(0).u16(4).u16(0));
        QByteArray shallow = atomOf(0xF, 0, 0xF004, one), deep = shallow;
        for (int i = 0; i < 8; ++i) shallow = atomOf(0xF, 0, 0xF003, shallow);
        for (int i = 0; i < 40; ++i) deep = atomOf(0xF, 0, 0xF003, deep);
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(rec(0x00EC, shallow) + drawnObject(6, 1) + textBoxWords(QStringLiteral("near")) + rec(0x00EC, deep) + drawnObject(6, 2) + textBoxWords(QStringLiteral("deep"))), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(1));
        QVERIFY2(xmlOf(s).contains(QStringLiteral("near")), qPrintable(xmlOf(s)));
        QCOMPARE(wb.skippedFeatures().size(), 1);
        QCOMPARE(wb.skippedFeatures()[0], QStringLiteral("text boxes that could not be read; 1 in all"));
    }

    // A sheet's file may write the drawing of the next shape as one more record that continues, after the words of a box (its text record and the records that continue that): the box before it and the one it
    // holds are both read, and the words and the runs stay the box's own.
    void aShapeWrittenAsAContinuingRecordAfterTheWordsIsRead()
    {
        const auto asContinue = [](const QByteArray &drawingRecord) { return rec(0x003C, drawingRecord.mid(4)); };
        const QByteArray first = textBoxShape(kWhere, {}, 202, 1) + drawnObject(6, 1) + textBoxWords(QStringLiteral("first one"), {{0, 0}, {3, 0}});
        const QByteArray second = asContinue(textBoxShape({2, 0, 3, 0, 5, 0, 7, 0}, {}, 202, 2)) + drawnObject(6, 2) + textBoxWords(QStringLiteral("second one"), {{0, 0}});
        const QByteArray third = asContinue(textBoxShape({3, 0, 4, 0, 6, 0, 8, 0}, {}, 202, 3)) + drawnObject(6, 3) + textBoxWords(QStringLiteral("third"));
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(first + second + third), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(3));
        QVERIFY2(xmlOf(s, 0).contains(QStringLiteral("first one")), qPrintable(xmlOf(s, 0)));
        QVERIFY2(xmlOf(s, 1).contains(QStringLiteral("second one")) && xmlOf(s, 1).contains(QStringLiteral("<xdr:from><xdr:col>2</xdr:col>")), qPrintable(xmlOf(s, 1)));
        QVERIFY2(xmlOf(s, 2).contains(QStringLiteral("third")), qPrintable(xmlOf(s, 2)));
        QVERIFY2(wb.skippedFeatures().isEmpty(), qPrintable(texts(wb.skippedFeatures())));
    }

    // A text box inside a group has only a place in the group's own coordinates: it is not placed on the sheet, and is counted as not read.
    void aBoxInAGroupWithOnlyAChildAnchorIsToldNotDrawn()
    {
        const QByteArray props = atomOf(3, 0, 0xF00B, QByteArray());
        // (a shape with the group's child anchor, 0xF00F, and no client anchor)
        const QByteArray one = atomOf(2, 202, 0xF00A, W().u32(0x401).u32(0x0A00)) + props + atomOf(0, 0, 0xF00F, W().u32(0).u32(0).u32(100).u32(50)) + atomOf(0, 0, 0xF011, QByteArray());
        const QByteArray record = rec(0x00EC, atomOf(0xF, 0, 0xF004, one));
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(record + drawnObject(6, 1) + textBoxWords(QStringLiteral("inside"))), &wb, &s));
        QVERIFY(s.importedDrawing.isEmpty());
        QCOMPARE(wb.skippedFeatures().size(), 1);
        QCOMPARE(wb.skippedFeatures()[0], QStringLiteral("text boxes inside groups of objects (not shown); 1 in all"));
    }

    // An object that is a text box by its kind and has no text record after it is no box the file wrote with words or without: it is left out and told as not read; a box that really is empty (a text record
    // that says no characters) is kept.
    void anObjectWithNoTextRecordIsNotAnEmptyBox()
    {
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(textBoxShape(kWhere, {}, 202, 1) + drawnObject(6, 1) + textBox(kWhere, QString(), {}, {}, 0x0212, 0, 2)), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(1));
        QCOMPARE(wb.skippedFeatures().size(), 1);
        QCOMPARE(wb.skippedFeatures()[0], QStringLiteral("text boxes that could not be read; 1 in all"));
    }

    // A text box of the older form of the file (the object record that has no shape records) is told by name, with the generic words that were always said.
    void aTextBoxOfTheOlderFormIsToldByName()
    {
        // (the older object record: a count of objects, then the kind of the first and its number)
        const QByteArray object = rec(0x005D, W().u32(1).u16(6).u16(1).u16(0x6011).raw(QByteArray(20, '\0')));
        Book b(5);
        b.sheet(QStringLiteral("S"), dimensions(4, 4, 5) + object + object);
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("text boxes in the older form of this file (not shown); 2 in all")), qPrintable(texts(wb.skippedFeatures())));
        QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("pictures and other drawing objects")), qPrintable(texts(wb.skippedFeatures())));
    }

    // A box that is hidden in the file is kept, hidden (not left out): the object is there for the person to show again.
    void aHiddenBoxIsKeptHidden()
    {
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(textBox(kWhere, QStringLiteral("not shown"), {}, {{0x03BF, 0x00020002}}) + textBox(kWhere, QStringLiteral("shown"), {}, {{0x03BF, 0x00020000}}, 0x0212, 0, 2)), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(2));
        QVERIFY2(xmlOf(s, 0).contains(QStringLiteral("hidden=\"1\"")) && xmlOf(s, 0).contains(QStringLiteral("not shown")), qPrintable(xmlOf(s, 0)));
        QVERIFY2(!xmlOf(s, 1).contains(QStringLiteral("hidden=")), qPrintable(xmlOf(s, 1)));
        QVERIFY2(wb.skippedFeatures().isEmpty(), qPrintable(texts(wb.skippedFeatures())));
    }

    // The words of a box of more characters than a note may hold are read whole (the format's own count is 65,535).
    void aBoxOfManyCharactersIsReadWhole()
    {
        QString words;
        for (int i = 0; i < 40000; ++i) words += QLatin1Char(char('a' + i % 26));
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(textBox(kWhere, words)), &wb, &s));
        QString joined;
        static const QRegularExpression piece(QStringLiteral("<a:t>([a-z]*)</a:t>"));
        for (const QRegularExpressionMatch &m : piece.globalMatch(xmlOf(s))) joined += m.captured(1);
        QCOMPARE(joined.size(), words.size());
        QVERIFY(joined == words);
        QVERIFY2(wb.skippedFeatures().isEmpty(), qPrintable(texts(wb.skippedFeatures())));
    }

    // The pictures and text boxes of a sheet together are at most what one drawing holds: the boxes that come after the pictures fill what is left.
    void picturesAndBoxesTogetherAreBoundedPerSheet()
    {
        QByteArray png;
        {
            QImage image(4, 4, QImage::Format_RGB32);
            image.fill(Qt::blue);
            QBuffer buffer(&png);
            buffer.open(QIODevice::WriteOnly);
            image.save(&buffer, "PNG");
        }
        Book b;
        b.after(pictureStore({png}, 6, 0));
        const int pictures = kMaxXlsTextBoxesPerSheet / 2;
        QByteArray records;
        for (int i = 0; i < pictures; ++i) records += pictureShape(1, {i % 200, 0, 1, 0, i % 200, 0, 1, 0}) + drawnObject(8, 1 + i % 60000);
        for (int i = 0; i < pictures + 3; ++i) records += textBox({i % 200, 0, 1, 0, i % 200, 0, 1, 0}, QString(), {}, {}, 0x0212, 0, 1 + i % 60000);
        b.sheet(QStringLiteral("S"), dimensions(4, 4) + records);
        Workbook wb;
        Sheet s;
        QVERIFY(read(b, &wb, &s));
        QCOMPARE(int(s.importedDrawing.anchors.size()), kMaxXlsTextBoxesPerSheet);
        QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("text boxes past the limits on their number and size; 3 in all")), qPrintable(texts(wb.skippedFeatures())));
    }

    // A property the box leaves out is the drawing group's own default (its fill color, say); a color that names a place of the workbook's palette is that place's, and the two system colors (text and background) are black and white.
    void aBoxTakesTheDrawingGroupsDefaultsAndThePalettesColors()
    {
        const QByteArray defaults = atomOf(3, 1, 0xF00B, W().u16(0x0181).u32(0x08000009));
        Book b;
        b.globals(palette({0x112233, 0x445566}));
        b.after(rec(0x00EB, atomOf(0xF, 0, 0xF000, defaults)));
        // (the first box says it is filled and nothing of the color; the second names the palette's first place for its outline, and the system's background for its fill)
        b.sheet(QStringLiteral("S"), dimensions(40, 8) + textBox(kWhere, QStringLiteral("a"), {}, {{0x01BF, 0x00100010}}) + textBox(kWhere, QStringLiteral("b"), {}, {{0x01C0, 0x08000008}, {0x01FF, 0x00080008}, {0x0181, 0x08000041}, {0x01BF, 0x00100010}}, 0x0212, 0, 2)
                  + textBox(kWhere, QStringLiteral("c"), {}, {{0x01C0, 0x08000040}, {0x01FF, 0x00080008}}, 0x0212, 0, 3));
        Workbook wb;
        Sheet s;
        QVERIFY(read(b, &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(3));
        // (the default fill is the palette's own color 9, the second of the file's palette: 0x445566)
        QVERIFY2(xmlOf(s, 0).contains(QStringLiteral("<a:solidFill><a:srgbClr val=\"445566\"/></a:solidFill>")), qPrintable(xmlOf(s, 0)));
        QVERIFY2(xmlOf(s, 1).contains(QStringLiteral("val=\"112233\"")), qPrintable(xmlOf(s, 1)));
        QVERIFY2(xmlOf(s, 1).contains(QStringLiteral("<a:solidFill><a:srgbClr val=\"FFFFFF\"/></a:solidFill>")), qPrintable(xmlOf(s, 1)));
        QVERIFY2(xmlOf(s, 2).contains(QStringLiteral("<a:ln")) && xmlOf(s, 2).contains(QStringLiteral("val=\"000000\"")), qPrintable(xmlOf(s, 2)));
    }

    // The most text boxes a sheet may have (with its pictures): the rest are not kept, and the person is told how many.
    void aSheetKeepsAtMostSomeTextBoxes()
    {
        QByteArray records;
        for (int i = 0; i < kMaxXlsTextBoxesPerSheet + 3; ++i) records += textBox({i % 200, 0, i % 60000, 0, i % 200, 0, i % 60000, 0}, QString(), {}, {}, 0x0212, 0, i % 60000);
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(records), &wb, &s));
        QCOMPARE(int(s.importedDrawing.anchors.size()), kMaxXlsTextBoxesPerSheet);
        QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("text boxes past the limits on their number and size; 3 in all")), qPrintable(texts(wb.skippedFeatures())));
    }

    // All the text boxes of a workbook together are bounded too.
    void aWorkbookKeepsAtMostSomeTextBoxes()
    {
        QByteArray full;
        for (int i = 0; i < kMaxXlsTextBoxesPerSheet; ++i) full += textBox({i % 200, 0, 1, 0, i % 200, 0, 1, 0}, QString(), {}, {}, 0x0212, 0, 1 + i % 60000);
        Book b;
        const int sheets = kMaxXlsTextBoxesPerBook / kMaxXlsTextBoxesPerSheet;
        for (int i = 0; i < sheets; ++i) b.sheet(QStringLiteral("S%1").arg(i + 1), dimensions(4, 4) + full);
        b.sheet(QStringLiteral("Last"), dimensions(4, 4) + textBox(kWhere, QStringLiteral("a")) + textBox(kWhere, QStringLiteral("b"), {}, {}, 0x0212, 0, 2));
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        Sheet last;
        QVERIFY(wb.readSheet(sheets, &last));
        QVERIFY(last.importedDrawing.isEmpty());
        QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("text boxes past the limits on their number and size; 2 in all")), qPrintable(texts(wb.skippedFeatures())));
        Sheet first;
        QVERIFY(wb.readSheet(0, &first));
        QCOMPARE(int(first.importedDrawing.anchors.size()), kMaxXlsTextBoxesPerSheet);
    }

    // A text box may hold at most the characters a sheet has left of its share; a box that would go past it is left out whole and is told, and none of its characters is made into text.
    void aSheetKeepsAtMostSomeCharactersOfTextBoxes()
    {
        const int per = 65535;
        const int fit = int(kMaxXlsTextCharsPerSheet / per);
        const QString words(per, QLatin1Char('w'));
        QByteArray records;
        for (int i = 0; i < fit + 2; ++i) records += textBox(kWhere, words, {}, {}, 0x0212, 0, 1 + i);
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(records), &wb, &s));
        QCOMPARE(int(s.importedDrawing.anchors.size()), fit);
        QCOMPARE(wb.oldTextBoxCharsDecoded(), qint64(fit) * per);
        QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("text boxes past the limits on their number and size; 2 in all")), qPrintable(texts(wb.skippedFeatures())));
    }

    void aWorkbookKeepsAtMostSomeCharactersOfTextBoxes()
    {
        const int per = 65535;
        const int fit = int(kMaxXlsTextCharsPerBook / per);
        const QString words(per, QLatin1Char('w'));
        Book b;
        int made = 0;
        const int perSheet = 100;
        const int total = fit + 3;
        for (int sheet = 0; made < total; ++sheet) {
            QByteArray records;
            for (int i = 0; i < perSheet && made < total; ++i, ++made) records += textBox(kWhere, words, {}, {}, 0x0212, 0, 1 + i);
            b.sheet(QStringLiteral("S%1").arg(sheet + 1), dimensions(4, 4) + records);
        }
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        QCOMPARE(wb.oldTextBoxCharsDecoded(), qint64(fit) * per);
        QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("text boxes past the limits on their number and size; 3 in all")), qPrintable(texts(wb.skippedFeatures())));
    }

    // The line ends of a box make paragraphs, each an element of the drawing of its own, so the characters do not bound what is built: a box with more line ends than the limit is left out whole, and
    // is told, before its story is built (the bytes of drawing made are asserted, not the time).
    void aBoxKeepsAtMostSomeParagraphs()
    {
        const auto lines = [](qint64 n) { QString w; for (qint64 i = 0; i < n; ++i) w += (i % 3 == 0 ? QStringLiteral("ab\r\n") : i % 3 == 1 ? QStringLiteral("cd\r") : QStringLiteral("ef\n")); return w; };
        // exactly the limit's paragraphs (a line end less than the limit): kept, and every paragraph is in the drawing
        {
            QCOMPARE(xlsParagraphsOf(QString()), qint64(0));
            QString fits = lines(kMaxXlsTextParagraphsPerBox - 1);
            QCOMPARE(xlsParagraphsOf(fits), kMaxXlsTextParagraphsPerBox);
            Workbook wb;
            Sheet s;
            QVERIFY(read(bookOf(textBox(kWhere, fits)), &wb, &s));
            QCOMPARE(int(s.importedDrawing.anchors.size()), 1);
            const QString xml = xmlOf(s);
            QCOMPARE(qint64(count(xml, QStringLiteral("<a:p>")) + count(xml, QStringLiteral("<a:p "))), kMaxXlsTextParagraphsPerBox);
        }
        // one more: left out whole and told
        {
            Workbook wb;
            Sheet s;
            QVERIFY(read(bookOf(textBox(kWhere, lines(kMaxXlsTextParagraphsPerBox))), &wb, &s));
            QCOMPARE(int(s.importedDrawing.anchors.size()), 0);
            QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("text boxes past the limits on their number and size; 1 in all")), qPrintable(texts(wb.skippedFeatures())));
        }
        // the hostile file of the review: 127 boxes of 65,535 line feeds each (8 Mi characters, the sheet's limit); nothing of them is built
        {
            const QString feeds(65535, QLatin1Char('\n'));
            QByteArray records;
            for (int i = 0; i < 127; ++i) records += textBox(kWhere, feeds, {{0, 1}, {16, 2}}, {}, 0x0212, 0, 1 + i);
            Workbook wb;
            Sheet s;
            QVERIFY(read(bookOf(records), &wb, &s));
            qint64 built = 0;
            for (const QByteArray &a : std::as_const(s.importedDrawing.anchors)) built += a.size();
            QCOMPARE(built, qint64(0));
            QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("text boxes past the limits on their number and size; 127 in all")), qPrintable(texts(wb.skippedFeatures())));
        }
    }

    // All the boxes of a workbook may make so many paragraphs together; the boxes after that are left out, and what was built stays within what the limits allow.
    void aWorkbookKeepsAtMostSomeParagraphs()
    {
        const qint64 each = kMaxXlsTextParagraphsPerBox;
        const int fit = int(kMaxXlsTextParagraphsPerBook / each);
        QString words;
        for (qint64 i = 0; i < each - 1; ++i) words += QStringLiteral("w\n");
        QCOMPARE(xlsParagraphsOf(words), each);
        Book b;
        for (int sheet = 0; sheet < fit + 1; ++sheet) b.sheet(QStringLiteral("S%1").arg(sheet + 1), dimensions(4, 4) + textBox(kWhere, words, {}, {}, 0x0212, 0, 1 + sheet));
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        qint64 built = 0, paragraphs = 0;
        for (int i = 0; i < fit + 1; ++i) {
            Sheet s;
            QVERIFY(wb.readSheet(i, &s));
            for (const QByteArray &a : std::as_const(s.importedDrawing.anchors)) {
                built += a.size();
                const QString xml = QString::fromUtf8(a);
                paragraphs += count(xml, QStringLiteral("<a:p>")) + count(xml, QStringLiteral("<a:p "));
            }
        }
        QCOMPARE(paragraphs, kMaxXlsTextParagraphsPerBook);
        QVERIFY2(built < kMaxXlsTextParagraphsPerBook * 400, qPrintable(QString::number(built)));
        QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("text boxes past the limits on their number and size; 1 in all")), qPrintable(texts(wb.skippedFeatures())));
    }

    // The runs of formatting of one box are at most so many; the words stay whole, and the box is told as read in part.
    void aBoxKeepsAtMostSomeRuns()
    {
        QList<QPair<int, int>> runs;
        const int n = kMaxXlsTextRunsPerBox + 100;
        for (int i = 0; i < n; ++i) runs.append({i, i % 2 ? 0 : 6});
        QString words;
        for (int i = 0; i < n + 50; ++i) words += QLatin1Char(i % 2 ? 'a' : 'b');
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(textBox(kWhere, words, runs), font(QStringLiteral("Courier"), 14)), &wb, &s));
        const QString xml = xmlOf(s);
        QVERIFY2(count(xml, QStringLiteral("<a:r>")) <= kMaxXlsTextRunsPerBox, qPrintable(QString::number(count(xml, QStringLiteral("<a:r>")))));
        QVERIFY(count(xml, QStringLiteral("<a:r>")) >= kMaxXlsTextRunsPerBox - 1);
        // (all the characters are there)
        QString joined;
        static const QRegularExpression piece(QStringLiteral("<a:t>([ab]*)</a:t>"));
        for (const QRegularExpressionMatch &m : piece.globalMatch(xml)) joined += m.captured(1);
        QCOMPARE(joined, words);
        QCOMPARE(wb.skippedFeatures().size(), 1);
        QCOMPARE(wb.skippedFeatures()[0], QStringLiteral("text boxes with settings that are not read; 1 in all"));
    }

    // The runs of all the boxes of a workbook are bounded together: the boxes past it keep their words and no runs.
    void aWorkbookKeepsAtMostSomeRuns()
    {
        const int per = kMaxXlsTextRunsPerBox;
        const int fit = int(kMaxXlsTextRunsPerBook / per);
        QList<QPair<int, int>> runs;
        for (int i = 0; i < per; ++i) runs.append({i, i % 2 ? 0 : 6});
        const QString words(per + 1, QLatin1Char('q'));
        QByteArray records;
        for (int i = 0; i < fit + 2; ++i) records += textBox(kWhere, words, runs, {}, 0x0212, 0, 1 + i);
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(records, font(QStringLiteral("Courier"), 14)), &wb, &s));
        QCOMPARE(int(s.importedDrawing.anchors.size()), fit + 2);
        // (the last two have their words in one run)
        QCOMPARE(count(xmlOf(s, fit), QStringLiteral("<a:r>")), 1);
        QVERIFY(count(xmlOf(s, fit - 1), QStringLiteral("<a:r>")) > 1);
        QCOMPARE(wb.skippedFeatures().size(), 1);
        QCOMPARE(wb.skippedFeatures()[0], QStringLiteral("text boxes with settings that are not read; 2 in all"));
    }

    // One box's shape is at most so large, and all the shapes of a workbook together: what is past it is left out and told, and the shape is not even copied.
    void aShapeThatIsTooLargeIsLeftOut()
    {
        const int fits = int((kMaxXlsTextBoxShapeBytes - 200) / 2);
        const int over = int(kMaxXlsTextBoxShapeBytes / 2) + 10;
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(boxWithAShapeOf(fits) + boxWithAShapeOf(over)), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(1));
        QCOMPARE(wb.skippedFeatures().size(), 1);
        QCOMPARE(wb.skippedFeatures()[0], QStringLiteral("text boxes past the limits on their number and size; 1 in all"));
    }

    void theShapesOfAWorkbookAreBounded()
    {
        const int each = int((kMaxXlsTextBoxShapeBytes - 200) / 2);
        const int fit = int(kMaxXlsTextBoxShapeBytesPerBook / kMaxXlsTextBoxShapeBytes) * 1;
        QByteArray records;
        for (int i = 0; i < fit + 3; ++i) records += boxWithAShapeOf(each);
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(records), &wb, &s));
        QVERIFY2(int(s.importedDrawing.anchors.size()) <= fit + 1, qPrintable(QString::number(s.importedDrawing.anchors.size())));
        QVERIFY2(int(s.importedDrawing.anchors.size()) >= fit, qPrintable(QString::number(s.importedDrawing.anchors.size())));
        QVERIFY2(wb.skippedFeatures().join(QLatin1Char('|')).contains(QStringLiteral("text boxes past the limits on their number and size")), qPrintable(texts(wb.skippedFeatures())));
    }

    // The records of a box cut short anywhere give a box (with what words there were) or a count of boxes not read, never nothing at all and never a crash.
    void recordsCutShortAnywhereAreReadOrToldNeverLost()
    {
        const QByteArray whole = textBox(kWhere, QStringLiteral("some words here"), {{0, 0}, {5, 0}});
        const qsizetype objectEnd = textBoxShape(kWhere, {}, 202, 1).size() + drawnObject(6, 1).size();
        int cutsRead = 0;
        for (qsizetype cut = 0; cut <= whole.size(); ++cut) {
            Workbook wb;
            Sheet s;
            QString why;
            if (!openBook(bookOf(whole.left(cut)), &wb, &why)) continue;
            if (!wb.readSheet(0, &s)) continue;
            ++cutsRead;
            const int objects = int(s.importedDrawing.anchors.size());
            const bool told = !wb.skippedFeatures().isEmpty();
            if (cut >= whole.size()) QCOMPARE(objects, 1);
            if (cut >= objectEnd) QVERIFY2(objects == 1 || told, qPrintable(QStringLiteral("cut %1: %2").arg(cut).arg(texts(wb.skippedFeatures()))));
        }
        QVERIFY(cutsRead > 20);
    }

    // The text record's own count of characters says more than the records that follow hold: what is there is read and the box is told as read in part.
    void wordsThatAreFewerThanTheRecordSaysAreKeptAndTold()
    {
        Workbook wb;
        Sheet s;
        const QByteArray records = textBoxShape(kWhere) + drawnObject(6, 1) + rec(0x00EC, atomOf(0, 0, 0xF00D, QByteArray())) + rec(0x01B6, W().u16(0x0212).u16(0).u16(0).u32(0).u16(30).u16(0).u32(0))
                                   + rec(0x003C, W().u8(0).raw("only these"));
        QVERIFY(read(bookOf(records), &wb, &s));
        QVERIFY2(xmlOf(s).contains(QStringLiteral("only these")), qPrintable(xmlOf(s)));
        QCOMPARE(wb.skippedFeatures()[0], QStringLiteral("text boxes with settings that are not read; 1 in all"));
    }

    // The text boxes of a sheet are read once, and their words come to the characters the file holds, whether the sheet is read once or twice.
    void readingTheSheetTwiceGivesTheSameDrawing()
    {
        Workbook wb;
        Sheet a, c;
        QVERIFY(read(bookOf(textBox(kWhere, QStringLiteral("abc")) + textBox(kWhere, QStringLiteral("defgh"), {}, {}, 0x0212, 0, 2)), &wb, &a));
        QVERIFY(wb.readSheet(0, &c));
        QCOMPARE(a.importedDrawing.anchors, c.importedDrawing.anchors);
        QCOMPARE(wb.oldTextBoxCharsDecoded(), qint64(8));
    }

    // ---- shapes and lines

    // A rectangle (object kind 2, shape type 1) is read as a shape of the drawing, not a text box: a shape element with the preset, its fill and outline, and nothing told.
    void aRectangleIsReadAsAShapeNotATextBox()
    {
        Workbook wb;
        Sheet s;
        const QList<QPair<int, quint32>> props = {{0x0181, 0x0000FF}, {0x01BF, 0x00100010}, {0x01C0, 0xFF0000}, {0x01CB, 25400}, {0x01FF, 0x00080008}};
        QVERIFY(read(bookOf(drawnShape(kWhere, props, 1, 2)), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(1));
        QVERIFY(wb.hasImportedPictures(0));
        const QString xml = xmlOf(s);
        QVERIFY2(xml.contains(QStringLiteral("<xdr:sp")) && xml.contains(QStringLiteral("prst=\"rect\"")), qPrintable(xml));
        QVERIFY2(!xml.contains(QStringLiteral("txBox")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("<a:srgbClr val=\"FF0000\"/>")) && xml.contains(QStringLiteral("<a:ln w=\"25400\"")) && xml.contains(QStringLiteral("0000FF")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("<xdr:from><xdr:col>1</xdr:col>")) && xml.contains(QStringLiteral("<xdr:to><xdr:col>4</xdr:col>")), qPrintable(xml));
        QVERIFY2(wb.skippedFeatures().isEmpty(), qPrintable(texts(wb.skippedFeatures())));
    }

    // The preset of each shape type the drawing reader and the .xlsx writer know.
    void eachKnownShapeTypeHasItsPreset_data()
    {
        QTest::addColumn<int>("type");
        QTest::addColumn<QString>("preset");
        QTest::newRow("rect") << 1 << "rect";
        QTest::newRow("rounded rectangle") << 2 << "roundRect";
        QTest::newRow("ellipse") << 3 << "ellipse";
        QTest::newRow("diamond") << 4 << "diamond";
        QTest::newRow("triangle") << 5 << "triangle";
        QTest::newRow("right arrow") << 13 << "rightArrow";
        QTest::newRow("five point star") << 12 << "star5";
        QTest::newRow("heart") << 74 << "heart";
        QTest::newRow("left brace") << 87 << "leftBrace";
    }
    void eachKnownShapeTypeHasItsPreset()
    {
        QFETCH(int, type);
        QFETCH(QString, preset);
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(drawnShape(kWhere, {}, type, 30)), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(1));
        QVERIFY2(xmlOf(s).contains(QStringLiteral("prst=\"%1\"").arg(preset)), qPrintable(xmlOf(s)));
        QVERIFY2(wb.skippedFeatures().isEmpty(), qPrintable(texts(wb.skippedFeatures())));
    }

    // A shape that holds words is a shape with text (the words are its own, in the settings of its text record), not a text box; an oval and a rectangle both.
    void aShapeWithWordsIsAShapeWithText()
    {
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(drawnShape(kWhere, {}, 3, 3, 1, QStringLiteral("Close"), true) + drawnShape(kWhere, {}, 1, 2, 2, QStringLiteral("Open"), true)), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(2));
        QVERIFY2(xmlOf(s, 0).contains(QStringLiteral("prst=\"ellipse\"")) && xmlOf(s, 0).contains(QStringLiteral("<a:t>Close</a:t>")), qPrintable(xmlOf(s, 0)));
        QVERIFY2(xmlOf(s, 1).contains(QStringLiteral("prst=\"rect\"")) && xmlOf(s, 1).contains(QStringLiteral("<a:t>Open</a:t>")), qPrintable(xmlOf(s, 1)));
        QVERIFY2(!xmlOf(s, 0).contains(QStringLiteral("txBox")) && !xmlOf(s, 1).contains(QStringLiteral("txBox")), qPrintable(xmlOf(s, 1)));
        QVERIFY2(wb.skippedFeatures().isEmpty(), qPrintable(texts(wb.skippedFeatures())));
    }

    // The turn, the flips, the name, and the hidden setting of a shape are kept, and a hidden shape is shown again when the person asks (it is kept hidden, not left out).
    void aShapeKeepsItsTurnFlipsNameAndHidden()
    {
        Workbook wb;
        Sheet s;
        const QByteArray records = drawnShape(kWhere, {{0x0004, 30u << 16}}, 3, 3, 1, QString(), false, 0x0A00 | 0x80) + drawnShape(kWhere, {{0x03BF, 0x00020002}}, 1, 2, 2)
                                   + textBoxShape(kWhere, {}, 1, 3, QStringLiteral("Round one"), false) + drawnObject(2, 3);
        QVERIFY(read(bookOf(records), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(3));
        QVERIFY2(xmlOf(s, 0).contains(QStringLiteral("flipV=\"1\"")) && xmlOf(s, 0).contains(QStringLiteral("rot=")), qPrintable(xmlOf(s, 0)));
        QVERIFY2(xmlOf(s, 1).contains(QStringLiteral("hidden=\"1\"")), qPrintable(xmlOf(s, 1)));
        QVERIFY2(xmlOf(s, 2).contains(QStringLiteral("name=\"Round one\"")), qPrintable(xmlOf(s, 2)));
        QVERIFY2(wb.skippedFeatures().isEmpty(), qPrintable(texts(wb.skippedFeatures())));
    }

    // A shape of a type the shared drawing reader has no preset for (and no points of) would be drawn as a rectangle, which it is not: it is not drawn, and is told with the words that were always said.
    void aShapeOfATypeWithNoPresetIsToldNotDrawn()
    {
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(drawnShape(kWhere, {}, 17, 30) + drawnShape(kWhere, {}, 1, 2, 2)), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(1));
        QCOMPARE(wb.skippedFeatures().size(), 1);
        QCOMPARE(wb.skippedFeatures()[0], QStringLiteral("shapes; 1 in all"));
    }

    // A shape in a group (it has the group's child anchor and no place of its own) is told, not drawn; so is one with no shape record before it.
    void aShapeInAGroupOrWithNoShapeIsTold()
    {
        const QByteArray props = atomOf(3, 0, 0xF00B, QByteArray());
        const QByteArray one = atomOf(2, 1, 0xF00A, W().u32(0x401).u32(0x0A00)) + props + atomOf(0, 0, 0xF00F, W().u32(0).u32(0).u32(100).u32(50)) + atomOf(0, 0, 0xF011, QByteArray());
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(rec(0x00EC, atomOf(0xF, 0, 0xF004, one)) + drawnObject(2, 1) + drawnObject(1, 2) + drawnShape(kWhere, {}, 1, 2, 3)), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(1));
        QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("shapes; 1 in all")), qPrintable(texts(wb.skippedFeatures())));
        QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("lines; 1 in all")), qPrintable(texts(wb.skippedFeatures())));
    }

    // A shape read in part (its fill is a picture, drawn as its color) is told with its own words, apart from the text boxes'.
    void aShapeReadInPartIsTold()
    {
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(drawnShape(kWhere, {{0x0180, 3}, {0x01BF, 0x00100010}}, 1, 2) + textBox(kWhere, QStringLiteral("b"), {}, {{0x0180, 3}, {0x01BF, 0x00100010}}, 0x0212, 0, 2)), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(2));
        QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("shapes and lines with settings that are not read; 1 in all")), qPrintable(texts(wb.skippedFeatures())));
        QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("text boxes with settings that are not read; 1 in all")), qPrintable(texts(wb.skippedFeatures())));
    }

    // A line (kind 1, shape type 20) is read as a connector with its color, width, and dash, and the arrowhead of each end; the four ways a line may run (flips of its frame) are kept apart.
    void aLineIsReadWithItsLookAndItsFlips_data()
    {
        QTest::addColumn<quint32>("flags");
        QTest::addColumn<bool>("flipH");
        QTest::addColumn<bool>("flipV");
        QTest::newRow("down right") << quint32(0x0A00) << false << false;
        QTest::newRow("up right") << quint32(0x0A80) << false << true;
        QTest::newRow("down left") << quint32(0x0A40) << true << false;
        QTest::newRow("up left") << quint32(0x0AC0) << true << true;
    }
    void aLineIsReadWithItsLookAndItsFlips()
    {
        QFETCH(quint32, flags);
        QFETCH(bool, flipH);
        QFETCH(bool, flipV);
        Workbook wb;
        Sheet s;
        const QList<QPair<int, quint32>> props = {{0x01C0, 0x00FF00}, {0x01CB, 38100}, {0x01CE, 4}, {0x01D0, 1}, {0x01D1, 2}, {0x01FF, 0x00080008}};
        QVERIFY(read(bookOf(drawnShape(kWhere, props, 20, 1, 1, QString(), false, flags)), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(1));
        const QString xml = xmlOf(s);
        QVERIFY2(xml.contains(QStringLiteral("<xdr:cxnSp")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("<a:srgbClr val=\"00FF00\"/>")) && xml.contains(QStringLiteral("w=\"38100\"")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("prstDash")), qPrintable(xml));
        QVERIFY2(xml.contains(QStringLiteral("<a:headEnd")) && xml.contains(QStringLiteral("<a:tailEnd")), qPrintable(xml));
        QCOMPARE(xml.contains(QStringLiteral("flipH=\"1\"")), flipH);
        QCOMPARE(xml.contains(QStringLiteral("flipV=\"1\"")), flipV);
        QVERIFY2(wb.skippedFeatures().isEmpty(), qPrintable(texts(wb.skippedFeatures())));
    }

    // Words on a line have no place to show: the line is drawn and told as read in part.
    void wordsOnALineAreToldNotLost()
    {
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(drawnShape(kWhere, {}, 20, 1, 1, QStringLiteral("said"), true)), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(1));
        QVERIFY2(!xmlOf(s).contains(QStringLiteral("said")), qPrintable(xmlOf(s)));
        QCOMPARE(wb.skippedFeatures().size(), 1);
        QCOMPARE(wb.skippedFeatures()[0], QStringLiteral("shapes and lines with settings that are not read; 1 in all"));
    }

    // Shapes, lines, text boxes, and pictures share the sheet's and the workbook's limits on the number of objects: what is past them is told with the shapes' own words.
    void aSheetKeepsAtMostSomeShapesAlongWithItsBoxes()
    {
        QByteArray records;
        for (int i = 0; i < kMaxXlsTextBoxesPerSheet - 2; ++i) records += textBox({i % 200, 0, i % 60000, 0, i % 200, 0, i % 60000, 0}, QString(), {}, {}, 0x0212, 0, 1 + i % 60000);
        records += drawnShape(kWhere, {}, 1, 2, 1) + drawnShape(kWhere, {}, 20, 1, 2) + drawnShape(kWhere, {}, 3, 3, 3) + drawnShape(kWhere, {}, 20, 1, 4);
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(records), &wb, &s));
        QCOMPARE(int(s.importedDrawing.anchors.size()), kMaxXlsTextBoxesPerSheet);
        QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("shapes; 1 in all")), qPrintable(texts(wb.skippedFeatures())));
        QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("lines; 1 in all")), qPrintable(texts(wb.skippedFeatures())));
    }

    void aWorkbookKeepsAtMostSomeShapesAlongWithItsBoxes()
    {
        QByteArray full;
        // (boxes fill the count: all the shapes it takes would come to more than the limit on what shapes come to, which is a different limit)
        for (int i = 0; i < kMaxXlsTextBoxesPerSheet; ++i) full += textBox({i % 200, 0, 1, 0, i % 200, 0, 1, 0}, QString(), {}, {}, 0x0212, 0, 1 + i % 60000);
        Book b;
        const int sheets = kMaxXlsTextBoxesPerBook / kMaxXlsTextBoxesPerSheet;
        for (int i = 0; i < sheets; ++i) b.sheet(QStringLiteral("S%1").arg(i + 1), dimensions(4, 4) + full);
        b.sheet(QStringLiteral("Last"), dimensions(4, 4) + drawnShape(kWhere, {}, 1, 2, 1) + drawnShape(kWhere, {}, 20, 1, 2) + textBox(kWhere, QStringLiteral("b"), {}, {}, 0x0212, 0, 3));
        Workbook wb;
        QString why;
        QVERIFY2(openBook(b, &wb, &why), qPrintable(why));
        Sheet last;
        QVERIFY(wb.readSheet(sheets, &last));
        QVERIFY(last.importedDrawing.isEmpty());
        QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("shapes; 1 in all")) && wb.skippedFeatures().contains(QStringLiteral("lines; 1 in all")), qPrintable(texts(wb.skippedFeatures())));
        QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("text boxes past the limits on their number and size; 1 in all")), qPrintable(texts(wb.skippedFeatures())));
    }

    // A shape's container is at most so large (the shapes of boxes and the others share the limit and the total).
    void aShapeThatIsTooLargeAndTheShapesOfAWorkbookAreBounded()
    {
        QByteArray name;
        const int fits = int((kMaxXlsTextBoxShapeBytes - 200) / 2), over = int(kMaxXlsTextBoxShapeBytes / 2) + 10;
        const auto shapeNamed = [&](int chars, int id) {
            QByteArray utf16;
            for (int i = 0; i < chars; ++i) utf16 += W().u16('n');
            utf16 += W().u16(0);
            const QByteArray table = W().u16(0x0380 | 0x8000).u32(quint32(utf16.size()));
            const QByteArray inside = atomOf(2, 1, 0xF00A, W().u32(0x400 + quint32(id)).u32(0x0A00)) + atomOf(3, 1, 0xF00B, table + utf16) + atomOf(0, 0, 0xF010, W().u16(0).u16(1).u16(0).u16(2).u16(0).u16(3).u16(0).u16(4).u16(0));
            return chunked(atomOf(0xF, 0, 0xF004, inside)) + drawnObject(2, id);
        };
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(shapeNamed(fits, 1) + shapeNamed(over, 2)), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(1));
        QCOMPARE(wb.skippedFeatures().size(), 1);
        QCOMPARE(wb.skippedFeatures()[0], QStringLiteral("shapes; 1 in all"));
        QByteArray records;
        const int most = int(kMaxXlsTextBoxShapeBytesPerBook / kMaxXlsTextBoxShapeBytes);
        for (int i = 0; i < most + 3; ++i) records += shapeNamed(fits, 1 + i);
        Workbook wb2;
        Sheet s2;
        QVERIFY(read(bookOf(records), &wb2, &s2));
        QVERIFY2(int(s2.importedDrawing.anchors.size()) <= most + 1 && int(s2.importedDrawing.anchors.size()) >= most, qPrintable(QString::number(s2.importedDrawing.anchors.size())));
        QVERIFY2(wb2.skippedFeatures().contains(QStringLiteral("shapes; %1 in all").arg(most + 3 - int(s2.importedDrawing.anchors.size()))), qPrintable(texts(wb2.skippedFeatures())));
    }

    // The words of shapes are bounded with the text boxes' (the same characters, runs, and paragraphs of a sheet and a workbook): a shape whose words go past what is left is left out whole and told as shapes.
    void theWordsOfShapesShareTheLimitsOfTheWordsOfBoxes()
    {
        const int per = 65535;
        const int fit = int(kMaxXlsTextCharsPerSheet / per);
        const QString words(per, QLatin1Char('w'));
        QByteArray records;
        for (int i = 0; i < fit + 2; ++i) records += drawnShape(kWhere, {}, 3, 3, 1 + i, words, true);
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(records), &wb, &s));
        QCOMPARE(int(s.importedDrawing.anchors.size()), fit);
        QCOMPARE(wb.oldTextBoxCharsDecoded(), qint64(fit) * per);
        QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("shapes; 2 in all")), qPrintable(texts(wb.skippedFeatures())));
    }

    // What a shape's element of the drawing comes to is bounded: a freeform of many points (a few kilobytes of the file make hundreds of kilobytes of drawing) is left out and told, and all the elements of a workbook
    // together are bounded.
    void aFreeformShapeOfManyPointsIsBoundedByWhatItComesTo()
    {
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(freeformShapeOf(500) + freeformShapeOf(20000, 30, 2)), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(1));
        QVERIFY2(xmlOf(s).contains(QStringLiteral("<a:custGeom>")) || xmlOf(s).contains(QStringLiteral("<a:custGeom")), qPrintable(xmlOf(s).left(300)));
        QCOMPARE(wb.skippedFeatures().size(), 1);
        QCOMPARE(wb.skippedFeatures()[0], QStringLiteral("shapes; 1 in all"));
    }
    void theFreeformShapesOfAWorkbookAreBoundedByWhatTheyComeTo()
    {
        // (shapes each a tenth of the one's limit, as many as would come to more than the workbook's limit together)
        const int points = 1000;
        Workbook probe;
        Sheet one;
        QVERIFY(read(bookOf(freeformShapeOf(points)), &probe, &one));
        QCOMPARE(one.importedDrawing.anchors.size(), qsizetype(1));
        const qint64 each = one.importedDrawing.anchors[0].size();
        QVERIFY2(each > 20000 && each < kMaxXlsShapeXmlBytes / 4, qPrintable(QString::number(each)));
        const int fits = int(kMaxXlsShapeXmlPerBook / each);
        QByteArray records;
        const int total = fits + 40;
        for (int i = 0; i < total; ++i) records += freeformShapeOf(points, 30, 1 + i % 60000);
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(records), &wb, &s));
        const int kept = int(s.importedDrawing.anchors.size());
        // (the element's own bytes are a little fewer than the anchor's that is measured here: the count that fits is between)
        QVERIFY2(kept >= fits - 2 && kept <= fits + fits / 20 && kept < total, qPrintable(QStringLiteral("kept %1, fits about %2 of %3").arg(kept).arg(fits).arg(total)));
        QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("shapes; %1 in all").arg(total - kept)), qPrintable(texts(wb.skippedFeatures())));
    }

    // A text box is read whatever shapes come before it: the limits on what shapes come to in the drawing are the shapes' own, and boxes (which are not counted in them) after shapes that used them up are all kept.
    void textBoxesAfterManyLargeShapesAreStillRead()
    {
        Workbook probe;
        Sheet one;
        QVERIFY(read(bookOf(freeformShapeOf(1000)), &probe, &one));
        QCOMPARE(one.importedDrawing.anchors.size(), qsizetype(1));
        const int total = int(kMaxXlsShapeXmlPerBook / one.importedDrawing.anchors[0].size()) + 40;
        const int boxes = 400;
        QByteArray records;
        for (int i = 0; i < total; ++i) records += freeformShapeOf(1000, 30, 1 + i);
        for (int i = 0; i < boxes; ++i) records += textBox(kWhere, QStringLiteral("after the shapes"), {}, {}, 0x0212, 0, 1 + i);
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(records), &wb, &s));
        int found = 0;
        for (const QByteArray &a : std::as_const(s.importedDrawing.anchors)) found += a.contains("txBox=\"1\"") && a.contains("after the shapes");
        QVERIFY2(found == boxes, qPrintable(QStringLiteral("%1 of %2 boxes kept: %3").arg(found).arg(boxes).arg(texts(wb.skippedFeatures()))));
        QVERIFY2(int(s.importedDrawing.anchors.size()) < total + boxes, "the shapes were all kept: the test does not reach the limit");
        for (const QString &told : wb.skippedFeatures()) QVERIFY2(!told.startsWith(QStringLiteral("text boxes")), qPrintable(told));
    }

    // What all the shapes of a workbook come to is 16 MiB at most (real shapes are a few kilobytes each, so far less): a workbook whose shapes come to more opens, keeps the first that fit, and tells the rest.
    void theShapesOfAWorkbookComeToNoMoreThanSixteenMebibytes()
    {
        const qint64 sixteen = qint64(16) << 20;
        Workbook probe;
        Sheet one;
        QVERIFY(read(bookOf(freeformShapeOf(1000)), &probe, &one));
        QCOMPARE(one.importedDrawing.anchors.size(), qsizetype(1));
        const qint64 each = one.importedDrawing.anchors[0].size();
        const int total = int(sixteen / each) + 40;
        QByteArray records;
        for (int i = 0; i < total; ++i) records += freeformShapeOf(1000, 30, 1 + i);
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(records), &wb, &s));
        qint64 xml = 0;
        for (const QByteArray &a : std::as_const(s.importedDrawing.anchors)) xml += a.size();
        const int kept = int(s.importedDrawing.anchors.size());
        QVERIFY2(kept > 0 && kept < total, qPrintable(QStringLiteral("kept %1 of %2").arg(kept).arg(total)));
        QVERIFY2(xml <= sixteen + sixteen / 20, qPrintable(QStringLiteral("%1 bytes").arg(xml)));
        QVERIFY2(wb.skippedFeatures().contains(QStringLiteral("shapes; %1 in all").arg(total - kept)), qPrintable(texts(wb.skippedFeatures())));
    }

    // What cannot be made into an object when the sheet is shown (though the open found it readable) is counted for each kind, so that each is told and none leaves in silence: a box, a shape, and a line that
    // have no shape to make an object of are counted for their kinds.
    void anObjectThatIsNotMadeIsCountedForItsKind()
    {
        XlsTextBox bad;
        bad.hasText = true;
        QVector<XlsTextBox> boxes;
        for (XlsObjectKind kind : {XlsObjectKind::TextBox, XlsObjectKind::Shape, XlsObjectKind::Line, XlsObjectKind::Shape}) {
            bad.kind = kind;
            boxes << bad;
        }
        Sheet sheet;
        ImportedDrawing drawing;
        QVector<qint64> byKind;
        QCOMPARE(xlsTextBoxesToDrawing(sheet, boxes, {}, XlsTextBoxContext(), &drawing, &byKind), 4);
        QVERIFY(drawing.anchors.isEmpty());
        QCOMPARE(byKind.value(int(XlsObjectKind::TextBox)), qint64(1));
        QCOMPARE(byKind.value(int(XlsObjectKind::Shape)), qint64(2));
        QCOMPARE(byKind.value(int(XlsObjectKind::Line)), qint64(1));
        QCOMPARE(byKind.value(int(XlsObjectKind::Picture)), qint64(0));
    }

    // A shape among the text boxes does not move the numbers (and so the default names) the boxes have always had: the boxes are numbered from 20,001 in their order, and the shapes and lines from 40,001.
    void shapesAmongTextBoxesLeaveTheNumbersOfTheBoxesAlone()
    {
        Workbook wb;
        Sheet s;
        QVERIFY(read(bookOf(textBox(kWhere, QStringLiteral("one")) + drawnShape(kWhere, {}, 1, 2, 2) + drawnShape(kWhere, {}, 20, 1, 3) + textBox(kWhere, QStringLiteral("two"), {}, {}, 0x0212, 0, 4)), &wb, &s));
        QCOMPARE(s.importedDrawing.anchors.size(), qsizetype(4));
        QVERIFY2(xmlOf(s, 0).contains(QStringLiteral("id=\"20001\"")), qPrintable(xmlOf(s, 0)));
        QVERIFY2(xmlOf(s, 1).contains(QStringLiteral("id=\"40001\"")), qPrintable(xmlOf(s, 1)));
        QVERIFY2(xmlOf(s, 2).contains(QStringLiteral("id=\"40002\"")), qPrintable(xmlOf(s, 2)));
        QVERIFY2(xmlOf(s, 3).contains(QStringLiteral("id=\"20002\"")), qPrintable(xmlOf(s, 3)));
    }
};

JP_TEST_CLASS(SheetXlsTextBoxTests)
#include "tst_sheet_xlstextboxes.moc"
