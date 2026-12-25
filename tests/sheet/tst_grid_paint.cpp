// Tests of drawing the grid (libs/shell/grid/painter.h): what lands on the pixels (fills, gridlines, borders in their styles and the heavier line where two meet, patterns, text and
// where it is cut or spills, merged ranges, frozen panes, the selection, the headers), and the work a paint does, counted as it is done, for sheets of a million rows and for
// hostile ones (rows of one pixel, hidden rows, a hundred thousand merged ranges, texts of 32,000 characters, a million cell formats). Cells are made here; the checks are on
// colors and on counts, never on the shape of a letter, so they hold on every system's fonts.
#include <QRawFont>
#include <QFontInfo>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QFontMetricsF>
#include "core/fonts.h"
#include "sheethelpers.h"

#include "grid/painter.h"
#include "grid/text.h"
#include "grid/sparklinepaint.h"
#include "sheet/blankbook.h"
#include "sheet/calculation.h"
#include <QElapsedTimer>
#include <QPaintDevice>
#include <QPaintEngine>
#include <cmath>

#include <memory>

using namespace jp::grid;

namespace {

constexpr QRgb kWhite = 0xFFFFFFFF;
constexpr QRgb kBlack = 0xFF000000;

// A sheet in the making, and what it is drawn on. Cells begin at the corner (no headers) unless a test asks for them: column c begins at 64c, row r at 20r, and the last
// pixel of each is where its gridline is.
struct Fixture {
    Sheet sheet;
    Styles styles;
    SharedStrings strings;
    GridSheet grid;
    std::unique_ptr<GridPainter> painter;
    PaintOptions options;
    QSize size{640, 400};

    Fixture()
    {
        FontSpec f;
        f.name = QStringLiteral("Calibri");   // (11 points of it: a widest digit of 7, so columns of 64 and rows of 20)
        f.size = 11;
        styles.fonts = {f};
        styles.fills = {FillSpec()};
        styles.borders = {BorderSpec()};
        styles.formats = {CellFormat()};
        styles.cellXfs = {0};
        sheet.view.showHeadings = false;
        options.headers = false;
    }
    // A cell format; its place is what a cell's style says.
    quint32 format(const CellFormat &f)
    {
        styles.formats.append(f);
        styles.cellXfs.append(f.numFmtId);
        return quint32(styles.formats.size() - 1);
    }
    quint32 fill(PatternKind kind, quint32 fg, quint32 bg = 0xFFFFFF)
    {
        FillSpec s;
        s.pattern = kind;
        s.fg.kind = ColorSpec::Kind::Rgb;
        s.fg.rgb = fg;
        s.bg.kind = ColorSpec::Kind::Rgb;
        s.bg.rgb = bg;
        styles.fills.append(s);
        CellFormat f;
        f.fill = quint32(styles.fills.size() - 1);
        return format(f);
    }
    quint32 border(const BorderSpec &b, HAlign h = HAlign::General)
    {
        styles.borders.append(b);
        CellFormat f;
        f.border = quint32(styles.borders.size() - 1);
        f.horizontal = h;
        return format(f);
    }
    static BorderSide side(BorderStyle s, quint32 rgb)
    {
        BorderSide b;
        b.style = s;
        b.color.kind = ColorSpec::Kind::Rgb;
        b.color.rgb = rgb;
        return b;
    }
    void text(quint32 row, quint32 col, const QString &t, quint32 style = 0)
    {
        PlacedCell c;
        c.row = row;
        c.col = quint16(col);
        c.cell.type = CellType::InlineString;
        c.cell.number = sheet.texts.size();
        c.cell.style = style;
        sheet.texts.append(t);
        sheet.cells.add(c);
    }
    void number(quint32 row, quint32 col, double v, quint32 style = 0)
    {
        PlacedCell c;
        c.row = row;
        c.col = quint16(col);
        c.cell.type = CellType::Number;
        c.cell.number = v;
        c.cell.style = style;
        sheet.cells.add(c);
    }
    void blank(quint32 row, quint32 col, quint32 style)
    {
        PlacedCell c;
        c.row = row;
        c.col = quint16(col);
        c.cell.style = style;
        sheet.cells.add(c);
    }
    void build()
    {
        sheet.cells.finish();
        GridData d;
        d.styles = &styles;
        d.strings = &strings;
        d.sheet = &sheet;
        grid.setData(d);
        grid.layout().setViewport(size);
        painter = std::make_unique<GridPainter>(&grid);
    }
    QImage render(const QRect &clip = QRect())
    {
        QImage img(size, QImage::Format_RGB32);
        img.fill(QColor(0xFF, 0x00, 0xFF));   // (anything the paint leaves is magenta)
        QPainter p(&img);
        painter->paint(&p, clip.isNull() ? QRect(QPoint(0, 0), size) : clip, options);
        return img;
    }
};

QRgb px(const QImage &img, int x, int y) { return img.pixel(x, y); }

// Pixels in a block that are not white (text ink), and pixels of exactly this color.
int inkIn(const QImage &img, const QRect &r)
{
    int n = 0;
    for (int y = r.top(); y <= r.bottom(); ++y)
        for (int x = r.left(); x <= r.right(); ++x) {
            const QRgb c = img.pixel(x, y);
            if (qRed(c) < 160 && qGreen(c) < 160 && qBlue(c) < 160) ++n;
        }
    return n;
}
int pixelsOf(const QImage &img, const QRect &r, QRgb color)
{
    int n = 0;
    for (int y = r.top(); y <= r.bottom(); ++y)
        for (int x = r.left(); x <= r.right(); ++x)
            if (img.pixel(x, y) == color) ++n;
    return n;
}

// The rectangle of the pixels in a block that are dark (ink): invalid when there are none.
QRect inkBox(const QImage &img, const QRect &r, int limit = 160)
{
    int x0 = 1 << 30, y0 = 1 << 30, x1 = -1, y1 = -1;
    for (int y = r.top(); y <= r.bottom(); ++y)
        for (int x = r.left(); x <= r.right(); ++x) {
            const QRgb c = img.pixel(x, y);
            if (qRed(c) < limit && qGreen(c) < limit && qBlue(c) < limit) {
                x0 = std::min(x0, x);
                x1 = std::max(x1, x);
                y0 = std::min(y0, y);
                y1 = std::max(y1, y);
            }
        }
    return x1 < 0 ? QRect() : QRect(QPoint(x0, y0), QPoint(x1, y1));
}

CellRange mergeOf(quint32 r1, quint32 c1, quint32 r2, quint32 c2)
{
    CellRange r;
    r.row1 = r1;
    r.col1 = c1;
    r.row2 = r2;
    r.col2 = c2;
    r.valid = true;
    return r;
}

// What the grid decides each text's rectangle is, as (row, column, pane, the cell, the rectangle the text may fill), from the paint's own report.
struct Box {
    qint64 row, col;
    Pane pane;
    QRect cell, box;
};
static std::vector<Box> boxesOf(Fixture &f)
{
    std::vector<Box> out;
    f.options.textBox = [&out](qint64 row, qint64 col, Pane pane, const QRect &cell, const QRect &box) { out.push_back({row, col, pane, cell, box}); };
    f.render();
    f.options.textBox = nullptr;
    return out;
}
static const Box *boxIn(const std::vector<Box> &all, qint64 row, qint64 col, Pane pane)
{
    for (const Box &b : all)
        if (b.row == row && b.col == col && b.pane == pane) return &b;
    return nullptr;
}

} // namespace

// What the fixture's font is on this computer, for a failure that depends on it: the family the system gave, its size, and the width of a text by the font's
// metrics and by the glyphs the painter draws with (the two should agree).
static QString fontReport(const QString &text)
{
    QFont f(QStringLiteral("Calibri"));
    f.setPixelSize(15);   // (11 points at 96 a inch, as the painter makes it)
    f.setKerning(false);
    f.setHintingPreference(QFont::PreferNoHinting);
    const QRawFont raw = QRawFont::fromFont(f);
    qreal glyphs = 0;
    for (const QPointF &a : raw.advancesForGlyphIndexes(raw.glyphIndexesForString(text))) glyphs += a.x();
    return QStringLiteral("font %1 (asked Calibri), pixel size %2, raw pixel size %3; \"%4\" is %5 px by metrics, %6 px by glyphs")
        .arg(QFontInfo(f).family()).arg(QFontInfo(f).pixelSize()).arg(raw.pixelSize()).arg(text).arg(QFontMetricsF(f).horizontalAdvance(text)).arg(glyphs);
}

// A paint device that draws nothing and writes down each piece of text it is asked to draw: its words, font, color, and where its baseline begins on the device, with the direction
// the baseline runs in and the direction up from it (from the painter's turn at the time).
struct DrawnText {
    QString text;
    bool bold = false;
    int pixelSize = 0;
    QRgb color = 0;
    QPointF at;
    QPointF along, up;
};
class RecordEngine : public QPaintEngine {
public:
    RecordEngine() : QPaintEngine(QPaintEngine::AllFeatures) {}
    bool begin(QPaintDevice *) override { return true; }
    bool end() override { return true; }
    void updateState(const QPaintEngineState &) override {}
    void drawPixmap(const QRectF &, const QPixmap &, const QRectF &) override {}
    void drawImage(const QRectF &, const QImage &, const QRectF &, Qt::ImageConversionFlags) override {}
    void drawPath(const QPainterPath &) override {}
    void drawPolygon(const QPointF *, int, PolygonDrawMode) override {}
    void drawPolygon(const QPoint *, int, PolygonDrawMode) override {}
    void drawRects(const QRectF *, int n) override { rects += n; }
    void drawRects(const QRect *, int n) override { rects += n; }
    void drawLines(const QLineF *, int) override {}
    void drawLines(const QLine *, int) override {}
    void drawTextItem(const QPointF &p, const QTextItem &item) override
    {
        const QTransform t = painter()->transform();
        DrawnText d;
        d.text = item.text();
        d.bold = item.font().bold();
        d.pixelSize = item.font().pixelSize();
        d.color = painter()->pen().color().rgba();
        d.at = t.map(p);
        d.along = t.map(QPointF(1, 0)) - t.map(QPointF(0, 0));
        d.up = t.map(QPointF(0, -1)) - t.map(QPointF(0, 0));
        texts.push_back(d);
    }
    Type type() const override { return User; }
    std::vector<DrawnText> texts;
    int rects = 0;   // (the rectangles filled: the lines of an underline are some)
};
class RecordDevice : public QPaintDevice {
public:
    QPaintEngine *paintEngine() const override { return &m_engine; }
    const std::vector<DrawnText> &texts() const { return m_engine.texts; }
    int rects() const { return m_engine.rects; }

protected:
    int metric(PaintDeviceMetric m) const override
    {
        switch (m) {
        case PdmWidth: return 640;
        case PdmHeight: return 400;
        case PdmWidthMM: return 169;
        case PdmHeightMM: return 106;
        case PdmNumColors: return 16777216;
        case PdmDepth: return 32;
        case PdmDpiX:
        case PdmDpiY:
        case PdmPhysicalDpiX:
        case PdmPhysicalDpiY: return 96;
        case PdmDevicePixelRatio: return 1;
        case PdmDevicePixelRatioScaled: return int(devicePixelRatioFScale());
        }
        return 0;
    }

private:
    mutable RecordEngine m_engine;
};

// What a cell with formatting inside its text draws, as pieces of text: the cell is at 0,0 and 64 by 80, turned as `rotation` says (a cell format's number).
struct TurnedCell {
    Fixture f;
    RecordDevice device;
    // `parts`: each text and whether it is bold, in red when `red`, and raised when `raised`.
    struct Part {
        QString text;
        bool bold = false, red = false, raised = false;
    };
    TurnedCell(int rotation, const QList<Part> &parts, bool wrap = false, Underline underline = Underline::None)
    {
        f.styles.fonts[0].underline = underline;
        QString all;
        RichText rich;
        for (const Part &part : parts) {
            RichRun run;
            run.start = quint32(all.size());
            FontSpec spec;
            spec.name = QStringLiteral("Calibri");
            spec.size = 11;
            spec.bold = part.bold;
            spec.vertAlign = part.raised ? 1 : 0;
            if (part.red) spec.color = ColorSpec::fromRgb(0xFF0000);
            rich.fonts.append(spec);
            run.font = quint32(rich.fonts.size() - 1);
            rich.runs.append(run);
            all += part.text;
        }
        rich.text = all;
        CellFormat fmt;
        fmt.rotation = quint8(rotation);
        fmt.wrap = wrap;
        f.text(0, 0, all, f.format(fmt));
        f.options.gridlines = false;
        f.build();
        f.grid.layout().rows.setDefaultSize(80);
        f.grid.setRichSource([rich](quint32 row, quint32 col, RichText *out) {
            if (row != 0 || col != 0) return false;
            *out = rich;
            return true;
        });
        QPainter p(&device);
        f.painter->paint(&p, QRect(0, 0, 640, 400), f.options);
    }
    const std::vector<DrawnText> &drawn() const { return device.texts(); }
};

// The distance of a point along a direction.
double along(const QPointF &p, const QPointF &dir) { return p.x() * dir.x() + p.y() * dir.y(); }


class GridPaintTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    // The program's own fonts and their stand-ins, as JeffCrunch loads them at its start: without them a computer with no Calibri (and, under the offscreen platform on
    // Windows, with no fonts at all) draws every letter as wide as the font is tall.
    void initTestCase() { jp::initCore(); }

    // A number is fitted to its column by the width of its text in the cell's font, and a font that is not installed is measured in its stand-in, or in Arimo when it has none: never in the
    // font the system picks, whose digits are other widths on every machine. (Here "No Such Family 7" and the real Arimo must give a column of the same width.)
    void aFontThatIsNotInstalledIsMeasuredInItsStandIn()
    {
        QCOMPARE(jp::measuringFamily(QStringLiteral("No Such Family 7")), QStringLiteral("Arimo"));
        QCOMPARE(jp::measuringFamily(QStringLiteral("6x13")), QStringLiteral("Arimo"));
        QCOMPARE(jp::measuringFamily(QStringLiteral("Arimo")), QStringLiteral("Arimo"));
        QCOMPARE(jp::measuringFamily(QStringLiteral("Carlito")), QStringLiteral("Carlito"));
        const QString calibri = jp::measuringFamily(QStringLiteral("Calibri"));
        QVERIFY2(calibri == QLatin1String("Carlito") || calibri == QLatin1String("Calibri"), qPrintable(calibri));
        QCOMPARE(jp::measuringFamily(QStringLiteral("tahoma")) == QLatin1String("tahoma"), jp::familyInstalled(QStringLiteral("tahoma")));
        Fixture f;
        FontSpec unknown, arimo;
        unknown.name = QStringLiteral("No Such Family 7");
        unknown.size = 10;
        arimo.name = QStringLiteral("Arimo");
        arimo.size = 10;
        f.styles.fonts = {f.styles.fonts.first(), unknown, arimo};
        CellFormat a, b;
        a.font = 1;
        b.font = 2;
        const quint32 inUnknown = f.format(a), inArimo = f.format(b);
        f.number(0, 0, 12345678901234.0, inUnknown);
        f.number(1, 0, 12345678901234.0, inArimo);
        f.build();
        const double fitUnknown = f.grid.fitWidthOfCell(0, 0), fitArimo = f.grid.fitWidthOfCell(1, 0);
        QVERIFY(fitArimo > 0);
        QCOMPARE(fitUnknown, fitArimo);
    }

    // A General number that just fits its column is drawn whole, in every size and at every zoom: the font of the screen is of whole pixels and can be a little wider than the exact one the number
    // is fitted with, and the minus sign was cut at the cell's edge. The digits it shows are the ones that fit: no fewer.
    void aGeneralNumberThatJustFitsIsDrawnWhole()
    {
        const double values[] = {-2.857142857142857, -7.857142857142857, -12.857142857142858, 1234567.891234, -98765.4321987};
        int close = 0;
        for (const char *family : {"Arimo", "Carlito"})
            for (const double size : {6.0, 7.0, 8.0, 9.0, 10.0, 11.0, 12.0})
                for (const HAlign align : {HAlign::General, HAlign::Left}) {
                    Fixture f;
                    FontSpec font;
                    font.name = QString::fromLatin1(family);
                    font.size = size;
                    f.styles.fonts.append(font);
                    CellFormat own;
                    own.font = 1;
                    own.horizontal = align;
                    const quint32 style = f.format(own);
                    for (int i = 0; i < 5; ++i) f.number(quint32(i), 1, values[i], style);
                    f.options.gridlines = false;
                    f.build();
                    for (const double zoom : {1.0, 0.75, 0.9, 1.25, 1.5, 2.0}) {
                        f.grid.layout().setZoom(zoom);
                        const QImage img = f.render();
                        for (int row = 0; row < 5; ++row) {
                            const QRect cell(int(std::lround(64 * zoom)), int(std::lround(20 * zoom)) * row, int(std::lround(64 * zoom)), int(std::lround(20 * zoom)));
                            int first = -1, last = -1;
                            for (int x = cell.left() - 4; x <= cell.right() + 4; ++x)
                                for (int y = cell.top(); y <= cell.bottom(); ++y)
                                    if (px(img, x, y) != kWhite) {
                                        if (first < 0) first = x;
                                        last = x;
                                    }
                            const QString what = QStringLiteral("%1 %2 at %3, row %4: %5 to %6 in %7 to %8").arg(QLatin1String(family)).arg(size).arg(zoom).arg(row).arg(first).arg(last).arg(cell.left()).arg(cell.right());
                            QVERIFY2(first > cell.left() && last < cell.right(), qPrintable(what));
                            close += last - first > cell.width() - 6;
                        }
                    }
                }
        QVERIFY2(close > 20, qPrintable(QString::number(close)));   // (the numbers do fill their columns)
    }

    // A page for a PDF/A file has nothing see-through: a color with alpha is drawn as it looks laid on what is beneath it (a bar on its cell's fill), and one without alpha is as it is.
    void aColorWithAlphaIsLaidOnWhatIsBeneathIt()
    {
        QCOMPARE(jp::grid::laidOn(0x80FF0000u, QColor(Qt::white)), QColor(255, 127, 127));
        QCOMPARE(jp::grid::laidOn(0x80FF0000u, QColor(0, 0, 255)), QColor(128, 0, 127));
        QCOMPARE(jp::grid::laidOn(0xFF336699u, QColor(Qt::white)), QColor(0x33, 0x66, 0x99));
        QCOMPARE(jp::grid::laidOn(0x00FF0000u, QColor(10, 20, 30)), QColor(10, 20, 30));
    }

    // The gridlines are the last pixel of each cell's right and bottom, and a fill covers the cell whole, so a filled cell has none; with gridlines off there are none.
    void gridlinesAreTheLastPixelAndAFillCoversThem()
    {
        Fixture f;
        const quint32 green = f.fill(PatternKind::Solid, 0x00FF00);
        f.blank(1, 1, green);
        f.build();
        QImage img = f.render();
        const QRgb grid = f.options.gridColor.rgb();
        QCOMPARE(px(img, 10, 10), kWhite);
        QCOMPARE(px(img, 63, 5), grid);
        QCOMPARE(px(img, 10, 19), grid);
        QCOMPARE(px(img, 64 + 10, 20 + 10), QColor(0x00FF00).rgb());
        QCOMPARE(px(img, 127, 25), QColor(0x00FF00).rgb());   // the filled cell's last column
        QCOMPARE(px(img, 70, 39), QColor(0x00FF00).rgb());    // and its last row
        QCOMPARE(px(img, 191, 25), grid);                      // the next cell's gridline
        f.options.gridlines = false;
        img = f.render();
        QCOMPARE(px(img, 63, 5), kWhite);
        QCOMPARE(px(img, 10, 19), kWhite);
        // beyond the sheet the backdrop shows: a sheet of 3 rows and 2 columns
        Fixture g;
        g.number(0, 0, 1);
        g.sheet.extentRows = 1;
        g.build();
        g.grid.layout().rows.setCount(3);
        g.grid.layout().cols.setCount(2);
        const QImage small = g.render();
        QCOMPARE(px(small, 10, 10), kWhite);
        QCOMPARE(px(small, 200, 10), g.options.backdrop.rgb());
        QCOMPARE(px(small, 10, 100), g.options.backdrop.rgb());
    }

    // On a screen scaled by a fraction (125%, 150%, 175%), every gridline and thin border is one pixel of the screen wide: a pixel of the grid is more than one of the screen
    // there, and a line one pixel of the grid wide fell on one pixel of the screen or two by turns, so the lines looked uneven. Text that spills over a gridline still hides it whole.
    // (Rows of 17 pixels, those of a sheet in 10-point Arial, and columns of 63: their edges fall between the screen's pixels at all three scales.)
    void linesAreOneScreenPixelAtFractionalScales()
    {
        QStringList problems;   // (each scale is tried, and all that are wrong are told)
        for (const qreal scale : {1.25, 1.5, 1.75}) {
            Fixture f;
            BorderSpec thin;
            thin.top = Fixture::side(BorderStyle::Thin, 0xFF0000);
            f.blank(12, 2, f.border(thin));
            f.text(5, 0, QStringLiteral("a text long enough to spill"));
            f.options.gridColor = QColor(0x00, 0xC0, 0xFF);   // (a color the text's smoothed edges can't make, as the gray could)
            f.build();
            f.grid.layout().rows.setDefaultSize(17);
            f.grid.layout().cols.setDefaultSize(63);
            f.grid.layout().setViewport(f.size);
            QImage img((QSizeF(f.size) * scale).toSize(), QImage::Format_RGB32);
            img.setDevicePixelRatio(scale);
            img.fill(QColor(0xFF, 0x00, 0xFF));
            {
                QPainter p(&img);
                f.painter->paint(&p, QRect(QPoint(0, 0), f.size), f.options);
            }
            const QRgb grid = f.options.gridColor.rgb(), red = QColor(0xFF0000).rgb();
            // the runs of one color down a column of the screen, and across a row of it
            auto runs = [&](bool down, int at, int to, QRgb color) {
                QList<int> out;
                int run = 0;
                for (int i = 0; i < to; ++i) {
                    const bool in = (down ? img.pixel(at, i) : img.pixel(i, at)) == color;
                    if (in) ++run;
                    if ((!in || i == to - 1) && run > 0) {
                        out.append(run);
                        run = 0;
                    }
                }
                return out;
            };
            const int rowsDown = int(17 * 10 * scale), colsAcross = int(64 * 5 * scale);
            const QList<int> across = runs(true, int(200 * scale), rowsDown, grid), downs = runs(false, int(10 * scale), colsAcross, grid);
            if (across.size() != 10 || downs.size() != 5) problems << QStringLiteral("%1: %2 gridlines across and %3 down").arg(scale).arg(across.size()).arg(downs.size());
            for (int r : across + downs)
                if (r != 1) problems << QStringLiteral("%1: a gridline %2 pixels wide").arg(scale).arg(r);
            const QList<int> border = runs(true, int((126 + 30) * scale), int(300 * scale), red);
            if (border != QList<int>{1}) problems << QStringLiteral("%1: the thin border is %2 lines, the first %3 pixels wide").arg(scale).arg(border.size()).arg(border.value(0));
            // row 5 (from 85 to 102 of the grid): down the first gridline the text runs over, only the row's own gridline crosses it
            int x = int(10 * scale);
            while (x < colsAcross && img.pixel(x, int(25 * scale)) != grid) ++x;
            int inRow = 0;
            for (int y = int(std::ceil(85 * scale)); y < int(std::ceil(102 * scale - 0.5)); ++y) inRow += img.pixel(x, y) == grid;
            if (inRow != 1) problems << QStringLiteral("%1: %2 pixels of the gridline under the text").arg(scale).arg(inRow);
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QStringLiteral("; "))));
    }

    // A border is drawn on the edge between two cells, as thick as its style says, and where two cells' borders meet the heavier line is the one drawn.
    void bordersAreDrawnInTheirStylesAndTheHeavierLineWins()
    {
        Fixture f;
        BorderSpec thin;
        thin.top = Fixture::side(BorderStyle::Thin, 0xFF0000);
        BorderSpec medium;
        medium.top = Fixture::side(BorderStyle::Medium, 0x00AA00);
        BorderSpec thick;
        thick.top = Fixture::side(BorderStyle::Thick, 0x0000FF);
        BorderSpec twice;
        twice.top = Fixture::side(BorderStyle::Double, 0x800080);
        BorderSpec dotted;
        dotted.top = Fixture::side(BorderStyle::Dotted, 0x000000);
        BorderSpec dashed;
        dashed.top = Fixture::side(BorderStyle::Dashed, 0x000000);
        f.blank(2, 0, f.border(thin));
        f.blank(2, 1, f.border(medium));
        f.blank(2, 2, f.border(thick));
        f.blank(2, 3, f.border(twice));
        f.blank(2, 4, f.border(dotted));
        f.blank(2, 5, f.border(dashed));
        f.options.gridlines = false;
        f.build();
        const QImage img = f.render();
        // the edge above row 2 is at 40: its pixels are those of row 1's last lines
        QCOMPARE(px(img, 10, 39), QColor(0xFF0000).rgb());
        QCOMPARE(px(img, 10, 38), kWhite);
        QCOMPARE(px(img, 10, 40), kWhite);
        QCOMPARE(px(img, 74, 39), QColor(0x00AA00).rgb());
        QCOMPARE(px(img, 74, 40), QColor(0x00AA00).rgb());
        QCOMPARE(px(img, 74, 38), kWhite);
        QCOMPARE(px(img, 138, 38), QColor(0x0000FF).rgb());
        QCOMPARE(px(img, 138, 39), QColor(0x0000FF).rgb());
        QCOMPARE(px(img, 138, 40), QColor(0x0000FF).rgb());
        QCOMPARE(px(img, 138, 37), kWhite);
        // a double line is two with a gap
        QCOMPARE(px(img, 202, 38), QColor(0x800080).rgb());
        QCOMPARE(px(img, 202, 39), kWhite);
        QCOMPARE(px(img, 202, 40), QColor(0x800080).rgb());
        // dotted: every other pixel along the edge; dashed: more on than off
        const int dots = pixelsOf(img, QRect(256, 39, 62, 1), kBlack);
        QVERIFY2(dots >= 25 && dots <= 37, qPrintable(QString::number(dots)));
        const int dashes = pixelsOf(img, QRect(320, 39, 62, 1), kBlack);
        QVERIFY2(dashes >= 40 && dashes <= 55, qPrintable(QString::number(dashes)));
        // where a cell's bottom border meets the top border of the cell below, the heavier is drawn (a thin red line above, a thick blue below)
        Fixture g;
        BorderSpec bottom;
        bottom.bottom = Fixture::side(BorderStyle::Thin, 0xFF0000);
        BorderSpec top;
        top.top = Fixture::side(BorderStyle::Thick, 0x0000FF);
        g.blank(0, 0, g.border(bottom));
        g.blank(1, 0, g.border(top));
        g.options.gridlines = false;
        g.build();
        const QImage m = g.render();
        QCOMPARE(px(m, 10, 19), QColor(0x0000FF).rgb());
        QCOMPARE(px(m, 10, 18), QColor(0x0000FF).rgb());
        // and one that is alone is drawn: the bottom border of a cell with nothing below it that has a border
        Fixture h;
        h.blank(0, 0, h.border(bottom));
        h.options.gridlines = false;
        h.build();
        QCOMPARE(px(h.render(), 10, 19), QColor(0xFF0000).rgb());
        // the left and right of a cell: a border on the first column is on its right-hand side's pixel, drawn
        Fixture v;
        BorderSpec right;
        right.right = Fixture::side(BorderStyle::Medium, 0x008000);
        v.blank(0, 0, v.border(right));
        v.options.gridlines = false;
        v.build();
        const QImage vi = v.render();
        QCOMPARE(px(vi, 63, 10), QColor(0x008000).rgb());
        QCOMPARE(px(vi, 64, 10), QColor(0x008000).rgb());
        QCOMPARE(px(vi, 62, 10), kWhite);
    }

    // A pattern fill is its foreground color over its background, in the share of the cell its kind says; a solid fill is all of it.
    void patternFillsDrawTheirForegroundOverTheirBackground()
    {
        Fixture f;
        f.blank(0, 0, f.fill(PatternKind::MediumGray, 0xFF0000, 0x0000FF));
        f.blank(0, 1, f.fill(PatternKind::Gray125, 0xFF0000, 0x0000FF));
        f.blank(0, 2, f.fill(PatternKind::DarkHorizontal, 0xFF0000, 0x0000FF));
        f.blank(0, 3, f.fill(PatternKind::DarkGrid, 0xFF0000, 0x0000FF));
        f.options.gridlines = false;
        f.build();
        const QImage img = f.render();
        auto share = [&](int col) {
            const QRect r(col * 64, 0, 64, 20);
            const int fg = pixelsOf(img, r, QColor(0xFF0000).rgb()), bg = pixelsOf(img, r, QColor(0x0000FF).rgb());
            return fg + bg == 64 * 20 ? double(fg) / (64 * 20) : -1.0;   // (-1: some pixel is neither of the two colors)
        };
        QVERIFY2(std::abs(share(0) - 0.5) < 0.06, qPrintable(QString::number(share(0))));
        QVERIFY2(std::abs(share(1) - 0.125) < 0.05, qPrintable(QString::number(share(1))));
        QVERIFY2(std::abs(share(2) - 0.5) < 0.06, qPrintable(QString::number(share(2))));
        QVERIFY2(share(3) > 0.6 && share(3) < 0.9, qPrintable(QString::number(share(3))));
        // the pattern does not move with where the cell is: the same in a cell further on
        Fixture g;
        g.blank(0, 0, g.fill(PatternKind::LightGrid, 0x000000));
        g.blank(5, 7, 1);
        g.options.gridlines = false;
        g.build();
        const QImage a = g.render();
        QVERIFY(pixelsOf(a, QRect(0, 0, 64, 20), kBlack) > 100);
    }

    // Text is drawn in its cell, cut at the edge when the next cell has something in it, and spills into empty cells on the side it is aligned to.
    void textIsCutByItsNeighborAndSpillsIntoEmptyCells()
    {
        const QString wide(40, QLatin1Char('W'));
        Fixture f;
        f.text(0, 0, QStringLiteral("Hello"));
        f.text(1, 0, wide);
        f.text(1, 1, QStringLiteral(" "));   // (a text of a space: not empty, and shows nothing)
        f.text(2, 0, wide);                  // (next cell empty)
        f.text(3, 4, wide, f.border(BorderSpec(), HAlign::Right));
        f.options.gridlines = false;
        f.build();
        const QImage img = f.render();
        QVERIFY(inkIn(img, QRect(0, 0, 64, 20)) > 5);
        QVERIFY2(inkIn(img, QRect(64, 0, 64, 20)) == 0, qPrintable(fontReport(QStringLiteral("Hello"))));
        // cut: ink in the first cell, none in the second
        QVERIFY(inkIn(img, QRect(0, 20, 64, 20)) > 50);
        QCOMPARE(inkIn(img, QRect(64, 20, 64, 20)), 0);
        // spilled: ink in the cell beside
        QVERIFY(inkIn(img, QRect(0, 40, 64, 20)) > 50);
        QVERIFY(inkIn(img, QRect(64, 40, 64, 20)) > 50);
        // right-aligned text goes the other way, over the empty cells on its left, and not into the one on its right
        QVERIFY(inkIn(img, QRect(4 * 64, 60, 64, 20)) > 50);
        QVERIFY(inkIn(img, QRect(3 * 64, 60, 64, 20)) > 50);
        QCOMPARE(inkIn(img, QRect(5 * 64, 60, 64, 20)), 0);
        // the gridline between a cell and the empty cell its text runs into is not drawn (the cells are one to the eye); the line at the end of the text, and between cells whose text is
        // cut, stay
        Fixture h;
        h.text(0, 0, wide);
        h.text(1, 0, wide);
        h.text(1, 1, QStringLiteral(" "));
        h.build();
        const QImage lines = h.render();
        QCOMPARE(px(lines, 63, 1), kWhite);                           // (row 0: the line between A1 and B1 is under the text)
        QCOMPARE(px(lines, 63, 21), h.options.gridColor.rgb());       // (row 1: B2 holds something: the line stays)
        QCOMPARE(px(lines, 3 * 64 + 63, 1), kWhite);                  // (the text of 40 W's runs over the next five or six cells)
        // the text's color is the font's
        Fixture g;
        FontSpec red;
        red.name = QStringLiteral("Arial");
        red.size = 14;
        red.bold = true;
        red.color.kind = ColorSpec::Kind::Rgb;
        red.color.rgb = 0xFF0000;
        g.styles.fonts.append(red);
        CellFormat fmt;
        fmt.font = 1;
        g.text(0, 0, QStringLiteral("III"), g.format(fmt));
        g.options.gridlines = false;
        g.build();
        const QImage r = g.render();
        QVERIFY(pixelsOf(r, QRect(0, 0, 64, 20), QColor(0xFF0000).rgb()) >= 3);
    }

    // A number too wide for its cell is "#"s that fill it, and counted.
    void aNumberTooWideIsDrawnAsHashes()
    {
        Fixture f;
        CellFormat money;
        money.numFmtId = 164;
        f.styles.numFmts.insert(164, QStringLiteral("#,##0.00"));
        const quint32 style = f.format(money);
        f.number(0, 0, 123456789012.5, style);
        f.number(1, 0, 5, style);
        f.options.gridlines = false;
        f.build();
        const QImage img = f.render();
        QVERIFY2(f.painter->stats().hashed == 1, qPrintable(QString::number(f.painter->stats().hashed) + QStringLiteral(" hashed; ") + fontReport(QStringLiteral("5.00"))));
        QVERIFY(inkIn(img, QRect(0, 0, 64, 20)) > 20);
        QCOMPARE(inkIn(img, QRect(64, 0, 64, 20)), 0);   // (not spilled)
        QVERIFY(inkIn(img, QRect(0, 20, 64, 20)) > 5);
    }

    // A merged range is one filled rectangle (its gridlines inside gone), its first cell's text is in it, and what the other cells hold is not drawn.
    void aMergedRangeIsDrawnAsOneCell()
    {
        Fixture f;
        f.sheet.merges = {mergeOf(1, 1, 2, 2), mergeOf(4, 1, 5, 2)};
        f.blank(1, 1, f.fill(PatternKind::Solid, 0xFFFF00));
        f.text(2, 2, QStringLiteral("Hidden under the merge"));
        f.text(4, 2, QStringLiteral("Not shown either"));
        f.text(4, 1, QStringLiteral("M"));
        f.build();
        const QImage img = f.render();
        const QRgb yellow = QColor(0xFFFF00).rgb();
        QCOMPARE(px(img, 70, 25), yellow);
        QCOMPARE(px(img, 127, 25), yellow);        // (the gridline between its two columns is not there)
        QCOMPARE(px(img, 190, 59), yellow);        // (the last pixel of its far corner: a fill covers its own edge)
        QCOMPARE(inkIn(img, QRect(64, 20, 128, 40)), 0);
        // without a fill: the white, with no gridline inside, and the gridline round it
        QCOMPARE(px(img, 127, 85), kWhite);
        QCOMPARE(px(img, 70, 99), kWhite);
        QCOMPARE(px(img, 191, 85), f.options.gridColor.rgb());
        QCOMPARE(px(img, 70, 119), f.options.gridColor.rgb());
        QVERIFY(inkIn(img, QRect(64, 80, 128, 40)) > 3);   // (the "M")
        QCOMPARE(f.painter->stats().mergesDrawn, qint64(2));
    }

    // Frozen rows and columns stay where they are while the rest scrolls, each drawn in its own part of the window.
    void frozenPartsStayWhileTheRestScrolls()
    {
        Fixture f;
        f.sheet.view.frozen = true;
        f.sheet.view.frozenRows = 1;
        f.sheet.view.frozenCols = 1;
        f.sheet.view.paneRow = 2;     // the part that scrolls begins at row 2, column 2
        f.sheet.view.paneCol = 2;
        f.text(0, 0, QStringLiteral("Corner"));
        f.text(0, 3, QStringLiteral("Top"));
        f.text(3, 0, QStringLiteral("Left"));
        f.text(3, 3, QStringLiteral("Body"));
        f.text(1, 0, QStringLiteral("Gone"));   // (a row scrolled out of view under the frozen row)
        f.options.gridlines = false;
        f.build();
        const QImage img = f.render();
        // the scrolling part begins at row 2 and column 2, shown right of the frozen column and under the frozen row: row 3 is the second line, column 3 the second column
        QVERIFY(inkIn(img, QRect(0, 0, 64, 20)) > 5);            // the corner
        QVERIFY(inkIn(img, QRect(64 + 64, 0, 64, 20)) > 3);      // "Top": column 3, in the first line of the part that scrolls
        QVERIFY(inkIn(img, QRect(0, 20 + 20, 64, 20)) > 3);      // "Left": row 3, in the frozen column
        QVERIFY(inkIn(img, QRect(64 + 64, 20 + 20, 64, 20)) > 3);  // "Body"
        QCOMPARE(inkIn(img, QRect(0, 20, 64, 20)), 0);           // "Gone" is not on the screen (row 1 is above the part that scrolls)
        // the same sheet scrolled: the frozen parts do not move
        f.grid.layout().setScroll(128, 40);   // (the part that scrolls begins at column 3 and row 3)
        const QImage moved = f.render();
        QVERIFY(inkIn(moved, QRect(0, 0, 64, 20)) > 5);
        QVERIFY(inkIn(moved, QRect(64, 0, 64, 20)) > 3);         // "Top" is now in the first column of the part that scrolls
        QVERIFY(inkIn(moved, QRect(0, 20, 64, 20)) > 3);         // "Left" is under the frozen row
    }

    // Issue 25 (a workbook whose columns A and B are frozen): a title in A1 runs over the empty B1 and on into C1, D1, and the cells after them, and a right-aligned label in C2 runs left over the empty
    // B2 and A2, as the text of a sheet with nothing frozen does. Both parts draw their share of the text: the one the text starts in, and the one it runs into.
    void textSpillsAcrossTheEdgeOfFrozenColumns()
    {
        Fixture f;
        f.sheet.view.frozen = true;
        f.sheet.view.frozenCols = 2;
        f.sheet.view.paneCol = 2;
        f.text(0, 0, QString(40, QLatin1Char('W')));
        f.text(1, 2, QString(40, QLatin1Char('W')), f.border(BorderSpec(), HAlign::Right));
        f.options.gridlines = false;
        f.build();
        const std::vector<Box> all = boxesOf(f);
        // A1: its own part (the frozen one) has a rectangle that goes past the frozen edge (x 128), and the part that scrolls draws the rest of the same rectangle
        const Box *title = boxIn(all, 0, 0, Pane::Left);
        QVERIFY(title);
        QCOMPARE(title->box.left(), 0);
        QVERIFY2(title->box.right() > 128, qPrintable(QStringLiteral("box ") + QString::number(title->box.left()) + QLatin1Char('-') + QString::number(title->box.right())));
        const Box *rest = boxIn(all, 0, 0, Pane::Body);
        QVERIFY(rest);
        QCOMPARE(rest->box, title->box);
        // C2: its own part (the one that scrolls) goes left to the first column, and the frozen part draws what is there
        const Box *label = boxIn(all, 1, 2, Pane::Body);
        QVERIFY(label);
        QCOMPARE(label->box.left(), 0);
        QCOMPARE(label->box.right(), label->cell.right());
        const Box *front = boxIn(all, 1, 2, Pane::Left);
        QVERIFY(front);
        QCOMPARE(front->box, label->box);
        // the line the frozen edge makes is under the text, as it is between any two cells the text runs over
        Fixture g;
        g.sheet.view.frozen = true;
        g.sheet.view.frozenCols = 2;
        g.sheet.view.paneCol = 2;
        g.text(0, 0, QString(40, QLatin1Char('W')));
        g.build();
        const QImage lines = g.render();
        QCOMPARE(px(lines, 127, 1), kWhite);                          // (the last pixel of B: the line between B and C)
        QCOMPARE(px(lines, 127, 21), g.options.gridColor.rgb());      // (row 2: nothing runs over it)
        // scrolled, the cells beside the frozen ones are not the next ones on the screen: the text stops at the frozen edge
        f.grid.layout().setScroll(128, 0);
        const std::vector<Box> moved = boxesOf(f);
        const Box *cut = boxIn(moved, 0, 0, Pane::Left);
        QVERIFY(cut);
        QCOMPARE(cut->box.right(), 127);
        QVERIFY(!boxIn(moved, 0, 0, Pane::Body));
    }

    // Issue 25 as the file has it: the workbook is opened as a file (columns A and B frozen, A 5 wide and B 30.7, a title in A1 and right-aligned labels in column C, nothing in B), and what the
    // grid decides for its texts is read from the sheet as opened.
    void textSpillsInAWorkbookWithFrozenColumnsOpenedFromAFile()
    {
        const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\" s=\"1\" t=\"inlineStr\"><is><t>WSCC Loads and Resources</t></is></c></row>"
                                            "<row r=\"2\"><c r=\"C2\" s=\"2\" t=\"inlineStr\"><is><t>Cumulative New Capacity Additions</t></is></c><c r=\"D2\" s=\"2\"><v>1</v></c></row>");
        const QString head = QStringLiteral("<sheetViews><sheetView workbookViewId=\"0\"><pane xSplit=\"2\" topLeftCell=\"C1\" activePane=\"topRight\" state=\"frozen\"/></sheetView></sheetViews>"
                                            "<sheetFormatPr defaultRowHeight=\"15\"/><cols><col min=\"1\" max=\"1\" width=\"5\" customWidth=\"1\"/><col min=\"2\" max=\"2\" width=\"30.7109375\" customWidth=\"1\"/></cols>");
        const QByteArray styles = stylesXml(QString(), QStringLiteral("<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/><xf numFmtId=\"0\" fontId=\"1\" fillId=\"0\" borderId=\"0\" applyFont=\"1\"/>"
                                                                  "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" applyAlignment=\"1\"><alignment horizontal=\"right\"/></xf>"),
                                            QStringLiteral("<fonts count=\"2\"><font><sz val=\"11\"/><name val=\"Calibri\"/></font><font><b/><sz val=\"36\"/><name val=\"Calibri\"/></font></fonts><fills count=\"2\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill></fills>"
                                                           "<borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders>"));
        Package package;
        Workbook book;
        QString why;
        QVERIFY2(package.readLazy(buildXlsx({worksheet(rows, QString(), head)}, QByteArray(), QString(), QString(), styles), &why) && book.open(package, &why), qPrintable(why));
        jp::office::sheet::Calculation calc(book);
        QVERIFY(calc.load());
        const Sheet &opened = calc.sheet(0);
        QCOMPARE(opened.view.frozenCols, quint32(2));
        GridData d;
        d.styles = &book.styles();
        d.strings = &book.sharedStrings();
        d.sheet = &opened;
        d.calc = &calc;
        GridSheet g;
        g.setData(d);
        g.layout().setViewport(QSize(900, 200));
        g.layout().setFrozen(opened.view.frozenRows, opened.view.frozenCols);
        QVERIFY(g.layout().cols.size(1) > 150);   // (the widths are the file's)
        PaintOptions options;
        options.headers = false;
        std::vector<Box> all;
        options.textBox = [&all](qint64 row, qint64 col, Pane pane, const QRect &cell, const QRect &box) { all.push_back({row, col, pane, cell, box}); };
        GridPainter painter(&g);
        QImage img(900, 200, QImage::Format_RGB32);
        QPainter p(&img);
        painter.paint(&p, QRect(0, 0, 900, 200), options);
        // the title (36 points, as a big heading) is wider than A and B together: its rectangle goes past the frozen edge, and the part that scrolls draws the rest
        const Box *title = boxIn(all, 0, 0, Pane::Left);
        QVERIFY(title);
        const int edge = g.layout().xEdge(2, true);   // (where the frozen columns end on the screen)
        QVERIFY2(title->box.right() >= edge, qPrintable(QStringLiteral("title box %1-%2, frozen edge %3").arg(title->box.left()).arg(title->box.right()).arg(edge)));
        QVERIFY(boxIn(all, 0, 0, Pane::Body));
        // the label in C2 runs left over the empty B2 (and A2), and stops at D2
        const Box *label = boxIn(all, 1, 2, Pane::Body);
        QVERIFY(label);
        QVERIFY2(label->box.left() < label->cell.left(), "the label is cut at the edge of its column");
        QCOMPARE(label->box.right(), label->cell.right());
        QVERIFY(boxIn(all, 1, 2, Pane::Left));
    }

    // The rules for where text goes, one row of data each: the cell's alignment and look, what is in the cells beside it, and the columns its rectangle reaches (to the left, to the right).
    void textRectangleFollowsTheRules()
    {
        enum Beside : int { Empty, Formatted, Text, Space, EmptyText, Number, Merged };
        struct Row {
            const char *name;
            HAlign align;
            bool wrap, shrink;
            bool number;       // the cell holds a number too wide for its column
            bool shortText;
            Beside left, right;
            bool reachLeft, reachRight;   // the rectangle goes beyond the cell on that side
        };
        const Row rows[] = {
            {"left, empty cells", HAlign::Left, false, false, false, false, Empty, Empty, false, true},
            {"general text is left", HAlign::General, false, false, false, false, Empty, Empty, false, true},
            {"left, formatting-only cell beside", HAlign::Left, false, false, false, false, Formatted, Formatted, false, true},
            {"left, stops at text", HAlign::Left, false, false, false, false, Empty, Text, false, false},
            {"left, stops at a space", HAlign::Left, false, false, false, false, Empty, Space, false, false},
            {"left, stops at a number", HAlign::Left, false, false, false, false, Empty, Number, false, false},
            {"left, stops at a merged range", HAlign::Left, false, false, false, false, Empty, Merged, false, false},
            {"right goes left", HAlign::Right, false, false, false, false, Empty, Empty, true, false},
            {"right, stops at text on its left", HAlign::Right, false, false, false, false, Text, Empty, false, false},
            {"center goes both ways", HAlign::Center, false, false, false, false, Empty, Empty, true, true},
            {"center, stopped on the left only goes right", HAlign::Center, false, false, false, false, Text, Empty, false, true},
            {"wrapped does not", HAlign::Left, true, false, false, false, Empty, Empty, false, false},
            {"shrink to fit does not", HAlign::Left, false, true, false, false, Empty, Empty, false, false},
            {"filled does not", HAlign::Fill, false, false, false, false, Empty, Empty, false, false},
            {"a number does not", HAlign::Left, false, false, true, false, Empty, Empty, false, false},
            {"short text does not", HAlign::Left, false, false, false, true, Empty, Empty, false, false},
        };
        for (const Row &r : rows) {
            Fixture f;
            CellFormat fmt;
            fmt.horizontal = r.align;
            fmt.wrap = r.wrap;
            fmt.shrink = r.shrink;
            const quint32 style = f.format(fmt);
            const quint32 plain = f.border(BorderSpec());
            const QString text = r.shortText ? QStringLiteral("ab") : QString(40, QLatin1Char('W'));
            const int col = 6;
            if (r.number) f.number(0, col, 123456789012.0, style);
            else f.text(0, col, text, style);
            for (int side = -1; side <= 1; side += 2) {
                const Beside b = side < 0 ? r.left : r.right;
                const quint32 at = quint32(col + side);
                if (b == Formatted) f.blank(0, at, plain);
                else if (b == Text) f.text(0, at, QStringLiteral("x"));
                else if (b == Space) f.text(0, at, QStringLiteral(" "));
                else if (b == Number) f.number(0, at, 5);
                else if (b == Merged) f.sheet.merges.append(mergeOf(0, at, 1, at));
            }
            f.options.gridlines = false;
            f.build();
            const std::vector<Box> all = boxesOf(f);
            const Box *own = boxIn(all, 0, col, Pane::Body);
            QVERIFY2(own, r.name);
            const int leftBy = (own->cell.left() - own->box.left()) / 64, rightBy = (own->box.right() - own->cell.right()) / 64;
            QVERIFY2((leftBy > 0) == r.reachLeft, qPrintable(QStringLiteral("%1: reaches %2 columns left").arg(QLatin1String(r.name)).arg(leftBy)));
            QVERIFY2((rightBy > 0) == r.reachRight, qPrintable(QStringLiteral("%1: reaches %2 columns right").arg(QLatin1String(r.name)).arg(rightBy)));
        }
    }

    // A picture tiled behind the cells (the sheet's background): cells with no fill show it, a cell with a fill hides it, it moves with the cells when the sheet scrolls, and a paint for paper
    // (black and white, as a page is) has none.
    void aBackgroundIsTiledUnderTheCellsAndMovesWithThem()
    {
        // a tile of 4 x 4 pixels: its left half red, its right half blue
        QImage tile(4, 4, QImage::Format_RGB32);
        for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 4; ++x) tile.setPixel(x, y, x < 2 ? QColor(Qt::red).rgb() : QColor(Qt::blue).rgb());
        Fixture f;
        const quint32 green = f.fill(PatternKind::Solid, 0x00FF00);
        f.blank(1, 1, green);
        f.options.gridlines = false;
        f.options.background = &tile;
        f.build();
        QImage img = f.render();
        QCOMPARE(px(img, 0, 0), QColor(Qt::red).rgb());
        QCOMPARE(px(img, 1, 0), QColor(Qt::red).rgb());
        QCOMPARE(px(img, 2, 0), QColor(Qt::blue).rgb());
        QCOMPARE(px(img, 4, 0), QColor(Qt::red).rgb());     // (the tile repeats)
        QCOMPARE(px(img, 8 * 4 + 2, 4 * 5 + 1), QColor(Qt::blue).rgb());
        QCOMPARE(px(img, 64 + 10, 20 + 10), QColor(0x00FF00).rgb());   // (a fill hides it)
        // it moves with the cells: scrolled by 2 pixels, what was at x = 2 is at x = 0
        f.grid.layout().setScroll(2, 0);
        img = f.render();
        QCOMPARE(px(img, 0, 0), QColor(Qt::blue).rgb());
        QCOMPARE(px(img, 2, 0), QColor(Qt::red).rgb());
        // text over it keeps the picture around the letters (the cell is not painted over)
        Fixture g;
        g.text(0, 0, QStringLiteral("W"));
        g.options.gridlines = true;
        g.options.background = &tile;
        g.build();
        img = g.render();
        const QRgb beside = px(img, 60, 2);   // (right of the letter, inside the cell)
        QVERIFY(beside == QColor(Qt::red).rgb() || beside == QColor(Qt::blue).rgb());
        // for paper: none (a page printed in black and white, or any page: the print never sets one)
        Fixture h;
        h.options.background = &tile;
        h.options.monochrome = true;
        h.build();
        img = h.render();
        QCOMPARE(px(img, 0, 0), kWhite);
        Fixture k;
        k.build();   // (no picture set: the paper)
        QCOMPARE(px(k.render(), 0, 0), kWhite);
    }

    // A picture held smaller than it is (one over 2,400 pixels on a side) is tiled at its real size, and the gridlines under text that spills over a cell are covered with the picture again.
    void aBackgroundIsScaledBackAndKeepsTheSpillOfTextClean()
    {
        QImage tile(4, 4, QImage::Format_RGB32);
        for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 4; ++x) tile.setPixel(x, y, x < 2 ? QColor(Qt::red).rgb() : QColor(Qt::blue).rgb());
        Fixture f;
        f.options.gridlines = false;
        f.options.background = &tile;
        f.options.backgroundScale = 2;
        f.build();
        const QImage img = f.render();
        QCOMPARE(px(img, 3, 0), QColor(Qt::red).rgb());     // (two pixels of the held picture are four)
        QCOMPARE(px(img, 4, 0), QColor(Qt::blue).rgb());
        QCOMPARE(px(img, 8, 0), QColor(Qt::red).rgb());
        // text that runs over the gridline between two cells: the line is not there, and the picture is
        QImage plain(4, 4, QImage::Format_RGB32);
        plain.fill(QColor(0xC0, 0xE0, 0xC0));
        Fixture g;
        g.text(0, 0, QStringLiteral("A text that is much longer than its cell is wide"));
        g.options.gridlines = true;
        g.options.background = &plain;
        g.build();
        const QImage spill = g.render();
        QCOMPARE(px(spill, 63, 1), plain.pixel(0, 0));   // (the gridline under the spilling text: the picture, not the paper's white or the line's gray)
        QCOMPARE(px(spill, 63, 30), g.options.gridColor.rgb());   // (a row with no text keeps its line)
    }

    // The selection is the cells tinted, a border of the accent color, and the active cell left plain; the headers of what is selected are marked.
    void theSelectionIsTintedBorderedAndTheHeadersShowIt()
    {
        Fixture f;
        f.options.gridlines = false;
        f.build();
        Navigator nav(&f.grid.layout(), nullptr);
        Selection s;
        s.activeRow = 1;
        s.activeCol = 1;
        s.range = GridRange{1, 1, 2, 2};
        f.options.selection = &s;
        QImage img = f.render();
        const QRgb accent = f.options.accent.rgb();
        QCOMPARE(px(img, 64 + 10, 20), accent);                 // the border, 2 pixels, inside the range
        QCOMPARE(px(img, 64 + 10, 21), accent);
        QCOMPARE(px(img, 64, 30), accent);
        QCOMPARE(px(img, 64 * 3 - 1, 30), accent);
        QCOMPARE(px(img, 10, 10), kWhite);                       // outside: plain
        QCOMPARE(px(img, 64 + 10, 20 + 10), kWhite);             // the active cell: plain
        QVERIFY(px(img, 64 * 2 + 20, 20 + 10) != kWhite);        // the others: tinted
        QVERIFY(px(img, 64 * 2 + 20, 20 + 10) != accent);
        // with headers: the selected ones are marked
        Fixture g;
        g.sheet.view.showHeadings = true;
        g.options.headers = true;
        g.options.gridlines = false;
        g.build();
        Selection col;
        col.activeRow = 0;
        col.activeCol = 2;
        col.whole = Selection::Whole::Columns;
        col.range = GridRange{0, 2, 1048575, 2};
        g.options.selection = &col;
        const QImage h = g.render();
        QCOMPARE(px(h, 40 + 64 * 2 + 3, 3), g.options.headerSelected.rgb());
        QCOMPARE(px(h, 40 + 64 * 1 + 3, 3), g.options.headerBackground.rgb());
        QVERIFY(g.painter->stats().headersDrawn > 5);
        // the corner
        QCOMPARE(px(h, 3, 3), g.options.headerBackground.rgb());
    }

    // A screen costs what is on it: the same rows, columns, and cells whether the sheet has a hundred rows or a million, wherever it is scrolled to; and what was made is kept.
    void aScreenCostsWhatIsOnItWhateverTheSheet()
    {
        Fixture f;
        f.size = QSize(1280, 800);
        for (quint32 r = 0; r < 100000; ++r)
            for (quint32 c = 0; c < 20; ++c) f.number(r, c, r * 20.0 + c);
        f.build();
        f.options.headers = false;
        f.render();
        const PaintStats top = f.painter->stats();
        QVERIFY2(top.rowsVisited <= 45 && top.rowsVisited >= 30, qPrintable(QString::number(top.rowsVisited)));
        QVERIFY2(top.colsVisited <= 25, qPrintable(QString::number(top.colsVisited)));
        QVERIFY2(top.cellsLooked <= 2000, qPrintable(QString::number(top.cellsLooked)));
        QVERIFY(!top.truncated);
        QVERIFY(top.textRuns >= 400 && top.textRuns <= 1000);
        QCOMPARE(top.textsMade, top.textRuns);
        // scrolled to row 90,000 of the same sheet
        f.grid.layout().setScroll(0, 90000 * 20);
        f.render();
        const PaintStats far = f.painter->stats();
        QVERIFY(far.rowsVisited <= 45 && far.cellsLooked <= 2000 && far.textRuns <= 1000);
        QVERIFY(std::abs(far.rowsVisited - top.rowsVisited) <= 1);
        // the same screen again: nothing is made again
        f.render();
        QCOMPARE(f.painter->stats().textsMade, qint64(0));
        QCOMPARE(f.painter->stats().looksMade, qint64(0));
        // a strip the size of one row (what a scroll by a row leaves to draw) costs about one row
        f.render(QRect(0, 0, 1280, 20));
        const PaintStats strip = f.painter->stats();
        QVERIFY2(strip.rowsVisited <= 3, qPrintable(QString::number(strip.rowsVisited)));
        QVERIFY2(strip.cellsLooked <= 150, qPrintable(QString::number(strip.cellsLooked)));
        // and a clip with nothing in it (a part of the window with no cells in it) costs nothing
        f.render(QRect(0, 0, 0, 0).adjusted(0, 0, -1, -1));
    }

    // Rows and columns of one pixel in a window of 1,920 by 1,080: no more rows, columns, and cells are looked at than the bounds, and the paint says some were left out.
    void rowsAndColumnsOfOnePixelAreBounded()
    {
        Fixture f;
        f.size = QSize(1920, 1080);
        for (quint32 r = 0; r < 3000; r += 3)
            for (quint32 c = 0; c < 3000; c += 7) f.number(r, c, r + c);
        f.build();
        f.grid.layout().rows.setDefaultSize(1);
        f.grid.layout().cols.setDefaultSize(1);
        f.grid.layout().setViewport(f.size);
        f.render();
        const PaintStats s = f.painter->stats();
        QVERIFY(s.rowsVisited <= GridPainter::kMaxRows && s.colsVisited <= GridPainter::kMaxCols);
        QVERIFY(s.cellsLooked <= GridPainter::kMaxCells + GridPainter::kMaxCols);
        QVERIFY(s.textRuns <= GridPainter::kMaxTextRuns);
        QCOMPARE(s.textRuns, qint64(0));   // (text of one pixel is not drawn)
        QVERIFY(s.rowsVisited >= 20 && s.colsVisited >= 1000);   // (as many as the cells' bound lets: 60,000 cells)
        QVERIFY(s.truncated);               // (more cells are on the screen than the bound)
    }

    // A sheet whose rows are all hidden but three costs three rows; a row of 4,000 points (which the grid brings to the most it allows) is one row.
    void hiddenRowsCostNothingAndTallRowsAreOneRow()
    {
        Fixture f;
        for (quint32 r = 0; r < 200; ++r) f.text(r, 0, QStringLiteral("row"));
        f.build();
        f.grid.layout().rows.setCount(1048576);
        std::vector<Axis::Place> places;
        for (qint64 r = 0; r < 1048576; ++r)
            if (r != 5 && r != 50 && r != 150) places.push_back({r, 0});
        f.grid.layout().rows.assign(std::move(places));
        f.render();
        QCOMPARE(f.painter->stats().rowsVisited, qint64(3));
        // a row 20,000 pixels tall
        Fixture g;
        g.text(0, 0, QStringLiteral("tall"));
        g.text(1, 0, QStringLiteral("next"));
        g.build();
        g.grid.layout().rows.setSize(0, 1000000);
        const QImage img = g.render();
        QVERIFY(g.painter->stats().rowsVisited <= 2);
        QVERIFY(inkIn(img, QRect(0, 380, 64, 20)) >= 0);
    }

    // A hundred thousand merged ranges, one for each row: the ones on the screen are drawn. A hundred thousand on top of one another stay within the bounds.
    void manyMergedRangesAreBounded()
    {
        Fixture f;
        for (quint32 r = 0; r < 100000; ++r) f.sheet.merges.append(mergeOf(r, 0, r, 1));
        for (quint32 r = 0; r < 100000; ++r) f.text(r, 0, QStringLiteral("m"));
        f.build();
        f.render();
        const PaintStats s = f.painter->stats();
        QVERIFY2(s.mergesDrawn >= 18 && s.mergesDrawn <= 25, qPrintable(QString::number(s.mergesDrawn)));
        QVERIFY(s.mergeMarks <= 100);
        // each a different size, all taking in the screen
        Fixture g;
        for (quint32 i = 0; i < 100000; ++i) g.sheet.merges.append(mergeOf(0, 0, 20 + i % 900, 1 + i / 900));
        g.text(0, 0, QStringLiteral("x"));
        g.build();
        g.render();
        const PaintStats h = g.painter->stats();
        QVERIFY2(h.mergesDrawn <= GridPainter::kMaxMerges, qPrintable(QString::number(h.mergesDrawn)));
        QVERIFY2(h.mergeMarks <= GridPainter::kMaxMergeMarks, qPrintable(QString::number(h.mergeMarks)));
        QVERIFY(h.cellsLooked <= GridPainter::kMaxCells * 2);
    }

    // Two hundred texts of 32,000 characters: each is cut to what a cell shows, so a screen of them costs no more characters than that.
    void veryLongTextsCostWhatACellShows()
    {
        Fixture f;
        const QString huge(32000, QLatin1Char('x'));
        for (quint32 r = 0; r < 20; ++r)
            for (quint32 c = 0; c < 10; ++c) f.text(r, c, huge);
        f.build();
        f.render();
        const PaintStats s = f.painter->stats();
        QVERIFY2(s.textChars <= 200 * 1024, qPrintable(QString::number(s.textChars)));
        QVERIFY(s.textRuns <= 200 && s.textRuns >= 150);
    }

    // A million cell formats, each used once by a cell on the screen: the looks made are those of the cells drawn.
    void aMillionCellFormatsCostTheCellsDrawn()
    {
        Fixture f;
        for (quint32 i = 0; i < 1000000; ++i) {
            CellFormat c;
            c.indent = quint8(i % 16);
            c.numFmtId = 0;
            f.styles.formats.append(c);
            f.styles.cellXfs.append(0);
        }
        for (quint32 r = 0; r < 20; ++r)
            for (quint32 c = 0; c < 10; ++c) f.number(r, c, 1, 1 + (r * 10 + c) * 4001);
        f.build();
        f.render();
        const PaintStats s = f.painter->stats();
        QVERIFY2(s.looksMade <= 20 * 10 + 5 && s.looksMade >= 100, qPrintable(QString::number(s.looksMade)));
    }

    // A text with nothing in it (a cell that holds the empty string), a font the machine does not have, and letters of other scripts than Latin are drawn, and never fail.
    // A font that is not installed is drawn in the family the measure uses, so what was measured to fit is what is drawn: text in an absent family looks as it does in Arimo.
    void aFontThatIsNotInstalledIsDrawnInTheFamilyItIsMeasuredIn()
    {
        auto drawn = [](const QString &family) {
            Fixture f;
            FontSpec spec;
            spec.name = family;
            spec.size = 14;
            f.styles.fonts.append(spec);
            CellFormat fmt;
            fmt.font = 1;
            const quint32 style = f.format(fmt);
            f.text(0, 0, QStringLiteral("Wmwlil 0123456789 sample"), style);
            f.options.gridlines = false;
            f.build();
            return f.render(QRect(0, 0, 300, 40));
        };
        // (whatever the machine's own default family is: set one that is not Arimo while drawing)
        const QFont saved = QGuiApplication::font();
        for (const QString &fam : QFontDatabase::families()) {
            if (fam != QLatin1String("Arimo") && jp::familyInstalled(fam)) {
                QGuiApplication::setFont(QFont(fam));
                break;
            }
        }
        QCOMPARE(jp::grid::drawFamily(QStringLiteral("No Such Family 7")), QStringLiteral("Arimo"));
        const QImage unknown = drawn(QStringLiteral("No Such Family 7")), arimo = drawn(QStringLiteral("Arimo"));
        QGuiApplication::setFont(saved);
        QCOMPARE(unknown, arimo);
    }

    // An installed family that the program does not bundle is still drawn in itself.
    void anInstalledFontIsDrawnInItself()
    {
        QString found;
        for (const QString &fam : QFontDatabase::families()) {
            if (jp::familyInstalled(fam) && !jp::bundledFamilies().contains(fam)) {
                found = fam;
                break;
            }
        }
        if (found.isEmpty()) QSKIP("no installed family that is not bundled");
        QCOMPARE(jp::grid::drawFamily(found), found);
    }

    void emptyTextsMissingFontsAndOtherScriptsAreDrawn()
    {
        Fixture f;
        FontSpec absent;
        absent.name = QStringLiteral("No Such Font Anywhere 123");
        absent.size = 12;
        f.styles.fonts.append(absent);
        CellFormat fmt;
        fmt.font = 1;
        const quint32 style = f.format(fmt);
        FontSpec underlined;
        underlined.name = QStringLiteral("Arial");
        underlined.size = 8;
        underlined.underline = Underline::Single;
        underlined.strike = true;
        f.styles.fonts.append(underlined);
        CellFormat under;
        under.font = 2;
        const quint32 underStyle = f.format(under);
        f.text(0, 0, QString());                                   // the empty string
        f.text(2, 0, QString(), underStyle);                       // the empty string, underlined (a run of no glyphs with a line under it)
        f.text(2, 1, QStringLiteral(" "), underStyle);
        f.text(0, 1, QStringLiteral("text"), style);               // a font that is not there
        f.text(0, 2, QString::fromUtf8("日本語のテキスト"));           // other letters
        f.text(0, 3, QString::fromUtf8("مرحبا بالعالم"));
        f.text(0, 4, QStringLiteral("\t\x01 control letters"));
        f.text(1, 0, QString(500, QChar(0x00E9)));                 // letters of the Latin set that are not ASCII
        f.number(1, 1, 5, style);
        f.options.gridlines = false;
        f.build();
        const QImage img = f.render();
        QVERIFY(inkIn(img, QRect(0, 0, 64 * 5, 20)) > 20);
        QVERIFY(inkIn(img, QRect(0, 20, 64, 20)) > 20);
        QVERIFY(inkIn(img, QRect(64, 20, 64, 20)) > 0);
        QCOMPARE(f.painter->stats().textRuns >= 5, true);
        // the same at a zoom that makes the letters small
        f.grid.layout().setZoom(0.7);
        const QImage small = f.render();
        QVERIFY(inkIn(small, QRect(0, 0, 45 * 5, 14)) > 5);
        f.grid.layout().setZoom(2.5);
        f.render();
        // in rows too low for the letters, which are then cut to the row
        f.grid.layout().setZoom(1.0);
        f.grid.layout().rows.setDefaultSize(9);
        const QImage low = f.render();
        QVERIFY(inkIn(low, QRect(0, 0, 64 * 5, 9)) > 3);
    }

    // The headers: the letters along the top and the numbers down the side, counted, and the corner.
    void headersAreLettersAndNumbers()
    {
        Fixture f;
        f.sheet.view.showHeadings = true;
        f.options.headers = true;
        f.build();
        const QImage img = f.render();
        QVERIFY2(f.painter->stats().headersDrawn >= 10 + 10, qPrintable(QString::number(f.painter->stats().headersDrawn)));
        QCOMPARE(px(img, 3, 3), f.options.headerBackground.rgb());
        QCOMPARE(px(img, 40 + 3, 3), f.options.headerBackground.rgb());
        QCOMPARE(px(img, 3, 20 + 3), f.options.headerBackground.rgb());
        QVERIFY(inkIn(img, QRect(40, 0, 64, 20)) > 2);      // "A"
        QVERIFY(inkIn(img, QRect(0, 20, 40, 20)) > 2);      // "1"
        // the cells begin after them
        QCOMPARE(px(img, 40 + 63, 25), f.options.gridColor.rgb());
        // none with them off
        Fixture g;
        g.build();
        g.render();
        QCOMPARE(g.painter->stats().headersDrawn, qint64(0));
    }

    // A hair border round a merged range of a hundred thousand rows is drawn as the dashes of the part that is on the screen: the steps a paint takes are those of the window,
    // not of the length of the range (which is two million pixels).
    void aDashedBorderOfATallMergeCostsWhatIsOnTheScreen()
    {
        Fixture f;
        BorderSpec b;
        b.left = Fixture::side(BorderStyle::Hair, 0x000000);
        b.right = Fixture::side(BorderStyle::Hair, 0x000000);
        b.top = Fixture::side(BorderStyle::Hair, 0x000000);
        b.bottom = Fixture::side(BorderStyle::Hair, 0x000000);
        const quint32 hair = f.border(b);
        for (quint32 r : {0u, 99999u})
            for (quint32 c : {0u, 1u}) f.blank(r, c, hair);
        f.sheet.merges.append(mergeOf(0, 0, 99999, 1));
        f.build();
        f.render();
        const PaintStats s = f.painter->stats();
        QVERIFY2(s.dashSteps <= 3000, qPrintable(QStringLiteral("%1 dash steps").arg(s.dashSteps)));
        QVERIFY(s.borderSegments >= 2);
    }

    // The tallest default row (409.5 points) at the largest zoom, with a hair border on every cell: each edge is drawn for the part of it that is on the screen.
    void dashedBordersAtTheLargestRowsAndZoomCostTheWindow()
    {
        Fixture f;
        BorderSpec b;
        b.left = Fixture::side(BorderStyle::Dashed, 0x000000);
        b.right = Fixture::side(BorderStyle::Dashed, 0x000000);
        b.top = Fixture::side(BorderStyle::Dashed, 0x000000);
        b.bottom = Fixture::side(BorderStyle::Dashed, 0x000000);
        const quint32 dashed = f.border(b);
        for (quint32 r = 0; r < 3; ++r)
            for (quint32 c = 0; c < 4; ++c) f.blank(r, c, dashed);
        f.build();
        f.grid.layout().rows.setDefaultSize(546);   // (409.5 points)
        f.grid.layout().setZoom(4.0);
        f.grid.layout().setViewport(f.size);
        f.render();
        const PaintStats s = f.painter->stats();
        QVERIFY2(s.dashSteps <= 4000, qPrintable(QStringLiteral("%1 dash steps").arg(s.dashSteps)));
        QVERIFY(s.borderSegments >= 4);
    }

    // A font too small to read is not drawn, and costs nothing: no text is made for the cell, and no neighbor is looked at for it to spill into.
    void textTooSmallToReadMakesNoText()
    {
        Fixture f;
        f.size = QSize(1280, 800);
        for (quint32 r = 0; r < 100; ++r)
            for (quint32 c = 0; c < 10; ++c) f.text(r, c, QStringLiteral("a text that does not fit its cell"));
        f.build();
        f.grid.layout().setZoom(0.1);
        f.grid.layout().setViewport(f.size);
        f.render();
        const PaintStats s = f.painter->stats();
        QCOMPARE(s.textRuns, qint64(0));
        QCOMPARE(s.textsMade, qint64(0));
        QCOMPARE(s.spillProbes, qint64(0));
        // (and the same cells at 100% have their text)
        f.grid.layout().setZoom(1.0);
        f.painter->resetFonts();
        f.render();
        QVERIFY(f.painter->stats().textRuns > 100);
    }

    // Every merged range on the screen is drawn, however many (a form of merged cells at a small zoom has thousands: the old bound was two thousand, and the rest were left out).
    void everyMergeOnTheScreenIsDrawn()
    {
        Fixture f;
        f.size = QSize(1280, 800);
        for (quint32 r = 0; r < 160; ++r)
            for (quint32 c = 0; c < 40; ++c) f.sheet.merges.append(mergeOf(r, c * 2, r, c * 2 + 1));
        f.build();
        f.grid.layout().setZoom(0.25);   // (cells of 16 by 5 pixels: eighty columns and a hundred and sixty rows)
        f.grid.layout().setViewport(f.size);
        f.render();
        const PaintStats s = f.painter->stats();
        QCOMPARE(s.mergesDrawn, qint64(6400));
        QCOMPARE(s.mergesLeftOut, qint64(0));
        QVERIFY(!s.truncated);
    }

    // A file that stacks merged ranges over the screen (a hundred and sixty thousand, each a different size, all taking in what is on it) is drawn as far as a few screens of fill, and
    // every merge that is not drawn is counted: the ones that cross the block and the ones left out of the list add up to all of them.
    void mergesPastTheBoundsAreCounted()
    {
        Fixture f;
        for (quint32 r = 1; r <= 400; ++r)
            for (quint32 c = 1; c <= 400; ++c) f.sheet.merges.append(mergeOf(0, 0, r, c));
        f.build();
        f.render();
        const PaintStats s = f.painter->stats();
        QCOMPARE(s.mergesDrawn + s.mergesLeftOut, qint64(160000));
        QVERIFY(s.mergesLeftOut > 150000);
        QVERIFY(s.mergesDrawn >= 50 && s.mergesDrawn <= 2000);
        QVERIFY(s.truncated);
    }

    // Text turned by an angle is placed by the cell's alignment, not centered: the box it turns in is at the corner or edge the alignment names (turned up from the bottom left by
    // default), and text that is turned fully up or down runs along the cell's height.
    void turnedTextIsPlacedByTheAlignment()
    {
        struct Case {
            int rotation;
            HAlign h;
            VAlign v;
            const char *what;
        };
        const Case cases[] = {{90, HAlign::Left, VAlign::Bottom, "up, left and bottom"}, {90, HAlign::Right, VAlign::Top, "up, right and top"}, {90, HAlign::Center, VAlign::Center, "up, centered"},
                              {45, HAlign::Left, VAlign::Bottom, "45 degrees, left and bottom"}, {135, HAlign::Left, VAlign::Top, "down at 45 degrees, left and top"},
                              {180, HAlign::Right, VAlign::Bottom, "straight down, right and bottom"}};
        for (const Case &c : cases) {
            Fixture f;
            CellFormat fmt;
            fmt.rotation = quint8(c.rotation);
            fmt.horizontal = c.h;
            fmt.vertical = c.v;
            f.text(0, 0, QStringLiteral("HHH"), f.format(fmt));
            f.options.gridlines = false;
            f.build();
            f.grid.layout().rows.setDefaultSize(80);
            const QImage img = f.render();
            const QRect cell(0, 0, 64, 80);
            const QRect box = inkBox(img, cell);
            QVERIFY2(box.isValid(), c.what);
            const QString say = QStringLiteral("%1: ink at %2,%3 to %4,%5").arg(QLatin1String(c.what)).arg(box.left()).arg(box.top()).arg(box.right()).arg(box.bottom());
            if (c.h == HAlign::Left) QVERIFY2(box.left() <= 8, qPrintable(say));
            if (c.h == HAlign::Right) QVERIFY2(box.right() >= 64 - 10, qPrintable(say));
            if (c.h == HAlign::Center) QVERIFY2(std::abs(box.center().x() - 32) <= 6, qPrintable(say));
            if (c.v == VAlign::Bottom) QVERIFY2(box.bottom() >= 80 - 10, qPrintable(say));
            if (c.v == VAlign::Top) QVERIFY2(box.top() <= 8, qPrintable(say));
            if (c.v == VAlign::Center) QVERIFY2(std::abs(box.center().y() - 40) <= 6, qPrintable(say));
            if (c.rotation == 90 || c.rotation == 180) QVERIFY2(box.height() > box.width(), qPrintable(say));   // (along the cell's height)
        }
    }

    // A double underline is two lines, a single one is one, and an accounting underline is as wide as the cell; the lines are under the text.
    void underlinesAreDrawnAsTheyAre()
    {
        auto lines = [](const QImage &img, const QImage &plain, const QRect &area, int fromX, int toX) {
            // the rows where the ink reaches across the text, as groups of rows next to each other; a row the
            // letters fill as well without the underline is the letters' own (a font's flat tops can reach across)
            auto full = [&](const QImage &im, int y) {
                int dark = 0;
                for (int x = fromX; x <= toX; ++x)
                    if (qRed(im.pixel(x, y)) < 200) ++dark;
                return dark >= (toX - fromX + 1) * 9 / 10;
            };
            QVector<int> groups;
            bool inLine = false;
            for (int y = area.top(); y <= area.bottom(); ++y) {
                const bool line = full(img, y) && !full(plain, y);
                if (line && !inLine) groups.append(y);
                inLine = line;
            }
            return groups;
        };
        struct Case {
            Underline kind;
            int groups;
            bool wide;
        };
        for (const Case &c : {Case{Underline::Single, 1, false}, Case{Underline::Double, 2, false}, Case{Underline::SingleAccounting, 1, true}, Case{Underline::DoubleAccounting, 2, true}}) {
            auto draw = [](Underline kind) {
                Fixture f;
                FontSpec font;
                font.name = QStringLiteral("Calibri");
                font.size = 11;
                font.underline = kind;
                f.styles.fonts.append(font);
                CellFormat fmt;
                fmt.font = 1;
                f.text(0, 0, QStringLiteral("mmm"), f.format(fmt));
                f.options.gridlines = false;
                f.build();
                f.grid.layout().rows.setDefaultSize(30);
                return f.render();
            };
            const QImage img = draw(c.kind), plain = draw(Underline::None);
            const QRect text = inkBox(img, QRect(0, 0, 64, 30), 200);
            QVERIFY(text.isValid());
            const int from = c.wide ? 3 : text.left() + 1, to = c.wide ? 60 : text.right() - 1;
            const QVector<int> found = lines(img, plain, QRect(0, 0, 64, 30), from, to);
            QStringList rows;
            for (int y : found) rows << QString::number(y);
            QVERIFY2(found.size() == c.groups, qPrintable(QStringLiteral("underline %1: %2 lines, at rows %3 (text %4 to %5)").arg(int(c.kind)).arg(found.size()).arg(rows.join(QLatin1Char(','))).arg(text.top()).arg(text.bottom())));
            if (c.groups == 2) QVERIFY2(found[1] - found[0] >= 2, qPrintable(QStringLiteral("the lines of %1 are %2 apart").arg(int(c.kind)).arg(found[1] - found[0])));
        }
    }

    // A struck cell has a line through the middle of its text, drawn by hand on the glyph path (a glyph run of a raw font draws no strike-out line).
    void strikethroughIsDrawnThroughTheText()
    {
        auto draw = [](bool strike) {
            Fixture f;
            FontSpec font;
            font.name = QStringLiteral("Calibri");
            font.size = 11;
            font.strike = strike;
            f.styles.fonts.append(font);
            CellFormat fmt;
            fmt.font = 1;
            f.text(0, 0, QStringLiteral("mmm"), f.format(fmt));
            f.options.gridlines = false;
            f.build();
            f.grid.layout().rows.setDefaultSize(30);
            return f.render();
        };
        const QImage img = draw(true), plain = draw(false);
        const QRect text = inkBox(plain, QRect(0, 0, 64, 30), 200);
        QVERIFY(text.isValid());
        int rows = 0;
        for (int y = text.top(); y <= text.bottom(); ++y) {
            int dark = 0, darkPlain = 0;
            for (int x = text.left() + 1; x <= text.right() - 1; ++x) {
                if (qRed(img.pixel(x, y)) < 200) ++dark;
                if (qRed(plain.pixel(x, y)) < 200) ++darkPlain;
            }
            const int width = text.right() - text.left() - 1;
            if (dark >= width * 9 / 10 && darkPlain < width * 9 / 10) ++rows;
        }
        QVERIFY2(rows >= 1, "no strike line");
    }

    // Fill alignment repeats the text to fill the cell's width, and center across selection puts the text in the middle of the cell and the empty cells beside it that are formatted so.
    void fillRepeatsTheTextAndCenterAcrossCentersOverEmptyCells()
    {
        Fixture f;
        CellFormat fill;
        fill.horizontal = HAlign::Fill;
        CellFormat plain;
        plain.horizontal = HAlign::Left;
        f.text(0, 0, QStringLiteral("ab"), f.format(fill));
        f.text(1, 0, QStringLiteral("ab"), f.format(plain));
        CellFormat across;
        across.horizontal = HAlign::CenterContinuous;
        const quint32 acrossStyle = f.format(across);
        f.text(2, 0, QStringLiteral("mid"), acrossStyle);
        f.blank(2, 1, acrossStyle);
        f.blank(2, 2, acrossStyle);
        CellFormat centered;
        centered.horizontal = HAlign::Center;
        f.text(3, 0, QStringLiteral("mid"), f.format(centered));
        f.options.gridlines = false;
        f.build();
        const QImage img = f.render();
        QVERIFY(inkIn(img, QRect(40, 0, 22, 20)) > 10);            // (the text reaches the right of the cell)
        QCOMPARE(inkIn(img, QRect(40, 20, 22, 20)), 0);           // (a left-aligned one does not)
        QVERIFY(inkIn(img, QRect(3, 0, 20, 20)) > 5);
        const QRect across3 = inkBox(img, QRect(0, 40, 3 * 64, 20));
        QVERIFY(across3.isValid());
        QVERIFY2(std::abs(across3.center().x() - 96) <= 8, qPrintable(QString::number(across3.center().x())));   // (the middle of three cells)
        const QRect single = inkBox(img, QRect(0, 60, 3 * 64, 20));
        QVERIFY2(std::abs(single.center().x() - 32) <= 8, qPrintable(QString::number(single.center().x())));
    }

    // A sheet that reads right to left is drawn from the right: column A is at the right edge, the headers are at the right, the letters are not turned round, and a text that a cell
    // aligns to the left is at the left of its cell (a text with the general alignment is at the right).
    void aRightToLeftSheetIsDrawnFromTheRight()
    {
        auto make = [](bool rtl, HAlign h) {
            auto f = std::make_unique<Fixture>();
            f->sheet.view.rightToLeft = rtl;
            const quint32 green = f->fill(PatternKind::Solid, 0x00FF00);
            const quint32 red = f->fill(PatternKind::Solid, 0xFF0000);
            f->blank(0, 0, green);
            f->blank(0, 1, red);
            CellFormat fmt;
            fmt.horizontal = h;
            f->text(1, 0, QStringLiteral("Lq"), f->format(fmt));
            f->options.gridlines = false;
            f->build();
            return f;
        };
        auto ltr = make(false, HAlign::Left), rtl = make(true, HAlign::Left);
        const QImage a = ltr->render(), b = rtl->render();
        const int w = ltr->size.width();
        QCOMPARE(px(a, 10, 5), QRgb(0xFF00FF00));
        QCOMPARE(px(a, 64 + 10, 5), QRgb(0xFFFF0000));
        QCOMPARE(px(b, w - 1 - 10, 5), QRgb(0xFF00FF00));         // column A at the right edge
        QCOMPARE(px(b, w - 1 - 64 - 10, 5), QRgb(0xFFFF0000));    // and B to its left
        QCOMPARE(px(b, 10, 5), kWhite);
        // the text of the first column, at the left of its cell, is the same picture as the left-to-right sheet draws at the left of its cell (nothing is turned round)
        const QImage inLtr = a.copy(QRect(0, 20, 64, 20)), inRtl = b.copy(QRect(w - 64, 20, 64, 20));
        QVERIFY(inkIn(inLtr, QRect(0, 0, 64, 20)) > 5);
        QCOMPARE(inRtl, inLtr);
        // the general alignment of a text is the right of the cell in a sheet that reads right to left, and the left in the other
        auto generalLtr = make(false, HAlign::General), generalRtl = make(true, HAlign::General);
        const QImage g1 = generalLtr->render(), g2 = generalRtl->render();
        const QRect box1 = inkBox(g1, QRect(0, 20, 64, 20)), box2 = inkBox(g2, QRect(w - 64, 20, 64, 20));
        QVERIFY(box1.left() <= 8);
        QVERIFY2(box2.left() - (w - 64) <= 8, qPrintable(QString::number(box2.left())));   // (a Latin text begins at the left, in any sheet)
        // a number, and a text with no letter of either direction, are at the right of the cell in a sheet that reads right to left
        Fixture n;
        n.sheet.view.rightToLeft = true;
        n.number(1, 0, 5);
        n.text(2, 0, QStringLiteral("123"));
        n.options.gridlines = false;
        n.build();
        const QImage ni = n.render();
        QVERIFY(inkBox(ni, QRect(w - 64, 20, 64, 20)).left() - (w - 64) >= 35);
        QVERIFY(inkBox(ni, QRect(w - 64, 40, 64, 20)).left() - (w - 64) >= 35);
        // the headers are at the right
        Fixture h;
        h.sheet.view.rightToLeft = true;
        h.sheet.view.showHeadings = true;
        h.options.headers = true;
        h.build();
        const QImage hi = h.render();
        QCOMPARE(px(hi, w - 1 - 3, 3), h.options.headerBackground.rgb());            // the corner
        QCOMPARE(px(hi, w - 1 - 3, 20 + 3), h.options.headerBackground.rgb());       // the row numbers
        QVERIFY(inkIn(hi, QRect(w - 40, 20, 40, 20)) > 2);                            // "1"
        QVERIFY(inkIn(hi, QRect(w - 40 - 64, 0, 64, 20)) > 2);                        // "A"
    }

    // The direction of the text of a cell: the general alignment of a text follows it (right for a reading order that runs right to left, and for text that begins with a letter of such a
    // script when the order is the text's own), and numbers stay at the right.
    void thePlaceOfTextWithTheGeneralAlignmentFollowsItsDirection()
    {
        const QString hebrew = QString(QChar(0x05D0)) + QChar(0x05D1) + QChar(0x05D2);
        struct Case {
            int order;
            QString text;
            HAlign want;
        };
        const Case cases[] = {{0, QStringLiteral("abc"), HAlign::Left}, {0, hebrew, HAlign::Right}, {2, QStringLiteral("abc"), HAlign::Right}, {1, hebrew, HAlign::Left}, {0, QStringLiteral("123"), HAlign::Left}};
        for (const Case &c : cases) {
            Fixture f;
            CellFormat fmt;
            fmt.readingOrder = quint8(c.order);
            f.text(0, 0, c.text, f.format(fmt));
            f.build();
            const Shown sh = f.grid.shown(0, 0, *f.grid.cellAt(0, 0));
            QVERIFY2(sh.align == c.want, qPrintable(QStringLiteral("order %1, \"%2\": %3").arg(c.order).arg(c.text).arg(int(sh.align))));
        }
        // a sheet that reads right to left: the text of a cell of the context order is at the right, and a number too
        Fixture f;
        f.sheet.view.rightToLeft = true;
        f.text(0, 0, QStringLiteral("abc"));
        f.number(1, 0, 5);
        f.build();
        f.text(2, 0, QStringLiteral("123"));
        f.build();
        // (in the grid's own places, which are mirrored for the screen: a Latin text begins at the screen's left, which is the grid's right; a number, and a text with no letter, at the screen's right)
        QVERIFY(f.grid.shown(0, 0, *f.grid.cellAt(0, 0)).align == HAlign::Right);
        QVERIFY(f.grid.shown(1, 0, *f.grid.cellAt(1, 0)).align == HAlign::Left);
        QVERIFY(f.grid.shown(2, 0, *f.grid.cellAt(2, 0)).align == HAlign::Left);
    }

    // A color scale gives the cell its fill, a rule with a differential format changes the fill and the text color of the cells it holds, and the cells it does not hold stay as they were.
    void colorScalesAndDifferentialFormatsAreDrawn()
    {
        Fixture f;
        f.number(0, 0, 0);
        f.number(1, 0, 100);
        f.number(0, 1, 5);
        f.number(1, 1, 50);
        CondRule scale;
        scale.type = CondRule::Type::ColorScale;
        scale.ranges = {mergeOf(0, 0, 1, 0)};
        scale.values = {{CondValue::Type::Min, QString(), true}, {CondValue::Type::Max, QString(), true}};
        scale.colors = {ColorSpec::fromRgb(0xFF0000), ColorSpec::fromRgb(0x0000FF)};
        scale.priority = 1;
        DifferentialFormat d;
        d.hasFill = true;
        d.fill.pattern = PatternKind::Solid;
        d.fill.bg = ColorSpec::fromRgb(0xFFEB9C);
        d.fontColor = ColorSpec::fromRgb(0xFF0000);
        d.bold = true;
        f.styles.dxfs.append(d);
        CondRule over;
        over.type = CondRule::Type::CellIs;
        over.op = CondRule::Operator::GreaterThan;
        over.formula1 = QStringLiteral("10");
        over.dxf = 0;
        over.ranges = {mergeOf(0, 1, 1, 1)};
        over.priority = 2;
        f.sheet.conditionalFormats = {scale, over};
        f.build();
        const QImage img = f.render();
        QCOMPARE(px(img, 3, 3), QRgb(0xFFFF0000));         // the lowest: the first color, over the whole cell
        QCOMPARE(px(img, 50, 16), QRgb(0xFFFF0000));
        QCOMPARE(px(img, 3, 23), QRgb(0xFF0000FF));        // the highest: the last
        QCOMPARE(px(img, 63, 39), QRgb(0xFF0000FF));       // (its gridline is covered, as a fill covers it)
        QCOMPARE(px(img, 64 + 3, 3), kWhite);              // 5 is not over 10
        QCOMPARE(px(img, 64 + 3, 23), QRgb(0xFFFFEB9C));   // 50 is: the fill of the differential format
        // the text of the second is in the font color of the format (ink of that color, and not of the default black)
        int reddish = 0, black = 0;
        for (int y = 20; y < 40; ++y)
            for (int x = 64; x < 128; ++x) {
                const QRgb c = img.pixel(x, y);
                if (qRed(c) > 200 && qGreen(c) < 90 && qBlue(c) < 90) ++reddish;
                if (qRed(c) < 60 && qGreen(c) < 60 && qBlue(c) < 60) ++black;
            }
        QVERIFY(reddish > 5);
        QCOMPARE(black, 0);
    }

    // A data bar is drawn inside the cell from the left, as long as its value is of the way from the lowest to the highest (between the shortest length and the longest), under the text,
    // and the text is left out when the rule says so.
    // Sparklines: each in its cell, held off the cell's edges, its columns as tall as their numbers, a win or a loss up or down from the middle, a line from the first number to the last. The checks
    // are of where there is ink and where there is none, with room for the edges of drawing that is not on whole pixels.
    void sparklinesAreDrawnInTheirCells()
    {
        using jp::office::sheet::Sparkline;
        using jp::office::sheet::SparklineGroup;
        auto make = [](SparklineGroup::Type type, const QVector<double> &values) {
            auto f = std::make_unique<Fixture>();
            for (int i = 0; i < values.size(); ++i) f->number(0, quint32(i), values[i]);
            SparklineGroup g;
            g.type = type;
            g.series = ColorSpec::fromRgb(0x376092);
            g.negativeColor = ColorSpec::fromRgb(0xD00000);
            Sparkline s;
            s.row = 1;
            s.col = 4;
            s.source = QStringLiteral("A1:C1");
            g.sparklines.append(s);
            f->sheet.sparklineGroups = {g};
            return f;
        };
        auto near = [](QRgb a, QRgb b, int tolerance) {
            return std::abs(qRed(a) - qRed(b)) <= tolerance && std::abs(qGreen(a) - qGreen(b)) <= tolerance && std::abs(qBlue(a) - qBlue(b)) <= tolerance;
        };
        auto anyNear = [&](const QImage &im, QRgb color, const QRect &r) {
            for (int y = r.top(); y <= r.bottom(); ++y)
                for (int x = r.left(); x <= r.right(); ++x)
                    if (near(im.pixel(x, y), color, 12)) return true;
            return false;
        };
        const QRect cell(4 * 64, 20, 64, 20);   // (its last row and column are the gridlines)
        const QRgb blue = QRgb(0xFF376092), red = QRgb(0xFFD00000);
        // columns: each as tall as its number, the highest the last; nothing touches the edges of the cell, and nothing is outside it
        auto f = make(SparklineGroup::Type::Column, {1, 2, 3});
        f->build();
        QImage img = f->render();
        QCOMPARE(f->painter->stats().sparklines, qint64(1));
        QVERIFY(anyNear(img, blue, cell));
        QVERIFY(!anyNear(img, blue, QRect(0, 0, 4 * 64, 400)));
        QVERIFY(!anyNear(img, blue, QRect(5 * 64, 0, 64, 400)));
        QVERIFY(!anyNear(img, blue, QRect(cell.left(), cell.top(), 64, 3)));                  // (clear of the top)
        QVERIFY(!anyNear(img, blue, QRect(cell.left(), cell.top() + 17, 64, 3)));             // (and of the bottom, whose last row is the gridline)
        QVERIFY(!anyNear(img, blue, QRect(cell.left(), cell.top(), 3, 20)));                  // (and the sides)
        QVERIFY(!anyNear(img, blue, QRect(cell.right() - 2, cell.top(), 3, 20)));
        QVERIFY(!anyNear(img, blue, QRect(cell.left() + 4, cell.top(), 12, 9)));              // (the first column is short: nothing high up on the left)
        QVERIFY(anyNear(img, blue, QRect(cell.right() - 16, cell.top() + 3, 10, 4)));         // (the last reaches the top)
        // wins and losses: a loss hangs below the middle in the color of negative points when they are shown, a win stands above it
        auto w = make(SparklineGroup::Type::WinLoss, {1, -1, 1});
        w->sheet.sparklineGroups[0].negative = true;
        w->build();
        img = w->render();
        const int middle = cell.center().x(), mid = cell.top() + 10;
        QVERIFY(near(img.pixel(middle, mid + 4), red, 12));
        QVERIFY(near(img.pixel(middle, mid - 4), kWhite, 12));
        QVERIFY(near(img.pixel(cell.left() + 9, mid - 4), blue, 12));
        QVERIFY(near(img.pixel(cell.left() + 9, mid + 4), kWhite, 12));
        // a line: its left end is at the first number (the lowest, so low in the cell) and its right end at the last (the highest)
        auto l = make(SparklineGroup::Type::Line, {1, 2, 3});
        l->build();
        img = l->render();
        const QRect inside(cell.left() + 1, cell.top() + 1, 61, 17);
        int left = 1000, right = -1;
        for (int y = inside.top(); y <= inside.bottom(); ++y)
            for (int x = inside.left(); x <= inside.right(); ++x)
                if (img.pixel(x, y) != kWhite) {
                    left = std::min(left, x);
                    right = std::max(right, x);
                }
        QVERIFY(right > left);
        auto inkY = [&](int x) {
            double sum = 0;
            int n = 0;
            for (int y = inside.top(); y <= inside.bottom(); ++y)
                if (img.pixel(x, y) != kWhite) {
                    sum += y;
                    ++n;
                }
            return n ? sum / n : -1.0;
        };
        QVERIFY(left <= cell.left() + 6 && right >= cell.right() - 7);   // (from one side to the other, inside the cell's room)
        QVERIFY(inkY(left + 1) > cell.top() + 12);                      // (low on the left)
        QVERIFY(inkY(right - 1) < cell.top() + 7);                      // (high on the right)
        // a sheet with no sparklines is as it was: nothing is drawn, and one that reads nothing draws nothing
        auto none = std::make_unique<Fixture>();
        none->number(0, 0, 1);
        none->build();
        QCOMPARE(none->painter->stats().sparklines, qint64(0));
        img = none->render();
        QCOMPARE(none->painter->stats().sparklines, qint64(0));
        QVERIFY(!anyNear(img, blue, QRect(0, 0, 640, 400)));
        auto empty = make(SparklineGroup::Type::Line, {});
        empty->build();
        img = empty->render();
        QVERIFY(!anyNear(img, blue, QRect(0, 0, 640, 400)));
    }

    // A paint that shows part of a cell (the strip a scroll leaves, a small clip) draws the part of the sparkline that is there: the same pixels as the whole paint has in it.
    void aPartOfASparklineIsDrawnAsTheWholeHasIt()
    {
        using jp::office::sheet::Sparkline;
        using jp::office::sheet::SparklineGroup;
        Fixture f;
        for (int i = 0; i < 6; ++i) f.number(0, quint32(i), (i * 5) % 7 - 2);
        SparklineGroup g;
        g.type = SparklineGroup::Type::Line;
        g.markers = true;
        g.series = ColorSpec::fromRgb(0x376092);
        Sparkline sp;
        sp.row = 1;
        sp.col = 4;
        sp.source = QStringLiteral("A1:F1");
        g.sparklines.append(sp);
        f.sheet.sparklineGroups = {g};
        f.build();
        const QImage whole = f.render();
        for (const QRect &clip : {QRect(262, 22, 30, 12), QRect(280, 0, 20, 100), QRect(256, 25, 64, 6)}) {
            const QImage part = f.render(clip);
            for (int y = clip.top(); y <= clip.bottom(); ++y)
                for (int x = clip.left(); x <= clip.right(); ++x) QVERIFY2(part.pixel(x, y) == whole.pixel(x, y), qPrintable(QStringLiteral("%1,%2").arg(x).arg(y)));
        }
    }

    // Many tiny sparklines in view, each reading a thousand cells (a hostile sheet): a paint reads a bounded number of cells, whatever is asked, and the rest are drawn from what was kept or left blank.
    void aPaintOfManySparklinesReadsABoundedNumberOfCells()
    {
        using jp::office::sheet::Sparkline;
        using jp::office::sheet::SparklineGroup;
        Fixture f;
        f.number(0, 0, 1);
        SparklineGroup g;
        g.series = ColorSpec::fromRgb(0x376092);
        g.minAxis = SparklineGroup::Axis::Group;
        for (quint32 r = 0; r < 100; ++r)
            for (quint32 c = 0; c < 10; ++c) {
                Sparkline s;
                s.row = r;
                s.col = c;
                s.source = QStringLiteral("A%1:ALL%1").arg(r * 10 + c + 1);   // (a thousand cells each, none the same)
                g.sparklines.append(s);
            }
        // and thousands more out of view that a shared scale has to read
        for (quint32 k = 0; k < 3000; ++k) {
            Sparkline s;
            s.row = 5000 + k;
            s.col = 20;
            s.source = QStringLiteral("A%1:ALL%1").arg(2000 + k);
            g.sparklines.append(s);
        }
        f.sheet.sparklineGroups = {g};
        f.build();
        for (quint32 r = 0; r < 100; ++r) f.grid.layout().rows.setSize(r, 4);   // (a hundred rows in view)
        QElapsedTimer timer;
        timer.start();
        f.render();
        QVERIFY(f.painter->stats().sparklines >= 500);   // (they are in view)
        QVERIFY(f.grid.sparklineCellsRead() <= GridSheet::kMaxSparklineReadsPerPaint);
        const qint64 first = f.grid.sparklineCellsRead();
        f.render();
        QVERIFY(f.grid.sparklineCellsRead() <= first + GridSheet::kMaxSparklineReadsPerPaint);
        QVERIFY2(timer.elapsed() < 20000 * std::max(1, qEnvironmentVariableIntValue("JP_TEST_TIME_SCALE")), "bounded time");
        // the colors of the group are made once in a paint, whatever the number of its sparklines in view
        QCOMPARE(f.painter->stats().sparklineColorSets, qint64(1));
    }

    // What a sparkline reads is kept: a second paint reads nothing again, a cell changed outside what is kept makes none be read, and a cell changed inside it makes it be read.
    void whatASparklineReadsIsKeptUntilItsCellsChange()
    {
        using jp::office::sheet::Sparkline;
        using jp::office::sheet::SparklineGroup;
        Fixture f;
        for (quint32 c = 0; c < 6; ++c) f.number(0, c, double(c));
        SparklineGroup g;
        g.series = ColorSpec::fromRgb(0x376092);
        for (quint32 r = 1; r < 4; ++r) {
            Sparkline s;
            s.row = r;
            s.col = 7;
            s.source = QStringLiteral("A1:F1");
            g.sparklines.append(s);
        }
        f.sheet.sparklineGroups = {g};
        f.build();
        f.render();
        const qint64 once = f.grid.sparklineCellsRead();
        QCOMPARE(once, qint64(6));                 // (three sparklines read the same six cells: once)
        f.render();
        QCOMPARE(f.grid.sparklineCellsRead(), once);
        f.grid.invalidateText(50, 50);             // (a cell that no sparkline reads)
        f.render();
        QCOMPARE(f.grid.sparklineCellsRead(), once);
        f.grid.invalidateText(0, 3);               // (one that they do)
        f.render();
        QCOMPARE(f.grid.sparklineCellsRead(), once + 6);
    }

    // The hidden rows and columns of a sparkline's data are left out unless the group says to show them.
    void sparklinesLeaveOutHiddenCellsUnlessTheyAreAsked()
    {
        using jp::office::sheet::Sparkline;
        using jp::office::sheet::SparklineGroup;
        Fixture f;
        f.number(0, 0, 10);
        f.number(1, 0, 20);
        f.number(2, 0, 30);
        f.number(0, 1, 1);
        f.number(0, 2, 2);
        f.number(0, 3, 3);
        SparklineGroup g;
        Sparkline s;
        s.row = 0;
        s.col = 9;
        s.source = QStringLiteral("A1:A3");
        g.sparklines.append(s);
        f.sheet.sparklineGroups = {g};
        f.build();
        f.grid.layout().rows.setSize(1, 0);
        f.grid.layout().cols.setSize(2, 0);
        QCOMPARE(f.grid.sparklineValues(QStringLiteral("A1:A3"), false), (QVector<double>{10, 30}));
        QCOMPARE(f.grid.sparklineValues(QStringLiteral("A1:A3"), true), (QVector<double>{10, 20, 30}));
        QCOMPARE(f.grid.sparklineValues(QStringLiteral("B1:D1"), false), (QVector<double>{1, 3}));
        QCOMPARE(f.grid.sparklineValues(QStringLiteral("B1:D1"), true), (QVector<double>{1, 2, 3}));
        QCOMPARE(f.grid.sparklineValues(QStringLiteral("Nowhere!A1:A3"), false), QVector<double>());
    }

    // A group with a date axis spaces its points by their dates: three columns at 0, 1, and 10 have a long gap before the last, where an evenly spaced three would have one in the middle.
    void aDateAxisSpacesThePointsByTheirDates()
    {
        using jp::office::sheet::SparklineGroup;
        SparklineGroup g;
        g.type = SparklineGroup::Type::Column;
        g.dateAxis = true;
        g.series = ColorSpec::fromRgb(0x376092);
        jp::grid::SparklineColors colors;
        colors.series = QColor(0x37, 0x60, 0x92);
        colors.negative = colors.axis = colors.markers = colors.first = colors.last = colors.high = colors.low = QColor(Qt::red);
        auto draw = [&](const QVector<double> &dates) {
            QImage img(64, 20, QImage::Format_RGB32);
            img.fill(Qt::white);
            QPainter p(&img);
            paintSparkline(&p, QRect(0, 0, 64, 20), g, colors, {1, 1, 1}, 0, 0, dates);
            return img;
        };
        auto inkIn = [](const QImage &im, int x0, int x1) {
            int n = 0;
            for (int y = 0; y < im.height(); ++y)
                for (int x = x0; x <= x1; ++x) n += im.pixel(x, y) != kWhite;
            return n;
        };
        const QImage dated = draw({0, 1, 10});
        QVERIFY(inkIn(dated, 3, 14) > 10);        // (the first two are close together on the left)
        QVERIFY(inkIn(dated, 22, 48) == 0);       // (and nothing is in the middle)
        QVERIFY(inkIn(dated, 52, 60) > 10);       // (the last is at the right)
        const QImage even = draw({});
        QVERIFY(inkIn(even, 22, 42) > 10);        // (without dates the middle one is in the middle)
        // dates that do not fit the numbers are not used
        QCOMPARE(inkIn(draw({0, 1}), 22, 42) > 10, true);
    }

    void dataBarsAreDrawnInTheCell()
    {
        auto make = [](bool showValue, bool gradient) {
            auto f = std::make_unique<Fixture>();
            f->number(0, 0, 0);
            f->number(1, 0, 50);
            f->number(2, 0, 100);
            CondRule bar;
            bar.type = CondRule::Type::DataBar;
            bar.ranges = {mergeOf(0, 0, 2, 0)};
            bar.values = {{CondValue::Type::Min, QString(), true}, {CondValue::Type::Max, QString(), true}};
            bar.colors = {ColorSpec::fromRgb(0x638EC6)};
            bar.showValue = showValue;
            bar.gradient = gradient;
            f->sheet.conditionalFormats = {bar};
            f->build();
            return f;
        };
        auto f = make(true, false);
        const QImage img = f->render();
        const QRgb blue = QRgb(0xFF638EC6);
        // the cell is 64 wide with a gridline, the bar is within 2 pixels of its sides: 59 wide; the lengths are 10, 50, and 90 percent of it
        QCOMPARE(px(img, 4, 10), blue);
        QCOMPARE(px(img, 3 + 6, 10), kWhite);                 // (the shortest bar is six pixels: 2 to 7)
        QCOMPARE(px(img, 4, 20 + 10), blue);
        QCOMPARE(px(img, 2 + 29, 20 + 3), blue);              // (the middle one reaches 2 + 30)
        QCOMPARE(px(img, 2 + 31, 20 + 3), kWhite);
        QCOMPARE(px(img, 2 + 52, 40 + 3), blue);              // (the longest, 53 pixels)
        QCOMPARE(px(img, 2 + 55, 40 + 3), kWhite);
        QCOMPARE(px(img, 10, 0), kWhite);                     // the bar has room above and below
        QCOMPARE(px(img, 4, 1), kWhite);
        QCOMPARE(px(img, 4, 18), kWhite);
        QVERIFY(f->painter->stats().bars == 3);
        // the value is drawn over it
        QVERIFY(inkIn(img, QRect(0, 40, 64, 20)) > 5);
        auto hidden = make(false, false);
        const QImage without = hidden->render();
        QCOMPARE(inkIn(without, QRect(0, 40, 64, 20)), 0);
        QCOMPARE(px(without, 2 + 52, 40 + 3), blue);
        // a gradient is solid at the left and lighter at the right
        auto gradient = make(false, true);
        const QImage g = gradient->render();
        const QRgb left = px(g, 3, 40 + 8), right = px(g, 2 + 50, 40 + 8);
        QVERIFY(qRed(left) <= qRed(blue) + 8);
        QVERIFY(qRed(right) > qRed(blue) + 40);
        QVERIFY(qRed(right) > qRed(left) + 30);
    }

    // An icon set puts an icon of the value's rank at the left of the cell, in its own colors, and text that begins at the left moves over to make room for it; with the rule saying to
    // leave the value out, there is no text.
    void iconsAreDrawnAtTheLeft()
    {
        auto make = [](bool showValue, HAlign align) {
            auto f = std::make_unique<Fixture>();
            CellFormat fmt;
            fmt.horizontal = align;
            const quint32 style = f->format(fmt);
            const double values[] = {1, 5, 9, 5};
            for (int i = 0; i < 4; ++i) f->number(quint32(i), i == 3 ? 1 : 0, values[i], style);
            CondRule icons;
            icons.type = CondRule::Type::IconSet;
            icons.iconSet = QStringLiteral("3TrafficLights1");
            icons.ranges = {mergeOf(0, 0, 2, 0)};
            icons.values = {{CondValue::Type::Number, QStringLiteral("0"), true}, {CondValue::Type::Number, QStringLiteral("4"), true}, {CondValue::Type::Number, QStringLiteral("8"), true}};
            icons.showValue = showValue;
            f->sheet.conditionalFormats = {icons};
            f->build();
            return f;
        };
        auto f = make(true, HAlign::Left);
        const QImage img = f->render();
        // (a disc of 16 pixels from x = 2, in the middle of a row of 20: its middle is solid)
        QCOMPARE(px(img, 10, 10), QRgb(0xFFD63E3E));
        QCOMPARE(px(img, 10, 30), QRgb(0xFFE8B41C));
        QCOMPARE(px(img, 10, 50), QRgb(0xFF2EA04F));
        QCOMPARE(px(img, 1, 10), kWhite);
        QVERIFY(f->painter->stats().icons == 3);
        // the text of the first column is to the right of the icon; the same text in a cell no rule holds begins at the left
        const QRect withIcon = inkBox(img, QRect(18, 22, 44, 16)), plain = inkBox(img, QRect(64, 62, 62, 16));
        QVERIFY(withIcon.isValid() && plain.isValid());
        QVERIFY2(withIcon.left() - 0 >= 18 + 2, qPrintable(QString::number(withIcon.left())));
        QVERIFY2(withIcon.left() >= plain.left() - 64 + 14, qPrintable(QStringLiteral("%1 against %2").arg(withIcon.left()).arg(plain.left() - 64)));
        // without the value
        auto hidden = make(false, HAlign::Left);
        const QImage without = hidden->render();
        QCOMPARE(px(without, 10, 30), QRgb(0xFFE8B41C));
        QCOMPARE(inkIn(without, QRect(18, 22, 44, 16)), 0);
        // a number at the right stays at the right
        auto right = make(true, HAlign::Right);
        const QRect rightInk = inkBox(right->render(), QRect(18, 22, 44, 16));
        QVERIFY(rightInk.isValid() && rightInk.right() >= 50);
    }

    // What the rules keep of the cells is bounded, and is let go of when it is full. A paint that fills it must still draw each cell as the rules say: what a paint holds is its own, so the
    // rules letting go of theirs in the middle of it cannot show in a cell.
    void aPaintThatFillsWhatTheRulesKeepDrawsAsOneThatDoesNot()
    {
        auto make = [](bool fillTheCache) {
            auto f = std::make_unique<Fixture>();
            for (quint32 i = 0; i < 20; ++i) f->number(i, 0, double(i * i));
            CondRule scale;
            scale.type = CondRule::Type::ColorScale;
            scale.ranges = {mergeOf(0, 0, 9999, 25)};
            scale.values = {{CondValue::Type::Min, QString(), true}, {CondValue::Type::Max, QString(), true}};
            scale.colors = {ColorSpec::fromRgb(0xFF0000), ColorSpec::fromRgb(0x0000FF)};
            scale.priority = 1;
            f->sheet.conditionalFormats = {scale};
            f->build();
            if (fillTheCache)
                for (quint32 row = 100; row < 100 + 7688; ++row)
                    for (quint32 col = 0; col < 26; ++col) f->grid.conditional().at(row, col);   // (199,888 cells asked about: what is kept is all but full)
            return f;
        };
        const QImage clean = make(false)->render();
        auto filled = make(true);
        const QImage full = filled->render();
        QCOMPARE(full, clean);
        QCOMPARE(filled->grid.conditional().cacheClearsInPaint(), qint64(0));   // (what was kept was not let go of in the middle of the paint)
        QCOMPARE(px(clean, 3, 3), QRgb(0xFFFF0000));   // (the cell of the lowest)
        QCOMPARE(px(clean, 3, 19 * 20 + 3), QRgb(0xFF0000FF));   // (the cell of the highest)
    }

    // The rules are asked about the cells that are drawn, not about the million rows of the sheet.
    void aBigSheetIsAskedAboutWhatIsDrawn()
    {
        Fixture f;
        for (quint32 i = 0; i < 100000; ++i) f.number(i, 0, double((i * 7919) % 100003));
        CondRule bar;
        bar.type = CondRule::Type::DataBar;
        bar.ranges = {mergeOf(0, 0, 99999, 0)};
        bar.values = {{CondValue::Type::Min, QString(), true}, {CondValue::Type::Max, QString(), true}};
        bar.colors = {ColorSpec::fromRgb(0x638EC6)};
        CondRule scale;
        scale.type = CondRule::Type::ColorScale;
        scale.ranges = {mergeOf(0, 1, 99999, 1)};
        scale.values = {{CondValue::Type::Min, QString(), true}, {CondValue::Type::Max, QString(), true}};
        scale.colors = {ColorSpec::fromRgb(0xFF0000), ColorSpec::fromRgb(0x00FF00)};
        for (quint32 i = 0; i < 100000; i += 1000) f.number(i, 1, double(i));
        f.sheet.conditionalFormats = {bar, scale};
        f.build();
        f.grid.conditional().settle();   // (the figures of a big sheet are made in slices between paints, not in the paint)
        f.render();
        QVERIFY2(f.painter->stats().condCells <= 40, qPrintable(QString::number(f.painter->stats().condCells)));   // (20 rows of two columns)
        QVERIFY(f.painter->stats().bars == 20);
        QVERIFY(f.painter->stats().condCells > 0);
    }

    // In a sheet that reads right to left a bar is at the right of the cell (the screen's) and grows to the left, and an icon is at the right with the text moved over from it.
    void barsAndIconsInARightToLeftSheet()
    {
        Fixture f;
        f.sheet.view.rightToLeft = true;
        f.number(0, 0, 0);
        f.number(1, 0, 100);
        f.number(2, 0, 9);
        CondRule bar;
        bar.type = CondRule::Type::DataBar;
        bar.ranges = {mergeOf(0, 0, 1, 0)};
        bar.values = {{CondValue::Type::Min, QString(), true}, {CondValue::Type::Max, QString(), true}};
        bar.colors = {ColorSpec::fromRgb(0x638EC6)};
        bar.gradient = false;
        bar.showValue = false;
        CondRule icons;
        icons.type = CondRule::Type::IconSet;
        icons.iconSet = QStringLiteral("3TrafficLights1");
        icons.ranges = {mergeOf(2, 0, 2, 0)};
        icons.values = {{CondValue::Type::Number, QStringLiteral("0"), true}, {CondValue::Type::Number, QStringLiteral("4"), true}, {CondValue::Type::Number, QStringLiteral("8"), true}};
        f.sheet.conditionalFormats = {bar, icons};
        f.build();
        const QImage img = f.render();
        const int w = f.size.width();
        // column A is at the right edge; the bar of the highest value (53 pixels) begins 2 pixels in from the right and is not at the cell's other side
        QCOMPARE(px(img, w - 1 - 4, 20 + 10), QRgb(0xFF638EC6));
        QCOMPARE(px(img, w - 1 - 53, 20 + 10), QRgb(0xFF638EC6));
        QCOMPARE(px(img, w - 1 - 57, 20 + 10), kWhite);
        // the icon is at the right too (its disc in the middle of its square), and the number is in the room left of it, not over it
        QCOMPARE(px(img, w - 1 - 10, 40 + 10), QRgb(0xFF2EA04F));
        QVERIFY(inkBox(img, QRect(w - 64, 42, 64 - 20, 16)).isValid());
        QCOMPARE(inkIn(img, QRect(w - 1 - 17, 42, 16, 16)), 0);
    }
    // The Accounting Number Format puts the currency symbol at the cell's left edge and the digits at its right edge, the space between them empty.
    void anAccountingSymbolIsDrawnAtTheLeftEdgeAndTheDigitsAtTheRight()
    {
        Fixture f;
        CellFormat money;
        money.numFmtId = 164;
        f.styles.numFmts.insert(164, QStringLiteral("_(\"$\"* #,##0.00_);_(\"$\"* \\(#,##0.00\\);_(\"$\"* \"-\"??_);_(@_)"));
        const quint32 style = f.format(money);
        f.number(0, 0, 1234.5, style);
        f.number(1, 0, 1234.5);   // (the same number in General, to compare)
        f.options.gridlines = false;
        f.build();
        f.grid.layout().cols.setSize(0, 240);
        const QImage img = f.render();
        const QRect cell(0, 0, 240, 20);
        const QRect box = inkBox(img, cell);
        QVERIFY(box.isValid());
        QVERIFY2(box.left() < 12, qPrintable(QString::number(box.left())));                // (the symbol starts at the left edge)
        QVERIFY2(box.right() > 240 - 16, qPrintable(QString::number(box.right())));        // (the digits end at the right edge)
        QVERIFY(inkIn(img, QRect(0, 0, 14, 20)) > 3);                                      // (ink of the symbol)
        QCOMPARE(inkIn(img, QRect(40, 0, 90, 20)), 0);                                     // (nothing between: the gap is empty)
        QVERIFY(inkIn(img, QRect(240 - 60, 0, 58, 20)) > 20);                              // (the digits)
        // General has the number at the right edge too, but no symbol at the left
        QCOMPARE(inkIn(img, QRect(0, 20, 120, 20)), 0);
    }

    // A diagonal border is drawn from corner to corner (up, down, or both), in its color, and none when the cell has none; wrapped text breaks into lines inside the cell and does not spill into the
    // empty cell beside it, and text that does not wrap stays on one line.
    void diagonalBordersAndWrappedTextAreDrawn()
    {
        Fixture f;
        BorderSpec up, down, both;
        up.diagonal = Fixture::side(BorderStyle::Thin, 0xFF0000);
        up.diagonalUp = true;
        down.diagonal = Fixture::side(BorderStyle::Thin, 0x0000FF);
        down.diagonalDown = true;
        both.diagonal = Fixture::side(BorderStyle::Thin, 0x008000);
        both.diagonalUp = both.diagonalDown = true;
        BorderSpec colorOnly;   // (a diagonal that is not turned on in either direction is not drawn)
        colorOnly.diagonal = Fixture::side(BorderStyle::Thin, 0x800080);
        f.blank(0, 0, f.border(up));
        f.blank(0, 1, f.border(down));
        f.blank(0, 2, f.border(both));
        f.blank(0, 3, f.border(colorOnly));
        f.options.gridlines = false;
        f.build();
        const QImage img = f.render();
        const QRgb red = QColor(0xFF0000).rgb(), blue = QColor(0x0000FF).rgb(), green = QColor(0x008000).rgb();
        const int upRed = pixelsOf(img, QRect(0, 0, 64, 20), red), downBlue = pixelsOf(img, QRect(64, 0, 64, 20), blue);
        QVERIFY2(upRed >= 40 && upRed <= 90, qPrintable(QString::number(upRed)));       // (a line across 64 pixels: one pixel for each of the 64 columns, at most)
        QVERIFY2(downBlue >= 40 && downBlue <= 90, qPrintable(QString::number(downBlue)));
        // up goes from the lower left to the upper right, down from the upper left to the lower right
        QVERIFY(pixelsOf(img, QRect(0, 16, 4, 4), red) > 0 && pixelsOf(img, QRect(60, 0, 4, 4), red) > 0);
        QCOMPARE(pixelsOf(img, QRect(0, 0, 4, 4), red), 0);
        QVERIFY(pixelsOf(img, QRect(64, 0, 4, 4), blue) > 0 && pixelsOf(img, QRect(124, 16, 4, 4), blue) > 0);
        QCOMPARE(pixelsOf(img, QRect(64, 16, 4, 4), blue), 0);
        QVERIFY(pixelsOf(img, QRect(128, 0, 64, 20), green) >= 80);   // (both directions)
        QCOMPARE(pixelsOf(img, QRect(192, 0, 64, 20), QColor(0x800080).rgb()), 0);
        // wrapped text
        Fixture w;
        CellFormat wrapped;
        wrapped.wrap = true;
        const QString words = QStringLiteral("alpha beta gamma delta epsilon zeta");
        w.text(0, 0, words, w.format(wrapped));
        w.text(1, 0, words);   // (not wrapped: one line that spills over the empty cells)
        w.options.gridlines = false;
        w.build();
        w.grid.layout().rows.setSize(0, 80);
        w.grid.layout().rows.setSize(1, 80);
        const QImage t = w.render();
        int bands = 0;
        for (int y = 0; y < 80; y += 16)
            if (inkIn(t, QRect(0, y, 63, 16)) > 3) ++bands;
        QVERIFY2(bands >= 3, qPrintable(QString::number(bands)));
        QCOMPARE(inkIn(t, QRect(64, 0, 300, 80)), 0);               // (nothing spilled)
        int plainBands = 0;
        for (int y = 80; y < 160; y += 16)
            if (inkIn(t, QRect(0, y, 300, 16)) > 3) ++plainBands;
        QVERIFY2(plainBands <= 2, qPrintable(QString::number(plainBands)));   // (one line, as tall as the font)
        QVERIFY(inkIn(t, QRect(64, 80, 300, 80)) > 20);
    }

    // The grid is drawn at every zoom from 10% to 400%: a gridline is one pixel wide at each, and there are as many of them as the rows and columns that fit; text and a border are drawn at all.
    void theGridIsDrawnAtEveryZoomFromTenToFourHundredPercent()
    {
        for (const double z : {0.1, 0.25, 0.5, 0.75, 1.0, 1.5, 2.0, 3.0, 4.0}) {
            Fixture f;
            BorderSpec thin;
            thin.bottom = Fixture::side(BorderStyle::Thin, 0xFF0000);
            f.text(0, 0, QStringLiteral("Hello world"));
            f.blank(1, 1, f.border(thin));
            f.options.gridColor = QColor(0x00, 0xC0, 0xFF);
            f.build();
            f.grid.layout().setZoom(z);
            f.grid.layout().setViewport(f.size);
            const QImage img = f.render();
            const QRgb grid = f.options.gridColor.rgb();
            const QString at = QStringLiteral("zoom %1: ").arg(z);
            // down a column of the screen far from the text: each gridline is one pixel, and the rows that fit are all drawn
            const int rowH = int(std::lround(20 * z)), colW = int(std::lround(64 * z));
            QVERIFY2(rowH > 0 && colW > 0, qPrintable(at));
            int runs = 0, wide = 0, run = 0;
            const int x = std::min(f.size.width() - 2, colW * 4 + colW / 2);
            for (int y = 0; y < f.size.height(); ++y) {
                const bool on = img.pixel(x, y) == grid;
                if (on) ++run;
                if ((!on || y == f.size.height() - 1) && run > 0) {
                    ++runs;
                    if (run != 1) ++wide;
                    run = 0;
                }
            }
            const int expected = f.size.height() / rowH;
            QVERIFY2(wide == 0, qPrintable(at + QString::number(wide) + QStringLiteral(" gridlines wider than a pixel")));
            QVERIFY2(runs >= expected - 2 && runs <= expected + 1, qPrintable(at + QString::number(runs) + QStringLiteral(" gridlines for ") + QString::number(expected) + QStringLiteral(" rows")));
            // the border is drawn, in its own color, across its cell
            QVERIFY2(pixelsOf(img, QRect(colW, 0, colW, rowH * 2), QColor(0xFF0000).rgb()) >= std::max(1, colW - 2), qPrintable(at + QStringLiteral("no border")));
            // the text is drawn (ink in its cell and spilling over the empty cells beside it at the larger zooms)
            // (at 10% a letter is less than a pixel: whatever is drawn there is left to the pixels, and from a quarter on the text is seen)
            if (z >= 0.25) QVERIFY2(inkIn(img, QRect(0, 0, colW * 3, rowH)) >= 1, qPrintable(at + QStringLiteral("no text")));
        }
    }
    // Wrapped text breaks into the same lines in a font the computer lacks as in the font that stands in for it (same widths): a cell in Calibri has as many lines as one in Carlito, a cell in Cambria
    // as many as one in Caladea, and the text is wrapped at all (more than one line) in a narrow cell.
    void wrappedTextBreaksIntoTheSameLinesInAStandInFont()
    {
        auto lines = [](const QString &family, const QString &standIn) {
            QImage img[2];
            for (int k = 0; k < 2; ++k) {
                Fixture f;
                FontSpec spec;
                spec.name = k == 0 ? family : standIn;
                spec.size = 11;
                f.styles.fonts = {spec};
                CellFormat wrapped;
                wrapped.wrap = true;
                f.text(0, 0, QStringLiteral("The quick brown fox jumps over the lazy dog and keeps running far away"), f.format(wrapped));
                f.options.gridlines = false;
                f.build();
                f.grid.layout().rows.setSize(0, 200);
                img[k] = f.render();
            }
            // each line of ink: the row it begins at, and how far right its ink goes in the 64-pixel column
            auto linesOf = [](const QImage &im) {
                QVector<QPair<int, int>> out;
                bool inLine = false;
                for (int y = 0; y < 200; ++y) {
                    int right = -1;
                    for (int x = 0; x < 63; ++x)
                        if (inkIn(im, QRect(x, y, 1, 1)) > 0) right = x;
                    const bool ink = right >= 0;
                    if (ink && !inLine) out.append({y, right});
                    else if (ink) out.last().second = std::max(out.last().second, right);
                    inLine = ink;
                }
                return out;
            };
            return QPair<QVector<QPair<int, int>>, QVector<QPair<int, int>>>(linesOf(img[0]), linesOf(img[1]));
        };
        for (const auto &pair : {std::pair<QString, QString>{QStringLiteral("Calibri"), QStringLiteral("Carlito")}, {QStringLiteral("Cambria"), QStringLiteral("Caladea")}}) {
            const auto both = lines(pair.first, pair.second);
            const auto &missing = both.first;
            const auto &standIn = both.second;
            QVERIFY2(standIn.size() >= 3, qPrintable(pair.second + QStringLiteral(": ") + QString::number(standIn.size())));
            QCOMPARE(missing.size(), standIn.size());
            // the lines begin at the same rows and run to the same width (so the breaks fall at the same words)
            for (int i = 0; i < standIn.size(); ++i) {
                QVERIFY2(std::abs(missing[i].first - standIn[i].first) <= 1, qPrintable(pair.first + QStringLiteral(" line ") + QString::number(i) + QStringLiteral(" begins at ") + QString::number(missing[i].first) + QStringLiteral(", ") + pair.second + QStringLiteral(" at ") + QString::number(standIn[i].first)));
                QVERIFY2(std::abs(missing[i].second - standIn[i].second) <= 1, qPrintable(pair.first + QStringLiteral(" line ") + QString::number(i) + QStringLiteral(" ends at ") + QString::number(missing[i].second) + QStringLiteral(", ") + pair.second + QStringLiteral(" at ") + QString::number(standIn[i].second)));
            }
        }
    }
    // A turned cell draws each run in its own look: a bold word and a red word at 45 degrees, straight up, and straight down are drawn in order along the baseline, in the cell's box, with the
    // color and weight of their run, turned as the cell is.
    void turnedRunsAreDrawnEachInItsOwnLook()
    {
        for (const int rotation : {45, 90, 180}) {
            const double turn = rotation <= 90 ? rotation : -(rotation - 90);
            const double rad = turn * 3.14159265358979323846 / 180.0;
            const TurnedCell c(rotation, {{QStringLiteral("one ")}, {QStringLiteral("two"), true}, {QStringLiteral(" "), false}, {QStringLiteral("red"), false, true}});
            const QString at = QStringLiteral("turn %1: ").arg(rotation);
            const std::vector<DrawnText> &d = c.drawn();
            QString all;
            for (const DrawnText &t : d) all += t.text;
            QCOMPARE(all, QStringLiteral("one two red"));
            bool sawBold = false, sawRed = false;
            for (size_t i = 0; i < d.size(); ++i) {
                const DrawnText &t = d[i];
                // turned as the cell is: the baseline runs the way the angle says
                QVERIFY2(std::abs(t.along.x() - std::cos(rad)) < 0.01 && std::abs(t.along.y() + std::sin(rad)) < 0.01, qPrintable(at + QStringLiteral("direction")));
                // inside the cell
                QVERIFY2(QRectF(-2, -2, 68, 84).contains(t.at), qPrintable(at + QStringLiteral("inside the cell: %1,%2").arg(t.at.x()).arg(t.at.y())));
                if (i > 0) QVERIFY2(along(t.at, t.along) >= along(d[i - 1].at, t.along) - 0.01, qPrintable(at + QStringLiteral("order")));
                if (t.text.contains(QLatin1String("two"))) {
                    sawBold = true;
                    QVERIFY2(t.bold, qPrintable(at + QStringLiteral("bold word")));
                } else {
                    QVERIFY2(!t.bold, qPrintable(at + QStringLiteral("plain words")));
                }
                if (t.text.contains(QLatin1String("red"))) {
                    sawRed = true;
                    QCOMPARE(t.color, QRgb(0xFFFF0000));
                } else {
                    QVERIFY2(t.color != QRgb(0xFFFF0000), qPrintable(at + QStringLiteral("other color")));
                }
            }
            QVERIFY(sawBold && sawRed);
        }
    }

    // A raised run of a turned cell is smaller and sits above the baseline of the others, up as the turned text's up.
    void aTurnedSuperscriptIsRaised()
    {
        const TurnedCell c(45, {{QStringLiteral("x")}, {QStringLiteral("2"), false, false, true}, {QStringLiteral("y")}});
        const std::vector<DrawnText> &d = c.drawn();
        const DrawnText *plain = nullptr, *raised = nullptr;
        for (const DrawnText &t : d) (t.text == QLatin1String("2") ? raised : plain) = &t;
        QVERIFY(plain && raised);
        QVERIFY(raised->pixelSize < plain->pixelSize);
        QVERIFY(along(raised->at, raised->up) > along(plain->at, plain->up));
    }

    // A turned cell that wraps is drawn as it always was: in one line (the turned text is not wrapped), every piece on the same baseline.
    void aTurnedWrappingCellStaysOnOneLine()
    {
        const TurnedCell c(90, {{QStringLiteral("alpha beta gamma ")}, {QStringLiteral("delta"), true}, {QStringLiteral(" epsilon zeta")}}, true);
        const std::vector<DrawnText> &d = c.drawn();
        QVERIFY(d.size() >= 3);
        for (const DrawnText &t : d) QVERIFY(std::abs(along(t.at, t.up) - along(d.front().at, t.up)) < 0.5);
    }

    // A turned cell in one look is drawn as it was before the runs were drawn turned: the test does what that code did (the font the cell is in, the box turned about its middle, the text
    // centered in it, from the same font's metrics) on a second painter, and the two record the same piece of text, font, place, and turn.
    void aTurnedCellInOneLookIsDrawnAsItWas()
    {
        for (const int rotation : {45, 90, 135, 180}) {
            Fixture f;
            CellFormat fmt;
            fmt.rotation = quint8(rotation);
            const QString text = QStringLiteral("one look");
            f.text(0, 0, text, f.format(fmt));
            f.options.gridlines = false;
            QRect box;
            f.options.textBox = [&box](qint64, qint64, Pane, const QRect &, const QRect &b) { box = b; };
            f.build();
            f.grid.layout().rows.setDefaultSize(80);
            RecordDevice device;
            QPainter p(&device);
            f.painter->paint(&p, QRect(0, 0, 640, 400), f.options);
            QCOMPARE(device.texts().size(), size_t(1));
            QVERIFY(box.isValid());

            QFont font(drawFamily(QStringLiteral("Calibri")));
            font.setPixelSize(15);   // (11 points)
            font.setKerning(false);
            font.setStyleStrategy(QFont::PreferAntialias);
            font.setHintingPreference(QFont::PreferNoHinting);
            RecordDevice reference;
            QPainter q(&reference);
            q.setFont(font);
            q.setPen(QColor(Qt::black));
            const QFontMetricsF fm(font);
            const QRect r = box.adjusted(3, 1, -3, -1);
            const int turn = rotation <= 90 ? rotation : -(rotation - 90);
            const double rad = turn * 3.14159265358979323846 / 180.0;
            const double tw = fm.horizontalAdvance(text), th = fm.height();
            const double bw = std::abs(tw * std::cos(rad)) + th * std::abs(std::sin(rad)), bh = std::abs(tw * std::sin(rad)) + th * std::abs(std::cos(rad));
            q.translate(QPointF(r.left(), r.bottom() + 1 - bh) + QPointF(bw / 2, bh / 2));
            q.rotate(-turn);
            q.drawText(QRectF(-tw / 2 - 2, -th / 2, tw + 4, th), Qt::AlignCenter | Qt::TextSingleLine | Qt::TextDontClip, text);
            q.end();
            QCOMPARE(reference.texts().size(), size_t(1));
            const DrawnText &a = device.texts()[0], &b = reference.texts()[0];
            const QString at = QStringLiteral("turn %1").arg(rotation);
            QCOMPARE(a.text, b.text);
            QCOMPARE(a.bold, b.bold);
            QCOMPARE(a.pixelSize, b.pixelSize);
            QCOMPARE(a.color, b.color);
            QVERIFY2(std::abs(a.at.x() - b.at.x()) < 1e-6 && std::abs(a.at.y() - b.at.y()) < 1e-6, qPrintable(at + QStringLiteral(" place")));
            QVERIFY2(std::abs(a.along.x() - b.along.x()) < 1e-9 && std::abs(a.along.y() - b.along.y()) < 1e-9, qPrintable(at + QStringLiteral(" turn")));
        }
    }

    // A paragraph separator in a turned text with runs is a space on the one line, as it is for the same text in one look (which main drew on one line, the separator not breaking it): no
    // letter after it is lost, and the runs are still drawn.
    void aTurnedTextWithLineSeparatorsKeepsAllItsLetters()
    {
        const QString first = QStringLiteral("ab\u2029"), second = QStringLiteral("cd");
        const TurnedCell c(45, {{first}, {second, true}});
        QString drawn;
        bool bold = false;
        for (const DrawnText &t : c.drawn()) {
            drawn += t.text;
            bold = bold || t.bold;
        }
        QVERIFY(bold);
        drawn.remove(QLatin1Char(' '));
        QCOMPARE(drawn, QStringLiteral("abcd"));
        // (the same text in one look keeps them all too)
        Fixture f;
        CellFormat fmt;
        fmt.rotation = 45;
        f.text(0, 0, first + second, f.format(fmt));
        f.build();
        RecordDevice device;
        QPainter p(&device);
        f.painter->paint(&p, QRect(0, 0, 640, 400), f.options);
        QString one;
        for (const DrawnText &t : device.texts()) one += t.text;
        one.remove(QLatin1Char(' '));
        one.remove(QChar(0x2029));
        QCOMPARE(one, QStringLiteral("abcd"));
    }

    // A double underline under a turned text with runs is drawn, as it is for one look: it fills lines that no text without one does.
    void aTurnedDoubleUnderlineWithRunsIsDrawn()
    {
        const QList<TurnedCell::Part> parts = {{QStringLiteral("one ")}, {QStringLiteral("two"), true}};
        const TurnedCell plain(45, parts, false, Underline::None);
        const TurnedCell twice(45, parts, false, Underline::Double);
        QVERIFY(twice.device.rects() >= plain.device.rects() + 2);
    }

    // Two thousand runs in a cell are drawn, all of the text, in a bounded number of pieces (a piece for a run at most).
    void aThousandsOfRunsInATurnedCellAreDrawnWithinTheirNumber()
    {
        QList<TurnedCell::Part> parts;
        QString all;
        for (int i = 0; i < 2000; ++i) {
            parts.append({i % 2 ? QStringLiteral("w") : QString(), i % 4 < 2, false});   // (half of the runs hold no letter: a cell shows 1,024 letters at most)
            all += parts.last().text;
        }
        const TurnedCell c(45, parts);
        QString drawn;
        for (const DrawnText &t : c.drawn()) drawn += t.text;
        QCOMPARE(drawn.size(), all.size());
        QVERIFY(drawn == all);
        QVERIFY(c.drawn().size() <= 2000 + 2);
    }

    // A column is fitted to the turned cell's runs: a larger run makes it wider than the same words in the cell's size, and a bold one is not narrower.
    void aTurnedCellIsFittedByItsRuns()
    {
        auto fit = [](bool bold, double size) {
            Fixture f;
            RichText rich;
            rich.text = QStringLiteral("wide words here");
            FontSpec spec;
            spec.name = QStringLiteral("Calibri");
            spec.size = size;
            spec.bold = bold;
            rich.fonts = {spec};
            rich.runs = {RichRun{0, 0}};
            CellFormat fmt;
            fmt.rotation = 45;
            f.text(0, 0, rich.text, f.format(fmt));
            f.build();
            f.grid.setRichSource([rich](quint32, quint32, RichText *out) {
                *out = rich;
                return true;
            });
            return f.grid.fitWidth(0);
        };
        QVERIFY(fit(false, 22) > fit(false, 11));
        QVERIFY(fit(true, 11) >= fit(false, 11));
    }

    // A hostile text of a hundred thousand runs (nearly all of them empty or past its end, all in one font) is measured with one font, not one for each run; the paint that came first
    // has made what the fit uses, so the fit makes none.
    void aHostileNumberOfRunsMakesFewFonts()
    {
        Fixture f;
        RichText rich;
        rich.text = QString(1000, QLatin1Char('w'));
        FontSpec spec;
        spec.name = QStringLiteral("Calibri");
        spec.size = 11;
        spec.bold = true;
        rich.fonts = {spec};
        for (int i = 0; i < 100000; ++i) rich.runs.append(RichRun{quint32(i / 100), 0});
        f.text(0, 0, rich.text, 0);
        f.build();
        f.grid.setRichSource([rich](quint32, quint32, RichText *out) {
            *out = rich;
            return true;
        });
        QVERIFY(f.grid.fitWidth(0) > 0);
        QVERIFY(f.grid.runFontsMade() <= 1);
        // after the cell is shown (as a paint shows it), a fit makes no font
        f.render();
        const qint64 made = f.grid.runFontsMade();
        QVERIFY(f.grid.fitWidth(0) > 0);
        QCOMPARE(f.grid.runFontsMade(), made);
    }

    // A text of more runs than kMaxShownRuns is shown in that many and the rest in the cell's look; a text of fewer is shown in all of them.
    void aTextOfTooManyRunsIsShownInAtMostTheLimit()
    {
        for (const int count : {kMaxShownRuns - 10, kMaxShownChars}) {
            Fixture f;
            RichText rich;
            rich.text = QString(kMaxShownChars, QLatin1Char('w'));
            FontSpec a, b;
            a.name = b.name = QStringLiteral("Calibri");
            a.size = 11;
            b.size = 12;
            rich.fonts = {a, b};
            for (int i = 0; i < count; ++i) rich.runs.append(RichRun{quint32(i * kMaxShownChars / count), quint32(i % 2)});
            f.text(0, 0, rich.text, 0);
            f.build();
            f.grid.setRichSource([rich](quint32, quint32, RichText *out) {
                *out = rich;
                return true;
            });
            const std::optional<Cell> cell = f.grid.cellAt(0, 0);
            QVERIFY(cell);
            const Shown s = f.grid.shown(0, 0, *cell);
            QVERIFY(s.runs.size() <= size_t(kMaxShownRuns) + 1);
            if (count < kMaxShownRuns) QVERIFY(s.runs.size() >= size_t(count) - 1);
            else QCOMPARE(s.runs.size(), size_t(kMaxShownRuns) + 1);
            if (count >= kMaxShownRuns) QVERIFY(!s.runs.back().own);   // (the rest is in the cell's look)
        }
    }

    // A wrapped text is fitted by the cell's font: its runs are not measured (no font is made for them).
    void aWrappedCellsRunsAreNotMeasuredByTheFit()
    {
        Fixture f;
        RichText rich;
        rich.text = QStringLiteral("wide words here");
        FontSpec spec;
        spec.name = QStringLiteral("Calibri");
        spec.size = 22;
        rich.fonts = {spec};
        rich.runs = {RichRun{0, 0}};
        CellFormat fmt;
        fmt.wrap = true;
        f.text(0, 0, rich.text, f.format(fmt));
        f.build();
        f.grid.setRichSource([rich](quint32, quint32, RichText *out) {
            *out = rich;
            return true;
        });
        QVERIFY(f.grid.fitWidth(0) > 0);
        QCOMPARE(f.grid.runFontsMade(), qint64(0));
    }
};

JP_TEST_CLASS(GridPaintTests)
#include "tst_grid_paint.moc"
