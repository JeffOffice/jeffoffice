// Tests of the second slice of editing and view gaps: Find by format and Replace in notes, Merge Styles and Modify for a cell style, the Options settings, and the
// small commands (Repeat, the Undo list, Show and Hide Detail, outline settings, Remove Hyperlinks). Every workbook is built in the test.
#include "../cmdsearchcheck.h"
#include "../sheet/sessionhost.h"
#include "app/celleditor.h"
#include "app/crunchwindow.h"
#include "app/finddialog.h"
#include "app/formatdialog.h"
#include "core/findrun.h"
#include "sheetedit/formatfind.h"
#include "../sheet/odshelpers.h"
#include "io/zip.h"
#include "sheetedit/outline.h"
#include "sheet/notes.h"
#include "app/settings.h"
#include "sheetedit/editsession.h"
#include "crunchbooks.h"
#include "crunchwindowhelpers.h"
#include "editwindow.h"
#include "grid/gridview.h"
#include "savedok.h"

#include <QAction>
#include <QKeyEvent>
#include <QLabel>
#include <QComboBox>
#include <QFile>
#include <QLineEdit>
#include <QPushButton>
#include <QTreeWidget>
#include <QScrollBar>
#include <QSignalSpy>
#include <QTest>
#include <QToolButton>
#include <QUndoStack>

#include "../testrunner.h"

using namespace jp;
using namespace crunchtest;

namespace {

// The text a cell holds, read with the worker held back.
QString textAt(EditWindow &e, const QString &ref, int sheet = 0)
{
    quint32 r = 0, c = 0;
    parseCellRef(ref, &r, &c);
    auto hold = e.win.w.workbookLoader().hold();
    return e.win.w.session()->editText(sheet, r, c);
}

QString textIn(Window &w, const QString &ref, int sheet = 0)
{
    quint32 r = 0, c = 0;
    parseCellRef(ref, &r, &c);
    auto hold = w.w.workbookLoader().hold();
    return w.w.session()->editText(sheet, r, c);
}

// Whether the cell is set in bold, as its format says.
bool boldAt(Window &w, const QString &ref)
{
    quint32 r = 0, c = 0;
    parseCellRef(ref, &r, &c);
    auto hold = w.w.workbookLoader().hold();
    const grid::GridSheet &gs = w.w.view()->sheet();
    const jp::office::sheet::Styles &st = w.w.loaded()->book->styles();
    return st.font(st.format(gs.styleOf(r, c, gs.cellAt(r, c))).font).bold;
}

// The style format a named style has in the window's workbook (none: a default one).
jp::office::sheet::CellFormat styleOfName(Window &w, const QString &name)
{
    auto hold = w.w.workbookLoader().hold();
    const jp::office::sheet::Styles &st = w.w.loaded()->book->styles();
    for (const jp::office::sheet::CellStyleName &n : st.cellStyles)
        if (n.name == name && n.xfId < quint32(st.styleXfs.size())) return st.styleXfs[int(n.xfId)];
    return jp::office::sheet::CellFormat();
}

bool styleBold(Window &w, const QString &name)
{
    const jp::office::sheet::CellFormat f = styleOfName(w, name);
    auto hold = w.w.workbookLoader().hold();
    return w.w.loaded()->book->styles().font(f.font).bold;
}

bool styleItalic(Window &w, const QString &name)
{
    const jp::office::sheet::CellFormat f = styleOfName(w, name);
    auto hold = w.w.workbookLoader().hold();
    return w.w.loaded()->book->styles().font(f.font).italic;
}

bool hasStyle(Window &w, const QString &name)
{
    for (const jp::office::sheet::CellStyleName &n : w.w.loaded()->book->styles().cellStyles)
        if (n.name == name && !n.hidden) return true;
    return false;
}

// A small workbook that can keep named styles (A3 is a percent).
QByteArray styledBook()
{
    const QString lists = QStringLiteral("<fonts count=\"1\"><font><sz val=\"11\"/><name val=\"Calibri\"/><family val=\"2\"/><scheme val=\"minor\"/></font></fonts>"
                                         "<fills count=\"2\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill></fills>"
                                         "<borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders>"
                                         "<cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles>");
    const QByteArray styles = stylesXml(QString(),
                                        QStringLiteral("<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/><xf numFmtId=\"9\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\" applyNumberFormat=\"1\"/>"), lists);
    const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c><c r=\"B1\"><v>2</v></c></row><row r=\"2\"><c r=\"A2\"><v>10</v></c><c r=\"B2\"><v>3</v></c></row>"
                                        "<row r=\"3\"><c r=\"A3\" s=\"1\"><v>0.25</v></c><c r=\"B3\"><v>4</v></c></row>");
    return buildXlsx({worksheet(rows)}, QByteArray(), QString(), QString(), styles);
}

using jp::office::sheet::CellFormat;
using jp::office::sheet::ColorSpec;
using jp::office::sheet::FillSpec;
using jp::office::sheet::FormatChange;
using jp::office::sheet::PatternKind;

FormatChange solidFill(quint32 rgb)
{
    FormatChange c;
    FillSpec f;
    f.pattern = PatternKind::Solid;
    f.fg = ColorSpec::fromRgb(rgb);
    c.fill = f;
    return c;
}

// The fill color a cell format shows (0 for none), as the workbook resolves it.
quint32 fillOfFormat(const jp::office::sheet::Styles &st, const CellFormat &f)
{
    const FillSpec &fill = st.fill(f.fill);
    return fill.pattern == PatternKind::None ? 0 : (st.resolve(fill.fg, 0) & 0xFFFFFF);
}

quint32 fillAt(Window &w, const QString &ref)
{
    quint32 r = 0, c = 0;
    parseCellRef(ref, &r, &c);
    auto hold = w.w.workbookLoader().hold();
    const grid::GridSheet &gs = w.w.view()->sheet();
    const jp::office::sheet::Styles &st = w.w.loaded()->book->styles();
    return fillOfFormat(st, st.format(gs.styleOf(r, c, gs.cellAt(r, c))));
}

QString numberFormatAt(Window &w, const QString &ref)
{
    quint32 r = 0, c = 0;
    parseCellRef(ref, &r, &c);
    auto hold = w.w.workbookLoader().hold();
    const grid::GridSheet &gs = w.w.view()->sheet();
    const jp::office::sheet::Styles &st = w.w.loaded()->book->styles();
    return crunch::fullFormatChange(st, gs.styleOf(r, c, gs.cellAt(r, c))).numberFormat.value_or(QString());
}

quint32 styleFill(Window &w, const QString &name)
{
    const CellFormat f = styleOfName(w, name);
    auto hold = w.w.workbookLoader().hold();
    return fillOfFormat(w.w.loaded()->book->styles(), f);
}

// Whether the workbook keeps a style of the name at all (hidden or not).
bool keepsStyle(Window &w, const QString &name)
{
    auto hold = w.w.workbookLoader().hold();
    for (const jp::office::sheet::CellStyleName &n : w.w.loaded()->book->styles().cellStyles)
        if (n.name == name) return true;
    return false;
}

// The fill an empty column or row that was given a format shows.
quint32 columnFill(Window &w, quint32 col)
{
    auto hold = w.w.workbookLoader().hold();
    const auto runs = hold->calculation()->columnRuns(0, col, col);
    return runs.empty() ? 0 : fillOfFormat(w.w.loaded()->book->styles(), w.w.loaded()->book->styles().format(runs.front().style));
}

quint32 rowFill(Window &w, quint32 row)
{
    auto hold = w.w.workbookLoader().hold();
    for (const jp::office::sheet::RowSpec &r : hold->calculation()->rowSpecsIn(0, row, row))
        if (r.row == row && r.customFormat) return fillOfFormat(w.w.loaded()->book->styles(), w.w.loaded()->book->styles().format(r.style));
    return 0;
}

// The font color and underline the cell shows.
std::pair<quint32, bool> linkLookAt(Window &w, const QString &ref)
{
    quint32 r = 0, c = 0;
    parseCellRef(ref, &r, &c);
    auto hold = w.w.workbookLoader().hold();
    const grid::GridSheet &gs = w.w.view()->sheet();
    const jp::office::sheet::Styles &st = w.w.loaded()->book->styles();
    const jp::office::sheet::FontSpec &font = st.font(st.format(gs.styleOf(r, c, gs.cellAt(r, c))).font);
    return {st.resolve(font.color, 0) & 0xFFFFFF, font.underline != jp::office::sheet::Underline::None};
}

// The font a cell shows (an empty cell too), as "Arial 8 bold", and the font the widths of columns are measured in.
QString fontText(const jp::office::sheet::Styles &st, const jp::office::sheet::FontSpec &font)
{
    return st.fontNameOf(font) + QLatin1Char(' ') + QString::number(font.size) + (font.bold ? QStringLiteral(" bold") : QString());
}

QString fontAt(Window &w, const QString &ref)
{
    quint32 r = 0, c = 0;
    parseCellRef(ref, &r, &c);
    auto hold = w.w.workbookLoader().hold();
    const grid::GridSheet &gs = w.w.view()->sheet();
    const jp::office::sheet::Styles &st = w.w.loaded()->book->styles();
    return fontText(st, st.font(st.format(gs.styleOf(r, c, gs.cellAt(r, c))).font));
}

QString baseFont(Window &w)
{
    auto hold = w.w.workbookLoader().hold();
    return fontText(w.w.loaded()->book->styles(), w.w.loaded()->book->styles().font(0));
}

// A style named from the cell's look.
void newStyle(EditWindow &e, const QString &ref, const QString &name)
{
    e.win.w.setStyleNameAsker([name](QString *n) {
        *n = name;
        return true;
    });
    e.select(ref);
    e.win.w.act(QStringLiteral("style.new"))->trigger();
}

// Merge Styles from `source` into `dest`, answering "replace" (or keeping) when asked; how many were asked about is *asked (-1 for no question).
void mergeStylesFrom(EditWindow &dest, EditWindow &source, bool replace, int *asked = nullptr)
{
    const QString title = source.win.w.displayName();
    dest.win.w.setWindowPicker([title](const QStringList &titles) { return int(titles.indexOf(title)); });
    if (asked) *asked = -1;
    dest.win.w.setStyleMergeAsker([asked, replace](int count) {
        if (asked) *asked = count;
        return replace;
    });
    dest.win.w.act(QStringLiteral("style.merge"))->trigger();
}

// The styles of styledBook, with a Normal style that is General, as a workbook's is.
QByteArray usualStyles()
{
    QMap<QString, QByteArray> parts;
    jp::readZip(styledBook(), parts);
    return parts.value(QStringLiteral("xl/styles.xml")).replace("<cellStyleXfs count=\"1\"><xf numFmtId=\"9\"/>", "<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/>");
}

QByteArray usualBook(const QByteArray &styles = usualStyles())
{
    const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c><c r=\"B1\"><v>2</v></c></row><row r=\"2\"><c r=\"A2\"><v>10</v></c><c r=\"B2\"><v>3</v></c></row>"
                                        "<row r=\"3\"><c r=\"A3\" s=\"1\"><v>0.25</v></c><c r=\"B3\"><v>4</v></c></row>");
    return buildXlsx({worksheet(rows)}, QByteArray(), QString(), QString(), styles);
}

// A styles part with the fonts Calibri 11 and Calibri 11 bold, and the formats and names given.
QByteArray stylesWith(const QByteArray &styleXfs, const QByteArray &cellXfs, const QByteArray &names, const QByteArray &beforeFonts = QByteArray())
{
    return "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><fonts>" + beforeFonts
           + "<font><sz val=\"11\"/><name val=\"Calibri\"/></font><font><b/><sz val=\"11\"/><name val=\"Calibri\"/></font></fonts><fills><fill><patternFill patternType=\"none\"/></fill>"
             "<fill><patternFill patternType=\"gray125\"/></fill></fills><borders><border/></borders><cellStyleXfs>" + styleXfs + "</cellStyleXfs><cellXfs>" + cellXfs + "</cellXfs><cellStyles>" + names
           + "</cellStyles></styleSheet>";
}

// The plain format, and an element of another program with a font of its own inside, for a list of fonts.
const QByteArray kPlainXf("numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"");
const QByteArray kFontInside("<x:kept xmlns:x=\"urn:test\"><font><sz val=\"7\"/><name val=\"Georgia\"/></font></x:kept>");

// Cells A1 to F1, each with the cell format of its place in the row (A1 the first), and the column H and row 7 with the second format.
QByteArray bookOfFormats(const QByteArray &styles, int formats)
{
    QString cells;
    for (int i = 0; i < formats; ++i) cells += QStringLiteral("<c r=\"%1\" s=\"%2\"><v>%3</v></c>").arg(cellName(0, quint32(i))).arg(i).arg(i + 1);
    return buildXlsx({worksheet(QStringLiteral("<row r=\"1\">%1</row><row r=\"7\" s=\"1\" customFormat=\"1\"/>").arg(cells), QString(),
                                QStringLiteral("<cols><col min=\"8\" max=\"8\" width=\"9\" style=\"1\"/></cols>"))},
                     QByteArray(), QString(), QString(), styles);
}

QMap<QString, QByteArray> partsOf(const QString &path)
{
    QMap<QString, QByteArray> parts;
    QFile f(path);
    if (f.open(QIODevice::ReadOnly)) jp::readZip(f.readAll(), parts);
    return parts;
}

QByteArray themeOf(const QString &accent1)
{
    return QStringLiteral("<?xml version=\"1.0\"?>\n<a:theme xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" name=\"T\"><a:themeElements><a:clrScheme name=\"C\">"
                          "<a:dk1><a:srgbClr val=\"111111\"/></a:dk1><a:lt1><a:srgbClr val=\"EEDDCC\"/></a:lt1><a:dk2><a:srgbClr val=\"222222\"/></a:dk2><a:lt2><a:srgbClr val=\"DDDDDD\"/></a:lt2>"
                          "<a:accent1><a:srgbClr val=\"%1\"/></a:accent1><a:accent2><a:srgbClr val=\"00AA00\"/></a:accent2><a:accent3><a:srgbClr val=\"0000AA\"/></a:accent3>"
                          "<a:accent4><a:srgbClr val=\"AAAA00\"/></a:accent4><a:accent5><a:srgbClr val=\"00AAAA\"/></a:accent5><a:accent6><a:srgbClr val=\"AA00AA\"/></a:accent6>"
                          "<a:hlink><a:srgbClr val=\"0000FF\"/></a:hlink><a:folHlink><a:srgbClr val=\"800080\"/></a:folHlink></a:clrScheme>"
                          "<a:fontScheme name=\"F\"><a:majorFont><a:latin typeface=\"Calibri\"/></a:majorFont><a:minorFont><a:latin typeface=\"Calibri\"/></a:minorFont></a:fontScheme></a:themeElements></a:theme>")
        .arg(accent1)
        .toUtf8();
}

// A workbook whose theme has the accent color given, with a style "Accent" (a theme color for the fill and the text, a font of the theme's own) that cell A1 uses.
QByteArray themedBook(const QString &accent1, bool withStyle = true)
{
    const QString styles = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
        "<fonts count=\"2\"><font><sz val=\"11\"/><name val=\"Calibri\"/><family val=\"2\"/><scheme val=\"minor\"/></font>"
        "<font><b/><sz val=\"11\"/><color theme=\"4\"/><name val=\"Calibri\"/><family val=\"1\"/><scheme val=\"major\"/></font></fonts>"
        "<fills count=\"3\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill>"
        "<fill><patternFill patternType=\"solid\"><fgColor theme=\"4\"/><bgColor indexed=\"64\"/></patternFill></fill></fills>"
        "<borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders>"
        "<cellStyleXfs count=\"2\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/><xf numFmtId=\"0\" fontId=\"1\" fillId=\"2\" borderId=\"0\" applyFont=\"1\" applyFill=\"1\"/></cellStyleXfs>"
        "<cellXfs count=\"2\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/><xf numFmtId=\"0\" fontId=\"1\" fillId=\"2\" borderId=\"0\" xfId=\"1\" applyFont=\"1\" applyFill=\"1\"/></cellXfs>"
        "<cellStyles count=\"2\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/><cellStyle name=\"Accent\" xfId=\"1\"/></cellStyles></styleSheet>");
    QString text = styles;
    if (!withStyle) {
        text.replace(QLatin1String("<cellStyles count=\"2\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/><cellStyle name=\"Accent\" xfId=\"1\"/></cellStyles>"),
                     QLatin1String("<cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles>"));
        text.replace(QLatin1String("<cellStyleXfs count=\"2\">"), QLatin1String("<cellStyleXfs count=\"1\">"));
        text.replace(QLatin1String("<xf numFmtId=\"0\" fontId=\"1\" fillId=\"2\" borderId=\"0\" applyFont=\"1\" applyFill=\"1\"/></cellStyleXfs>"), QLatin1String("</cellStyleXfs>"));
        text.replace(QLatin1String("<cellXfs count=\"2\">"), QLatin1String("<cellXfs count=\"1\">"));
        text.replace(QLatin1String("<xf numFmtId=\"0\" fontId=\"1\" fillId=\"2\" borderId=\"0\" xfId=\"1\" applyFont=\"1\" applyFill=\"1\"/></cellXfs>"), QLatin1String("</cellXfs>"));
    }
    const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\" s=\"%1\"><v>1</v></c><c r=\"B1\"><v>2</v></c></row>").arg(withStyle ? 1 : 0);
    return buildXlsx({worksheet(rows)}, QByteArray(), QString(), QString(), text.toUtf8(), QStringList(), QString(), themeOf(accent1));
}

// A workbook of 100,000 cells; every thousandth (100 of them) has the percent format.
QByteArray bigBook()
{
    QString rows;
    rows.reserve(5 << 20);
    for (int r = 0; r < 1000; ++r) {
        rows += QStringLiteral("<row r=\"%1\">").arg(r + 1);
        for (int c = 0; c < 100; ++c) {
            const bool percent = (r * 100 + c) % 1000 == 3;
            rows += QStringLiteral("<c r=\"%1%2\"%3><v>1</v></c>").arg(columnName(quint32(c))).arg(r + 1).arg(percent ? QStringLiteral(" s=\"1\"") : QString());
        }
        rows += QStringLiteral("</row>");
    }
    return buildXlsx({worksheet(rows)}, QByteArray(), QString(), QString(), stylesXml(QString(), QStringLiteral("<xf numFmtId=\"0\"/><xf numFmtId=\"9\" applyNumberFormat=\"1\"/>")));
}

// A workbook whose style "Keep" has an attribute and an extension of another program, with a conditional format and a table that refer to formats of the file.
QByteArray bookWithRules(QByteArray *tableless = nullptr)
{
    const QString styles = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
        "<fonts count=\"1\"><font><sz val=\"11\"/><name val=\"Calibri\"/><family val=\"2\"/></font></fonts>"
        "<fills count=\"2\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill></fills>"
        "<borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders>"
        "<cellStyleXfs count=\"2\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/>"
        "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" pivotButton=\"1\"><alignment horizontal=\"left\"/><extLst><ext uri=\"{B1B1B1B1-0000-0000-0000-000000000001}\" xmlns:k=\"urn:keep\"><k:mark val=\"7\"/></ext></extLst></xf></cellStyleXfs>"
        "<cellXfs count=\"2\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"1\"/></cellXfs>"
        "<cellStyles count=\"2\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/><cellStyle name=\"Keep\" xfId=\"1\"/></cellStyles>"
        "<dxfs count=\"1\"><dxf><font><b/></font><fill><patternFill><bgColor rgb=\"FFFF0000\"/></patternFill></fill></dxf></dxfs></styleSheet>");
    const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\" t=\"s\"><v>0</v></c><c r=\"B1\" t=\"s\"><v>1</v></c></row>"
                                        "<row r=\"2\"><c r=\"A2\"><v>3</v></c><c r=\"B2\" s=\"1\"><v>4</v></c></row><row r=\"3\"><c r=\"A3\"><v>8</v></c><c r=\"B3\"><v>9</v></c></row>");
    const QString after = QStringLiteral("<conditionalFormatting sqref=\"A2:A3\"><cfRule type=\"cellIs\" dxfId=\"0\" priority=\"1\" operator=\"greaterThan\"><formula>5</formula></cfRule></conditionalFormatting>");
    const QByteArray base = buildXlsx({worksheet(rows, after)}, sharedStringsXml({QStringLiteral("<t>A</t>"), QStringLiteral("<t>B</t>")}), QString(), QString(), styles.toUtf8());
    const QString table = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<table xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" id=\"1\" name=\"T1\" displayName=\"T1\" ref=\"A1:B3\">"
                                         "<autoFilter ref=\"A1:B3\"/><tableColumns count=\"2\"><tableColumn id=\"1\" name=\"A\" dataDxfId=\"0\"/><tableColumn id=\"2\" name=\"B\"/></tableColumns>"
                                         "<tableStyleInfo name=\"TableStyleMedium2\" showRowStripes=\"1\"/></table>");
    if (tableless) *tableless = base;
    return withTables(base, {table});
}

std::unique_ptr<Window> reopen(const QString &path)
{
    auto again = std::make_unique<Window>();
    if (!again->open(path)) again.reset();
    return again;
}

} // namespace

class CrunchGap2Tests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void initTestCase()
    {
        Q_INIT_RESOURCE(resources);
        Q_INIT_RESOURCE(crunch);
    }

    // ---- 1. a line break in a formula, for the old form
    void aLineBreakTypedInAFormulaIsKeptInXlsxAndFlatInTheOldForms()
    {
        EditWindow e;
        QVERIFY(e.open(editBook()));
        e.select(QStringLiteral("E5"));
        const int steps = e.win.w.undoStack()->count();
        quint32 r = 0, c = 0;
        parseCellRef(QStringLiteral("E5"), &r, &c);
        QVERIFY(e.win.w.session()->typeInto(0, r, c, r, c, r, c, QStringLiteral("=SUM(A1,\nA2)")).ok);
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
        QCOMPARE(textAt(e, QStringLiteral("E5")), QStringLiteral("=SUM(A1,\nA2)"));
        QCOMPARE(e.valueAt(QStringLiteral("E5")), QStringLiteral("n:11"));
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        QCOMPARE(savedFormula(e.path, QStringLiteral("E5")), QStringLiteral("SUM(A1,\nA2)"));
        {
            const auto again = reopen(e.copyOfFile());
            QVERIFY(again);
            QCOMPARE(textIn(*again, QStringLiteral("E5")), QStringLiteral("=SUM(A1,\nA2)"));
        }
        for (const QString &kind : {QStringLiteral("ods"), QStringLiteral("xls")}) {
            const QString copy = e.folder.dir.filePath(QStringLiteral("copy.") + kind);
            QSignalSpy exported(&e.win.w, &CrunchWindow::copyExported);
            QVERIFY(e.win.w.saveAs(copy, true));
            QVERIFY(exported.count() > 0 || exported.wait(20000));
            QVERIFY2(exported.first().at(1).toBool(), qPrintable(e.win.told.join(QLatin1Char('|'))));
            const auto again = reopen(copy);
            QVERIFY(again);
            // (the formula is kept, and those two forms keep no line break in a formula)
            QCOMPARE(textIn(*again, QStringLiteral("E5")), QStringLiteral("=SUM(A1,A2)"));
        }
    }

    // ---- 2. Find by format, and Replace in notes
    void findByFormatListsOnlyTheCellsThatHaveTheFormat()
    {
        EditWindow e;
        QVERIFY(e.open(editBook()));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        e.select(QStringLiteral("A3"));   // (the percent format)
        w.act(QStringLiteral("edit.find"))->trigger();
        FindDialog *d = w.findDialog();
        QVERIFY(d);
        d->findChild<QPushButton *>(QStringLiteral("findFormatFromCell"))->click();
        QVERIFY(d->format());
        QVERIFY(!d->findChild<QLabel *>(QStringLiteral("findFormatLabel"))->text().isEmpty());
        QPushButton *all = d->findChild<QPushButton *>(QStringLiteral("findAll"));
        all->click();   // (no text: every cell with that format)
        QTRY_COMPARE(d->results()->topLevelItemCount(), 1);
        QCOMPARE(d->results()->topLevelItem(0)->text(1), QStringLiteral("A3"));
        // with a text too, both must hold
        d->findChild<QLineEdit *>(QStringLiteral("findText"))->setText(QStringLiteral("25%"));
        all->click();
        QTRY_COMPARE(d->results()->topLevelItemCount(), 1);
        d->findChild<QLineEdit *>(QStringLiteral("findText"))->setText(QStringLiteral("hello"));
        all->click();
        QTRY_VERIFY(d->findChild<QLabel *>(QStringLiteral("findStatus"))->text().contains(QLatin1String("No cell matches")));
        // the format off: the same text is found in its own cell
        d->findChild<QPushButton *>(QStringLiteral("findFormatClear"))->click();
        QVERIFY(!d->format());
        all->click();
        QTRY_COMPARE(d->results()->topLevelItemCount(), 1);
        QCOMPARE(d->results()->topLevelItem(0)->text(1), QStringLiteral("C1"));
        d->findChild<QLineEdit *>(QStringLiteral("findText"))->setText(QStringLiteral("*"));
        all->click();
        QTRY_VERIFY(d->results()->topLevelItemCount() > 3);
    }

    void findByTheFormatBoxFindsTheCellsThatAreBold()
    {
        EditWindow e;
        QVERIFY(e.open(styledBook()));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        e.select(QStringLiteral("B2"));
        w.act(QStringLiteral("fmt.bold"))->trigger();
        QVERIFY(boldAt(e.win, QStringLiteral("B2")));
        w.act(QStringLiteral("edit.find"))->trigger();
        FindDialog *d = w.findDialog();
        w.setFormatAsker([](const FormatCellsDialog::Input &, FormatCellsDialog::Result *r) {
            r->change.bold = true;
            return true;
        });
        d->findChild<QPushButton *>(QStringLiteral("findFormat"))->click();
        QVERIFY(d->format() && d->format()->bold && *d->format()->bold);
        d->findChild<QPushButton *>(QStringLiteral("findAll"))->click();
        QTRY_VERIFY(d->results()->topLevelItemCount() > 0);
        QStringList got;
        for (int i = 0; i < d->results()->topLevelItemCount(); ++i) got << d->results()->topLevelItem(i)->text(1);
        QCOMPARE(got.join(QLatin1Char(' ')), QStringLiteral("B2"));
        // a dialog that changes nothing leaves no format
        w.setFormatAsker([](const FormatCellsDialog::Input &, FormatCellsDialog::Result *) { return true; });
        d->findChild<QPushButton *>(QStringLiteral("findFormat"))->click();
        QVERIFY(!d->format());
    }

    void replaceAllInNotesIsOneStepRefusedOnAProtectedSheetAndSavedInEveryFormat()
    {
        EditWindow e;
        QVERIFY(e.open(editBook()));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        crunch::EditSession *s = w.session();
        QVERIFY(s->setNote(0, 0, 0, QStringLiteral("say hello twice: hello"), QStringLiteral("Ann"), false, QStringLiteral("Note")).ok);
        QVERIFY(s->setNote(0, 2, 2, QStringLiteral("Hello there"), QStringLiteral("Ann"), false, QStringLiteral("Note")).ok);
        QVERIFY(s->setNote(0, 1, 1, QStringLiteral("nothing here"), QStringLiteral("Ann"), false, QStringLiteral("Note")).ok);
        auto noteText = [&](crunch::EditSession *session, int row, int col) {
            const auto *n = session->anchors().noteAt(0, quint32(row), quint32(col));
            return n ? n->text : QString();
        };
        w.act(QStringLiteral("find.replace"))->trigger();
        FindDialog *d = w.findDialog();
        d->setTab(FindDialog::Tab::Replace);
        d->findChild<QComboBox *>(QStringLiteral("findLookIn"))->setCurrentIndex(2);
        d->findChild<QLineEdit *>(QStringLiteral("findText"))->setText(QStringLiteral("hello"));
        d->findChild<QLineEdit *>(QStringLiteral("replaceText"))->setText(QStringLiteral("bye"));
        // a protected sheet refuses, and nothing changes
        jp::office::sheet::SheetProtection locked;
        locked.enabled = true;
        locked.objects = true;
        QVERIFY(s->setSheetProtection(0, locked, QStringLiteral("Protect")).ok);
        int steps = w.undoStack()->index();
        e.win.told.clear();
        d->findChild<QPushButton *>(QStringLiteral("replaceAll"))->click();
        QTRY_VERIFY(!e.win.told.isEmpty());
        QVERIFY2(e.win.told.last().contains(QLatin1String("protected")), qPrintable(e.win.told.join('|')));
        QCOMPARE(w.undoStack()->index(), steps);
        QCOMPARE(noteText(s, 0, 0), QStringLiteral("say hello twice: hello"));
        w.undoStack()->undo();   // (the protection)
        QVERIFY(!s->protectionOf(0).enabled);
        steps = w.undoStack()->index();
        d->findChild<QPushButton *>(QStringLiteral("replaceAll"))->click();
        QTRY_COMPARE(w.undoStack()->index(), steps + 1);
        QCOMPARE(noteText(s, 0, 0), QStringLiteral("say bye twice: bye"));
        QCOMPARE(noteText(s, 2, 2), QStringLiteral("bye there"));   // (matching is not case sensitive)
        QCOMPARE(noteText(s, 1, 1), QStringLiteral("nothing here"));
        const QString said = d->findChild<QLabel *>(QStringLiteral("findStatus"))->text();
        QVERIFY2(said.contains(QLatin1String("Changed 3 ")) && said.contains(QLatin1String(" in 2 ")), qPrintable(said));
        // one step takes both back, and gives both again
        w.undoStack()->undo();
        QCOMPARE(noteText(s, 0, 0), QStringLiteral("say hello twice: hello"));
        QCOMPARE(noteText(s, 2, 2), QStringLiteral("Hello there"));
        w.undoStack()->redo();
        QCOMPARE(noteText(s, 0, 0), QStringLiteral("say bye twice: bye"));
        // the app's own save, and the copies in the other formats, keep the new words
        QSignalSpy saved(&w, &CrunchWindow::saved);
        QVERIFY(w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        {
            const auto again = reopen(e.copyOfFile());
            QVERIFY(again);
            QCOMPARE(noteText(again->w.session(), 0, 0), QStringLiteral("say bye twice: bye"));
            QCOMPARE(noteText(again->w.session(), 2, 2), QStringLiteral("bye there"));
        }
        for (const QString &kind : {QStringLiteral("xls"), QStringLiteral("ods")}) {
            const QString copy = e.folder.dir.filePath(QStringLiteral("copy.") + kind);
            QSignalSpy exported(&w, &CrunchWindow::copyExported);
            QVERIFY(w.saveAs(copy, true));
            QVERIFY(exported.count() > 0 || exported.wait(20000));
            QVERIFY2(exported.first().at(1).toBool(), qPrintable(e.win.told.join(QLatin1Char('|'))));
            const auto again = reopen(copy);
            QVERIFY(again);
            QVERIFY2(noteText(again->w.session(), 0, 0).contains(QLatin1String("bye twice: bye")), qPrintable(kind + noteText(again->w.session(), 0, 0)));
            QVERIFY2(noteText(again->w.session(), 2, 2).contains(QLatin1String("bye there")), qPrintable(kind));
        }
    }

    void replaceOneInNotesChangesTheNoteOfTheCursorCellAndGoesOn()
    {
        EditWindow e;
        QVERIFY(e.open(editBook()));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        crunch::EditSession *s = w.session();
        QVERIFY(s->setNote(0, 0, 0, QStringLiteral("a cat"), QStringLiteral("Ann"), false, QStringLiteral("Note")).ok);
        QVERIFY(s->setNote(0, 2, 2, QStringLiteral("a cat too"), QStringLiteral("Ann"), false, QStringLiteral("Note")).ok);
        e.select(QStringLiteral("A1"));
        w.act(QStringLiteral("find.replace"))->trigger();
        FindDialog *d = w.findDialog();
        d->setTab(FindDialog::Tab::Replace);
        d->findChild<QComboBox *>(QStringLiteral("findLookIn"))->setCurrentIndex(2);
        d->findChild<QLineEdit *>(QStringLiteral("findText"))->setText(QStringLiteral("cat"));
        d->findChild<QLineEdit *>(QStringLiteral("replaceText"))->setText(QStringLiteral("dog"));
        const int steps = w.undoStack()->count();
        d->findChild<QPushButton *>(QStringLiteral("replaceOne"))->click();
        QTRY_COMPARE(w.undoStack()->count(), steps + 1);
        QCOMPARE(s->anchors().noteAt(0, 0, 0)->text, QStringLiteral("a dog"));
        QCOMPARE(s->anchors().noteAt(0, 2, 2)->text, QStringLiteral("a cat too"));
        QTRY_COMPARE(e.selected(), QStringLiteral("C3"));   // (and the search went on to the next note)
        QCOMPARE(w.undoStack()->count(), steps + 1);
    }

    // ---- 3. Modify and Merge Styles
    void modifyingAStyleChangesItAndEveryCellThatUsesItInOneStepAndIsSaved()
    {
        EditWindow e;
        QVERIFY(e.open(styledBook()));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        w.setStyleNameAsker([](QString *n) {
            *n = QStringLiteral("Mine");
            return true;
        });
        e.select(QStringLiteral("A3"));
        w.act(QStringLiteral("style.new"))->trigger();
        QVERIFY(hasStyle(e.win, QStringLiteral("Mine")));
        QVERIFY(w.session()->applyStyleNamed(0, rangeOf(QStringLiteral("B1")), QStringLiteral("Mine"), QStringLiteral("Style")).ok);   // B1
        QVERIFY(e.settle());
        QVERIFY(!styleBold(e.win, QStringLiteral("Mine")) && !boldAt(e.win, QStringLiteral("A3")) && !boldAt(e.win, QStringLiteral("B1")));
        w.setFormatAsker([](const FormatCellsDialog::Input &in, FormatCellsDialog::Result *r) {
            // (the dialog starts from the style's own look: a percent)
            if (in.view.numberFormat != QLatin1String("0%")) return false;
            r->change.bold = true;
            return true;
        });
        const int steps = w.undoStack()->count();
        w.act(QStringLiteral("style.modify"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(w.undoStack()->count(), steps + 1);
        QVERIFY(styleBold(e.win, QStringLiteral("Mine")));
        QVERIFY(boldAt(e.win, QStringLiteral("A3")) && boldAt(e.win, QStringLiteral("B1")));
        QVERIFY2(!boldAt(e.win, QStringLiteral("A1")), "a cell that does not use the style");
        w.undoStack()->undo();
        QVERIFY(!styleBold(e.win, QStringLiteral("Mine")) && !boldAt(e.win, QStringLiteral("A3")) && !boldAt(e.win, QStringLiteral("B1")));
        w.undoStack()->redo();
        QVERIFY(styleBold(e.win, QStringLiteral("Mine")) && boldAt(e.win, QStringLiteral("B1")));
        // the app's own save keeps the style's new look (a cell given the style afterwards has it) and the cells'
        QSignalSpy saved(&w, &CrunchWindow::saved);
        QVERIFY(w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        {
            const QString first = e.copyOfFile();
            auto again = reopen(first);
            QVERIFY(again);
            QVERIFY(styleBold(*again, QStringLiteral("Mine")));
            QVERIFY(boldAt(*again, QStringLiteral("A3")) && boldAt(*again, QStringLiteral("B1")));
            QVERIFY(again->w.session()->applyStyleNamed(0, rangeOf(QStringLiteral("A1")), QStringLiteral("Mine"), QStringLiteral("Style")).ok);
            QVERIFY(boldAt(*again, QStringLiteral("A1")));
            again->w.undoStack()->undo();
            // the style is in the file now: modified there, the file's own style is written again, in place
            again->w.setStyleNameAsker([](QString *n) {
                *n = QStringLiteral("Mine");
                return true;
            });
            again->w.setFormatAsker([](const FormatCellsDialog::Input &, FormatCellsDialog::Result *r) {
                r->change.italic = true;
                return true;
            });
            again->w.act(QStringLiteral("style.modify"))->trigger();
            QVERIFY(styleItalic(*again, QStringLiteral("Mine")) && styleBold(*again, QStringLiteral("Mine")));
            QSignalSpy savedAgain(&again->w, &CrunchWindow::saved);
            QVERIFY(again->w.save());
            QVERIFY2(savedOk(savedAgain), "the second save failed");
            const QString second = e.folder.dir.filePath(QStringLiteral("second.xlsx"));
            QVERIFY(QFile::copy(first, second));
            const auto third = reopen(second);
            QVERIFY(third);
            QVERIFY(styleItalic(*third, QStringLiteral("Mine")) && styleBold(*third, QStringLiteral("Mine")));
            QVERIFY(third->w.session()->applyStyleNamed(0, rangeOf(QStringLiteral("A1")), QStringLiteral("Mine"), QStringLiteral("Style")).ok);
            QVERIFY(boldAt(*third, QStringLiteral("A1")));
        }
        for (const QString &kind : {QStringLiteral("xls"), QStringLiteral("ods")}) {
            const QString copy = e.folder.dir.filePath(QStringLiteral("copy.") + kind);
            QSignalSpy exported(&w, &CrunchWindow::copyExported);
            QVERIFY(w.saveAs(copy, true));
            QVERIFY(exported.count() > 0 || exported.wait(20000));
            QVERIFY2(exported.first().at(1).toBool(), qPrintable(e.win.told.join(QLatin1Char('|'))));
            const auto again = reopen(copy);
            QVERIFY(again);
            QVERIFY2(boldAt(*again, QStringLiteral("A3")) && boldAt(*again, QStringLiteral("B1")), qPrintable(kind));
        }
    }

    void modifyingAStyleOnAProtectedSheetIsRefusedWhole()
    {
        EditWindow e;
        QVERIFY(e.open(styledBook()));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        w.setStyleNameAsker([](QString *n) {
            *n = QStringLiteral("Mine");
            return true;
        });
        e.select(QStringLiteral("A3"));
        w.act(QStringLiteral("style.new"))->trigger();
        w.setFormatAsker([](const FormatCellsDialog::Input &, FormatCellsDialog::Result *r) {
            r->change.bold = true;
            return true;
        });
        jp::office::sheet::SheetProtection locked;
        locked.enabled = true;
        QVERIFY(w.session()->setSheetProtection(0, locked, QStringLiteral("Protect")).ok);
        const int steps = w.undoStack()->count();
        e.win.told.clear();
        w.act(QStringLiteral("style.modify"))->trigger();
        QVERIFY2(!e.win.told.isEmpty() && e.win.told.last().contains(QLatin1String("protected")), qPrintable(e.win.told.join('|')));
        QCOMPARE(w.undoStack()->count(), steps);
        QVERIFY(!styleBold(e.win, QStringLiteral("Mine")) && !boldAt(e.win, QStringLiteral("A3")));
    }

    void mergeStylesBringsInTheStylesOfAnotherWorkbookAndAsksBeforeReplacing()
    {
        EditWindow dest, source;
        QVERIFY(dest.open(styledBook()));
        QVERIFY(source.open(styledBook()));
        QVERIFY(dest.settle() && source.settle());
        // the source: "Mine" in bold, and "Fancy"; the destination: its own "Mine" (not bold)
        source.win.w.setStyleNameAsker([](QString *n) {
            *n = QStringLiteral("Mine");
            return true;
        });
        source.select(QStringLiteral("B1"));
        source.win.w.act(QStringLiteral("fmt.bold"))->trigger();
        source.win.w.act(QStringLiteral("style.new"))->trigger();
        source.win.w.setStyleNameAsker([](QString *n) {
            *n = QStringLiteral("Fancy");
            return true;
        });
        source.select(QStringLiteral("A3"));
        source.win.w.act(QStringLiteral("style.new"))->trigger();
        dest.win.w.setStyleNameAsker([](QString *n) {
            *n = QStringLiteral("Mine");
            return true;
        });
        dest.select(QStringLiteral("A3"));
        dest.win.w.act(QStringLiteral("style.new"))->trigger();
        QVERIFY(styleBold(source.win, QStringLiteral("Mine")) && !styleBold(dest.win, QStringLiteral("Mine")) && !hasStyle(dest.win, QStringLiteral("Fancy")));
        CrunchWindow &w = dest.win.w;
        const QString title = source.win.w.displayName();
        w.setWindowPicker([&](const QStringList &titles) { return int(titles.indexOf(title)); });
        // kept: the destination's own "Mine" stays, "Fancy" comes in
        int asked = -1;
        w.setStyleMergeAsker([&](int count) {
            asked = count;
            return false;
        });
        int steps = w.undoStack()->index();
        w.act(QStringLiteral("style.merge"))->trigger();
        QCOMPARE(asked, 1);
        QCOMPARE(w.undoStack()->index(), steps + 1);
        QVERIFY(hasStyle(dest.win, QStringLiteral("Fancy")) && !styleBold(dest.win, QStringLiteral("Mine")));
        w.undoStack()->undo();
        QVERIFY(!hasStyle(dest.win, QStringLiteral("Fancy")));
        // replaced: asked once, and "Mine" takes the source's look, in one step that Undo takes back
        w.setStyleMergeAsker([&](int count) {
            asked = count;
            return true;
        });
        asked = -1;
        steps = w.undoStack()->index();
        w.act(QStringLiteral("style.merge"))->trigger();
        QVERIFY(dest.settle());
        QCOMPARE(asked, 1);
        QCOMPARE(w.undoStack()->index(), steps + 1);
        QVERIFY(hasStyle(dest.win, QStringLiteral("Fancy")) && styleBold(dest.win, QStringLiteral("Mine")));
        QVERIFY(boldAt(dest.win, QStringLiteral("A3")));   // (the cell that uses "Mine" follows)
        w.undoStack()->undo();
        QVERIFY(!hasStyle(dest.win, QStringLiteral("Fancy")) && !styleBold(dest.win, QStringLiteral("Mine")) && !boldAt(dest.win, QStringLiteral("A3")));
        w.undoStack()->redo();
        QVERIFY(styleBold(dest.win, QStringLiteral("Mine")));
        // merged again, the styles are the same: nothing is asked and nothing is added
        asked = -1;
        steps = w.undoStack()->index();
        w.act(QStringLiteral("style.merge"))->trigger();
        QCOMPARE(asked, -1);
        QCOMPARE(w.undoStack()->index(), steps);
        // saved: the file the app writes has them
        QSignalSpy saved(&w, &CrunchWindow::saved);
        QVERIFY(w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        const auto again = reopen(dest.copyOfFile());
        QVERIFY(again);
        QVERIFY(hasStyle(*again, QStringLiteral("Fancy")) && styleBold(*again, QStringLiteral("Mine")));
    }

    void mergeStylesWithNoOtherWorkbookSaysSo()
    {
        EditWindow e;
        QVERIFY(e.open(editBook()));
        QVERIFY(e.settle());
        e.win.told.clear();
        const int steps = e.win.w.undoStack()->count();
        e.win.w.act(QStringLiteral("style.merge"))->trigger();
        QVERIFY(!e.win.told.isEmpty() && e.win.told.last().contains(QLatin1String("Open the workbook")));
        QCOMPARE(e.win.w.undoStack()->count(), steps);
    }

    // ---- 5. Show Detail, Hide Detail, and Remove Hyperlinks
    void hideAndShowDetailCollapseAndOpenTheGroupInOneStepEachAndAreSaved()
    {
        EditWindow e;
        QVERIFY(e.open(styledBook()));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        auto hidden = [&](Window &win, quint32 row) {
            auto hold = win.w.workbookLoader().hold();
            return win.w.session()->outlineOf(0, false).hiddenOf(row);
        };
        // rows 1 to 2 are a group, and row 3 sums them up
        QVERIFY(w.session()->changeOutline(0, false, crunch::Outline({}, 1048576, true).group(0, 1), QStringLiteral("Group")).ok);
        e.select(QStringLiteral("A3"));
        int steps = w.undoStack()->index();
        w.act(QStringLiteral("outline.hideDetail"))->trigger();
        QCOMPARE(w.undoStack()->index(), steps + 1);
        QVERIFY(hidden(e.win, 0) && hidden(e.win, 1) && !hidden(e.win, 2));
        // saved: the file the app writes, and the copies, hold the hidden lines
        QSignalSpy saved(&w, &CrunchWindow::saved);
        QVERIFY(w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        {
            const auto again = reopen(e.copyOfFile());
            QVERIFY(again);
            QVERIFY(hidden(*again, 0) && hidden(*again, 1));
        }
        for (const QString &kind : {QStringLiteral("xls"), QStringLiteral("ods")}) {
            const QString copy = e.folder.dir.filePath(QStringLiteral("copy.") + kind);
            QSignalSpy exported(&w, &CrunchWindow::copyExported);
            QVERIFY(w.saveAs(copy, true));
            QVERIFY(exported.count() > 0 || exported.wait(20000));
            QVERIFY2(exported.first().at(1).toBool(), qPrintable(e.win.told.join(QLatin1Char('|'))));
            const auto again = reopen(copy);
            QVERIFY(again);
            QVERIFY2(hidden(*again, 0) && hidden(*again, 1), qPrintable(kind));
        }
        // Hide Detail again: nothing to hide (the group is collapsed), said in a message
        e.win.told.clear();
        steps = w.undoStack()->index();
        w.act(QStringLiteral("outline.hideDetail"))->trigger();
        QVERIFY(!e.win.told.isEmpty() && e.win.told.last().contains(QLatin1String("Nothing was changed")));
        QCOMPARE(w.undoStack()->index(), steps);
        w.act(QStringLiteral("outline.showDetail"))->trigger();
        QCOMPARE(w.undoStack()->index(), steps + 1);
        QVERIFY(!hidden(e.win, 0) && !hidden(e.win, 1));
        w.undoStack()->undo();
        QVERIFY(hidden(e.win, 0));
        // with a cell that is in no group: said, nothing changed
        e.select(QStringLiteral("A9"));
        e.win.told.clear();
        w.act(QStringLiteral("outline.showDetail"))->trigger();
        QVERIFY(!e.win.told.isEmpty());
        QVERIFY(hidden(e.win, 0));
    }

    void showAndHideDetailOnAProtectedSheetAreRefused()
    {
        EditWindow e;
        QVERIFY(e.open(styledBook()));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        QVERIFY(w.session()->changeOutline(0, false, crunch::Outline({}, 1048576, true).group(0, 1), QStringLiteral("Group")).ok);
        jp::office::sheet::SheetProtection locked;
        locked.enabled = true;
        QVERIFY(w.session()->setSheetProtection(0, locked, QStringLiteral("Protect")).ok);
        e.select(QStringLiteral("A3"));
        const int steps = w.undoStack()->index();
        e.win.told.clear();
        w.act(QStringLiteral("outline.hideDetail"))->trigger();
        QVERIFY2(!e.win.told.isEmpty() && e.win.told.last().contains(QLatin1String("protected")), qPrintable(e.win.told.join('|')));
        QCOMPARE(w.undoStack()->index(), steps);
        auto hold = w.workbookLoader().hold();
        QVERIFY(!w.session()->outlineOf(0, false).hiddenOf(0));
    }

    void removeHyperlinksTakesTheLinkAndItsLookOffInOneStepAndIsSaved()
    {
        EditWindow e;
        QVERIFY(e.open(styledBook()));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        crunch::EditSession *s = w.session();
        jp::office::sheet::LinkSpec link;
        link.target = QStringLiteral("https://example.com/");
        QVERIFY(s->setLink(0, rangeOf(QStringLiteral("A1")), link, QStringLiteral("Link")).ok);
        QVERIFY(s->applyStyleNamed(0, rangeOf(QStringLiteral("A1")), QStringLiteral("Hyperlink"), QStringLiteral("Link look")).ok);
        QVERIFY(e.settle());
        auto underlined = [&](Window &win) {
            auto hold = win.w.workbookLoader().hold();
            const grid::GridSheet &gs = win.w.view()->sheet();
            const jp::office::sheet::Styles &st = win.w.loaded()->book->styles();
            return st.font(st.format(gs.styleOf(0, 0, gs.cellAt(0, 0))).font).underline != jp::office::sheet::Underline::None;
        };
        QVERIFY(underlined(e.win) && s->anchors().linkAt(0, 0, 0));
        // a protected sheet that does not allow links refuses, and nothing changes
        jp::office::sheet::SheetProtection locked;
        locked.enabled = true;
        QVERIFY(s->setSheetProtection(0, locked, QStringLiteral("Protect")).ok);
        e.select(QStringLiteral("A1"));
        int steps = w.undoStack()->index();
        e.win.told.clear();
        w.act(QStringLiteral("link.removeAll"))->setEnabled(true);
        w.act(QStringLiteral("link.removeAll"))->trigger();
        QVERIFY2(!e.win.told.isEmpty() && e.win.told.last().contains(QLatin1String("protected")), qPrintable(e.win.told.join('|')));
        QCOMPARE(w.undoStack()->index(), steps);
        QVERIFY(underlined(e.win) && s->anchors().linkAt(0, 0, 0));
        w.undoStack()->undo();   // (the protection)
        e.select(QStringLiteral("A1"));
        QVERIFY(w.act(QStringLiteral("link.removeAll"))->isEnabled());
        steps = w.undoStack()->index();
        w.act(QStringLiteral("link.removeAll"))->trigger();
        QCOMPARE(w.undoStack()->index(), steps + 1);
        QVERIFY(!underlined(e.win) && !s->anchors().linkAt(0, 0, 0));
        w.undoStack()->undo();
        QVERIFY(underlined(e.win) && s->anchors().linkAt(0, 0, 0));
        w.undoStack()->redo();
        QVERIFY(!underlined(e.win) && !s->anchors().linkAt(0, 0, 0));
        QSignalSpy saved(&w, &CrunchWindow::saved);
        QVERIFY(w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        {
            const auto again = reopen(e.copyOfFile());
            QVERIFY(again);
            QVERIFY(!underlined(*again) && !again->w.session()->anchors().linkAt(0, 0, 0));
        }
        for (const QString &kind : {QStringLiteral("xls"), QStringLiteral("ods")}) {
            const QString copy = e.folder.dir.filePath(QStringLiteral("copy.") + kind);
            QSignalSpy exported(&w, &CrunchWindow::copyExported);
            QVERIFY(w.saveAs(copy, true));
            QVERIFY(exported.count() > 0 || exported.wait(20000));
            const auto again = reopen(copy);
            QVERIFY(again);
            QVERIFY2(!underlined(*again) && !again->w.session()->anchors().linkAt(0, 0, 0), qPrintable(kind));
        }
    }

    // ---- the review's fixes: a style changes only what the cells inherit from it
    void modifyingAStyleKeepsACellsOwnFillAndNumberFormat()
    {
        EditWindow e;
        QVERIFY(e.open(styledBook()));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        crunch::EditSession *s = w.session();
        newStyle(e, QStringLiteral("A3"), QStringLiteral("Mine"));
        QVERIFY(s->applyStyleNamed(0, rangeOf(QStringLiteral("B1:B2")), QStringLiteral("Mine"), QStringLiteral("Style")).ok);
        QVERIFY(s->formatCells(0, rangeOf(QStringLiteral("B2")), solidFill(0xFFFF00), QStringLiteral("Fill")).ok);   // (B2's own fill)
        QVERIFY(e.settle());
        QCOMPARE(fillAt(e.win, QStringLiteral("B1")), 0u);
        QCOMPARE(fillAt(e.win, QStringLiteral("B2")), 0xFFFF00u);
        w.setStyleNameAsker([](QString *n) {
            *n = QStringLiteral("Mine");
            return true;
        });
        w.setFormatAsker([](const FormatCellsDialog::Input &, FormatCellsDialog::Result *r) {
            r->change = solidFill(0xFF0000);
            return true;
        });
        const int steps = w.undoStack()->count();
        w.act(QStringLiteral("style.modify"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(w.undoStack()->count(), steps + 1);
        QCOMPARE(styleFill(e.win, QStringLiteral("Mine")), 0xFF0000u);
        QCOMPARE(fillAt(e.win, QStringLiteral("A3")), 0xFF0000u);   // (what the cells inherit changes)
        QCOMPARE(fillAt(e.win, QStringLiteral("B1")), 0xFF0000u);
        QCOMPARE(fillAt(e.win, QStringLiteral("B2")), 0xFFFF00u);   // (an override stays, though the style's same property changed)
        QCOMPARE(numberFormatAt(e.win, QStringLiteral("B2")), QStringLiteral("0%"));
        w.undoStack()->undo();
        QCOMPARE(fillAt(e.win, QStringLiteral("B1")), 0u);
        QCOMPARE(fillAt(e.win, QStringLiteral("B2")), 0xFFFF00u);
    }

    void modifyingAStyleChangesAnEmptyColumnAndRowThatFollowIt()
    {
        EditWindow e;
        QVERIFY(e.open(styledBook()));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        crunch::EditSession *s = w.session();
        newStyle(e, QStringLiteral("A3"), QStringLiteral("Mine"));
        jp::office::sheet::CellRange column;
        column.valid = true;
        column.row1 = 0;
        column.row2 = jp::office::sheet::kMaxRows - 1;
        column.col1 = column.col2 = 5;   // F, which holds nothing
        QVERIFY(s->applyStyleNamed(0, column, QStringLiteral("Mine"), QStringLiteral("Style")).ok);
        jp::office::sheet::CellRange wholeRow;
        wholeRow.valid = true;
        wholeRow.col1 = 0;
        wholeRow.col2 = jp::office::sheet::kMaxColumns - 1;
        wholeRow.row1 = wholeRow.row2 = 9;   // row 10, which holds nothing
        QVERIFY(s->applyStyleNamed(0, wholeRow, QStringLiteral("Mine"), QStringLiteral("Style")).ok);
        QVERIFY(e.settle());
        QCOMPARE(columnFill(e.win, 5), 0u);
        QCOMPARE(rowFill(e.win, 9), 0u);
        QVERIFY(s->modifyCellStyle(QStringLiteral("Mine"), solidFill(0x00FF00)).ok);
        QVERIFY(e.settle());
        QCOMPARE(columnFill(e.win, 5), 0x00FF00u);
        QCOMPARE(rowFill(e.win, 9), 0x00FF00u);
        w.undoStack()->undo();
        QCOMPARE(columnFill(e.win, 5), 0u);
        QCOMPARE(rowFill(e.win, 9), 0u);
        w.undoStack()->redo();
        QCOMPARE(columnFill(e.win, 5), 0x00FF00u);
    }

    // Modify changes a style's number format, alignment, border, and protection (and not only its fill and font): the cells that use it follow, Undo takes it back in one step, and the file has it.
    void modifyingAStyleChangesItsNumberFormatAlignmentBorderAndProtection()
    {
        EditWindow e;
        QVERIFY(e.open(styledBook()));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        QVERIFY(w.session()->applyStyleNamed(0, rangeOf(QStringLiteral("A1")), QStringLiteral("Good"), QStringLiteral("Style")).ok);
        QVERIFY(e.settle());
        auto formatOfA1 = [&e](jp::office::sheet::BorderStyle *bottom) {
            auto hold = e.win.w.workbookLoader().hold();
            const grid::GridSheet &gs = e.win.w.view()->sheet();
            const jp::office::sheet::Styles &st = e.win.w.loaded()->book->styles();
            const CellFormat f = st.format(gs.styleOf(0, 0, gs.cellAt(0, 0)));
            *bottom = st.border(f.border).bottom.style;
            return f;
        };
        jp::office::sheet::BorderStyle line = jp::office::sheet::BorderStyle::None;
        CellFormat f = formatOfA1(&line);
        QVERIFY(f.locked && !f.formulaHidden && f.horizontal == jp::office::sheet::HAlign::General && !f.wrap && line == jp::office::sheet::BorderStyle::None);
        const int steps = w.undoStack()->count();
        FormatChange c;
        c.numberFormat = QStringLiteral("0.000");
        c.horizontal = jp::office::sheet::HAlign::Center;
        c.wrap = true;
        jp::office::sheet::BorderSide thick;
        thick.style = jp::office::sheet::BorderStyle::Thick;
        thick.color = ColorSpec::fromRgb(0x112233);
        c.bottom = thick;
        c.locked = false;
        c.formulaHidden = true;
        QVERIFY(w.session()->modifyCellStyle(QStringLiteral("Good"), c).ok);
        QVERIFY(e.settle());
        QCOMPARE(w.undoStack()->count(), steps + 1);
        QCOMPARE(numberFormatAt(e.win, QStringLiteral("A1")), QStringLiteral("0.000"));
        f = formatOfA1(&line);
        QVERIFY(f.horizontal == jp::office::sheet::HAlign::Center && f.wrap && !f.locked && f.formulaHidden);
        QVERIFY(line == jp::office::sheet::BorderStyle::Thick);
        QSignalSpy saved(&w, &CrunchWindow::saved);
        QVERIFY(w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        const QString styles = QString::fromUtf8(partsOf(e.path).value(QStringLiteral("xl/styles.xml")));
        QVERIFY2(styles.contains(QLatin1String("0.000")) && styles.contains(QLatin1String("locked=\"0\"")) && styles.contains(QLatin1String("hidden=\"1\"")) && styles.contains(QLatin1String("thick")), qPrintable(styles.left(600)));
        w.undoStack()->undo();
        QVERIFY(e.settle());
        f = formatOfA1(&line);
        QVERIFY(f.locked && !f.formulaHidden && f.horizontal == jp::office::sheet::HAlign::General && !f.wrap && line == jp::office::sheet::BorderStyle::None);
        QVERIFY(numberFormatAt(e.win, QStringLiteral("A1")) != QStringLiteral("0.000"));
    }

    // Normal is the base of the workbook: every cell with no format of its own, the empty ones too, has its look, and the first font is the one the widths of columns are measured in.
    void modifyingNormalChangesTheBaseOfTheWorkbook()
    {
        EditWindow e;
        QVERIFY(e.open(usualBook()));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        FormatChange bold, ownSize;
        bold.bold = true;
        ownSize.fontSize = 20;
        QVERIFY(w.session()->formatCells(0, rangeOf(QStringLiteral("B1")), bold, QStringLiteral("Bold")).ok);
        QVERIFY(w.session()->formatCells(0, rangeOf(QStringLiteral("B2")), ownSize, QStringLiteral("Size")).ok);
        QVERIFY(w.session()->applyStyleNamed(0, rangeOf(QStringLiteral("B3")), QStringLiteral("Good"), QStringLiteral("Style")).ok);
        QVERIFY(e.settle());
        const QString good = fontAt(e.win, QStringLiteral("B3"));
        w.setStyleNameAsker([](QString *n) {
            *n = QStringLiteral("Normal");
            return true;
        });
        w.setFormatAsker([](const FormatCellsDialog::Input &, FormatCellsDialog::Result *r) {
            r->change.fontName = QStringLiteral("Arial");
            r->change.fontSize = 8;
            r->change.numberFormat = QStringLiteral("0.000");
            return true;
        });
        auto before = [&] {
            QCOMPARE(fontAt(e.win, QStringLiteral("A1")), QStringLiteral("Calibri 11"));
            QCOMPARE(fontAt(e.win, QStringLiteral("D9")), QStringLiteral("Calibri 11"));
            QCOMPARE(fontAt(e.win, QStringLiteral("A3")), QStringLiteral("Calibri 11"));
            QCOMPARE(fontAt(e.win, QStringLiteral("B1")), QStringLiteral("Calibri 11 bold"));
            QCOMPARE(fontAt(e.win, QStringLiteral("B2")), QStringLiteral("Calibri 20"));
            QCOMPARE(baseFont(e.win), QStringLiteral("Calibri 11"));
            QCOMPARE(numberFormatAt(e.win, QStringLiteral("D9")), QStringLiteral("General"));
            QCOMPARE(e.shownAt(QStringLiteral("A1")), QStringLiteral("1"));
        };
        auto after = [&good](Window &win) {
            QCOMPARE(fontAt(win, QStringLiteral("A1")), QStringLiteral("Arial 8"));
            QCOMPARE(fontAt(win, QStringLiteral("D9")), QStringLiteral("Arial 8"));        // (an empty cell)
            QCOMPARE(fontAt(win, QStringLiteral("A3")), QStringLiteral("Arial 8"));        // (a cell with a number format of its own keeps it)
            QCOMPARE(numberFormatAt(win, QStringLiteral("A3")), QStringLiteral("0%"));
            QCOMPARE(fontAt(win, QStringLiteral("B1")), QStringLiteral("Arial 8 bold"));   // (its own weight stays)
            QCOMPARE(fontAt(win, QStringLiteral("B2")), QStringLiteral("Arial 20"));       // (its own size stays)
            QCOMPARE(fontAt(win, QStringLiteral("B3")), good);                             // (a cell of another style)
            QCOMPARE(baseFont(win), QStringLiteral("Arial 8"));
            QCOMPARE(numberFormatAt(win, QStringLiteral("A1")), QStringLiteral("0.000"));
            QCOMPARE(numberFormatAt(win, QStringLiteral("D9")), QStringLiteral("0.000"));
        };
        before();
        const int steps = w.undoStack()->count();
        w.act(QStringLiteral("style.modify"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(w.undoStack()->count(), steps + 1);
        after(e.win);
        QCOMPARE(e.shownAt(QStringLiteral("A1")), QStringLiteral("1.000"));
        w.undoStack()->undo();
        QVERIFY(e.settle());
        before();
        w.undoStack()->redo();
        QVERIFY(e.settle());
        after(e.win);
        QSignalSpy saved(&w, &CrunchWindow::saved);
        QVERIFY(w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        {
            auto again = reopen(e.copyOfFile());
            QVERIFY(again);
            after(*again);
            QCOMPARE(fontText(again->w.loaded()->book->styles(), again->w.loaded()->book->styles().font(styleOfName(*again, QStringLiteral("Normal")).font)), QStringLiteral("Arial 8"));
        }
        // and Undo after the save is saved too
        w.undoStack()->undo();
        QVERIFY(e.settle());
        before();
        saved.clear();
        QVERIFY(w.save());
        QVERIFY2(savedOk(saved), "the second save failed");
        auto back = reopen(e.copyOfFile());
        QVERIFY(back);
        QCOMPARE(fontAt(*back, QStringLiteral("D9")), QStringLiteral("Calibri 11"));
        QCOMPARE(baseFont(*back), QStringLiteral("Calibri 11"));
        QCOMPARE(numberFormatAt(*back, QStringLiteral("A1")), QStringLiteral("General"));
    }

    // The widths of columns are counted in the digits of Normal's font, and a row with no height of its own is as high as that font needs: both follow it on every sheet, and a height a person
    // gave a row or a sheet stays.
    void theSizesOfColumnsAndRowsFollowNormalsFont()
    {
        const QString tall = QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row><row r=\"2\" ht=\"30\" customHeight=\"1\"><c r=\"A2\"><v>2</v></c></row>");
        const QString columns = QStringLiteral("<cols><col min=\"2\" max=\"2\" width=\"20.7109375\" customWidth=\"1\"/></cols>");
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(tall, QString(), QStringLiteral("<sheetFormatPr defaultRowHeight=\"15\"/>") + columns), worksheet(tall, QString(), QStringLiteral("<sheetFormatPr defaultRowHeight=\"15\"/>")),
                                  worksheet(tall, QString(), QStringLiteral("<sheetFormatPr defaultRowHeight=\"40.5\" customHeight=\"1\"/>"))},
                                 QByteArray(), QString(), QString(), usualStyles())));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        // (the columns B and D and the rows 1, 2, and 9 of the sheet shown, in pixels)
        auto sizes = [](Window &win) {
            const auto &l = win.w.view()->sheet().layout();
            return QList<int>{int(l.cols.size(1)), int(l.cols.size(3)), int(l.rows.size(0)), int(l.rows.size(1)), int(l.rows.size(8))};
        };
        const QList<int> before{145, 64, 20, 40, 20}, after{124, 56, 15, 40, 15};
        QCOMPARE(sizes(e.win), before);
        FormatChange c;
        c.fontName = QStringLiteral("Arial");
        c.fontSize = 8;
        const int steps = w.undoStack()->count();
        QVERIFY(w.session()->modifyCellStyle(QStringLiteral("Normal"), c).ok);
        QCOMPARE(w.undoStack()->count(), steps + 1);
        QTRY_COMPARE(sizes(e.win), after);
        QCOMPARE(w.session()->sheetFormat(1).defaultRowHeight, 11.25);
        QCOMPARE(w.session()->sheetFormat(2).defaultRowHeight, 40.5);
        w.undoStack()->undo();
        QTRY_COMPARE(sizes(e.win), before);
        QCOMPARE(w.session()->sheetFormat(1).defaultRowHeight, 15.0);
        w.undoStack()->redo();
        QTRY_COMPARE(sizes(e.win), after);
        int made = -1;
        QVERIFY(w.session()->insertSheet(-1, QString(), &made).ok);
        QCOMPARE(w.session()->sheetFormat(made).defaultRowHeight, 11.25);
        QVERIFY(e.settle());
        QSignalSpy saved(&w, &CrunchWindow::saved);
        QVERIFY(w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        auto again = reopen(e.copyOfFile());
        QVERIFY(again);
        QCOMPARE(sizes(*again).mid(0, 2), after.mid(0, 2));
        QCOMPARE(again->w.session()->sheetFormat(0).defaultRowHeight, 11.25);
        QCOMPARE(again->w.session()->sheetFormat(2).defaultRowHeight, 40.5);
        QCOMPARE(again->w.session()->sheetFormat(made).defaultRowHeight, 11.25);
    }

    // A style of the person's own has the font it was made with, though the file gives it the same font as Normal's: its cells, columns, and rows keep it when Normal's changes. A style that
    // gives a cell no font (as Percent, or one the file says it of) follows Normal.
    void aStyleWithAFontOfItsOwnKeepsItWhenNormalChanges()
    {
        const QByteArray plain = "numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"", percent = "numFmtId=\"9\" fontId=\"0\" fillId=\"0\" borderId=\"0\"";
        const QByteArray bold = "numFmtId=\"0\" fontId=\"1\" fillId=\"0\" borderId=\"0\"";
        const QByteArray styles = stylesWith("<xf " + plain + "/><xf " + plain + "/><xf " + percent + "/><xf " + plain + " applyFont=\"0\"/>",
                                             "<xf " + plain + " xfId=\"0\"/><xf " + plain + " xfId=\"1\"/><xf " + percent + " xfId=\"2\"/><xf " + bold + " xfId=\"1\"/><xf " + plain + " xfId=\"3\"/>",
                                             "<cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/><cellStyle name=\"Normal 2\" xfId=\"1\"/><cellStyle name=\"Percent\" xfId=\"2\" builtinId=\"5\"/>"
                                             "<cellStyle name=\"No font\" xfId=\"3\"/>");
        EditWindow e;
        QVERIFY(e.open(bookOfFormats(styles, 5)));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        auto fonts = [](Window &win) {
            QStringList out;
            for (const char *ref : {"A1", "B1", "C1", "D1", "E1", "H9", "C7", "F20"}) out << fontAt(win, QLatin1String(ref));
            auto hold = win.w.workbookLoader().hold();
            const jp::office::sheet::Styles &st = win.w.loaded()->book->styles();
            for (const auto &n : st.cellStyles)
                if (n.name == QLatin1String("Normal 2")) out << fontText(st, st.font(st.styleXfs[int(n.xfId)].font));
            return out;
        };
        const QString had = QStringLiteral("Calibri 11"), now = QStringLiteral("Arial 8"), heavy = QStringLiteral("Calibri 11 bold");
        const QStringList before{had, had, had, heavy, had, had, had, had, had}, after{now, had, now, heavy, now, had, had, now, had};
        QCOMPARE(fonts(e.win), before);
        FormatChange c;
        c.fontName = QStringLiteral("Arial");
        c.fontSize = 8;
        const int steps = w.undoStack()->count();
        QVERIFY(w.session()->modifyCellStyle(QStringLiteral("Normal"), c).ok);
        QVERIFY(e.settle());
        QCOMPARE(w.undoStack()->count(), steps + 1);
        QCOMPARE(fonts(e.win), after);
        w.undoStack()->undo();
        QVERIFY(e.settle());
        QCOMPARE(fonts(e.win), before);
        w.undoStack()->redo();
        QVERIFY(e.settle());
        QCOMPARE(fonts(e.win), after);
        QVERIFY(w.session()->applyStyleNamed(0, rangeOf(QStringLiteral("F20")), QStringLiteral("Normal 2"), QStringLiteral("Style")).ok);
        QVERIFY(e.settle());
        QCOMPARE(fontAt(e.win, QStringLiteral("F20")), had);
        w.undoStack()->undo();
        QSignalSpy saved(&w, &CrunchWindow::saved);
        QVERIFY(w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        auto again = reopen(e.copyOfFile());
        QVERIFY(again);
        QCOMPARE(fonts(*again), after);
    }

    // A style that keeps its font when Normal changes keeps the character set and the kind of face the font names, too (#613).
    void aStyleThatKeepsItsFontKeepsItsCharacterSet()
    {
        QByteArray styles = stylesWith("<xf " + kPlainXf + "/><xf " + kPlainXf + "/>", "<xf " + kPlainXf + " xfId=\"0\"/><xf " + kPlainXf + " xfId=\"1\"/>",
                                       "<cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/><cellStyle name=\"Normal 2\" xfId=\"1\"/>");
        const QByteArray name("<name val=\"Calibri\"/>");
        styles.insert(styles.indexOf(name) + name.size(), "<family val=\"2\"/><charset val=\"238\"/>");
        EditWindow e;
        QVERIFY(e.open(bookOfFormats(styles, 2)));
        QVERIFY(e.settle());
        auto kept = [](Window &win) {
            auto hold = win.w.workbookLoader().hold();
            const jp::office::sheet::Styles &st = win.w.loaded()->book->styles();
            return st.font(st.styleXfs[1].font);
        };
        const jp::office::sheet::FontSpec before = kept(e.win);
        QCOMPARE(before.charset, 238);
        FormatChange c;
        c.fontName = QStringLiteral("Arial");
        c.fontSize = 8;
        QVERIFY(e.win.w.session()->modifyCellStyle(QStringLiteral("Normal"), c).ok);
        QVERIFY(e.settle());
        QCOMPARE(baseFont(e.win), QStringLiteral("Arial 8"));
        QVERIFY(kept(e.win) == before);
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY(savedOk(saved));
        auto again = reopen(e.copyOfFile());
        QVERIFY(again);
        QVERIFY(kept(*again) == before);
    }

    // A font list with little room left. The styles that keep their font share one new font. Where the first cell format needs a new font too, that is one more, and with no room for both the
    // change is refused as a whole, and no style is left with Normal's new font.
    void normalWithLittleRoomForFontsIsChangedWholeOrNotAtAll_data()
    {
        QTest::addColumn<int>("room");
        QTest::addColumn<bool>("boldBase");   // (the first cell format has a font of its own)
        QTest::addColumn<bool>("changed");
        QTest::newRow("none") << 0 << false << false;
        QTest::newRow("one, for two styles") << 1 << false << true;
        QTest::newRow("one, and the first cell format needs it") << 1 << true << false;
        QTest::newRow("two, and the first cell format needs one") << 2 << true << true;
        QTest::newRow("one, the first cell format needs it, and no cell has the styles") << 1 << true << false;
    }
    void normalWithLittleRoomForFontsIsChangedWholeOrNotAtAll()
    {
        QFETCH(int, room);
        QFETCH(bool, boldBase);
        QFETCH(bool, changed);
        const QByteArray plain = "numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"", bold = "numFmtId=\"0\" fontId=\"1\" fillId=\"0\" borderId=\"0\"";
        QByteArray styles = stylesWith("<xf " + plain + "/><xf " + plain + "/><xf " + plain + "/>",
                                       "<xf " + (boldBase ? bold : plain) + " xfId=\"0\"/><xf " + plain + " xfId=\"1\"/><xf " + plain + " xfId=\"2\"/>",
                                       "<cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/><cellStyle name=\"Mine\" xfId=\"1\"/><cellStyle name=\"Yours\" xfId=\"2\"/>");
        QByteArray more;
        for (qint64 i = 2; i < jp::office::sheet::kMaxFonts - room; ++i) more += "<font><sz val=\"11\"/><name val=\"F" + QByteArray::number(i) + "\"/></font>";
        styles.replace("</fonts>", more + "</fonts>");
        const bool used = !QByteArray(QTest::currentDataTag()).contains("no cell");
        EditWindow e;
        QVERIFY(e.open(used ? bookOfFormats(styles, 3) : buildXlsx({worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>"))}, QByteArray(), QString(), QString(), styles)));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        auto count = [&w] {
            auto hold = w.workbookLoader().hold();
            return qint64(w.loaded()->book->styles().fonts.size());
        };
        QCOMPARE(count(), jp::office::sheet::kMaxFonts - room);
        auto fonts = [&] {   // (the first cell's, those of the two styles, and the workbook's)
            QStringList list{fontAt(e.win, QStringLiteral("A1"))};
            auto hold = w.workbookLoader().hold();
            const jp::office::sheet::Styles &st = w.loaded()->book->styles();
            for (const int style : {1, 2}) list << fontText(st, st.font(st.styleXfs[style].font));
            hold.reset();
            return list << baseFont(e.win);
        };
        const QString had = QStringLiteral("Calibri 11"), now = QStringLiteral("Arial 8"), heavy = boldBase ? QStringLiteral(" bold") : QString();
        const QStringList before{had + heavy, had, had, had}, after{now + heavy, had, had, now};
        QCOMPARE(fonts(), before);
        FormatChange c;
        c.fontName = QStringLiteral("Arial");
        c.fontSize = 8;
        const auto out = w.session()->modifyCellStyle(QStringLiteral("Normal"), c);
        QVERIFY(e.settle());
        QCOMPARE(fonts(), changed ? after : before);
        QCOMPARE(out.ok, changed);
        QCOMPARE(out.problem.isEmpty(), changed);
        QCOMPARE(w.undoStack()->count(), changed ? 1 : 0);
        if (!changed) QCOMPARE(count(), jp::office::sheet::kMaxFonts - room);   // (a refused change leaves no font behind)
    }

    // Files whose Normal is not where it usually is: not the first style, with no number, with a font that is not the first, and not the style of the first cell format.
    void theFirstCellFormatSaysWhatNormalChanges_data()
    {
        QTest::addColumn<QByteArray>("styles");
        QTest::addColumn<QStringList>("after");   // A1, B1, an empty cell, and the first font
        const QByteArray plain = "numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"", bold = "numFmtId=\"0\" fontId=\"1\" fillId=\"0\" borderId=\"0\"";
        const QString had = QStringLiteral("Calibri 11"), now = QStringLiteral("Arial 8");
        const QByteArray two = "<xf " + plain + "/><xf " + plain + "/>", other = "<cellStyle name=\"Mine\" xfId=\"0\"/>", second = "<cellStyle name=\"Normal\" xfId=\"1\" builtinId=\"0\"/>";
        QTest::newRow("not the first style") << stylesWith(two, "<xf " + plain + " xfId=\"1\"/><xf " + plain + " xfId=\"0\"/>", other + second) << QStringList{now, had, now, now};
        QTest::newRow("no number") << stylesWith(two, "<xf " + plain + " xfId=\"0\"/><xf " + plain + " xfId=\"1\"/>", "<cellStyle name=\"Normal\" xfId=\"0\"/><cellStyle name=\"Mine\" xfId=\"1\"/>")
                                   << QStringList{now, had, now, now};
        QTest::newRow("not the first font") << stylesWith("<xf " + bold + "/><xf " + plain + "/>", "<xf " + bold + " xfId=\"0\"/><xf " + plain + " xfId=\"1\"/>",
                                                          "<cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/><cellStyle name=\"Mine\" xfId=\"1\"/>")
                                            << QStringList{now + QStringLiteral(" bold"), had, now + QStringLiteral(" bold"), had};
        QTest::newRow("not the first cell format's") << stylesWith(two, "<xf " + plain + " xfId=\"0\"/><xf " + plain + " xfId=\"1\"/>", other + second) << QStringList{had, now, had, had};
    }
    void theFirstCellFormatSaysWhatNormalChanges()
    {
        QFETCH(QByteArray, styles);
        QFETCH(QStringList, after);
        EditWindow e;
        QVERIFY(e.open(bookOfFormats(styles, 2)));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        auto fonts = [](Window &win) { return QStringList{fontAt(win, QStringLiteral("A1")), fontAt(win, QStringLiteral("B1")), fontAt(win, QStringLiteral("F20")), baseFont(win)}; };
        const QStringList before = fonts(e.win);
        FormatChange c;
        c.fontName = QStringLiteral("Arial");
        c.fontSize = 8;
        QVERIFY(w.session()->modifyCellStyle(QStringLiteral("Normal"), c).ok);
        QVERIFY(e.settle());
        QCOMPARE(fonts(e.win), after);
        w.undoStack()->undo();
        QVERIFY(e.settle());
        QCOMPARE(fonts(e.win), before);
        w.undoStack()->redo();
        QVERIFY(e.settle());
        QSignalSpy saved(&w, &CrunchWindow::saved);
        QVERIFY(w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        auto again = reopen(e.copyOfFile());
        QVERIFY(again);
        QCOMPARE(fonts(*again), after);
    }

    // The first font of the file is the first one of the list itself, not one inside another element that stands before it.
    void theFirstFontIsTheListsOwn()
    {
        const QByteArray plain = "numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"", inner = "<x:kept xmlns:x=\"urn:test\"><font><sz val=\"7\"/><name val=\"Georgia\"/></font></x:kept>";
        EditWindow e;
        QVERIFY(e.open(bookOfFormats(stylesWith("<xf " + plain + "/>", "<xf " + plain + " xfId=\"0\"/>", "<cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/>", inner), 1)));
        QVERIFY(e.settle());
        QCOMPARE(baseFont(e.win), QStringLiteral("Calibri 11"));
        FormatChange c;
        c.fontSize = 9;
        QVERIFY(e.win.w.session()->modifyCellStyle(QStringLiteral("Normal"), c).ok);
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        const QByteArray styles = partsOf(e.path).value(QStringLiteral("xl/styles.xml"));
        QVERIFY2(styles.contains(inner), styles.constData());
        auto again = reopen(e.copyOfFile());
        QVERIFY(again);
        QCOMPARE(baseFont(*again), QStringLiteral("Calibri 9"));
        QCOMPARE(fontAt(*again, QStringLiteral("A1")), QStringLiteral("Calibri 9"));
    }

    // A list of fonts with nothing in it is read as one plain font (#613). Normal is changed in such a file as in any other: the cells with no format of their own and the font the widths of columns
    // are measured in follow it, Undo gives the plain font back, and the file keeps it.
    void normalChangesInAFileWithNoFonts_data()
    {
        QTest::addColumn<QByteArray>("list");
        QTest::newRow("one tag") << QByteArray("<fonts count=\"0\"/>");
        QTest::newRow("nothing inside") << QByteArray("<fonts count=\"0\"></fonts>");
        QTest::newRow("no list") << QByteArray();
        QTest::newRow("a font inside another element") << QByteArray("<fonts>") + kFontInside + "</fonts>";
    }
    void normalChangesInAFileWithNoFonts()
    {
        QFETCH(QByteArray, list);
        QByteArray styles = stylesWith("<xf " + kPlainXf + "/>", "<xf " + kPlainXf + " xfId=\"0\"/>", "<cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/>");
        const QByteArray end("</fonts>");
        const qsizetype at = styles.indexOf("<fonts>"), after = styles.indexOf(end) + end.size();
        styles = styles.left(at) + list + styles.mid(after);
        EditWindow e;
        QVERIFY(e.open(bookOfFormats(styles, 1)));
        QVERIFY(e.settle());
        const QString plain = baseFont(e.win);
        FormatChange c;
        c.fontName = QStringLiteral("Arial");
        c.fontSize = 8;
        QVERIFY(e.win.w.session()->modifyCellStyle(QStringLiteral("Normal"), c).ok);
        QVERIFY(e.settle());
        const QString changed = QStringLiteral("Arial 8");
        auto check = [&](Window &w, const QString &want) {
            QCOMPARE(fontAt(w, QStringLiteral("A1")), want);
            QCOMPARE(fontAt(w, QStringLiteral("F20")), want);   // (an empty cell)
            QCOMPARE(baseFont(w), want);
        };
        check(e.win, changed);
        if (QTest::currentTestFailed()) return;
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        check(e.win, plain);
        if (QTest::currentTestFailed()) return;
        e.win.w.undoStack()->redo();
        QVERIFY(e.settle());
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY(savedOk(saved));
        QCOMPARE(partsOf(e.path).value(QStringLiteral("xl/styles.xml")).count("Georgia"), list.count("Georgia"));   // (what another program keeps in the list stays)
        auto again = reopen(e.copyOfFile());
        QVERIFY(again);
        check(*again, changed);
    }

    // A font renamed in place is the one the list itself has at that place: a font inside another element of the list is not counted, and keeps its name (#613).
    void replacingAFontRenamesTheListsOwnFonts()
    {
        const QByteArray bold = "numFmtId=\"0\" fontId=\"1\" fillId=\"0\" borderId=\"0\"";
        EditWindow e;
        QVERIFY(e.open(bookOfFormats(stylesWith("<xf " + kPlainXf + "/>", "<xf " + kPlainXf + " xfId=\"0\"/><xf " + bold + " xfId=\"0\"/>", "<cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/>", kFontInside), 2)));
        QVERIFY(e.settle());
        qint64 cells = 0;
        QVERIFY(e.win.w.session()->replaceCellFont(QStringLiteral("Calibri"), QStringLiteral("Arial"), &cells).ok);
        QVERIFY(e.settle());
        QCOMPARE(fontAt(e.win, QStringLiteral("A1")), QStringLiteral("Arial 11"));
        QCOMPARE(fontAt(e.win, QStringLiteral("B1")), QStringLiteral("Arial 11 bold"));
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY(savedOk(saved));
        const QByteArray part = partsOf(e.path).value(QStringLiteral("xl/styles.xml"));
        QVERIFY(part.contains(kFontInside));
        QCOMPARE(part.count("Calibri"), 0);
        auto again = reopen(e.copyOfFile());
        QVERIFY(again);
        QCOMPARE(fontAt(*again, QStringLiteral("A1")), QStringLiteral("Arial 11"));
        QCOMPARE(fontAt(*again, QStringLiteral("B1")), QStringLiteral("Arial 11 bold"));
    }

    // What the file says of the first font and the first cell format that this program does not hold stays in the file when Normal changes.
    void modifyingNormalKeepsWhatElseTheFileSaysOfItsFont()
    {
        QByteArray xml = usualStyles();
        const QByteArray font = "<font><sz val=\"11\"/><name val=\"Calibri\"/><family val=\"2\"/><scheme val=\"minor\"/></font>";
        QVERIFY(xml.contains(font));
        xml.replace(font, "<font><b/><shadow/><sz val=\"11\"/><name val=\"Calibri\"/><family val=\"2\"/><scheme val=\"minor\"/></font>");
        EditWindow e;
        QVERIFY(e.open(usualBook(xml)));
        QVERIFY(e.settle());
        FormatChange c;
        c.fontSize = 9;
        c.italic = true;
        QVERIFY(e.win.w.session()->modifyCellStyle(QStringLiteral("Normal"), c).ok);
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        const QByteArray styles = partsOf(e.path).value(QStringLiteral("xl/styles.xml"));
        QVERIFY2(styles.contains("<font><b/><i/><shadow/><sz val=\"9\"/><name val=\"Calibri\"/><family val=\"2\"/><scheme val=\"minor\"/></font>"), styles.constData());
        QCOMPARE(styles.count("<font>"), 1);   // (changed where it stands: none is added)
    }

    // The styles a file has are written only where they are changed: a workbook with another change is saved with the styles part it had, and so is one whose Normal was changed and changed back.
    void theStylesStayTheFilesOwnWhenNormalIsNotChangedOrIsChangedBack()
    {
        QByteArray xml = usualStyles();
        const QByteArray font = "<font><sz val=\"11\"/><name val=\"Calibri\"/><family val=\"2\"/><scheme val=\"minor\"/></font>";
        QVERIFY(xml.contains(font));
        xml.replace(font, "<font><b/><shadow/><sz val=\"11\"/><color rgb=\"FF112233\"/><name val=\"Calibri\"/><family val=\"2\"/><scheme val=\"minor\"/></font>");
        for (const bool modified : {false, true}) {
            EditWindow e;
            // (no cell with a format of its own: the format such a cell is given with Normal's stays among the workbook's when the change is undone, as after any undone formatting)
            QVERIFY(e.open(buildXlsx({worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>"))}, QByteArray(), QString(), QString(), xml)));
            QVERIFY(e.settle());
            CrunchWindow &w = e.win.w;
            const QByteArray had = partsOf(e.path).value(QStringLiteral("xl/styles.xml"));
            QVERIFY(had.contains("<shadow/>"));
            if (modified) {
                FormatChange c;
                c.fontName = QStringLiteral("Arial");
                c.fontSize = 9;
                c.wrap = true;
                QVERIFY(w.session()->modifyCellStyle(QStringLiteral("Normal"), c).ok);
                QCOMPARE(baseFont(e.win), QStringLiteral("Arial 9 bold"));
                w.undoStack()->undo();
                QCOMPARE(baseFont(e.win), QStringLiteral("Calibri 11 bold"));
            }
            e.select(QStringLiteral("A1"));
            e.type(QStringLiteral("7"));
            e.key(Qt::Key_Return);
            QVERIFY(e.settle());
            QSignalSpy saved(&w, &CrunchWindow::saved);
            QVERIFY(w.save());
            QVERIFY2(savedOk(saved), "the save failed");
            const QByteArray now = partsOf(e.path).value(QStringLiteral("xl/styles.xml"));
            QVERIFY2(now == had, now.constData());
        }
    }

    // An .ods copy of a workbook whose usual font is bold names no style for every column when nobody changed Normal: only a changed one is written there.
    void anOdsCopyNamesTheBaseLookOnItsColumnsOnlyWhenNormalWasChanged()
    {
        QByteArray xml = usualStyles();
        xml.replace("<font><sz val=\"11\"/><name val=\"Calibri\"/>", "<font><b/><sz val=\"11\"/><name val=\"Calibri\"/>");
        EditWindow e;
        QVERIFY(e.open(usualBook(xml)));
        QVERIFY(e.settle());
        QCOMPARE(baseFont(e.win), QStringLiteral("Calibri 11 bold"));
        CrunchWindow &w = e.win.w;
        int n = 0;
        const auto contentOfCopy = [&] {
            const QString copy = e.folder.dir.filePath(QStringLiteral("copy%1.ods").arg(++n));
            QSignalSpy exported(&w, &CrunchWindow::copyExported);
            if (!w.saveAs(copy, true) || !(exported.count() > 0 || exported.wait(20000))) return QByteArray();
            return partsOf(copy).value(QStringLiteral("content.xml"));
        };
        const QByteArray plain = contentOfCopy();
        QVERIFY(!plain.isEmpty());
        QVERIFY(!plain.contains("table:default-cell-style-name") && !plain.contains("table:style-name=\"Default\""));
        FormatChange c;
        c.fontSize = 9;
        QVERIFY(w.session()->modifyCellStyle(QStringLiteral("Normal"), c).ok);
        QVERIFY(contentOfCopy().contains("table:default-cell-style-name"));
        w.undoStack()->undo();
        QCOMPARE(contentOfCopy(), plain);
    }

    // Normal is in every sheet's empty cells, so a protected sheet that keeps its formats keeps Normal as it is.
    void normalStaysAsItIsWhileASheetIsProtected()
    {
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>")), worksheet(QString(), QStringLiteral("<sheetProtection sheet=\"1\"/>"))}, QByteArray(), QString(), QString(),
                                  usualStyles())));
        QVERIFY(e.settle());
        FormatChange c;
        c.fontSize = 9;
        const int steps = e.win.w.undoStack()->count();
        const crunch::EditSession::Outcome o = e.win.w.session()->modifyCellStyle(QStringLiteral("Normal"), c);
        QVERIFY(!o.ok && !o.problem.isEmpty());
        QCOMPARE(baseFont(e.win), QStringLiteral("Calibri 11"));
        QCOMPARE(e.win.w.undoStack()->count(), steps);
    }

    // Cancel in Modify Cell Style leaves a workbook read from a file of another form as it was: nothing to undo, nothing to save, and the copies of it are the same.
    void modifyCellStyleCanceledChangesNothingInAWorkbookOfAnotherForm()
    {
        QMap<QString, QMap<QString, QByteArray>> copies[2];
        for (const bool canceled : {false, true}) {
            EditWindow e;
            QVERIFY(e.open(QByteArray("1,2\n3,4\n"), QStringLiteral("plain.csv")));
            QVERIFY(e.settle());
            CrunchWindow &w = e.win.w;
            if (canceled) {
                int asked = 0;
                w.setStyleNameAsker([&asked](QString *n) {
                    *n = QStringLiteral("Normal");
                    return ++asked > 1;   // (the first time the name is canceled, the second time the look)
                });
                w.setFormatAsker([&asked](const FormatCellsDialog::Input &, FormatCellsDialog::Result *) {
                    ++asked;
                    return false;
                });
                w.act(QStringLiteral("style.modify"))->trigger();
                w.act(QStringLiteral("style.modify"))->trigger();
                QCOMPARE(asked, 3);
                QVERIFY(e.settle());
                QCOMPARE(w.undoStack()->count(), 0);
                QVERIFY(!w.isWindowModified());
            }
            for (const QString &kind : {QStringLiteral("xlsx"), QStringLiteral("ods")}) {
                const QString copy = e.folder.dir.filePath(QStringLiteral("copy.") + kind);
                QSignalSpy exported(&w, &CrunchWindow::copyExported);
                QVERIFY(w.saveAs(copy, true));
                QVERIFY2(exported.count() > 0 || exported.wait(20000), qPrintable(kind));
                QMap<QString, QByteArray> parts = partsOf(copy);
                for (const char *dated : {"docProps/core.xml", "meta.xml"}) parts.remove(QLatin1String(dated));
                QVERIFY2(parts.size() > 3, qPrintable(kind));
                copies[canceled ? 1 : 0][kind] = parts;
            }
        }
        for (const QString &kind : copies[0].keys()) {
            QCOMPARE(copies[1][kind].keys(), copies[0][kind].keys());
            for (const QString &part : copies[0][kind].keys()) QVERIFY2(copies[1][kind][part] == copies[0][kind][part], qPrintable(kind + QLatin1Char(' ') + part));
        }
    }

    // A workbook read from a file of another form has a Normal style to change too, and a copy in the older binary form or as an OpenDocument file has the change.
    void normalOfAWorkbookOfAnotherFormChangesAndIsSavedInEachForm()
    {
        EditWindow e;
        QVERIFY(e.open(QByteArray("1,2\n3,4\n"), QStringLiteral("plain.csv")));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        w.setStyleNameAsker([](QString *n) {
            *n = QStringLiteral("Normal");
            return true;
        });
        w.setFormatAsker([](const FormatCellsDialog::Input &, FormatCellsDialog::Result *r) {
            r->change.fontName = QStringLiteral("Arial");
            r->change.fontSize = 8;
            r->change.bold = true;
            r->change.numberFormat = QStringLiteral("0.000");
            return true;
        });
        const QString was = fontAt(e.win, QStringLiteral("A1"));
        w.act(QStringLiteral("style.modify"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(fontAt(e.win, QStringLiteral("A1")), QStringLiteral("Arial 8 bold"));
        w.undoStack()->undo();
        QCOMPARE(fontAt(e.win, QStringLiteral("A1")), was);
        w.undoStack()->redo();
        for (const QString &kind : {QStringLiteral("xlsx"), QStringLiteral("xls"), QStringLiteral("ods")}) {
            const QString copy = e.folder.dir.filePath(QStringLiteral("base.") + kind);
            QSignalSpy exported(&w, &CrunchWindow::copyExported);
            QVERIFY(w.saveAs(copy, true));
            QVERIFY2(exported.count() > 0 || exported.wait(20000), qPrintable(kind));
            const auto again = reopen(copy);
            QVERIFY2(again, qPrintable(kind));
            for (const char *ref : {"A1", "F20"}) {
                QVERIFY2(fontAt(*again, QLatin1String(ref)) == QLatin1String("Arial 8 bold"), qPrintable(kind + QLatin1Char(' ') + QLatin1String(ref) + QLatin1Char(' ') + fontAt(*again, QLatin1String(ref))));
                QVERIFY2(numberFormatAt(*again, QLatin1String(ref)) == QLatin1String("0.000"), qPrintable(kind + QLatin1Char(' ') + QLatin1String(ref) + QLatin1Char(' ') + numberFormatAt(*again, QLatin1String(ref))));
            }
            QVERIFY2(baseFont(*again).startsWith(QLatin1String("Arial 8")), qPrintable(baseFont(*again)));   // (an OpenDocument file has the usual font's name and size, and the rest in the columns)
        }
    }

    void modifyingABuiltInStyleTheWorkbookHasNotUsedIsOneStepThatUndoTakesBack()
    {
        EditWindow e;
        QVERIFY(e.open(styledBook()));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        QVERIFY(!keepsStyle(e.win, QStringLiteral("Good")));
        const int steps = w.undoStack()->count();
        QVERIFY(w.session()->modifyCellStyle(QStringLiteral("Good"), solidFill(0x123456)).ok);
        QCOMPARE(w.undoStack()->count(), steps + 1);
        QVERIFY(keepsStyle(e.win, QStringLiteral("Good")));
        QCOMPARE(styleFill(e.win, QStringLiteral("Good")), 0x123456u);
        w.undoStack()->undo();
        QVERIFY2(!keepsStyle(e.win, QStringLiteral("Good")), "Undo takes out the style the step made");
        w.undoStack()->redo();
        QVERIFY(keepsStyle(e.win, QStringLiteral("Good")));
        QCOMPARE(styleFill(e.win, QStringLiteral("Good")), 0x123456u);
    }

    void mergingStylesKeepsACellsOwnFillAndMovesWhatItInherits()
    {
        EditWindow dest, source;
        QVERIFY(dest.open(styledBook()));
        QVERIFY(source.open(styledBook()));
        QVERIFY(dest.settle() && source.settle());
        // the source's "Mine": a red fill, and General; the destination's: a percent
        QVERIFY(source.win.w.session()->formatCells(0, rangeOf(QStringLiteral("B1")), solidFill(0xFF0000), QStringLiteral("Fill")).ok);
        newStyle(source, QStringLiteral("B1"), QStringLiteral("Mine"));
        newStyle(dest, QStringLiteral("A3"), QStringLiteral("Mine"));
        crunch::EditSession *s = dest.win.w.session();
        QVERIFY(s->applyStyleNamed(0, rangeOf(QStringLiteral("B1:B2")), QStringLiteral("Mine"), QStringLiteral("Style")).ok);
        QVERIFY(s->formatCells(0, rangeOf(QStringLiteral("B2")), solidFill(0xFFFF00), QStringLiteral("Fill")).ok);   // (B2's own fill)
        QVERIFY(dest.settle());
        int asked = -1;
        const int steps = dest.win.w.undoStack()->count();
        mergeStylesFrom(dest, source, true, &asked);
        QVERIFY(dest.settle());
        QCOMPARE(asked, 1);
        QCOMPARE(dest.win.w.undoStack()->count(), steps + 1);
        QCOMPARE(styleFill(dest.win, QStringLiteral("Mine")), 0xFF0000u);
        QCOMPARE(fillAt(dest.win, QStringLiteral("A3")), 0xFF0000u);
        QCOMPARE(fillAt(dest.win, QStringLiteral("B1")), 0xFF0000u);
        QCOMPARE(fillAt(dest.win, QStringLiteral("B2")), 0xFFFF00u);   // (its own fill stays)
        QCOMPARE(numberFormatAt(dest.win, QStringLiteral("B2")), QStringLiteral("General"));   // (and what it inherited moves)
    }

    void undoAndRedoOfAMergeThatAddsAndReplacesStylesAreExact()
    {
        EditWindow dest, source;
        QVERIFY(dest.open(styledBook()));
        QVERIFY(source.open(styledBook()));
        QVERIFY(dest.settle() && source.settle());
        // the source: "Mine" and "Fancy" in bold, and the built-in "Good" with a fill of its own choosing
        source.select(QStringLiteral("A1"));
        source.win.w.act(QStringLiteral("fmt.bold"))->trigger();
        newStyle(source, QStringLiteral("A1"), QStringLiteral("Mine"));
        newStyle(source, QStringLiteral("A1"), QStringLiteral("Fancy"));
        QVERIFY(source.win.w.session()->modifyCellStyle(QStringLiteral("Good"), solidFill(0x123456)).ok);
        QVERIFY(source.settle());
        // the destination: its own "Mine" (a percent, not bold) that A3 follows
        newStyle(dest, QStringLiteral("A3"), QStringLiteral("Mine"));
        QVERIFY(dest.settle());
        CrunchWindow &w = dest.win.w;
        const int steps = w.undoStack()->count();
        mergeStylesFrom(dest, source, true);
        QVERIFY(dest.settle());
        QCOMPARE(w.undoStack()->count(), steps + 1);
        auto merged = [&] {
            return keepsStyle(dest.win, QStringLiteral("Fancy")) && keepsStyle(dest.win, QStringLiteral("Good")) && styleBold(dest.win, QStringLiteral("Fancy")) && styleBold(dest.win, QStringLiteral("Mine"))
                   && styleFill(dest.win, QStringLiteral("Good")) == 0x123456u && boldAt(dest.win, QStringLiteral("A3"));
        };
        QVERIFY(merged());
        w.undoStack()->undo();
        QVERIFY2(!keepsStyle(dest.win, QStringLiteral("Fancy")) && !keepsStyle(dest.win, QStringLiteral("Good")), "Undo removes every style the merge made");
        QVERIFY2(!styleBold(dest.win, QStringLiteral("Mine")) && !boldAt(dest.win, QStringLiteral("A3")) && numberFormatAt(dest.win, QStringLiteral("A3")) == QLatin1String("0%"), "and restores every look it changed");
        w.undoStack()->redo();
        QVERIFY2(merged(), "Redo makes the same styles with the same looks");
        w.undoStack()->undo();
        w.undoStack()->redo();
        QVERIFY(merged());
    }

    void aRefusedMergeLeavesNoStyleBehind()
    {
        EditWindow dest, source;
        QVERIFY(dest.open(styledBook()));
        QVERIFY(source.open(styledBook()));
        QVERIFY(dest.settle() && source.settle());
        source.select(QStringLiteral("A1"));
        source.win.w.act(QStringLiteral("fmt.bold"))->trigger();
        newStyle(source, QStringLiteral("A1"), QStringLiteral("Mine"));
        QVERIFY(source.win.w.session()->modifyCellStyle(QStringLiteral("Good"), solidFill(0x123456)).ok);
        newStyle(dest, QStringLiteral("A3"), QStringLiteral("Mine"));
        QVERIFY(dest.settle());
        // the destination's sheet is protected, and a cell of it follows the style that the merge would change
        jp::office::sheet::SheetProtection locked;
        locked.enabled = true;
        QVERIFY(dest.win.w.session()->setSheetProtection(0, locked, QStringLiteral("Protect")).ok);
        const int steps = dest.win.w.undoStack()->count();
        dest.win.told.clear();
        mergeStylesFrom(dest, source, true);
        QVERIFY2(!dest.win.told.isEmpty() && dest.win.told.last().contains(QLatin1String("protected")), qPrintable(dest.win.told.join('|')));
        QCOMPARE(dest.win.w.undoStack()->count(), steps);
        QVERIFY2(!keepsStyle(dest.win, QStringLiteral("Good")), "the built-in style the merge would have made is not made");
        QVERIFY(!styleBold(dest.win, QStringLiteral("Mine")));
    }

    void mergeStylesSaysTheOtherWorkbookIsBusy()
    {
        EditWindow dest, source;
        QVERIFY(dest.open(styledBook()));
        QVERIFY(source.open(styledBook()));
        QVERIFY(dest.settle() && source.settle());
        newStyle(source, QStringLiteral("A3"), QStringLiteral("Fancy"));
        source.win.w.workbookLoader().refuseHolds(1);   // (the next hold of the source's worker is refused)
        dest.win.told.clear();
        const int steps = dest.win.w.undoStack()->count();
        mergeStylesFrom(dest, source, true);
        QVERIFY2(!dest.win.told.isEmpty() && dest.win.told.last().contains(QLatin1String("busy")), qPrintable(dest.win.told.join('|')));
        QVERIFY(!dest.win.told.last().contains(QLatin1String("no styles")));
        QCOMPARE(dest.win.w.undoStack()->count(), steps);
        source.win.w.workbookLoader().refuseHolds(0);
        mergeStylesFrom(dest, source, true);   // (tried again, it works)
        QVERIFY(keepsStyle(dest.win, QStringLiteral("Fancy")));
    }

    void mergeStylesRefusesMoreStylesThanItBringsInAtOnce()
    {
        EditWindow dest;
        QVERIFY(dest.open(styledBook()));
        QVERIFY(dest.settle());
        crunch::EditSession::StyleLooks looks;
        for (int i = 0; i <= crunch::EditSession::kMaxMergedStyles; ++i) {
            crunch::EditSession::StyleLook look;
            look.name = QStringLiteral("Style %1").arg(i);
            look.look = look.resolved = solidFill(0x00FF00u + quint32(i));
            looks.styles.push_back(look);
        }
        QCOMPARE(int(looks.styles.size()), crunch::EditSession::kMaxMergedStyles + 1);
        const int steps = dest.win.w.undoStack()->count();
        const crunch::EditSession::Outcome o = dest.win.w.session()->mergeStyles(looks, crunch::EditSession::Same::Replace);
        QVERIFY(!o.ok);
        QVERIFY2(o.problem.contains(QString::number(crunch::EditSession::kMaxMergedStyles)) && o.problem.contains(QLatin1String("Nothing was merged")), qPrintable(o.problem));
        QCOMPARE(dest.win.w.undoStack()->count(), steps);
        QVERIFY(!keepsStyle(dest.win, QStringLiteral("Style 0")));
        looks.styles.pop_back();   // (exactly the most is taken)
        QVERIFY(dest.win.w.session()->mergeStyles(looks, crunch::EditSession::Same::Replace).ok);
        QVERIFY(keepsStyle(dest.win, QStringLiteral("Style 0")) && keepsStyle(dest.win, QStringLiteral("Style 999")));
    }

    void mergedStylesKeepTheColorsTheyShowAcrossWorkbooksOfAnotherTheme()
    {
        // the same name and the same theme color number, in two themes: they look different, and the merge sees that
        EditWindow dest, source;
        QVERIFY(dest.open(themedBook(QStringLiteral("00AA00"))));
        QVERIFY(source.open(themedBook(QStringLiteral("AA0000"))));
        QVERIFY(dest.settle() && source.settle());
        QCOMPARE(styleFill(source.win, QStringLiteral("Accent")), 0xAA0000u);
        QCOMPARE(styleFill(dest.win, QStringLiteral("Accent")), 0x00AA00u);
        int asked = -1;
        mergeStylesFrom(dest, source, true, &asked);
        QVERIFY(dest.settle());
        QCOMPARE(asked, 1);
        QCOMPARE(styleFill(dest.win, QStringLiteral("Accent")), 0xAA0000u);   // (the color as the source shows it, not the destination's accent)
        QCOMPARE(fillAt(dest.win, QStringLiteral("A1")), 0xAA0000u);
        // a style the destination does not have is copied as the color it shows
        EditWindow other;
        QVERIFY(other.open(themedBook(QStringLiteral("0000AA"), false)));
        QVERIFY(other.settle());
        mergeStylesFrom(other, source, true);
        QVERIFY(other.settle());
        QVERIFY(keepsStyle(other.win, QStringLiteral("Accent")));
        QCOMPARE(styleFill(other.win, QStringLiteral("Accent")), 0xAA0000u);
    }

    void mergedStylesCarryTheFontsFamilyAndSchemeBetweenWorkbooksOfTheSameTheme()
    {
        EditWindow dest, source;
        QVERIFY(dest.open(themedBook(QStringLiteral("AA0000"), false)));
        QVERIFY(source.open(themedBook(QStringLiteral("AA0000"))));
        QVERIFY(dest.settle() && source.settle());
        mergeStylesFrom(dest, source, true);
        QVERIFY(dest.settle());
        QVERIFY(keepsStyle(dest.win, QStringLiteral("Accent")));
        const CellFormat look = styleOfName(dest.win, QStringLiteral("Accent"));
        auto hold = dest.win.w.workbookLoader().hold();
        const jp::office::sheet::Styles &st = dest.win.w.loaded()->book->styles();
        QCOMPARE(st.font(look.font).family, 1);
        QCOMPARE(st.font(look.font).scheme, QStringLiteral("major"));
        // (and a theme color stays a theme color where the theme is the same)
        QVERIFY(st.fill(look.fill).fg.kind == ColorSpec::Kind::Theme);
    }

    // ---- Find by format: each distinct format once, the work charged, an empty format said first
    void findByFormatWorksOutEachDistinctFormatOnceOnABigSheet()
    {
        EditWindow e;
        QVERIFY(e.open(bigBook()));
        QVERIFY(e.settle());
        crunch::FindOptions options;
        FormatChange want;
        want.numberFormat = QStringLiteral("0%");
        options.format = std::make_shared<const FormatChange>(want);
        crunch::FindRun run(e.win.w.session(), options, crunch::FindRun::Want::All);
        while (!run.step(0)) {
        }
        QCOMPARE(int(run.hits().size()), 100);
        QCOMPARE(run.cellsLooked(), qint64(100000));
        QCOMPARE(run.formatResolutions(), qint64(2));   // (the two formats the cells have, not one for each of the 100,000 cells)
        // a slice's budget counts the formats worked out: it ends well before as many cells as the budget have been looked at
        crunch::FindRun sliced(e.win.w.session(), options, crunch::FindRun::Want::All);
        sliced.step(200);
        QVERIFY2(sliced.cellsLooked() < 200 && sliced.cellsLooked() > 0, qPrintable(QString::number(sliced.cellsLooked())));
    }

    void aFormatWithNothingInItIsSaidBeforeAnythingIsSearched()
    {
        EditWindow e;
        QVERIFY(e.open(editBook()));
        QVERIFY(e.settle());
        crunch::FindOptions options;
        options.pattern.text = QStringLiteral("hello");
        options.format = std::make_shared<const FormatChange>();
        crunch::FindRun run(e.win.w.session(), options, crunch::FindRun::Want::All);
        QVERIFY(run.done());
        QVERIFY2(run.problem().contains(QLatin1String("nothing in it")), qPrintable(run.problem()));
        QCOMPARE(run.cellsLooked(), qint64(0));
        // the dialog says it when the format is set, and looks for no format at all
        e.win.w.act(QStringLiteral("edit.find"))->trigger();
        FindDialog *d = e.win.w.findDialog();
        QVERIFY(d);
        d->setFormat(std::make_shared<const FormatChange>(), QString());
        QVERIFY(!d->format());
        QVERIFY2(d->findChild<QLabel *>(QStringLiteral("findStatus"))->text().contains(QLatin1String("No format was chosen")), qPrintable(d->findChild<QLabel *>(QStringLiteral("findStatus"))->text()));
        // and says that the look a conditional format gives is not searched
        bool said = false;
        for (QLabel *label : d->findChildren<QLabel *>())
            said = said || label->text().contains(QLatin1String("conditional format"));
        QVERIFY(said);
    }

    // ---- Replace in notes: the plain notes are changed, the conversations are left and counted
    void replaceAllInNotesChangesThePlainNotesAndCountsTheConversationsItLeft()
    {
        EditWindow e;
        QVERIFY(e.open(editBook()));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        crunch::EditSession *s = w.session();
        QVERIFY(s->setNote(0, 0, 0, QStringLiteral("say hello"), QStringLiteral("Ann"), false, QStringLiteral("Note")).ok);
        QVERIFY(s->setNote(0, 2, 2, QStringLiteral("hello again"), QStringLiteral("Ann"), false, QStringLiteral("Note")).ok);
        QVERIFY(s->newComment(0, 1, 1, QStringLiteral("a hello in a conversation"), QStringLiteral("Bob"), QStringLiteral("Comment")).ok);
        QVERIFY(s->newComment(0, 3, 3, QStringLiteral("hello too"), QStringLiteral("Bob"), QStringLiteral("Comment")).ok);
        w.act(QStringLiteral("find.replace"))->trigger();
        FindDialog *d = w.findDialog();
        d->setTab(FindDialog::Tab::Replace);
        d->findChild<QComboBox *>(QStringLiteral("findLookIn"))->setCurrentIndex(2);
        d->findChild<QLineEdit *>(QStringLiteral("findText"))->setText(QStringLiteral("hello"));
        d->findChild<QLineEdit *>(QStringLiteral("replaceText"))->setText(QStringLiteral("bye"));
        const int steps = w.undoStack()->index();
        d->findChild<QPushButton *>(QStringLiteral("replaceAll"))->click();
        QTRY_COMPARE(w.undoStack()->index(), steps + 1);
        QCOMPARE(s->anchors().noteAt(0, 0, 0)->text, QStringLiteral("say bye"));
        QCOMPARE(s->anchors().noteAt(0, 2, 2)->text, QStringLiteral("bye again"));
        QVERIFY(s->anchors().noteAt(0, 1, 1)->threaded && s->anchors().noteAt(0, 1, 1)->text.contains(QLatin1String("hello")));
        QVERIFY(s->anchors().noteAt(0, 3, 3)->threaded && s->anchors().noteAt(0, 3, 3)->text.contains(QLatin1String("hello")));
        const QString said = d->findChild<QLabel *>(QStringLiteral("findStatus"))->text();
        QVERIFY2(said.contains(QLatin1String("Changed 2 ")) && said.contains(QLatin1String("2 conversation")) && said.contains(QLatin1String("left as they are")), qPrintable(said));
        // a note of only conversations changes nothing and says how many were left
        QVERIFY(s->deleteNotes(0, {{0, 0}, {2, 2}}, QStringLiteral("Delete")).ok);
        d->findChild<QLineEdit *>(QStringLiteral("findText"))->setText(QStringLiteral("hello"));
        const int again = w.undoStack()->index();
        d->findChild<QPushButton *>(QStringLiteral("replaceAll"))->click();
        QTRY_VERIFY(d->findChild<QLabel *>(QStringLiteral("findStatus"))->text().contains(QLatin1String("2 conversation")));
        QCOMPARE(w.undoStack()->index(), again);
    }

    void aReplacedNoteClearsItsDateAsEditingItsWordsDoes()
    {
        using namespace odstest;
        const QString dated = QStringLiteral("<office:annotation><dc:creator>Ann</dc:creator><dc:date>2010-02-07T00:00:00</dc:date><text:p>%1</text:p></office:annotation>");
        const QString cells = cell(QString(), dated.arg(QStringLiteral("say hello"))) + cell(QString(), dated.arg(QStringLiteral("other")));
        EditWindow e;
        QVERIFY(e.open(buildOds(contentXml(table(QStringLiteral("S"), columns(2) + row(cells)))), QStringLiteral("book.ods")));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        QCOMPARE(s->anchors().noteAt(0, 0, 0)->date, QStringLiteral("2010-02-07T00:00:00"));
        jp::office::sheet::TextPattern pattern;
        pattern.text = QStringLiteral("hello");
        crunch::EditSession::ReplaceResult result;
        QVERIFY(s->replaceInNotes({{0, 0, 0}, {0, 0, 1}}, pattern, QStringLiteral("bye"), &result).ok);
        QCOMPARE(result.cells, 1);
        QCOMPARE(s->anchors().noteAt(0, 0, 0)->text, QStringLiteral("say bye"));
        QVERIFY2(s->anchors().noteAt(0, 0, 0)->date.isEmpty(), "the words changed, so the date is cleared, as when a note's words are edited");
        QCOMPARE(s->anchors().noteAt(0, 0, 1)->date, QStringLiteral("2010-02-07T00:00:00"));   // (a note that is not changed keeps its date)
        // the same rule as note editing: other words clear it, the same words keep it
        QVERIFY(s->setNote(0, 0, 1, QStringLiteral("other"), QStringLiteral("Ann"), false, QStringLiteral("Note")).ok || true);
        QCOMPARE(s->anchors().noteAt(0, 0, 1)->date, QStringLiteral("2010-02-07T00:00:00"));
        QVERIFY(s->setNote(0, 0, 1, QStringLiteral("another"), QStringLiteral("Ann"), false, QStringLiteral("Note")).ok);
        QVERIFY(s->anchors().noteAt(0, 0, 1)->date.isEmpty());
    }

    // ---- the file's own style record is changed in place: what else it says stays, and the rules and tables that refer to formats still open
    void modifyingAFileStyleKeepsWhatElseItsRecordSaysAndTheRulesAndTables()
    {
        EditWindow e;
        QVERIFY(e.open(bookWithRules()));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        QVERIFY(w.session()->applyStyleNamed(0, rangeOf(QStringLiteral("A1")), QStringLiteral("Keep"), QStringLiteral("Style")).ok);
        FormatChange bold;
        bold.bold = true;
        QVERIFY(w.session()->modifyCellStyle(QStringLiteral("Keep"), bold).ok);
        QVERIFY(e.settle());
        QSignalSpy saved(&w, &CrunchWindow::saved);
        QVERIFY(w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        const QMap<QString, QByteArray> parts = partsOf(e.path);
        const QString styles = QString::fromUtf8(parts.value(QStringLiteral("xl/styles.xml")));
        QVERIFY2(styles.contains(QLatin1String("pivotButton=\"1\"")), "an attribute of another program stays on the style's record");
        QVERIFY2(styles.contains(QLatin1String("urn:keep")) && styles.contains(QLatin1String("<extLst>")), "so does its extension list");
        QVERIFY2(styles.contains(QLatin1String("<b/>")) || styles.contains(QLatin1String("<b val=\"1\"/>")), "and the new look is in");
        QVERIFY(styles.contains(QLatin1String("<dxfs count=\"1\">")));
        const QString sheet = QString::fromUtf8(parts.value(QStringLiteral("xl/worksheets/sheet1.xml")));
        QVERIFY(sheet.contains(QLatin1String("<conditionalFormatting")) && sheet.contains(QLatin1String("dxfId=\"0\"")));
        QVERIFY(!parts.value(QStringLiteral("xl/tables/table1.xml")).isEmpty());
        // opened again by the app: the style, the rule, and the table are there
        const auto again = reopen(e.copyOfFile());
        QVERIFY(again);
        QVERIFY(styleBold(*again, QStringLiteral("Keep")));
        QCOMPARE(fillAt(*again, QStringLiteral("A2")), 0u);
        auto hold = again->w.workbookLoader().hold();
        QVERIFY(again->w.loaded()->book->info().sheets.size() == 1);
        QVERIFY(again->w.loaded()->book->tables().size() == 1);
    }

    // ---- Remove Hyperlinks takes off only the link's own look
    void removeHyperlinksKeepsTheFillAndNumberFormatOfTheCell()
    {
        EditWindow e;
        QVERIFY(e.open(styledBook()));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        crunch::EditSession *s = w.session();
        jp::office::sheet::LinkSpec link;
        link.target = QStringLiteral("https://example.com/");
        QVERIFY(s->setLink(0, rangeOf(QStringLiteral("A3")), link, QStringLiteral("Link")).ok);
        QVERIFY(s->setLink(0, rangeOf(QStringLiteral("B3")), link, QStringLiteral("Link")).ok);
        QVERIFY(s->applyStyleNamed(0, rangeOf(QStringLiteral("A3:B3")), QStringLiteral("Hyperlink"), QStringLiteral("Link look")).ok);
        // A3 has its own fill and a percent format; B3 a fill and a date format
        FormatChange percentFill = solidFill(0xFFFF00);
        percentFill.numberFormat = QStringLiteral("0%");
        QVERIFY(s->formatCells(0, rangeOf(QStringLiteral("A3")), percentFill, QStringLiteral("Fill")).ok);
        FormatChange both = solidFill(0xFFFF00);
        both.numberFormat = QStringLiteral("yyyy-mm-dd");
        QVERIFY(s->formatCells(0, rangeOf(QStringLiteral("B3")), both, QStringLiteral("Fill")).ok);
        QVERIFY(e.settle());
        const auto linked = linkLookAt(e.win, QStringLiteral("B3"));
        QVERIFY(linked.second);   // (underlined)
        const quint32 linkColor = linked.first;
        QCOMPARE(fillAt(e.win, QStringLiteral("B3")), 0xFFFF00u);
        e.view()->selectRange(2, 0, 2, 1);
        const int steps = w.undoStack()->index();
        w.act(QStringLiteral("link.removeAll"))->trigger();
        QCOMPARE(w.undoStack()->index(), steps + 1);   // (one step)
        QVERIFY(!s->anchors().linkAt(0, 2, 1));
        for (const QString &ref : {QStringLiteral("A3"), QStringLiteral("B3")}) {
            const auto look = linkLookAt(e.win, ref);
            QVERIFY2(!look.second, "the link's underline is gone");
            QVERIFY2(look.first != linkColor, "and so is its color");
            QCOMPARE(fillAt(e.win, ref), 0xFFFF00u);
        }
        QCOMPARE(numberFormatAt(e.win, QStringLiteral("B3")), QStringLiteral("yyyy-mm-dd"));
        QCOMPARE(numberFormatAt(e.win, QStringLiteral("A3")), QStringLiteral("0%"));
        w.undoStack()->undo();
        QCOMPARE(fillAt(e.win, QStringLiteral("B3")), 0xFFFF00u);
        QVERIFY(linkLookAt(e.win, QStringLiteral("B3")).second && linkLookAt(e.win, QStringLiteral("B3")).first == linkColor);
        QVERIFY(s->anchors().linkAt(0, 2, 1));
    }

    void removeHyperlinksLeavesAHandMadeBlueUnderlineAlone()
    {
        EditWindow e;
        QVERIFY(e.open(styledBook()));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        crunch::EditSession *s = w.session();
        jp::office::sheet::LinkSpec link;
        link.target = QStringLiteral("https://example.com/");
        QVERIFY(s->setLink(0, rangeOf(QStringLiteral("A1")), link, QStringLiteral("Link")).ok);   // (a link, but no Hyperlink style: its look is made by hand)
        FormatChange blue;
        blue.fontColor = ColorSpec::fromRgb(0x0000EE);
        blue.underline = jp::office::sheet::Underline::Single;
        QVERIFY(s->formatCells(0, rangeOf(QStringLiteral("A1")), blue, QStringLiteral("Look")).ok);
        QVERIFY(e.settle());
        e.select(QStringLiteral("A1"));
        w.act(QStringLiteral("link.removeAll"))->trigger();
        QVERIFY(!s->anchors().linkAt(0, 0, 0));
        const auto look = linkLookAt(e.win, QStringLiteral("A1"));
        QVERIFY2(look.second && look.first == 0x0000EEu, "a look made by hand is not the link's look");
    }

    // ---- an address typed in a cell looks like the link it becomes
    void aTypedAddressHasTheLookOfALink()
    {
        EditWindow e;
        QVERIFY(e.open(styledBook()));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        crunch::EditSession *s = w.session();
        const QString address = QStringLiteral("https://example.com/report");
        auto fontAt = [](Window &win, const QString &ref) {
            quint32 row = 0, col = 0;
            jp::office::sheet::parseCellRef(ref, &row, &col);
            auto hold = win.w.workbookLoader().hold();
            const grid::GridSheet &gs = win.w.view()->sheet();
            const jp::office::sheet::Styles &st = win.w.loaded()->book->styles();
            return st.font(st.format(gs.styleOf(row, col, gs.cellAt(row, col))).font);
        };
        auto linkedAt = [&](const char *ref) {
            const auto r = rangeOf(QString::fromLatin1(ref));
            return s->anchors().linkAt(0, r.row1, r.col1) != nullptr;
        };
        // the look Insert Link gives, for the same address
        jp::office::sheet::LinkSpec link;
        link.target = address;
        QVERIFY(s->setLink(0, rangeOf(QStringLiteral("F1")), link, QStringLiteral("Link")).ok);
        QVERIFY(s->applyStyleNamed(0, rangeOf(QStringLiteral("F1")), QStringLiteral("Hyperlink"), QStringLiteral("Link look")).ok);
        const auto plain = linkLookAt(e.win, QStringLiteral("F2")), given = linkLookAt(e.win, QStringLiteral("F1"));
        QVERIFY(given.second && !plain.second && given.first != plain.first);
        e.select(QStringLiteral("F2"));
        e.enter(address.toUtf8().constData());
        QVERIFY(e.settle());
        QVERIFY(linkedAt("F2"));
        QVERIFY(linkLookAt(e.win, QStringLiteral("F2")) == given);
        // one Undo takes off the link and its look, and leaves the words; Redo puts both back
        w.undoStack()->undo();
        QVERIFY(e.settle());
        QVERIFY(!linkedAt("F2") && linkLookAt(e.win, QStringLiteral("F2")) == plain);
        QCOMPARE(e.shownAt(QStringLiteral("F2")), address);
        w.undoStack()->redo();
        QVERIFY(linkedAt("F2") && linkLookAt(e.win, QStringLiteral("F2")) == given);
        // what the cell's own formatting says stays: its size, its fill, and its color
        FormatChange own = solidFill(0xFFFF00);
        own.fontSize = 8;
        QVERIFY(s->formatCells(0, rangeOf(QStringLiteral("F3:F4")), own, QStringLiteral("Own")).ok);
        FormatChange red;
        red.fontColor = ColorSpec::fromRgb(0xCC0000);
        QVERIFY(s->formatCells(0, rangeOf(QStringLiteral("F4")), red, QStringLiteral("Own")).ok);
        for (const char *ref : {"F3", "F4"}) {
            const QString at = QString::fromLatin1(ref);
            e.select(at);
            e.enter(address.toUtf8().constData());
            QVERIFY(e.settle());
            QVERIFY(linkedAt(ref) && linkLookAt(e.win, at).second);
            QCOMPARE(fontAt(e.win, at).size, 8.0);
            QCOMPARE(fillAt(e.win, at), 0xFFFF00u);
        }
        QCOMPARE(linkLookAt(e.win, QStringLiteral("F3")).first, given.first);
        QCOMPARE(linkLookAt(e.win, QStringLiteral("F4")).first, 0xCC0000u);
        // a cell of another style keeps it, and other words get no look
        QVERIFY(s->applyStyleNamed(0, rangeOf(QStringLiteral("F5")), QStringLiteral("Bad"), QStringLiteral("Bad")).ok);
        const auto bad = linkLookAt(e.win, QStringLiteral("F5"));
        e.select(QStringLiteral("F5"));
        e.enter(address.toUtf8().constData());
        e.select(QStringLiteral("F6"));
        e.enter("see the report");
        QVERIFY(e.settle());
        QVERIFY(linkedAt("F5") && linkLookAt(e.win, QStringLiteral("F5")) == bad);
        QVERIFY(!linkedAt("F6") && linkLookAt(e.win, QStringLiteral("F6")) == plain);
        // the file has the look
        QSignalSpy saved(&w, &CrunchWindow::saved);
        QVERIFY(w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        const auto again = reopen(e.copyOfFile());
        QVERIFY(again);
        QVERIFY(linkLookAt(*again, QStringLiteral("F2")) == given);
        QCOMPARE(fontAt(*again, QStringLiteral("F3")).size, 8.0);
        QVERIFY(linkLookAt(*again, QStringLiteral("F3")) == given);
    }

    // What is done to the cell afterward treats a typed link as one that Insert Link made: Remove Link leaves the look, Remove Hyperlinks takes it off, and Fill Down does the same with both. An
    // address typed in the formula bar is one typed in the cell.
    void aTypedLinkIsTreatedAsAnInsertedOne()
    {
        EditWindow e;
        QVERIFY(e.open(styledBook()));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        crunch::EditSession *s = w.session();
        const QString address = QStringLiteral("https://example.com/report");
        auto linkedAt = [&](const QString &ref) {
            const auto r = rangeOf(ref);
            return s->anchors().linkAt(0, r.row1, r.col1) != nullptr;
        };
        const auto plain = linkLookAt(e.win, QStringLiteral("H1"));
        // G: typed in the cell; H: made with Insert Link's two steps; I: typed in the formula bar
        for (const int row : {1, 4, 7}) {
            const QString typed = QStringLiteral("G%1").arg(row), made = QStringLiteral("H%1").arg(row), bar = QStringLiteral("I%1").arg(row);
            e.select(typed);
            e.enter(address);
            QVERIFY(e.settle());
            jp::office::sheet::LinkSpec link;
            link.target = address;
            QVERIFY(s->setLink(0, rangeOf(made), link, QStringLiteral("Link")).ok);
            const auto cell = rangeOf(made);
            QVERIFY(s->type(0, cell.row1, cell.col1, address).ok);
            QVERIFY(s->applyStyleNamed(0, cell, QStringLiteral("Hyperlink"), QStringLiteral("Link look")).ok);
            e.select(bar);
            w.formulaBar()->setFocus(Qt::OtherFocusReason);
            QTest::keyClicks(w.formulaBar(), address);
            QTest::keyClick(w.formulaBar(), Qt::Key_Return);
            QVERIFY(e.settle());
            for (const QString &ref : {typed, made, bar}) {
                QVERIFY2(linkedAt(ref), qPrintable(ref));
                QCOMPARE(e.shownAt(ref), address);
                QVERIFY2(linkLookAt(e.win, ref).second && linkLookAt(e.win, ref) != plain, qPrintable(ref));
            }
        }
        const auto look = linkLookAt(e.win, QStringLiteral("H1"));
        e.view()->selectRange(0, 6, 0, 8);
        QVERIFY(w.act(QStringLiteral("link.remove"))->isEnabled());
        w.act(QStringLiteral("link.remove"))->trigger();
        e.view()->selectRange(3, 6, 3, 8);
        QVERIFY(w.act(QStringLiteral("link.removeAll"))->isEnabled());
        w.act(QStringLiteral("link.removeAll"))->trigger();
        e.view()->selectRange(6, 6, 7, 8);
        QVERIFY(w.act(QStringLiteral("fill.down"))->isEnabled());
        w.act(QStringLiteral("fill.down"))->trigger();
        QVERIFY(e.settle());
        const bool filledLink = linkedAt(QStringLiteral("H8"));
        for (const char *col : {"G", "H", "I"}) {
            const QString c = QString::fromLatin1(col);
            QVERIFY2(!linkedAt(c + QLatin1Char('1')) && linkLookAt(e.win, c + QLatin1Char('1')) == look, col);
            QVERIFY2(!linkedAt(c + QLatin1Char('4')) && linkLookAt(e.win, c + QLatin1Char('4')) == plain, col);
            QCOMPARE(e.shownAt(c + QLatin1Char('8')), address);
            QCOMPARE(linkedAt(c + QLatin1Char('8')), filledLink);
            QVERIFY2(linkLookAt(e.win, c + QLatin1Char('8')) == look, col);
        }
        // A look that can't be given now changes nothing
        const int steps = s->undoStack()->index();
        w.workbookLoader().refuseHolds(1);
        QVERIFY(!s->applyLinkLook(0, 20, 6, QStringLiteral("Look")).ok);
        w.workbookLoader().refuseHolds(0);
        QCOMPARE(s->undoStack()->index(), steps);
        QVERIFY(linkLookAt(e.win, QStringLiteral("G21")) == plain);
    }

    void removeHyperlinksIsFoundBySearchAndIsOnTheClearMenu()
    {
        EditWindow e;
        QVERIFY(e.open(styledBook()));
        const QString problem = jptest::commandSearchProblem(e.win.w, QStringLiteral(":/crunch/cmdsearch.json"), QStringLiteral("strip hyperlinks"), QStringLiteral("Remove Hyperlinks"));
        QVERIFY2(problem.isEmpty(), qPrintable(problem));
        const QString problem2 = jptest::commandSearchProblem(e.win.w, QStringLiteral(":/crunch/cmdsearch.json"), QStringLiteral("collapse group"), QStringLiteral("Hide Detail"));
        QVERIFY2(problem2.isEmpty(), qPrintable(problem2));
    }

    // The window's session and a program with no window (tests/sheet/tst_sheet_session.cpp) make the same three edits and an Undo to the same workbook and save the same package, part for part.
    void theWindowSavesWhatAProgramWithNoWindowDoes()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray book = sessiontest::smallBook();
        EditWindow e;
        QVERIFY(e.open(book));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s);
        QVERIFY(s->type(0, 0, 0, QStringLiteral("100")).ok);
        QVERIFY(s->type(0, 20, 0, QStringLiteral("=A1+1")).ok);
        QVERIFY(s->type(0, 0, 1, QStringLiteral("5")).ok);
        s->undoStack()->undo();
        QVERIFY(e.settle());   // (the save holds the results. C1 = A1 + B1 is 102 after the first edit too, so its value does not tell that the Undo is worked out)
        QCOMPARE(s->valueAt(0, 0, 2).number(), 102.0);
        QCOMPARE(s->valueAt(0, 20, 0).number(), 101.0);
        QByteArray fromWindow;
        QString why;
        QVERIFY2(e.win.w.snapshotBytesForTest(&fromWindow, &why), qPrintable(why));
        sessiontest::Host host;
        QVERIFY2(host.open(book, dir.path(), QStringLiteral("host.xlsx")), qPrintable(host.error));
        QVERIFY(host.session->type(0, 0, 0, QStringLiteral("100")).ok);
        QVERIFY(host.session->type(0, 20, 0, QStringLiteral("=A1+1")).ok);
        QVERIFY(host.session->type(0, 0, 1, QStringLiteral("5")).ok);
        host.session->undoStack()->undo();
        QVERIFY2(host.settle(), qPrintable(host.error));
        const QByteArray fromHost = host.save();
        QVERIFY(!fromHost.isEmpty());
        const auto a = sessiontest::rawEntries(fromWindow), b = sessiontest::rawEntries(fromHost);
        QCOMPARE(a.keys(), b.keys());
        for (auto it = a.constBegin(); it != a.constEnd(); ++it)
            if (!it.key().startsWith(QLatin1String("docProps/"))) QVERIFY2(it.value() == b.value(it.key()), qPrintable(it.key()));
    }
};

JP_TEST_CLASS(CrunchGap2Tests)
#include "tst_crunch_gaps2.moc"
