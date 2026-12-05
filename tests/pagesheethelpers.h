// What the tests of a worksheet edited in place on a page (JeffWrite, JeffDeck, JeffPub) share: working in the grid of a visit as a person does, and the pictures taken when a folder is given.
#pragma once

#include "app/objects.h"
#include "app/pagesheetedit.h"
#include "io/zip.h"
#include "ole/embedobj.h"
#include "app/theme.h"
#include "chartembedhelpers.h"
#include "grid/gridsheet.h"
#include "grid/gridview.h"
#include "sheet/cellref.h"
#include "sheet/rangebook.h"
#include "sheetedit/sheetpicture.h"
#include "sheetedit/editsession.h"
#include "sheetedit/sheetpane.h"

#include <cmath>
#include <optional>

#include <QAbstractButton>
#include <QApplication>
#include <QDir>
#include <QImage>
#include <QKeySequence>
#include <QMap>
#include <QMessageBox>
#include <QObject>
#include <QStringList>
#include <QTest>
#include <QTimer>
#include <QWidget>

namespace pagesheet {

inline QString shotDir();

inline void selectCell(jp::crunch::SheetPane *p, const QString &ref)
{
    quint32 r = 0, c = 0;
    jp::office::sheet::parseCellRef(ref, &r, &c);
    p->view()->selectCell(r, c);
}

// Types as a person does: the first character at the grid (which starts the entry), the rest into the cell's line, then Enter.
inline void typeCell(jp::crunch::SheetPane *p, const QString &ref, const QString &text)
{
    selectCell(p, ref);
    QTest::keyClick(p->view(), text.at(0).toLatin1());
    if (text.size() > 1) QTest::keyClicks(p->editor(), text.mid(1));
    QTest::keyClick(p->editor(), Qt::Key_Return);
}

inline QString shown(jp::crunch::SheetPane *p, const QString &ref)
{
    quint32 r = 0, c = 0;
    jp::office::sheet::parseCellRef(ref, &r, &c);
    const std::optional<jp::grid::Cell> cell = p->view()->sheet().cellAt(r, c);
    return cell ? p->view()->sheet().textOf(r, c, *cell) : QString();
}

// The work of a visit: a number and a formula that reads it (in cells the object shows, a worksheet of two columns and two rows or more: what is typed outside them is kept, but not shown).
inline void work(jp::PageSheetEdit *e)
{
    typeCell(e->pane(), QStringLiteral("B1"), QStringLiteral("40"));
    typeCell(e->pane(), QStringLiteral("B2"), QStringLiteral("=B1+2"));
}

// More work, in a cell the first did not touch.
inline void moreWork(jp::PageSheetEdit *e) { typeCell(e->pane(), QStringLiteral("A2"), QStringLiteral("7")); }

// Esc in the grid (not in an entry): leaves the visit.
inline void leaveWithEsc(jp::PageSheetEdit *e) { QTest::keyClick(e->pane()->view(), Qt::Key_Escape); }

// The same object with a workbook of formulas in it (the cells hold formulas that have no stored result: Name, Qty, Price, Total; North 4 6 =B2*C2 (24); South 3 7 =B3*C3 (21)), and the picture of it.
inline jp::office::ole::EmbeddedObject withFormulas(jp::office::ole::EmbeddedObject object)
{
    QMap<QString, QByteArray> parts;
    jp::readZip(object.partBytes, parts);
    const QString main = QStringLiteral("http://schemas.openxmlformats.org/spreadsheetml/2006/main");
    auto text = [](const QString &ref, const QString &t) { return QStringLiteral("<c r=\"%1\" t=\"inlineStr\"><is><t>%2</t></is></c>").arg(ref, t); };
    QString rows = QStringLiteral("<row r=\"1\">") + text(QStringLiteral("A1"), QStringLiteral("Item")) + text(QStringLiteral("B1"), QStringLiteral("Qty")) + text(QStringLiteral("C1"), QStringLiteral("Price"))
                   + text(QStringLiteral("D1"), QStringLiteral("Total")) + QStringLiteral("</row>");
    const int qty[] = {4, 3}, price[] = {6, 7};
    for (int i = 0; i < 2; ++i) {
        const int r = i + 2;
        rows += QStringLiteral("<row r=\"%1\">").arg(r) + text(QStringLiteral("A%1").arg(r), i ? QStringLiteral("South") : QStringLiteral("North"))
                + QStringLiteral("<c r=\"B%1\"><v>%2</v></c><c r=\"C%1\"><v>%3</v></c><c r=\"D%1\"><f>B%1*C%1</f></c></row>").arg(r).arg(qty[i]).arg(price[i]);
    }
    parts[QStringLiteral("xl/worksheets/sheet1.xml")] = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?><worksheet xmlns=\"%1\"><sheetData>%2</sheetData></worksheet>").arg(main, rows).toUtf8();
    jp::ZipWriter z;
    for (auto it = parts.begin(); it != parts.end(); ++it) z.add(it.key(), it.value(), true);
    object.partBytes = z.finish();
    object.previewPng = jp::office::ole::pngOf(jp::objects::sheetPicture(object.partBytes, object.widthEmu, object.heightEmu, jp::office::ole::kPictureScale));
    return object;
}

// The same object with a workbook that keeps a list of cell formats (the styles part of the tests' richBook): Item, Qty, and two rows of numbers, as the formats of a real workbook are kept, and the picture of it.
inline jp::office::ole::EmbeddedObject withStyles(jp::office::ole::EmbeddedObject object)
{
    using namespace jp::testing;
    object.partBytes = richBook(bookRow(1, {bookText(QStringLiteral("A1"), QStringLiteral("Item")), bookText(QStringLiteral("B1"), QStringLiteral("Qty"))}) + bookRow(2, {bookText(QStringLiteral("A2"), QStringLiteral("North")), bookNumber(QStringLiteral("B2"), 4)})
                                + bookRow(3, {bookText(QStringLiteral("A3"), QStringLiteral("South")), bookNumber(QStringLiteral("B3"), 3)}));
    object.previewPng = jp::office::ole::pngOf(jp::objects::sheetPicture(object.partBytes, object.widthEmu, object.heightEmu, jp::office::ole::kPictureScale));
    return object;
}

// The work of an Insert > Worksheet test: a number, a formula, a percent, and a bold cell with a word in it.
inline jp::office::sheet::CellRange oneCell(const QString &ref)
{
    jp::office::sheet::CellRange r;
    jp::office::sheet::parseCellRef(ref, &r.row1, &r.col1);
    r.row2 = r.row1;
    r.col2 = r.col1;
    r.valid = true;
    return r;
}

inline void insertWork(jp::PageSheetEdit *e)
{
    typeCell(e->pane(), QStringLiteral("A1"), QStringLiteral("40"));
    typeCell(e->pane(), QStringLiteral("A2"), QStringLiteral("=A1+2"));
    typeCell(e->pane(), QStringLiteral("A3"), QStringLiteral("50%"));
    jp::office::sheet::FormatChange bold;
    bold.bold = true;
    e->pane()->session()->formatCells(e->pane()->controller()->sheet(), oneCell(QStringLiteral("B1")), bold, QStringLiteral("Bold"));
    typeCell(e->pane(), QStringLiteral("B1"), QStringLiteral("big"));
}

// What a workbook's bytes show when visited again (in a bare window): the values as shown, whether B1 is bold and A3 a percent.
struct Kept {
    bool opened = false, bold = false, percent = false;
    QString a1, a2, a3, b1;
};

inline Kept inspect(const QByteArray &bytes)
{
    Kept k;
    QWidget host;
    host.resize(900, 700);
    host.show();
    jp::PageSheetEdit e;
    k.opened = e.begin(&host, bytes, 3 * 914400, 2 * 914400, {QRect(10, 60, 450, 250), 1});
    if (!k.opened) return k;
    k.a1 = shown(e.pane(), QStringLiteral("A1"));
    k.a2 = shown(e.pane(), QStringLiteral("A2"));
    k.a3 = shown(e.pane(), QStringLiteral("A3"));
    k.b1 = shown(e.pane(), QStringLiteral("B1"));
    jp::office::sheet::CellRange b = oneCell(QStringLiteral("B1")), a = oneCell(QStringLiteral("A3"));
    jp::office::sheet::FormatChange bold, pct;
    bold.bold = true;
    pct.numberFormat = QStringLiteral("0%");
    k.bold = e.pane()->session()->cellFormatMatches(e.pane()->controller()->sheet(), b.row1, b.col1, bold);
    k.percent = e.pane()->session()->cellFormatMatches(e.pane()->controller()->sheet(), a.row1, a.col1, pct);
    e.endNow();
    return k;
}

// Whether what a kept object holds is all the work: 40, the formula's 42, the percent, the word, and its look.
inline bool allKept(const Kept &k) { return k.opened && k.a1 == QLatin1String("40") && k.a2 == QLatin1String("42") && k.a3 == QLatin1String("50%") && k.b1 == QLatin1String("big") && k.bold && k.percent; }

// Undo as the system names it (Ctrl+Z is not Undo on every system).
inline void pressUndo(QWidget *w)
{
    const QKeyCombination k = QKeySequence(QKeySequence::Undo)[0];
    QTest::keyClick(w, k.key(), k.keyboardModifiers());
}

// Answers every message box that shows (looking every 20 ms) by clicking `button`, and keeps what each said: for a test that closes a window or ends a visit with a box on the way.
class BoxAnswerer : public QObject {
public:
    explicit BoxAnswerer(QMessageBox::StandardButton button) : m_button(button)
    {
        connect(&m_timer, &QTimer::timeout, this, [this] {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (!box) return;
            m_said << box->text() + QLatin1Char('|') + box->informativeText();
            if (QAbstractButton *b = box->button(m_button)) b->click();
            else box->close();
        });
        m_timer.start(20);
    }
    ~BoxAnswerer() override { m_timer.stop(); }
    int answered() const { return int(m_said.size()); }
    const QStringList &said() const { return m_said; }

private:
    QMessageBox::StandardButton m_button;
    QTimer m_timer;
    QStringList m_said;
};

// The next message box that shows is taken as a picture (light theme) into the shot folder as `stem`.png, and then answered with the button that has `answer` as its text. For the shot tests only.
inline void shootNextBox(const QString &stem, const QString &answer)
{
    auto *timer = new QTimer(qApp);
    QObject::connect(timer, &QTimer::timeout, timer, [timer, stem, answer] {
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (!box) return;
        timer->stop();
        box->grab().save(QDir(shotDir()).filePath(stem + QStringLiteral(".png")));
        for (QAbstractButton *b : box->buttons())
            if (b->text() == answer) b->click();
        timer->deleteLater();
    });
    timer->start(20);
}

// A picture of `w` into the folder the environment names (PAGESHEET_SHOT_DIR), light and dark; false when no folder is given (the test then skips).
inline QString shotDir() { return qEnvironmentVariable("PAGESHEET_SHOT_DIR"); }
inline bool shoot(QWidget *w, const QString &stem)
{
    const QString dir = shotDir();
    if (dir.isEmpty()) return false;
    QDir().mkpath(dir);
    bool ok = true;
    for (const int theme : {1, 2}) {
        jp::applyUiTheme(theme);
        QCoreApplication::processEvents();
        ok = w->grab().save(QDir(dir).filePath(QStringLiteral("%1-%2.png").arg(stem, theme == 1 ? QStringLiteral("light") : QStringLiteral("dark")))) && ok;
    }
    jp::applyUiTheme(0);
    return ok;
}

// A worksheet object made as JeffCrunch's copy of a range makes it, with a wide column and a tall row (columns of 30, 20, and 12 characters; rows of 40, 15, 60, and 15 points; a number in every cell).
inline std::optional<jp::office::ole::EmbeddedObject> wideTallRangeObject()
{
    jp::office::sheet::RangeBook book;
    book.columnWidths = {30, 20, 12};
    book.rowHeights = {40, 15, 60, 15};
    for (quint32 r = 0; r < 4; ++r)
        for (quint16 c = 0; c < 3; ++c) {
            jp::office::sheet::RangeCell cell;
            cell.row = r;
            cell.col = c;
            cell.kind = jp::office::sheet::RangeCell::Kind::Number;
            cell.number = 100 * r + c;
            book.cells.push_back(cell);
        }
    return jp::objects::rangeObjectFromBook(book);
}

// The package with its workbook part's visible-area entry replaced.
inline QByteArray withEntry(const QByteArray &bytes, const QString &ref)
{
    QMap<QString, QByteArray> parts;
    jp::readZip(bytes, parts);
    QByteArray workbook = parts.value(QStringLiteral("xl/workbook.xml"));
    const qsizetype at = workbook.indexOf("<oleSize");
    if (at >= 0) workbook.remove(at, workbook.indexOf("/>", at) + 2 - at);
    workbook.replace("</workbook>", "<oleSize ref=\"" + ref.toUtf8() + "\"/></workbook>");
    parts[QStringLiteral("xl/workbook.xml")] = workbook;
    jp::ZipWriter z;
    for (auto it = parts.begin(); it != parts.end(); ++it) z.add(it.key(), it.value(), true);
    return z.finish();
}

constexpr QRgb kInsideColor = 0xFF00C800, kOutsideColor = 0xFFFF00FF;

// Five rows of five numbers, filled flat: A1:C3 green and the rest (beside and under them) violet.
inline jp::office::sheet::RangeBook bookWithCellsOutsideItsEntry()
{
    jp::office::sheet::RangeBook book;
    for (quint32 r = 0; r < 5; ++r)
        for (quint16 c = 0; c < 5; ++c) {
            jp::office::sheet::RangeCell cell;
            cell.row = r;
            cell.col = c;
            cell.kind = jp::office::sheet::RangeCell::Kind::Number;
            cell.number = 10 * r + c;
            cell.styled = true;
            cell.font.name = QStringLiteral("Calibri");
            cell.fill.pattern = jp::office::sheet::PatternKind::Solid;
            cell.fill.fg = jp::office::sheet::ColorSpec::fromRgb(r < 3 && c < 3 ? 0x00C800 : 0xFF00FF);
            book.cells.push_back(cell);
        }
    return book;
}

// An object that names A1:C3 in a workbook that uses A1:E5, framed exactly as those 3 by 3 cells are at natural size.
inline std::optional<jp::office::ole::EmbeddedObject> objectWithCellsOutsideItsEntry()
{
    auto object = jp::objects::rangeObjectFromBook(bookWithCellsOutsideItsEntry());
    if (!object) return std::nullopt;
    object->partBytes = withEntry(object->partBytes, QStringLiteral("A1:C3"));
    object->widthEmu = 3 * 64 * 9525;
    object->heightEmu = 3 * 20 * 9525;
    object->previewPng = jp::office::ole::pngOf(jp::objects::sheetPicture(object->partBytes, object->widthEmu, object->heightEmu, jp::office::ole::kPictureScale));
    return object;
}

inline bool hasColor(const QImage &image, QRgb color)
{
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x)
            if (image.pixel(x, y) == color) return true;
    return false;
}

// What a visit that changed a cell of objectWithCellsOutsideItsEntry leaves: the entry as it was, the cells outside it still in the saved workbook, and a picture that shows the green cells and none of the violet ones
// (and, so that the check can fail, the same workbook with an entry that takes in the violet cells does show them). Caller checks QTest::currentTestFailed().
inline void checkTheEntryHidesTheRest(const QByteArray &bytes, const QByteArray &png, qint64 widthEmu, qint64 heightEmu)
{
    QMap<QString, QByteArray> parts;
    QVERIFY(jp::readZip(bytes, parts));
    QVERIFY2(parts.value(QStringLiteral("xl/workbook.xml")).contains("<oleSize ref=\"A1:C3\"/>"), parts.value(QStringLiteral("xl/workbook.xml")).constData());
    QVERIFY(parts.value(QStringLiteral("xl/worksheets/sheet1.xml")).contains("r=\"E5\""));
    QVERIFY(parts.value(QStringLiteral("xl/worksheets/sheet1.xml")).contains("r=\"A4\""));
    QImage shown;
    QVERIFY(shown.loadFromData(png, "PNG"));
    QVERIFY(hasColor(shown, kInsideColor));
    QVERIFY(!hasColor(shown, kOutsideColor));
    jp::crunch::SheetPictureRequest request;
    request.size = QSize(int(std::ceil(double(widthEmu) / jp::office::ole::kEmuPerPoint * jp::office::ole::kPictureScale)), int(std::ceil(double(heightEmu) / jp::office::ole::kEmuPerPoint * jp::office::ole::kPictureScale)));
    request.visibleArea = true;
    const jp::crunch::SheetPictureResult same = jp::crunch::paintSheetPicture(bytes, request);
    QVERIFY(!same.image.isNull());
    QVERIFY(!hasColor(same.image, kOutsideColor));
    const jp::crunch::SheetPictureResult wider = jp::crunch::paintSheetPicture(withEntry(bytes, QStringLiteral("A1:E5")), request);
    QVERIFY(!wider.image.isNull());
    QVERIFY(hasColor(wider.image, kOutsideColor));
}

// The dots (96 to the inch, 0.75 point each) of a size in EMU.
inline int dotsOfEmu(qint64 emu) { return int((emu + 4762) / 9525); }

// Whether a frame of this size (in the points the page keeps) is exactly the size of the cells from A1 over `columns` by `rows` at natural size and 96 dots to the inch: they fill it at natural size (zoom 1), and a frame
// one dot narrower, or one dot lower, draws them smaller.
inline bool frameIsExactly(const QByteArray &package, qint64 widthEmu, qint64 heightEmu, int columns, int rows)
{
    const QSize frame(dotsOfEmu(widthEmu), dotsOfEmu(heightEmu));
    auto zoomAt = [&](QSize size) {
        jp::crunch::SheetPictureRequest request;
        request.size = size;
        request.wholeSheetRange = false;
        request.range = jp::grid::GridRange{0, 0, rows - 1, columns - 1};
        const jp::crunch::SheetPictureResult drawn = jp::crunch::paintSheetPicture(package, request);
        return drawn.image.isNull() ? -1.0 : drawn.zoom;
    };
    return zoomAt(frame) == 1.0 && zoomAt(QSize(frame.width() - 1, frame.height())) < 1.0 && zoomAt(QSize(frame.width(), frame.height() - 1)) < 1.0;
}

// The frame, in EMU, the wide and tall range of wideTallRangeObject has to have: the sum of its column widths and of its row heights as the grid makes them in dots, at 0.75 point to a dot.
inline QSize wideTallFrameEmu()
{
    int width = 0, height = 0;
    for (double w : {30.0, 20.0, 12.0}) width += jp::grid::GridSheet::columnPixels(w, 7);
    for (double h : {40.0, 15.0, 60.0, 15.0}) height += jp::grid::GridSheet::rowPixels(h);
    return QSize(width * 9525, height * 9525);
}

} // namespace pagesheet
