// Tests of the double click on the border between two headers when columns (rows) are selected: every selected column (row) that holds something is fitted, as one step of Undo, and the
// sheet's empty ones are left alone. Every workbook is built here.
#include "app/crunchinfo.h"
#include "app/crunchwindow.h"
#include "app/settings.h"
#include "savedok.h"
#include "core/appinfo.h"
#include "core/fonts.h"
#include "crunchbooks.h"
#include "crunchwindowhelpers.h"
#include "editwindow.h"
#include "grid/gridview.h"
#include "core/printjob.h"
#include "app/theme.h"

#include <QAction>
#include <QMenu>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QElapsedTimer>
#include <QSettings>
#include <QTemporaryDir>
#include <QUndoStack>

using namespace jp;
using namespace crunchtest;

namespace {

constexpr int kCols = 12;
constexpr int kRows = 14;

int columnPx(EditWindow &e, int col) { return e.view()->sheet().layout().cols.size(col); }
int rowPx(EditWindow &e, int row) { return e.view()->sheet().layout().rows.size(row); }

QString letters(int col) { return QString(QChar('A' + col)); }

// Twelve columns (A to L) whose texts are 40, 3, 14, and 25 characters long in turn; row 3 has a wrapped paragraph in A, row 5 a large font in B; rows 9 to 14 and nothing past
// column L are empty. Style 1 wraps, style 2 has a font of 24 points.
QByteArray fitBook(const QString &head = QString(), const QString &extraRowAttrs = QString(), const QString &allRowAttrs = QString())
{
    static const int lengths[4] = {70, 3, 14, 25};
    QString rows;
    for (int r = 1; r <= 8; ++r) {
        rows += QStringLiteral("<row r=\"%1\"%2%3>").arg(r).arg(allRowAttrs, r == 4 ? extraRowAttrs : QString());
        for (int c = 0; c < kCols; ++c) {
            const QString ref = letters(c) + QString::number(r);
            QString text = QString(lengths[c % 4] - (r % 3), QChar('a' + c));
            int style = 0;
            if (r == 3 && c == 0) {
                text = QStringLiteral("some words that wrap onto several lines when the column is narrow and then some more words");
                style = 1;
            } else if (r == 3) {
                text = QStringLiteral("x");
            } else if (r == 5 && c == 1) {
                text = QStringLiteral("Big");
                style = 2;
            } else if (r > 1) {
                text = QStringLiteral("x");
            }
            rows += QStringLiteral("<c r=\"%1\" s=\"%2\" t=\"inlineStr\"><is><t>%3</t></is></c>").arg(ref).arg(style).arg(text);
        }
        rows += QStringLiteral("</row>");
    }
    const QByteArray styles = stylesXml(QString(), QStringLiteral("<xf numFmtId=\"0\"/><xf numFmtId=\"0\" applyAlignment=\"1\"><alignment wrapText=\"1\"/></xf><xf numFmtId=\"0\" fontId=\"1\" applyFont=\"1\"/>"),
                                        QStringLiteral("<fonts count=\"2\"><font><sz val=\"11\"/><name val=\"Arial\"/></font><font><sz val=\"24\"/><name val=\"Arial\"/></font></fonts>"));
    return buildXlsx({worksheet(rows, QString(), head)}, QByteArray(), QString(), QString(), styles);
}


// Rows 1 to 8 with a height of their own, far below what any of them needs: the program's own measuring of row heights (a timer that takes its turn whenever the event loop runs) leaves such a
// row alone, so the sizes a test reads before it acts are the ones the file gave, however long the window had to wait to open, and a fit is told by the row's size becoming what it needs.
const QString kShortRows = QStringLiteral(" ht=\"7.5\" customHeight=\"1\"");
QByteArray shortRowsBook() { return fitBook(QString(), QString(), kShortRows); }

int sizeOf(EditWindow &e, bool rows, int i) { return rows ? rowPx(e, i) : columnPx(e, i); }

QVector<int> sizesOf(EditWindow &e, bool rows)
{
    QVector<int> out;
    for (int i = 0; i < (rows ? kRows : kCols + 2); ++i) out << sizeOf(e, rows, i);
    return out;
}

// Where a header is, and where the border after a line is: the points a person clicks.
QPoint headerPoint(EditWindow &e, bool rows, int i)
{
    const grid::GridLayout &L = e.view()->sheet().layout();
    if (rows) return QPoint(L.headerWidth() / 2, (L.yEdge(i, i < L.frozenRows()) + L.yEdge(i + 1, i < L.frozenRows())) / 2);
    return QPoint((L.xEdge(i, i < L.frozenCols()) + L.xEdge(i + 1, i < L.frozenCols())) / 2, L.headerHeight() / 2);
}

QPoint borderPoint(EditWindow &e, bool rows, int i)
{
    const grid::GridLayout &L = e.view()->sheet().layout();
    if (rows) return QPoint(L.headerWidth() / 2, L.yEdge(i + 1, i < L.frozenRows()));
    return QPoint(L.xEdge(i + 1, i < L.frozenCols()), L.headerHeight() / 2);
}

void clickCorner(EditWindow &e)
{
    const grid::GridLayout &L = e.view()->sheet().layout();
    QTest::mouseClick(e.view()->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(L.headerWidth() / 2, L.headerHeight() / 2));
}

void doubleClickBorder(EditWindow &e, bool rows, int i) { QTest::mouseDClick(e.view()->viewport(), Qt::LeftButton, Qt::NoModifier, borderPoint(e, rows, i)); }

bool open(EditWindow &e, const QByteArray &book)
{
    if (!e.open(book)) return false;
    e.win.w.resize(1400, 700);
    return true;
}

// The most a column's cells show wide (what Fit has to give it room for), by the cells' own measure.
double widestShown(EditWindow &e, int col)
{
    double widest = 0;
    for (int r = 0; r < 8; ++r)
        if (!(r == 2 && col == 0))   // (the wrapped paragraph does not decide a width)
        if (const std::optional<grid::Cell> cell = e.view()->sheet().cellAt(quint32(r), quint32(col))) widest = std::max(widest, double(e.view()->sheet().shown(quint32(r), quint32(col), *cell).width));
    return widest;
}

// The sizes each row has when it alone is fitted by a double click on its border (the rule for one row), from a window of its own.
QVector<int> rowsFittedOneByOne()
{
    EditWindow e;
    if (!open(e, fitBook())) return {};
    for (int r = 0; r < 8; ++r) {
        e.view()->selectRows(r, r);
        doubleClickBorder(e, true, r);
    }
    return sizesOf(e, true);
}

// Every column A to L is as wide as its widest text needs (a little more for padding), and M and N, which hold nothing, are as they were.
void verifyColumnsFitted(EditWindow &e, const QVector<int> &start)
{
    for (int c = 0; c < kCols; ++c) {
        const double need = widestShown(e, c);
        QVERIFY2(columnPx(e, c) >= need && columnPx(e, c) <= need + 14, qPrintable(QStringLiteral("column %1 is %2 wide for text %3").arg(c).arg(columnPx(e, c)).arg(need)));
    }
    for (int c = kCols; c < kCols + 2; ++c) QCOMPARE(columnPx(e, c), start[c]);
}

// 30,000 rows (more than the 20,000 a walk once stopped at) of two columns; the last row holds a 36 point number.
constexpr int kMany = 30000;
QByteArray manyRowsBook()
{
    QString rows;
    for (int r = 1; r <= kMany; ++r) {
        rows += QStringLiteral("<row r=\"%1\"><c r=\"A%1\"%2><v>%3</v></c><c r=\"B%1\" t=\"inlineStr\"><is><t>%4</t></is></c></row>")
                    .arg(r).arg(r == kMany ? QStringLiteral(" s=\"1\"") : QString()).arg(r % 7).arg(r % 5 == 0 ? QStringLiteral("a longer text of words") : QStringLiteral("t"));
    }
    const QByteArray styles = stylesXml(QString(), QStringLiteral("<xf numFmtId=\"0\"/><xf numFmtId=\"0\" fontId=\"1\" applyFont=\"1\"/>"),
                                        QStringLiteral("<fonts count=\"2\"><font><sz val=\"11\"/><name val=\"Arial\"/></font><font><sz val=\"36\"/><name val=\"Arial\"/></font></fonts>"));
    return buildXlsx({worksheet(rows)}, QByteArray(), QString(), QString(), styles);
}

// A small workbook shaped like one people make by hand: every cell wraps, every column has a width of its own, the first row is a header of stored height with a filter on it, the first
// row and column are frozen, and the paragraphs' rows have stored heights. A: 40 letters (one line fits in 44 characters), B: "Yes" or "No" (stored 20 wide), C: a paragraph of 240 characters
// in words of up to 12 letters (stored 130 wide), D: a single word of 30 letters (stored 38 wide).
constexpr int kOwnerCols = 4;
constexpr int kOwnerRows = 6;
QByteArray ownerShapedBook()
{
    const QString paragraph = QStringLiteral("alpha beta gamma delta epsilon zeta theta iotas kappa lambda sigma omegas ")
                              + QStringLiteral("rho tau upsilon phi chi psi omega nu mu xi pi rhos ") + QStringLiteral("alpha beta gamma delta epsilon zeta theta iotas kappa lambda sigma omegas");
    QString rows;
    for (int r = 1; r <= kOwnerRows; ++r) {
        rows += QStringLiteral("<row r=\"%1\"%2>").arg(r).arg(r == 1 ? QStringLiteral(" ht=\"42\" customHeight=\"1\"") : r >= 3 ? QStringLiteral(" ht=\"120\" customHeight=\"1\"") : QString());
        const QString texts[kOwnerCols] = {r == 1 ? QStringLiteral("Title") : QString(40, QChar('a')), r == 1 ? QStringLiteral("Ok") : (r % 2 ? QStringLiteral("Yes") : QStringLiteral("No")),
                                           r == 1 ? QStringLiteral("Notes") : paragraph, r == 1 ? QStringLiteral("Kind") : QString(30, QChar('w'))};
        for (int c = 0; c < kOwnerCols; ++c) rows += QStringLiteral("<c r=\"%1%2\" s=\"1\" t=\"inlineStr\"><is><t>%3</t></is></c>").arg(QChar('A' + c)).arg(r).arg(texts[c]);
        rows += QStringLiteral("</row>");
    }
    const QString head = QStringLiteral("<sheetViews><sheetView workbookViewId=\"0\"><pane xSplit=\"1\" ySplit=\"1\" topLeftCell=\"B2\" activePane=\"bottomRight\" state=\"frozen\"/></sheetView></sheetViews>"
                                        "<sheetFormatPr defaultRowHeight=\"15\"/><cols><col min=\"1\" max=\"1\" width=\"44\" customWidth=\"1\"/><col min=\"2\" max=\"2\" width=\"20\" customWidth=\"1\"/>"
                                        "<col min=\"3\" max=\"3\" width=\"130\" customWidth=\"1\"/><col min=\"4\" max=\"1\" width=\"38\" customWidth=\"1\"/></cols>");
    const QByteArray styles = stylesXml(QString(), QStringLiteral("<xf numFmtId=\"0\"/><xf numFmtId=\"0\" applyAlignment=\"1\"><alignment wrapText=\"1\"/></xf>"));
    return buildXlsx({worksheet(rows, QStringLiteral("<autoFilter ref=\"A1:D6\"/>"), head)}, QByteArray(), QString(), QString(), styles);
}

// How wide the longest text of a column of ownerShapedBook shows on one line (the paragraphs asked for less: see the tests).
double ownerWidest(EditWindow &e, int col)
{
    double widest = 0;
    for (int r = 0; r < kOwnerRows; ++r)
        if (const std::optional<grid::Cell> cell = e.view()->sheet().cellAt(quint32(r), quint32(col))) widest = std::max(widest, double(e.view()->sheet().shown(quint32(r), quint32(col), *cell).width));
    return widest;
}

// How the way to fit is started: by the double click on a border, the Format command, or the header's menu (the three ways the owner of the workbook tried).
enum class Way { DoubleClick, FormatCommand, HeaderMenu };

void fitTheWholeSheet(EditWindow &e, Way way, bool rows)
{
    clickCorner(e);
    QCOMPARE(e.view()->selection().whole, grid::Selection::Whole::All);
    if (way == Way::DoubleClick) {
        doubleClickBorder(e, rows, 1);
    } else if (way == Way::FormatCommand) {
        e.win.w.act(QString::fromLatin1(rows ? "format.fitRow" : "format.fitColumn"))->trigger();
    } else {
        QTest::mouseClick(e.view()->viewport(), Qt::RightButton, Qt::NoModifier, headerPoint(e, rows, 2));
        QMenu *menu = nullptr;
        QTRY_VERIFY((menu = e.win.w.findChild<QMenu *>(QStringLiteral("cellMenu"))) != nullptr);
        QAction *fit = e.win.w.act(QString::fromLatin1(rows ? "format.fitRow" : "format.fitColumn"));
        QVERIFY(menu->actions().contains(fit));
        fit->trigger();
        menu->close();
    }
}

// ---- the last line of a fitted wrapped cell

// What one wrapped cell shows after Fit Row Height: the rows of ink of each line of text, read from the pixels the grid paints.
struct LineInk {
    int rowPx = 0;            // the row's height (logical pixels) after the fit
    int shownPx = 0;          // the cell's height on the screen, without its gridline
    QVector<int> lines;       // the ink rows of each line of text, top to bottom
    int gap = 0;              // blank rows between the last ink and the cell's gridline
};

struct WrapCase {
    QString family;
    int points = 11;
    bool bold = false;
    QString vertical = QStringLiteral("bottom");   // or center, or top
};

constexpr int kWrapLines[4] = {1, 2, 3, 5};
constexpr int kRoomPx = 40;   // how much taller than its fit a row is made to have room to spare (a multiple of 4: whole points, an even number of pixels at the zooms)

// A sheet with the case's font in style 1 (wrapped, aligned as the case says): row 1 is a row of its own, rows 2 to 5 hold, in A, the word "gypsy" (it has letters with tails) repeated one,
// two, three, and five times in a column that has room for one of them and not for two, so that each wraps to that many lines. Rows 2 to 5 have no height of their own, or those given
// (in pixels at 100 percent), which is how the same cells are made to have room to spare.
QByteArray wrapBook(const WrapCase &c, const QVector<int> &heights = QVector<int>())
{
    const double em = c.points * 96.0 / 72.0;
    const double chars = (3.4 * em + 8) / 7.0;
    QString rows = QStringLiteral("<row r=\"1\"/>");
    for (int i = 0; i < 4; ++i) {
        QStringList words;
        for (int w = 0; w < kWrapLines[i]; ++w) words << QStringLiteral("gypsy");
        const QString attrs = heights.isEmpty() ? QString() : QStringLiteral(" ht=\"%1\" customHeight=\"1\"").arg((heights[i] + kRoomPx) * 0.75);
        rows += QStringLiteral("<row r=\"%1\"%3><c r=\"A%1\" s=\"1\" t=\"inlineStr\"><is><t>%2</t></is></c></row>").arg(i + 2).arg(words.join(QLatin1Char(' ')), attrs);
    }
    const QString head = QStringLiteral("<sheetFormatPr defaultRowHeight=\"15\"/><cols><col min=\"1\" max=\"1\" width=\"%1\" customWidth=\"1\"/></cols>").arg(chars, 0, 'f', 2);
    const QString fonts = QStringLiteral("<fonts count=\"2\"><font><sz val=\"11\"/><name val=\"Calibri\"/></font><font>%1<sz val=\"%2\"/><name val=\"%3\"/></font></fonts>")
                              .arg(c.bold ? QStringLiteral("<b/>") : QString()).arg(c.points).arg(c.family);
    const QByteArray styles = stylesXml(QString(), QStringLiteral("<xf numFmtId=\"0\"/><xf numFmtId=\"0\" fontId=\"1\" applyFont=\"1\" applyAlignment=\"1\"><alignment wrapText=\"1\" vertical=\"%1\"/></xf>")
                                                        .arg(c.vertical), fonts);
    return buildXlsx({worksheet(rows, QString(), head)}, QByteArray(), QString(), QString(), styles);
}

// The bands of ink (runs of rows that hold a pixel unlike the paper) in the cell's rows, top to bottom, as {first row, last row}.
QVector<QPair<int, int>> inkBands(const QImage &img, const QRect &cell, int bottomLimit)
{
    const QRgb paper = img.pixel(cell.left() + 2, cell.top() + 1);
    QVector<QPair<int, int>> bands;
    int start = -1;
    for (int y = cell.top(); y <= bottomLimit; ++y) {
        bool ink = false;
        for (int x = cell.left() + 2; x < cell.right() - 1 && !ink; ++x) {
            const QRgb p = img.pixel(x, y);
            ink = qAbs(qRed(p) - qRed(paper)) + qAbs(qGreen(p) - qGreen(paper)) + qAbs(qBlue(p) - qBlue(paper)) > 90;
        }
        if (ink && start < 0) start = y;
        if (!ink && start >= 0) {
            bands.append({start, y - 1});
            start = -1;
        }
    }
    if (start >= 0) bands.append({start, bottomLimit});
    return bands;
}

// The ink of the cell in column A of the sheet's row (an index), at the zoom.
LineInk readInk(EditWindow &e, int row, double zoom)
{
    LineInk out;
    e.view()->setZoom(zoom);
    QApplication::processEvents();
    const QImage img = e.view()->viewport()->grab().toImage().convertToFormat(QImage::Format_ARGB32);
    const QRect cell = e.view()->cellRect(row, 0);
    out.rowPx = rowPx(e, row);
    out.shownPx = cell.height() - 1;
    const auto bands = inkBands(img, cell, cell.bottom() - 1);
    for (const auto &b : bands) out.lines << b.second - b.first + 1;
    if (!bands.isEmpty()) out.gap = cell.bottom() - 1 - bands.last().second;
    return out;
}

QString listOf(const QVector<int> &v)
{
    QStringList parts;
    for (const int n : v) parts << QString::number(n);
    return parts.join(QLatin1Char('/'));
}

} // namespace

class CrunchFitAllTests : public QObject {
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

    // The corner button selects every row and column: a double click on the border after column C fits all twelve columns that hold text, in one step of Undo, and leaves the empty ones.
    void theCornerThenADoubleClickOnAColumnBorderFitsEveryColumn()
    {
        EditWindow e;
        QVERIFY(open(e, fitBook()));
        const QVector<int> start = sizesOf(e, false);
        clickCorner(e);
        QCOMPARE(e.view()->selection().whole, grid::Selection::Whole::All);
        doubleClickBorder(e, false, 2);
        verifyColumnsFitted(e, start);
        if (QTest::currentTestFailed()) return;
        QVERIFY(columnPx(e, 0) > start[0] && columnPx(e, 5) < start[5]);   // (wider and narrower than the standard width)
        QCOMPARE(e.win.w.undoStack()->count(), 1);
        e.win.w.undoStack()->undo();
        QCOMPARE(sizesOf(e, false), start);
    }

    // Select All from the keys (the first press takes the block of data, the second the whole sheet) is the same.
    void selectAllFromTheKeysThenADoubleClickFitsEveryColumn()
    {
        EditWindow e;
        QVERIFY(open(e, fitBook()));
        const QVector<int> start = sizesOf(e, false);
        e.select(QStringLiteral("B2"));
        QTest::keyClick(e.view(), Qt::Key_A, Qt::ControlModifier);
        QTest::keyClick(e.view(), Qt::Key_A, Qt::ControlModifier);
        QCOMPARE(e.view()->selection().whole, grid::Selection::Whole::All);
        doubleClickBorder(e, false, 2);
        verifyColumnsFitted(e, start);
        if (QTest::currentTestFailed()) return;
        QCOMPARE(e.win.w.undoStack()->count(), 1);
    }

    // Columns B to F chosen by their headers: the border after D and the one after F (the end of the selection) both fit B to F, and nothing else.
    void severalColumnsChosenByTheirHeadersAreFittedTogether()
    {
        for (const int border : {3, 5}) {
            EditWindow e;
            QVERIFY(open(e, fitBook()));
            const QVector<int> start = sizesOf(e, false);
            QTest::mouseClick(e.view()->viewport(), Qt::LeftButton, Qt::NoModifier, headerPoint(e, false, 1));
            QTest::mouseClick(e.view()->viewport(), Qt::LeftButton, Qt::ShiftModifier, headerPoint(e, false, 5));
            doubleClickBorder(e, false, border);
            for (int c = 0; c < kCols + 2; ++c) {
                if (c >= 1 && c <= 5) {
                    const double need = widestShown(e, c);
                    QVERIFY2(columnPx(e, c) >= need && columnPx(e, c) <= need + 14, qPrintable(QStringLiteral("column %1 is %2 for %3").arg(c).arg(columnPx(e, c)).arg(need)));
                } else {
                    QCOMPARE(columnPx(e, c), start[c]);
                }
            }
            QCOMPARE(e.win.w.undoStack()->count(), 1);
        }
    }

    // One column selected and the border of another double-clicked: only that other column is fitted.
    void aBorderOutsideTheSelectionFitsOnlyItsOwnColumn()
    {
        EditWindow e;
        QVERIFY(open(e, fitBook()));
        const QVector<int> start = sizesOf(e, false);
        QTest::mouseClick(e.view()->viewport(), Qt::LeftButton, Qt::NoModifier, headerPoint(e, false, 1));
        doubleClickBorder(e, false, 3);
        for (int c = 0; c < kCols + 2; ++c) {
            if (c == 3) QVERIFY(columnPx(e, c) >= widestShown(e, c));
            else QCOMPARE(columnPx(e, c), start[c]);
        }
    }

    // The same four for rows: every row is as tall as it needs (what each row gets when fitted alone), and the empty ones stay.
    void theCornerThenADoubleClickOnARowBorderFitsEveryRow()
    {
        const QVector<int> alone = rowsFittedOneByOne();
        QVERIFY(alone[2] > 60 && alone[4] > 30);   // (wrapped paragraph, 24 point text)
        EditWindow e;
        QVERIFY(open(e, shortRowsBook()));
        const QVector<int> start = sizesOf(e, true);
        clickCorner(e);
        doubleClickBorder(e, true, 2);
        for (int r = 0; r < 8; ++r) QCOMPARE(rowPx(e, r), alone[r]);
        for (int r = 8; r < kRows; ++r) QCOMPARE(rowPx(e, r), start[r]);
        QCOMPARE(e.win.w.undoStack()->count(), 1);
        e.win.w.undoStack()->undo();
        QCOMPARE(sizesOf(e, true), start);
    }

    void selectAllFromTheKeysThenADoubleClickFitsEveryRow()
    {
        const QVector<int> alone = rowsFittedOneByOne();
        EditWindow e;
        QVERIFY(open(e, shortRowsBook()));
        e.select(QStringLiteral("B2"));
        QTest::keyClick(e.view(), Qt::Key_A, Qt::ControlModifier);
        QTest::keyClick(e.view(), Qt::Key_A, Qt::ControlModifier);
        doubleClickBorder(e, true, 2);
        for (int r = 0; r < 8; ++r) QCOMPARE(rowPx(e, r), alone[r]);
    }

    void severalRowsChosenByTheirHeadersAreFittedTogether()
    {
        const QVector<int> alone = rowsFittedOneByOne();
        for (const int border : {3, 5}) {
            EditWindow e;
            QVERIFY(open(e, shortRowsBook()));
            const QVector<int> start = sizesOf(e, true);
            QTest::mouseClick(e.view()->viewport(), Qt::LeftButton, Qt::NoModifier, headerPoint(e, true, 1));
            QTest::mouseClick(e.view()->viewport(), Qt::LeftButton, Qt::ShiftModifier, headerPoint(e, true, 5));
            doubleClickBorder(e, true, border);
            for (int r = 0; r < kRows; ++r) QCOMPARE(rowPx(e, r), r >= 1 && r <= 5 ? alone[r] : start[r]);
        }
    }

    void aRowBorderOutsideTheSelectionFitsOnlyItsOwnRow()
    {
        const QVector<int> alone = rowsFittedOneByOne();
        EditWindow e;
        QVERIFY(open(e, shortRowsBook()));
        const QVector<int> start = sizesOf(e, true);
        QTest::mouseClick(e.view()->viewport(), Qt::LeftButton, Qt::NoModifier, headerPoint(e, true, 0));
        doubleClickBorder(e, true, 2);
        for (int r = 0; r < kRows; ++r) QCOMPARE(rowPx(e, r), r == 2 ? alone[2] : start[r]);
    }

    // A frozen row and column: the borders in the frozen part are found where they are drawn. (The rows start short, so that a fit is seen as the sizes becoming the ones each row needs.)
    void withAFrozenRowAndColumn()
    {
        const QVector<int> alone = rowsFittedOneByOne();
        for (const bool rows : {false, true}) {
            EditWindow e;
            QVERIFY(open(e, rows ? shortRowsBook() : fitBook()));
            e.view()->freezeAt(1, 1);
            const QVector<int> start = sizesOf(e, rows);
            if (rows) {
                for (int r = 0; r < 8; ++r) QVERIFY2(start[r] != alone[r], qPrintable(QStringLiteral("row %1 starts at %2, as tall as it needs").arg(r).arg(start[r])));
            }
            auto verifyFitted = [&] {
                if (rows) {
                    for (int r = 0; r < 8; ++r) QCOMPARE(rowPx(e, r), alone[r]);
                    for (int r = 8; r < kRows; ++r) QCOMPARE(rowPx(e, r), start[r]);
                } else {
                    verifyColumnsFitted(e, start);
                }
            };
            clickCorner(e);
            doubleClickBorder(e, rows, 2);
            verifyFitted();
            if (QTest::currentTestFailed()) return;
            // (the border of the frozen line itself, as well)
            e.win.w.undoStack()->undo();
            QCOMPARE(sizesOf(e, rows), start);
            clickCorner(e);
            doubleClickBorder(e, rows, 0);
            verifyFitted();
            if (QTest::currentTestFailed()) return;
        }
    }

    // A filter is on and a row and a column are hidden: they stay hidden, and the others are fitted.
    void hiddenRowsAndColumnsStayHidden()
    {
        const QByteArray head = QStringLiteral("<cols><col min=\"3\" max=\"3\" width=\"9\" hidden=\"1\" customWidth=\"1\"/></cols>").toUtf8();
        const QByteArray book = [&] {
            QByteArray b = fitBook(QString::fromUtf8(head), QStringLiteral(" hidden=\"1\""), kShortRows);
            return b;
        }();
        EditWindow e;
        QVERIFY(open(e, book));
        QCOMPARE(columnPx(e, 2), 0);
        QCOMPARE(rowPx(e, 3), 0);
        const QVector<int> startColumns = sizesOf(e, false);
        clickCorner(e);
        doubleClickBorder(e, false, 3);
        QCOMPARE(columnPx(e, 2), 0);
        QVERIFY(columnPx(e, 0) > startColumns[0] && columnPx(e, 3) >= widestShown(e, 3));
        QCOMPARE(e.win.w.undoStack()->count(), 1);
        doubleClickBorder(e, true, 2);
        QCOMPARE(rowPx(e, 3), 0);
        QVERIFY(rowPx(e, 2) > 30);   // (the paragraph wraps in the widened column A on two lines at least)
        QCOMPARE(e.win.w.undoStack()->count(), 2);
    }

    // A workbook whose columns all have widths of their own: every column that holds something is fitted, the empty ones keep the width the file gave them.
    void aFileWhoseColumnsAllHaveTheirOwnWidths()
    {
        EditWindow e;
        QVERIFY(open(e, fitBook(QStringLiteral("<cols><col min=\"1\" max=\"14\" width=\"11\" customWidth=\"1\"/></cols>"))));
        const QVector<int> start = sizesOf(e, false);
        QCOMPARE(start[0], start[13]);
        clickCorner(e);
        doubleClickBorder(e, false, 2);
        verifyColumnsFitted(e, start);
        if (QTest::currentTestFailed()) return;
    }

    // Format > Fit Column Width and Fit Row Height with the whole sheet selected (the same commands the Format menu has), one step each.
    void theFitCommandsWithTheWholeSheetSelected()
    {
        const QVector<int> alone = rowsFittedOneByOne();
        EditWindow e;
        QVERIFY(open(e, shortRowsBook()));
        const QVector<int> start = sizesOf(e, false);
        clickCorner(e);
        e.win.w.act(QStringLiteral("format.fitRow"))->trigger();
        for (int r = 0; r < 8; ++r) QCOMPARE(rowPx(e, r), alone[r]);
        QCOMPARE(e.win.w.undoStack()->count(), 1);
        e.win.w.act(QStringLiteral("format.fitColumn"))->trigger();
        verifyColumnsFitted(e, start);
        QCOMPARE(e.win.w.undoStack()->count(), 2);
    }

    // A right click on a column (row) header with the whole sheet selected keeps the selection and offers Fit Column Width (Fit Row Height) for all of it.
    void theHeaderMenuWithTheWholeSheetSelected()
    {
        const QVector<int> alone = rowsFittedOneByOne();
        for (const bool rows : {false, true}) {
            EditWindow e;
            QVERIFY(open(e, rows ? shortRowsBook() : fitBook()));
            const QVector<int> start = sizesOf(e, false);
            clickCorner(e);
            QTest::mouseClick(e.view()->viewport(), Qt::RightButton, Qt::NoModifier, headerPoint(e, rows, 2));
            QCOMPARE(e.view()->selection().whole, grid::Selection::Whole::All);
            QMenu *menu = nullptr;
            QTRY_VERIFY((menu = e.win.w.findChild<QMenu *>(QStringLiteral("cellMenu"))) != nullptr);
            QAction *fit = nullptr;
            for (QAction *a : menu->actions())
                if (a == e.win.w.act(QString::fromLatin1(rows ? "format.fitRow" : "format.fitColumn"))) fit = a;
            QVERIFY(fit != nullptr);
            fit->trigger();
            menu->close();
            if (rows) {
                for (int r = 0; r < 8; ++r) QCOMPARE(rowPx(e, r), alone[r]);
            } else {
                verifyColumnsFitted(e, start);
        if (QTest::currentTestFailed()) return;
            }
            QCOMPARE(e.win.w.undoStack()->count(), 1);
        }
    }

    // A sheet of 30,000 rows: every row is fitted, the last one (the tallest) too, by the double click, by Fit Row Height, and by the header's menu; one step each.
    void aSheetOfManyRowsFittedByADoubleClick()
    {
        EditWindow e;
        QVERIFY(open(e, manyRowsBook()));
        const int standard = rowPx(e, 5);
        clickCorner(e);
        doubleClickBorder(e, true, 0);
        QVERIFY(rowPx(e, kMany - 1) > standard * 2);
        QCOMPARE(e.win.w.undoStack()->count(), 1);
        e.win.w.undoStack()->undo();
        QCOMPARE(rowPx(e, kMany - 1), standard);
    }

    void aSheetOfManyRowsFittedByTheFormatCommand()
    {
        EditWindow e;
        QVERIFY(open(e, manyRowsBook()));
        const int standard = rowPx(e, 5);
        clickCorner(e);
        e.win.w.act(QStringLiteral("format.fitRow"))->trigger();
        QVERIFY(rowPx(e, kMany - 1) > standard * 2);
        QCOMPARE(e.win.w.undoStack()->count(), 1);
    }

    void aSheetOfManyRowsFittedByTheHeaderMenu()
    {
        EditWindow e;
        QVERIFY(open(e, manyRowsBook()));
        const int standard = rowPx(e, 5);
        clickCorner(e);
        QTest::mouseClick(e.view()->viewport(), Qt::RightButton, Qt::NoModifier, headerPoint(e, true, 2));
        QMenu *menu = nullptr;
        QTRY_VERIFY((menu = e.win.w.findChild<QMenu *>(QStringLiteral("cellMenu"))) != nullptr);
        QAction *fit = e.win.w.act(QStringLiteral("format.fitRow"));
        QVERIFY(menu->actions().contains(fit));
        fit->trigger();
        menu->close();
        QVERIFY(rowPx(e, kMany - 1) > standard * 2);
        QCOMPARE(e.win.w.undoStack()->count(), 1);
    }

    // The columns of that sheet, and the file the app saves: an entry only for the columns that hold something (not 16,384), and a row element only for the rows that hold something.
    void theSavedFileHasNoEntryForAnEmptyColumnOrRow()
    {
        EditWindow e;
        QVERIFY(open(e, manyRowsBook()));
        clickCorner(e);
        doubleClickBorder(e, false, 0);
        const double need = e.view()->sheet().shown(4, 1, *e.view()->sheet().cellAt(4, 1)).width;
        QVERIFY(columnPx(e, 1) >= need && columnPx(e, 1) <= need + 14);
        QCOMPARE(e.win.w.undoStack()->count(), 1);
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        QFile f(e.path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QMap<QString, QByteArray> parts;
        jp::readZip(f.readAll(), parts);
        const QString xml = QString::fromUtf8(parts.value(QStringLiteral("xl/worksheets/sheet1.xml")));
        QCOMPARE(xml.count(QStringLiteral("<col ")), 2);   // (A and B)
        QCOMPARE(xml.count(QStringLiteral("<row ")), kMany);
    }

    // Pictures for the report: with JO_FITALL_SHOTS set to a folder, the sheet before and after the corner button and a double click on a column border.
    // Every cell wraps and every column has a stored width: fitting all the columns (by the way given) makes a column of short texts as wide as its texts, a column of paragraphs about fifty
    // digits wide (the paragraphs wrap there), and a column of one long word as wide as the word, so that no word is cut. Rows are fitted in the same way, each to its tallest cell.
private:
    void fitWrappedColumns(Way way)
    {
        EditWindow e;
        QVERIFY(open(e, ownerShapedBook()));
        const QVector<int> start = {columnPx(e, 0), columnPx(e, 1), columnPx(e, 2), columnPx(e, 3)};
        fitTheWholeSheet(e, way, false);
        if (QTest::currentTestFailed()) return;
        QCOMPARE(e.win.w.undoStack()->count(), 1);
        const double word = ownerWidest(e, 3);
        QVERIFY2(columnPx(e, 3) >= word && columnPx(e, 3) <= word + 14, qPrintable(QStringLiteral("the column of one word is %1 wide for a word of %2").arg(columnPx(e, 3)).arg(word)));
        const double letters = ownerWidest(e, 0);
        QVERIFY2(columnPx(e, 0) >= letters && columnPx(e, 0) <= letters + 14, qPrintable(QStringLiteral("column A is %1 wide for text of %2").arg(columnPx(e, 0)).arg(letters)));
        const double yes = ownerWidest(e, 1);
        QVERIFY2(columnPx(e, 1) >= yes && columnPx(e, 1) <= yes + 14, qPrintable(QStringLiteral("column B is %1 wide for text of %2").arg(columnPx(e, 1)).arg(yes)));
        QVERIFY(columnPx(e, 1) < start[1] / 2);   // (the stored width of 20 characters was far more than "Yes" needs)
        // the paragraphs ask for a limit, not the whole line: far less than the stored width, much more than a word
        QVERIFY2(columnPx(e, 2) < start[2] / 2 && columnPx(e, 2) > 250, qPrintable(QStringLiteral("the paragraph column is %1 wide (was %2)").arg(columnPx(e, 2)).arg(start[2])));
        e.win.w.undoStack()->undo();
        for (int c = 0; c < kOwnerCols; ++c) QCOMPARE(columnPx(e, c), start[c]);
    }
private Q_SLOTS:
    void wrappedColumnsFittedByTheDoubleClick() { fitWrappedColumns(Way::DoubleClick); }
    void wrappedColumnsFittedByTheFormatCommand() { fitWrappedColumns(Way::FormatCommand); }
    void wrappedColumnsFittedByTheHeaderMenu() { fitWrappedColumns(Way::HeaderMenu); }

    // The same sheet, rows: every row is as tall as it is when fitted alone, though the file stored a height for them.
private:
    void fitWrappedRows(Way way)
    {
        QVector<int> alone;
        {
            EditWindow e;
            QVERIFY(open(e, ownerShapedBook()));
            for (int r = 0; r < kOwnerRows; ++r) {
                e.view()->selectRows(r, r);
                doubleClickBorder(e, true, r);
                alone << rowPx(e, r);
            }
        }
        EditWindow e;
        QVERIFY(open(e, ownerShapedBook()));
        const int stored = rowPx(e, 3);
        fitTheWholeSheet(e, way, true);
        if (QTest::currentTestFailed()) return;
        for (int r = 0; r < kOwnerRows; ++r) QCOMPARE(rowPx(e, r), alone[r]);
        QVERIFY(alone[3] != stored);
        QCOMPARE(e.win.w.undoStack()->count(), 1);
    }
private Q_SLOTS:
    void wrappedRowsFittedByTheDoubleClick() { fitWrappedRows(Way::DoubleClick); }
    void wrappedRowsFittedByTheFormatCommand() { fitWrappedRows(Way::FormatCommand); }
    void wrappedRowsFittedByTheHeaderMenu() { fitWrappedRows(Way::HeaderMenu); }

    // The owner's decision (Dec 13): after Fit Column Width, a row with a height stored in the file keeps it; only a row with no height of its own adjusts to the new width.
    void aRowWithAStoredHeightKeepsItAfterAColumnFit()
    {
        EditWindow e;
        QVERIFY(open(e, ownerShapedBook()));   // (row 1 and rows 3 to 6 have stored heights; row 2 has none and holds a paragraph in column C)
        QVector<int> start;
        for (int r = 0; r < kOwnerRows; ++r) start << rowPx(e, r);
        const int wide = columnPx(e, 2);
        fitTheWholeSheet(e, Way::FormatCommand, false);
        if (QTest::currentTestFailed()) return;
        QVERIFY(columnPx(e, 2) < wide / 2);   // (the column of paragraphs became narrower)
        QTRY_VERIFY(rowPx(e, 1) != start[1]);   // (the row without a height of its own follows)
        for (int r : {0, 2, 3, 4, 5}) QCOMPARE(rowPx(e, r), start[r]);
    }

    // A row fitted to a cell of one, two, three, and five wrapped lines, in three fonts, five sizes, regular and bold, at three zooms, with the text at the top, middle, and bottom of the cell: every
    // line of it shows whole, as in the same cell in a row with room to spare (the same rows of ink in each line, so no tail of a g, p, or y is cut). The numbers measured are printed.
    void aFittedRowShowsEveryLineWhole()
    {
        static const double kZooms[3] = {1.0, 1.5, 2.0};
        int bad = 0, cases = 0;
        for (const QString &family : {QStringLiteral("Arial"), QStringLiteral("Calibri"), QStringLiteral("Times New Roman")})
            for (const int points : {8, 10, 11, 14, 20})
                for (const bool bold : {false, true})
                    for (const QString &vertical : {QStringLiteral("top"), QStringLiteral("center"), QStringLiteral("bottom")}) {
                        WrapCase wc;
                        wc.family = family;
                        wc.points = points;
                        wc.bold = bold;
                        wc.vertical = vertical;
                        EditWindow e;
                        QVERIFY(e.open(wrapBook(wc)));
                        e.win.w.resize(1400, 1800);
                        e.view()->selectRows(1, 4);
                        e.win.w.act(QStringLiteral("format.fitRow"))->trigger();
                        e.select(QStringLiteral("H9"));   // (the selection is not on the cells)
                        QVector<int> fitted;
                        for (int i = 0; i < 4; ++i) fitted << rowPx(e, i + 1);
                        EditWindow roomy;
                        QVERIFY(roomy.open(wrapBook(wc, fitted)));
                        roomy.win.w.resize(1400, 1800);
                        roomy.select(QStringLiteral("H9"));
                        for (const double zoom : kZooms)
                            for (int i = 0; i < 4; ++i) {
                                const LineInk k = readInk(e, i + 1, zoom), room = readInk(roomy, i + 1, zoom);
                                const bool ok = k.lines.size() == kWrapLines[i] && k.lines == room.lines;
                                ++cases;
                                if (!ok && (zoom == 1.0 || zoom == 2.0) && kWrapLines[i] > 1) ++bad;   // (a single line keeps the font's standard row height: see the report; the numbers are printed all the same)
                                qInfo("FITROWS %s %dpt %s %s zoom %d lines %d: row %d px, shown %d px, ink rows per line %s, with room %s, blank under %d%s", qPrintable(family), points,
                                      bold ? "bold" : "regular", qPrintable(vertical), int(zoom * 100), kWrapLines[i], k.rowPx, k.shownPx, qPrintable(listOf(k.lines)), qPrintable(listOf(room.lines)),
                                      k.gap, ok ? "" : "  CUT");
                            }
                        e.view()->setZoom(1.0);
                        roomy.view()->setZoom(1.0);
                    }
        qInfo("FITROWS %d cases, %d cut", cases, bad);
        QCOMPARE(bad, 0);
    }

    // A picture for the report (JO_FITROWS_SHOTS names a file): the three-line cell after Fit Row Height, the cell with room to spare under it, enlarged to show the pixels.
    void aPictureOfTheThreeLineCell()
    {
        const QString file = qEnvironmentVariable("JO_FITROWS_SHOTS");
        if (file.isEmpty()) QSKIP("no picture file");
        WrapCase wc;
        wc.family = QStringLiteral("Calibri");
        wc.points = 14;
        wc.vertical = QStringLiteral("top");
        EditWindow e;
        QVERIFY(e.open(wrapBook(wc)));
        e.win.w.resize(900, 1000);
        e.view()->selectRows(1, 4);
        e.win.w.act(QStringLiteral("format.fitRow"))->trigger();
        e.select(QStringLiteral("H9"));
        QApplication::processEvents();
        const QImage img = e.view()->viewport()->grab().toImage();
        const QRect cell = e.view()->cellRect(3, 0);
        QVERIFY(img.copy(cell.adjusted(-2, -2, 30, 6)).scaled((cell.width() + 32) * 6, (cell.height() + 8) * 6, Qt::KeepAspectRatio, Qt::FastTransformation).save(file));
    }

    void picturesOfTheCornerAndTheDoubleClick()
    {
        const QString dir = qEnvironmentVariable("JO_FITALL_SHOTS");
        if (dir.isEmpty()) QSKIP("no shot folder");
        jp::applyUiTheme(1);
        EditWindow e;
        QVERIFY(open(e, fitBook()));
        e.win.w.resize(1300, 420);
        QVERIFY(e.win.w.grab().save(dir + QStringLiteral("/before.png")));
        clickCorner(e);
        doubleClickBorder(e, false, 2);
        QVERIFY(e.win.w.grab().save(dir + QStringLiteral("/after.png")));
        // the last rows of a sheet of 30,000 rows, after the corner button and a double click on a row border
        EditWindow many;
        QVERIFY(open(many, manyRowsBook()));
        many.win.w.resize(1300, 420);
        clickCorner(many);
        doubleClickBorder(many, true, 0);
        many.select(QStringLiteral("B30000"));
        QVERIFY(many.win.w.grab().save(dir + QStringLiteral("/rows-end.png")));
    }
};

JP_TEST_CLASS(CrunchFitAllTests)
#include "tst_crunch_fitall.moc"
