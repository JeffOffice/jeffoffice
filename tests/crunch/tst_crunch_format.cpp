// Tests of how cells look and how they are formatted: numbers in the person's language, conditional formats, the formatting commands and the Format Cells dialog, the sheets of a
// workbook, and the default sizes. Every workbook is built here, and every locale is set explicitly.
#include "app/crunchinfo.h"
#include "app/crunchwindow.h"
#include "savedok.h"
#include "app/settings.h"
#include "core/appinfo.h"
#include "core/fonts.h"
#include "crunchbooks.h"
#include "crunchwindowhelpers.h"
#include "editwindow.h"
#include "grid/gridview.h"
#include "io/zip.h"
#include "office/themelib.h"
#include "sheet/protection.h"
#include "../sheet/sheethelpers.h"
#include "core/sheetobjects.h"

#include <QAction>
#include <QApplication>
#include <QLineEdit>
#include <QRegularExpression>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QUndoStack>

using namespace jp;
using namespace crunchtest;

namespace {

// Numbers in four formats:
//         A (General)   B (#,##0.00)   C (0.00%)    D (d.m.yyyy)    E (0.0E+00)
//   1     1.5           1234.5         0.1234       45000           12345
//   2     1234.5        -1234567.891   2.5          45001.5         0.000123
//   3     -0.25         0.5            -0.01        0               1e15
QByteArray numbersBook()
{
    const QByteArray styles = stylesXml(QStringLiteral("<numFmt numFmtId=\"164\" formatCode=\"#,##0.00\"/><numFmt numFmtId=\"165\" formatCode=\"d.m.yyyy\"/><numFmt numFmtId=\"166\" formatCode=\"0.0E+00\"/>"),
                                        QStringLiteral("<xf numFmtId=\"0\"/><xf numFmtId=\"164\" applyNumberFormat=\"1\"/><xf numFmtId=\"10\" applyNumberFormat=\"1\"/><xf numFmtId=\"165\" applyNumberFormat=\"1\"/><xf numFmtId=\"166\" applyNumberFormat=\"1\"/>"));
    const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1.5</v></c><c r=\"B1\" s=\"1\"><v>1234.5</v></c><c r=\"C1\" s=\"2\"><v>0.1234</v></c><c r=\"D1\" s=\"3\"><v>45000</v></c><c r=\"E1\" s=\"4\"><v>12345</v></c></row>"
                                        "<row r=\"2\"><c r=\"A2\"><v>1234.5</v></c><c r=\"B2\" s=\"1\"><v>-1234567.891</v></c><c r=\"C2\" s=\"2\"><v>2.5</v></c><c r=\"D2\" s=\"3\"><v>45001.5</v></c><c r=\"E2\" s=\"4\"><v>0.000123</v></c></row>"
                                        "<row r=\"3\"><c r=\"A3\"><v>-0.25</v></c><c r=\"B3\" s=\"1\"><v>0.5</v></c><c r=\"C3\" s=\"2\"><v>-0.01</v></c><c r=\"D3\" s=\"3\"><v>0</v></c><c r=\"E3\" s=\"4\"><v>1e15</v></c></row>");
    return buildXlsx({worksheet(rows, QString(), QStringLiteral("<cols><col min=\"1\" max=\"5\" width=\"16\" customWidth=\"1\"/></cols>"))}, QByteArray(), QString(), QString(), styles);
}

// A workbook with the lists a real file has (a font, two fills, a border), and some cells:
//         A      B      C
//   1     1      2      3
//   2     4      5      6
//   3     7      8      9
QByteArray formatBook()
{
    const QString lists = QStringLiteral("<fonts count=\"1\"><font><sz val=\"11\"/><name val=\"Calibri\"/><family val=\"2\"/></font></fonts>"
                                         "<fills count=\"2\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill></fills>"
                                         "<borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders>"
                                         "<cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles>");
    const QByteArray styles = stylesXml(QString(), QStringLiteral("<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/>"), lists);
    QString rows;
    for (int r = 1; r <= 3; ++r) rows += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>%2</v></c><c r=\"B%1\"><v>%3</v></c><c r=\"C%1\"><v>%4</v></c></row>").arg(r).arg(r * 3 - 2).arg(r * 3 - 1).arg(r * 3);
    return buildXlsx({worksheet(rows)}, QByteArray(), QString(), QString(), styles);
}

const QByteArray kPlainFills = "<fills count=\"2\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill></fills>";
const QByteArray kPlainBorders = "<borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders>";

// The same cells in a workbook whose styles part has the lists `lists` (of fonts, fills, and borders) before its cell formats, as a program may write them. Its cells have the plain look.
QByteArray listsBook(const QByteArray &lists)
{
    const QByteArray styles = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<styleSheet xmlns=\"" + kMainNs.toUtf8() + "\">" + lists
                              + "<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>"
                                "<cellXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/></cellXfs>"
                                "<cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles></styleSheet>";
    QString rows;
    for (int r = 1; r <= 3; ++r) rows += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>%2</v></c><c r=\"B%1\"><v>%3</v></c><c r=\"C%1\"><v>%4</v></c></row>").arg(r).arg(r * 3 - 2).arg(r * 3 - 1).arg(r * 3);
    return buildXlsx({worksheet(rows)}, QByteArray(), QString(), QString(), styles);
}

// Those cells in a workbook whose styles part lists no fonts: `fonts` is the list it has (empty, or none at all).
QByteArray noFontsBook(const QByteArray &fonts) { return listsBook(fonts + kPlainFills + kPlainBorders); }

// What is wrong with the list of fonts of a saved styles part (empty for nothing): its count, when it has one, must be the fonts it has, and every cell format must name one of them
// (one that names none names the first).
QString fontsListProblem(const QByteArray &styles)
{
    const qsizetype list = styles.indexOf("<fonts"), end = styles.indexOf("</fonts>");
    if (list < 0 || end < list) return QStringLiteral("no list of fonts");
    const QString inList = QString::fromUtf8(styles.mid(list, end - list));
    const QRegularExpressionMatch count = QRegularExpression(QStringLiteral("^<fonts[^>]*\\scount=\"(\\d+)\"")).match(inList);
    int fonts = 0;
    for (QRegularExpressionMatchIterator it = QRegularExpression(QStringLiteral("<font[\\s/>]")).globalMatch(inList); it.hasNext(); it.next()) ++fonts;
    if (count.hasMatch() && count.captured(1).toInt() != fonts) return QStringLiteral("the count is not the %1 fonts").arg(fonts);
    QRegularExpressionMatchIterator xfs = QRegularExpression(QStringLiteral("<xf[\\s/>][^>]*")).globalMatch(QString::fromUtf8(styles));
    while (xfs.hasNext()) {
        const QString xf = xfs.next().captured(0);
        const QRegularExpressionMatch font = QRegularExpression(QStringLiteral("\\sfontId=\"(\\d+)\"")).match(xf);
        if ((font.hasMatch() ? font.captured(1).toInt() : 0) >= fonts) return QStringLiteral("a cell format names a font that is not there: ") + xf;
    }
    return QString();
}

// The bytes of a part of a saved workbook.
QByteArray partOf(const QString &path, const QString &part)
{
    QFile file(path);
    QMap<QString, QByteArray> parts;
    if (!file.open(QIODevice::ReadOnly) || !jp::readZip(file.readAll(), parts)) return QByteArray();
    return parts.value(part);
}

// A workbook whose first cell holds rich text in the font "Zephyr Test", with a shape that has words in it and a chart (a title, data labels, and an axis), all set in that font.
QByteArray richBook()
{
    const QByteArray ns = " xmlns:xdr=\"http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\""
                          " xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"";
    const QByteArray letters = "<a:latin typeface=\"Zephyr Test\"/>";
    const QByteArray anchor = "<xdr:from><xdr:col>5</xdr:col><xdr:colOff>0</xdr:colOff><xdr:row>1</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:from><xdr:to><xdr:col>8</xdr:col><xdr:colOff>0</xdr:colOff><xdr:row>5</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:to>";
    const QByteArray drawing = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<xdr:wsDr" + ns + ">"
                               "<xdr:twoCellAnchor>" + anchor + "<xdr:sp macro=\"\" textlink=\"\"><xdr:nvSpPr><xdr:cNvPr id=\"2\" name=\"Box\"/><xdr:cNvSpPr/></xdr:nvSpPr><xdr:spPr><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></xdr:spPr>"
                               "<xdr:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:rPr lang=\"en-US\">" + letters + "</a:rPr><a:t>words</a:t></a:r></a:p></xdr:txBody></xdr:sp><xdr:clientData/></xdr:twoCellAnchor>"
                               "<xdr:twoCellAnchor>" + anchor + "<xdr:graphicFrame macro=\"\"><xdr:nvGraphicFramePr><xdr:cNvPr id=\"3\" name=\"Chart\"/><xdr:cNvGraphicFramePr/></xdr:nvGraphicFramePr>"
                               "<xdr:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"0\" cy=\"0\"/></xdr:xfrm><a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/chart\"><c:chart r:id=\"rIdC1\"/></a:graphicData></a:graphic></xdr:graphicFrame><xdr:clientData/></xdr:twoCellAnchor></xdr:wsDr>";
    auto text = [&](const char *kind) { return QByteArray("<c:txPr><a:bodyPr/><a:lstStyle/><a:p><a:pPr><a:defRPr>") + letters + "</a:defRPr></a:pPr><a:endParaRPr lang=\"en-US\"/></a:p></c:txPr>" + QByteArray(kind); };
    const QByteArray chart = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<c:chartSpace" + ns + "><c:chart><c:title><c:tx><c:rich><a:bodyPr/><a:p><a:r><a:rPr lang=\"en-US\">" + letters + "</a:rPr><a:t>Title</a:t></a:r></a:p></c:rich></c:tx><c:overlay val=\"0\"/></c:title>"
                             "<c:plotArea><c:layout/><c:barChart><c:barDir val=\"col\"/><c:grouping val=\"clustered\"/><c:ser><c:idx val=\"0\"/><c:order val=\"0\"/><c:dLbls>" + text("") + "<c:showLegendKey val=\"0\"/><c:showVal val=\"1\"/><c:showCatName val=\"0\"/><c:showSerName val=\"0\"/><c:showPercent val=\"0\"/><c:showBubbleSize val=\"0\"/></c:dLbls>"
                             "<c:val><c:numRef><c:f>Sheet1!$A$1:$A$3</c:f></c:numRef></c:val></c:ser><c:axId val=\"11\"/><c:axId val=\"12\"/></c:barChart>"
                             "<c:catAx><c:axId val=\"11\"/><c:scaling><c:orientation val=\"minMax\"/></c:scaling><c:delete val=\"0\"/><c:axPos val=\"b\"/>" + text("") + "<c:crossAx val=\"12\"/></c:catAx>"
                             "<c:valAx><c:axId val=\"12\"/><c:scaling><c:orientation val=\"minMax\"/></c:scaling><c:delete val=\"0\"/><c:axPos val=\"l\"/><c:crossAx val=\"11\"/></c:valAx></c:plotArea></c:chart></c:chartSpace>";
    const QString lists = QStringLiteral("<fonts count=\"1\"><font><sz val=\"11\"/><name val=\"Calibri\"/><family val=\"2\"/></font></fonts>"
                                         "<fills count=\"2\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill></fills>"
                                         "<borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders>"
                                         "<cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles>");
    const QByteArray styles = stylesXml(QString(), QStringLiteral("<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/>"), lists);
    const QByteArray shared = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<sst xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" count=\"1\" uniqueCount=\"1\"><si><r><rPr><b/><rFont val=\"Zephyr Test\"/></rPr><t>rich </t></r><r><t>text</t></r></si></sst>";
    QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\" t=\"s\"><v>0</v></c><c r=\"B1\"><v>2</v></c><c r=\"C1\"><v>3</v></c></row>");
    for (int r = 2; r <= 3; ++r) rows += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>%2</v></c><c r=\"B%1\"><v>%3</v></c><c r=\"C%1\"><v>%4</v></c></row>").arg(r).arg(r * 3 - 2).arg(r * 3 - 1).arg(r * 3);
    // (and a rich inline string in the same font)
    rows.replace(QStringLiteral("<c r=\"A2\"><v>4</v></c>"), QStringLiteral("<c r=\"A2\" t=\"inlineStr\"><is><r><rPr><rFont val=\"Zephyr Test\"/></rPr><t>in</t></r><r><t>line</t></r></is></c>"));
    QByteArray sheet = worksheet(rows);
    sheet.replace("</worksheet>", "<drawing r:id=\"rIdD1\"/></worksheet>");
    QVector<ExtraPart> parts;
    parts.append({QStringLiteral("xl/drawings/drawing1.xml"), drawing, QStringLiteral("application/vnd.openxmlformats-officedocument.drawing+xml"), 0, QStringLiteral("rIdD1"), QStringLiteral("drawing"), QStringLiteral("../drawings/drawing1.xml")});
    parts.append({QStringLiteral("xl/charts/chart1.xml"), chart, QStringLiteral("application/vnd.openxmlformats-officedocument.drawingml.chart+xml"), -1, QString(), QString(), QString()});
    parts.append({QStringLiteral("xl/drawings/_rels/drawing1.xml.rels"),
                  QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"><Relationship Id=\"rIdC1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/chart\" Target=\"/xl/charts/chart1.xml\"/></Relationships>"),
                  QString(), -1, QString(), QString(), QString()});
    return withParts(buildXlsx({sheet}, shared, QString(), QString(), styles), parts);
}

// A workbook whose sheet has rules of conditional formatting:
//         A (color scale)   B (over 3, a fill)   C (data bar)   D (icon set)
//   1     10                1                    10             10
//   2     20                2                    20             20
//   3     30                3                    30             30
//   4     40                4                    40             40
//   5     50                5                    50             50
QByteArray ruledBook()
{
    const QByteArray styles = stylesXml(QString(), QStringLiteral("<xf numFmtId=\"0\"/>"),
                                        QStringLiteral("<dxfs count=\"1\"><dxf><font><b/><color rgb=\"FF9C0006\"/></font><fill><patternFill><bgColor rgb=\"FFFFC7CE\"/></patternFill></fill></dxf></dxfs>"));
    QString rows;
    for (int r = 1; r <= 5; ++r) rows += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"><v>%2</v></c><c r=\"B%1\"><v>%1</v></c><c r=\"C%1\"><v>%2</v></c><c r=\"D%1\"><v>%2</v></c></row>").arg(r).arg(r * 10);
    const QString after = QStringLiteral(
        "<conditionalFormatting sqref=\"A1:A5\"><cfRule type=\"colorScale\" priority=\"1\"><colorScale><cfvo type=\"min\"/><cfvo type=\"max\"/><color rgb=\"FFFF0000\"/><color rgb=\"FF0000FF\"/></colorScale></cfRule></conditionalFormatting>"
        "<conditionalFormatting sqref=\"B1:B5\"><cfRule type=\"cellIs\" dxfId=\"0\" priority=\"2\" operator=\"greaterThan\"><formula>3</formula></cfRule></conditionalFormatting>"
        "<conditionalFormatting sqref=\"C1:C5\"><cfRule type=\"dataBar\" priority=\"3\"><dataBar><cfvo type=\"min\"/><cfvo type=\"max\"/><color rgb=\"FF638EC6\"/></dataBar></cfRule></conditionalFormatting>"
        "<conditionalFormatting sqref=\"D1:D5\"><cfRule type=\"iconSet\" priority=\"4\"><iconSet iconSet=\"3TrafficLights1\"><cfvo type=\"percent\" val=\"0\"/><cfvo type=\"percent\" val=\"33\"/><cfvo type=\"percent\" val=\"67\"/></iconSet></cfRule></conditionalFormatting>");
    return buildXlsx({worksheet(rows, after)}, QByteArray(), QString(), QString(), styles);
}

jp::office::sheet::CellRange columns(quint32 first, quint32 last) { return jp::office::sheet::CellRange{0, first, 1048575, last, true}; }
jp::office::sheet::CellRange rows(quint32 first, quint32 last) { return jp::office::sheet::CellRange{first, 0, last, 16383, true}; }

// The format of a cell of the grid, as the grid draws it.
const grid::CellLook &lookAt(EditWindow &e, const QString &ref)
{
    quint32 r = 0, c = 0;
    parseCellRef(ref, &r, &c);
    const std::optional<grid::Cell> cell = e.view()->sheet().cellAt(r, c);
    return e.view()->sheet().looks().look(e.view()->sheet().styleOf(r, c, cell));
}

quint32 styleAt(EditWindow &e, const QString &ref)
{
    quint32 r = 0, c = 0;
    parseCellRef(ref, &r, &c);
    return e.view()->sheet().styleOf(r, c, e.view()->sheet().cellAt(r, c));
}

} // namespace

class CrunchFormatTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        static QTemporaryDir settings;
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, settings.path());
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());
        Q_INIT_RESOURCE(resources);
        Q_INIT_RESOURCE(crunch);
        setAppInfo(crunchAppInfo());
        initCore();
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
    }

    // Numbers are shown with the decimal mark and the digit grouping of the person's language, in General and in the number formats (which stay as the file has them); a date is by its code.
    // The formula bar and F2 give the number the way it is typed in that language.
    void numbersAreShownInTheLanguageOfTheComputer()
    {
        struct Case {
            QLocale locale;
            QString decimal;   // what the locale writes (the group is the locale's own)
        };
        const QVector<Case> cases = {
            {QLocale(QLocale::English, QLocale::UnitedStates), QStringLiteral(".")},
            {QLocale(QLocale::German, QLocale::Germany), QStringLiteral(",")},
            {QLocale(QLocale::French, QLocale::France), QStringLiteral(",")},
            {QLocale(QLocale::German, QLocale::Switzerland), QStringLiteral(".")},
            {QLocale(QLocale::Japanese, QLocale::Japan), QStringLiteral(".")},
        };
        EditWindow e;
        QVERIFY(e.open(numbersBook()));
        for (const Case &c : cases) {
            const QString name = c.locale.name();
            e.win.w.setLocale(c.locale);
            const QString d = c.decimal, g = c.locale.groupSeparator();
            QCOMPARE(e.shownAt(QStringLiteral("A1")), QStringLiteral("1") + d + QStringLiteral("5"));
            QCOMPARE(e.shownAt(QStringLiteral("A2")), QStringLiteral("1234") + d + QStringLiteral("5"));
            QCOMPARE(e.shownAt(QStringLiteral("A3")), QStringLiteral("-0") + d + QStringLiteral("25"));
            QCOMPARE(e.shownAt(QStringLiteral("B1")), QStringLiteral("1") + g + QStringLiteral("234") + d + QStringLiteral("50"));
            QCOMPARE(e.shownAt(QStringLiteral("B2")), QStringLiteral("-1") + g + QStringLiteral("234") + g + QStringLiteral("567") + d + QStringLiteral("89"));
            QCOMPARE(e.shownAt(QStringLiteral("B3")), QStringLiteral("0") + d + QStringLiteral("50"));
            QCOMPARE(e.shownAt(QStringLiteral("C1")), QStringLiteral("12") + d + QStringLiteral("34%"));
            QCOMPARE(e.shownAt(QStringLiteral("D1")), QStringLiteral("15.3.2023"));           // (the code, whatever the language)
            QCOMPARE(e.shownAt(QStringLiteral("E1")), QStringLiteral("1") + d + QStringLiteral("2E+04"));
            QCOMPARE(e.shownAt(QStringLiteral("E2")), QStringLiteral("1") + d + QStringLiteral("2E-04"));
            // F2 and the formula bar: as the language types a number
            QCOMPARE(e.win.w.session()->editText(0, 0, 0), QStringLiteral("1") + d + QStringLiteral("5"));
            QCOMPARE(e.win.w.session()->editText(0, 1, 1), QString(QStringLiteral("-1234567") + d + QStringLiteral("891")));
            e.select(QStringLiteral("A1"));
            QCOMPARE(e.win.w.formulaBar()->text(), QStringLiteral("1") + d + QStringLiteral("5"));
            e.select(QStringLiteral("B2"));
            QCOMPARE(e.win.w.formulaBar()->text(), QStringLiteral("-1234567") + d + QStringLiteral("891"));
            // what is typed in the language comes back as the same number
            e.select(QStringLiteral("A3"));
            e.enter(QStringLiteral("2") + d + QStringLiteral("75"));
            QVERIFY(e.settle());
            QCOMPARE(e.valueAt(QStringLiteral("A3")), QStringLiteral("n:2.75"));
            QCOMPARE(e.shownAt(QStringLiteral("A3")), QStringLiteral("2") + d + QStringLiteral("75"));
            e.win.w.undoStack()->undo();
            QVERIFY(e.settle());
            QVERIFY2(e.shownAt(QStringLiteral("A3")) == QStringLiteral("-0") + d + QStringLiteral("25"), qPrintable(name));
        }
        // a copy gives the text as shown
        e.win.w.setLocale(QLocale(QLocale::German, QLocale::Germany));
        QCOMPARE(e.view()->sheet().textOf(1, 1, *e.view()->sheet().cellAt(1, 1)), QStringLiteral("-1.234.567,89"));
    }

    // A font named by more than 31 characters is one the other program will not open a file for: the command is refused (31 is fine) and changes nothing.
    void aFontNameTooLongForTheFileIsRefused()
    {
        EditWindow e;
        QVERIFY(e.open(formatBook()));
        crunch::EditSession *s = e.win.w.session();
        FormatChange change;
        change.fontName = QString(32, QLatin1Char('F'));
        const auto refused = s->formatCells(0, rangeOf(QStringLiteral("B2:C3")), change, QStringLiteral("Formatting"));
        QVERIFY(!refused.ok);
        QVERIFY2(refused.problem.contains(QStringLiteral("31")), qPrintable(refused.problem));
        QCOMPARE(e.win.w.undoStack()->count(), 0);
        change.fontName = QString(31, QLatin1Char('F'));
        QVERIFY(s->formatCells(0, rangeOf(QStringLiteral("B2:C3")), change, QStringLiteral("Formatting")).ok);
    }

    // Replace Fonts (Home > Find & Select): the box lists the fonts the cells are set in, and one is put in the place of another in every cell that has it, on the sheet, as one step of Undo.
    void replaceFontsPutsOneFontInThePlaceOfAnotherInEveryCellAsOneStep()
    {
        EditWindow e;
        QVERIFY(e.open(formatBook()));
        crunch::EditSession *s = e.win.w.session();
        FormatChange zephyr, other;
        zephyr.fontName = QStringLiteral("Zephyr Test");
        other.fontName = QStringLiteral("Other Face");
        QVERIFY(s->formatCells(0, rangeOf(QStringLiteral("B2:C3")), zephyr, QStringLiteral("Formatting")).ok);
        QVERIFY(s->formatCells(0, rangeOf(QStringLiteral("A1")), other, QStringLiteral("Formatting")).ok);
        const QMap<QString, qint64> used = s->cellFontsUsed();
        QCOMPARE(used.value(QStringLiteral("Zephyr Test")), qint64(4));
        QCOMPARE(used.value(QStringLiteral("Other Face")), qint64(1));
        QVERIFY(e.win.w.act(QStringLiteral("find.replaceFonts")));
        const int steps = e.win.w.undoStack()->count();
        qint64 cells = 0;
        QVERIFY(s->replaceCellFont(QStringLiteral("zephyr test"), QStringLiteral("Zephyr Two"), &cells).ok);
        QCOMPARE(cells, qint64(4));
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
        QCOMPARE(lookAt(e, QStringLiteral("B2")).family, QStringLiteral("Zephyr Two"));
        QCOMPARE(lookAt(e, QStringLiteral("C3")).family, QStringLiteral("Zephyr Two"));
        QCOMPARE(lookAt(e, QStringLiteral("A1")).family, QStringLiteral("Other Face"));   // (a cell in another font is left)
        QCOMPARE(s->cellFontsUsed().value(QStringLiteral("Zephyr Test")), qint64(0));
        // Nothing to change: no step is made.
        QVERIFY(s->replaceCellFont(QStringLiteral("Zephyr Test"), QStringLiteral("Anything"), &cells).ok);
        QCOMPARE(cells, qint64(0));
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QCOMPARE(lookAt(e, QStringLiteral("B2")).family, QStringLiteral("Zephyr Test"));
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
        e.win.w.act(QStringLiteral("edit.redo"))->trigger();
        QCOMPARE(lookAt(e, QStringLiteral("B2")).family, QStringLiteral("Zephyr Two"));
        QCOMPARE(lookAt(e, QStringLiteral("C3")).family, QStringLiteral("Zephyr Two"));
        QCOMPARE(lookAt(e, QStringLiteral("A1")).family, QStringLiteral("Other Face"));
        // The same font in another case is one font to replace (a cell in "ZEPHYR TEST" goes too).
        FormatChange shout;
        shout.fontName = QStringLiteral("ZEPHYR TWO");
        QVERIFY(s->formatCells(0, rangeOf(QStringLiteral("D4")), shout, QStringLiteral("Formatting")).ok);
        QVERIFY(s->replaceCellFont(QStringLiteral("Zephyr Two"), QStringLiteral("Zephyr Three"), &cells).ok);
        QCOMPARE(cells, qint64(5));
        QCOMPARE(lookAt(e, QStringLiteral("D4")).family, QStringLiteral("Zephyr Three"));
    }

    // The theme's heading and body fonts are listed, and changed only when picked: in the theme part, with the cells that follow them showing the new font, and one step of Undo; a font the cells
    // name outright is not the theme's.
    void theThemeFontsAreOfferedAndChangedOnlyWhenPicked()
    {
        jp::office::Theme theme = jp::office::defaultTheme();
        theme.majorLatin = QStringLiteral("Head Face");
        theme.minorLatin = QStringLiteral("Body Face");
        const QByteArray styles = stylesXml(QString(), QStringLiteral("<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/><xf numFmtId=\"0\" fontId=\"1\" fillId=\"0\" borderId=\"0\" applyFont=\"1\"/>"
                                                                      "<xf numFmtId=\"0\" fontId=\"2\" fillId=\"0\" borderId=\"0\" applyFont=\"1\"/>"),
                                            QStringLiteral("<fonts count=\"3\"><font><sz val=\"11\"/><name val=\"Calibri\"/></font><font><sz val=\"11\"/><name val=\"Calibri\"/><scheme val=\"minor\"/></font>"
                                                           "<font><sz val=\"11\"/><name val=\"Calibri Light\"/><scheme val=\"major\"/></font></fonts>"
                                                           "<fills count=\"2\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill></fills>"
                                                           "<borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders>"));
        const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\" s=\"1\"><v>1</v></c><c r=\"B1\" s=\"1\"><v>2</v></c><c r=\"C1\" s=\"2\"><v>3</v></c><c r=\"D1\"><v>4</v></c></row>");
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(rows)}, QByteArray(), QString(), QString(), styles, QStringList(), QString(), jp::office::writeTheme(theme))));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        QMap<QString, QString> offered;
        QMap<QString, qint64> themeCells;
        s->cellFontsUsed(nullptr, &offered, &themeCells);
        QCOMPARE(offered.value(QStringLiteral("+Heading")), QStringLiteral("Head Face"));
        QCOMPARE(offered.value(QStringLiteral("+Body")), QStringLiteral("Body Face"));
        QCOMPARE(themeCells.value(QStringLiteral("+Body")), qint64(2));
        QCOMPARE(themeCells.value(QStringLiteral("+Heading")), qint64(1));
        // a font the cells name is not the theme's: replacing it leaves the theme alone
        qint64 cells = 0;
        QVERIFY(s->replaceCellFont(QStringLiteral("Calibri"), QStringLiteral("Zephyr Plain"), &cells).ok);
        QCOMPARE(s->workbook()->styles().majorFont, QStringLiteral("Head Face"));
        QCOMPARE(s->workbook()->styles().minorFont, QStringLiteral("Body Face"));
        e.win.w.undoStack()->undo();
        // the heading font is picked
        const int steps = e.win.w.undoStack()->index();
        QVERIFY(s->replaceCellFont(QStringLiteral("+Heading"), QStringLiteral("Zephyr Head"), &cells).ok);
        QCOMPARE(cells, qint64(1));
        QCOMPARE(e.win.w.undoStack()->index(), steps + 1);
        QCOMPARE(s->workbook()->styles().majorFont, QStringLiteral("Zephyr Head"));
        QCOMPARE(s->workbook()->styles().minorFont, QStringLiteral("Body Face"));   // (the body font is not changed)
        QVERIFY(e.settle());
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved, 20000), qPrintable(e.win.told.join('|') + e.win.w.statusText()));
        QMap<QString, QByteArray> parts;
        {
            QFile f(e.copyOfFile());
            QVERIFY(f.open(QIODevice::ReadOnly));
            readZip(f.readAll(), parts);
        }
        const QByteArray themePart = parts.value(QStringLiteral("xl/theme/theme1.xml"));
        QVERIFY2(themePart.contains("Zephyr Head") && !themePart.contains("Head Face") && themePart.contains("Body Face"), themePart.left(300).constData());
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QCOMPARE(s->workbook()->styles().majorFont, QStringLiteral("Head Face"));
        e.win.w.act(QStringLiteral("edit.redo"))->trigger();
        QCOMPARE(s->workbook()->styles().majorFont, QStringLiteral("Zephyr Head"));
    }

    // The words of a note (its rich text runs) are in the font too, and are renamed in the saved file's comments part; a sheet that is protected against formatting refuses the change before anything
    // changes, with the reason.
    void notesAreRenamedAndAProtectedSheetRefusesTheChange()
    {
        const QByteArray comments = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<comments xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><authors><author>Ann</author></authors>"
                                    "<commentList><comment ref=\"A1\" authorId=\"0\"><text><r><rPr><sz val=\"9\"/><rFont val=\"Zephyr Test\"/></rPr><t>a note</t></r></text></comment></commentList></comments>";
        QVector<ExtraPart> extra;
        extra.push_back({QStringLiteral("xl/comments1.xml"), comments, QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.comments+xml"), 0, QStringLiteral("rId11"),
                         QStringLiteral("comments"), QStringLiteral("../comments1.xml")});
        EditWindow e;
        QVERIFY(e.open(withParts(formatBook(), extra)));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        QCOMPARE(s->workbook()->partFontsUsed().value(QStringLiteral("Zephyr Test")), qint64(1));
        qint64 cells = 0;
        QVERIFY(s->replaceCellFont(QStringLiteral("Zephyr Test"), QStringLiteral("Zephyr Note"), &cells).ok);
        QCOMPARE(cells, qint64(1));   // (the note's run is counted with the cells)
        QVERIFY(e.settle());
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved, 20000), qPrintable(e.win.told.join('|') + e.win.w.statusText()));
        {
            QMap<QString, QByteArray> parts;
            QFile f(e.copyOfFile());
            QVERIFY(f.open(QIODevice::ReadOnly));
            readZip(f.readAll(), parts);
            const QByteArray part = parts.value(QStringLiteral("xl/comments1.xml"));
            QVERIFY2(part.contains("Zephyr Note") && !part.contains("Zephyr Test"), part.constData());
        }
        // the refusal: cells in a font, on a sheet that does not allow formatting
        FormatChange face;
        face.fontName = QStringLiteral("Zephyr Cell");
        QVERIFY(s->formatCells(0, rangeOf(QStringLiteral("B2:C3")), face, QStringLiteral("Formatting")).ok);
        jp::office::sheet::SheetProtection locked;
        locked.enabled = true;
        QVERIFY(s->setSheetProtection(0, locked, QStringLiteral("Protect")).ok);
        const int steps = e.win.w.undoStack()->count();
        const QMap<QString, qint64> before = s->cellFontsUsed();
        const auto refused = s->replaceCellFont(QStringLiteral("Zephyr Cell"), QStringLiteral("Zephyr Other"), &cells);
        QVERIFY(!refused.ok);
        QVERIFY(!refused.problem.isEmpty());
        QCOMPARE(cells, qint64(0));
        QCOMPARE(e.win.w.undoStack()->count(), steps);
        QCOMPARE(s->cellFontsUsed(), before);
        QCOMPARE(lookAt(e, QStringLiteral("B2")).family, QStringLiteral("Zephyr Cell"));
    }

    // The renamed font is written where it stands: the saved file has no font of the old name anywhere, no font and no cell format more than before, and opens with the new name; Undo
    // after a save, and a second save, put the old name back in the same place.
    void aReplacedFontIsWrittenInPlaceAndTheOldNameIsGoneFromTheFile()
    {
        EditWindow e;
        QVERIFY(e.open(richBook()));
        crunch::EditSession *s = e.win.w.session();
        FormatChange zephyr;
        zephyr.fontName = QStringLiteral("Zephyr Test");
        QVERIFY(s->formatCells(0, rangeOf(QStringLiteral("B2:C3")), zephyr, QStringLiteral("Formatting")).ok);
        QSignalSpy first(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(first, 20000), qPrintable(e.win.told.join('|') + e.win.w.statusText()));
        auto stylesOf = [&](const QString &path) {
            QFile f(path);
            QByteArray all = f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
            QMap<QString, QByteArray> parts;
            readZip(all, parts);
            return parts.value(QStringLiteral("xl/styles.xml"));
        };
        const QByteArray before = stylesOf(e.copyOfFile());
        QVERIFY(before.contains("Zephyr Test"));
        // (every part the file has, by name: none may keep the old name once it is replaced)
        auto partsOf = [&](const QString &path) {
            QFile f(path);
            QByteArray all = f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
            QMap<QString, QByteArray> parts;
            readZip(all, parts);
            return parts;
        };
        const QMap<QString, QByteArray> sent = partsOf(e.copyOfFile());
        QVERIFY(sent.value(QStringLiteral("xl/sharedStrings.xml")).contains("Zephyr Test"));
        QVERIFY(sent.value(QStringLiteral("xl/drawings/drawing1.xml")).contains("Zephyr Test"));
        QVERIFY(sent.value(QStringLiteral("xl/charts/chart1.xml")).contains("Zephyr Test"));
        QVERIFY(sent.value(QStringLiteral("xl/worksheets/sheet1.xml")).contains("Zephyr Test"));   // (the inline string's run)
        // (the fonts of the rich text, the shape, and the chart are listed with the cells')
        QMap<QString, qint64> stylesOnly;
        QCOMPARE(s->cellFontsUsed(&stylesOnly).value(QStringLiteral("Zephyr Test")), qint64(4 + 1 + 1 + 3 + 1));
        QCOMPARE(stylesOnly.value(QStringLiteral("Calibri")), qint64(2));   // (a font only the named styles use is listed apart, with the styles that use it)
        QVERIFY(!stylesOnly.contains(QStringLiteral("Zephyr Test")));       // (a font the cells use is not)
        const qsizetype fonts = before.count("<font>") + before.count("<font ");
        const qsizetype formats = before.count("<xf ");
        // What is in memory shows the font at once, and again after Undo and Redo: the letters of the shape, the chart's title, and the run of rich text.
        crunch::SheetObjects *objects = e.win.w.objects();
        QVERIFY(objects);
        QTRY_VERIFY(objects->shownSheet() == 0 && objects->idsOf(0).size() == 2);
        int shape = -1, chart = -1;
        for (const int id : objects->idsOf(0)) (objects->kindOf(0, id) == jp::office::sheet::ObjectKind::Chart ? chart : shape) = id;
        QVERIFY(shape >= 0 && chart >= 0);
        auto richFont = [&] {
            const auto rich = s->richOf(0, 0, 0);
            if (!rich) return QStringLiteral("(no rich text)");
            for (const auto &run : rich->runs)
                if (run.font != jp::office::sheet::RichRun::kCellFont && run.font < quint32(rich->fonts.size())) return rich->fonts[int(run.font)].name;
            return QStringLiteral("(no run in a font)");
        };
        auto inMemory = [&](const QString &want) {
            QCOMPARE(objects->textFontOf(0, shape), want);
            QCOMPARE(objects->chartNow(0, chart).title.font.family, want);
            QCOMPARE(richFont(), want);
        };
        inMemory(QStringLiteral("Zephyr Test"));
        qint64 cells = 0;
        QVERIFY(s->replaceCellFont(QStringLiteral("zephyr test"), QStringLiteral("Zephyr Two"), &cells).ok);
        QCOMPARE(cells, qint64(4 + 1 + 1 + 3 + 1));
        inMemory(QStringLiteral("Zephyr Two"));
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        inMemory(QStringLiteral("Zephyr Test"));
        e.win.w.act(QStringLiteral("edit.redo"))->trigger();
        inMemory(QStringLiteral("Zephyr Two"));   // (four cells, a rich run, an inline run, a shape's letters, and a chart's title, labels, and axis)
        QSignalSpy second(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(second, 20000), qPrintable(e.win.told.join('|') + e.win.w.statusText()));
        const QByteArray after = stylesOf(e.copyOfFile());
        QVERIFY(!after.contains("Zephyr Test"));
        QCOMPARE(after.count("Zephyr Two"), qsizetype(1));   // (one font entry, not one for each cell format)
        QCOMPARE(after.count("<font>") + after.count("<font "), fonts);
        QCOMPARE(after.count("<xf "), formats);
        const QMap<QString, QByteArray> kept = partsOf(e.copyOfFile());
        for (auto it = kept.constBegin(); it != kept.constEnd(); ++it) QVERIFY2(!it.value().contains("Zephyr Test"), qPrintable(it.key()));
        QVERIFY(kept.value(QStringLiteral("xl/sharedStrings.xml")).contains("Zephyr Two"));
        QVERIFY(kept.value(QStringLiteral("xl/drawings/drawing1.xml")).contains("Zephyr Two"));
        QCOMPARE(kept.value(QStringLiteral("xl/charts/chart1.xml")).count("Zephyr Two"), qsizetype(3));
        Window reopened;
        QVERIFY(reopened.open(e.copyOfFile()));
        QCOMPARE(reopened.w.view()->sheet().looks().look(reopened.w.calculation()->sheet(0).cells.find(1, 1)->style).family, QStringLiteral("Zephyr Two"));
        QCOMPARE(reopened.w.session()->cellFontsUsed().value(QStringLiteral("Zephyr Test")), qint64(0));
        QCOMPARE(reopened.w.session()->cellFontsUsed().value(QStringLiteral("Zephyr Two")), qint64(4 + 1 + 1 + 3 + 1));
        // Undo gives the old name back, in the same place, and the file after another save has it again.
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QSignalSpy third(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(third, 20000), qPrintable(e.win.told.join('|') + e.win.w.statusText()));
        const QByteArray undone = stylesOf(e.copyOfFile());
        QVERIFY(undone.contains("Zephyr Test") && !undone.contains("Zephyr Two"));
        QCOMPARE(undone.count("<xf "), formats);
        const QMap<QString, QByteArray> back = partsOf(e.copyOfFile());
        for (const char *part : {"xl/sharedStrings.xml", "xl/drawings/drawing1.xml", "xl/charts/chart1.xml", "xl/worksheets/sheet1.xml"}) {
            QVERIFY2(back.value(QString::fromLatin1(part)).contains("Zephyr Test"), part);
            QVERIFY2(!back.value(QString::fromLatin1(part)).contains("Zephyr Two"), part);
        }
    }

    // A formatting command is one step: the cells have the font and fill, the format is the same for the same change (never made twice), Undo and Redo give it and take it back, and the
    // saved file has the font, the fill, and the cell format, once.
    void formattingIsOneStepAndSavedOnce()
    {
        EditWindow e;
        QVERIFY(e.open(formatBook()));
        crunch::EditSession *s = e.win.w.session();
        const jp::office::sheet::CellRange block = rangeOf(QStringLiteral("B2:C3"));
        FormatChange bold;
        bold.bold = true;
        bold.fontSize = 14;
        bold.fontName = QStringLiteral("Georgia");
        FillSpec yellow;
        yellow.pattern = PatternKind::Solid;
        yellow.fg = ColorSpec::fromRgb(0xFFFF00);
        bold.fill = yellow;
        QVERIFY(s->formatCells(0, block, bold, QStringLiteral("Formatting")).ok);
        QCOMPARE(e.win.w.undoStack()->count(), 1);
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Formatting"));
        QVERIFY(lookAt(e, QStringLiteral("B2")).bold && lookAt(e, QStringLiteral("C3")).bold);
        QVERIFY(!lookAt(e, QStringLiteral("A1")).bold && !lookAt(e, QStringLiteral("B1")).bold);
        QCOMPARE(lookAt(e, QStringLiteral("B2")).family, QStringLiteral("Georgia"));
        QCOMPARE(lookAt(e, QStringLiteral("B2")).pointSize, 14.0);
        QCOMPARE(lookAt(e, QStringLiteral("B2")).fg, QRgb(0xFFFFFF00));
        QVERIFY(lookAt(e, QStringLiteral("B2")).pattern == PatternKind::Solid);
        QCOMPARE(e.valueAt(QStringLiteral("B2")), QStringLiteral("n:5"));            // (the values are as they were)
        const quint32 style = styleAt(e, QStringLiteral("B2"));
        QCOMPARE(styleAt(e, QStringLiteral("C3")), style);                            // (one cell format for the cells)
        // the same change on other cells is the same cell format
        QVERIFY(s->formatCells(0, rangeOf(QStringLiteral("A1")), bold, QStringLiteral("Formatting")).ok);
        QCOMPARE(styleAt(e, QStringLiteral("A1")), style);
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QVERIFY(!lookAt(e, QStringLiteral("A1")).bold);
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QVERIFY(!lookAt(e, QStringLiteral("B2")).bold);
        QCOMPARE(styleAt(e, QStringLiteral("B2")), 0u);
        e.win.w.act(QStringLiteral("edit.redo"))->trigger();
        QVERIFY(lookAt(e, QStringLiteral("B2")).bold);
        // a change that changes nothing is no step
        const int steps = e.win.w.undoStack()->count();
        QVERIFY(s->formatCells(0, block, bold, QStringLiteral("Formatting")).ok);
        QCOMPARE(e.win.w.undoStack()->count(), steps);
        // saved, and read again
        QVERIFY(e.settle());
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), qPrintable(e.win.told.join('|') + e.win.w.statusText()));
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        const grid::GridSheet &g = second.w.view()->sheet();
        const std::optional<grid::Cell> cell = g.cellAt(1, 1);
        QVERIFY(cell);
        const grid::CellLook &look = g.looks().look(cell->style);
        QVERIFY(look.bold);
        QCOMPARE(look.family, QStringLiteral("Georgia"));
        QCOMPARE(look.pointSize, 14.0);
        QCOMPARE(look.fg, QRgb(0xFFFFFF00));
        QCOMPARE(second.w.calculation()->sheet(0).cells.find(2, 2)->style, cell->style);
        QCOMPARE(second.w.calculation()->sheet(0).cells.find(0, 0)->style, 0u);
        QCOMPARE(second.w.calculation()->sheet(0).cells.find(1, 1)->style, second.w.calculation()->sheet(0).cells.find(2, 1)->style);
        // a second save adds nothing the file has: the same change gives the same cell format
        FormatChange again;
        again.bold = true;
        again.fontSize = 14;
        again.fontName = QStringLiteral("Georgia");
        again.fill = yellow;
        QVERIFY(second.w.session()->formatCells(0, rangeOf(QStringLiteral("A3")), again, QStringLiteral("Formatting")).ok);
        QCOMPARE(second.w.calculation()->sheet(0).cells.find(2, 0)->style, cell->style);
    }

    // A workbook whose styles part lists no fonts is formatted and saved: copies saved as .ods and as .xls, and the workbook itself, which is written with a list of fonts (a plain one
    // first, before the fills), have the bold cell bold when they are opened again, and the cells that were not formatted keep the plain look.
    void aWorkbookWithNoFontsIsSavedAfterFormatting_data()
    {
        QTest::addColumn<QByteArray>("fonts");
        QTest::newRow("no list") << QByteArray();
        QTest::newRow("empty list") << QByteArray("<fonts/>");
        QTest::newRow("empty list with a count") << QByteArray("<fonts count=\"0\"/>");
    }
    void aWorkbookWithNoFontsIsSavedAfterFormatting()
    {
        QFETCH(QByteArray, fonts);
        EditWindow e;
        QVERIFY(e.open(noFontsBook(fonts)));
        FormatChange bold;
        bold.bold = true;
        QVERIFY(e.win.w.session()->formatCells(0, rangeOf(QStringLiteral("B2")), bold, QStringLiteral("Formatting")).ok);
        QVERIFY(lookAt(e, QStringLiteral("B2")).bold);
        QVERIFY(e.settle());
        auto boldAgain = [](const QString &path) {
            Window again;
            if (!again.open(path)) return QStringLiteral("not opened");
            const grid::GridSheet &g = again.w.view()->sheet();
            if (!g.looks().look(g.styleOf(1, 1, g.cellAt(1, 1))).bold) return QStringLiteral("B2 is not bold");
            if (g.looks().look(g.styleOf(0, 0, g.cellAt(0, 0))).bold || g.looks().look(g.styleOf(2, 2, g.cellAt(2, 2))).bold) return QStringLiteral("a plain cell is bold");
            return QString();
        };
        for (const QString &name : {QStringLiteral("copy.ods"), QStringLiteral("copy.xls")}) {
            const QString path = e.folder.dir.filePath(name);
            QVERIFY(e.win.w.saveAs(path, true));
            QTRY_VERIFY_WITH_TIMEOUT(!e.win.w.isSaving(), 60000);
            QCOMPARE(boldAgain(path), QString());
        }
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), qPrintable(e.win.told.join('|') + e.win.w.statusText()));
        const QString copy = e.copyOfFile();
        QCOMPARE(boldAgain(copy), QString());
        const QByteArray styles = partOf(copy, QStringLiteral("xl/styles.xml"));
        const qsizetype list = styles.indexOf("<fonts"), end = styles.indexOf("</fonts>");
        QVERIFY2(list >= 0 && end > list && end < styles.indexOf("<fills"), styles.constData());
        const QByteArray inList = styles.mid(list, end - list);
        QVERIFY2(inList.count("<font>") == 2 && inList.indexOf("<b/>") > inList.lastIndexOf("<font>"), styles.constData());
        QVERIFY2(fontsListProblem(styles).isEmpty(), qPrintable(fontsListProblem(styles) + QLatin1Char('\n') + QString::fromUtf8(styles)));
    }

    // A number format given to a cell of a workbook whose styles part lists no fonts is a cell format that names the first font: the saved part has a list with a plain font in it, so
    // the cell format names a font that is there.
    void aNumberFormatInAWorkbookWithNoFontsSavesAFontForIt_data()
    {
        QTest::addColumn<QByteArray>("fonts");
        QTest::newRow("no list") << QByteArray();
        QTest::newRow("empty list") << QByteArray("<fonts count=\"0\"/>");
    }
    void aNumberFormatInAWorkbookWithNoFontsSavesAFontForIt()
    {
        QFETCH(QByteArray, fonts);
        EditWindow e;
        QVERIFY(e.open(noFontsBook(fonts)));
        FormatChange number;
        number.numberFormat = QStringLiteral("0.000");
        QVERIFY(e.win.w.session()->formatCells(0, rangeOf(QStringLiteral("B2")), number, QStringLiteral("Formatting")).ok);
        QVERIFY(e.settle());
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), qPrintable(e.win.told.join('|') + e.win.w.statusText()));
        const QString copy = e.copyOfFile();
        const QByteArray styles = partOf(copy, QStringLiteral("xl/styles.xml"));
        QVERIFY2(fontsListProblem(styles).isEmpty(), qPrintable(fontsListProblem(styles) + QLatin1Char('\n') + QString::fromUtf8(styles)));
        Window again;
        QVERIFY(again.open(copy));
        const grid::GridSheet &g = again.w.view()->sheet();
        QCOMPARE(g.textOf(1, 1, *g.cellAt(1, 1)), QStringLiteral("5.000"));
        QVERIFY(!g.looks().look(g.styleOf(1, 1, g.cellAt(1, 1))).bold);
    }

    // A workbook whose styles part has no list of fills, or none of borders (or an empty one), is saved with a fill or a border given to a cell: the list is made in its place in the
    // part, a new list of fills begins with the two fills the format keeps for itself (none, and the gray pattern, which other programs read at the second place whatever it holds),
    // and the workbook and a copy saved as .ods have the fill or border on that cell only when they are opened again.
    void aWorkbookWithoutAListItNeedsIsSavedWithTheList_data()
    {
        QTest::addColumn<QByteArray>("lists");
        QTest::addColumn<bool>("fill");
        const QByteArray font = "<fonts count=\"1\"><font><sz val=\"11\"/></font></fonts>";
        QTest::newRow("no fills, a fill given") << font + kPlainBorders << true;
        QTest::newRow("empty fills, a fill given") << font + "<fills count=\"0\"/>" + kPlainBorders << true;
        QTest::newRow("no borders, a border given") << font + kPlainFills << false;
        QTest::newRow("empty borders, a border given") << font + kPlainFills + "<borders count=\"0\"/>" << false;
    }
    void aWorkbookWithoutAListItNeedsIsSavedWithTheList()
    {
        QFETCH(QByteArray, lists);
        QFETCH(bool, fill);
        EditWindow e;
        QVERIFY(e.open(listsBook(lists)));
        FormatChange change;
        if (fill) {
            FillSpec yellow;
            yellow.pattern = PatternKind::Solid;
            yellow.fg = ColorSpec::fromRgb(0xFFFF00);
            change.fill = yellow;
        } else {
            jp::office::sheet::BorderSide thin;
            thin.style = jp::office::sheet::BorderStyle::Thin;
            change.bottom = thin;
        }
        QVERIFY(e.win.w.session()->formatCells(0, rangeOf(QStringLiteral("B2")), change, QStringLiteral("Formatting")).ok);
        QVERIFY(e.settle());
        // (B2 has the fill or the border; A1 and C3, plain cells, have neither)
        auto onB2Only = [fill](const QString &path) {
            Window again;
            if (!again.open(path)) return QStringLiteral("not opened");
            const grid::GridSheet &g = again.w.view()->sheet();
            auto has = [&](int r, int c) {
                const auto look = g.looks().look(g.styleOf(r, c, g.cellAt(r, c)));
                return fill ? look.pattern == PatternKind::Solid && look.fg == QRgb(0xFFFFFF00) : look.bottom.style == jp::office::sheet::BorderStyle::Thin;
            };
            if (!has(1, 1)) return QStringLiteral("B2 does not have it");
            if (has(0, 0) || has(2, 2)) return QStringLiteral("a plain cell has it");
            return QString();
        };
        const QString ods = e.folder.dir.filePath(QStringLiteral("copy.ods"));
        QVERIFY(e.win.w.saveAs(ods, true));
        QTRY_VERIFY_WITH_TIMEOUT(!e.win.w.isSaving(), 60000);
        QVERIFY2(QFileInfo::exists(ods), qPrintable(e.win.told.join('|') + e.win.w.statusText()));
        QCOMPARE(onB2Only(ods), QString());
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), qPrintable(e.win.told.join('|') + e.win.w.statusText()));
        const QString copy = e.copyOfFile();
        QCOMPARE(onB2Only(copy), QString());
        const QByteArray styles = partOf(copy, QStringLiteral("xl/styles.xml"));
        // (the lists in the format's order: fonts, fills, borders, then the cell formats)
        const qsizetype fonts = styles.indexOf("<fonts"), fills = styles.indexOf("<fills"), borders = styles.indexOf("<borders"), formats = styles.indexOf("<cellStyleXfs");
        QVERIFY2(fonts >= 0 && fonts < fills && fills < borders && borders < formats, styles.constData());
        if (fill) {
            const QByteArray list = styles.mid(fills, styles.indexOf("</fills>") - fills);
            QVERIFY2(list.count("<fill>") == 3, styles.constData());
            QVERIFY2(list.indexOf("patternType=\"none\"") < list.indexOf("patternType=\"gray125\"") && list.indexOf("patternType=\"gray125\"") < list.indexOf("patternType=\"solid\""), styles.constData());
            QVERIFY2(list.startsWith("<fills count=\"3\""), styles.constData());
        } else {
            const QByteArray list = styles.mid(borders, styles.indexOf("</borders>") - borders);
            QVERIFY2(list.count("<border>") == 2 && list.startsWith("<borders count=\"2\""), styles.constData());
        }
    }

    // Whole columns and rows are formatted as the columns' and rows' own (empty cells there have it, and a cell typed in later takes it), the cells in them that have formats of their own are
    // changed too, it is saved as the column's and row's format, and Clear Formats takes it away.
    void wholeColumnsAndRowsHaveTheFormatTheirOwn()
    {
        EditWindow e;
        QVERIFY(e.open(formatBook()));
        crunch::EditSession *s = e.win.w.session();
        FormatChange italic;
        italic.italic = true;
        FillSpec green;
        green.pattern = PatternKind::Solid;
        green.fg = ColorSpec::fromRgb(0x00FF00);
        italic.fill = green;
        QVERIFY(s->formatCells(0, columns(1, 1), italic, QStringLiteral("Formatting")).ok);
        QCOMPARE(e.win.w.undoStack()->count(), 1);
        QVERIFY(lookAt(e, QStringLiteral("B2")).italic);                 // (a cell the column has)
        QVERIFY(lookAt(e, QStringLiteral("B500")).italic);               // (and one it does not)
        QVERIFY(!lookAt(e, QStringLiteral("A500")).italic && !lookAt(e, QStringLiteral("C500")).italic);
        QCOMPARE(lookAt(e, QStringLiteral("B500")).fg, QRgb(0xFF00FF00));
        // a row over it: the row's format is the empty cells' (it is over the column's)
        FormatChange bold;
        bold.bold = true;
        QVERIFY(s->formatCells(0, rows(4, 5), bold, QStringLiteral("Formatting")).ok);
        QVERIFY(lookAt(e, QStringLiteral("F5")).bold && lookAt(e, QStringLiteral("F6")).bold && !lookAt(e, QStringLiteral("F7")).bold);
        QVERIFY(lookAt(e, QStringLiteral("A1")).bold == false);
        QVERIFY(e.settle());
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), qPrintable(e.win.told.join('|') + e.win.w.statusText()));
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        const grid::GridSheet &g = second.w.view()->sheet();
        QVERIFY(g.looks().look(g.styleOf(499, 1, nullptr)).italic);
        QVERIFY(g.looks().look(g.styleOf(4, 7, nullptr)).bold);
        QVERIFY(g.looks().look(g.styleOf(1, 1, g.cellAt(1, 1))).italic);
        QVERIFY(!g.looks().look(g.styleOf(499, 2, nullptr)).italic);
        // Clear Formats takes them away, with the formats of the cells
        // a number typed in a cell of the column takes the column's format
        e.select(QStringLiteral("B600"));
        e.enter(QStringLiteral("7"));
        QVERIFY(e.settle());
        QVERIFY(lookAt(e, QStringLiteral("B600")).italic);
        QCOMPARE(lookAt(e, QStringLiteral("B600")).fg, QRgb(0xFF00FF00));
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QVERIFY(s->clearFormats(0, columns(1, 1)).ok);
        QVERIFY(!lookAt(e, QStringLiteral("B2")).italic && !lookAt(e, QStringLiteral("B500")).italic);
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QVERIFY(lookAt(e, QStringLiteral("B2")).italic && lookAt(e, QStringLiteral("B500")).italic);
        QVERIFY(s->clearFormats(0, rangeOf(QStringLiteral("A1:C3"))).ok);
        QVERIFY(!lookAt(e, QStringLiteral("B2")).italic);
        QCOMPARE(e.valueAt(QStringLiteral("B2")), QStringLiteral("n:5"));   // (the values stay)
        QVERIFY(s->formatCells(0, jp::office::sheet::CellRange{0, 0, 1048575, 16383, true}, italic, QStringLiteral("Formatting")).ok);   // (the whole sheet is the columns')
    }

    // The borders of a block: the outside edges and the lines between its cells, the cells beside it that share an edge have the line on their side, and a line of no style takes them away.
    void bordersAreDrawnOnTheEdgesOfABlock()
    {
        EditWindow e;
        QVERIFY(e.open(formatBook()));
        crunch::EditSession *s = e.win.w.session();
        BorderSide thin;
        thin.style = BorderStyle::Thin;
        thin.color = ColorSpec::fromRgb(0x336699);
        using E = crunch::EditSession;
        QVERIFY(s->setBorders(0, rangeOf(QStringLiteral("B2:C3")), E::EdgeLeft | E::EdgeRight | E::EdgeTop | E::EdgeBottom, thin, QStringLiteral("Borders")).ok);
        QCOMPARE(e.win.w.undoStack()->count(), 1);
        QVERIFY(lookAt(e, QStringLiteral("B2")).left.style == BorderStyle::Thin && lookAt(e, QStringLiteral("B2")).top.style == BorderStyle::Thin);
        QVERIFY(lookAt(e, QStringLiteral("B2")).right.style == BorderStyle::None && lookAt(e, QStringLiteral("B2")).bottom.style == BorderStyle::None);   // (inside)
        QVERIFY(lookAt(e, QStringLiteral("C3")).right.style == BorderStyle::Thin && lookAt(e, QStringLiteral("C3")).bottom.style == BorderStyle::Thin);
        QCOMPARE(lookAt(e, QStringLiteral("B2")).left.color, QRgb(0xFF336699));
        // the cells beside it
        QVERIFY(lookAt(e, QStringLiteral("A2")).right.style == BorderStyle::Thin && lookAt(e, QStringLiteral("A3")).right.style == BorderStyle::Thin);
        QVERIFY(lookAt(e, QStringLiteral("B1")).bottom.style == BorderStyle::Thin && lookAt(e, QStringLiteral("C1")).bottom.style == BorderStyle::Thin);
        QVERIFY(lookAt(e, QStringLiteral("D2")).left.style == BorderStyle::Thin);
        QVERIFY(lookAt(e, QStringLiteral("B4")).top.style == BorderStyle::Thin);
        QVERIFY(lookAt(e, QStringLiteral("A1")).right.style == BorderStyle::None);
        // the lines between
        BorderSide dashed;
        dashed.style = BorderStyle::Dashed;
        QVERIFY(s->setBorders(0, rangeOf(QStringLiteral("B2:C3")), E::EdgeInsideHorizontal | E::EdgeInsideVertical, dashed, QStringLiteral("Borders")).ok);
        QVERIFY(lookAt(e, QStringLiteral("B2")).right.style == BorderStyle::Dashed && lookAt(e, QStringLiteral("B2")).bottom.style == BorderStyle::Dashed);
        QVERIFY(lookAt(e, QStringLiteral("C3")).left.style == BorderStyle::Dashed && lookAt(e, QStringLiteral("C3")).top.style == BorderStyle::Dashed);
        QVERIFY(lookAt(e, QStringLiteral("B2")).left.style == BorderStyle::Thin);   // (the outside stays)
        // none takes them away
        QVERIFY(s->setBorders(0, rangeOf(QStringLiteral("B2:C3")), E::EdgeLeft | E::EdgeRight | E::EdgeTop | E::EdgeBottom | E::EdgeInsideHorizontal | E::EdgeInsideVertical, BorderSide(), QStringLiteral("Borders")).ok);
        for (const char *ref : {"B2", "C3", "A2", "B1", "D2", "B4"}) {
            const grid::CellLook &l = lookAt(e, QString::fromLatin1(ref));
            QVERIFY2(!l.hasBorder(), ref);
        }
        // a diagonal
        QVERIFY(s->setBorders(0, rangeOf(QStringLiteral("A1")), E::EdgeDiagonalUp, thin, QStringLiteral("Borders")).ok);
        QVERIFY(lookAt(e, QStringLiteral("A1")).diagonalUp && lookAt(e, QStringLiteral("A1")).diagonal.style == BorderStyle::Thin);
        // saved
        QVERIFY(s->setBorders(0, rangeOf(QStringLiteral("B2:C3")), E::EdgeBottom, thin, QStringLiteral("Borders")).ok);
        QVERIFY(e.settle());
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), qPrintable(e.win.told.join('|') + e.win.w.statusText()));
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        const grid::GridSheet &g = second.w.view()->sheet();
        QVERIFY(g.looks().look(g.cellAt(2, 1)->style).bottom.style == BorderStyle::Thin);
        QVERIFY(g.looks().look(g.cellAt(0, 0)->style).diagonalUp);
    }

    // Cells are merged (the upper left keeps its value; the others are asked about when they hold something, and are emptied), merged and centered, merged across, and unmerged; one step
    // each, undone, and saved.
    void cellsAreMergedAndUnmerged()
    {
        EditWindow e;
        QVERIFY(e.open(formatBook()));
        crunch::EditSession *s = e.win.w.session();
        using K = crunch::EditSession::MergeKind;
        // the others hold numbers: asked first, and nothing changed
        crunch::EditSession::Outcome o = s->mergeCells(0, rangeOf(QStringLiteral("A1:B2")), K::Merge);
        QVERIFY(!o.ok && o.confirm);
        QVERIFY(o.problem.contains(QStringLiteral("top left")));
        QCOMPARE(e.win.w.undoStack()->count(), 0);
        QCOMPARE(e.valueAt(QStringLiteral("B1")), QStringLiteral("n:2"));
        o = s->mergeCells(0, rangeOf(QStringLiteral("A1:B2")), K::Merge, true);
        QVERIFY(o.ok);
        QCOMPARE(e.win.w.undoStack()->count(), 1);
        QCOMPARE(e.win.w.calculation()->mergesOf(0).size(), 1);
        QVERIFY(e.view()->sheet().layout().merges.at(0, 1) >= 0 && e.view()->sheet().layout().merges.at(1, 0) >= 0);
        QCOMPARE(e.valueAt(QStringLiteral("A1")), QStringLiteral("n:1"));
        QCOMPARE(e.valueAt(QStringLiteral("B1")), QStringLiteral("-"));
        QCOMPARE(e.valueAt(QStringLiteral("B2")), QStringLiteral("-"));
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QCOMPARE(e.win.w.calculation()->mergesOf(0).size(), 0);
        QCOMPARE(e.valueAt(QStringLiteral("B2")), QStringLiteral("n:5"));
        // merge and center
        QVERIFY(s->mergeCells(0, rangeOf(QStringLiteral("B3:C3")), K::MergeAndCenter, true).ok);
        QVERIFY(lookAt(e, QStringLiteral("B3")).horizontal == HAlign::Center);
        QCOMPARE(e.valueAt(QStringLiteral("C3")), QStringLiteral("-"));
        // across: each row of the block
        e.win.w.act(QStringLiteral("edit.undo"))->trigger();
        QVERIFY(s->mergeCells(0, rangeOf(QStringLiteral("A1:C3")), K::Across, true).ok);
        QCOMPARE(e.win.w.calculation()->mergesOf(0).size(), 3);
        QVERIFY(e.valueAt(QStringLiteral("A2")) == QStringLiteral("n:4") && e.valueAt(QStringLiteral("B2")) == QStringLiteral("-"));
        // unmerge: the merges the block touches go; the values stay empty
        QVERIFY(s->mergeCells(0, rangeOf(QStringLiteral("A2")), K::Unmerge).ok);
        QCOMPARE(e.win.w.calculation()->mergesOf(0).size(), 2);
        // saved: the merged ranges are in the file
        QVERIFY(e.settle());
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), qPrintable(e.win.told.join('|') + e.win.w.statusText()));
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        QCOMPARE(second.w.calculation()->mergesOf(0), e.win.w.calculation()->mergesOf(0));
        // a merge over a merge replaces it
        o = s->mergeCells(0, rangeOf(QStringLiteral("A1:A3")), K::Merge, true);
        QVERIFY(o.ok);
        for (const jp::office::sheet::CellRange &m : e.win.w.calculation()->mergesOf(0)) QVERIFY(m.row1 != m.row2 ? (m.col1 == 0 && m.col2 == 0) : m.col1 > 0);
    }

    // Conditional formats are shown from the file: the color scale, the fill of a rule, the bar, and the icon; they are worked out again when a value changes (the lowest and highest move) and
    // come back with Undo; rows put in above the cells move the rules with them; and they are in the file saved after all that.
    void conditionalFormatsAreShownFollowTheEditsAndAreSaved()
    {
        EditWindow e;
        QVERIFY(e.open(ruledBook()));
        grid::GridSheet &g = e.view()->sheet();
        auto at = [&](const QString &ref) -> grid::CondCell {
            quint32 r = 0, c = 0;
            parseCellRef(ref, &r, &c);
            return g.conditional().at(r, c);
        };
        auto look = [&](const QString &ref) -> const grid::CellLook & {
            quint32 r = 0, c = 0;
            parseCellRef(ref, &r, &c);
            return g.lookOf(r, c, g.cellAt(r, c) ? g.cellAt(r, c)->style : 0);
        };
        QVERIFY(g.hasConditionalFormats());
        QCOMPARE(at(QStringLiteral("A1")).scale, QRgb(0xFFFF0000));
        QCOMPARE(at(QStringLiteral("A5")).scale, QRgb(0xFF0000FF));
        const QRgb quarter = at(QStringLiteral("A2")).scale;   // 20 is a quarter of the way from 10 to 50
        QVERIFY(!look(QStringLiteral("B3")).hasFill());
        QVERIFY(look(QStringLiteral("B4")).hasFill() && look(QStringLiteral("B4")).fg == QRgb(0xFFFFC7CE) && look(QStringLiteral("B4")).bold);
        QCOMPARE(look(QStringLiteral("B4")).textColor, QRgb(0xFF9C0006));
        QVERIFY(at(QStringLiteral("C3")).hasBar);
        QCOMPARE(at(QStringLiteral("D1")).icon, 0);
        QCOMPARE(at(QStringLiteral("D3")).icon, 1);
        QCOMPARE(at(QStringLiteral("D5")).icon, 2);
        // the highest value is typed over: the figures are worked out again, and what is shown is another
        e.select(QStringLiteral("A5"));
        e.enter(QStringLiteral("100"));
        QVERIFY(e.settle());
        QVERIFY(at(QStringLiteral("A2")).scale != quarter);
        QVERIFY(at(QStringLiteral("C5")).bar.to > 0.89);
        e.select(QStringLiteral("C5"));
        e.enter(QStringLiteral("1000"));
        QVERIFY(e.settle());
        QVERIFY(at(QStringLiteral("C4")).bar.to < 0.2);   // (40 against 10 to 1000)
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        QVERIFY(at(QStringLiteral("C4")).bar.to > 0.7);
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        QCOMPARE(at(QStringLiteral("A2")).scale, quarter);
        // a row put in above: the rules cover the cells where they have gone (A2:A6), and the new row has none
        QVERIFY(e.win.w.session()->insertRows(0, 0, 1).ok);
        QVERIFY(e.settle());
        QVERIFY(!at(QStringLiteral("A1")).any);
        QCOMPARE(at(QStringLiteral("A2")).scale, QRgb(0xFFFF0000));
        QCOMPARE(at(QStringLiteral("A6")).scale, QRgb(0xFF0000FF));
        QVERIFY(look(QStringLiteral("B5")).hasFill() && !look(QStringLiteral("B4")).hasFill());
        QCOMPARE(g.conditional().iconSetName(g.conditional().at(5, 3).iconSet), QStringLiteral("3TrafficLights1"));
        // saved, and the file has the rules where they are
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), qPrintable(e.win.told.join('|') + e.win.w.statusText()));
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        const QVector<CondRule> &rules = second.w.calculation()->sheet(0).conditionalFormats;
        QCOMPARE(rules.size(), 4);
        QCOMPARE(rangeName(rules[0].ranges[0]), QStringLiteral("A2:A6"));
        QCOMPARE(rangeName(rules[1].ranges[0]), QStringLiteral("B2:B6"));
        QVERIFY(second.w.view()->sheet().conditional().at(5, 0).scale == QRgb(0xFF0000FF));
    }

    // Default Width and Default Row Height: the columns and rows that have no size of their own take it (the others do not), it is one step each, Undo takes it back, and the file has it.
    void theDefaultSizesAreSetUndoneAndSaved()
    {
        EditWindow e;
        QVERIFY(e.open(formatBook()));
        const grid::GridLayout &L = e.view()->sheet().layout();
        const int widthBefore = L.cols.defaultSize(), heightBefore = L.rows.defaultSize();
        CrunchWindow::SizeRequest seen;
        int asked = 0;
        double answer = 20;
        e.win.w.setSizeAsker([&](CrunchWindow::SizeRequest *r) {
            seen = *r;
            ++asked;
            r->value = answer;
            return true;
        });
        // a column and a row of their own
        QVERIFY(e.win.w.session()->resizeColumns(0, 1, 1, [] {
            crunch::EditSession::SizeChange by;
            by.setSize = true;
            by.size = 30;
            return by;
        }(), QStringLiteral("Changing column width")).ok);
        const int ownWidth = L.cols.size(1);
        e.win.w.act(QStringLiteral("format.defaultWidth"))->trigger();
        QCOMPARE(asked, 1);
        QVERIFY(seen.column && seen.standard);
        QVERIFY(L.cols.defaultSize() > widthBefore);                  // (20 characters is wider than the 8 and a bit it was)
        QCOMPARE(L.cols.size(1), ownWidth);                            // (the column that has its own width keeps it)
        QCOMPARE(L.cols.size(5), L.cols.defaultSize());
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Default Width"));
        answer = 30;
        e.win.w.act(QStringLiteral("format.defaultHeight"))->trigger();
        QCOMPARE(asked, 2);
        QVERIFY(!seen.column && seen.standard);
        QVERIFY(L.rows.defaultSize() > heightBefore);
        QCOMPARE(e.win.w.undoStack()->count(), 3);
        // asked again, the dialog starts from what the sheet has (in the units a person is shown)
        e.win.w.act(QStringLiteral("format.defaultHeight"))->trigger();
        QCOMPARE(seen.value, 30.0);
        QCOMPARE(e.win.w.undoStack()->count(), 3);   // (the same size is no step)
        // Undo and Redo
        e.win.w.undoStack()->undo();
        QCOMPARE(L.rows.defaultSize(), heightBefore);
        e.win.w.undoStack()->undo();
        QCOMPARE(L.cols.defaultSize(), widthBefore);
        e.win.w.undoStack()->redo();
        e.win.w.undoStack()->redo();
        QVERIFY(L.cols.defaultSize() > widthBefore && L.rows.defaultSize() > heightBefore);
        // saved, and the file's sheet says it
        QVERIFY(e.settle());
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), qPrintable(e.win.told.join('|')));
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        const SheetFormat f = second.w.calculation()->sheetFormatOf(0);
        QCOMPARE(f.defaultRowHeight, 30.0);
        QVERIFY(f.customHeight);
        QVERIFY(f.defaultColWidth > 20);   // (the width in the file has the padding)
        QCOMPARE(second.w.view()->sheet().layout().cols.defaultSize(), L.cols.defaultSize());
        QCOMPARE(second.w.view()->sheet().layout().rows.defaultSize(), L.rows.defaultSize());
        // a size that is nothing is refused
        answer = 0;
        const int steps = e.win.w.undoStack()->count();
        e.win.w.act(QStringLiteral("format.defaultWidth"))->trigger();
        QCOMPARE(e.win.w.undoStack()->count(), steps);
        QVERIFY(!e.win.told.isEmpty());
    }

    // A limit that stops a conditional format is said in the status bar, once: the rules past the limit on the ranges that are looked at are not shown, and the window says so.
    void aLimitOnConditionalFormatsIsSaidInTheStatusBar()
    {
        EditWindow e;
        QVERIFY(e.open(ruledBook()));
        grid::CondFormats::Limits limits;
        limits.ranges = 2;
        QSignalSpy said(e.view(), &grid::GridView::noticeRaised);
        e.view()->sheet().conditional().setLimits(limits);
        e.view()->viewport()->repaint();
        QApplication::processEvents();
        QVERIFY2(e.win.w.statusText().contains(QStringLiteral("more conditional formats than JeffCrunch shows")), qPrintable(e.win.w.statusText()));
        e.view()->viewport()->repaint();
        QApplication::processEvents();
        QCOMPARE(said.count(), 1);   // (once)
    }

    // The sheet with its rules drawn (JC_SCREENSHOT_COND names a file to keep the picture in): the color scale, the cells over three, the bars, and the icons are on the screen.
    void conditionalFormatsAreOnTheScreen()
    {
        EditWindow e;
        QVERIFY(e.open(ruledBook()));
        e.win.w.resize(900, 420);
        e.view()->setZoom(1.5);
        QApplication::processEvents();
        const QImage shot = e.win.w.grab().toImage();
        QVERIFY(!shot.isNull());
        const QPoint origin = e.view()->viewport()->mapTo(&e.win.w, QPoint(0, 0));
        auto at = [&](int row, int col, double fx, double fy) {
            const QRect r = e.view()->cellRect(row, col);
            return QColor(shot.pixel(origin.x() + r.left() + int(r.width() * fx), origin.y() + r.top() + int(r.height() * fy)));
        };
        QCOMPARE(at(0, 0, 0.5, 0.2).rgb(), QRgb(0xFFFF0000));      // the lowest of the scale: red
        QCOMPARE(at(4, 0, 0.5, 0.2).rgb(), QRgb(0xFF0000FF));      // the highest: blue
        QCOMPARE(at(3, 1, 0.9, 0.15).rgb(), QRgb(0xFFFFC7CE));     // 4 is over 3: the fill of the format
        QVERIFY(at(2, 1, 0.9, 0.15).rgb() == QRgb(0xFFFFFFFF));     // 3 is not
        QVERIFY(at(4, 2, 0.5, 0.5).rgb() != QRgb(0xFFFFFFFF));      // the longest bar
        const QString out = qEnvironmentVariable("JC_SCREENSHOT_COND");
        if (!out.isEmpty()) QVERIFY(shot.save(out));
    }

    // A number format with a locale tag (a date with German names, a currency with a symbol, and a tag the program does not know) is saved and opened again, as .xlsx and as .ods, through the
    // window's own save and open: the code and the shown text are what they were, and a second save of the file read back writes the same parts as the first.
    void aLocaleTaggedFormatSurvivesSaveAndOpen_data()
    {
        QTest::addColumn<QString>("ext");
        QTest::addColumn<QString>("code");
        QTest::addColumn<double>("value");
        QTest::addColumn<QString>("language");   // what an .ods date or time style says of the tag ("" for none)
        for (const char *ext : {"xlsx", "ods"}) {
            const QString e = QString::fromLatin1(ext);
            QTest::addRow("%s date", ext) << e << QStringLiteral("[$-407]dddd, d. mmmm yyyy") << 45000.0 << QStringLiteral("de-DE");
            QTest::addRow("%s time", ext) << e << QStringLiteral("[$-40C]hh:mm:ss") << 0.75 << QStringLiteral("fr-FR");
            QTest::addRow("%s currency", ext) << e << QString::fromUtf8("[$\xe2\x82\xac-407]#,##0.00") << 1234.5 << QString();
            QTest::addRow("%s unknown tag", ext) << e << QStringLiteral("[$-7F7F]0.00") << 1234.5 << QString();
        }
    }
    void aLocaleTaggedFormatSurvivesSaveAndOpen()
    {
        QFETCH(QString, ext);
        QFETCH(QString, code);
        QFETCH(double, value);
        QFETCH(QString, language);
        QString escaped = code.toHtmlEscaped();
        escaped.replace(QLatin1Char('"'), QLatin1String("&quot;"));
        const QByteArray styles = stylesXml(QStringLiteral("<numFmt numFmtId=\"164\" formatCode=\"%1\"/>").arg(escaped), QStringLiteral("<xf numFmtId=\"0\"/><xf numFmtId=\"164\" applyNumberFormat=\"1\"/>"));
        const QByteArray book = buildXlsx({worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\" s=\"1\"><v>%1</v></c></row>").arg(value, 0, 'g', 15))}, QByteArray(), QString(), QString(), styles);
        auto bytesOf = [](const QString &path) {
            QFile f(path);
            return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        };
        auto partsOf = [&](const QByteArray &bytes) {
            QMap<QString, QByteArray> parts, kept;
            jp::readZip(bytes, parts);
            for (const QString &name : ext == QLatin1String("ods") ? QStringList{QStringLiteral("content.xml"), QStringLiteral("styles.xml")}
                                                                    : QStringList{QStringLiteral("xl/styles.xml"), QStringLiteral("xl/worksheets/sheet1.xml")})
                kept.insert(name, parts.value(name));
            return kept;
        };
        EditWindow first;
        QVERIFY(first.open(book));
        QVERIFY(first.settle());
        const QString shownBefore = first.shownAt(QStringLiteral("A1"));
        QVERIFY2(!shownBefore.isEmpty(), "the cell shows something");
        QCOMPARE(first.win.w.session()->formatCodeOf(0, 0, 0), code);
        const QString one = first.folder.dir.filePath(QStringLiteral("one.") + ext);
        QVERIFY(first.win.w.saveAs(one, true));
        QTRY_VERIFY_WITH_TIMEOUT(QFileInfo(one).size() > 0 && !first.win.w.isSaving(), 60000);
        const QByteArray oneBytes = bytesOf(one);
        QVERIFY(!oneBytes.isEmpty());

        EditWindow second;
        QVERIFY(second.open(oneBytes, QStringLiteral("book.") + ext));
        QVERIFY(second.settle());
        const QString codeBack = second.win.w.session()->formatCodeOf(0, 0, 0);
        QCOMPARE(codeBack, code);
        QCOMPARE(second.shownAt(QStringLiteral("A1")), shownBefore);
        const QString two = second.folder.dir.filePath(QStringLiteral("two.") + ext);
        QVERIFY(second.win.w.saveAs(two, true));
        QTRY_VERIFY_WITH_TIMEOUT(QFileInfo(two).size() > 0 && !second.win.w.isSaving(), 60000);
        if (ext == QLatin1String("ods")) {
            QMap<QString, QByteArray> parts;
            QVERIFY(jp::readZip(oneBytes, parts));
            const QByteArray content = parts.value(QStringLiteral("content.xml")) + parts.value(QStringLiteral("styles.xml"));
            const QByteArray wanted = language.isEmpty() ? QByteArray() : "number:language=\"" + language.section(QLatin1Char('-'), 0, 0).toLatin1() + "\" number:country=\"" + language.section(QLatin1Char('-'), 1, 1).toLatin1() + "\"";
            QCOMPARE(content.contains("number:language="), !language.isEmpty());
            if (!language.isEmpty()) QVERIFY2(content.contains(wanted), wanted.constData());
        }
        const QMap<QString, QByteArray> a = partsOf(oneBytes), b = partsOf(bytesOf(two));
        bool same = true;
        for (auto it = a.begin(); it != a.end(); ++it) {
            QVERIFY2(!it.value().isEmpty(), qPrintable(it.key()));
            same = same && it.value() == b.value(it.key());
        }
        QVERIFY2(same, "the second save writes other parts than the first");
    }
};

JP_TEST_CLASS(CrunchFormatTests)
#include "tst_crunch_format.moc"
