// The true picture of a worksheet (libs/shell/sheetedit/sheetpicture.h): a workbook's bytes painted by the grid's own painter into an image. The checks are on the size, on flat colors at places,
// on pictures compared with pictures the same painter makes of the text the cell should show, and on the counted work of the painter, never on the shape of a letter.
#include "core/fonts.h"
#include "sheethelpers.h"

#include "sheet/cellref.h"
#include "sheetedit/sheetpicture.h"

#include <QDir>
#include <QImage>
#include <QPainter>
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

QByteArray book(const QString &rows, const QString &after = QString())
{
    return sheettest::buildXlsx({sheettest::worksheet(rows, after)}, QByteArray(), QString(), QString(), picStyles());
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
        QCOMPARE(r.image.pixelColor(50, 25).name(), QStringLiteral("#ff0000"));
        QCOMPARE(r.image.pixelColor(150, 25).name(), QStringLiteral("#0000ff"));
        QCOMPARE(r.image.pixelColor(50, 75).name(), QStringLiteral("#ffffff"));
    }

    void aMergedCellsFillSpansItsRange()
    {
        const QByteArray bytes = book(QStringLiteral("<row r=\"1\"><c r=\"A1\" s=\"1\"/><c r=\"B1\" s=\"1\"/><c r=\"C1\"/></row><row r=\"2\"><c r=\"A2\" s=\"1\"/><c r=\"B2\" s=\"1\"/><c r=\"C2\"/></row>"),
                                      QStringLiteral("<mergeCells count=\"1\"><mergeCell ref=\"A1:B2\"/></mergeCells>"));
        const SheetPictureResult r = paintSheetPicture(bytes, rangeRequest(300, 100, 0, 0, 1, 2));
        QVERIFY2(r.refusal.isEmpty(), qPrintable(r.refusal));
        // (the merged range is two thirds of the width: its middle is the line between A and B, and both sides of that line are red)
        QCOMPARE(r.image.pixelColor(100, 50).name(), QStringLiteral("#ff0000"));
        QCOMPARE(r.image.pixelColor(60, 45).name(), QStringLiteral("#ff0000"));
        QCOMPARE(r.image.pixelColor(140, 30).name(), QStringLiteral("#ff0000"));
        QCOMPARE(r.image.pixelColor(250, 50).name(), QStringLiteral("#ffffff"));
        QCOMPARE(r.stats.mergesDrawn, qint64(1));
    }

    void aNumberFormatShowsAsTheTextItMakes()
    {
        const SheetPictureRequest asked = request(200, 40);
        const QImage formatted = paintSheetPicture(book(QStringLiteral("<row r=\"1\"><c r=\"A1\" s=\"2\"><v>1234.5</v></c></row>")), asked).image;
        // (the text the format makes, in a cell aligned as a number is)
        const QImage text = paintSheetPicture(book(QStringLiteral("<row r=\"1\"><c r=\"A1\" s=\"3\" t=\"inlineStr\"><is><t>1,234.50</t></is></c></row>")), asked).image;
        const QImage plain = paintSheetPicture(book(QStringLiteral("<row r=\"1\"><c r=\"A1\" s=\"3\"><v>1234.5</v></c></row>")), asked).image;
        QVERIFY(!formatted.isNull() && !text.isNull() && !plain.isNull());
        QVERIFY(formatted == text);
        QVERIFY(formatted != plain);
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

    void aWorkbookOverTheCapsIsRefusedInWords()
    {
        QString rows;
        for (int r = 1; r <= 150; ++r) {
            rows += QStringLiteral("<row r=\"%1\">").arg(r);
            for (int c = 0; c < 140; ++c) rows += QStringLiteral("<c r=\"%1\"><v>1</v></c>").arg(jp::office::sheet::cellName(quint32(r - 1), quint32(c)));
            rows += QStringLiteral("</row>");
        }
        const SheetPictureResult r = paintSheetPicture(book(rows), request(200, 100));
        QVERIFY(r.image.isNull());
        QVERIFY(!r.refusal.isEmpty());
    }

    // Pictures for a person to look at: set JO_PICTURE_SHOT_DIR to a folder (otherwise skipped). Each workbook is drawn by the painter and, beside it, as the plain grey table the page showed before.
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
            books << qMakePair(QStringLiteral("budget"), make(rows));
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
            books << qMakePair(QStringLiteral("spill-errors"), make(rows));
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
        QDir().mkpath(dir);
        for (const auto &b : books) {
            const SheetPictureResult r = paintSheetPicture(b.second, request(480, 240, 1));
            QVERIFY2(r.refusal.isEmpty(), qPrintable(b.first + ": " + r.refusal));
            QVERIFY(r.image.save(dir + QLatin1Char('/') + b.first + QStringLiteral("-new.png")));
            // (the grey table it replaces: every cell the same size, plain text, a hairline between)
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
