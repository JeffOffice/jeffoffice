// The true picture of a worksheet (libs/shell/sheetedit/sheetpicture.h): a workbook's bytes painted by the grid's own painter into an image. The checks are on the size, on flat colors at places,
// on pictures compared with pictures the same painter makes of the text the cell should show, and on the counted work of the painter, never on the shape of a letter.
#include "core/fonts.h"
#include "sheethelpers.h"

#include "app/objects.h"
#include "grid/gridsheet.h"
#include "sheet/cellref.h"
#include "sheetedit/sheetpicture.h"

#include <QDir>
#include <QImage>
#include <QPainter>
#include <QRandomGenerator>
#include <QtTest>

using namespace jp::crunch;
using jp::grid::GridRange;

namespace {

// Styles: 0 plain, 1 solid red, 2 the number format 4 (#,##0.00), 3 General aligned right (what a number is), 4 solid blue.
QByteArray picStyles()
{
    const QString fills = QStringLiteral(
        "<fonts count=\"1\"><font><sz val=\"11\"/><name val=\"Arial\"/></font></fonts>"
        "<fills count=\"4\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill>"
        "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FFFF0000\"/><bgColor indexed=\"64\"/></patternFill></fill>"
        "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FF0000FF\"/><bgColor indexed=\"64\"/></patternFill></fill></fills>"
        "<borders count=\"1\"><border/></borders>");
    return sheettest::stylesXml(QString(),
                                QStringLiteral("<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/>"
                                               "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"2\" borderId=\"0\" applyFill=\"1\"/>"
                                               "<xf numFmtId=\"4\" fontId=\"0\" fillId=\"0\" borderId=\"0\" applyNumberFormat=\"1\"/>"
                                               "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" applyAlignment=\"1\"><alignment horizontal=\"right\"/></xf>"
                                               "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"3\" borderId=\"0\" applyFill=\"1\"/>"),
                                fills);
}

QByteArray book(const QString &rows, const QString &after = QString(), const QString &head = QString())
{
    return sheettest::buildXlsx({sheettest::worksheet(rows, after, head)}, QByteArray(), QString(), QString(), picStyles());
}

SheetPictureRequest request(int w, int h, double ratio = 1)
{
    SheetPictureRequest r;
    r.size = QSize(w, h);
    r.ratio = ratio;
    return r;
}

SheetPictureRequest rangeRequest(int w, int h, qint64 row1, qint64 col1, qint64 row2, qint64 col2)
{
    SheetPictureRequest r = request(w, h);
    r.wholeSheetRange = false;
    r.range.row1 = row1;
    r.range.col1 = col1;
    r.range.row2 = row2;
    r.range.col2 = col2;
    return r;
}

// The length of the run of one exact color from (x, y) going right (dx 1) or down (dx 0).
int runOf(const QImage &image, int x, int y, const QColor &color, bool right = true)
{
    int n = 0;
    while (x >= 0 && y >= 0 && x < image.width() && y < image.height() && image.pixelColor(x, y) == color) {
        ++n;
        right ? ++x : ++y;
    }
    return n;
}

// The text the session shows in a cell of the workbook's first sheet (what the painter is given to draw).
QString displayTextOf(const QByteArray &bytes, quint32 row, quint32 col)
{
    WorkbookLoader loader;
    if (!loader.setInThread(true)) return QString();
    bool finished = false, ok = false;
    QObject::connect(&loader, &WorkbookLoader::finished, &loader, [&](bool good, const QString &) {
        finished = true;
        ok = good;
    });
    QString why;
    if (!loader.startBytes(bytes, &why) || !finished || !ok) return QString();
    const std::shared_ptr<LoadedBook> book = loader.result();
    if (!book || !book->calc || book->geometry.empty()) return QString();
    jp::grid::GridData data;
    data.styles = &book->book->styles();
    data.strings = &book->book->sharedStrings();
    data.dateSystem = book->book->info().dateSystem;
    data.sheetIndex = 0;
    data.sheet = &book->calc->sheet(0);
    data.calc = book->calc.get();
    data.geometry = book->geometry[0];
    jp::grid::GridSheet grid;
    grid.setData(data);
    const std::optional<jp::office::sheet::Cell> cell = data.sheet->cells.find(row, col);
    return cell ? grid.textOf(row, col, *cell) : QString();
}

}

class SheetPictureTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() { jp::initCore(); }

    void theImageHasTheAskedSize()
    {
        const QByteArray bytes = book(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>"));
        for (double ratio : {1.0, 2.0}) {
            const SheetPictureResult r = paintSheetPicture(bytes, request(300, 200, ratio));
            QVERIFY2(r.refusal.isEmpty(), qPrintable(r.refusal));
            QCOMPARE(r.image.size(), QSize(int(300 * ratio), int(200 * ratio)));
            QCOMPARE(r.image.devicePixelRatio(), ratio);
        }
        // (a size nothing can be drawn at is refused, not drawn)
        QVERIFY(paintSheetPicture(bytes, request(0, 10)).image.isNull());
        QVERIFY(!paintSheetPicture(bytes, request(100000, 10)).refusal.isEmpty());
    }

    void aFlatFillHasItsExactColorAtTheCenterOfItsCell()
    {
        const QByteArray bytes = book(QStringLiteral("<row r=\"1\"><c r=\"A1\" s=\"1\"/><c r=\"B1\" s=\"4\"/></row><row r=\"2\"><c r=\"A2\"/><c r=\"B2\"/></row>"));
        const SheetPictureResult r = paintSheetPicture(bytes, rangeRequest(200, 100, 0, 0, 1, 1));
        QVERIFY2(r.refusal.isEmpty(), qPrintable(r.refusal));
        const QColor red(255, 0, 0), blue(0, 0, 255), white(255, 255, 255);
        // (the cells' own widths and heights, read off the picture: a red cell and a blue one beside it, and white under them)
        const int w = runOf(r.image, 0, 5, red), h = runOf(r.image, 5, 0, red, false);
        QVERIFY(w > 20 && h > 8);
        QCOMPARE(runOf(r.image, w + 1, 5, blue), w - 1);   // (a line between them, then the same width)
        QCOMPARE(r.image.pixelColor(w / 2, h / 2), red);
        QCOMPARE(r.image.pixelColor(w + 1 + w / 2, h / 2), blue);
        QCOMPARE(r.image.pixelColor(w / 2, h + 1 + h / 2), white);
    }

    void aMergedCellsFillSpansItsRange()
    {
        // (only A1 has the fill; the merge makes its fill the fill of A1:B2)
        const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\" s=\"1\"/><c r=\"B1\"/><c r=\"C1\"/></row><row r=\"2\"><c r=\"A2\"/><c r=\"B2\"/><c r=\"C2\"/></row>");
        const SheetPictureRequest asked = rangeRequest(300, 100, 0, 0, 1, 2);
        const SheetPictureResult merged = paintSheetPicture(book(rows, QStringLiteral("<mergeCells count=\"1\"><mergeCell ref=\"A1:B2\"/></mergeCells>")), asked);
        const SheetPictureResult apart = paintSheetPicture(book(rows), asked);
        QVERIFY2(merged.refusal.isEmpty() && apart.refusal.isEmpty(), qPrintable(merged.refusal + apart.refusal));
        const QColor red(255, 0, 0);
        const int w = runOf(apart.image, 0, 5, red), h = runOf(apart.image, 5, 0, red, false);
        QVERIFY(w > 20 && h > 8);
        QVERIFY(apart.image.pixelColor(w + 5, 5) != red);
        QVERIFY(apart.image.pixelColor(5, h + 5) != red);
        QVERIFY(runOf(merged.image, 0, 5, red) >= 2 * w);
        QVERIFY(runOf(merged.image, 5, 0, red, false) >= 2 * h);
        QCOMPARE(merged.image.pixelColor(w + 5, h + 5), red);
        QCOMPARE(merged.stats.mergesDrawn, qint64(1));
    }

    void aNumberFormatShowsAsTheTextItMakes()
    {
        const SheetPictureRequest asked = request(200, 40);
        const QString wide = QStringLiteral("<cols><col min=\"1\" max=\"1\" width=\"20\" customWidth=\"1\"/></cols>");
        auto wideBook = [&](const QString &rows) { return sheettest::buildXlsx({sheettest::worksheet(rows, QString(), wide)}, QByteArray(), QString(), QString(), picStyles()); };
        const QByteArray formattedBook = wideBook(QStringLiteral("<row r=\"1\"><c r=\"A1\" s=\"2\"><v>1234.5</v></c></row>"));
        // (the text the session shows for the cell is the format's: that is what the painter is given)
        QCOMPARE(displayTextOf(formattedBook, 0, 0), QStringLiteral("1,234.50"));
        const QImage formatted = paintSheetPicture(formattedBook, asked).image;
        // (the same text in a cell aligned as a number is, drawn by the same painter)
        const QImage text = paintSheetPicture(wideBook(QStringLiteral("<row r=\"1\"><c r=\"A1\" s=\"3\" t=\"inlineStr\"><is><t>1,234.50</t></is></c></row>")), asked).image;
        const QImage plain = paintSheetPicture(wideBook(QStringLiteral("<row r=\"1\"><c r=\"A1\" s=\"3\"><v>1234.5</v></c></row>")), asked).image;
        const QImage empty = paintSheetPicture(wideBook(QStringLiteral("<row r=\"1\"><c r=\"A1\" s=\"3\"/></row>")), asked).image;
        QVERIFY(!formatted.isNull() && !text.isNull() && !plain.isNull() && !empty.isNull());
        QVERIFY(formatted == text);
        QVERIFY(formatted != empty);   // (the text is drawn)
        QVERIFY(formatted != plain);   // (and it is the format's, not the number's)
    }

    void aFormulaShowsItsCalculatedValue()
    {
        const SheetPictureRequest asked = request(200, 40);
        // (the file's stored result is 0: what is drawn is what the calculation made)
        const QImage formula = paintSheetPicture(book(QStringLiteral("<row r=\"1\"><c r=\"A1\" s=\"3\"><f>2+3</f><v>0</v></c></row>")), asked).image;
        const QImage five = paintSheetPicture(book(QStringLiteral("<row r=\"1\"><c r=\"A1\" s=\"3\"><v>5</v></c></row>")), asked).image;
        const QImage zero = paintSheetPicture(book(QStringLiteral("<row r=\"1\"><c r=\"A1\" s=\"3\"><v>0</v></c></row>")), asked).image;
        QVERIFY(formula == five);
        QVERIFY(formula != zero);
    }

    void theWorkIsThatOfTheCellsThatFitThePicture()
    {
        QString rows;
        for (int r = 1; r <= 200; ++r) {
            rows += QStringLiteral("<row r=\"%1\">").arg(r);
            for (int c = 0; c < 100; ++c) rows += QStringLiteral("<c r=\"%1\"><v>%2</v></c>").arg(jp::office::sheet::cellName(quint32(r - 1), quint32(c))).arg(r * 100 + c);
            rows += QStringLiteral("</row>");
        }
        const SheetPictureResult r = paintSheetPicture(book(rows), request(160, 120));
        QVERIFY2(r.refusal.isEmpty(), qPrintable(r.refusal));
        QVERIFY(r.stats.cellsLooked > 0);
        QVERIFY2(r.stats.cellsLooked < 8000, qPrintable(QString::number(r.stats.cellsLooked)));   // (of 20,000 cells)
        QVERIFY(r.stats.rowsVisited <= 70 && r.stats.colsVisited <= 30);   // (the rows and columns the picture has room for at the grid's smallest zoom)
        QVERIFY(r.stats.textRuns < 2000);
        QVERIFY(!r.stats.truncated);
        QVERIFY(r.drawn.row2 < 199 && r.drawn.col2 < 99);
    }

    void aSheetNeverDrawsLargerThanItsNaturalSize()
    {
        const QByteArray bytes = book(QStringLiteral("<row r=\"1\"><c r=\"A1\" s=\"1\"/><c r=\"B1\" s=\"4\"/></row><row r=\"2\"><c r=\"A2\"/><c r=\"B2\"/></row>"));
        const QColor red(255, 0, 0);
        const SheetPictureResult small = paintSheetPicture(bytes, request(200, 100));
        const SheetPictureResult large = paintSheetPicture(bytes, request(800, 400));
        const SheetPictureResult tiny = paintSheetPicture(bytes, request(60, 30));
        QVERIFY2(small.refusal.isEmpty() && large.refusal.isEmpty() && tiny.refusal.isEmpty(), qPrintable(small.refusal + large.refusal + tiny.refusal));
        const int w = runOf(small.image, 0, 5, red), h = runOf(small.image, 5, 0, red, false);
        QVERIFY(w > 20 && h > 8);
        // (a frame four times as wide and as tall shows the cell at the same size, from the top left)
        QCOMPARE(runOf(large.image, 0, 5, red), w);
        QCOMPARE(runOf(large.image, 5, 0, red, false), h);
        // (a sheet larger than the frame is scaled down as a whole: both columns fit in 60 pixels)
        const int t = runOf(tiny.image, 0, 2, red);
        QVERIFY(t > 0 && t < w);
        QCOMPARE(tiny.image.pixelColor(60 - 4, 2), QColor(0, 0, 255));   // (the second column is in the frame, to its right edge)
    }

    void theRestOfTheFrameShowsTheSheetsOwnEmptyCells()
    {
        const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\" s=\"1\"/></row>");
        const QColor red(255, 0, 0), white(255, 255, 255);
        const SheetPictureResult on = paintSheetPicture(book(rows), request(400, 200));
        const SheetPictureResult off = paintSheetPicture(book(rows, QString(), QStringLiteral("<sheetViews><sheetView showGridLines=\"0\" workbookViewId=\"0\"/></sheetViews>")), request(400, 200));
        QVERIFY2(on.refusal.isEmpty() && off.refusal.isEmpty(), qPrintable(on.refusal + off.refusal));
        const int w = runOf(on.image, 0, 5, red), h = runOf(on.image, 5, 0, red, false);
        QVERIFY(w > 20 && h > 8);
        // (gridlines on: the lines run on past the one cell at the cell's own spacing, down the whole frame and across it)
        // (the first line is at the red cell's edge; the lines after it are at one spacing, as far as the frame goes, across and down)
        QList<int> xs, ys;
        for (int x = 0; x < 400; ++x) if (on.image.pixelColor(x, h + 20) != white) xs << x;
        for (int y = 0; y < 200; ++y) if (on.image.pixelColor(w + 20, y) != white) ys << y;
        QVERIFY2(xs.size() >= 3 && ys.size() >= 3, qPrintable(QString::number(xs.size()) + " " + QString::number(ys.size())));
        QCOMPARE(xs.first(), w - 1);   // (the line is the last pixel of the cell)
        QCOMPARE(ys.first(), h - 1);
        for (int i = 2; i < xs.size(); ++i) QCOMPARE(xs[i] - xs[i - 1], xs[1] - xs[0]);
        for (int i = 2; i < ys.size(); ++i) QCOMPARE(ys[i] - ys[i - 1], ys[1] - ys[0]);
        QVERIFY(xs.last() > 400 - (xs[1] - xs[0]) - 1 && ys.last() > 200 - (ys[1] - ys[0]) - 1);   // (the last cell that fits is drawn)
        QCOMPARE(on.image.pixelColor(w + 1 + w / 2, h + 1 + h / 2), white);
        // (gridlines off: the sheet's own setting: white all the way, but the cell)
        QCOMPARE(off.image.pixelColor(w, h + 20), white);
        QCOMPARE(off.image.pixelColor(2 * w + 1, 5), white);
        QCOMPARE(runOf(off.image, 0, 5, red), w);
    }

    void anEmptySheetIsAnEmptyGridAndNotOneGiantCell()
    {
        const SheetPictureResult r = paintSheetPicture(book(QString()), request(400, 200));
        QVERIFY2(r.refusal.isEmpty(), qPrintable(r.refusal));
        const QColor white(255, 255, 255);
        // (a line at the cell's right edge in the first row, and lines again beyond it: many cells, not one)
        int lines = 0;
        for (int x = 0; x < 400; ++x) lines += r.image.pixelColor(x, 5) != white;
        QVERIFY2(lines >= 5, qPrintable(QString::number(lines)));
        int across = 0;
        for (int y = 0; y < 200; ++y) across += r.image.pixelColor(5, y) != white;
        QVERIFY2(across >= 5, qPrintable(QString::number(across)));
    }

    void theActiveSheetIsTheOneDrawn()
    {
        // (two sheets: the second is the active one, and it has the red cell)
        const QByteArray first = sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\" s=\"4\"/></row>"));
        const QByteArray second = sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\" s=\"1\"/></row>"));
        const QByteArray bytes = sheettest::buildXlsx({first, second}, QByteArray(), QString(), QString(), picStyles(), QStringList(), QString(), QByteArray(),
                                                      QStringLiteral("<workbookView activeTab=\"1\"/>"));
        const SheetPictureResult r = paintSheetPicture(bytes, request(200, 100));
        QVERIFY2(r.refusal.isEmpty(), qPrintable(r.refusal));
        QCOMPARE(r.image.pixelColor(10, 5), QColor(255, 0, 0));
    }

    void theStandInOfARefusedWorkbookShowsTheActiveSheetToo()
    {
        // (two sheets: the first holds one cell, the active second holds more cells than a picture takes, so the painter refuses and the plain stand-in is drawn)
        QString cells;
        for (int r = 1; r <= 150; ++r) {
            cells += QStringLiteral("<row r=\"%1\">").arg(r);
            for (int c = 0; c < 140; ++c) cells += QStringLiteral("<c r=\"%1\"><v>1</v></c>").arg(jp::office::sheet::cellName(quint32(r - 1), quint32(c)));
            cells += QStringLiteral("</row>");
        }
        const QByteArray bytes = sheettest::buildXlsx({sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>7</v></c></row>")), sheettest::worksheet(cells)}, QByteArray(), QString(), QString(),
                                                      picStyles(), QStringList(), QString(), QByteArray(), QStringLiteral("<workbookView activeTab=\"1\"/>"));
        QVERIFY(paintSheetPicture(bytes, request(200, 100)).image.isNull());
        jp::objects::Grid first;
        QVERIFY(jp::objects::readRange(bytes, QString(), &first, nullptr));   // (the first sheet's cells)
        QCOMPARE(first.size(), 1);
        const QImage standIn = jp::objects::sheetPicture(bytes, 2540000, 1270000, 1);
        QVERIFY(!standIn.isNull());
        QVERIFY(standIn != jp::objects::plainSheetPicture(first, 2540000, 1270000, 1));   // (it is not the first sheet's)
    }

    void aWorkbookOverACapIsRefusedInWords_data()
    {
        QTest::addColumn<QByteArray>("bytes");
        QTest::addColumn<QString>("sentence");
        // one row for each cap of the in-thread mode that the picture goes through
        QString cells;
        for (int r = 1; r <= 150; ++r) {
            cells += QStringLiteral("<row r=\"%1\">").arg(r);
            for (int c = 0; c < 140; ++c) cells += QStringLiteral("<c r=\"%1\"><v>1</v></c>").arg(jp::office::sheet::cellName(quint32(r - 1), quint32(c)));
            cells += QStringLiteral("</row>");
        }
        QTest::newRow("cells") << book(cells) << QStringLiteral("cells");
        QString formulas;   // (5,001 formulas in 5,001 cells: the cells are well under their cap)
        for (int r = 1; r <= 51; ++r) {
            formulas += QStringLiteral("<row r=\"%1\">").arg(r);
            for (int c = 0; c < 100 && (r - 1) * 100 + c < 5001; ++c) formulas += QStringLiteral("<c r=\"%1\"><f>1+1</f></c>").arg(jp::office::sheet::cellName(quint32(r - 1), quint32(c)));
            formulas += QStringLiteral("</row>");
        }
        QTest::newRow("formulas") << book(formulas) << QStringLiteral("formulas");
        const QString tableXml = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<table xmlns=\"%1\" id=\"1\" name=\"Long\" displayName=\"Long\" ref=\"A1:A30000\" totalsRowShown=\"0\">"
                                                "<tableColumns count=\"1\"><tableColumn id=\"1\" name=\"Item\"/></tableColumns></table>").arg(sheettest::kMainNs);
        QTest::newRow("table rows") << sheettest::withTables(book(QStringLiteral("<row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><is><t>Item</t></is></c></row>")), {tableXml}) << QStringLiteral("table");
        // a package of more than 4 MB (noise, which does not deflate)
        QByteArray noise(int((4 << 20) + 4096), 0);
        QRandomGenerator rng(11);
        rng.fillRange(reinterpret_cast<quint32 *>(noise.data()), noise.size() / 4);
        QTest::newRow("package bytes") << sheettest::withParts(book(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>")),
                                                                {{QStringLiteral("xl/noise.bin"), noise, QStringLiteral("application/octet-stream"), -1, QString(), QString(), QString()}})
                                         << QStringLiteral("too large");
        // a package that is small and inflates to 40 MB in one part
        QTest::newRow("inflated bytes") << sheettest::withParts(book(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>")),
                                                                 {{QStringLiteral("xl/padding.xml"), QByteArray(40 << 20, '\0'), QStringLiteral("application/xml"), -1, QString(), QString(), QString()}})
                                          << QString();
        QVector<QByteArray> sheets;
        for (int i = 0; i < 33; ++i) sheets.push_back(sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>")));
        QTest::newRow("sheets") << sheettest::buildXlsx(sheets, QByteArray(), QString(), QString(), picStyles()) << QString();
    }

    void aWorkbookOverACapIsRefusedInWords()
    {
        QFETCH(QByteArray, bytes);
        QFETCH(QString, sentence);
        const SheetPictureResult r = paintSheetPicture(bytes, request(200, 100));
        QVERIFY(r.image.isNull());
        QVERIFY(!r.refusal.isEmpty());
        if (!sentence.isEmpty()) QVERIFY2(r.refusal.contains(sentence), qPrintable(r.refusal));
    }

    // Pictures for a person to look at: set JO_PICTURE_SHOT_DIR to a folder (otherwise skipped). Each workbook is drawn by the painter and, beside it, as a rough grey table in the spirit of the plain stand-in (not that function's own output).
    void picturesToLookAt()
    {
        const QString dir = qEnvironmentVariable("JO_PICTURE_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JO_PICTURE_SHOT_DIR is not set");
        const QString fonts = QStringLiteral(
            "<fonts count=\"4\"><font><sz val=\"11\"/><name val=\"Arial\"/></font><font><b/><sz val=\"11\"/><color rgb=\"FFFFFFFF\"/><name val=\"Arial\"/></font>"
            "<font><b/><sz val=\"18\"/><color rgb=\"FF1F3864\"/><name val=\"Georgia\"/></font><font><i/><sz val=\"11\"/><color rgb=\"FF7F7F7F\"/><name val=\"Arial\"/></font></fonts>"
            "<fills count=\"5\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill>"
            "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FF2F5597\"/><bgColor indexed=\"64\"/></patternFill></fill>"
            "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FFDDEBF7\"/><bgColor indexed=\"64\"/></patternFill></fill>"
            "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FFFFE699\"/><bgColor indexed=\"64\"/></patternFill></fill></fills>"
            "<borders count=\"2\"><border/><border><left style=\"thin\"><color rgb=\"FF000000\"/></left><right style=\"thin\"><color rgb=\"FF000000\"/></right>"
            "<top style=\"thin\"><color rgb=\"FF000000\"/></top><bottom style=\"double\"><color rgb=\"FFC00000\"/></bottom></border></borders>");
        // 0 plain; 1 header (white bold on blue, centered); 2 title; 3 money; 4 percent; 5 date; 6 band fill; 7 boxed; 8 note; 9 yellow money, boxed
        const QString xfs = QStringLiteral(
            "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/>"
            "<xf numFmtId=\"0\" fontId=\"1\" fillId=\"2\" borderId=\"0\" applyFont=\"1\" applyFill=\"1\" applyAlignment=\"1\"><alignment horizontal=\"center\"/></xf>"
            "<xf numFmtId=\"0\" fontId=\"2\" fillId=\"0\" borderId=\"0\" applyFont=\"1\" applyAlignment=\"1\"><alignment horizontal=\"center\" vertical=\"center\"/></xf>"
            "<xf numFmtId=\"164\" fontId=\"0\" fillId=\"0\" borderId=\"0\" applyNumberFormat=\"1\"/>"
            "<xf numFmtId=\"10\" fontId=\"0\" fillId=\"0\" borderId=\"0\" applyNumberFormat=\"1\"/>"
            "<xf numFmtId=\"14\" fontId=\"0\" fillId=\"0\" borderId=\"0\" applyNumberFormat=\"1\"/>"
            "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"3\" borderId=\"0\" applyFill=\"1\"/>"
            "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"1\" applyBorder=\"1\"/>"
            "<xf numFmtId=\"0\" fontId=\"3\" fillId=\"0\" borderId=\"0\" applyFont=\"1\"/>"
            "<xf numFmtId=\"164\" fontId=\"0\" fillId=\"4\" borderId=\"1\" applyNumberFormat=\"1\" applyFill=\"1\" applyBorder=\"1\"/>");
        const QByteArray styles = sheettest::stylesXml(QStringLiteral("<numFmt numFmtId=\"164\" formatCode=\"&quot;$&quot;#,##0.00\"/>"), xfs, fonts);
        auto cell = [](const QString &ref, int s, const QString &v, bool text = false) {
            return text ? QStringLiteral("<c r=\"%1\" s=\"%2\" t=\"inlineStr\"><is><t>%3</t></is></c>").arg(ref).arg(s).arg(v) : QStringLiteral("<c r=\"%1\" s=\"%2\"><v>%3</v></c>").arg(ref).arg(s).arg(v);
        };
        auto make = [&](const QString &rows, const QString &after = QString(), const QString &head = QString()) {
            return sheettest::buildXlsx({sheettest::worksheet(rows, after, head)}, QByteArray(), QString(), QString(), styles);
        };
        QList<QPair<QString, QByteArray>> books;
        // 1 a budget: header row, money, a total made by a formula
        {
            QString rows = QStringLiteral("<row r=\"1\">") + cell("A1", 1, "Item", true) + cell("B1", 1, "Q1", true) + cell("C1", 1, "Q2", true) + cell("D1", 1, "Total", true) + QStringLiteral("</row>");
            const char *names[] = {"Rent", "Supplies", "Travel", "Software"};
            for (int i = 0; i < 4; ++i) {
                const int r = i + 2;
                rows += QStringLiteral("<row r=\"%1\">").arg(r) + cell(QStringLiteral("A%1").arg(r), i % 2 ? 6 : 0, names[i], true) + cell(QStringLiteral("B%1").arg(r), 3, QString::number(1200.5 * (i + 1)))
                        + cell(QStringLiteral("C%1").arg(r), 3, QString::number(980.25 + 310 * i))
                        + QStringLiteral("<c r=\"D%1\" s=\"3\"><f>B%1+C%1</f><v>0</v></c></row>").arg(r);
            }
            rows += QStringLiteral("<row r=\"6\">") + cell("A6", 7, "Sum", true) + QStringLiteral("<c r=\"B6\" s=\"9\"><f>SUM(B2:B5)</f><v>0</v></c><c r=\"C6\" s=\"9\"><f>SUM(C2:C5)</f><v>0</v></c><c r=\"D6\" s=\"9\"><f>SUM(D2:D5)</f><v>0</v></c></row>");
            books << qMakePair(QStringLiteral("budget"), make(rows, QString(), QStringLiteral("<cols><col min=\"1\" max=\"1\" width=\"14\" customWidth=\"1\"/><col min=\"2\" max=\"4\" width=\"16\" customWidth=\"1\"/></cols>")));
        }
        // 2 a banner merged over four columns, then a small table
        {
            QString rows = QStringLiteral("<row r=\"1\" ht=\"36\" customHeight=\"1\">") + cell("A1", 2, "Quarterly results", true) + QStringLiteral("<c r=\"B1\" s=\"2\"/><c r=\"C1\" s=\"2\"/><c r=\"D1\" s=\"2\"/></row>");
            rows += QStringLiteral("<row r=\"2\">") + cell("A2", 8, "All figures in dollars", true) + QStringLiteral("</row><row r=\"3\">") + cell("A3", 1, "Region", true) + cell("B3", 1, "Sales", true) + cell("C3", 1, "Growth", true) + cell("D3", 1, "Since", true) + QStringLiteral("</row>");
            for (int i = 0; i < 3; ++i) rows += QStringLiteral("<row r=\"%1\">").arg(4 + i) + cell(QStringLiteral("A%1").arg(4 + i), 0, i == 0 ? "North" : i == 1 ? "South" : "West", true) + cell(QStringLiteral("B%1").arg(4 + i), 3, QString::number(45000 + 7300 * i)) + cell(QStringLiteral("C%1").arg(4 + i), 4, QString::number(0.05 + 0.03 * i)) + cell(QStringLiteral("D%1").arg(4 + i), 5, QString::number(44197 + 90 * i)) + QStringLiteral("</row>");
            books << qMakePair(QStringLiteral("banner"), make(rows, QStringLiteral("<mergeCells count=\"1\"><mergeCell ref=\"A1:D1\"/></mergeCells>"), QStringLiteral("<cols><col min=\"1\" max=\"1\" width=\"18\" customWidth=\"1\"/><col min=\"2\" max=\"4\" width=\"13\" customWidth=\"1\"/></cols>")));
        }
        // 3 gridlines off, long text in a wide column, a tall row
        {
            QString rows = QStringLiteral("<row r=\"1\">") + cell("A1", 1, "Notes", true) + cell("B1", 1, "Owner", true) + QStringLiteral("</row><row r=\"2\" ht=\"48\" customHeight=\"1\">")
                           + cell("A2", 0, "Order the new chairs before the move and confirm delivery", true) + cell("B2", 6, "Dana", true) + QStringLiteral("</row><row r=\"3\">") + cell("A3", 8, "Call the landlord", true) + cell("B3", 6, "Lee", true) + QStringLiteral("</row>");
            books << qMakePair(QStringLiteral("notes-nogrid"), make(rows, QString(), QStringLiteral("<sheetViews><sheetView showGridLines=\"0\" workbookViewId=\"0\"/></sheetViews><cols><col min=\"1\" max=\"1\" width=\"44\" customWidth=\"1\"/><col min=\"2\" max=\"2\" width=\"12\" customWidth=\"1\"/></cols>")));
        }
        // 4 a 12 by 6 table of numbers, boxed cells down the diagonal
        {
            QString rows;
            for (int r = 1; r <= 12; ++r) {
                rows += QStringLiteral("<row r=\"%1\">").arg(r);
                for (int c = 0; c < 6; ++c) rows += cell(jp::office::sheet::cellName(quint32(r - 1), quint32(c)), r == c + 1 ? 7 : (r % 2 ? 6 : 0), QString::number(r * 10 + c));
                rows += QStringLiteral("</row>");
            }
            books << qMakePair(QStringLiteral("table"), make(rows));
        }
        // 5 errors, booleans, and text that spills
        {
            QString rows = QStringLiteral("<row r=\"1\">") + cell("A1", 0, "This sentence is longer than its cell and runs into the empty ones beside it", true) + QStringLiteral("</row><row r=\"2\"><c r=\"A2\"><f>1/0</f><v>0</v></c><c r=\"B2\" t=\"b\"><v>1</v></c><c r=\"C2\"><f>SQRT(16)</f><v>0</v></c><c r=\"D2\" s=\"4\"><f>1/3</f><v>0</v></c></row>");
            books << qMakePair(QStringLiteral("spill-errors"), make(rows, QString(), QStringLiteral("<cols><col min=\"1\" max=\"4\" width=\"14\" customWidth=\"1\"/></cols>")));
        }
        // 6 a small timetable of fills only
        {
            QString rows;
            for (int r = 1; r <= 5; ++r) {
                rows += QStringLiteral("<row r=\"%1\">").arg(r);
                for (int c = 0; c < 7; ++c) rows += QStringLiteral("<c r=\"%1\" s=\"%2\"/>").arg(jp::office::sheet::cellName(quint32(r - 1), quint32(c))).arg(((r * 3 + c * 5) % 4 == 0) ? 9 : ((r + c) % 3 == 0 ? 6 : (c == 0 ? 1 : 0)));
                rows += QStringLiteral("</row>");
            }
            books << qMakePair(QStringLiteral("fills"), make(rows));
        }
        // an empty sheet and a sheet of two cells, in a large frame
        books << qMakePair(QStringLiteral("empty-large"), make(QString()));
        books << qMakePair(QStringLiteral("two-cells-large"), make(cell("A1", 1, "Name", true) .prepend(QStringLiteral("<row r=\"1\">")) + cell("B1", 6, "7") + QStringLiteral("</row>")));
        QDir().mkpath(dir);
        for (const auto &b : books) {
            const bool large = b.first.endsWith(QLatin1String("-large"));
            const SheetPictureResult r = paintSheetPicture(b.second, large ? request(900, 500, 1) : request(480, 240, 1));
            QVERIFY2(r.refusal.isEmpty(), qPrintable(b.first + ": " + r.refusal));
            QVERIFY(r.image.save(dir + QLatin1Char('/') + b.first + QStringLiteral("-new.png")));
            // (a rough grey table to compare with: every cell the same size, a hairline between; drawn here, not by the stand-in's own function)
            QImage grey(480, 240, QImage::Format_ARGB32_Premultiplied);
            grey.fill(Qt::white);
            QPainter p(&grey);
            p.setPen(QColor(0xD0, 0xD0, 0xD0));
            const int cols = 6, rowsN = 6;
            for (int i = 0; i < rowsN; ++i)
                for (int j = 0; j < cols; ++j) p.drawRect(j * 480 / cols, i * 240 / rowsN, 480 / cols, 240 / rowsN);
            p.end();
            QVERIFY(grey.save(dir + QLatin1Char('/') + b.first + QStringLiteral("-old.png")));
        }
    }

    void hostileBytesAreRefused()
    {
        QVERIFY(!paintSheetPicture(QByteArray("not a package at all"), request(100, 100)).refusal.isEmpty());
        QVERIFY(paintSheetPicture(QByteArray(), request(100, 100)).image.isNull());
        // a workbook that is small and inflates to 40 MB in one part (past the 32 MB the mode allows)
        const QByteArray bomb = sheettest::withParts(book(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>")),
                                                     {{QStringLiteral("xl/padding.xml"), QByteArray(40 << 20, '\0'), QStringLiteral("application/xml"), -1, QString(), QString(), QString()}});
        QVERIFY(bomb.size() < (1 << 20));
        const SheetPictureResult r = paintSheetPicture(bomb, request(100, 100));
        QVERIFY(r.image.isNull());
        QVERIFY(!r.refusal.isEmpty());
    }
};

JP_TEST_CLASS(SheetPictureTests)
#include "tst_sheet_picture.moc"
