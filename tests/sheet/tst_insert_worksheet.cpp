// Tests of the worksheet objects Insert > Worksheet makes (libs/shell/app/objects.h blankSheetObject, rangeObjectFromBook; libs/office/sheet/rangebook.h) and of the styles part they need: a workbook
// made here or by another program with none can still be formatted in a visit, and what is typed or applied is kept by the save. The apps' own insert, save, and reopen are in their object tests.
#include "sheethelpers.h"
#include "../localepin.h"

#include "app/objects.h"
#include "app/pagesheetedit.h"
#include "app/worksheetgrid.h"
#include "core/fonts.h"
#include "grid/gridview.h"
#include "io/zip.h"
#include "ole/embedobj.h"
#include "office/package.h"
#include "sheet/blankbook.h"
#include "sheet/cellref.h"
#include "sheet/rangebook.h"
#include "sheetedit/editsession.h"
#include "sheetedit/loader.h"
#include "sheetedit/sheetpane.h"
#include "sheetedit/sheetpicture.h"
#include "sheet/xlsxsave.h"
#include "../pagesheethelpers.h"

#include <cmath>
#include <QApplication>
#include <QDir>
#include <QRegularExpression>
#include <QSet>
#include <QSignalSpy>
#include <QTest>

using namespace jp;
using jp::crunch::SheetPane;
using namespace jp::office::sheet;

namespace {

constexpr qint64 kW = 3 * 914400, kH = 2 * 914400;

struct Host {
    QWidget w;
    Host()
    {
        w.resize(900, 700);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
    }
};

void select(SheetPane *p, const QString &ref)
{
    quint32 r = 0, c = 0;
    parseCellRef(ref, &r, &c);
    p->view()->selectCell(r, c);
}

void typeCell(SheetPane *p, const QString &ref, const QString &text)
{
    select(p, ref);
    QTest::keyClick(p->view(), text.at(0).toLatin1());
    if (text.size() > 1) QTest::keyClicks(p->editor(), text.mid(1));
    QTest::keyClick(p->editor(), Qt::Key_Return);
}

QString shownAt(SheetPane &p, const QString &ref)
{
    quint32 r = 0, c = 0;
    parseCellRef(ref, &r, &c);
    const std::optional<grid::Cell> cell = p.view()->sheet().cellAt(r, c);
    return cell ? p.view()->sheet().textOf(r, c, *cell) : QString();
}

CellRange one(const QString &ref)
{
    CellRange r;
    parseCellRef(ref, &r.row1, &r.col1);
    r.row2 = r.row1;
    r.col2 = r.col1;
    r.valid = true;
    return r;
}

// Applies a change to a cell as the window's commands do, through the session.
void format(SheetPane *p, const QString &ref, const FormatChange &change)
{
    const auto out = p->session()->formatCells(p->controller()->sheet(), one(ref), change, QStringLiteral("Format"));
    QVERIFY2(out.ok, qPrintable(out.problem));
}

bool matches(SheetPane *p, const QString &ref, const FormatChange &want)
{
    const CellRange r = one(ref);
    return p->session()->cellFormatMatches(p->controller()->sheet(), r.row1, r.col1, want);
}

// Does the visit's work on a workbook (a number, a formula, a percent, and bold) and gives back what the save kept.
PageSheetEdit::Result visitAndFormat(const QByteArray &book, bool *started = nullptr, qint64 widthEmu = kW, qint64 heightEmu = kH)
{
    Host host;
    PageSheetEdit e;
    QString why;
    const bool began = e.begin(&host.w, book, widthEmu, heightEmu, {QRect(10, 60, 450, 250), 1}, &why);
    if (started) *started = began;
    if (!began) return {};
    QSignalSpy done(&e, &PageSheetEdit::finished);
    typeCell(e.pane(), QStringLiteral("A1"), QStringLiteral("40"));
    typeCell(e.pane(), QStringLiteral("A2"), QStringLiteral("=A1+2"));
    typeCell(e.pane(), QStringLiteral("A3"), QStringLiteral("50%"));
    FormatChange bold;
    bold.bold = true;
    format(e.pane(), QStringLiteral("B1"), bold);
    typeCell(e.pane(), QStringLiteral("B1"), QStringLiteral("big"));
    e.end();
    if (done.isEmpty()) return {};
    return done.at(0).at(0).value<PageSheetEdit::Result>();
}

// What a reopened visit shows of the kept bytes.
struct Reopened {
    QString a1, a2, a3, b1;
    bool bold = false, percent = false;
    bool opened = false;
};

Reopened reopen(const QByteArray &bytes)
{
    Reopened r;
    Host host;
    PageSheetEdit e;
    r.opened = e.begin(&host.w, bytes, kW, kH, {QRect(10, 60, 450, 250), 1});
    if (!r.opened) return r;
    r.a1 = shownAt(*e.pane(), QStringLiteral("A1"));
    r.a2 = shownAt(*e.pane(), QStringLiteral("A2"));
    r.a3 = shownAt(*e.pane(), QStringLiteral("A3"));
    r.b1 = shownAt(*e.pane(), QStringLiteral("B1"));
    FormatChange bold;
    bold.bold = true;
    r.bold = matches(e.pane(), QStringLiteral("B1"), bold);
    FormatChange pct;
    pct.numberFormat = QStringLiteral("0%");
    r.percent = matches(e.pane(), QStringLiteral("A3"), pct);
    return r;
}

QMap<QString, QByteArray> partsOf(const QByteArray &bytes)
{
    QMap<QString, QByteArray> parts;
    jp::readZip(bytes, parts);
    return parts;
}

// A workbook with one number and no styles part (as another program, or an older file of ours, can leave it).
QByteArray bookWithoutStyles()
{
    QMap<QString, QByteArray> parts = partsOf(sheettest::buildXlsx({sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"C1\"><v>5</v></c></row>"))}));
    parts.remove(QStringLiteral("xl/styles.xml"));
    parts[QStringLiteral("[Content_Types].xml")].replace("<Override PartName=\"/xl/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml\"/>", "");
    QByteArray rels = parts.value(QStringLiteral("xl/_rels/workbook.xml.rels"));
    if (rels.contains("/styles\"")) {
        const int start = rels.lastIndexOf("<Relationship ", rels.indexOf("/styles\""));
        const int end = rels.indexOf("/>", start) + 2;
        rels.remove(start, end - start);
    }
    parts[QStringLiteral("xl/_rels/workbook.xml.rels")] = rels;
    jp::ZipWriter z;
    for (auto it = parts.begin(); it != parts.end(); ++it) z.add(it.key(), it.value(), true);
    return z.finish();
}

// The cells a package's workbook says its frame shows (invalid when it names none that can be used).
CellRange visibleAreaOf(const QByteArray &bytes)
{
    office::Package package;
    Workbook book;
    QString why;
    if (!package.readLazy(bytes, &why) || !book.open(package, &why)) return CellRange();
    return book.info().visibleArea;
}

// The package with its workbook part's visible-area entry replaced (a null `ref` takes it out).
QByteArray withVisibleRef(const QByteArray &bytes, const QString &ref)
{
    QMap<QString, QByteArray> parts = partsOf(bytes);
    QByteArray workbook = parts.value(QStringLiteral("xl/workbook.xml"));
    const qsizetype at = workbook.indexOf("<oleSize");
    if (at >= 0) workbook.remove(at, workbook.indexOf("/>", at) + 2 - at);
    if (!ref.isNull()) workbook.replace("</workbook>", "<oleSize ref=\"" + ref.toUtf8() + "\"/></workbook>");
    parts[QStringLiteral("xl/workbook.xml")] = workbook;
    jp::ZipWriter z;
    for (auto it = parts.begin(); it != parts.end(); ++it) z.add(it.key(), it.value(), true);
    return z.finish();
}

} // namespace

Q_DECLARE_METATYPE(jp::PageSheetEdit::Result)

class InsertWorksheetTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void initTestCase()
    {
        qRegisterMetaType<jp::PageSheetEdit::Result>();
        jp::initCore();
    }

    // The blank worksheet an Insert makes is a whole workbook, with its picture, at the size the picker said.
    void aBlankWorksheetIsAWholeWorkbook()
    {
        QString why;
        const auto object = objects::blankSheetObject(4, 3, &why);
        QVERIFY2(object, qPrintable(why));
        QCOMPARE(object->kind(), office::ole::Kind::Sheet);
        QVERIFY(object->isOurs);
        QVERIFY(!object->previewPng.isEmpty());
        QCOMPARE(object->widthEmu, qint64(4 * 48) * office::ole::kEmuPerPoint);
        QCOMPARE(object->heightEmu, qint64(3 * 15) * office::ole::kEmuPerPoint);
        const QMap<QString, QByteArray> parts = partsOf(object->partBytes);
        QVERIFY(parts.contains(QStringLiteral("xl/styles.xml")));
        QVERIFY(parts.contains(QStringLiteral("xl/workbook.xml")));
    }

    // What the picker says of its size is counted in words: "1 column by 1 row", never "1 columns by 1 rows".
    void thePickerSaysItsSizeInCountedWords()
    {
        WorksheetGrid grid;
        QCOMPARE(grid.description(), QStringLiteral("Worksheet size"));
        QTest::keyClick(&grid, Qt::Key_Right);   // (the first arrow chooses 1 by 1)
        QCOMPARE(grid.description(), QStringLiteral("Worksheet size: 1 column by 1 row"));
        // (the plural wording is the translation's: here the counts and the singular rows are what is checked)
        QTest::keyClick(&grid, Qt::Key_Right);
        QVERIFY(grid.description().startsWith(QLatin1String("Worksheet size: 2 column")));
        QVERIFY(grid.description().endsWith(QLatin1String(" by 1 row")));
        QTest::keyClick(&grid, Qt::Key_Down);
        QVERIFY(grid.description().startsWith(QLatin1String("Worksheet size: 2 column")));
        QVERIFY(grid.description().endsWith(QLatin1String(" by 2 row")) || grid.description().endsWith(QLatin1String(" by 2 rows")));
        QCOMPARE(grid.accessibleName(), grid.description());
    }

    void aBlankWorksheetHasLimits()
    {
        QString why;
        QVERIFY(!objects::blankSheetObject(0, 3, &why));
        QVERIFY(!why.isEmpty());
        why.clear();
        QVERIFY(!objects::blankSheetObject(objects::kMostBlankColumns + 1, 3, &why));
        QVERIFY(why.contains(QString::number(objects::kMostBlankColumns)));
        QVERIFY(!objects::blankSheetObject(3, objects::kMostBlankRows + 1));
        QVERIFY(objects::blankSheetObject(objects::kMostBlankColumns, objects::kMostBlankRows));
        // (the biggest the picker can make is far inside the cells a page's worksheet may hold)
        QVERIFY(qint64(objects::kMostBlankColumns) * objects::kMostBlankRows < crunch::kInThreadMaxCells);
    }

    // The work of a visit on a blank worksheet: a number, a formula, a percent, and bold are all kept and read back.
    void aBlankWorksheetKeepsWhatIsTypedAndFormatted()
    {
        const auto object = objects::blankSheetObject(5, 4);
        QVERIFY(object);
        bool began = false;
        const PageSheetEdit::Result r = visitAndFormat(object->partBytes, &began);
        QVERIFY(began);
        QVERIFY(r.changed);
        QVERIFY(!r.png.isEmpty());
        const Reopened again = reopen(r.bytes);
        QVERIFY(again.opened);
        QCOMPARE(again.a1, QStringLiteral("40"));
        QCOMPARE(again.a2, QStringLiteral("42"));
        QCOMPARE(again.a3, QStringLiteral("50%"));
        QCOMPARE(again.b1, QStringLiteral("big"));
        QVERIFY(again.bold);
        QVERIFY(again.percent);
    }

    // The frame of a worksheet shows exactly the cells picked: drawn at 96 dots to the inch, the picked cells fill it at natural size, and one more column or row does not fit.
    // fails when off: yes (with the frame sized 48 by 15 points to a cell, the picked cells are drawn smaller than natural size and more of the sheet shows)
    void theFrameShowsExactlyTheCellsPicked()
    {
        const int sizes[][2] = {{7, 10}, {3, 5}, {10, 8}, {1, 1}};
        for (const auto &size : sizes) {
            const auto object = jp::objects::blankSheetObject(size[0], size[1]);
            QVERIFY(object);
            jp::crunch::SheetPictureRequest request;
            request.size = QSize(pagesheet::dotsOfEmu(object->widthEmu), pagesheet::dotsOfEmu(object->heightEmu));
            QCOMPARE(object->widthEmu, qint64(size[0]) * 64 * 9525);   // (0.75 point to a dot)
            QCOMPARE(object->heightEmu, qint64(size[1]) * 20 * 9525);
            request.wholeSheetRange = false;
            request.range = jp::grid::GridRange{0, 0, size[1] - 1, size[0] - 1};
            const jp::crunch::SheetPictureResult exact = jp::crunch::paintSheetPicture(object->partBytes, request);
            QVERIFY(!exact.image.isNull());
            QCOMPARE(exact.zoom, 1.0);   // (natural size: the cells fill the frame, none cut and none left over)
            QCOMPARE(request.size.width(), size[0] * 64);
            QCOMPARE(request.size.height(), size[1] * 20);
            request.range = jp::grid::GridRange{0, 0, size[1], size[0]};
            QVERIFY(jp::crunch::paintSheetPicture(object->partBytes, request).zoom < 1.0);
        }
    }

    // A workbook with no styles part (from another program, or an older file) gets one when a visit first needs a format: nothing is "cannot be formatted", and nothing is dropped.
    void aWorkbookWithNoStylesPartIsGivenOne()
    {
        const QByteArray old = bookWithoutStyles();
        QVERIFY(!partsOf(old).contains(QStringLiteral("xl/styles.xml")));
        const PageSheetEdit::Result r = visitAndFormat(old);
        QVERIFY(r.changed);
        const QMap<QString, QByteArray> parts = partsOf(r.bytes);
        QVERIFY(parts.contains(QStringLiteral("xl/styles.xml")));
        QVERIFY(parts.value(QStringLiteral("[Content_Types].xml")).contains("/xl/styles.xml"));
        QVERIFY(parts.value(QStringLiteral("xl/_rels/workbook.xml.rels")).contains("styles.xml"));
        const Reopened again = reopen(r.bytes);
        QVERIFY(again.opened);
        QCOMPARE(again.a3, QStringLiteral("50%"));
        QCOMPARE(again.b1, QStringLiteral("big"));
        QVERIFY(again.bold);
        QVERIFY(again.percent);
    }

    // A workbook with no styles part is read and drawn exactly as it always was (the lists a look is taken from are empty, so the usual font and column width are the ones drawn), and the cells keep a plain look.
    void aWorkbookWithNoStylesPartIsReadAsItAlwaysWas()
    {
        office::Package package;
        Workbook book;
        QString why;
        QVERIFY2(package.readLazy(bookWithoutStyles(), &why) && book.open(package, &why), qPrintable(why));
        QVERIFY(book.stylesPart().isEmpty());
        QVERIFY(book.stylesMissing());
        const Styles &styles = book.styles();
        QVERIFY(styles.fonts.isEmpty());
        QVERIFY(styles.fills.isEmpty());
        QVERIFY(styles.borders.isEmpty());
        QVERIFY(styles.formats.isEmpty());
        QVERIFY(styles.fontNameOf(styles.font(0)) == styles.minorFont);
    }

    // When a format is first needed the part is made with a plain first entry in each list: the font has no name (what was drawn before), cells that were plain stay plain, and the part is the one the file now has.
    void theMadeStylesPartKeepsThePlainLookOfEveryCell()
    {
        const PageSheetEdit::Result r = visitAndFormat(bookWithoutStyles());
        QVERIFY(r.changed);
        const QMap<QString, QByteArray> parts = partsOf(r.bytes);
        const QString styles = QString::fromUtf8(parts.value(QStringLiteral("xl/styles.xml")));
        QVERIFY(!styles.isEmpty());
        const int fonts = styles.indexOf(QLatin1String("<fonts"));
        const QString firstFont = styles.mid(fonts, styles.indexOf(QLatin1String("</font>"), fonts) - fonts);
        QVERIFY2(!firstFont.contains(QLatin1String("<name")), qPrintable(firstFont));
        QVERIFY(styles.contains(QLatin1String("gray125")));   // (the second fill every reader reserves)
        Host host;
        PageSheetEdit e;
        QVERIFY(e.begin(&host.w, r.bytes, kW, kH, {QRect(10, 60, 450, 250), 1}));
        FormatChange bold;
        bold.bold = true;
        QVERIFY(matches(e.pane(), QStringLiteral("B1"), bold));
        QVERIFY(!matches(e.pane(), QStringLiteral("A1"), bold));   // (typed, with no format: the plain look)
        QVERIFY(!matches(e.pane(), QStringLiteral("C1"), bold));   // (the number the file had)
        QCOMPARE(shownAt(*e.pane(), QStringLiteral("C1")), QStringLiteral("5"));
        e.endNow();
    }

    // The same bytes with no format asked for are left as they were: no styles part is made for nothing.
    void noStylesPartIsMadeForNothing()
    {
        const QByteArray old = bookWithoutStyles();
        Host host;
        PageSheetEdit e;
        QVERIFY(e.begin(&host.w, old, kW, kH, {QRect(10, 60, 450, 250), 1}));
        QSignalSpy done(&e, &PageSheetEdit::finished);
        typeCell(e.pane(), QStringLiteral("A1"), QStringLiteral("7"));
        e.end();
        QVERIFY(!done.isEmpty());
        const auto r = done.at(0).at(0).value<PageSheetEdit::Result>();
        QVERIFY(r.changed);
        QVERIFY(!partsOf(r.bytes).contains(QStringLiteral("xl/styles.xml")));
    }

    // A range with its look: each kind of format is in the workbook it makes.
    void aRangeBringsItsFormats()
    {
        RangeBook book;
        auto cell = [&](quint32 row, quint16 col, const QString &text) {
            RangeCell c;
            c.row = row;
            c.col = col;
            c.text = text;
            book.cells.push_back(c);
            return &book.cells.back();
        };
        RangeCell *bold = cell(0, 0, QStringLiteral("Total"));
        bold->styled = true;
        bold->font.name = QStringLiteral("Calibri");
        bold->font.bold = true;
        RangeCell *italic = cell(0, 1, QStringLiteral("note"));
        italic->styled = true;
        italic->font.name = QStringLiteral("Calibri");
        italic->font.italic = true;
        italic->font.color = ColorSpec::fromRgb(0xFF0000);
        RangeCell *filled = cell(1, 0, QStringLiteral("shaded"));
        filled->styled = true;
        filled->font.name = QStringLiteral("Calibri");
        filled->fill.pattern = PatternKind::Solid;
        filled->fill.fg = ColorSpec::fromRgb(0xFFC800);
        RangeCell *boxed = cell(1, 1, QStringLiteral("boxed"));
        boxed->styled = true;
        boxed->font.name = QStringLiteral("Calibri");
        boxed->border.bottom.style = BorderStyle::Thick;
        boxed->border.bottom.color = ColorSpec::fromRgb(0x0000FF);
        RangeCell *pct = cell(2, 0, QString());
        pct->kind = RangeCell::Kind::Number;
        pct->number = 0.25;
        pct->styled = true;
        pct->font.name = QStringLiteral("Calibri");
        pct->numberFormat = QStringLiteral("0.0%");
        book.columnWidths = {20, -1};
        book.rowHeights = {-1, 30, -1};
        CellRange merge;
        merge.row1 = 3;
        merge.col1 = 0;
        merge.row2 = 3;
        merge.col2 = 1;
        merge.valid = true;
        book.merges.push_back(merge);
        cell(3, 0, QStringLiteral("merged"));
        QString why;
        const QByteArray bytes = rangeBookBytes(book, &why);
        QVERIFY2(!bytes.isEmpty(), qPrintable(why));
        const QMap<QString, QByteArray> parts = partsOf(bytes);
        const QByteArray sheet = parts.value(QStringLiteral("xl/worksheets/sheet1.xml"));
        QVERIFY(sheet.contains("<mergeCell ref=\"A4:B4\""));
        QVERIFY(sheet.contains("width=\"20\""));
        QVERIFY(sheet.contains("ht=\"30\""));
        const QByteArray styles = parts.value(QStringLiteral("xl/styles.xml"));
        QVERIFY(styles.contains("<b/>"));
        QVERIFY(styles.contains("<i/>"));
        QVERIFY(styles.contains("FFFF0000"));
        QVERIFY(styles.contains("FFFFC800"));
        QVERIFY(styles.contains("thick"));
        QVERIFY(styles.contains("0.0%"));
        // and a visit over it sees the formats on the cells
        Host host;
        PageSheetEdit e;
        QVERIFY(e.begin(&host.w, bytes, kW, kH, {QRect(10, 60, 450, 250), 1}));
        FormatChange want;
        want.bold = true;
        QVERIFY(matches(e.pane(), QStringLiteral("A1"), want));
        QVERIFY(!matches(e.pane(), QStringLiteral("B1"), want));
        FormatChange it;
        it.italic = true;
        QVERIFY(matches(e.pane(), QStringLiteral("B1"), it));
        FormatChange num;
        num.numberFormat = QStringLiteral("0.0%");
        QVERIFY(matches(e.pane(), QStringLiteral("A3"), num));
        QCOMPARE(shownAt(*e.pane(), QStringLiteral("A3")), QStringLiteral("25.0%"));
        e.endNow();
        // and the picture shows the fill, as a flat color
        crunch::SheetPictureRequest request;
        request.size = QSize(300, 150);
        const crunch::SheetPictureResult picture = crunch::paintSheetPicture(bytes, request);
        QVERIFY2(!picture.image.isNull(), qPrintable(picture.refusal));
        bool found = false;
        for (int y = 0; y < picture.image.height() && !found; ++y)
            for (int x = 0; x < picture.image.width() && !found; ++x) found = picture.image.pixelColor(x, y) == QColor(0xFF, 0xC8, 0x00);
        QVERIFY(found);
    }

    // A range copied in JeffCrunch with a wide column and a tall row (30, 20, and 12 characters; 40, 15, 60, and 15 points) has a frame as large as its cells are drawn: they fill it at natural size, and a frame
    // one pixel narrower or lower is too small (the frame was 1.5 times too large each way). The text of a pasted range (the old way) is the same.
    // fails when off: yes (the frame measured in 48 by 15 points to a cell)
    void aCopiedRangeHasAFrameExactlyItsSize()
    {
        const auto copied = pagesheet::wideTallRangeObject();
        QVERIFY(copied);
        QVERIFY(pagesheet::frameIsExactly(copied->partBytes, copied->widthEmu, copied->heightEmu, 3, 4));
        QCOMPARE(copied->widthEmu, qint64(pagesheet::wideTallFrameEmu().width()));
        QCOMPARE(copied->heightEmu, qint64(pagesheet::wideTallFrameEmu().height()));
        // (and the whole picture the page draws of it is that range: the last row and column are the range's own)
        crunch::SheetPictureRequest request;
        request.size = QSize(int(std::ceil(double(copied->widthEmu) / office::ole::kEmuPerPoint * office::ole::kPictureScale)), int(std::ceil(double(copied->heightEmu) / office::ole::kEmuPerPoint * office::ole::kPictureScale)));
        request.visibleArea = true;
        const crunch::SheetPictureResult drawn = crunch::paintSheetPicture(copied->partBytes, request);
        QVERIFY(drawn.visibleFromFile);
        QCOMPARE(drawn.zoom, 1.5);   // (the picture has 2 dots to a point; the cells are 0.75 point to a dot)
        QCOMPARE(drawn.visible.row2, qint64(3));
        QCOMPARE(drawn.visible.col2, qint64(2));
        const auto text = objects::rangeObject(objects::gridFromText(QStringLiteral("a\t1\nb\t2\nc\t3")));
        QVERIFY(text);
        QVERIFY(pagesheet::frameIsExactly(text->partBytes, text->widthEmu, text->heightEmu, 2, 3));
    }

    // Pictures for the review: the copied range and a blank worksheet as the page draws them in their frames. Skipped unless the folder is given.
    void picturesOfTheFrames()
    {
        const QString dir = pagesheet::shotDir();
        if (dir.isEmpty()) QSKIP("PAGESHEET_SHOT_DIR is not set");
        QDir().mkpath(dir);
        const auto copied = pagesheet::wideTallRangeObject();
        const auto blank = objects::blankSheetObject(7, 10);
        QVERIFY(copied && blank);
        int n = 0;
        for (const auto &object : {*copied, *blank}) {
            QImage image = objects::sheetPicture(object.partBytes, object.widthEmu, object.heightEmu, office::ole::kPictureScale);
            QVERIFY(!image.isNull());
            QVERIFY(image.save(QDir(dir).filePath(QStringLiteral("frame-%1.png").arg(n++ == 0 ? QStringLiteral("copied") : QStringLiteral("blank")))));
        }
    }

    // Pictures for the review of a frame of another shape than its cells: the grid of a visit over a frame 10 percent taller and over one 10 percent lower (the cells beside and under the range are violet), and the
    // picture the page keeps. Skipped unless the folder is given.
    void picturesOfAFrameOfAnotherShape()
    {
        const QString dir = pagesheet::shotDir();
        if (dir.isEmpty()) QSKIP("PAGESHEET_SHOT_DIR is not set");
        QDir().mkpath(dir);
        const auto made = pagesheet::objectWithCellsOutsideItsEntry();
        QVERIFY(made);
        int n = 0;
        for (const double tall : {1.1, 0.9}) {
            const qint64 heightEmu = qint64(double(made->heightEmu) * tall);
            Host host;
            PageSheetEdit e;
            const double zoom = 2;   // (pixels on the screen to a point of the page)
            QVERIFY(e.begin(&host.w, made->partBytes, made->widthEmu, heightEmu, {QRect(10, 60, int(double(made->widthEmu) / 12700 * zoom), int(double(heightEmu) / 12700 * zoom)), zoom}));
            QVERIFY(host.w.grab().save(QDir(dir).filePath(QStringLiteral("shape-visit-%1.png").arg(n))));
            e.endNow();
            QImage picture = objects::sheetPicture(made->partBytes, made->widthEmu, heightEmu, office::ole::kPictureScale);
            QVERIFY(!picture.isNull());
            QVERIFY(picture.save(QDir(dir).filePath(QStringLiteral("shape-picture-%1.png").arg(n++))));
        }
    }

    // A worksheet object names the cells its frame shows in its workbook part (the entry after the calculation settings, where the format puts it): the cells picked for a blank one, the range copied,
    // and the text of a pasted range; JeffCrunch's own new workbook names none.
    // fails when off: yes (no entry is written: the other programs draw their own window, and the cells show to row 10 and column G)
    void aWorksheetObjectNamesTheCellsItShows()
    {
        auto named = [](const QByteArray &bytes) {
            const QByteArray workbook = partsOf(bytes).value(QStringLiteral("xl/workbook.xml"));
            const qsizetype calc = workbook.indexOf("<calcPr"), ole = workbook.indexOf("<oleSize");
            return std::pair<bool, bool>(ole >= 0, calc >= 0 && ole > calc && workbook.indexOf("<oleSize", ole + 1) < 0);
        };
        const auto blank = objects::blankSheetObject(7, 10);
        QVERIFY(blank);
        QCOMPARE(named(blank->partBytes), (std::pair<bool, bool>(true, true)));
        const CellRange seven = visibleAreaOf(blank->partBytes);
        QVERIFY(seven.valid);
        QCOMPARE(seven, [] { CellRange r; r.row1 = 0; r.col1 = 0; r.row2 = 9; r.col2 = 6; r.valid = true; return r; }());
        QVERIFY(partsOf(blank->partBytes).value(QStringLiteral("xl/workbook.xml")).contains("<oleSize ref=\"A1:G10\"/>"));
        const auto copied = pagesheet::wideTallRangeObject();
        QVERIFY(copied);
        QVERIFY(partsOf(copied->partBytes).value(QStringLiteral("xl/workbook.xml")).contains("<oleSize ref=\"A1:C4\"/>"));
        QCOMPARE(named(copied->partBytes), (std::pair<bool, bool>(true, true)));
        const auto text = objects::rangeObject(objects::gridFromText(QStringLiteral("a\t1\nb\t2\nc\t3")));
        QVERIFY(text);
        QVERIFY(partsOf(text->partBytes).value(QStringLiteral("xl/workbook.xml")).contains("<oleSize ref=\"A1:B3\"/>"));
        QVERIFY(!partsOf(blankWorkbookBytes()).value(QStringLiteral("xl/workbook.xml")).contains("oleSize"));
    }

    // An entry that is missing, damaged, not from A1, outside the grid, or larger than any frame's cells is not used (the workbook is drawn as it always was), and no size is made from its numbers.
    // fails when off: yes (the entry's limits removed: the huge ones are valid)
    void aVisibleAreaThatCannotBeUsedIsLeftAlone()
    {
        const auto base = objects::blankSheetObject(3, 3);
        QVERIFY(base);
        QVERIFY(visibleAreaOf(withVisibleRef(base->partBytes, QStringLiteral("A1:F10"))).valid);
        QVERIFY(visibleAreaOf(withVisibleRef(base->partBytes, QStringLiteral("$A$1:$F$10"))).valid);
        // (the longest entry that can be read at all is 26 characters, "$AAA$0000001:$AAA$1048576": a reference longer than the reader's 32-character cap cannot be parsed whether the cap is there or not, so the cap is a second guard
        // and the long ones below are refused by the parser; an entry with leading zeros is read, and read as the same cells)
        QVERIFY(visibleAreaOf(withVisibleRef(base->partBytes, QStringLiteral("$A$0000001:$F$0000010"))).valid);
        QCOMPARE(visibleAreaOf(withVisibleRef(base->partBytes, QStringLiteral("$A$0000001:$F$0000010"))).row2, quint32(9));
        const QStringList hostile = {QString(), QStringLiteral(""), QStringLiteral("garbage"), QStringLiteral("B2:G10"), QStringLiteral("A1:XFD1048576"), QStringLiteral("A1:A5000"), QStringLiteral("A1:IW5"),
                                     QStringLiteral("A1:G10:H12"), QStringLiteral("A0:G10"), QStringLiteral("A1:XFE5"), QStringLiteral("A1:A1048577"), QString(100000, QLatin1Char('A')), QStringLiteral("A1:G-3"),
                                     QStringLiteral("A1:A") + QString(30, QLatin1Char('0')) + QLatin1Char('5'), QStringLiteral("A1:C") + QString(40, QLatin1Char('0')) + QLatin1Char('3')};
        for (const QString &ref : hostile) {
            const QByteArray bytes = withVisibleRef(base->partBytes, ref);
            QVERIFY2(!visibleAreaOf(bytes).valid, qPrintable(ref.left(40)));
            QVERIFY2(!crunch::visibleAreaPixels(bytes).isValid(), qPrintable(ref.left(40)));
        }
        // (and the picture of such a workbook is the one it always had: the cells in use from the top left, at no more than natural size)
        crunch::SheetPictureRequest request;
        request.size = QSize(192, 100);
        request.visibleArea = true;
        const crunch::SheetPictureResult plain = crunch::paintSheetPicture(withVisibleRef(base->partBytes, QStringLiteral("A1:XFD1048576")), request);
        QVERIFY(!plain.image.isNull());
        QVERIFY(!plain.visibleFromFile);
        QCOMPARE(plain.zoom, 1.0);
    }

    // A frame whose shape is not the range's draws the range stretched to fill the frame exactly: every dot column and row of the picture belongs to the range (no blank strip, no part of the next column or row).
    // The cells are flat colors (the text of each is its own color) and the cells beside and under the range are violet.
    // fails when off: yes (one zoom for both sides: a strip of the next column or row, or a blank one)
    void aFrameOfAnotherShapeIsFilledByTheRangeStretched()
    {
        RangeBook book;
        const QRgb violet = 0xFFFF00FF;
        auto colorOf = [&](quint32 r, quint16 c) { return QColor(40 + 80 * int(r), 40 + 80 * int(c), 200).rgb(); };
        for (quint32 r = 0; r < 5; ++r)
            for (quint16 c = 0; c < 5; ++c) {
                RangeCell cell;
                cell.row = r;
                cell.col = c;
                cell.kind = RangeCell::Kind::Number;
                cell.number = 1;
                cell.styled = true;
                cell.font.name = QStringLiteral("Calibri");
                const bool inside = r < 3 && c < 3;
                const QRgb color = inside ? colorOf(r, c) : violet;
                cell.font.color = ColorSpec::fromRgb(color & 0xFFFFFF);
                cell.fill.pattern = PatternKind::Solid;
                cell.fill.fg = ColorSpec::fromRgb(color & 0xFFFFFF);
                book.cells.push_back(cell);
            }
        const QByteArray bytes = withVisibleRef(rangeBookBytes(book), QStringLiteral("A1:C3"));
        QVERIFY(visibleAreaOf(bytes).valid);
        // (the range is 192 by 60 dots at natural size: a frame 10 percent wider, and one 10 percent taller)
        const QSize shapes[] = {QSize(211, 60), QSize(192, 66), QSize(192, 60)};
        for (const QSize &size : shapes) {
            crunch::SheetPictureRequest request;
            request.size = size;
            request.visibleArea = true;
            const crunch::SheetPictureResult drawn = crunch::paintSheetPicture(bytes, request);
            QVERIFY(!drawn.image.isNull());
            QCOMPARE(drawn.image.size(), size);
            QVERIFY(drawn.visibleFromFile);
            QCOMPARE(drawn.visible.row2, qint64(2));
            QCOMPARE(drawn.visible.col2, qint64(2));
            QSet<QRgb> found;
            for (int y = 0; y < size.height(); ++y)
                for (int x = 0; x < size.width(); ++x) found.insert(drawn.image.pixel(x, y));
            QSet<QRgb> allowed;
            for (quint32 r = 0; r < 3; ++r)
                for (quint16 c = 0; c < 3; ++c) allowed.insert(colorOf(r, c) | 0xFF000000);
            for (QRgb color : found) QVERIFY2(allowed.contains(color), qPrintable(QStringLiteral("%1x%2: %3").arg(size.width()).arg(size.height()).arg(color, 8, 16)));
            // (each cell is where the range puts it: the dot at the middle of its share of the picture, and the corners)
            for (quint32 r = 0; r < 3; ++r)
                for (quint16 c = 0; c < 3; ++c)
                    QCOMPARE(drawn.image.pixel(int((c + 0.5) * size.width() / 3), int((r + 0.5) * size.height() / 3)), colorOf(r, c) | 0xFF000000);
            QCOMPARE(drawn.image.pixel(0, 0), colorOf(0, 0) | 0xFF000000);
            QCOMPARE(drawn.image.pixel(size.width() - 1, size.height() - 1), colorOf(2, 2) | 0xFF000000);
            QCOMPARE(drawn.image.pixel(size.width() - 1, 0), colorOf(0, 2) | 0xFF000000);
            QCOMPARE(drawn.image.pixel(0, size.height() - 1), colorOf(2, 0) | 0xFF000000);
        }
    }

    // A visit that changes nothing writes nothing: no new bytes, no new picture, and so no change to the cells the object shows.
    // fails when off: yes (the visit's end writes a workbook whenever it is told to)
    void aVisitThatChangesNothingWritesNothing()
    {
        const auto made = pagesheet::objectWithCellsOutsideItsEntry();
        QVERIFY(made);
        Host host;
        PageSheetEdit e;
        QVERIFY(e.begin(&host.w, made->partBytes, made->widthEmu, made->heightEmu, {QRect(10, 60, 450, 250), 1}));
        QSignalSpy done(&e, &PageSheetEdit::finished);
        e.end();
        QCOMPARE(done.size(), 1);
        const PageSheetEdit::Result r = done.at(0).at(0).value<PageSheetEdit::Result>();
        QVERIFY(!r.changed);
        QVERIFY(r.bytes.isEmpty());
        QVERIFY(r.png.isEmpty());
    }

    // After a visit in this program, the picture of an object that names its cells (as an object made in another program does, with a frame of its own size) shows the same cells at the same scale as before,
    // and the workbook still names them: the text is not drawn smaller, and nothing past the named cells is added.
    // fails when off: yes (the picture drawn without the named cells: the frame shows more cells, at a smaller scale)
    void aVisitKeepsTheCellsAndTheScaleOfAnObjectThatNamesThem()
    {
        const auto made = objects::blankSheetObject(6, 10);
        QVERIFY(made);
        // (a frame one and a half times the cells' own size, as another program's own window gives them)
        const qint64 widthEmu = made->widthEmu * 3 / 2, heightEmu = made->heightEmu * 3 / 2;
        auto request = [&] {
            crunch::SheetPictureRequest r;
            r.size = QSize(int(std::ceil(double(widthEmu) / office::ole::kEmuPerPoint * office::ole::kPictureScale)), int(std::ceil(double(heightEmu) / office::ole::kEmuPerPoint * office::ole::kPictureScale)));
            r.visibleArea = true;
            return r;
        };
        const crunch::SheetPictureResult before = crunch::paintSheetPicture(made->partBytes, request());
        QVERIFY(!before.image.isNull());
        QVERIFY(before.visibleFromFile);
        QVERIFY2(before.zoom > 2.24 && before.zoom < 2.26, qPrintable(QString::number(before.zoom)));
        const PageSheetEdit::Result r = visitAndFormat(made->partBytes, nullptr, widthEmu, heightEmu);
        QVERIFY(r.changed);
        const crunch::SheetPictureResult after = crunch::paintSheetPicture(r.bytes, request());
        QVERIFY(after.visibleFromFile);
        QCOMPARE(after.zoom, before.zoom);
        QCOMPARE(after.visible.row2, qint64(9));
        QCOMPARE(after.visible.col2, qint64(5));
        QVERIFY(partsOf(r.bytes).value(QStringLiteral("xl/workbook.xml")).contains("<oleSize ref=\"A1:F10\"/>"));
        // (the picture the visit kept is that one)
        QImage kept;
        kept.loadFromData(r.png, "PNG");
        QCOMPARE(kept.size(), after.image.size());
    }

    // An object that names no cells is given the ones its frame showed when it is changed here (whole cells, from the top left), so that the programs that draw by them show those; typed cells that reach past
    // them are taken in, and the picture is drawn by the entry it now has.
    // fails when off: yes (no entry is written)
    void aVisitNamesTheCellsAnObjectShowedWhenItNamedNone()
    {
        const QByteArray old = bookWithoutStyles();
        QVERIFY(!visibleAreaOf(old).valid);
        const PageSheetEdit::Result r = visitAndFormat(old);
        QVERIFY(r.changed);
        const CellRange named = visibleAreaOf(r.bytes);
        QVERIFY(named.valid);
        // (the frame is 216 by 144 points: at two pixels to a point, 432 by 288 pixels, which are 6 whole cells of 64 across and 14 whole cells of 20 down)
        QCOMPARE(named.col2, quint32(5));
        QCOMPARE(named.row2, quint32(13));
        crunch::SheetPictureRequest request;
        request.size = QSize(432, 288);
        request.visibleArea = true;
        const crunch::SheetPictureResult after = crunch::paintSheetPicture(r.bytes, request);
        QVERIFY(after.visibleFromFile);
        QVERIFY2(after.zoom >= 1.0 && after.zoom < 1.2, qPrintable(QString::number(after.zoom)));
    }

    // JeffCrunch's own save of an ordinary workbook writes no visible-area entry, and leaves the one a file has exactly as it is.
    // fails when off: yes (the saver writes the entry without being asked, or drops the file's)
    void aSaveOfAnOrdinaryWorkbookKeepsItsOwnVisibleArea()
    {
        for (const QString &ref : {QString(), QStringLiteral("A1:H12")}) {
            const QByteArray bytes = ref.isNull() ? sheettest::buildXlsx({sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>5</v></c></row>"))})
                                                  : withVisibleRef(sheettest::buildXlsx({sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>5</v></c></row>"))}), ref);
            office::Package package;
            Workbook book;
            QString why;
            QVERIFY2(package.readLazy(bytes, &why) && book.open(package, &why), qPrintable(why));
            SaveChanges changes;
            SavedCell cell;
            cell.row = 0;
            cell.col = 1;
            cell.value.kind = SavedValue::Kind::Number;
            cell.value.number = 7;
            changes.sheets[0].cells.push_back(cell);
            changes.fullCalcOnLoad = true;
            QByteArray saved;
            QVERIFY2(saveXlsx(book, changes, &saved, &why), qPrintable(why));
            const QByteArray workbook = partsOf(saved).value(QStringLiteral("xl/workbook.xml"));
            if (ref.isNull()) QVERIFY2(!workbook.contains("oleSize"), workbook.constData());
            else QVERIFY2(workbook.contains("<oleSize ref=\"A1:H12\"/>"), workbook.constData());
        }
    }

    // A range of text only (the old way a range was put in) is a whole workbook too.
    void aRangeOfTextIsAWholeWorkbook()
    {
        const auto object = objects::rangeObject(objects::gridFromText(QStringLiteral("a\t1\nb\t2")));
        QVERIFY(object);
        QVERIFY(partsOf(object->partBytes).contains(QStringLiteral("xl/styles.xml")));
        const Reopened again = reopen(object->partBytes);
        QVERIFY(again.opened);
        QCOMPARE(again.a1, QStringLiteral("a"));
        QCOMPARE(again.b1, QStringLiteral("1"));
    }

    void aRangeOverThePageLimitIsRefused()
    {
        RangeBook book;
        for (qint64 i = 0; i <= kMostRangeCells; ++i) {
            RangeCell c;
            c.row = quint32(i / 100);
            c.col = quint16(i % 100);
            c.text = QStringLiteral("x");
            book.cells.push_back(c);
        }
        QString why;
        QVERIFY(rangeBookBytes(book, &why).isEmpty());
        QVERIFY(!why.isEmpty());
    }
};

JP_TEST_CLASS(InsertWorksheetTests)
#include "tst_insert_worksheet.moc"
