// Tests of what the grid shows of cells (libs/shell/grid: look.h, text.h, gridsheet.h): how a cell format becomes a look (colors resolved, the widest digit of the default
// font), the text a value makes in its number format and when it is too wide for its cell, where text sits and how far it spills into empty cells, the geometry a sheet's
// file gives the grid, and the cache of what cells say. Fonts are never measured here: a meter of a fixed width stands in, so that the numbers are the same on every system.
#include "sheethelpers.h"

#include "calc/numfmt.h"
#include "grid/gridsheet.h"
#include "grid/look.h"
#include "grid/text.h"
#include "sheet/blankbook.h"
#include "sheet/calculation.h"
#include "calchelpers.h"

#include <QBuffer>
#include <cmath>

using namespace jp::grid;

namespace {

// Seven for every character, whatever the font: the width of a digit of the usual default font.
class SmallFontMeter : public TextMeter {
public:
    double width(const QString &text, const CellLook &) const override { return 6.0 * text.size(); }
};

class LargeFontMeter : public TextMeter {
public:
    double width(const QString &text, const CellLook &) const override { return 11.0 * text.size(); }
};

class FixedMeter : public TextMeter {
public:
    double width(const QString &text, const CellLook &) const override { return 7.0 * text.size(); }
};

// The widths of Arial at 10 points (13.33 pixels), as the exact-size measure gives them: a digit 7.4209, a minus 4.4434, a point 3.7070, an E 8.8999, a plus 7.7925, other characters like a digit.
// The practice workbooks' reference pages were measured against these (the columns of 46 and 53 pixels of the pivot sheet among them).
class ArialMeter : public TextMeter {
public:
    double width(const QString &text, const CellLook &) const override { return fitWidth(text, CellLook()); }
    double fitWidth(const QString &text, const CellLook &) const override
    {
        double w = 0;
        for (const QChar c : text) w += c == QLatin1Char('-') ? 4.4434 : c == QLatin1Char('.') ? 3.7070 : c == QLatin1Char('E') ? 8.8999 : c == QLatin1Char('+') ? 7.7925 : 7.4209;
        return w;
    }
};

const FixedMeter kMeter;
const ArialMeter kArialMeter;
const SmallFontMeter kSmallFontMeter;
const LargeFontMeter kLargeFontMeter;

CellLook lookWithFormat(const QString &code, HAlign h = HAlign::General)
{
    CellLook look;
    look.format = jp::calc::NumberFormat(code);
    look.hasFormat = !look.format.isGeneral();
    look.horizontal = h;
    return look;
}

Shown show(const jp::calc::Value &v, const CellLook &look, double width)
{
    return showValue(v, look, jp::calc::DateSystem::Date1900, width, 7, kMeter);
}

PlacedCell numberCell(quint32 row, quint32 col, double v, quint32 style = 0)
{
    PlacedCell c;
    c.row = row;
    c.col = quint16(col);
    c.cell.type = CellType::Number;
    c.cell.number = v;
    c.cell.style = style;
    return c;
}

} // namespace

class GridCellTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    // A cell format becomes a look with every color resolved, the font, the fill, the borders, the alignment, and the number format of its code.
    void aCellFormatBecomesALookWithItsColorsResolved()
    {
        Styles s;
        s.theme[4] = 0x336699;
        FontSpec f;
        f.name = QStringLiteral("Arial");
        f.size = 14.5;
        f.bold = f.italic = f.strike = true;
        f.underline = Underline::Double;
        f.color.kind = ColorSpec::Kind::Rgb;
        f.color.rgb = 0xFF0000;
        s.fonts = {FontSpec(), f};
        FillSpec solid;
        solid.pattern = PatternKind::Solid;
        solid.fg.kind = ColorSpec::Kind::Theme;
        solid.fg.index = 4;
        FillSpec grid;
        grid.pattern = PatternKind::DarkGrid;
        grid.fg.kind = ColorSpec::Kind::Rgb;
        grid.fg.rgb = 0x00FF00;
        s.fills = {FillSpec(), solid, grid};
        BorderSpec b;
        b.left.style = BorderStyle::Thin;
        b.left.color.kind = ColorSpec::Kind::Auto;
        b.right.style = BorderStyle::MediumDashDot;
        b.right.color.kind = ColorSpec::Kind::Rgb;
        b.right.color.rgb = 0x0000FF;
        b.top.style = BorderStyle::Double;
        b.diagonal.style = BorderStyle::Dotted;
        b.diagonalUp = true;
        s.borders = {BorderSpec(), b};
        CellFormat plain, rich, patterned;
        rich.numFmtId = 164;
        rich.font = 1;
        rich.fill = 1;
        rich.border = 1;
        rich.horizontal = HAlign::Center;
        rich.vertical = VAlign::Top;
        rich.wrap = true;
        rich.indent = 2;
        rich.rotation = 45;
        patterned.fill = 2;
        s.formats = {plain, rich, patterned};
        s.cellXfs = {0, 164, 0};
        s.numFmts.insert(164, QStringLiteral("0.00;[Red]-0.00"));
        LookTable t(&s);
        const CellLook &l = t.look(1);
        QCOMPARE(l.family, QStringLiteral("Arial"));
        QCOMPARE(l.pointSize, 14.5);
        QVERIFY(l.bold && l.italic && l.strike);
        QVERIFY(l.underline == Underline::Double);
        QCOMPARE(l.textColor, QRgb(0xFFFF0000));
        QVERIFY(l.pattern == PatternKind::Solid);
        QCOMPARE(l.fg, QRgb(0xFF336699));
        QVERIFY(l.left.style == BorderStyle::Thin);
        QCOMPARE(l.left.color, QRgb(0xFF000000));   // (automatic is black)
        QVERIFY(l.right.style == BorderStyle::MediumDashDot);
        QCOMPARE(l.right.color, QRgb(0xFF0000FF));
        QVERIFY(l.top.style == BorderStyle::Double);
        QVERIFY(l.diagonalUp && !l.diagonalDown);
        QVERIFY(l.hasBorder() && l.hasFill());
        QVERIFY(l.horizontal == HAlign::Center && l.vertical == VAlign::Top);
        QVERIFY(l.wrap && !l.shrink);
        QCOMPARE(l.indent, 2);
        QCOMPARE(l.rotation, 45);
        QVERIFY(l.hasFormat);
        QCOMPARE(l.format.code(), QStringLiteral("0.00;[Red]-0.00"));
        // a pattern is the foreground over the background (which is white where the file names none)
        const CellLook &g = t.look(2);
        QVERIFY(g.pattern == PatternKind::DarkGrid);
        QCOMPARE(g.fg, QRgb(0xFF00FF00));
        QCOMPARE(g.bg, QRgb(0xFFFFFFFF));
        // the plain look: no fill, no border, black text, General
        const CellLook &p = t.look(0);
        QVERIFY(!p.hasFill() && !p.hasBorder() && !p.hasFormat);
        QCOMPARE(p.textColor, QRgb(0xFF000000));
        // a place the file doesn't have is the plain look too
        QVERIFY(!t.look(99).hasFill() && !t.look(99).hasFormat);
        // a solid fill with no color is no fill
        FillSpec none;
        none.pattern = PatternKind::Solid;
        s.fills = {none};
        LookTable t2(&s);
        QVERIFY(!t2.look(2).hasFill());
    }

    // Every look with the same font (family, size, and style) has the same font id, and each other font its own: the drawing keys its fonts by it.
    void looksWithTheSameFontShareAFontId()
    {
        Styles s;
        FontSpec a, b, c;
        a.name = QStringLiteral("Arial");
        a.size = 10;
        b = a;
        c = a;
        c.bold = true;
        s.fonts = {a, b, c};
        CellFormat x, y, z, w;
        x.font = 0;
        y.font = 1;   // another font entry of the same font
        z.font = 2;
        w.font = 0;
        w.fill = 0;
        s.formats = {x, y, z, w};
        s.cellXfs = {0, 0, 0, 0};
        LookTable t(&s);
        QCOMPARE(t.look(0).fontId, t.look(1).fontId);
        QCOMPARE(t.look(0).fontId, t.look(3).fontId);
        QVERIFY(t.look(0).fontId != t.look(2).fontId);
        // (and still the same after the looks were let go of)
        const quint32 id = t.look(2).fontId;
        t.trim();
        for (quint32 i = 0; i < 6000; ++i) t.look(i % 4 == 0 ? 0 : i % 4);
        t.trim();
        QCOMPARE(t.look(2).fontId, id);
    }

    // A table of a million cell formats holds only as many looks as a screen shows: the looks are let go of at the start of a screen, and are right after that.
    void aDeepTableOfCellFormatsHoldsFewLooks()
    {
        Styles s;
        FontSpec f;
        f.name = QStringLiteral("Calibri");
        s.fonts = {f};
        for (int i = 0; i < 20000; ++i) {
            CellFormat c;
            c.indent = quint8(i % 16);
            c.numFmtId = 0;
            s.formats.append(c);
            s.cellXfs.append(0);
        }
        LookTable t(&s);
        // (a screen asks for at most a few hundred at a time)
        for (quint32 i = 0; i < 20000; ++i) {
            if (i % 100 == 0) t.trim();
            QCOMPARE(t.look(i).indent, int(i % 16));
        }
        QCOMPARE(t.made(), qint64(20000));
        QVERIFY(t.held() <= LookTable::kMaxHeld + 100);
        // asked for again, a look held is not made again
        const qint64 before = t.made();
        t.look(19999);
        QCOMPARE(t.made(), before);
    }

    // The width of the widest digit that a column's characters are counted in follows the default font.
    void theWidestDigitFollowsTheDefaultFont()
    {
        auto widthFor = [](const QString &name, double size) {
            Styles s;
            FontSpec f;
            f.name = name;
            f.size = size;
            s.fonts = {f};
            return LookTable(&s).maxDigitWidth();
        };
        QCOMPARE(widthFor("Calibri", 11), 7);
        QCOMPARE(widthFor("Arial", 10), 7);
        QCOMPARE(widthFor("Arial", 11), 8);
        QCOMPARE(widthFor("Verdana", 10), 8);
        QCOMPARE(widthFor("Calibri", 12), 8);
        QCOMPARE(widthFor("Some Font Nobody Has", 11), 8);
        QCOMPARE(LookTable().maxDigitWidth(), 7);   // (no styles: the usual)
        // the styles part a first format makes for a workbook that had none measures as the workbook did before it (no list of fonts: 7), so the columns keep their widths
        {
            QByteArray xml = jp::office::sheet::emptyStylesXml();
            QBuffer buffer(&xml);
            QVERIFY(buffer.open(QIODevice::ReadOnly));
            Styles made;
            QString why;
            QVERIFY2(jp::office::sheet::readStyles(&buffer, jp::office::sheet::Limits(), &made, &why), qPrintable(why));
            QCOMPARE(LookTable(&made).maxDigitWidth(), LookTable().maxDigitWidth());
        }
        QVERIFY(widthFor("Arial", 400) <= 255);
        QVERIFY(widthFor("Arial", 1) >= 1);
    }

    // The width and height numbers of a file are turned to the grid's pixels the way the format does it.
    void sizesOfAFileBecomePixels()
    {
        QCOMPARE(GridSheet::columnPixels(9.140625, 7), 64);
        QCOMPARE(GridSheet::columnPixels(12.7109375, 7), 89);
        QCOMPARE(GridSheet::columnPixels(0, 7), 0);
        QCOMPARE(GridSheet::columnPixels(255, 7), 1785);
        QCOMPARE(GridSheet::rowPixels(15), 20);
        QCOMPARE(GridSheet::rowPixels(12.75), 17);
        QCOMPARE(GridSheet::rowPixels(409.5), 546);
        QCOMPARE(GridSheet::rowPixels(0), 0);
    }

    // A number is shown through the format of its cell, in the color the format's section asks for; text, true and false, and an error as they are.
    void valuesAreShownThroughTheirFormats()
    {
        const CellLook money = lookWithFormat(QStringLiteral("#,##0.00;[Red]-#,##0.00"));
        Shown s = show(jp::calc::Value::number(1234.5), money, 120);
        QCOMPARE(s.text, QStringLiteral("1,234.50"));
        QCOMPARE(s.color, QRgb(0));
        s = show(jp::calc::Value::number(-1234.5), money, 120);
        QCOMPARE(s.text, QStringLiteral("-1,234.50"));
        QCOMPARE(s.color, QRgb(0xFF000000) | jp::calc::formatColorRgb(3));
        QVERIFY(s.kind == Kind::Number);
        s = show(jp::calc::Value::number(45366), lookWithFormat(QStringLiteral("yyyy-mm-dd")), 120);
        QCOMPARE(s.text, QStringLiteral("2024-03-15"));
        s = show(jp::calc::Value::number(0.256), lookWithFormat(QStringLiteral("0%")), 120);
        QCOMPARE(s.text, QStringLiteral("26%"));
        s = show(jp::calc::Value::text(QStringLiteral("hello")), CellLook(), 120);
        QCOMPARE(s.text, QStringLiteral("hello"));
        QVERIFY(s.kind == Kind::Text);
        s = show(jp::calc::Value::text(QStringLiteral("abc")), lookWithFormat(QStringLiteral("0;0;0;\"text: \"@")), 120);
        QCOMPARE(s.text, QStringLiteral("text: abc"));
        s = show(jp::calc::Value::boolean(true), CellLook(), 120);
        QCOMPARE(s.text, QStringLiteral("TRUE"));
        QVERIFY(s.kind == Kind::Bool);
        s = show(jp::calc::Value::error(jp::calc::ErrorKind::Div0), CellLook(), 120);
        QCOMPARE(s.text, QStringLiteral("#DIV/0!"));
        QVERIFY(s.kind == Kind::Error);
        s = show(jp::calc::Value(), CellLook(), 120);
        QVERIFY(s.kind == Kind::Empty && s.text.isEmpty());
        // a line break in a text that is not wrapped is a space; in one that is wrapped it stays
        s = show(jp::calc::Value::text(QStringLiteral("one\ntwo")), CellLook(), 200);
        QCOMPARE(s.text, QStringLiteral("one two"));
        CellLook wrapped;
        wrapped.wrap = true;
        s = show(jp::calc::Value::text(QStringLiteral("one\ntwo")), wrapped, 200);
        QCOMPARE(s.text, QStringLiteral("one\ntwo"));
        // the format of "fill with this" and the padding of "as wide as this" are kept for the drawing
        s = show(jp::calc::Value::number(5), lookWithFormat(QStringLiteral("_($* #,##0_)")), 200);
        QVERIFY(s.fillAt >= 0);
        QCOMPARE(s.fillChar, QChar(' '));
        // a value the format cannot show fills its cell with "#"
        s = show(jp::calc::Value::number(-5), lookWithFormat(QStringLiteral("yyyy-mm-dd")), 100);
        QVERIFY(s.hashes);
        QVERIFY(s.text.startsWith(QLatin1Char('#')));
    }

    // A number or date wider than its cell shows "#" in as many as fill the cell; text is cut by its cell, never replaced; "general" shows the digits that fit.
    void aNumberTooWideForItsCellShowsHashes()
    {
        const CellLook money = lookWithFormat(QStringLiteral("#,##0.00"));
        // 12 characters of 7 against a cell of 40, less 3 either side
        Shown s = show(jp::calc::Value::number(1234567.891), money, 40);
        QVERIFY(s.hashes);
        QCOMPARE(s.text, QStringLiteral("####"));
        QCOMPARE(s.width, 28.0);
        // wide enough: shown as it is
        s = show(jp::calc::Value::number(1234567.891), money, 100);
        QVERIFY(!s.hashes);
        QCOMPARE(s.text, QStringLiteral("1,234,567.89"));
        QCOMPARE(s.width, 84.0);
        // not even one "#" fits: one is shown, and the cell clips it
        s = show(jp::calc::Value::number(1234567.891), money, 8);
        QCOMPARE(s.text, QStringLiteral("#"));
        // text is not replaced, and neither are true, false, and errors
        s = show(jp::calc::Value::text(QStringLiteral("a very long text indeed")), CellLook(), 40);
        QVERIFY(!s.hashes);
        QCOMPARE(s.text, QStringLiteral("a very long text indeed"));
        QVERIFY(!show(jp::calc::Value::error(jp::calc::ErrorKind::Value), CellLook(), 20).hashes);
        // "general" takes the characters the column holds in the cell's own font: its digits are 6 pixels wide, the default font's 7, and 73 pixels hold 11 of the
        // cell's and 9 of the default's
        s = showValue(jp::calc::Value::number(5.5653866129032261), CellLook(), jp::calc::DateSystem::Date1900, 73, 7, kSmallFontMeter);
        QCOMPARE(s.text, QStringLiteral("5.565386613"));
        QVERIFY(!s.hashes);
        // and a font of larger digits than the default's (11 pixels, as an 18-point font has) holds fewer: 64 pixels hold 5 of them, not the default's 8, so the number
        // is cut to the digits that fit and is not filled with number signs
        s = showValue(jp::calc::Value::number(3.14159265358979), CellLook(), jp::calc::DateSystem::Date1900, 64, 7, kLargeFontMeter);
        QCOMPARE(s.text, QStringLiteral("3.142"));
        QVERIFY(!s.hashes);
        s = showValue(jp::calc::Value::number(3.14159265358979), CellLook(), jp::calc::DateSystem::Date1900, 64, 7, kSmallFontMeter);
        QCOMPARE(s.text, QStringLiteral("3.14159265"));   // (60 of the 64 pixels hold 10 characters of 6: more than the default's 8)
        QVERIFY(!s.hashes);
        // a page is drawn in the printer's pixels, wider than the screen's (70 and 64 here), and the digits that fit are those of the screen's column: 8, not 9
        s = showValue(jp::calc::Value::number(0.00045050066), CellLook(), jp::calc::DateSystem::Date1900, 70, 7, kMeter, nullptr, 64);
        QCOMPARE(s.text, QStringLiteral("0.000451"));
        s = showValue(jp::calc::Value::number(0.00045050066), CellLook(), jp::calc::DateSystem::Date1900, 70, 7, kMeter);
        QCOMPARE(s.text, QStringLiteral("0.0004505"));
        // "general" takes the width of the column: 52 pixels fit 6 of the widest digit (less the 5 the cell keeps)
        s = show(jp::calc::Value::number(3.14159265358979), CellLook(), 52);
        QVERIFY(!s.hashes);
        QVERIFY(s.text.size() <= 6);
        QVERIFY(s.text.startsWith(QLatin1String("3.14")));
        s = show(jp::calc::Value::number(123456789012), CellLook(), 40);   // too many digits for 5 characters, and in scientific notation too wide
        QVERIFY(s.hashes || s.text.size() <= 5);
    }

    // "General" alignment depends on what the value is: numbers right, text left, true, false, and errors centered. What the format says is kept.
    void alignmentFollowsTheValueUnlessTheFormatSays()
    {
        QVERIFY(show(jp::calc::Value::number(1), CellLook(), 100).align == HAlign::Right);
        QVERIFY(show(jp::calc::Value::text(QStringLiteral("a")), CellLook(), 100).align == HAlign::Left);
        QVERIFY(show(jp::calc::Value::boolean(false), CellLook(), 100).align == HAlign::Center);
        QVERIFY(show(jp::calc::Value::error(jp::calc::ErrorKind::NA), CellLook(), 100).align == HAlign::Center);
        CellLook left = lookWithFormat(QStringLiteral("0"), HAlign::Left);
        QVERIFY(show(jp::calc::Value::number(1), left, 100).align == HAlign::Left);
        CellLook center;
        center.horizontal = HAlign::Center;
        QVERIFY(show(jp::calc::Value::text(QStringLiteral("a")), center, 100).align == HAlign::Center);
    }

    // The text of a line is at most 1,024 characters, as a cell shows at most that many; longer text costs no more to show.
    void aVeryLongTextIsCutToWhatACellShows()
    {
        const QString text(32000, QLatin1Char('x'));
        Shown s = show(jp::calc::Value::text(text), CellLook(), 100);
        QCOMPARE(s.text.size(), 1024);
        QCOMPARE(s.width, 1024 * 7.0);
        CellLook wrapped;
        wrapped.wrap = true;
        s = show(jp::calc::Value::text(text), wrapped, 100);
        QCOMPARE(s.text.size(), 1024);
    }

    // Text spills into the empty cells beside it as far as it needs, and stops at one with something in it; numbers, wrapped, shrunk, and turned text do not.
    void textSpillsIntoEmptyNeighborsOnTheSideItAlignsTo()
    {
        const jp::calc::Value long200 = jp::calc::Value::text(QString(200 / 7 + 1, QLatin1Char('x')));   // 29 characters: 203
        CellLook left;
        const Shown ls = show(long200, left, 64);
        QCOMPARE(ls.width, 203.0);
        auto open = [](int) { return 64.0; };
        // the text and its sides need 209, the cell has 64: 145 more, from three columns of 64
        Spill sp = spillOf(ls, left, 64, open);
        QCOMPARE(sp.right, 3);
        QCOMPARE(sp.left, 0);
        QCOMPARE(sp.extra, 192.0);
        // stopped at the second neighbor
        sp = spillOf(ls, left, 64, [](int step) { return step == 1 ? 64.0 : -1.0; });
        QCOMPARE(sp.right, 1);
        QCOMPARE(sp.extra, 64.0);
        // stopped at once
        sp = spillOf(ls, left, 64, [](int) { return -1.0; });
        QCOMPARE(sp.right + sp.left, 0);
        // right-aligned goes left
        CellLook right;
        right.horizontal = HAlign::Right;
        const Shown rs = show(long200, right, 64);
        sp = spillOf(rs, right, 64, open);
        QCOMPARE(sp.left, 3);
        QCOMPARE(sp.right, 0);
        // centered goes both ways, half the need on each side (72.5: two columns)
        CellLook center;
        center.horizontal = HAlign::Center;
        const Shown cs = show(long200, center, 64);
        sp = spillOf(cs, center, 64, open);
        QCOMPARE(sp.left, 2);
        QCOMPARE(sp.right, 2);
        // hidden columns are stepped over, and take no room
        sp = spillOf(ls, left, 64, [](int step) { return step == 1 || step == 2 ? 0.0 : 64.0; });
        QCOMPARE(sp.right, 5);
        QCOMPARE(sp.extra, 192.0);
        // text that fits spills nowhere
        const Shown fits = show(jp::calc::Value::text(QStringLiteral("abc")), left, 64);
        sp = spillOf(fits, left, 64, open);
        QCOMPARE(sp.left + sp.right, 0);
        // numbers, true, false, errors; wrapped, shrunk, and turned text
        const Shown wide = show(jp::calc::Value::number(1234567890123.0), lookWithFormat(QStringLiteral("0")), 64);
        QCOMPARE(spillOf(wide, left, 64, open).right, 0);
        CellLook wrap = left;
        wrap.wrap = true;
        QCOMPARE(spillOf(ls, wrap, 64, open).right, 0);
        CellLook shrink = left;
        shrink.shrink = true;
        QCOMPARE(spillOf(ls, shrink, 64, open).right, 0);
        CellLook turned = left;
        turned.rotation = 45;
        QCOMPARE(spillOf(ls, turned, 64, open).right, 0);
        // the most is kMaxSpill columns, whatever the text and the room
        const Shown huge = show(jp::calc::Value::text(QString(1000, QLatin1Char('y'))), left, 64);
        sp = spillOf(huge, left, 64, [](int) { return 4.0; });
        QCOMPARE(sp.right, kMaxSpill);
    }

    // The geometry the file gives: widths and heights in pixels (the default from the sheet's own), hidden ones, the first rows and columns held, merges, zoom, and where it was scrolled.
    void aSheetsFileGivesTheGridItsGeometry()
    {
        Sheet sheet;
        sheet.format.defaultRowHeight = 15;
        sheet.format.baseColWidth = 8;
        ColumnSpan c1;
        c1.first = 0;
        c1.last = 1;
        c1.width = 12.7109375;
        ColumnSpan c2;
        c2.first = 3;
        c2.last = 3;
        c2.hidden = true;
        c2.width = 9;
        ColumnSpan c3;
        c3.first = 5;
        c3.last = 6;
        c3.width = 20;
        ColumnSpan overlap;   // (a run that overlaps the one before is trimmed to what is left)
        overlap.first = 6;
        overlap.last = 7;
        overlap.width = 30;
        sheet.columns = {c1, c2, c3, overlap};
        RowSpec tall;
        tall.row = 1;
        tall.height = 30;
        RowSpec hidden;
        hidden.row = 2;
        hidden.hidden = true;
        RowSpec styled;
        styled.row = 4;
        styled.customFormat = true;
        styled.style = 3;
        sheet.rowSpecs = {hidden, tall, styled};   // (not in order)
        CellRange m;
        m.row1 = 0;
        m.col1 = 0;
        m.row2 = 1;
        m.col2 = 1;
        m.valid = true;
        sheet.merges = {m};
        sheet.view.frozen = true;
        sheet.view.frozenRows = 1;
        sheet.view.frozenCols = 2;
        sheet.view.paneRow = 11;
        sheet.view.paneCol = 4;
        sheet.view.zoom = 150;
        Styles styles;
        FontSpec f;
        f.name = QStringLiteral("Calibri");
        f.size = 11;
        styles.fonts = {f};
        styles.formats = {CellFormat()};
        styles.cellXfs = {0};
        SharedStrings strings;
        GridData d;
        d.styles = &styles;
        d.strings = &strings;
        d.sheet = &sheet;
        GridSheet g;
        g.setMeter(&kMeter);
        g.setData(d);
        const GridLayout &l = g.layout();
        QCOMPARE(l.cols.size(0), 89);
        QCOMPARE(l.cols.size(1), 89);
        QCOMPARE(l.cols.size(2), 64);   // the sheet's own default (8 digits of 7 and 5, to a multiple of 8)
        QCOMPARE(l.cols.size(3), 0);
        QCOMPARE(l.cols.size(5), GridSheet::columnPixels(20, 7));
        QCOMPARE(l.cols.size(6), GridSheet::columnPixels(20, 7));
        QCOMPARE(l.cols.size(7), GridSheet::columnPixels(30, 7));
        QCOMPARE(g.columnWidth(0), 89.0);
        QCOMPARE(g.columnWidth(3), 0.0);
        QCOMPARE(l.rows.size(0), 20);
        QCOMPARE(l.rows.size(1), 40);
        QVERIFY(l.rows.isHidden(2));
        QCOMPARE(l.rows.size(4), 20);
        QCOMPARE(l.merges.count(), 1);
        QCOMPARE(l.frozenRows(), qint64(1));
        QCOMPARE(l.frozenCols(), qint64(2));
        QCOMPARE(l.zoom(), 1.5);
        // the part that scrolls begins at the cell the file says
        QCOMPARE(l.scrollY(), l.rows.position(11) - l.rows.position(1));
        QCOMPARE(l.scrollX(), l.cols.position(4) - l.cols.position(2));
        QCOMPARE(l.cols.count(), qint64(16384));
        QCOMPARE(l.rows.count(), qint64(1048576));
    }

    // The geometry of a sheet can be made ahead (by a worker, from the sheet and the styles alone) and given to the model, which then shows what it would have made itself.
    void aGeometryMadeAheadIsTheOneTheModelMakes()
    {
        Sheet sheet;
        ColumnSpan c;
        c.first = 1;
        c.last = 2;
        c.width = 20;
        c.style = 4;
        ColumnSpan hidden;
        hidden.first = 5;
        hidden.last = 5;
        hidden.hidden = true;
        sheet.columns = {c, hidden};
        RowSpec tall;
        tall.row = 3;
        tall.height = 45;
        RowSpec hiddenRow;
        hiddenRow.row = 6;
        hiddenRow.hidden = true;
        RowSpec styled;
        styled.row = 8;
        styled.customFormat = true;
        styled.style = 2;
        sheet.rowSpecs = {tall, hiddenRow, styled};
        CellRange m;
        m.row1 = 0;
        m.col1 = 0;
        m.row2 = 1;
        m.col2 = 1;
        m.valid = true;
        sheet.merges = {m};
        sheet.view.frozen = true;
        sheet.view.frozenRows = 2;
        sheet.view.frozenCols = 1;
        sheet.view.paneRow = 20;
        sheet.view.paneCol = 3;
        sheet.view.zoom = 80;
        Styles styles;
        styles.fonts = {FontSpec()};
        styles.formats = {CellFormat()};
        const std::shared_ptr<GridGeometry> ahead = GridSheet::makeGeometry(sheet, styles);
        QVERIFY(ahead);
        GridData own;
        own.styles = &styles;
        own.sheet = &sheet;
        GridSheet a;
        a.setData(own);
        GridData given = own;
        given.geometry = ahead;
        GridSheet b;
        b.setData(given);
        for (qint64 i = 0; i < 30; ++i) {
            QCOMPARE(b.layout().rows.position(i), a.layout().rows.position(i));
            QCOMPARE(b.layout().cols.position(i), a.layout().cols.position(i));
        }
        QCOMPARE(b.layout().rows.total(), a.layout().rows.total());
        QVERIFY(b.layout().rows.total() > 0);
        QCOMPARE(b.layout().merges.count(), 1);
        QCOMPARE(b.layout().frozenRows(), qint64(2));
        QCOMPARE(b.layout().frozenCols(), qint64(1));
        QCOMPARE(b.layout().zoom(), 0.8);
        QCOMPARE(b.layout().scrollY(), a.layout().scrollY());
        QVERIFY(b.layout().scrollY() > 0);
        QCOMPARE(b.styleOf(8, 0, nullptr), 2u);
        QCOMPARE(b.styleOf(0, 1, nullptr), 4u);
        // the model owns what it was given: a change to its layout is not the geometry's
        b.layout().rows.setSize(0, 99);
        QCOMPARE(a.layout().rows.size(0), 20);
        QCOMPARE(ahead->layout.rows.size(0), 20);
    }

    // A sheet that hides the rows it does not list shows those it lists; a column run that is hostile (a hundred thousand runs on top of one another) costs a sort.
    void rowsTheFileDoesNotListAreHiddenWhenItSaysSoAndColumnRunsAreTrimmed()
    {
        Sheet sheet;
        sheet.format.zeroHeight = true;
        for (quint32 r : {0u, 1u, 4u}) {
            RowSpec s;
            s.row = r;
            sheet.rowSpecs.append(s);
        }
        sheet.view = SheetView();
        for (int i = 0; i < 100000; ++i) {
            ColumnSpan c;
            c.first = 0;
            c.last = quint32(i % 16384);
            c.width = 5 + i % 50;
            sheet.columns.append(c);
        }
        Styles styles;
        styles.fonts = {FontSpec()};
        styles.formats = {CellFormat()};
        GridData d;
        d.styles = &styles;
        d.sheet = &sheet;
        GridSheet g;
        g.setData(d);
        const GridLayout &l = g.layout();
        QVERIFY(!l.rows.isHidden(0) && !l.rows.isHidden(1) && !l.rows.isHidden(4));
        QVERIFY(l.rows.isHidden(2) && l.rows.isHidden(3));
        QCOMPARE(l.rows.lastVisible(), qint64(4));   // (the sheet ends at its last listed row)
        QCOMPARE(l.cols.total() > 0, true);
    }

    // A place with no cell takes the format of its row when the row has one, else its column's; a cell has its own.
    void aPlaceWithNoCellHasItsRowsOrItsColumnsFormat()
    {
        Sheet sheet;
        ColumnSpan c;
        c.first = 2;
        c.last = 3;
        c.style = 5;
        ColumnSpan d;
        d.first = 6;
        d.last = 6;
        d.style = 7;
        sheet.columns = {c, d};
        RowSpec r;
        r.row = 4;
        r.customFormat = true;
        r.style = 9;
        RowSpec nof;   // a row that has a style but does not ask for it
        nof.row = 8;
        nof.style = 11;
        sheet.rowSpecs = {r, nof};
        Styles styles;
        styles.fonts = {FontSpec()};
        styles.formats = {CellFormat()};
        GridData data;
        data.styles = &styles;
        data.sheet = &sheet;
        GridSheet g;
        g.setData(data);
        QCOMPARE(g.styleOf(0, 2, nullptr), 5u);
        QCOMPARE(g.styleOf(0, 3, nullptr), 5u);
        QCOMPARE(g.styleOf(0, 4, nullptr), 0u);
        QCOMPARE(g.styleOf(0, 6, nullptr), 7u);
        QCOMPARE(g.styleOf(4, 2, nullptr), 9u);   // the row's format wins over the column's
        QCOMPARE(g.styleOf(4, 0, nullptr), 9u);
        QCOMPARE(g.styleOf(8, 0, nullptr), 0u);
        const PlacedCell own = numberCell(4, 2, 1, 3);
        QCOMPARE(g.styleOf(4, 2, &own.cell), 3u);
    }

    // The reach of the cells, from the sheet.
    void theUsedExtentIsTheSheets()
    {
        Sheet sheet;
        sheet.extentRows = 20;
        sheet.extentCols = 5;
        Styles styles;
        styles.fonts = {FontSpec()};
        styles.formats = {CellFormat()};
        GridData data;
        data.styles = &styles;
        data.sheet = &sheet;
        GridSheet g;
        g.setData(data);
        quint32 rows = 0, cols = 0;
        g.usedExtent(&rows, &cols);
        QCOMPARE(rows, 20u);
        QCOMPARE(cols, 5u);
    }

    // The reach of the cells includes the blocks that formulas fill (they are in the sheet's table, not its extent: the worker does not write the extent for a spill). Fails when only the extent is read.
    void theUsedExtentReachesTheBlocksOfFormulas()
    {
        Sheet sheet;
        sheet.extentRows = 3;
        sheet.extentCols = 2;
        sheet.cells.enableSpills(nullptr);
        sheet.cells.spills()->mine().set(jp::office::sheet::SpillRect{0, 1, 29, 4, 0});
        sheet.cells.spills()->noteChanged();
        Styles styles;
        styles.fonts = {FontSpec()};
        styles.formats = {CellFormat()};
        GridData data;
        data.styles = &styles;
        data.sheet = &sheet;
        GridSheet g;
        g.setData(data);
        quint32 rows = 0, cols = 0;
        g.usedExtent(&rows, &cols);
        QCOMPARE(rows, 30u);
        QCOMPARE(cols, 5u);
    }

    // A cell's text is made once and kept; a change of values or formats makes the texts again, and the cache holds only as many as a screen shows.
    // A column fitted to a number holds all its digits in the digits of the cell's own font: a font of wider digits than the default's makes it wider, and one of
    // narrower digits makes it narrower.
    void aFittedColumnHoldsTheNumberInTheDigitsOfItsFont()
    {
        Sheet sheet;
        sheet.cells.add(numberCell(0, 0, 12345678901234.0));
        sheet.cells.finish();
        Styles styles;
        FontSpec named;
        named.name = QStringLiteral("Some Font Nobody Has");   // (a font with no name measures as the usual: this test is of a font that has its own digits)
        styles.fonts = {named};
        styles.formats = {CellFormat()};
        styles.cellXfs = {0};
        GridData data;
        data.styles = &styles;
        data.sheet = &sheet;
        const TextMeter *meters[] = {&kLargeFontMeter, &kMeter, &kSmallFontMeter};
        const double digits[] = {11, 7, 6};
        for (int i = 0; i < 3; ++i) {
            GridSheet g;
            g.setMeter(meters[i]);
            g.setData(data);
            const double pixels = g.fitWidthOfCell(0, 0) * LookTable(&styles).maxDigitWidth();   // (a width is in characters of the default font's digit)
            QVERIFY2(pixels >= 4 + 14 * digits[i] && pixels < 4 + 14 * digits[i] + 8, qPrintable(QString::number(pixels)));
        }
    }

    // A General number has the most digits whose text, measured in the cell's font, leaves 4 pixels of its column free (the 5 of padding the specification names, less the gridline's one), or
    // 6 in scientific notation.
    // The cases are from the practice workbooks, where the reference program's pages show what it did with the same numbers in the same columns: its pivot sheet's -39780 in a column of
    // 46 pixels and -110720 in one of 53 (a count of 6 and 7 characters in digits of 7 pixels would have cut both), a column of 54 in which 3.8E+06 does not fit and 4E+06 does, and
    // a number that fits no way at all is number signs.
    void aGeneralNumberIsFittedByItsMeasuredWidth()
    {
        const struct {
            double value;
            double column;
            const char *want;
        } cases[] = {
            {-39780, 46, "-39780"},                    // 41.55 + 4 <= 46
            {-110720, 53, "-110720"},                  // 48.97 + 4 <= 53 (a pad of 4.1 would cut it)
            {-110720, 52, "-1E+05"},                   // (one pixel less: the scientific form is the one that fits, with 6 free: 43.4 + 6 <= 52)
            {-110720, 49, "#####"},                    // (and 43.4 + 6 > 49: nothing fits, number signs fill the 43 pixels of room)
            {500622, 49, "500622"},
            {3824570, 54, "4E+06"},                    // (7 digits are 51.95 + 4 = 55.95: in 54 pixels only the scientific form fits)
            {3824570, 56, "3824570"},
            {12345678, 64, "12345678"},                // 59.37 + 4 = 63.37
            {12345678, 63, "1.2E+07"},                 // (1.23E+07 is 57.5 and scientific notation keeps 6 free: 63.5)
            {12345678, 57, "1.2E+07"},                 // 50.08 + 6 = 56.08
            {12345678, 56, "1E+07"},
            {-0.005801362018816872, 64, "-0.0058"},    // -0.005801 is 60.10 + 4 = 64.10 (one digit more than the column holds)
            {-0.005801362018816872, 65, "-0.005801"},
            {5.5653866129032261, 200, "5.565386613"},  // (a wide column: the 11 characters of the standard, not 15 digits)
            {12345678.0, 30, "###"},                   // 1E+07 is 38.9 + 4 > 30: number signs, not a cut-off number
            {0.0, 11, "#"},                            // (not even a digit fits: 7.42 + 4 > 11)
            {0.0, 12, "0"},
        };
        for (const auto &c : cases) {
            const Shown s = showValue(jp::calc::Value::number(c.value), CellLook(), jp::calc::DateSystem::Date1900, c.column, 7, kArialMeter);
            QVERIFY2(s.text == QString::fromLatin1(c.want), qPrintable(QStringLiteral("%1 in %2 pixels: got [%3], wanted [%4]").arg(c.value, 0, 'g', 17).arg(c.column).arg(s.text, QString::fromLatin1(c.want))));
            QCOMPARE(s.hashes, QString::fromLatin1(c.want).startsWith(QLatin1Char('#')));
        }
        // a number with a format of its own is not fitted by this rule: it is the format's text, or number signs when that is wider than the cell
        const Shown fixed = showValue(jp::calc::Value::number(-110720), lookWithFormat(QStringLiteral("0.00")), jp::calc::DateSystem::Date1900, 53, 7, kArialMeter);
        QVERIFY(fixed.hashes);
        // a page's columns are the printer's; the screen's decide what shows
        const Shown page = showValue(jp::calc::Value::number(-110720), CellLook(), jp::calc::DateSystem::Date1900, 57, 7, kArialMeter, nullptr, 52);
        QCOMPARE(page.text, QStringLiteral("-1E+05"));
        QVERIFY(!page.hashes);
    }

    // The width a fitted column is made leaves its numbers whole by the same rule.
    void aFittedColumnShowsItsNumbersWhole()
    {
        const double values[] = {-110720, 500622, 3824570, -0.005801362018816872, 12345678901234.0, 99999.5, 1.5e20, -2.5e-12};
        for (const double v : values) {
            Sheet sheet;
            sheet.cells.add(numberCell(0, 0, v));
            sheet.cells.finish();
            Styles styles;
            styles.fonts = {FontSpec()};
            styles.formats = {CellFormat()};
            styles.cellXfs = {0};
            GridData data;
            data.styles = &styles;
            data.sheet = &sheet;
            GridSheet g;
            g.setMeter(&kArialMeter);
            g.setData(data);
            const int mdw = LookTable(&styles).maxDigitWidth();
            const QString whole = showValue(jp::calc::Value::number(v), CellLook(), jp::calc::DateSystem::Date1900, 1e9, mdw, kArialMeter).text;
            const int pixels = GridSheet::columnPixels(g.fitWidthOfCell(0, 0), mdw);
            const Shown at = showValue(jp::calc::Value::number(v), CellLook(), jp::calc::DateSystem::Date1900, pixels, mdw, kArialMeter);
            QVERIFY2(at.text == whole && !at.hashes, qPrintable(QStringLiteral("%1: [%2] in %3 pixels, whole is [%4]").arg(v, 0, 'g', 17).arg(at.text).arg(pixels).arg(whole)));
            const Shown narrower = showValue(jp::calc::Value::number(v), CellLook(), jp::calc::DateSystem::Date1900, pixels - 8, mdw, kArialMeter);
            QVERIFY2(narrower.text != whole, qPrintable(QStringLiteral("%1 in %2 pixels still [%3]").arg(v, 0, 'g', 17).arg(pixels - 8).arg(narrower.text)));
        }
    }

    void whatCellsSayIsMadeOnceAndKept()
    {
        Sheet sheet;
        for (quint32 r = 0; r < 50; ++r)
            for (quint32 c = 0; c < 20; ++c) sheet.cells.add(numberCell(r, c, r * 100.0 + c));
        sheet.cells.finish();
        Styles styles;
        styles.fonts = {FontSpec()};
        styles.formats = {CellFormat()};
        styles.cellXfs = {0};
        GridData data;
        data.styles = &styles;
        data.sheet = &sheet;
        GridSheet g;
        g.setMeter(&kMeter);
        g.setData(data);
        const std::optional<Cell> c = g.cellAt(3, 4);
        QVERIFY(c);
        QCOMPARE(g.shown(3, 4, *c).text, QStringLiteral("304"));
        QCOMPARE(g.textsMade(), qint64(1));
        QCOMPARE(g.shown(3, 4, *c).text, QStringLiteral("304"));
        QCOMPARE(g.textsMade(), qint64(1));
        for (quint32 r = 0; r < 50; ++r)
            for (quint32 col = 0; col < 20; ++col) g.shown(r, col, *g.cellAt(r, col));
        QCOMPARE(g.textsMade(), qint64(1000));
        QCOMPARE(g.textsHeld(), size_t(1000));
        // all of it asked for again costs nothing
        for (quint32 r = 0; r < 50; ++r)
            for (quint32 col = 0; col < 20; ++col) g.shown(r, col, *g.cellAt(r, col));
        QCOMPARE(g.textsMade(), qint64(1000));
        g.invalidateTexts();
        QCOMPARE(g.textsHeld(), size_t(0));
        g.shown(3, 4, *c);
        QCOMPARE(g.textsMade(), qint64(1001));
        QVERIFY(!g.cellAt(60, 4));
    }

    // With "show formulas" on, a cell that has a formula shows it as text ("=" and the formula as written for the cell), and a cell that has none shows what it did.
    void showFormulasShowsTheFormulaOfFormulaCells()
    {
        Sheet sheet;
        PlacedCell constant = numberCell(0, 0, 5);
        sheet.cells.add(constant);
        PlacedCell f = numberCell(0, 1, 10);
        f.cell.flags = jp::office::sheet::HasFormula;
        f.cell.formula = 0;
        sheet.cells.add(f);
        sheet.cells.finish();
        sheet.formulaTexts.append(QStringLiteral("A1*2"));
        jp::office::sheet::Formula fx;
        fx.text = 0;
        sheet.formulas.append(fx);
        Styles styles;
        styles.fonts = {FontSpec()};
        styles.formats = {CellFormat()};
        GridData data;
        data.styles = &styles;
        data.sheet = &sheet;
        GridSheet g;
        g.setMeter(&kMeter);
        g.setData(data);
        QCOMPARE(g.shown(0, 1, *g.cellAt(0, 1)).text, QStringLiteral("10"));
        g.setShowFormulas(true);
        QVERIFY(g.showFormulas());
        const Shown s = g.shown(0, 1, *g.cellAt(0, 1));
        QCOMPARE(s.text, QStringLiteral("=A1*2"));
        QVERIFY(s.align == HAlign::Left);
        QCOMPARE(g.shown(0, 0, *g.cellAt(0, 0)).text, QStringLiteral("5"));
        g.setShowFormulas(false);
        QCOMPARE(g.shown(0, 1, *g.cellAt(0, 1)).text, QStringLiteral("10"));
    }

    // The text of a cell for a copy is not cut to its cell: a number never shows as "#", a text keeps its line breaks and all its letters.
    void aCopyOfACellIsNotCutToItsCell()
    {
        Sheet sheet;
        sheet.texts = {QString(3000, QLatin1Char('x')) + QStringLiteral("\nend")};
        PlacedCell wide = numberCell(0, 0, 1234567.891, 1);
        sheet.cells.add(wide);
        PlacedCell longText;
        longText.row = 1;
        longText.col = 0;
        longText.cell.type = CellType::InlineString;
        longText.cell.number = 0;
        sheet.cells.add(longText);
        sheet.cells.finish();
        Styles styles;
        styles.fonts = {FontSpec()};
        CellFormat plain, money;
        money.numFmtId = 164;
        styles.formats = {plain, money};
        styles.cellXfs = {0, 164};
        styles.numFmts.insert(164, QStringLiteral("#,##0.00"));
        GridData data;
        data.styles = &styles;
        data.sheet = &sheet;
        GridSheet g;
        g.setMeter(&kMeter);
        g.setData(data);
        g.layout().cols.setSize(0, 30);
        QVERIFY(g.shown(0, 0, *g.cellAt(0, 0)).hashes);
        QCOMPARE(g.textOf(0, 0, *g.cellAt(0, 0)), QStringLiteral("1,234,567.89"));
        const QString text = g.textOf(1, 0, *g.cellAt(1, 0));
        QCOMPARE(text.size(), 3004);
        QVERIFY(text.endsWith(QStringLiteral("\nend")));
        QVERIFY(g.shown(1, 0, *g.cellAt(1, 0)).text.size() <= 1024);
    }

    // The cache is bounded: a hundred thousand cells shown one after another leave no more than it holds.
    void theTextCacheIsBounded()
    {
        Sheet sheet;
        for (quint32 r = 0; r < 100000; ++r) sheet.cells.add(numberCell(r, 0, r));
        sheet.cells.finish();
        Styles styles;
        styles.fonts = {FontSpec()};
        styles.formats = {CellFormat()};
        GridData data;
        data.styles = &styles;
        data.sheet = &sheet;
        GridSheet g;
        g.setMeter(&kMeter);
        g.setData(data);
        for (quint32 r = 0; r < 100000; ++r) g.shown(r, 0, *g.cellAt(r, 0));
        QVERIFY(g.textsHeld() <= GridSheet::kMaxTexts);
        QCOMPARE(g.textsMade(), qint64(100000));
    }

    // A cell shows what the calculation says; until a formula is worked out it shows the result the file stored.
    void valuesComeFromTheCalculationOnceThereIsOne()
    {
        const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>5</v></c><c r=\"B1\"><f>A1*2</f><v>99</v></c></row>");
        Package package;
        Workbook book;
        QString why;
        QVERIFY(package.readLazy(buildXlsx({worksheet(rows)}), &why) && book.open(package, &why));
        jp::office::sheet::Calculation calc(book);
        QVERIFY(calc.load());
        GridData d;
        d.styles = &book.styles();
        d.strings = &book.sharedStrings();
        d.sheet = &calc.sheet(0);
        d.calc = &calc;
        GridSheet g;
        g.setMeter(&kMeter);
        g.setData(d);
        const std::optional<Cell> b1 = g.cellAt(0, 1);
        QVERIFY(b1);
        QCOMPARE(g.valueOf(0, 1, *b1).debug(), QStringLiteral("n:99"));   // (not worked out yet: what the file stored)
        QVERIFY(calc.recalculate().finished);
        g.invalidateTexts();
        QCOMPARE(g.valueOf(0, 1, *b1).debug(), QStringLiteral("n:10"));
        QCOMPARE(g.shown(0, 1, *b1).text, QStringLiteral("10"));
        // without a calculation, what the file stored
        GridData stored = d;
        stored.calc = nullptr;
        stored.sheet = &calc.sheet(0);
        GridSheet h;
        h.setData(stored);
        QCOMPARE(h.valueOf(0, 1, *b1).debug(), QStringLiteral("n:99"));
    }

    // The text a cell shows is made from what it shows: a text of millions of characters is cut before its line breaks are turned to spaces and its returns taken out, and what is
    // left is what cleaning the whole of it and then cutting it would leave.
    void aLongTextIsCutBeforeItIsCleaned()
    {
        auto reference = [](QString t, bool wrap) {
            if (!wrap) t.replace(QLatin1Char('\n'), QLatin1Char(' ')).remove(QLatin1Char('\r'));
            if (t.size() > kMaxShownChars) t.truncate(kMaxShownChars);
            return t;
        };
        QRandomGenerator rng(7);
        const QString alphabet = QStringLiteral("ab \n\r\tcd\r\r");
        for (int i = 0; i < 300; ++i) {
            QString t;
            const int n = int(rng.bounded(0u, 6000u));
            for (int k = 0; k < n; ++k) t += alphabet[int(rng.bounded(0u, quint32(alphabet.size())))];
            for (bool wrap : {false, true}) QCOMPARE(shownLine(t, wrap), reference(t, wrap));
        }
        // returns past what is shown still count toward it: a text that is half returns shows its first thousand letters
        QString halves;
        for (int k = 0; k < 5000; ++k) halves += QStringLiteral("x\r");
        QCOMPARE(shownLine(halves, false), QString(kMaxShownChars, QLatin1Char('x')));
        // a text of twenty million characters: only what is shown is looked at
        QString huge(20000000, QLatin1Char('x'));
        for (int k = 0; k < 20000000; k += 3) huge[k] = k % 2 ? QLatin1Char('\n') : QLatin1Char('\r');
        qint64 scanned = 0;
        const QString shown = shownLine(huge, false, &scanned);
        QCOMPARE(shown, reference(huge, false));
        QVERIFY2(scanned <= 4 * kMaxShownChars, qPrintable(QString::number(scanned)));
        scanned = 0;
        shownLine(huge, true, &scanned);
        QVERIFY2(scanned <= 4 * kMaxShownChars, qPrintable(QString::number(scanned)));
        // a text of twenty million carriage returns (which show as nothing, so that none of them counts toward what is shown) is not read to its end either
        const QString returns(20000000, QLatin1Char('\r'));
        scanned = 0;
        QCOMPARE(shownLine(returns, false, &scanned), QString());
        QVERIFY2(scanned <= kMaxScannedChars, qPrintable(QStringLiteral("%1 characters of returns were looked at").arg(scanned)));
        // (what the bound leaves out is only what follows more than that many characters that show nothing)
        QString late(kMaxScannedChars - 10, QLatin1Char('\r'));
        late += QStringLiteral("abc");
        QCOMPARE(shownLine(late, false), QStringLiteral("abc"));
    }

    // A look is made from its cell format's font by its number: the name of the font is not copied for every look (a font may have a very long one, and a file a million formats).
    void aLookCostsNoCopyOfItsFontsName()
    {
        Styles s;
        FontSpec f;
        f.name = QString(100000, QLatin1Char('A'));
        f.size = 11;
        s.fonts = {f};
        s.fills = {FillSpec()};
        s.borders = {BorderSpec()};
        s.formats = {CellFormat()};
        s.cellXfs = {0};
        for (int i = 1; i < 3000; ++i) {
            CellFormat c;
            c.indent = quint8(i % 16);
            s.formats.append(c);
            s.cellXfs.append(0);
        }
        LookTable looks(&s);
        for (quint32 i = 0; i < 3000; ++i) looks.look(i);
        QCOMPARE(looks.made(), qint64(3000));
        QVERIFY2(looks.signaturesMade() <= 1, qPrintable(QString::number(looks.signaturesMade())));
        // looks of two fonts that are alike share a font number, and two that are not do not
        FontSpec g = f;
        g.bold = true;
        s.fonts.append(g);
        CellFormat bold;
        bold.font = 1;
        s.formats.append(bold);
        s.cellXfs.append(0);
        LookTable more(&s);
        QCOMPARE(more.look(0).fontId, more.look(5).fontId);
        QVERIFY(more.look(3000).fontId != more.look(0).fontId);
    }

    // The formula bar and Show Formulas leave out the prefixes a file writes before the functions that are newer than its format (and before names of its own).
    void formulasAreShownWithoutTheFilesPrefixes()
    {
        QCOMPARE(displayFormula(QStringLiteral("_xlfn.XLOOKUP(A1,B:B,C:C)")), QStringLiteral("XLOOKUP(A1,B:B,C:C)"));
        QCOMPARE(displayFormula(QStringLiteral("SUM(_xlfn.STDEV.S(A1:A9),1)+_xlfn.IFS(A1>1,2)")), QStringLiteral("SUM(STDEV.S(A1:A9),1)+IFS(A1>1,2)"));
        QCOMPARE(displayFormula(QStringLiteral("_xlws.SORT(A1:A9)+_xludf.mine(1)+_xlpm.x")), QStringLiteral("SORT(A1:A9)+mine(1)+x"));
        // a function the engine has not, kept with the prefix its file gave it, shows by its own name
        QCOMPARE(displayFormula(QStringLiteral("ORG.OPENOFFICE.EASTERSUNDAY(A1)+COM.MICROSOFT.FOO.BAR(2)")), QStringLiteral("EASTERSUNDAY(A1)+FOO.BAR(2)"));
        QCOMPARE(displayFormula(QStringLiteral("COM.ACME.FOO(A1)+\"ORG.OPENOFFICE.X(\"&myCOM.MICROSOFT.Y(1)")), QStringLiteral("COM.ACME.FOO(A1)+\"ORG.OPENOFFICE.X(\"&myCOM.MICROSOFT.Y(1)"));
        // not in a text, in the name of a sheet, or in a longer name
        QCOMPARE(displayFormula(QStringLiteral("\"_xlfn.text\"&A1&\"\"\"_xlfn.X\"")), QStringLiteral("\"_xlfn.text\"&A1&\"\"\"_xlfn.X\""));
        QCOMPARE(displayFormula(QStringLiteral("'_xlfn.sheet'!A1+my_xlfn.x")), QStringLiteral("'_xlfn.sheet'!A1+my_xlfn.x"));
        QCOMPARE(displayFormula(QStringLiteral("SUM(A1:A3)")), QStringLiteral("SUM(A1:A3)"));
        QCOMPARE(displayFormula(QString()), QString());
        // and the sheet shows formulas without them
        Sheet sheet;
        QVERIFY(readSheetXml(worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><f>_xlfn.XLOOKUP(1,B1,C1)</f><v>3</v></c></row>")), &sheet));
        sheet.cells.finish();
        Styles styles;
        styles.fonts = {FontSpec()};
        styles.formats = {CellFormat()};
        styles.cellXfs = {0};
        GridData d;
        d.styles = &styles;
        d.sheet = &sheet;
        GridSheet g;
        g.setData(d);
        g.setShowFormulas(true);
        const std::optional<Cell> c = g.cellAt(0, 0);
        QVERIFY(c);
        QCOMPARE(g.shown(0, 0, *c).text, QStringLiteral("=XLOOKUP(1,B1,C1)"));
    }

    // A sheet takes the geometry a worker made for it without copying it: the sizes and the merged ranges of the layout are the geometry's own, shared, until one of them is changed.
    void aSheetTakesItsGeometryWithoutCopyingIt()
    {
        Sheet sheet;
        for (quint32 r = 0; r < 5000; ++r) {
            RowSpec spec;
            spec.row = r * 3;
            spec.height = 30;
            spec.customHeight = true;
            sheet.rowSpecs.append(spec);
        }
        CellRange m;
        m.row1 = 1;
        m.col1 = 1;
        m.row2 = 3;
        m.col2 = 4;
        m.valid = true;
        sheet.merges.append(m);
        sheet.cells.finish();
        Styles styles;
        styles.fonts = {FontSpec()};
        styles.formats = {CellFormat()};
        styles.cellXfs = {0};
        const std::shared_ptr<const GridGeometry> geometry = GridSheet::makeGeometry(sheet, styles);
        GridData d;
        d.styles = &styles;
        d.sheet = &sheet;
        d.geometry = geometry;
        GridSheet g;
        g.setData(d);
        QVERIFY(g.layout().rows.sharesStorageWith(geometry->layout.rows));
        QVERIFY(g.layout().cols.sharesStorageWith(geometry->layout.cols));
        QVERIFY(g.layout().merges.sharesStorageWith(geometry->layout.merges));
        QCOMPARE(g.layout().rows.size(3), 40);
        // a change to the sheet's own layout leaves the geometry as it was
        g.layout().rows.setSize(3, 7);
        QCOMPARE(g.layout().rows.size(3), 7);
        QCOMPARE(geometry->layout.rows.size(3), 40);
        QVERIFY(!g.layout().rows.sharesStorageWith(geometry->layout.rows));
    }

    // A cell format that names a font, fill, border, or number format the file does not define has the default of it, and no table is made as long as the number it names: a reference
    // to font 99,999,999 costs what a reference to font 0 does.
    void aReferenceToAFontPastTheEndCostsNothing()
    {
        const QByteArray xml = stylesXml(QStringLiteral("<numFmt numFmtId=\"99999999\" formatCode=\"0.0\"/>"),
                                         QStringLiteral("<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/><xf numFmtId=\"99999999\" fontId=\"99999999\" fillId=\"99999999\" borderId=\"99999999\"/>"
                                                       "<xf numFmtId=\"4294967295\" fontId=\"4294967295\" fillId=\"4294967295\" borderId=\"4294967295\"/>"),
                                         QStringLiteral("<fonts count=\"1\"><font><sz val=\"11\"/><name val=\"Calibri\"/></font></fonts><fills count=\"1\"><fill><patternFill patternType=\"none\"/></fill></fills>"
                                                        "<borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders>"));
        QByteArray copy = xml;
        QBuffer buffer(&copy);
        buffer.open(QIODevice::ReadOnly);
        Styles s;
        QString why;
        QVERIFY2(jp::office::sheet::readStyles(&buffer, jp::office::sheet::Limits(), &s, &why), qPrintable(why));
        QCOMPARE(s.formats.size(), 3);
        MemoryWatch memory;
        LookTable looks(&s);
        const CellLook plain = looks.look(0);
        const CellLook past = looks.look(1);
        const CellLook last = looks.look(2);
        QVERIFY2(looks.fontSlots() <= size_t(s.fonts.size()) + 1, qPrintable(QStringLiteral("a table of %1 places for %2 fonts").arg(looks.fontSlots()).arg(s.fonts.size())));
        QVERIFY2(memory.growthMegabytes() < 100, qPrintable(QStringLiteral("memory grew %1 MB").arg(memory.growthMegabytes())));
        // a font that is not there is the default font, and a fill and a border that are not there are none
        QCOMPARE(past.fontId, last.fontId);
        QVERIFY(!past.hasFill() && !past.hasBorder() && !last.hasFill() && !last.hasBorder());
        QCOMPARE(plain.pattern, PatternKind::None);
    }
};

JP_TEST_CLASS(GridCellTests)
#include "tst_grid_cells.moc"
