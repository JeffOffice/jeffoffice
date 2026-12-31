// Tests of JeffCrunch's window with a workbook of the older binary format (.xls): it opens and shows, the formulas are worked out, what is not read is said, and saving asks for a
// new name ending in .xlsx and never offers the file the workbook came from. Every workbook is built here, in a temporary folder.
#include "../sheet/xlshelpers.h"
#include "../chartfilehelpers.h"
#include "../chartlookhelpers.h"
#include "app/crunchinfo.h"
#include "app/anchordialogs.h"
#include "app/crunchwindow.h"
#include "io/cfb.h"
#include "io/zip.h"
#include "office/officecrypt.h"
#include "sheet/sheetcrypt.h"
#include "savedok.h"
#include "app/oldformat.h"
#include "app/settings.h"
#include "app/theme.h"
#include "app/sheettabs.h"
#include "core/appinfo.h"
#include "sheetedit/editsession.h"
#include "core/fonts.h"
#include "grid/gridview.h"
#include "core/sheetobjects.h"

#include "office/odfcrypt.h"
#include "office/macroparts.h"
#include "office/package.h"
#include "office/chart_write.h"
#include "../privacyhooks.h"
#include "app/versionstore.h"
#include "app/packandgo.h"
#include "app/recovery.h"
#include "ole/embedobj.h"
#include "sheet/oldkept.h"
#include "sheet/drawing.h"
#include "sheet/drawingadd.h"
#include "sheet/sheetreader.h"
#include "sheet/xlschart.h"
#include <QDomDocument>
#include <QRegularExpression>
#include <QApplication>
#include <QBuffer>
#include <QImage>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QScopeGuard>

using namespace jp;

namespace {

struct Window {
    CrunchWindow w;
    QStringList told;
    Window()
    {
        w.setNotifier([this](const QString &title, const QString &text) { told << title + QStringLiteral(": ") + text; });
        w.resize(1100, 640);
        w.show();
    }
    bool open(const QString &path)
    {
        QSignalSpy first(&w, &CrunchWindow::firstScreenShown), done(&w, &CrunchWindow::calculationFinished), loaded(&w, &CrunchWindow::loadFinished);
        if (!w.openFile(path)) return false;
        return first.wait(20000) && (loaded.count() > 0 || loaded.wait(20000)) && (done.count() > 0 || done.wait(20000));
    }
};

// What a saved copy's text boxes come to once its file is read back into the drawing model (not strings of the file): for each box its words by paragraph with each run's text, font, size, weight,
// and color, the alignment of each paragraph, the fill and outline, the insets, the place of words up and down, and the cell the box begins in.
struct BoxModel {
    QString name, fill, line, anchorAt, insets;
    qint64 lineWidth = 0;
    QStringList paragraphs;   // "algn: run|run": each run "text/font/size/bold/color"
    int col = -1, row = -1;
    qint64 colOff = 0, rowOff = 0;
    QString toString() const { return name + QLatin1Char(';') + fill + QLatin1Char(';') + line + QLatin1Char(';') + QString::number(lineWidth) + QLatin1Char(';') + insets + QLatin1Char(';') + anchorAt + QLatin1Char(';') + paragraphs.join(QLatin1Char('~')); }
};

QDomElement childOf(const QDomElement &e, const char *local)
{
    for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement())
        if (c.localName() == QLatin1String(local)) return c;
    return QDomElement();
}

QString colorOf(const QDomElement &fillParent)
{
    const QDomElement solid = childOf(fillParent, "solidFill");
    return solid.isNull() ? QStringLiteral("none") : childOf(solid, "srgbClr").attribute(QStringLiteral("val")).toUpper();
}

QVector<BoxModel> boxesOf(const jp::office::sheet::SheetDrawing &drawing)
{
    QVector<BoxModel> out;
    for (const jp::office::sheet::DrawingObject &o : drawing.objects) {
        BoxModel m;
        m.name = o.name;
        m.col = int(o.anchor.from.col);
        m.row = int(o.anchor.from.row);
        m.colOff = o.anchor.from.colOff;
        m.rowOff = o.anchor.from.rowOff;
        const QDomElement spPr = childOf(o.element, "spPr"), body = childOf(o.element, "txBody"), bodyPr = childOf(body, "bodyPr");
        m.fill = colorOf(spPr);
        const QDomElement ln = childOf(spPr, "ln");
        m.line = colorOf(ln);
        m.lineWidth = ln.attribute(QStringLiteral("w")).toLongLong();
        m.insets = bodyPr.attribute(QStringLiteral("lIns")) + QLatin1Char(',') + bodyPr.attribute(QStringLiteral("tIns")) + QLatin1Char(',') + bodyPr.attribute(QStringLiteral("rIns")) + QLatin1Char(',') + bodyPr.attribute(QStringLiteral("bIns"));
        m.anchorAt = bodyPr.attribute(QStringLiteral("anchor"));
        for (QDomElement p = body.firstChildElement(); !p.isNull(); p = p.nextSiblingElement()) {
            if (p.localName() != QLatin1String("p")) continue;
            QStringList runs;
            for (QDomElement r = p.firstChildElement(); !r.isNull(); r = r.nextSiblingElement()) {
                if (r.localName() != QLatin1String("r")) continue;
                const QDomElement rPr = childOf(r, "rPr");
                runs << childOf(r, "t").text() + QLatin1Char('/') + childOf(rPr, "latin").attribute(QStringLiteral("typeface")) + QLatin1Char('/') + rPr.attribute(QStringLiteral("sz")) + QLatin1Char('/')
                            + rPr.attribute(QStringLiteral("b"), QStringLiteral("0")) + QLatin1Char('/') + colorOf(rPr);
            }
            m.paragraphs << childOf(p, "pPr").attribute(QStringLiteral("algn"), QStringLiteral("l")) + QLatin1Char(':') + runs.join(QLatin1Char('|'));
        }
        out << m;
    }
    return out;
}

// The text boxes of a saved .xlsx, read as the drawing model of its first sheet.
QVector<BoxModel> boxesOfXlsx(const QByteArray &bytes, QString *why)
{
    jp::office::Package package;
    if (!package.readLazy(bytes, why)) return {};
    const QString part = jp::office::sheet::drawingPartOf(package, QStringLiteral("/xl/worksheets/sheet1.xml"));
    jp::office::sheet::SheetDrawing drawing;
    if (part.isEmpty() || !jp::office::sheet::readDrawing(package, part, &drawing, why)) return {};
    return boxesOf(drawing);
}

// The text boxes of a saved .ods, read by the program's own reader of the file into the sheet's drawing, and that as the model.
QVector<BoxModel> boxesOfOds(const QString &path, QString *why)
{
    jp::office::sheet::Workbook book;
    jp::office::sheet::Sheet sheet;
    if (!book.openFile(path, why) || !book.readSheet(0, &sheet)) return {};
    QByteArray anchors;
    for (const QByteArray &a : std::as_const(sheet.importedDrawing.anchors)) anchors += a;
    const std::shared_ptr<QDomDocument> parsed = jp::office::sheet::parseDrawing(jp::office::sheet::newDrawingXml(anchors), why);
    jp::office::sheet::SheetDrawing drawing;
    if (!parsed || !jp::office::sheet::readDrawing(jp::office::Package(), QStringLiteral("/d.xml"), &drawing, why, parsed)) return {};
    return boxesOf(drawing);
}

// A workbook with the number 7 in A1, protected with the password (a small number of rounds of hashing, as the tests need).
QByteArray protectedBook(const QString &password)
{
    jp::office::EncryptOptions options;
    options.spinCount = 20;
    const QByteArray sheet = sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>7</v></c></row>"));
    return jp::office::encryptPackage(sheettest::buildXlsx({sheet}), password, options);
}

jp::office::sheet::PasswordNeed passwordNeedOf(const QString &path, const QString &password)
{
    jp::office::sheet::Workbook wb;
    jp::office::sheet::Limits limits;
    limits.password = password;
    QString why;
    (void)wb.openFile(path, &why, limits);
    return wb.passwordNeed();
}

// A1 of the first sheet of the file, opened with the password, as the tests show a value ("" if it could not be opened).
QString valueOf(const QString &path, const QString &password)
{
    jp::office::sheet::Workbook wb;
    jp::office::sheet::Limits limits;
    limits.password = password;
    QString why;
    if (!wb.openFile(path, &why, limits)) return QStringLiteral("(") + why + QLatin1Char(')');
    jp::office::sheet::Sheet s;
    if (!wb.readSheet(0, &s)) return QStringLiteral("(not read)");
    return sheettest::show(s, wb.sharedStrings(), QStringLiteral("A1"));
}

// Saves in place and waits until it is written.
bool saveAndWait(CrunchWindow &w)
{
    QSignalSpy saved(&w, &CrunchWindow::saved);
    if (!w.save()) return false;
    return saved.count() > 0 || saved.wait(20000);
}

struct Folder {
    QTemporaryDir dir;
    QString write(const QString &name, const QByteArray &bytes)
    {
        const QString path = dir.filePath(name);
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly)) return QString();
        f.write(bytes);
        return path;
    }
};

// The keys of a standard command on this computer (Cmd+S on a Mac, Ctrl+S elsewhere), pressed in the window.
void pressStandard(QWidget *w, QKeySequence::StandardKey command)
{
    const QKeySequence keys(command);
    const QKeyCombination k = keys[0];
    QTest::keyClick(w, k.key(), k.keyboardModifiers());
}

// A window with a workbook of the old form (or another) open from a folder of its own, a file dialog that answers what the test says and remembers what it was asked, and what was
// said to the person.
struct OldWindow {
    Folder folder;
    Window win;
    QString path;
    QByteArray original;
    QString answer;
    QStringList asked, filters, lossQuestions;
    OldWindow()
    {
        win.w.setSavePicker([this](const QString &start, const QString &filter) {
            asked << start;
            filters << filter;
            return answer;
        });
        // (what a copy would leave out is asked about before it is made: the question is remembered and answered Continue, as a person who goes on would)
        win.w.setLossAsker([this](const QString &, const QString &text) {
            lossQuestions << text;
            return CrunchWindow::LossAnswer::Continue;
        });
        // (a question about a file another program changed is never asked of these: if it were, the test would wait for a person)
        win.w.setChangedAsker([this](const QString &name) {
            told << QStringLiteral("changed: ") + name;
            return CrunchWindow::ChangedAnswer::Cancel;
        });
    }
    QStringList &told = win.told;
    bool open(const QByteArray &bytes, const QString &name = QStringLiteral("old.xls"))
    {
        original = bytes;
        path = folder.write(name, bytes);
        return win.open(path) && activate();
    }
    // The window is the active one, as shortcuts are looked for in the active window only.
    bool activate()
    {
        win.w.activateWindow();
        return QTest::qWaitForWindowActive(&win.w);
    }
    grid::GridView *view() { return win.w.view(); }
    void select(quint32 row, quint32 col) { view()->selectCell(row, col); }
    // Types into the selected cell as a person does: the first character at the grid, the rest into the cell's line, then Enter.
    void enter(const QString &text)
    {
        QTest::keyClick(view(), text.at(0).toLatin1());
        if (text.size() > 1) QTest::keyClicks(win.w.cellEditor(), text.mid(1));
        QTest::keyClick(win.w.cellEditor(), Qt::Key_Return);
    }
    bool settle() { return QTest::qWaitFor([&] { return !win.w.isCalculating(); }, 20000); }
    bool originalIsUntouched() const
    {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) && f.readAll() == original;
    }
    // A copy of a file written, under another name (a file that is open in a window is not opened in a second: the copy is).
    QString copyOfSaved(const QString &name, const QString &copy)
    {
        QFile f(folder.dir.filePath(name));
        if (!f.open(QIODevice::ReadOnly)) return QString();
        return folder.write(copy, f.readAll());
    }
};

// A workbook of the old form: A1 = 2, A2 = 3, A3 = SUM(A1:A2) (its stored result wrong on purpose), and the text "hello" in B1.
// (the record that gives the workbook, or a sheet, its name in a macro project)
QByteArray codeNameRecord(const QString &name)
{
    QByteArray data;
    data.append(char(name.size() & 0xFF)).append(char(name.size() >> 8)).append(char(0)).append(name.toLatin1());
    return xlstest::rec(0x01BA, data);
}

// With `codes`: the names the workbook and its sheet have in a macro project (ThisWorkbook and Sheet1); with `userFunction`: a name with no formula, as the old form has for a function a macro project holds
// ("DoubleIt"), and a cell that calls it.
QByteArray oldBook(bool codes = false, bool userFunction = false)
{
    xlstest::Book b;
    b.after(xlstest::sst({QStringLiteral("hello")}) + (userFunction ? xlstest::name(QStringLiteral("DoubleIt"), QByteArray()) : QByteArray()));
    if (codes) b.globals(codeNameRecord(QStringLiteral("ThisWorkbook")));
    QByteArray records = xlstest::number(0, 0, 2) + xlstest::labelSst(0, 1, 0) + xlstest::number(1, 0, 3) + xlstest::formulaNumber(2, 0, xlstest::tArea(0, 0, 1, 0) + xlstest::tFuncVar(4, 1, 0x40), 99);
    if (userFunction) records += xlstest::formulaNumber(3, 0, xlstest::tName(1) + xlstest::tRef(2, 0) + xlstest::tFuncVar(255, 2, 0x40), 0);
    if (codes) records += codeNameRecord(QStringLiteral("Sheet1"));
    b.sheet(QStringLiteral("S"), records);
    return b.file();
}


// An old workbook with one chart under its cells: two series, and one group of the kind given (0x103F is a surface, 0x1017 columns); `threeD` adds the record that gives the group depth, which the model has no place for.
QByteArray oldBookWithChart(int groupKind, bool threeD, const QString &chartSheetName = QString(), bool framed = false, bool staleFormat = false, int copies = 1, bool seriesLook = false)
{
    using xlstest::rec;
    using xlstest::W;
    const auto begin = [] { return rec(0x1033); };
    const auto end = [] { return rec(0x1034); };
    const QByteArray zeros(16, '\0');
    // (the frame of the chart area or of the plot area: a line of medium weight and a solid fill, both of the color given, as 0xBBGGRR)
    const auto frame = [&](quint32 color) {
        return rec(0x1032, W().u16(0).u16(2)) + begin() + rec(0x1007, W().u32(color).u16(0).u16(1).u16(0).u16(0x12)) + rec(0x100A, W().u32(color).u32(0).u16(1).u16(0).u16(0).u16(0)) + end();
    };
    const auto ai = [&](int id, int rt, const QByteArray &rgce) { return rec(0x1051, W().u8(id).u8(rt).u16(0).u16(0).u16(rgce.size()).raw(rgce)); };
    const auto ref = [&](int id, int r1, int c1, int r2, int c2) { return ai(id, 2, xlstest::tArea3d(0, r1, c1, r2, c2, false, false)); };
    const auto series = [&](int col) {
        return rec(0x1003, W().u16(1).u16(1).u16(3).u16(3).u16(0).u16(0)) + begin() + ref(0, 0, col, 0, col) + ref(1, 1, col, 3, col) + ref(2, 1, 0, 3, 0) + ai(3, 1, QByteArray())
               + rec(0x1045, W().u16(0))
               + (seriesLook ? rec(0x1006, W().u16(0xFFFF).u16(0).u16(0).u16(0)) + begin() + rec(0x1007, W().u32(col == 1 ? 0x0000FF : 0xFF0000).u16(1).u16(1).u16(0).u16(0x12))
                                     + rec(0x100A, W().u32(col == 1 ? 0x0000FF : 0xFF0000).u32(0).u16(1).u16(0).u16(0).u16(0)) + end()
                             : QByteArray())
               + (staleFormat && col == 1 ? rec(0x1006, W().u16(0xFFFF).u16(0).u16(0).u16(0)) : QByteArray()) + end()
               + (staleFormat && col == 1 ? rec(0x1007, W().u32(0).u16(0).u16(0).u16(0).u16(0)) + rec(0x100A, W().u32(0).u32(0).u16(1).u16(0).u16(0).u16(0)) + rec(0x1009, QByteArray(20, '\0')) : QByteArray());
    };
    const QByteArray kind = groupKind == 0x1017 ? rec(0x1017, W().u16(0).u16(150).u16(0)) : rec(groupKind, W().u16(0).u16(0));
    const QByteArray group = rec(0x1014, zeros + W().u16(0).u16(0).bytes()) + begin() + kind + rec(0x1022, QByteArray(8, '\0')) + (threeD ? rec(0x103A, QByteArray(14, '\0')) : QByteArray()) + end();
    const QByteArray axes = rec(0x1041, W().u16(0).raw(zeros)) + begin() + rec(0x104F, W().u16(2).u16(2).raw(zeros)) + rec(0x101D, W().u16(0).raw(zeros)) + begin() + end() + rec(0x101D, W().u16(1).raw(zeros)) + begin() + end() + group
                             + (framed ? rec(0x1035) + begin() + frame(0x0000FF) + end() : QByteArray()) + end();
    const QByteArray body = rec(0x1001, W().u16(0)) + rec(0x1002, zeros) + begin() + series(1) + series(2) + rec(0x1044, W().u16(0).u16(0)) + axes + (framed ? frame(0x00FF00) : QByteArray()) + end();
    const QByteArray anchor = W().u16(2).u16(3).u16(512).u16(1).u16(128).u16(9).u16(0).u16(16).u16(0);
    const QByteArray sp = QByteArray(W().u32(0x400).u32(0xA00));
    const QByteArray atoms = W().u16(0x0A).u16(0xF00A).u32(sp.size()).raw(sp) + W().u16(0x0000).u16(0xF010).u32(anchor.size()).raw(anchor);
    const QByteArray drawing = rec(0x00EC, W().u16(0x000F).u16(0xF004).u32(atoms.size()).raw(atoms));
    const QByteArray object = rec(0x005D, W().u16(0x15).u16(0x12).u16(5).u16(1).u16(0x6011).u32(0).u32(0).u32(0).u16(0).u16(0));
    xlstest::Book b;
    b.after(xlstest::supbookInternal(1) + xlstest::externSheet({{0, 0, 0}}));
    QByteArray cells = xlstest::dimensions(4, 3) + xlstest::label(0, 1, QStringLiteral("Sales")) + xlstest::label(0, 2, QStringLiteral("Costs"));
    for (int r = 1; r <= 3; ++r) cells += xlstest::label(r, 0, QStringLiteral("c%1").arg(r)) + xlstest::number(r, 1, r * 10) + xlstest::number(r, 2, r * 3);
    if (!chartSheetName.isEmpty()) {
        // (the chart is a sheet of its own, named as the tab shows it, after the sheet that holds its cells)
        b.sheet(QStringLiteral("Data"), cells);
        b.sheet(chartSheetName, body, 0, 2);
        return b.file();
    }
    for (int i = 0; i < copies; ++i) cells += drawing + object + rec(0x0809, W().u16(0x0600).u16(0x0020).u16(1).u16(2).u32(0).u32(6)) + body + rec(0x000A);
    b.sheet(QStringLiteral("Data"), cells);
    return b.file();
}

// An old workbook with one text box on its sheet (four columns and four rows of cells), with the given words, alignment bits, shape properties, runs of formatting, and fonts.
QByteArray oldBookWithTextBox(const QString &words, int flags = 0x0212, const QList<QPair<int, quint32>> &properties = QList<QPair<int, quint32>>(), const QList<QPair<int, int>> &runs = QList<QPair<int, int>>(),
                              const QByteArray &fonts = QByteArray())
{
    xlstest::Book b;
    b.globals(fonts);
    b.sheet(QStringLiteral("S"), xlstest::dimensions(8, 8) + xlstest::number(0, 0, 1) + xlstest::textBox({1, 0, 2, 0, 5, 0, 6, 0}, words, runs, properties, flags));
    return b.file();
}

// An old workbook with the given drawn objects (shapes, lines, and the records that go with them) on its sheet (four columns and four rows of cells).
QByteArray oldBookWithObjects(const QByteArray &records)
{
    xlstest::Book b;
    b.globals(QByteArray());
    b.sheet(QStringLiteral("S"), xlstest::dimensions(8, 8) + xlstest::number(0, 0, 1) + records);
    return b.file();
}

// An old workbook with one picture on its sheet (a small PNG in the store), and `more` records after it (other drawn objects, say).
QByteArray oldBookWithPicture(const QByteArray &more = QByteArray(), const QList<QPair<int, quint32>> &properties = QList<QPair<int, quint32>>(), const QImage &given = QImage())
{
    QImage image = given;
    if (image.isNull()) {
        image = QImage(8, 6, QImage::Format_RGB32);
        image.fill(QColor(30, 160, 90));
    }
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    xlstest::Book b;
    b.after(xlstest::pictureStore({png}));
    b.sheet(QStringLiteral("S"), xlstest::dimensions(8, 8) + xlstest::number(0, 0, 1) + xlstest::pictureShape(1, {1, 0, 2, 0, 4, 0, 6, 0}, properties) + xlstest::drawnObject(8, 1) + more);
    return b.file();
}

// Bytes that are not alike from one stream to the next and are not compressible by a lazy rule: a stream's bytes are told apart from another's in a comparison.
QByteArray bytesOf(int seed, int size)
{
    QByteArray out(size, '\0');
    quint32 x = quint32(seed) * 2654435761u + 12345u;
    for (int i = 0; i < size; ++i) {
        x = x * 1664525u + 1013904223u;
        out[i] = char(x >> 24);
    }
    return out;
}

int addEntry(jp::cfb::File *f, int parent, const QString &name, bool storage, const QByteArray &data = QByteArray())
{
    jp::cfb::Entry e;
    e.name = name;
    e.type = storage ? jp::cfb::Entry::Storage : jp::cfb::Entry::Stream;
    if (storage) e.clsid = bytesOf(int(qHash(name)), 16);
    else e.data = data;
    f->entries << e;
    const int index = int(f->entries.size()) - 1;
    f->entries[parent].children << index;
    return index;
}

// A picture of four colors, one for each quarter, so that where its colors are says whether it is drawn whole and the right way up.
QImage quartersOf(int width = 40, int height = 30)
{
    QImage image(width, height, QImage::Format_RGB32);
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) image.setPixelColor(x, y, y < height / 2 ? (x < width / 2 ? QColor(220, 30, 30) : QColor(30, 200, 40)) : (x < width / 2 ? QColor(40, 50, 220) : QColor(230, 220, 30)));
    return image;
}

QByteArray pngOf(const QImage &image)
{
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return png;
}

// What an embedded object's storage holds (made-up bytes, told apart by their seed).
constexpr int kOleDataBytes = 3000;

// The CompObj stream of an object: the header, the user type, the clipboard format, and the program ID.
QByteArray compObjOf(const QString &progId)
{
    xlstest::W w;
    w.raw(QByteArray(28, '\0'));
    const QByteArray type = QByteArray("Object\0", 7);
    w.u32(quint32(type.size())).raw(type).u32(0);
    const QByteArray id = progId.toLatin1() + QByteArray(1, '\0');
    w.u32(quint32(id.size())).raw(id);
    return w;
}

// An old workbook with one embedded object: a picture of `image` that shows it, the object record that names its storage by `key` (the class `className`, the picture flags `flags`), and the storage
// itself (a storage of that number that holds the object's data, and a CompObj stream with the program ID `compObjId`). `record` replaces the object record; `storage` false leaves the storage out.
QByteArray oldBookWithOle(const QImage &image, quint32 key = 0xA1, const QString &className = QStringLiteral("Package"), int flags = 1, const QByteArray &record = QByteArray(), bool storage = true,
                          const QString &compObjId = QString())
{
    xlstest::Book b;
    b.after(xlstest::pictureStore({pngOf(image)}));
    b.sheet(QStringLiteral("S"), xlstest::dimensions(8, 8) + xlstest::number(0, 0, 1) + xlstest::pictureShape(1, {1, 0, 2, 0, 4, 0, 6, 0}) + (record.isEmpty() ? xlstest::oleObject(1, key, className, flags) : record));
    jp::cfb::File f;
    if (!jp::cfb::read(b.file(), &f)) return QByteArray();
    if (storage) {
        const int o = addEntry(&f, 0, QStringLiteral("MBD%1").arg(key, 8, 16, QLatin1Char('0')).toUpper(), true);
        addEntry(&f, o, QStringLiteral("\x01Ole10Native"), false, bytesOf(int(key) + 5, kOleDataBytes));
        if (!compObjId.isEmpty()) addEntry(&f, o, QStringLiteral("\x01" "CompObj"), false, compObjOf(compObjId));
        const int inner = addEntry(&f, o, QStringLiteral("Inner"), true);
        addEntry(&f, inner, QStringLiteral("Data"), false, bytesOf(int(key) + 6, 64));
    }
    return jp::cfb::write(f);
}

// An old workbook with `count` embedded objects, each a picture (the one picture, whose blip is of kind `blipKind`: 6 a PNG, 5 a JPEG) and an object record that names the storage MBD<key>: the keys are
// 0x100 + i (all 0xA1 with `sameKey`). A storage holds `dataBytes` bytes and a CompObj stream with the program ID `compObj` (the stream's own bytes; none by default is "Package"). `hidden` sets the
// picture's property that hides it. `nest` puts the data under that many storages inside the object's storage.
QByteArray oldBookWithOles(const QByteArray &picture, int blipKind, int count, int dataBytes = kOleDataBytes, bool hidden = false, const QByteArray &compObj = QByteArray(), int nest = 0, bool sameKey = false)
{
    xlstest::Book b;
    b.after(xlstest::pictureStore({picture}, blipKind));
    QByteArray sheet = xlstest::dimensions(8, 8) + xlstest::number(0, 0, 1);
    for (int i = 0; i < count; ++i) {
        const quint32 key = sameKey ? 0xA1 : quint32(0x100 + i);
        QList<QPair<int, quint32>> props;
        if (hidden) props << QPair<int, quint32>(0x03BF, 0x00020002);
        sheet += xlstest::pictureShape(1, {1, 0, 2, 0, 4, 0, 6, 0}, props) + xlstest::oleObject(1 + i, key, QStringLiteral("Item"), 1);
    }
    b.sheet(QStringLiteral("S"), sheet);
    jp::cfb::File f;
    if (!jp::cfb::read(b.file(), &f)) return QByteArray();
    for (int i = 0; i < (sameKey ? 1 : count); ++i) {
        const quint32 key = sameKey ? 0xA1 : quint32(0x100 + i);
        const int o = addEntry(&f, 0, QStringLiteral("MBD%1").arg(key, 8, 16, QLatin1Char('0')).toUpper(), true);
        addEntry(&f, o, QStringLiteral("\x01Ole10Native"), false, bytesOf(i + 5, dataBytes));
        addEntry(&f, o, QStringLiteral("\x01" "CompObj"), false, compObj.isEmpty() ? compObjOf(QStringLiteral("Package")) : compObj);
        int parent = o;
        for (int d = 0; d < nest; ++d) parent = addEntry(&f, parent, QStringLiteral("N%1").arg(d), true);
        if (nest > 0) addEntry(&f, parent, QStringLiteral("Deep"), false, bytesOf(77, 40));
    }
    return jp::cfb::write(f);
}

// The compound file of an old workbook that holds a macro project (a storage with modules, one stream of them long enough to lie in whole sectors and one short enough for the small-stream area)
// and `objects` embedded objects (a storage each, with a nested storage), and one other storage that is not kept.
QByteArray oldBookWithKept(int objects = 2, bool project = true, bool userFunction = false, bool streams = true)
{
    jp::cfb::File f;
    if (!jp::cfb::read(oldBook(true, userFunction), &f)) return QByteArray();
    if (project) {
        const int p = addEntry(&f, 0, QStringLiteral("_VBA_PROJECT_CUR"), true);
        addEntry(&f, p, QStringLiteral("PROJECT"), false, bytesOf(1, 300));
        addEntry(&f, p, QStringLiteral("PROJECTwm"), false, bytesOf(2, 40));
        const int v = addEntry(&f, p, QStringLiteral("VBA"), true);
        if (streams) addEntry(&f, v, QStringLiteral("dir"), false, bytesOf(3, 9000));
        if (streams) addEntry(&f, v, QStringLiteral("_VBA_PROJECT"), false, bytesOf(4, 7));
        addEntry(&f, v, QStringLiteral("Module1"), false, bytesOf(5, 20000));
    }
    for (int i = 0; i < objects; ++i) {
        const int o = addEntry(&f, 0, QStringLiteral("MBD%1").arg(quint32(0x1000 + i), 8, 16, QLatin1Char('0')), true);
        addEntry(&f, o, QStringLiteral("\x01Ole10Native"), false, bytesOf(10 + i, 5000 + 700 * i));
        addEntry(&f, o, QStringLiteral("\x01" "CompObj"), false, bytesOf(20 + i, 100));
        const int n = addEntry(&f, o, QStringLiteral("Inner"), true);
        addEntry(&f, n, QStringLiteral("Data"), false, bytesOf(30 + i, 64));
    }
    const int other = addEntry(&f, 0, QStringLiteral("Other"), true);
    addEntry(&f, other, QStringLiteral("Stuff"), false, bytesOf(99, 50));
    return jp::cfb::write(f);
}

// The records of a workbook stream, as (id, bytes), from the first to the end of the stream (the padding of a stream of the smallest size is not a record).
QList<QPair<quint16, QByteArray>> recordsOf(const QByteArray &stream)
{
    QList<QPair<quint16, QByteArray>> out;
    qsizetype at = 0;
    while (at + 4 <= stream.size()) {
        const quint16 id = quint16(quint8(stream[at]) | (quint8(stream[at + 1]) << 8));
        const qsizetype len = quint8(stream[at + 2]) | (quint8(stream[at + 3]) << 8);
        if (id == 0 || at + 4 + len > stream.size()) break;
        out.append({id, stream.mid(at + 4, len)});
        at += 4 + len;
    }
    return out;
}

// Every stream under the kept storages of a compound file, by its path, as bytes (the storages that are not kept are not in it).
QMap<QString, QByteArray> keptStreamsOf(const QByteArray &file)
{
    QMap<QString, QByteArray> out;
    jp::cfb::File f;
    if (!jp::cfb::read(file, &f)) return out;
    for (const QString &path : f.streamPaths())
        if (jp::office::sheet::isKeptStorageName(path.section(QLatin1Char('/'), 0, 0))) out.insert(path, f.stream(path));
    return out;
}

QByteArray readAll(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

// The same streams as a compound file of a macro project holds them (its root is the project's storage).
QMap<QString, QByteArray> projectStreamsOf(const QMap<QString, QByteArray> &kept)
{
    QMap<QString, QByteArray> out;
    const QString prefix = QStringLiteral("_VBA_PROJECT_CUR/");
    for (auto it = kept.begin(); it != kept.end(); ++it)
        if (it.key().startsWith(prefix)) out.insert(it.key().mid(prefix.size()), it.value());
    return out;
}

// An old workbook that arrives with one pivot table, as small as the reader needs to see one: the cells the table shows (A3:B5, with its headings), the table's view record and one field record on
// the sheet, the stream number in the workbook's own part, and the cache's storage with its one stream (the cache's definition record). The records are the right kinds with plausible bodies, not a
// full table: the numbers inside them are not worked out by anything here.
QByteArray oldBookWithPivot(bool cache = true)
{
    xlstest::Book b;
    b.after(xlstest::sst({QStringLiteral("Region"), QStringLiteral("Total"), QStringLiteral("North"), QStringLiteral("South")}) + xlstest::rec(0x00D5, QByteArray("\x01\x00", 2)));
    QByteArray view(44, '\0');
    view[0] = 2;   // first row of the table
    view[2] = 4;   // last row
    view[6] = 1;   // last column
    view[8] = 2;   // first heading row
    QByteArray records = xlstest::dimensions(6, 3) + xlstest::labelSst(2, 0, 0) + xlstest::labelSst(2, 1, 1) + xlstest::labelSst(3, 0, 2) + xlstest::number(3, 1, 5) + xlstest::labelSst(4, 0, 3)
                         + xlstest::number(4, 1, 7);
    records += xlstest::rec(0x00B0, view) + xlstest::rec(0x00B1, QByteArray(10, '\0'));
    b.sheet(QStringLiteral("S"), records);
    jp::cfb::File f;
    if (!jp::cfb::read(b.file(), &f)) return QByteArray();
    if (cache) {
        const int c = addEntry(&f, 0, QStringLiteral("_SX_DB_CUR"), true);
        addEntry(&f, c, QStringLiteral("0001"), false, xlstest::rec(0x00C6, QByteArray(20, '\0')) + xlstest::rec(0x0122, QByteArray(10, '\0')));
    }
    return jp::cfb::write(f);
}

// What a file written holds of a pivot table: the view records of its sheets, the cache's stream number in its workbook part, the cache's records, and any storage or part named for one.
QStringList pivotLeftoversOf(const QByteArray &file)
{
    QStringList found;
    jp::cfb::File f;
    if (!jp::cfb::read(file, &f)) return QStringList{QStringLiteral("(not a compound file)")};
    for (const QString &path : f.streamPaths()) {
        if (path.contains(QLatin1String("_SX_DB"))) found << path;
        if (path.contains(QLatin1Char('/'))) continue;
        for (const auto &r : recordsOf(f.stream(path)))
            if (r.first == 0x00B0 || r.first == 0x00B1 || r.first == 0x00D5 || r.first == 0x00C6 || r.first == 0x0122) found << path + QStringLiteral(": record ") + QString::number(r.first, 16);
    }
    for (const auto &e : f.entries)
        if (e.name.contains(QLatin1String("_SX_DB"))) found << e.name;
    return found;
}

} // namespace

class CrunchXlsTests : public QObject {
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
    }

    // A workbook of the older form opens as a new one does: its sheets as tabs, its cells shown, its formulas worked out from the constants (the stored result here is wrong on
    // purpose), and nothing said when there is nothing it does not read.
    void anOldWorkbookOpensAndItsFormulasAreWorkedOut()
    {
        Folder folder;
        Window win;
        xlstest::Book b;
        b.sheet(QStringLiteral("Data"), xlstest::number(0, 0, 2) + xlstest::number(1, 0, 3) + xlstest::formulaNumber(2, 0, xlstest::tArea(0, 0, 1, 0) + xlstest::tFuncVar(4, 1, 0x40), 99));
        b.sheet(QStringLiteral("Hidden"), xlstest::number(0, 0, 1), 1);
        QVERIFY(win.open(folder.write(QStringLiteral("old.xls"), b.file())));
        QVERIFY(win.w.hasWorkbook());
        QCOMPARE(win.w.shownSheets().size(), 1);   // (the hidden sheet is kept out)
        grid::GridView *v = win.w.view();
        v->selectCell(2, 0);
        QCOMPARE(v->activeCellText(), QStringLiteral("=SUM(A1:A2)"));
        QCOMPARE(v->sheet().valueOf(2, 0, *v->sheet().cellAt(2, 0)).debug(), QStringLiteral("n:5"));
        QVERIFY2(win.told.isEmpty(), qPrintable(win.told.join(QLatin1Char('\n'))));
    }

    // What the file has that is not read is said once, in plain words, as the workbook opens.
    void whatIsNotReadIsSaid()
    {
        Folder folder;
        Window win;
        xlstest::Book b;
        b.sheet(QStringLiteral("Data"), xlstest::number(0, 0, 2) + xlstest::rec(0x005D, QByteArray(20, '\0')) + xlstest::noteObjects(1, {QStringLiteral("a note")}, 6) + xlstest::noteRec(0, 0, false, 1, QStringLiteral("Ann"))
                                           + xlstest::rec(0x001C, QByteArray(20, '\0')));
        QVERIFY(win.open(folder.write(QStringLiteral("pictures.xls"), b.file())));
        QCOMPARE(win.told.size(), 1);
        QVERIFY2(win.told.first().contains(QLatin1String("pictures and other drawing objects")), qPrintable(win.told.first()));
        QVERIFY2(!win.told.first().contains(QLatin1String("comments")), qPrintable(win.told.first()));   // (notes are read)
        QVERIFY(win.w.hasWorkbook());
        // (the note is read: one, with its words; the record that names no shape is none)
        const auto notes = win.w.session()->anchors().notes(0);
        QCOMPARE(notes.size(), size_t(1));
        QCOMPARE(notes.begin()->second.text, QStringLiteral("a note"));
    }

    // A workbook that asks for a password: the window asks for it, and a person who cancels leaves nothing open and is told nothing.
    void anEncryptedWorkbookAsksForItsPassword()
    {
        Folder folder;
        Window win;
        xlstest::Book b;
        b.globals(xlstest::rec(0x002F, xlstest::W().u16(1).u16(1).u16(1).raw(QByteArray(48, 'x'))));   // (a salt and a check that no password fits)
        b.sheet(QStringLiteral("S"), xlstest::number(0, 0, 1));
        const QString path = folder.write(QStringLiteral("locked.xls"), b.file());
        QStringList asked;
        win.w.anchorHooks().filePasswordAsker = [&asked](FilePasswordRequest *r) {
            asked << QStringLiteral("%1:%2").arg(r->file).arg(r->wrong ? "again" : "first");
            if (asked.size() == 2) return false;   // (cancelled the second time)
            r->password = QStringLiteral("no");
            return true;
        };
        QSignalSpy loaded(&win.w, &CrunchWindow::loadFinished);
        QVERIFY(win.w.openFile(path));
        QVERIFY(loaded.wait(20000));
        QCOMPARE(loaded.first().first().toBool(), false);
        QCOMPARE(asked, (QStringList{QStringLiteral("locked.xls:first"), QStringLiteral("locked.xls:again")}));
        QVERIFY(!win.w.hasWorkbook());
        QCOMPARE(win.told.size(), 0);
    }

    // The right password opens the workbook, after a wrong one is refused.
    void aProtectedWorkbookOpensWithItsPassword()
    {
        Folder folder;
        const QString path = folder.write(QStringLiteral("secret.xlsx"), protectedBook(QStringLiteral("open up")));
        Window win;
        QStringList asked;
        win.w.anchorHooks().filePasswordAsker = [&asked](FilePasswordRequest *r) {
            asked << (r->wrong ? QStringLiteral("again") : QStringLiteral("first"));
            r->password = asked.size() == 1 ? QStringLiteral("not it") : QStringLiteral("open up");
            return true;
        };
        QVERIFY(win.open(path));
        QCOMPARE(asked, (QStringList{QStringLiteral("first"), QStringLiteral("again")}));
        QVERIFY(win.w.hasWorkbook());
        QCOMPARE(win.w.view()->sheet().valueOf(0, 0, *win.w.view()->sheet().cellAt(0, 0)).debug(), QStringLiteral("n:7"));
        QCOMPARE(win.told.size(), 0);
    }

    // A workbook opened with a password is saved with it again, and a changed value is in the file; Protect with Password changes the password, and removing it saves the workbook plain.
    void aProtectedWorkbookIsSavedProtected()
    {
        Folder folder;
        const QString path = folder.write(QStringLiteral("secret.xlsx"), protectedBook(QStringLiteral("open up")));
        Window win;
        win.w.anchorHooks().filePasswordAsker = [](FilePasswordRequest *r) {
            r->password = QStringLiteral("open up");
            return true;
        };
        QVERIFY(win.open(path));
        win.w.view()->selectCell(0, 0);
        QTest::keyClick(win.w.view(), '9');
        QTest::keyClick(win.w.cellEditor(), Qt::Key_Return);
        QVERIFY(saveAndWait(win.w));
        QCOMPARE(passwordNeedOf(path, QString()), jp::office::sheet::PasswordNeed::Needed);
        QCOMPARE(passwordNeedOf(path, QStringLiteral("other")), jp::office::sheet::PasswordNeed::Wrong);
        QCOMPARE(valueOf(path, QStringLiteral("open up")), QStringLiteral("n:9"));
        // a new password: the file is saved with it, though nothing else changed
        win.w.anchorHooks().setFilePasswordAsker = [](SetFilePasswordRequest *r) {
            r->password = QStringLiteral("second");
            return true;
        };
        win.w.act("protect.password")->trigger();
        QVERIFY(win.w.isWindowModified());
        QVERIFY(saveAndWait(win.w));
        QCOMPARE(passwordNeedOf(path, QStringLiteral("open up")), jp::office::sheet::PasswordNeed::Wrong);
        QCOMPARE(valueOf(path, QStringLiteral("second")), QStringLiteral("n:9"));
        // and with the password removed, it is plain
        win.w.anchorHooks().setFilePasswordAsker = [](SetFilePasswordRequest *r) {
            r->remove = true;
            return true;
        };
        win.w.act("protect.password")->trigger();
        QVERIFY(saveAndWait(win.w));
        QCOMPARE(passwordNeedOf(path, QString()), jp::office::sheet::PasswordNeed::None);
        QCOMPARE(valueOf(path, QString()), QStringLiteral("n:9"));
        QCOMPARE(win.told.size(), 0);
    }

    // A copy of a protected workbook as .xls, .ods, or .ots is protected with the same password, and says nothing (no question of an unprotected copy is asked).
    void aProtectedWorkbookSavedAsAnXlsOrOpenDocumentCopyIsProtected()
    {
        Folder folder;
        const QString path = folder.write(QStringLiteral("secret.xlsx"), protectedBook(QStringLiteral("pw")));
        Window win;
        win.w.anchorHooks().filePasswordAsker = [](FilePasswordRequest *r) {
            r->password = QStringLiteral("pw");
            return true;
        };
        QVERIFY(win.open(path));
        QStringList said;
        win.w.setLossAsker([&](const QString &, const QString &text) {
            said << text;
            return CrunchWindow::LossAnswer::Cancel;
        });
        for (const char *name : {"copy.xls", "copy.ods", "copy.ots"}) {
            const QString copy = folder.dir.filePath(QString::fromLatin1(name));
            QVERIFY(win.w.saveAs(copy, true));
            QTRY_VERIFY_WITH_TIMEOUT(!win.w.isSaving(), 60000);
            QVERIFY2(said.isEmpty(), name);
            QVERIFY(QFile::exists(copy));
            QFile in(copy);
            QVERIFY(in.open(QIODevice::ReadOnly));
            const QByteArray bytes = in.readAll();
            if (QByteArray(name).endsWith(".xls")) {
                QVERIFY(bytes.startsWith(QByteArray::fromHex("d0cf11e0a1b11ae1")));
                QCOMPARE(valueOf(copy, QStringLiteral("pw")), QStringLiteral("n:7"));
            } else {
                QVERIFY(bytes.startsWith("PK"));
                QVERIFY(jp::office::odfEncrypted(bytes));
            }
            QCOMPARE(passwordNeedOf(copy, QString()), jp::office::sheet::PasswordNeed::Needed);
            QCOMPARE(passwordNeedOf(copy, QStringLiteral("other")), jp::office::sheet::PasswordNeed::Wrong);
            QCOMPARE(passwordNeedOf(copy, QStringLiteral("pw")), jp::office::sheet::PasswordNeed::None);
        }
    }

    // A file protected only with the password every program knows opens with no question, says nothing of a password of the person's (no Remove, no warning on a copy), and is saved the way it came.
    void aFileWithOnlyTheDefaultPasswordIsSavedTheWayItCame()
    {
        Folder folder;
        jp::office::EncryptOptions options;
        options.spinCount = 20;
        const QByteArray sheet = sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>7</v></c></row>"));
        const QString path = folder.write(QStringLiteral("shared.xlsx"), jp::office::encryptPackage(sheettest::buildXlsx({sheet}), jp::office::defaultPassword(), options));
        Window win;
        bool asked = false, warned = false, hadPassword = true;
        win.w.anchorHooks().filePasswordAsker = [&asked](FilePasswordRequest *) {
            asked = true;
            return false;
        };
        win.w.setLossAsker([&warned](const QString &, const QString &) {
            warned = true;
            return CrunchWindow::LossAnswer::Continue;
        });
        QVERIFY(win.open(path));
        QVERIFY(!asked);
        win.w.anchorHooks().setFilePasswordAsker = [&hadPassword](SetFilePasswordRequest *r) {
            hadPassword = r->hasPassword;
            return false;
        };
        win.w.act("protect.password")->trigger();
        QVERIFY(!hadPassword);
        QVERIFY(win.w.saveAs(folder.dir.filePath(QStringLiteral("copy.ods"))));
        QTRY_VERIFY_WITH_TIMEOUT(!win.w.isSaving(), 60000);
        QVERIFY(!warned);
        win.w.view()->selectCell(0, 0);
        QTest::keyClick(win.w.view(), '5');
        QTest::keyClick(win.w.cellEditor(), Qt::Key_Return);
        QVERIFY(saveAndWait(win.w));
        QFile in(path);
        QVERIFY(in.open(QIODevice::ReadOnly));
        QCOMPARE(in.read(4), QByteArray("\xD0\xCF\x11\xE0"));   // (still enciphered)
        QCOMPARE(valueOf(path, QString()), QStringLiteral("n:5"));
        QVERIFY(!asked && !warned);
    }

    // A protected file that another program changed since it was opened is told to be changed, though its bytes are not the package's.
    void aProtectedFileChangedByAnotherProgramIsNoticed()
    {
        Folder folder;
        const QString path = folder.write(QStringLiteral("secret.xlsx"), protectedBook(QStringLiteral("pw")));
        Window win;
        win.w.anchorHooks().filePasswordAsker = [](FilePasswordRequest *r) {
            r->password = QStringLiteral("pw");
            return true;
        };
        QVERIFY(win.open(path));
        QStringList asked;
        win.w.setChangedAsker([&asked](const QString &name) {
            asked << name;
            return CrunchWindow::ChangedAnswer::Cancel;
        });
        // an edit saves with no question while the file is as it was read
        win.w.view()->selectCell(0, 0);
        QTest::keyClick(win.w.view(), '8');
        QTest::keyClick(win.w.cellEditor(), Qt::Key_Return);
        QVERIFY(saveAndWait(win.w));
        QVERIFY(asked.isEmpty());
        QCOMPARE(valueOf(path, QStringLiteral("pw")), QStringLiteral("n:8"));
        // another program writes the file; the next save asks, and the answer Cancel leaves what the other program wrote
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write(protectedBook(QStringLiteral("pw")));
        }
        QTest::keyClick(win.w.view(), '9');
        QTest::keyClick(win.w.cellEditor(), Qt::Key_Return);
        QVERIFY(!saveAndWait(win.w));
        QCOMPARE(asked, QStringList{QStringLiteral("secret.xlsx")});
        QCOMPARE(valueOf(path, QStringLiteral("pw")), QStringLiteral("n:7"));
    }

    // A workbook that had no password is protected by Protect with Password and saved so; the file holds the structures the original program looks for.
    void aPlainWorkbookCanBeProtected()
    {
        Folder folder;
        const QByteArray sheet = sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>4</v></c></row>"));
        const QString path = folder.write(QStringLiteral("plain.xlsx"), sheettest::buildXlsx({sheet}));
        Window win;
        QVERIFY(win.open(path));
        win.w.anchorHooks().setFilePasswordAsker = [](SetFilePasswordRequest *r) {
            r->password = QStringLiteral("fresh");
            return true;
        };
        win.w.act("protect.password")->trigger();
        QVERIFY(saveAndWait(win.w));
        QCOMPARE(passwordNeedOf(path, QString()), jp::office::sheet::PasswordNeed::Needed);
        QCOMPARE(valueOf(path, QStringLiteral("fresh")), QStringLiteral("n:4"));
        jp::cfb::File f;
        QString why;
        QFile in(path);
        QVERIFY(in.open(QIODevice::ReadOnly));
        QVERIFY(jp::cfb::read(in.readAll(), &f, &why));
        for (const char *name : {"EncryptionInfo", "EncryptedPackage", "\x06""DataSpaces/Version", "\x06""DataSpaces/DataSpaceMap", "\x06""DataSpaces/DataSpaceInfo/StrongEncryptionDataSpace",
                                 "\x06""DataSpaces/TransformInfo/StrongEncryptionTransform/\x06Primary"})
            QVERIFY2(f.find(QString::fromLatin1(name)) >= 0, name);
    }

    // Save (by the keys of the computer) on a workbook that came from an .xls file: the person is told in plain words that it is saved as .xlsx and asked for a name (offered with that
    // ending, never the file it came from); the .xlsx is written with the edit, the .xls is as it was, and the next Save goes to the .xlsx with no question.
    void saveAsksForAnXlsxNameAndNeverWritesTheOriginal()
    {
        OldWindow o;
        QVERIFY(o.open(oldBook()));
        o.select(0, 0);
        o.enter(QStringLiteral("10"));
        QVERIFY(o.settle());
        QVERIFY(o.win.w.isModified());
        o.answer = o.folder.dir.filePath(QStringLiteral("copy"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        pressStandard(&o.win.w, QKeySequence::Save);
        QVERIFY2(savedOk(saved), "the save failed");
        QCOMPARE(o.asked, QStringList{o.folder.dir.filePath(QStringLiteral("old.xlsx"))});
        // (the workbook kind comes first, and the copies in the older form and in OpenDocument are offered after it)
        QVERIFY2(o.filters.first().section(QLatin1String(";;"), 0, 0).contains(QLatin1String("*.xlsx")) && !o.filters.first().section(QLatin1String(";;"), 0, 0).contains(QLatin1String("*.xls)")), qPrintable(o.filters.first()));
        QVERIFY2(o.filters.first().contains(QLatin1String("*.xls)")) && o.filters.first().contains(QLatin1String("*.ods)")), qPrintable(o.filters.first()));
        QCOMPARE(saved.first().at(0).toString(), o.folder.dir.filePath(QStringLiteral("copy.xlsx")));
        QCOMPARE(saved.first().at(1).toBool(), true);
        QCOMPARE(o.told.size(), 1);
        QVERIFY2(o.told.first().contains(QLatin1String("old.xls")) && o.told.first().contains(QLatin1String(".xlsx")) && o.told.first().contains(QLatin1String("not be changed")), qPrintable(o.told.first()));
        QVERIFY(o.originalIsUntouched());
        QCOMPARE(o.win.w.filePath(), o.folder.dir.filePath(QStringLiteral("copy.xlsx")));
        QVERIFY(!o.win.w.isModified());
        // the file written holds the edit, the cells that were not touched, and the formula with its result
        {
            Window second;
            QVERIFY(second.open(o.copyOfSaved(QStringLiteral("copy.xlsx"), QStringLiteral("again1.xlsx"))));
            grid::GridView *v = second.w.view();
            QCOMPARE(second.w.shownSheets().size(), 1);
            QCOMPARE(v->sheet().valueOf(0, 0, *v->sheet().cellAt(0, 0)).debug(), QStringLiteral("n:10"));
            QCOMPARE(v->sheet().valueOf(1, 0, *v->sheet().cellAt(1, 0)).debug(), QStringLiteral("n:3"));
            v->selectCell(2, 0);
            QCOMPARE(v->activeCellText(), QStringLiteral("=SUM(A1:A2)"));
            QCOMPARE(v->sheet().valueOf(2, 0, *v->sheet().cellAt(2, 0)).debug(), QStringLiteral("n:13"));
            QCOMPARE(v->sheet().textOf(0, 1, *v->sheet().cellAt(0, 1)), QStringLiteral("hello"));
        }
        // the next edit is saved over the .xlsx, with no question and no explanation
        QVERIFY(o.activate());   // (the window that read the file closed, and no window is the active one)
        o.select(1, 0);
        o.enter(QStringLiteral("20"));
        QVERIFY(o.settle());
        pressStandard(&o.win.w, QKeySequence::Save);
        QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 2, 20000);
        QCOMPARE(saved.last().at(0).toString(), o.folder.dir.filePath(QStringLiteral("copy.xlsx")));
        QCOMPARE(saved.last().at(1).toBool(), true);
        QCOMPARE(o.asked.size(), 1);
        QCOMPARE(o.told.size(), 1);
        QVERIFY(o.originalIsUntouched());
        {
            Window third;
            QVERIFY(third.open(o.copyOfSaved(QStringLiteral("copy.xlsx"), QStringLiteral("again2.xlsx"))));
            grid::GridView *v = third.w.view();
            QCOMPARE(v->sheet().valueOf(0, 0, *v->sheet().cellAt(0, 0)).debug(), QStringLiteral("n:10"));
            QCOMPARE(v->sheet().valueOf(1, 0, *v->sheet().cellAt(1, 0)).debug(), QStringLiteral("n:20"));
            QCOMPARE(v->sheet().valueOf(2, 0, *v->sheet().cellAt(2, 0)).debug(), QStringLiteral("n:30"));
        }
    }

    // Save with nothing changed still asks (the workbook has no .xlsx file yet), and a person who cancels the question writes nothing and is asked again next time.
    void saveWithNothingChangedAsksAndACancelWritesNothing()
    {
        OldWindow o;
        QVERIFY(o.open(oldBook()));
        QVERIFY(!o.win.w.isModified());
        o.answer = QString();   // (cancelled)
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        QVERIFY(!o.win.w.save());
        QCOMPARE(o.asked.size(), 1);
        QCOMPARE(saved.count(), 0);
        QCOMPARE(o.told.size(), 1);
        QVERIFY(o.originalIsUntouched());
        QVERIFY(!QFileInfo::exists(o.folder.dir.filePath(QStringLiteral("old.xlsx"))));
        QCOMPARE(o.win.w.filePath(), o.path);
        // and the next Save asks, and tells, again
        o.answer = o.folder.dir.filePath(QStringLiteral("now.xlsx"));
        QVERIFY(o.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        QCOMPARE(o.asked.size(), 2);
        QCOMPARE(o.told.size(), 2);
        QVERIFY(QFileInfo::exists(o.folder.dir.filePath(QStringLiteral("now.xlsx"))));
        QVERIFY(o.originalIsUntouched());
    }

    // Save As on such a workbook is the same question; an .xls name typed is given the ending .xlsx, and the file is not the original.
    void saveAsGivesTheNameTheEndingOfTheNewForm()
    {
        OldWindow o;
        QVERIFY(o.open(oldBook()));
        o.select(0, 0);
        o.enter(QStringLiteral("11"));
        QVERIFY(o.settle());
        // (a name that ends in .xls is a copy in the older form, with the edit in it; the workbook is not saved by it and the file it was read from is not written)
        o.answer = o.folder.dir.filePath(QStringLiteral("renamed.xls"));
        QSignalSpy copied(&o.win.w, &CrunchWindow::copyExported);
        o.win.w.act("file.saveAs")->trigger();
        QVERIFY2(copied.count() > 0 || copied.wait(20000), "the copy was not made");
        QCOMPARE(copied.first().at(0).toString(), o.folder.dir.filePath(QStringLiteral("renamed.xls")));
        QCOMPARE(copied.first().at(1).toBool(), true);
        QVERIFY(QFileInfo::exists(o.folder.dir.filePath(QStringLiteral("renamed.xls"))));
        QVERIFY(!QFileInfo::exists(o.folder.dir.filePath(QStringLiteral("renamed.xlsx"))));
        QVERIFY(o.originalIsUntouched());
        QVERIFY(o.win.w.isModified());
        QCOMPARE(o.asked.size(), 1);
        QCOMPARE(o.told.size(), 1);
        // (and a name with the ending of the new form is saved as that)
        o.answer = o.folder.dir.filePath(QStringLiteral("renamed.xlsx"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        o.win.w.act("file.saveAs")->trigger();
        QVERIFY2(savedOk(saved), "the save failed");
        QCOMPARE(saved.first().at(0).toString(), o.folder.dir.filePath(QStringLiteral("renamed.xlsx")));
        QVERIFY(QFileInfo::exists(o.folder.dir.filePath(QStringLiteral("renamed.xlsx"))));
        // (and the macro-enabled ending, which this workbook's file cannot have, becomes the plain one)
        OldWindow p;
        QVERIFY(p.open(oldBook()));
        p.answer = p.folder.dir.filePath(QStringLiteral("macro.xlsm"));
        QSignalSpy savedP(&p.win.w, &CrunchWindow::saved);
        p.win.w.act("file.saveAs")->trigger();
        QVERIFY2(savedOk(savedP, 20000), "the save failed");
        QCOMPARE(savedP.first().at(0).toString(), p.folder.dir.filePath(QStringLiteral("macro.xlsx")));
        QVERIFY(p.originalIsUntouched());
    }

    // Closing a window with changes asks the usual question about the .xls's changes; Save asks for the .xlsx name (a person who cancels that keeps the window open), then closes.
    void theCloseQuestionSavesAnOldWorkbookAsXlsx()
    {
        OldWindow o;
        QVERIFY(o.open(oldBook()));
        o.win.w.setAttribute(Qt::WA_DeleteOnClose, false);
        QStringList questions;
        o.win.w.setAsker([&](const QString &, const QString &text) {
            questions << text;
            return CrunchWindow::Answer::Save;
        });
        o.select(0, 0);
        o.enter(QStringLiteral("12"));
        QVERIFY(o.settle());
        // the name is not given: the window stays open, unsaved
        o.answer = QString();
        o.win.w.close();
        QCOMPARE(questions.size(), 1);
        QVERIFY2(questions.first().contains(QLatin1String("old.xls")), qPrintable(questions.first()));
        QCOMPARE(o.asked.size(), 1);
        QVERIFY(o.win.w.isVisible());
        QVERIFY(o.win.w.isModified());
        QVERIFY(o.originalIsUntouched());
        // the name given: saved as .xlsx, then closed
        o.answer = o.folder.dir.filePath(QStringLiteral("closing.xlsx"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        o.win.w.close();
        QVERIFY2(savedOk(saved), "the save failed");
        QTRY_VERIFY(!o.win.w.isVisible());
        QCOMPARE(questions.size(), 2);
        QVERIFY(o.originalIsUntouched());
        Window second;
        QVERIFY(second.open(o.copyOfSaved(QStringLiteral("closing.xlsx"), QStringLiteral("again3.xlsx"))));
        QCOMPARE(second.w.view()->sheet().valueOf(0, 0, *second.w.view()->sheet().cellAt(0, 0)).debug(), QStringLiteral("n:12"));
    }

    // A file of the old form that has an .xlsx name is the file it came from all the same: it is never written, whatever name the person gives it.
    void aFileOfTheOldFormWithAnXlsxNameIsNotWrittenOver()
    {
        OldWindow o;
        QVERIFY(o.open(oldBook(), QStringLiteral("disguised.xlsx")));
        o.select(0, 0);
        o.enter(QStringLiteral("13"));
        QVERIFY(o.settle());
        o.answer = o.path;
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        QVERIFY(!o.win.w.save());
        QCOMPARE(saved.count(), 0);
        QVERIFY(o.originalIsUntouched());
        QCOMPARE(o.told.size(), 2);   // (the explanation, then that the name is the file's own)
        QVERIFY2(o.told.last().contains(QLatin1String("opened from")), qPrintable(o.told.last()));
        // (and asked for outright, with that name, it is refused all the same)
        QVERIFY(!o.win.w.saveAs(o.path));
        QCOMPARE(saved.count(), 0);
        QVERIFY(o.originalIsUntouched());
        QCOMPARE(o.told.size(), 3);
        QVERIFY2(o.told.last().contains(QLatin1String("opened from")), qPrintable(o.told.last()));
        o.answer = o.folder.dir.filePath(QStringLiteral("elsewhere.xlsx"));
        QVERIFY(o.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        QVERIFY(o.originalIsUntouched());
        QVERIFY(QFileInfo::exists(o.folder.dir.filePath(QStringLiteral("elsewhere.xlsx"))));
    }

    // A workbook of the XML form is saved where it is with no question, and none of the above is said.
    void aWorkbookOfTheXmlFormIsSavedWhereItIsWithoutAQuestion()
    {
        OldWindow o;
        QVERIFY(o.open(sheettest::buildXlsx({sheettest::worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>5</v></c></row>"))}), QStringLiteral("new.xlsx")));
        o.select(0, 0);
        o.enter(QStringLiteral("6"));
        QVERIFY(o.settle());
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        pressStandard(&o.win.w, QKeySequence::Save);
        QVERIFY2(savedOk(saved), "the save failed");
        QCOMPARE(saved.first().at(0).toString(), o.path);
        QVERIFY(o.asked.isEmpty());
        QVERIFY(o.told.isEmpty());
        // a window with no workbook has nothing to save
        Window empty;
        QCOMPARE(empty.w.pathToSave(), QString());
    }

    // The sheets of a workbook of the older form can be added, renamed, moved, and given a color: the first save writes them into the .xlsx it makes (a package made from the model), and
    // the next save patches that file; the original is never written.
    void sheetChangesOfAnOldWorkbookAreSaved()
    {
        OldWindow o;
        xlstest::Book b;
        b.sheet(QStringLiteral("One"), xlstest::number(0, 0, 2));
        b.sheet(QStringLiteral("Two"), xlstest::number(0, 0, 7));
        QVERIFY(o.open(b.file()));
        auto names = [](Window &w) {
            QStringList out;
            for (int i = 0; i < w.w.sheetTabs()->count(); ++i) out << w.w.sheetTabs()->tabData(i).toString();
            return out;
        };
        QCOMPARE(names(o.win), QStringList({QStringLiteral("One"), QStringLiteral("Two")}));
        o.win.w.act("sheet.insertEnd")->trigger();
        QVERIFY(o.win.w.renameSheetTo(0, QStringLiteral("Plan")));
        QVERIFY(o.win.w.session()->moveSheet(0, -1).ok);
        QVERIFY(o.win.w.session()->setTabColor(1, office::sheet::ColorSpec::fromRgb(0x00B050)).ok);
        QCOMPARE(names(o.win), QStringList({QStringLiteral("Two"), QStringLiteral("Sheet3"), QStringLiteral("Plan")}));
        QVERIFY(o.settle());
        o.answer = o.folder.dir.filePath(QStringLiteral("copy"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        pressStandard(&o.win.w, QKeySequence::Save);
        QVERIFY2(savedOk(saved), "the save failed");
        QCOMPARE(saved.first().at(1).toBool(), true);
        QVERIFY(o.originalIsUntouched());
        {
            Window second;
            QVERIFY(second.open(o.copyOfSaved(QStringLiteral("copy.xlsx"), QStringLiteral("sheets1.xlsx"))));
            QCOMPARE(names(second), QStringList({QStringLiteral("Two"), QStringLiteral("Sheet3"), QStringLiteral("Plan")}));
            const auto &info = second.w.loaded()->book->info();
            QCOMPARE(info.sheets.size(), 3);
            // (the sheets are in the file in the order the tabs show)
            QCOMPARE(info.sheets[0].name, QStringLiteral("Two"));
            QCOMPARE(info.sheets[2].name, QStringLiteral("Plan"));
            second.w.setActiveSheet(2);
            QCOMPARE(second.w.view()->sheet().valueOf(0, 0, *second.w.view()->sheet().cellAt(0, 0)).debug(), QStringLiteral("n:2"));
            second.w.setActiveSheet(0);
            QCOMPARE(second.w.view()->sheet().valueOf(0, 0, *second.w.view()->sheet().cellAt(0, 0)).debug(), QStringLiteral("n:7"));
            QVERIFY(second.w.calculation()->sheet(0).tabColor.isSet());
        }
        // the next save patches the .xlsx: a sheet renamed again, and one added
        QVERIFY(o.activate());
        QVERIFY(o.win.w.renameSheetTo(2, QStringLiteral("Totals")));
        QVERIFY(o.win.w.session()->insertSheet(-1, QStringLiteral("Notes")).ok);
        pressStandard(&o.win.w, QKeySequence::Save);
        QTRY_COMPARE_WITH_TIMEOUT(saved.count(), 2, 20000);
        QCOMPARE(saved.last().at(1).toBool(), true);
        QCOMPARE(o.asked.size(), 1);
        {
            Window third;
            QVERIFY(third.open(o.copyOfSaved(QStringLiteral("copy.xlsx"), QStringLiteral("sheets2.xlsx"))));
            QCOMPARE(names(third), QStringList({QStringLiteral("Two"), QStringLiteral("Totals"), QStringLiteral("Plan"), QStringLiteral("Notes")}));
        }
        QVERIFY(o.originalIsUntouched());
    }

    // The names: what ends as the older form does, the name offered (never the original, nor a file that is there), and the ending put on what the person typed.
    void theNamesAreChosenSoThatTheOriginalIsNeverTheAnswer()
    {
        QVERIFY(crunch::isOlderFormatName(QStringLiteral("/a/b/Budget.XLS")));
        QVERIFY(crunch::isOlderFormatName(QStringLiteral("budget.xls")));
        QVERIFY(!crunch::isOlderFormatName(QStringLiteral("budget.xlsx")));
        QVERIFY(!crunch::isOlderFormatName(QStringLiteral("budget.xlsm")));
        QVERIFY(!crunch::isOlderFormatName(QStringLiteral("xls")));
        QTemporaryDir dir;
        const QString old = dir.filePath(QStringLiteral("Plan.xls"));
        QCOMPARE(crunch::suggestedSaveName(old), dir.filePath(QStringLiteral("Plan.xlsx")));
        for (const QString &name : {QStringLiteral("Plan.xlsx"), QStringLiteral("Plan (2).xlsx")}) {
            QFile f(dir.filePath(name));
            QVERIFY(f.open(QIODevice::WriteOnly));
        }
        QCOMPARE(crunch::suggestedSaveName(old), dir.filePath(QStringLiteral("Plan (3).xlsx")));
        QCOMPARE(crunch::withWorkbookEnding(QStringLiteral("/x/a")), QStringLiteral("/x/a.xlsx"));
        QCOMPARE(crunch::withWorkbookEnding(QStringLiteral("/x/a.xls")), QStringLiteral("/x/a.xlsx"));
        QCOMPARE(crunch::withWorkbookEnding(QStringLiteral("/x/a.XLSX")), QStringLiteral("/x/a.XLSX"));
        QCOMPARE(crunch::withWorkbookEnding(QStringLiteral("/x/a.xlsm")), QStringLiteral("/x/a.xlsx"));   // (what is saved from an old workbook has no macros)
        QCOMPARE(crunch::withWorkbookEnding(QStringLiteral("/x/a.v2")), QStringLiteral("/x/a.v2.xlsx"));
        QCOMPARE(crunch::withWorkbookEnding(QString()), QString());
    }

    // A surface chart of an old workbook is shown as columns, and the open says so in a sentence of its own: it is not in the list of what is not read, nor under the sentence written for what is left out.
    void aSurfaceChartIsToldOnItsOwnAndNotAmongWhatIsLeftOut()
    {
        const QString surface = QStringLiteral("Surface charts are shown as column charts, because this program does not draw surface charts yet.");
        const QString leftOut = QStringLiteral("This workbook has parts this program doesn't read yet: parts of charts. They are not shown, and a copy saved from here will not have them.");
        {   // (only a surface chart: the one sentence, and no list of what is not read)
            OldWindow o;
            QVERIFY(o.open(oldBookWithChart(0x103F, false)));
            QCOMPARE(o.told.join(QLatin1Char('|')), QStringLiteral("Open: ") + surface);
        }
        {   // (a surface chart and a kind that is left out: the list names only the kind left out, then the sentence)
            OldWindow o;
            QVERIFY(o.open(oldBookWithChart(0x103F, true)));
            QCOMPARE(o.told.join(QLatin1Char('|')), QStringLiteral("Open: ") + leftOut + QLatin1Char(' ') + surface);
        }
        {   // (only a kind that is left out: the words it always had)
            OldWindow o;
            QVERIFY(o.open(oldBookWithChart(0x1017, true)));
            QCOMPARE(o.told.join(QLatin1Char('|')), QStringLiteral("Open: ") + leftOut);
        }
    }

    // Saving such a workbook as .xlsx says the surface chart is saved as a column chart; a copy saved as .xls says its charts are not kept.
    void theSaveNoticesSayWhatBecomesOfASurfaceChart()
    {
        OldWindow o;
        QVERIFY(o.open(oldBookWithChart(0x103F, false)));
        o.told.clear();
        o.answer = o.folder.dir.filePath(QStringLiteral("now.xlsx"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        QVERIFY(o.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        QCOMPARE(o.told.size(), 1);
        QVERIFY2(o.told[0].contains(QLatin1String("Surface charts are saved as column charts in the copy.")), qPrintable(o.told[0]));
        QVERIFY2(!o.told[0].contains(QLatin1String("will not be in the copy")), qPrintable(o.told[0]));
        o.lossQuestions.clear();
        QVERIFY(o.win.w.saveAs(o.folder.dir.filePath(QStringLiteral("copy.xls")), true));
        QTRY_VERIFY_WITH_TIMEOUT(!o.win.w.isSaving(), 60000);
        QVERIFY(!o.lossQuestions.isEmpty());
        QVERIFY2(o.lossQuestions.join(QLatin1Char('|')).contains(QLatin1String("will not be in the copy: charts")), qPrintable(o.lossQuestions.join(QLatin1Char('|'))));
    }

    // The same for a workbook of the .xlsx form: a surface chart (flat, wireframe, or 3-D) is drawn as columns and the open says so with the same sentence; a chart of no such kind says nothing;
    // and saving the workbook again keeps the chart as a surface chart.
    void aSurfaceChartOfAnXlsxWorkbookIsToldAndKeptThroughASave()
    {
        const QString surface = QStringLiteral("Surface charts are shown as column charts, because this program does not draw surface charts yet.");
        auto bookWith = [](const QByteArray &chart) {
            const QByteArray in = jp::testing::workbookWithCharts(0, 0, chart);
            jp::office::Package p;
            if (!p.readLazy(in)) return QByteArray();
            jp::office::PackageWriter w;
            QStringList sources{QStringLiteral("/")};
            for (const QString &name : p.partNames()) {
                w.addPart(name, name == QStringLiteral("/xl/drawings/drawing1.xml") ? jp::testing::sheetDrawingForChart() : p.part(name), p.contentType(name));
                sources << name;
            }
            for (const QString &source : std::as_const(sources))
                for (const jp::office::Relationship &r : p.relationships(source)) w.addRelationshipWithId(source, r.id, r.type, r.target, r.external);
            return w.finish();
        };
        const QByteArray flat = jp::testing::surfaceChartPart();
        QVERIFY(!jp::office::chartIsFullyModeled(flat));   // (so the window refuses to rewrite it: the chart can't be changed, and a save keeps the part as it is)
        QByteArray wire = flat;
        wire.replace("<c:wireframe val=\"0\"/>", "<c:wireframe val=\"1\"/>");
        QByteArray threeD = flat;
        threeD.replace("surfaceChart>", "surface3DChart>");
        QByteArray threeDWire = threeD;
        threeDWire.replace("<c:wireframe val=\"0\"/>", "<c:wireframe val=\"1\"/>");
        for (const QByteArray &chart : {flat, wire, threeD, threeDWire}) {
            OldWindow o;
            const QByteArray book = bookWith(chart);
            QVERIFY(!book.isEmpty());
            QVERIFY(o.open(book, QStringLiteral("surface.xlsx")));
            QCOMPARE(o.told.join(QLatin1Char('|')), QStringLiteral("Open: ") + surface);
            // saved again as .xlsx, the chart is still a surface chart (the kind is kept, not rewritten as columns)
            QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
            QVERIFY(o.win.w.saveAs(o.folder.dir.filePath(QStringLiteral("again.xlsx"))));
            QVERIFY2(savedOk(saved), "the save failed");
            QFile f(o.folder.dir.filePath(QStringLiteral("again.xlsx")));
            QVERIFY(f.open(QIODevice::ReadOnly));
            jp::office::Package again;
            QVERIFY(again.read(f.readAll()));
            int surfaces = 0;
            for (const QString &name : again.partNames()) {
                if (!name.contains(QStringLiteral("/charts/chart"))) continue;
                const QByteArray x = again.part(name);
                if (x.contains("surfaceChart>") || x.contains("surface3DChart>")) ++surfaces;
            }
            QCOMPARE(surfaces, 1);
        }
        {   // (a workbook whose charts are of no surface kind says nothing about surfaces)
            OldWindow o;
            QVERIFY(o.open(bookWith(QByteArray()), QStringLiteral("plain.xlsx")));
            QVERIFY2(!o.told.join(QLatin1Char('|')).contains(QLatin1String("Surface")), qPrintable(o.told.join(QLatin1Char('|'))));
        }
    }

    // A picture of an old workbook is read and shown on its sheet as the opening ends, and the open says nothing is left out.
    void aPictureOfAnOldWorkbookIsShown()
    {
        OldWindow o;
        QVERIFY(o.open(oldBookWithPicture()));
        crunch::SheetObjects *objects = o.win.w.objects();
        QVERIFY(objects);
        QTRY_COMPARE(int(objects->describe(0).size()), 1);
        QCOMPARE(int(objects->describe(0)[0].kind), int(jp::office::sheet::ObjectKind::Picture));
        QVERIFY2(o.told.isEmpty(), qPrintable(o.told.join(QLatin1Char('|'))));
    }

    // A chart of an old workbook is shown on its sheet as the opening ends, drawn from the cells it names, and nothing is said to be left out.
    void aChartOfAnOldWorkbookIsShown()
    {
        OldWindow o;
        QVERIFY(o.open(oldBookWithChart(0x1017, false)));
        crunch::SheetObjects *objects = o.win.w.objects();
        QVERIFY(objects);
        QTRY_COMPARE(int(objects->describe(0).size()), 1);
        const auto info = objects->describe(0)[0];
        QCOMPARE(int(info.kind), int(jp::office::sheet::ObjectKind::Chart));
        QCOMPARE(int(info.col), 3);
        QCOMPARE(int(info.row), 1);
        const jp::office::Chart chart = objects->chartNow(0, info.id);
        QCOMPARE(int(chart.plots.size()), 1);
        QVERIFY(chart.plots[0].type == jp::office::ChartType::Bar);
        QCOMPARE(int(chart.plots[0].series.size()), 2);
        QCOMPARE(chart.plots[0].series[0].valueRef, QStringLiteral("Data!$B$2:$B$4"));
        QCOMPARE(chart.plots[0].series[1].valueRef, QStringLiteral("Data!$C$2:$C$4"));
        QCOMPARE(chart.plots[0].series[0].categoryRef, QStringLiteral("Data!$A$2:$A$4"));
        QCOMPARE(chart.plots[0].series[0].values, (QVector<double>{10, 20, 30}));   // (from the cells, live)
        QVERIFY2(o.told.isEmpty(), qPrintable(o.told.join(QLatin1Char('|'))));
    }

    // The frame of the chart area gives the chart its fill and border (the plot area's own frame is not taken for it), so the cells behind do not show through.
    void theFrameOfAnOldChartIsItsBackgroundAndBorder()
    {
        OldWindow o;
        QVERIFY(o.open(oldBookWithChart(0x1017, false, QString(), true)));
        crunch::SheetObjects *objects = o.win.w.objects();
        QTRY_COMPARE(int(objects->describe(0).size()), 1);
        const jp::office::Chart chart = objects->chartNow(0, objects->describe(0)[0].id);
        QCOMPARE(chart.background, QColor(0, 255, 0));
        QVERIFY(chart.border.set && !chart.border.none);
        QCOMPARE(chart.border.color, QColor(0, 255, 0));
        QVERIFY(chart.border.width > 0);
        QVERIFY(!chart.plotFill.isValid());
    }

    // The built-in form of the real-file test below: a chart whose area has a set fill and a border of a set color and weight, and whose series have fills of their own, built in the test.
    // (the old form's reader takes a series' fill, and a series' line color for a line chart; it does not read a series' border width or dash, so those are not asserted)
    void aBuiltInChartHasItsFillAndBorderLikeTheRealOne()
    {
        OldWindow o;
        QVERIFY(o.open(oldBookWithChart(0x1017, false, QString(), true, false, 1, true)));
        crunch::SheetObjects *objects = o.win.w.objects();
        QVERIFY(objects);
        QTRY_COMPARE(int(objects->describe(0).size()), 1);
        const jp::office::Chart c = objects->chartNow(0, objects->describe(0)[0].id);
        QVERIFY(!c.plots.isEmpty());
        QVERIFY(c.background.isValid() && c.border.set);   // (what the real-file test asserts of every chart)
        QCOMPARE(c.background, QColor(0, 255, 0));
        QVERIFY(!c.border.none);
        QCOMPARE(c.border.color, QColor(0, 255, 0));
        QVERIFY(c.border.width > 0);
        QCOMPARE(int(c.plots[0].series.size()), 2);
        const auto &sr = c.plots[0].series;
        QVERIFY(sr[0].colorFromFile && sr[1].colorFromFile);
        QCOMPARE(sr[0].color, QColor(255, 0, 0));
        QCOMPARE(sr[1].color, QColor(0, 0, 255));
        QVERIFY(!sr[0].noFill);
    }

    // A chart that never ends, one that opens another inside it without an end, and a chart's start before the sheet's own start: the file opens, the cells are read, and no more than the limit of charts is made.
    void aChartThatNeverEndsOrNestsWithoutAnEndOpensBounded()
    {
        using xlstest::rec;
        using xlstest::W;
        const QByteArray bof = rec(0x0809, W().u16(0x0600).u16(0x0020).u16(1).u16(2).u32(0).u32(6));
        QString why;
        // (starts with no end, under the depth limit: the file opens, the cells are read, and nothing is made of them)
        QByteArray cells = xlstest::dimensions(1, 1) + xlstest::number(0, 0, 7);
        for (int i = 0; i < 30; ++i) cells += bof;
        xlstest::Book b;
        b.sheet(QStringLiteral("S"), cells);
        OldWindow o;
        QVERIFY(o.open(b.file()));
        jp::office::sheet::Workbook wb;
        QVERIFY2(wb.openFile(o.path, &why), qPrintable(why));
        QVERIFY(wb.importedChartCount(0) <= jp::office::sheet::kMaxXlsCharts);
        // (starts nested past the depth limit: the file is refused with a clear word, not read without end)
        QByteArray deep = xlstest::dimensions(1, 1) + xlstest::number(0, 0, 7);
        for (int i = 0; i < 100; ++i) deep += bof;
        xlstest::Book d;
        d.sheet(QStringLiteral("S"), deep);
        const QString deepPath = o.folder.write(QStringLiteral("deep.xls"), d.file());
        jp::office::sheet::Workbook wbDeep;
        QVERIFY(!wbDeep.openFile(deepPath, &why));
        QVERIFY2(why.contains(QLatin1String("nested")), qPrintable(why));
        // (a chart's start where no sheet has begun: before the sheet's own start, in the front of the file)
        xlstest::Book c;
        c.after(bof + rec(0x000A));
        c.sheet(QStringLiteral("S"), xlstest::dimensions(1, 1) + xlstest::number(0, 0, 7));
        OldWindow o2;
        QVERIFY(o2.open(c.file()));
        jp::office::sheet::Workbook wb2;
        QVERIFY2(wb2.openFile(o2.path, &why), qPrintable(why));
        QCOMPARE(wb2.importedChartCount(0), 0);
        jp::office::sheet::Sheet sheet;
        QVERIFY(wb2.readSheet(0, &sheet));
        QCOMPARE(sheettest::show(sheet, wb2.sharedStrings(), QStringLiteral("A1")), QStringLiteral("n:7"));
    }

    // A look of a series that comes after the series ended (a data format whose block was never opened leaves the reader thinking it is inside one) is not put on a series that is not there.
    void aLookAfterTheEndOfASeriesIsLeftAlone()
    {
        OldWindow o;
        QVERIFY(o.open(oldBookWithChart(0x1017, false, QString(), false, true)));
        crunch::SheetObjects *objects = o.win.w.objects();
        QTRY_COMPARE(int(objects->describe(0).size()), 1);
        const jp::office::Chart stale = objects->chartNow(0, objects->describe(0)[0].id);
        QCOMPARE(int(stale.plots[0].series.size()), 2);
        // (the look that came after the series ended is on no series: each has the look the file gave it, none, so the chart is the very chart the same file has without that look)
        for (const jp::office::ChartSeries &cs : stale.plots[0].series) {
            QVERIFY(!cs.colorFromFile);
            QVERIFY(!cs.noFill);
        }
        OldWindow clean;
        QVERIFY(clean.open(oldBookWithChart(0x1017, false)));
        QTRY_COMPARE(int(clean.win.w.objects()->describe(0).size()), 1);
        const jp::office::Chart plain = clean.win.w.objects()->chartNow(0, clean.win.w.objects()->describe(0)[0].id);
        QCOMPARE(jp::office::writeChartPart(stale, false), jp::office::writeChartPart(plain, false));
    }

    // A workbook with far more charts than any real one opens with the charts up to the limit shown, the rest left out with a word, and its cells as they were.
    void aVeryLargeNumberOfChartsOpensBoundedAndTheRestOfTheWorkbookOpens()
    {
        OldWindow o;
        QVERIFY(o.open(oldBookWithChart(0x1017, false, QString(), false, false, jp::office::sheet::kMaxXlsCharts + 40)));
        crunch::SheetObjects *objects = o.win.w.objects();
        QVERIFY(objects);
        QTRY_COMPARE(int(objects->describe(0).size()), jp::office::sheet::kMaxXlsCharts);
        QVERIFY2(o.told.join(QLatin1Char('\n')).contains(QLatin1String("charts")), qPrintable(o.told.join(QLatin1Char('\n'))));
        // (what is made is counted in the reader's own model: no more than the limit, and the cells are read)
        jp::office::sheet::Workbook wb;
        QString why;
        QVERIFY2(wb.openFile(o.path, &why), qPrintable(why));
        QCOMPARE(wb.importedChartCount(0), jp::office::sheet::kMaxXlsCharts);
        jp::office::sheet::Sheet sheet;
        QVERIFY(wb.readSheet(0, &sheet));
        QCOMPARE(int(sheet.importedCharts.size()), jp::office::sheet::kMaxXlsCharts);
        QCOMPARE(sheettest::show(sheet, wb.sharedStrings(), QStringLiteral("B1")), QStringLiteral("i:Sales"));
    }

    // What is saved is what is on the screen: a chart moved is saved in its new place, a chart deleted is not saved, and one left alone is saved where the file had it. The .xls form has no
    // place for a chart: it leaves them out of the copy and says so, as it does for every kind of drawing it cannot write.
    void aChartOfAnOldWorkbookEditedOnTheScreenIsSavedAsEdited_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<bool>("asCopy");
        QTest::newRow("xlsx") << QStringLiteral("edited.xlsx") << false;
        QTest::newRow("xlsx copy") << QStringLiteral("edited.xlsx") << true;
        QTest::newRow("ods copy") << QStringLiteral("edited.ods") << true;
        QTest::newRow("xls copy") << QStringLiteral("edited.xls") << true;
    }
    void aChartOfAnOldWorkbookEditedOnTheScreenIsSavedAsEdited()
    {
        QFETCH(QString, name);
        QFETCH(bool, asCopy);
        OldWindow o;
        QVERIFY(o.open(oldBookWithChart(0x1017, false, QString(), false, false, 3)));
        crunch::SheetObjects *objects = o.win.w.objects();
        QTRY_COMPARE(int(objects->describe(0).size()), 3);
        std::vector<int> ids;
        for (const auto &d : objects->describe(0)) ids.push_back(d.id);
        const jp::office::sheet::DrawingAnchor kept = objects->anchorOf(0, ids[2]);
        jp::office::sheet::DrawingAnchor place;   // (inside its cells, so that no cell edge is in doubt)
        place.kind = jp::office::sheet::AnchorKind::TwoCell;
        place.from.col = 6;
        place.from.row = 8;
        place.from.colOff = 100000;
        place.from.rowOff = 50000;
        place.to.col = 9;
        place.to.row = 12;
        QVERIFY(o.win.w.moveObject(ids[0], place));
        crunch::ObjectState before = objects->stateOf(0, ids[1]), after = before;
        after.deleted = true;
        QVERIFY(o.win.w.session()->deleteObject(0, ids[1], QStringLiteral("Delete Object"), before, after).ok);
        const QString copy = o.folder.dir.filePath(name);
        if (asCopy) {
            QVERIFY(o.win.w.saveAs(copy, true));
            QTRY_VERIFY_WITH_TIMEOUT(!o.win.w.isSaving(), 60000);
        } else {
            o.answer = copy;
            QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
            QVERIFY(o.win.w.save());
            QVERIFY2(savedOk(saved), "the save failed");
        }
        QVERIFY(QFile::exists(copy));
        QFile f(copy);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray bytes = f.readAll();
        f.close();
        OldWindow again;
        QVERIFY(again.open(bytes, QStringLiteral("again") + name.mid(name.lastIndexOf(QLatin1Char('.')))));
        crunch::SheetObjects *back = again.win.w.objects();
        QVERIFY(back);
        if (name.endsWith(QLatin1String(".xls"))) {
            QCOMPARE(int(back->describe(0).size()), 0);
            QVERIFY2(o.lossQuestions.join(QLatin1Char('|')).contains(QLatin1String("will not be in the copy: charts")), qPrintable(o.lossQuestions.join(QLatin1Char('|'))));
            return;
        }
        QCOMPARE(int(back->describe(0).size()), 2);
        // (a place is the cell and how far into it, to within the rounding of the form's own units)
        const auto near = [](const jp::office::sheet::DrawingAnchor &a, const jp::office::sheet::DrawingAnchor &b) {
            return a.from.col == b.from.col && a.from.row == b.from.row && a.to.col == b.to.col && a.to.row == b.to.row && std::abs(a.from.colOff - b.from.colOff) < 500 && std::abs(a.from.rowOff - b.from.rowOff) < 500;
        };
        bool movedFound = false, keptFound = false;
        for (const auto &d : back->describe(0)) {
            const jp::office::sheet::DrawingAnchor a = back->anchorOf(0, d.id);
            movedFound |= near(a, place);
            keptFound |= near(a, kept);
        }
        QVERIFY2(movedFound, "the chart that was moved is not at its new place");
        QVERIFY2(keptFound, "the chart that was left alone is not where the file had it");
    }

    // A chart that is a sheet of its own is shown too, and the chart of a sheet that also has a picture is shown beside it.
    void aChartSheetOfAnOldWorkbookIsShown()
    {
        OldWindow o;
        QVERIFY(o.open(oldBookWithChart(0x1017, false, QStringLiteral("Sales chart"))));
        crunch::SheetObjects *objects = o.win.w.objects();
        QVERIFY(objects);
        QVERIFY(objects->isChartSheet(1));
        QTRY_COMPARE(int(objects->describe(1).size()), 1);
        QCOMPARE(int(objects->describe(1)[0].kind), int(jp::office::sheet::ObjectKind::Chart));
        QCOMPARE(int(objects->chartNow(1, objects->describe(1)[0].id).plots[0].series.size()), 2);
    }

    // A chart whose records are cut short, or say more than they hold, opens without harm: the workbook opens, and the chart is said to be left out (or is shown with what could be read).
    void aDamagedChartOfAnOldWorkbookOpensAndIsToldAsLeftOut()
    {
        const QByteArray good = oldBookWithChart(0x1017, false);
        int shown = 0, told = 0;
        // (the workbook cut at many places inside its chart, and the bytes after the chart's start of substream cut at other places: no cut may crash, and any that loses the chart says so)
        for (int keep = good.size() - 1; keep > good.size() / 2; keep -= 37) {
            OldWindow o;
            const bool opened = o.open(good.left(keep));
            if (!opened) continue;   // (a file cut short may be refused: that is a clear answer too)
            crunch::SheetObjects *objects = o.win.w.objects();
            QVERIFY(objects);
            // (the chart is shown, or the open says something: it is never dropped with no word)
            if (objects->describe(0).size() == 1) ++shown;
            else if (!o.told.isEmpty()) ++told;
            else QFAIL(qPrintable(QStringLiteral("a chart was dropped without a word at %1 bytes").arg(keep)));
        }
        QVERIFY(shown + told > 0);
        // wrong counts: a series that says 60000 points and a text that says 200 characters where it has three
        QByteArray bent = good;
        const QByteArray seriesHead = QByteArray::fromHex("03100c000100010003000300");   // (0x1003, length 12, then the counts)
        const int at = bent.indexOf(seriesHead);
        QVERIFY(at > 0);
        bent[at + 8] = char(0x60);
        bent[at + 9] = char(0xEA);
        bent[at + 10] = char(0x60);
        bent[at + 11] = char(0xEA);
        OldWindow o;
        QVERIFY(o.open(bent));
        QVERIFY(o.win.w.objects());
    }

    // Saved as an .xlsx from the window, the chart is in the copy once, with its series, and the copy opens again with the chart shown.
    void aChartOfAnOldWorkbookIsKeptInTheXlsxSaved()
    {
        OldWindow o;
        QVERIFY(o.open(oldBookWithChart(0x1017, false)));
        QTRY_COMPARE(int(o.win.w.objects()->describe(0).size()), 1);
        o.answer = o.folder.dir.filePath(QStringLiteral("kept.xlsx"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        QVERIFY(o.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        QMap<QString, QByteArray> parts;
        QFile f(o.answer);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(jp::readZip(f.readAll(), parts));
        int charts = 0, anchors = 0;
        for (auto it = parts.cbegin(); it != parts.cend(); ++it) {
            if (it.key().startsWith(QLatin1String("xl/charts/chart"))) ++charts;
            if (it.key().startsWith(QLatin1String("xl/drawings/drawing"))) anchors += it.value().count("<xdr:twoCellAnchor");
        }
        QCOMPARE(charts, 1);
        QCOMPARE(anchors, 1);
        OldWindow again;
        f.close();
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(again.open(f.readAll(), QStringLiteral("again.xlsx")));
        QTRY_COMPARE(int(again.win.w.objects()->describe(0).size()), 1);
    }

    // A picture of the opened workbook for a person to look at (only when JO_SHOT_DIR names a folder); the workbook is kept there too, for the sweep of the reader.
    void anOldWorkbookWithChartsIsShot()
    {
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        auto restore = qScopeGuard([] { jp::applyUiTheme(0); });
        OldWindow o;
        const QByteArray book = oldBookWithChart(0x1017, false);
        QFile keep(dir + QStringLiteral("/old-workbook-with-chart.xls"));
        QVERIFY(keep.open(QIODevice::WriteOnly));
        keep.write(book);
        keep.close();
        QVERIFY(o.open(book));
        QTRY_COMPARE(int(o.win.w.objects()->describe(0).size()), 1);
        QTRY_VERIFY(o.win.w.objects()->chartsDrawn() >= 1);
        // (the chart is drawn by a worker and put on the sheet when it is done: the picture is taken when the window shows more than the empty frame, i.e. many pixels of the chart's colors)
        QImage image;
        const auto colored = [](const QImage &im) {
            qint64 n = 0;
            for (int y = 230; y < 480; y += 2)
                for (int x = 265; x < 615; x += 2) {
                    const QColor c = im.pixelColor(x, y);
                    if (c.saturation() > 80) ++n;
                }
            return n;
        };
        QTRY_VERIFY((image = o.win.w.grab().toImage(), colored(image) > 50));
        QVERIFY(image.save(dir + QStringLiteral("/xls-charts-after.png")));
    }

    // A real workbook of the old form from a corpus on this machine (skipped when it is absent; never kept in the repository): the four charts under the table of the sheet "Graph Data
    // Sep 04" are shown, each of its kind and with its title, and a picture of the sheet scrolled to them is kept when JO_SHOT_DIR names a folder.
    void theChartsOfARealOldWorkbookAreShown()
    {
        const QString real = QStringLiteral("/home/user/jo-corpora/work/x/enron/rick_buy__32780__Summary Sep  4.xls");
        QFile source(real);
        if (!source.open(QIODevice::ReadOnly)) QSKIP("the corpus workbook is not on this computer");
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        jp::applyUiTheme(1);
        auto restore = qScopeGuard([] { jp::applyUiTheme(0); });
        OldWindow o;
        o.win.w.setGetDataTrustAsker([](const QStringList &, const QString &) { return false; });   // (Don't Read at the links prompt)
        QVERIFY(o.open(source.readAll(), QStringLiteral("real.xls")));
        crunch::SheetObjects *objects = o.win.w.objects();
        QVERIFY(objects);
        int sheet = -1;
        const auto &sheets = o.win.w.loaded()->book->info().sheets;
        for (int i = 0; i < int(sheets.size()) && sheet < 0; ++i)
            if (sheets[size_t(i)].name == QLatin1String("Graph Data Sep 04")) sheet = i;
        QVERIFY(sheet >= 0);
        o.win.w.setActiveSheet(sheet);
        QTRY_COMPARE(int(objects->describe(sheet).size()), 7);   // (the file's seven charts, two of them one over the other, as in the workbook saved by the other program)
        QStringList seen, titles;
        for (const auto &info : objects->describe(sheet)) {
            QCOMPARE(int(info.kind), int(jp::office::sheet::ObjectKind::Chart));
            const jp::office::Chart c = objects->chartNow(sheet, info.id);
            QVERIFY(!c.plots.isEmpty());
            QVERIFY(c.background.isValid() && c.border.set);   // (a white chart area with a border: the gridlines do not show through)
            titles << c.title.text;
            seen << QStringLiteral("row %1 col %2 type %3 group %4 horiz %5 series %6 title [%7] legend %8 bg %9 border %10")
                        .arg(info.row).arg(info.col).arg(int(c.plots[0].type)).arg(int(c.plots[0].grouping)).arg(c.plots[0].horizontal).arg(c.plots[0].series.size())
                        .arg(c.title.text).arg(c.legend.shown).arg(c.background.isValid() ? c.background.name() : QStringLiteral("none")).arg(c.border.width);
        }
        qInfo().noquote() << "REALCHARTS\n" + seen.join(QLatin1Char('\n'));
        QVERIFY(titles.contains(QStringLiteral("60 Days DPR Completion Times")));
        QVERIFY(titles.contains(QStringLiteral("Number of Days Late for DPR by Group\n(Rolling 30 Days)30 Day Rolling Late")));
        if (dir.isEmpty()) return;
        QTRY_VERIFY(objects->chartsDrawn() >= 7);
        o.view()->selectCell(60, 0);
        // (the sheet is shown when the charts in view have colored marks: the teal bars and the pink line of the two below)
        QImage image;
        const auto marks = [](const QImage &im) {
            qint64 n = 0;
            for (int y = 330; y < 560; y += 2)
                for (int x = 40; x < 1090; x += 2)
                    if (im.pixelColor(x, y).saturation() > 120) ++n;
            return n;
        };
        QTRY_VERIFY((image = o.win.w.grab().toImage(), marks(image) > 200));
        QVERIFY(image.save(dir + QStringLiteral("/xls-real-charts.png")));
    }

    // The objects that are still not read are named in the words after the open, each with how many, beside the picture that is.
    void theObjectsNotReadAreNamedWithTheirCountsAsItOpens()
    {
        OldWindow o;
        const QByteArray more = xlstest::pictureShape(0, {2, 0, 3, 0, 4, 0, 5, 0}) + xlstest::drawnObject(6, 2) + xlstest::pictureShape(0, {2, 0, 3, 0, 4, 0, 5, 0}) + xlstest::drawnObject(1, 3)
                                + xlstest::pictureShape(0, {2, 0, 3, 0, 4, 0, 5, 0}) + xlstest::drawnObject(7, 4);
        QVERIFY(o.open(oldBookWithPicture(more)));
        QCOMPARE(o.told.size(), 1);
        QVERIFY2(o.told[0].contains(QLatin1String("text boxes that could not be read; 1 in all, lines; 1 in all, form controls; 1 in all")), qPrintable(o.told[0]));
        QVERIFY2(!o.told[0].contains(QLatin1String("pictures")), qPrintable(o.told[0]));
        QTRY_COMPARE(int(o.win.w.objects()->describe(0).size()), 1);
    }

    // ---- text boxes of an old workbook

    // The box of a text box as drawn: the smallest rectangle that holds the pixels of its words (dark and not clear), and the part of the picture that is the box itself.
    static QRect inkOf(const QImage &image, const QColor &color = QColor(), int tolerance = 60)
    {
        QRect ink;
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x) {
                const QColor c = image.pixelColor(x, y);
                const bool dark = color.isValid() ? (std::abs(c.red() - color.red()) < tolerance && std::abs(c.green() - color.green()) < tolerance && std::abs(c.blue() - color.blue()) < tolerance)
                                                  : (c.red() + c.green() + c.blue() < 300);
                if (c.alpha() < 200 || !dark) continue;
                ink = ink.isNull() ? QRect(x, y, 1, 1) : ink.united(QRect(x, y, 1, 1));
            }
        return ink;
    }

    // The words of a text box are drawn where its alignment puts them in the box: across (left, centered, right) and up and down (top, middle, bottom).
    void theWordsOfAnOldTextBoxAreDrawnWhereTheirAlignmentPutsThem_data()
    {
        QTest::addColumn<int>("flags");
        QTest::addColumn<int>("across");   // 0 left, 1 centered, 2 right
        QTest::addColumn<int>("down");     // 0 top, 1 middle, 2 bottom
        QTest::newRow("left top") << 0x12 << 0 << 0;
        QTest::newRow("centered top") << 0x14 << 1 << 0;
        QTest::newRow("right top") << 0x16 << 2 << 0;
        QTest::newRow("centered middle") << 0x24 << 1 << 1;
        QTest::newRow("centered bottom") << 0x34 << 1 << 2;
        QTest::newRow("right bottom") << 0x36 << 2 << 2;
    }
    void theWordsOfAnOldTextBoxAreDrawnWhereTheirAlignmentPutsThem()
    {
        QFETCH(int, flags);
        QFETCH(int, across);
        QFETCH(int, down);
        OldWindow o;
        QVERIFY(o.open(oldBookWithTextBox(QStringLiteral("Quarterly totals"), flags)));
        QVERIFY2(o.told.isEmpty(), qPrintable(o.told.join(QLatin1Char('|'))));
        QVERIFY(o.win.w.objects());
        QTRY_COMPARE(int(o.win.w.objects()->describe(0).size()), 1);
        QPointF center;
        const QSizeF box(256, 80);
        const QImage image = drawnInBox(o.win.w, box, &center);
        QVERIFY(!image.isNull());
        const QRectF inner(center.x() - box.width() / 2, center.y() - box.height() / 2, box.width(), box.height());
        const QRect ink = inkOf(image);
        QVERIFY2(!ink.isNull(), "no words are drawn");
        QVERIFY2(inner.adjusted(-1, -1, 1, 1).contains(QRectF(ink)), qPrintable(QStringLiteral("the words are outside the box: %1,%2 %3x%4").arg(ink.x()).arg(ink.y()).arg(ink.width()).arg(ink.height())));
        const double inkCenterX = ink.center().x() - inner.left(), inkCenterY = ink.center().y() - inner.top();
        if (across == 0) QVERIFY2(ink.left() - inner.left() < box.width() * 0.2, qPrintable(QString::number(ink.left() - inner.left())));
        if (across == 1) QVERIFY2(std::abs(inkCenterX - box.width() / 2) < box.width() * 0.05, qPrintable(QString::number(inkCenterX)));
        if (across == 2) QVERIFY2(inner.right() - ink.right() < box.width() * 0.2, qPrintable(QString::number(inner.right() - ink.right())));
        if (down == 0) QVERIFY2(ink.top() - inner.top() < box.height() * 0.3, qPrintable(QString::number(ink.top() - inner.top())));
        if (down == 1) QVERIFY2(std::abs(inkCenterY - box.height() / 2) < box.height() * 0.12, qPrintable(QString::number(inkCenterY)));
        if (down == 2) QVERIFY2(inner.bottom() - ink.bottom() < box.height() * 0.3, qPrintable(QString::number(inner.bottom() - ink.bottom())));
        // (and the words span a part of the box, not all of it nor a dot)
        QVERIFY(ink.width() > box.width() * 0.2 && ink.width() < box.width() * 0.9);
    }

    // A box's fill and outline are drawn: the fill inside, the outline on the edge, and the words of each run in the run's own font: the small words small and black, the large ones large and blue.
    void theFillOutlineAndFontsOfAnOldTextBoxAreDrawn()
    {
        const QByteArray fonts = xlstest::font(QStringLiteral("Arial"), 8) + xlstest::font(QStringLiteral("Arial"), 28, 400, false, false, 0, 12);
        const QList<QPair<int, quint32>> props = {{0x0181, 0x0000FF}, {0x01BF, 0x00100010}, {0x01C0, 0x00FF00}, {0x01CB, 4 * 12700}, {0x01FF, 0x00080008}};
        OldWindow o;
        // (the words in the small font at first, then the large blue one: the first run is font 6, the second font 7)
        QVERIFY(o.open(oldBookWithTextBox(QStringLiteral("small BIG"), 0x12, props, {{0, 6}, {6, 7}}, fonts)));
        QTRY_COMPARE(int(o.win.w.objects()->describe(0).size()), 1);
        QPointF center;
        const QSizeF box(256, 80);
        const QImage image = drawnInBox(o.win.w, box, &center);
        QVERIFY(!image.isNull());
        const QPointF origin(center.x() - box.width() / 2, center.y() - box.height() / 2);
        // the fill (red) well inside the box, the outline (green) on its edge
        const QColor fill = image.pixelColor(int(origin.x()) + 8, int(origin.y()) + 70);
        QVERIFY2(fill.alpha() > 250 && fill.red() > 200 && fill.green() < 60 && fill.blue() < 60, qPrintable(fill.name()));
        const QColor edge = image.pixelColor(int(origin.x()) + 1, int(origin.y()) + 40);
        QVERIFY2(edge.alpha() > 250 && edge.green() > 180 && edge.red() < 60, qPrintable(edge.name()));
        // the small black words are low, the large blue ones are much higher (the heights are the letters' own, whatever this machine's font)
        const QRect small = inkOf(image, QColor(0, 0, 0), 60), big = inkOf(image, QColor(0, 0, 255), 60);
        QVERIFY2(!small.isNull(), "the small black words are not drawn");
        QVERIFY2(!big.isNull(), "the large blue words are not drawn");
        QVERIFY2(big.height() >= small.height() * 18 / 10, qPrintable(QStringLiteral("small %1 high, large %2 high").arg(small.height()).arg(big.height())));
        QVERIFY2(small.center().x() < big.center().x(), "the small words come before the large ones");
    }

    // A box with no fill and no outline shows the cells beneath it: nothing is drawn but its words.
    void anOldTextBoxWithNoFillHasNoBackground()
    {
        OldWindow o;
        QVERIFY(o.open(oldBookWithTextBox(QStringLiteral("x"), 0x12, {{0x01BF, 0x00100000}, {0x01FF, 0x00080000}})));
        QTRY_COMPARE(int(o.win.w.objects()->describe(0).size()), 1);
        QPointF center;
        const QSizeF box(256, 80);
        const QImage image = drawnInBox(o.win.w, box, &center);
        QVERIFY(!image.isNull());
        QCOMPARE(image.pixelColor(int(center.x() - 100), int(center.y() + 30)).alpha(), 0);
        QCOMPARE(image.pixelColor(int(center.x() - box.width() / 2 + 1), int(center.y())).alpha(), 0);
    }

    // A text box that is turned (the turn is in the shape's own property, in degrees) is drawn as its frame turned whole: a box of 256 by 80 turned a quarter covers a strip 80 wide in the middle, and nothing at its sides.
    void aTurnedOldTextBoxIsDrawnTurned_data()
    {
        QTest::addColumn<int>("degrees");
        QTest::newRow("0") << 0;
        QTest::newRow("90") << 90;
    }
    void aTurnedOldTextBoxIsDrawnTurned()
    {
        QFETCH(int, degrees);
        OldWindow o;
        QVERIFY(o.open(oldBookWithTextBox(QStringLiteral("x"), 0x12, {{0x0181, 0x0000FF}, {0x01BF, 0x00100010}, {0x01FF, 0x00080000}, {0x0004, quint32(degrees) << 16}})));
        QTRY_COMPARE(int(o.win.w.objects()->describe(0).size()), 1);
        QPointF center;
        const QSizeF box(256, 80);
        const QImage image = drawnInBox(o.win.w, box, &center);
        QVERIFY(!image.isNull());
        const QColor middle = image.pixelColor(int(center.x()), int(center.y() + 20));
        QVERIFY2(middle.alpha() > 250 && middle.red() > 200 && middle.green() < 60, qPrintable(middle.name()));
        const QColor side = image.pixelColor(int(center.x() + 90), int(center.y()));
        if (degrees == 0) QVERIFY2(side.alpha() > 250 && side.red() > 200, qPrintable(side.name()));
        else QVERIFY2(side.alpha() == 0, qPrintable(side.name()));
    }

    // A text box of an old workbook is kept by a copy saved as .xlsx: the file holds the box and its words, and opened again in a window (the app's own way) it is one object that draws the same words.
    void aTextBoxOfAnOldWorkbookSurvivesASaveAsXlsx()
    {
        const QList<QPair<int, quint32>> props = {{0x0181, 0x0000FF}, {0x01BF, 0x00100010}};
        OldWindow o;
        QVERIFY(o.open(oldBookWithTextBox(QStringLiteral("Kept words"), 0x14, props)));
        QTRY_COMPARE(int(o.win.w.objects()->describe(0).size()), 1);
        QPointF center;
        const QSizeF box(256, 80);
        const QImage before = drawnInBox(o.win.w, box, &center);
        QVERIFY(!inkOf(before).isNull());
        o.answer = o.folder.dir.filePath(QStringLiteral("copy.xlsx"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        QVERIFY(o.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        QFile file(o.answer);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray bytes = file.readAll();
        file.close();
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(bytes, parts));
        const QString drawing = QString::fromUtf8(parts.value(QStringLiteral("xl/drawings/drawing1.xml")));
        QVERIFY2(drawing.contains(QStringLiteral("txBox=\"1\"")) && drawing.contains(QStringLiteral("Kept words")), qPrintable(drawing));
        OldWindow back;
        QVERIFY(back.open(bytes, QStringLiteral("back.xlsx")));
        QVERIFY(back.win.w.objects());
        QTRY_COMPARE(int(back.win.w.objects()->describe(0).size()), 1);
        QPointF center2;
        const QImage after = drawnInBox(back.win.w, box, &center2);
        QVERIFY(!after.isNull());
        const QRect a = inkOf(before), b = inkOf(after);
        QVERIFY2(!b.isNull(), "the words are not drawn after the copy is opened");
        QVERIFY2(std::abs(a.width() - b.width()) <= 1 && std::abs(a.height() - b.height()) <= 1 && std::abs((a.center().x() - center.x()) - (b.center().x() - center2.x())) <= 1, qPrintable(QStringLiteral("%1,%2 %3x%4 against %5,%6 %7x%8").arg(a.x()).arg(a.y()).arg(a.width()).arg(a.height()).arg(b.x()).arg(b.y()).arg(b.width()).arg(b.height())));
        const QColor fill = after.pixelColor(int(center2.x() - 120), int(center2.y() + 35));
        QVERIFY2(fill.red() > 200 && fill.green() < 60 && fill.alpha() > 250, qPrintable(fill.name()));
        // (an .ods copy holds the box and its words too, and asks nothing; one saved as .xls says it will not have it)
        o.lossQuestions.clear();
        QVERIFY(o.win.w.saveAs(o.folder.dir.filePath(QStringLiteral("copy.ods")), true));
        QTRY_VERIFY_WITH_TIMEOUT(!o.win.w.isSaving(), 60000);
        QVERIFY2(o.lossQuestions.isEmpty(), qPrintable(o.lossQuestions.join(QLatin1Char('|'))));
        QFile ods(o.folder.dir.filePath(QStringLiteral("copy.ods")));
        QVERIFY(ods.open(QIODevice::ReadOnly));
        QMap<QString, QByteArray> odsParts;
        QVERIFY(jp::readZip(ods.readAll(), odsParts));
        QVERIFY2(odsParts.value(QStringLiteral("content.xml")).contains("draw:text-box") && odsParts.value(QStringLiteral("content.xml")).contains("Kept words"), "the .ods copy does not hold the text box");
        o.lossQuestions.clear();
        QVERIFY(o.win.w.saveAs(o.folder.dir.filePath(QStringLiteral("copy2.xls")), true));
        QTRY_VERIFY_WITH_TIMEOUT(!o.win.w.isSaving(), 60000);
        QVERIFY2(o.lossQuestions.join(QLatin1Char('|')).contains(QLatin1String("text boxes")), qPrintable(o.lossQuestions.join(QLatin1Char('|'))));
    }

    // Saved back to the old form, a workbook's text boxes are not kept, and the person is asked first and told in words that name them: Cancel makes no file; Continue makes a file with no box in it
    // when it is opened again. A workbook with no text box is asked nothing.
    void savingTextBoxesBackToTheOldFormAsksAndNamesThem()
    {
        const QString words = QStringLiteral("will not be in the copy: pictures, shapes, text boxes, and other drawing objects");
        {
            OldWindow o;
            QVERIFY(o.open(oldBookWithTextBox(QStringLiteral("Kept words"))));
            QTRY_COMPARE(int(o.win.w.objects()->describe(0).size()), 1);
            o.lossQuestions.clear();
            QVERIFY(o.win.w.saveAs(o.folder.dir.filePath(QStringLiteral("copy.xls")), true));
            QTRY_VERIFY_WITH_TIMEOUT(!o.win.w.isSaving(), 60000);
            QCOMPARE(o.lossQuestions.size(), 1);
            QVERIFY2(o.lossQuestions[0].contains(words), qPrintable(o.lossQuestions[0]));
            QFile f(o.folder.dir.filePath(QStringLiteral("copy.xls")));
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QByteArray bytes = f.readAll();
            f.close();
            OldWindow back;
            QVERIFY(back.open(bytes, QStringLiteral("back.xls")));
            QVERIFY(!back.win.w.objects() || back.win.w.objects()->describe(0).empty());
        }
        {
            // (the person says Cancel: nothing is made)
            OldWindow o;
            QVERIFY(o.open(oldBookWithTextBox(QStringLiteral("Kept words"))));
            QStringList asked;
            o.win.w.setLossAsker([&asked](const QString &, const QString &text) {
                asked << text;
                return CrunchWindow::LossAnswer::Cancel;
            });
            const QString target = o.folder.dir.filePath(QStringLiteral("none.xls"));
            QVERIFY(o.win.w.saveAs(target, true));
            QTRY_VERIFY_WITH_TIMEOUT(!o.win.w.isSaving(), 60000);
            QCOMPARE(asked.size(), 1);
            QVERIFY2(asked[0].contains(words), qPrintable(asked[0]));
            QVERIFY(!QFile::exists(target));
        }
        {
            OldWindow o;
            xlstest::Book b;
            b.globals(QByteArray());
            b.sheet(QStringLiteral("S"), xlstest::dimensions(8, 8) + xlstest::number(0, 0, 1));
            QVERIFY(o.open(b.file()));
            o.lossQuestions.clear();
            QVERIFY(o.win.w.saveAs(o.folder.dir.filePath(QStringLiteral("plain.xls")), true));
            QTRY_VERIFY_WITH_TIMEOUT(!o.win.w.isSaving(), 60000);
            QVERIFY2(o.lossQuestions.isEmpty(), qPrintable(o.lossQuestions.join(QLatin1Char('|'))));
        }
    }

    // Two text boxes of an old workbook (the first with two runs in two fonts, a fill, an outline, and its own insets; the second with two paragraphs, aligned right and at the bottom, no fill) saved as .xlsx
    // and as .ods keep, when each copy is read back into the drawing model, every value, in the order the boxes were drawn.
    void theTextBoxesOfAnOldWorkbookKeepTheirValuesInBothCopies()
    {
        const QByteArray fonts = xlstest::font(QStringLiteral("Arial"), 8) + xlstest::font(QStringLiteral("Courier New"), 28, 700, false, false, 0, 12);
        xlstest::Book b;
        b.globals(fonts);
        const QList<QPair<int, quint32>> first = {{0x0181, 0x0000FF}, {0x01BF, 0x00100010}, {0x01C0, 0x00FF00}, {0x01CB, 4 * 12700}, {0x01FF, 0x00080008}, {0x0081, 76200}, {0x0082, 38100}, {0x0083, 114300}, {0x0084, 19050}, {0x00BF, 0x00080000}};
        const QList<QPair<int, quint32>> second = {{0x01BF, 0x00100000}, {0x01FF, 0x00080000}};
        b.sheet(QStringLiteral("S"), xlstest::dimensions(12, 12) + xlstest::number(0, 0, 1) + xlstest::textBox({1, 0, 2, 0, 5, 0, 6, 0}, QStringLiteral("small BIG"), {{0, 6}, {6, 7}}, first, 0x14, 0, 1)
                                         + xlstest::textBox({7, 0, 8, 0, 10, 0, 11, 0}, QStringLiteral("Second\nline two"), {}, second, 0x36, 0, 2));
        OldWindow o;
        QVERIFY(o.open(b.file()));
        QTRY_COMPARE(int(o.win.w.objects()->describe(0).size()), 2);
        o.answer = o.folder.dir.filePath(QStringLiteral("copy.xlsx"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        QVERIFY(o.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        QVERIFY(o.win.w.saveAs(o.folder.dir.filePath(QStringLiteral("copy.ods")), true));
        QTRY_VERIFY_WITH_TIMEOUT(!o.win.w.isSaving(), 60000);
        QString why;
        QFile file(o.answer);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QVector<BoxModel> xlsx = boxesOfXlsx(file.readAll(), &why);
        const QVector<BoxModel> ods = boxesOfOds(o.folder.dir.filePath(QStringLiteral("copy.ods")), &why);
        // (the values the file gave: box one's words in two runs, each with its font, size, weight, and color, centered at the top, with its fill, outline, and insets; box two's two paragraphs, right and at the bottom)
        const QString one = QStringLiteral("Text Box 20000;FF0000;00FF00;50800;76200,38100,114300,19050;t;ctr:small /Arial/800/0/000000|BIG/Courier New/2800/1/0000FF");
        const QString two = QStringLiteral("Text Box 20001;none;none;9525;91440,45720,91440,45720;b;r:Second/Arial/1000/0/000000~r:line two/Arial/1000/0/000000");
        for (const QVector<BoxModel> &copy : {xlsx, ods}) {
            QVERIFY2(why.isEmpty(), qPrintable(why));
            QCOMPARE(int(copy.size()), 2);
            QCOMPARE(copy[0].toString(), one);
            QCOMPARE(copy[1].toString(), two);
            QCOMPARE(copy[0].col, 1);
            QCOMPARE(copy[0].row, 2);
            // (the second begins in the cell the file gave: an .ods copy puts it, as its columns' widths round, within a few pixels of the edge of the cell)
            const double at = copy[1].col + double(copy[1].colOff) / 609600;
            QVERIFY2(std::abs(at - 7.0) < 0.06 && copy[1].row == 8, qPrintable(QString::number(at)));
        }
    }

    // ---- shapes and lines of an old workbook

    // Whether the picture has ink of the color within two pixels of the point (where the line or the edge is drawn, whatever the pixels' own rounding).
    static bool inkNear(const QImage &image, const QPointF &at, const QColor &color, int tolerance = 70)
    {
        for (int dy = -2; dy <= 2; ++dy)
            for (int dx = -2; dx <= 2; ++dx) {
                const int x = int(at.x()) + dx, y = int(at.y()) + dy;
                if (!image.rect().contains(x, y)) continue;
                const QColor c = image.pixelColor(x, y);
                if (c.alpha() > 200 && std::abs(c.red() - color.red()) < tolerance && std::abs(c.green() - color.green()) < tolerance && std::abs(c.blue() - color.blue()) < tolerance) return true;
            }
        return false;
    }
    // How many pixels high the ink of the color is in the column of pixels at x (arrowheads are higher than the line).
    static int inkHigh(const QImage &image, int x, const QColor &color, int tolerance = 70)
    {
        int n = 0;
        for (int y = 0; y < image.height(); ++y) {
            const QColor c = image.pixelColor(x, y);
            if (c.alpha() > 200 && std::abs(c.red() - color.red()) < tolerance && std::abs(c.green() - color.green()) < tolerance && std::abs(c.blue() - color.blue()) < tolerance) ++n;
        }
        return n;
    }
    static const QList<int> &where() { static const QList<int> w = {1, 0, 2, 0, 5, 0, 6, 0}; return w; }

    // A rectangle, a rounded rectangle, and an oval are drawn as what they are: the fill (red) fills the shape's own outline (the oval and the rounded rectangle leave their corners clear, the rectangle does
    // not), and the outline (green) is on the edge.
    void aRectangleAnOvalAndARoundedRectangleAreDrawnAsTheyAre_data()
    {
        QTest::addColumn<int>("type");
        QTest::addColumn<int>("objectType");
        QTest::addColumn<bool>("cornerFilled");
        QTest::newRow("rectangle") << 1 << 2 << true;
        QTest::newRow("rounded rectangle") << 2 << 2 << false;
        QTest::newRow("oval") << 3 << 3 << false;
    }
    void aRectangleAnOvalAndARoundedRectangleAreDrawnAsTheyAre()
    {
        QFETCH(int, type);
        QFETCH(int, objectType);
        QFETCH(bool, cornerFilled);
        const QList<QPair<int, quint32>> props = {{0x0181, 0x0000FF}, {0x01BF, 0x00100010}, {0x01C0, 0x00FF00}, {0x01CB, 4 * 12700}, {0x01FF, 0x00080008}};
        OldWindow o;
        QVERIFY(o.open(oldBookWithObjects(xlstest::drawnShape(where(), props, type, objectType))));
        QVERIFY2(o.told.isEmpty(), qPrintable(o.told.join(QLatin1Char('|'))));
        QVERIFY(o.win.w.objects());
        QTRY_COMPARE(int(o.win.w.objects()->describe(0).size()), 1);
        QPointF center;
        const QSizeF box(256, 80);
        const QImage image = drawnInBox(o.win.w, box, &center);
        QVERIFY(!image.isNull());
        const QPointF origin(center.x() - box.width() / 2, center.y() - box.height() / 2);
        const QColor middle = image.pixelColor(int(center.x()), int(center.y()));
        QVERIFY2(middle.alpha() > 250 && middle.red() > 200 && middle.green() < 60 && middle.blue() < 60, qPrintable(middle.name()));
        const QColor edge = image.pixelColor(int(origin.x()) + 1, int(center.y()));
        QVERIFY2(edge.alpha() > 250 && edge.green() > 180 && edge.red() < 60, qPrintable(edge.name()));
        const QColor corner = image.pixelColor(int(origin.x()) + (cornerFilled ? 5 : 0), int(origin.y()) + (cornerFilled ? 5 : 0));
        if (cornerFilled) QVERIFY2(corner.alpha() > 250, qPrintable(corner.name()));
        else QVERIFY2(corner.alpha() == 0, qPrintable(corner.name()));
        // (and nothing is drawn well outside the frame: the outline's own half width is the most that reaches out)
        QCOMPARE(image.pixelColor(int(origin.x()) - 4, int(center.y())).alpha(), 0);
    }

    // The words of a shape are drawn in it (a shape with words is a shape with text): dark ink inside an oval, in its middle.
    void theWordsOfAnOldShapeAreDrawnInIt()
    {
        const QList<QPair<int, quint32>> props = {{0x0181, 0x00FFFF}, {0x01BF, 0x00100010}, {0x01FF, 0x00080000}};
        OldWindow o;
        QVERIFY(o.open(oldBookWithObjects(xlstest::drawnShape(where(), props, 3, 3, 1, QStringLiteral("Close"), true))));
        QVERIFY2(o.told.isEmpty(), qPrintable(o.told.join(QLatin1Char('|'))));
        QTRY_COMPARE(int(o.win.w.objects()->describe(0).size()), 1);
        QPointF center;
        const QSizeF box(256, 80);
        const QImage image = drawnInBox(o.win.w, box, &center);
        QVERIFY(!image.isNull());
        const QRect ink = inkOf(image);
        QVERIFY2(!ink.isNull(), "no words are drawn");
        const QRectF inner(center.x() - box.width() / 2, center.y() - box.height() / 2, box.width(), box.height());
        QVERIFY2(inner.contains(QRectF(ink)) && ink.width() > 10 && ink.width() < box.width() * 0.6, qPrintable(QStringLiteral("%1,%2 %3x%4").arg(ink.x()).arg(ink.y()).arg(ink.width()).arg(ink.height())));
        // (the oval is filled yellow around the words, and clear at its corner)
        const QColor fill = image.pixelColor(int(center.x() - 100), int(center.y()));
        QVERIFY2(fill.alpha() > 250 && fill.red() > 200 && fill.green() > 200 && fill.blue() < 60, qPrintable(fill.name()));
        QCOMPARE(image.pixelColor(int(inner.left()) + 3, int(inner.top()) + 3).alpha(), 0);
    }

    // A line runs the way its frame's flips say: the ink lies along the diagonal from the top left to the bottom right, or along the other, and a line that runs up and to the left is the same line as one
    // that runs down and to the right (never mirrored).
    void aLineIsDrawnAlongTheDiagonalItsFlipsSay_data()
    {
        QTest::addColumn<quint32>("flags");
        QTest::addColumn<bool>("mainDiagonal");
        QTest::newRow("down right") << quint32(0x0A00) << true;
        QTest::newRow("up left (both flips)") << quint32(0x0AC0) << true;
        QTest::newRow("up right (flipped up and down)") << quint32(0x0A80) << false;
        QTest::newRow("down left (flipped across)") << quint32(0x0A40) << false;
    }
    void aLineIsDrawnAlongTheDiagonalItsFlipsSay()
    {
        QFETCH(quint32, flags);
        QFETCH(bool, mainDiagonal);
        const QColor blue(0, 0, 255);
        OldWindow o;
        QVERIFY(o.open(oldBookWithObjects(xlstest::drawnShape(where(), {{0x01C0, 0xFF0000}, {0x01CB, 4 * 12700}, {0x01FF, 0x00080008}}, 20, 1, 1, QString(), false, flags))));
        QVERIFY2(o.told.isEmpty(), qPrintable(o.told.join(QLatin1Char('|'))));
        QTRY_COMPARE(int(o.win.w.objects()->describe(0).size()), 1);
        QPointF center;
        const QSizeF box(256, 80);
        const QImage image = drawnInBox(o.win.w, box, &center);
        QVERIFY(!image.isNull());
        const QPointF origin(center.x() - box.width() / 2, center.y() - box.height() / 2);
        // the two points on each diagonal, a quarter and three quarters along
        const QPointF a(origin.x() + box.width() * 0.25, origin.y() + box.height() * 0.25), b(origin.x() + box.width() * 0.75, origin.y() + box.height() * 0.75);
        const QPointF c(origin.x() + box.width() * 0.75, origin.y() + box.height() * 0.25), d(origin.x() + box.width() * 0.25, origin.y() + box.height() * 0.75);
        QVERIFY2(inkNear(image, mainDiagonal ? a : c, blue) && inkNear(image, mainDiagonal ? b : d, blue), "the line is not on its diagonal");
        QVERIFY2(!inkNear(image, mainDiagonal ? c : a, blue) && !inkNear(image, mainDiagonal ? d : b, blue), "the line is mirrored: ink lies on the other diagonal");
    }

    // The arrowhead of each end is drawn at that end: the line's ink is as high as its width along the shaft and much higher at the end that has a head.
    void anArrowheadIsDrawnAtTheEndThatHasOne_data()
    {
        QTest::addColumn<int>("start");
        QTest::addColumn<int>("end");
        QTest::newRow("none") << 0 << 0;
        QTest::newRow("at the end") << 0 << 1;
        QTest::newRow("at the start") << 1 << 0;
        QTest::newRow("at both") << 1 << 1;
    }
    void anArrowheadIsDrawnAtTheEndThatHasOne()
    {
        QFETCH(int, start);
        QFETCH(int, end);
        const QColor blue(0, 0, 255);
        const QList<QPair<int, quint32>> props = {{0x01C0, 0xFF0000}, {0x01CB, 3 * 12700}, {0x01FF, 0x00080008}, {0x01D0, quint32(start)}, {0x01D1, quint32(end)}, {0x01D2, 2}, {0x01D3, 2}, {0x01D4, 2}, {0x01D5, 2}};
        OldWindow o;
        QVERIFY(o.open(oldBookWithObjects(xlstest::drawnShape({1, 0, 2, 0, 5, 0, 2, 0}, props, 20, 1))));
        QVERIFY2(o.told.isEmpty(), qPrintable(o.told.join(QLatin1Char('|'))));
        QTRY_COMPARE(int(o.win.w.objects()->describe(0).size()), 1);
        QPointF center;
        const QSizeF box(256, 80);
        const QImage image = drawnInBox(o.win.w, box, &center);
        QVERIFY(!image.isNull());
        const int left = int(center.x() - box.width() / 2), right = int(center.x() + box.width() / 2);
        const int shaft = inkHigh(image, int(center.x()), blue);
        QVERIFY2(shaft >= 2 && shaft <= 6, qPrintable(QString::number(shaft)));
        // (the highest the ink is in the last twenty pixels at each end: a head is a good deal higher than the shaft)
        int atStart = 0, atEnd = 0;
        for (int k = 1; k <= 20; ++k) {
            atStart = std::max(atStart, inkHigh(image, left + k, blue));
            atEnd = std::max(atEnd, inkHigh(image, right - k, blue));
        }
        if (start) QVERIFY2(atStart >= shaft * 2 && atStart >= shaft + 4, qPrintable(QStringLiteral("start head %1 high, shaft %2").arg(atStart).arg(shaft)));
        else QVERIFY2(atStart <= shaft + 1, qPrintable(QStringLiteral("start %1 high, shaft %2").arg(atStart).arg(shaft)));
        if (end) QVERIFY2(atEnd >= shaft * 2 && atEnd >= shaft + 4, qPrintable(QStringLiteral("end head %1 high, shaft %2").arg(atEnd).arg(shaft)));
        else QVERIFY2(atEnd <= shaft + 1, qPrintable(QStringLiteral("end %1 high, shaft %2").arg(atEnd).arg(shaft)));
    }

    // A dashed line has gaps along it and a solid one has none.
    void aDashedLineHasGapsAndASolidOneHasNone()
    {
        const QColor blue(0, 0, 255);
        int gaps[2] = {0, 0};
        for (int dashed = 0; dashed < 2; ++dashed) {
            QList<QPair<int, quint32>> props = {{0x01C0, 0xFF0000}, {0x01CB, 3 * 12700}, {0x01FF, 0x00080008}};
            if (dashed) props << QPair<int, quint32>{0x01CE, 6};
            OldWindow o;
            QVERIFY(o.open(oldBookWithObjects(xlstest::drawnShape({1, 0, 2, 0, 5, 0, 2, 0}, props, 20, 1))));
            QTRY_COMPARE(int(o.win.w.objects()->describe(0).size()), 1);
            QPointF center;
            const QSizeF box(256, 80);
            const QImage image = drawnInBox(o.win.w, box, &center);
            QVERIFY(!image.isNull());
            const int y = int(center.y());
            bool in = false;
            for (int x = int(center.x() - 120); x < int(center.x() + 120); ++x) {
                const bool ink = inkNear(image, QPointF(x, y), blue) && inkHigh(image, x, blue) > 0;
                if (!ink && in) ++gaps[dashed];
                in = ink;
            }
        }
        QCOMPARE(gaps[0], 0);
        QVERIFY2(gaps[1] >= 4, qPrintable(QString::number(gaps[1])));
    }

    // A shape and a line of an old workbook survive a copy saved as .xlsx and as .ods (opened again by the program's own way): the pictures drawn are the same, the line still runs the same way, and its
    // arrowhead is still at the same end. Saved back to the old form, the person is asked and told that shapes are not kept.
    void aShapeAndALineOfAnOldWorkbookSurviveASaveAsXlsxAndOds_data()
    {
        QTest::addColumn<int>("which");
        QTest::newRow("a line with an arrowhead") << 0;
        QTest::newRow("an oval with words") << 1;
    }
    void aShapeAndALineOfAnOldWorkbookSurviveASaveAsXlsxAndOds()
    {
        QFETCH(int, which);
        const QColor blue(0, 0, 255);
        const QSizeF box(256, 80);
        // (a line that runs up and to the right, with an arrowhead at its end; and a rectangle with a name)
        const QList<QPair<int, quint32>> lineProps = {{0x01C0, 0xFF0000}, {0x01CB, 3 * 12700}, {0x01FF, 0x00080008}, {0x01D1, 1}, {0x01D4, 2}, {0x01D5, 2}};
        const QList<QPair<int, quint32>> shapeProps = {{0x0181, 0x0000FF}, {0x01BF, 0x00100010}, {0x01C0, 0x00FF00}, {0x01CB, 4 * 12700}, {0x01FF, 0x00080008}};
        {
            const QByteArray book = oldBookWithObjects(which == 0 ? xlstest::drawnShape(where(), lineProps, 20, 1, 1, QString(), false, 0x0A80) : xlstest::drawnShape(where(), shapeProps, 3, 3, 1, QStringLiteral("Kept words"), true));
            OldWindow o;
            QVERIFY(o.open(book));
            QTRY_COMPARE(int(o.win.w.objects()->describe(0).size()), 1);
            QPointF center;
            const QImage before = drawnInBox(o.win.w, box, &center);
            QVERIFY(!before.isNull());
            const QPointF origin(center.x() - box.width() / 2, center.y() - box.height() / 2);
            const auto checkLine = [&](const QImage &image, const QPointF &c, const char *what) {
                const QPointF at(c.x() - box.width() / 2, c.y() - box.height() / 2);
                // up and to the right: ink at the bottom left quarter and the top right quarter, none on the other diagonal
                QVERIFY2(inkNear(image, QPointF(at.x() + box.width() * 0.25, at.y() + box.height() * 0.75), blue) && inkNear(image, QPointF(at.x() + box.width() * 0.75, at.y() + box.height() * 0.25), blue), what);
                QVERIFY2(!inkNear(image, QPointF(at.x() + box.width() * 0.25, at.y() + box.height() * 0.25), blue) && !inkNear(image, QPointF(at.x() + box.width() * 0.75, at.y() + box.height() * 0.75), blue), what);
                // the head is at the end (the top right), not at the start
                const int atStart = inkHigh(image, int(c.x() - box.width() / 2) + 6, blue), atEnd = inkHigh(image, int(c.x() + box.width() / 2) - 8, blue);
                QVERIFY2(atEnd >= 6 && atStart <= atEnd, what);
            };
            const auto checkShape = [&](const QImage &image, const QPointF &c, const char *what) {
                const QColor middle = image.pixelColor(int(c.x()) - 80, int(c.y()));
                QVERIFY2(middle.alpha() > 250 && middle.red() > 200 && middle.green() < 60 && middle.blue() < 60, what);
                QCOMPARE(image.pixelColor(int(c.x() - box.width() / 2) + 3, int(c.y() - box.height() / 2) + 3).alpha(), 0);
                QVERIFY2(!inkOf(image).isNull(), what);
            };
            if (which == 0) checkLine(before, center, "before the save");
            else checkShape(before, center, "before the save");
            (void)origin;
            // (saved back to the old form: asked first, in words that name shapes; the copy has no object)
            {
            o.lossQuestions.clear();
            QVERIFY(o.win.w.saveAs(o.folder.dir.filePath(QStringLiteral("copy%1.xls").arg(which)), true));
            QTRY_VERIFY_WITH_TIMEOUT(!o.win.w.isSaving(), 60000);
            QCOMPARE(o.lossQuestions.size(), 1);
            QVERIFY2(o.lossQuestions[0].contains(QStringLiteral("will not be in the copy: pictures, shapes, text boxes, and other drawing objects")), qPrintable(o.lossQuestions[0]));
            QFile f(o.folder.dir.filePath(QStringLiteral("copy%1.xls").arg(which)));
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QByteArray oldBytes = f.readAll();
            f.close();
            OldWindow oldBack;
            QVERIFY(oldBack.open(oldBytes, QStringLiteral("back.xls")));
            QVERIFY(!oldBack.win.w.objects() || oldBack.win.w.objects()->describe(0).empty());
            }
            for (const QString &ext : {QStringLiteral("xlsx"), QStringLiteral("ods")}) {
                const QString target = o.folder.dir.filePath(QStringLiteral("copy%1.%2").arg(which).arg(ext));
                o.lossQuestions.clear();
                if (ext == QLatin1String("xlsx")) {
                    // (the window's own save, which asks for a name: the picker answers)
                    o.answer = target;
                    QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
                    QVERIFY(o.win.w.save());
                    QVERIFY2(savedOk(saved), "the save failed");
                } else {
                    QSignalSpy copied(&o.win.w, &CrunchWindow::copyExported);
                    QVERIFY(o.win.w.saveAs(target, true));
                    QVERIFY2(copied.wait(60000) && copied.last().value(1).toBool(), "the copy failed");
                }
                QTRY_VERIFY_WITH_TIMEOUT(!o.win.w.isSaving() && !o.win.w.isCalculating(), 60000);
                QVERIFY2(o.lossQuestions.isEmpty(), qPrintable(o.lossQuestions.join(QLatin1Char('|'))));
                QFile file(target);
                QVERIFY(file.open(QIODevice::ReadOnly));
                const QByteArray bytes = file.readAll();
                file.close();
                QMap<QString, QByteArray> parts;
                QVERIFY(jp::readZip(bytes, parts));
                if (ext == QLatin1String("xlsx")) {
                    const QString drawing = QString::fromUtf8(parts.value(QStringLiteral("xl/drawings/drawing1.xml")));
                    QVERIFY2(which == 0 ? drawing.contains(QStringLiteral("cxnSp")) : (drawing.contains(QStringLiteral("prst=\"ellipse\"")) && !drawing.contains(QStringLiteral("txBox")) && drawing.contains(QStringLiteral("Kept words"))), qPrintable(drawing));
                } else {
                    const QByteArray content = parts.value(QStringLiteral("content.xml"));
                    QVERIFY2(which == 0 ? ((content.contains("draw:line") || content.contains("draw:connector")) && content.contains("draw:marker-end")) : content.contains("Kept words"), "the .ods copy does not hold the object");
                }
                OldWindow back;
                QVERIFY(back.open(bytes, QStringLiteral("back.") + ext));
                QVERIFY(back.win.w.objects());
                QTRY_COMPARE(int(back.win.w.objects()->describe(0).size()), 1);
                QPointF center2;
                const QImage after = drawnInBox(back.win.w, box, &center2);
                QVERIFY(!after.isNull());
                if (which == 0) checkLine(after, center2, ext == QLatin1String("xlsx") ? "after the .xlsx copy is opened" : "after the .ods copy is opened");
                else checkShape(after, center2, ext == QLatin1String("xlsx") ? "after the .xlsx copy is opened" : "after the .ods copy is opened");
            }
        }
    }

    // Each end of a line keeps its arrowhead (or none) through a copy saved as .xlsx and as .ods, opened again by the program's own way: a head at the start only, at the end only, at both, and on a line that
    // runs up and to the left (whose start is at the right). A head at the wrong end is seen: the picture is drawn and the ink at each end is measured.
    void theEndsOfALineKeepTheirArrowheadsThroughACopy_data()
    {
        QTest::addColumn<quint32>("flags");
        QTest::addColumn<int>("start");
        QTest::addColumn<int>("end");
        QTest::addColumn<bool>("headLeft");
        QTest::addColumn<bool>("headRight");
        // (flags 0x0A80 is a line that runs up and to the right: its start is at the left; 0x0AC0 runs up and to the left: its start is at the right)
        QTest::newRow("a head at the start only, up right") << quint32(0x0A80) << 1 << 0 << true << false;
        QTest::newRow("a head at the end only, up right") << quint32(0x0A80) << 0 << 1 << false << true;
        QTest::newRow("a head at both ends") << quint32(0x0A80) << 1 << 1 << true << true;
        QTest::newRow("a head at the end only, up left") << quint32(0x0AC0) << 0 << 1 << true << false;
        QTest::newRow("a head at the start only, up left") << quint32(0x0AC0) << 1 << 0 << false << true;
    }
    void theEndsOfALineKeepTheirArrowheadsThroughACopy()
    {
        QFETCH(quint32, flags);
        QFETCH(int, start);
        QFETCH(int, end);
        QFETCH(bool, headLeft);
        QFETCH(bool, headRight);
        const QColor blue(0, 0, 255);
        const QSizeF box(256, 80);
        const QList<QPair<int, quint32>> props = {{0x01C0, 0xFF0000}, {0x01CB, 3 * 12700}, {0x01FF, 0x00080008}, {0x01D0, quint32(start)}, {0x01D1, quint32(end)}, {0x01D2, 2}, {0x01D3, 2}, {0x01D4, 2}, {0x01D5, 2}};
        const auto check = [&](const QImage &image, const QPointF &c, const QString &what) {
            QVERIFY2(!image.isNull(), qPrintable(what));
            const int left = int(c.x() - box.width() / 2), right = int(c.x() + box.width() / 2);
            const int shaft = inkHigh(image, int(c.x()), blue);
            QVERIFY2(shaft >= 2 && shaft <= 8, qPrintable(what + QStringLiteral(": shaft ") + QString::number(shaft)));
            int atLeft = 0, atRight = 0;
            for (int k = 3; k <= 20; ++k) {
                atLeft = std::max(atLeft, inkHigh(image, left + k, blue));
                atRight = std::max(atRight, inkHigh(image, right - k, blue));
            }
            const auto headOf = [&](int ink) { return ink >= shaft * 2 && ink >= shaft + 4; };
            const QString numbers = QStringLiteral("%1: left %2 high, right %3 high, shaft %4").arg(what).arg(atLeft).arg(atRight).arg(shaft);
            QVERIFY2(headOf(atLeft) == headLeft, qPrintable(numbers));
            QVERIFY2(headOf(atRight) == headRight, qPrintable(numbers));
            if (!headLeft) QVERIFY2(atLeft <= shaft + 1, qPrintable(numbers));
            if (!headRight) QVERIFY2(atRight <= shaft + 1, qPrintable(numbers));
        };
        OldWindow o;
        QVERIFY(o.open(oldBookWithObjects(xlstest::drawnShape(where(), props, 20, 1, 1, QString(), false, flags))));
        QTRY_COMPARE(int(o.win.w.objects()->describe(0).size()), 1);
        QPointF center;
        check(drawnInBox(o.win.w, box, &center), center, QStringLiteral("before the save"));
        for (const QString &ext : {QStringLiteral("xlsx"), QStringLiteral("ods")}) {
            const QString target = o.folder.dir.filePath(QStringLiteral("ends.%1").arg(ext));
            o.lossQuestions.clear();
            if (ext == QLatin1String("xlsx")) {
                o.answer = target;
                QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
                QVERIFY(o.win.w.save());
                QVERIFY2(savedOk(saved), "the save failed");
            } else {
                QSignalSpy copied(&o.win.w, &CrunchWindow::copyExported);
                QVERIFY(o.win.w.saveAs(target, true));
                QVERIFY2(copied.wait(60000) && copied.last().value(1).toBool(), "the copy failed");
            }
            QTRY_VERIFY_WITH_TIMEOUT(!o.win.w.isSaving() && !o.win.w.isCalculating(), 60000);
            QFile file(target);
            QVERIFY(file.open(QIODevice::ReadOnly));
            const QByteArray bytes = file.readAll();
            file.close();
            OldWindow back;
            QVERIFY(back.open(bytes, QStringLiteral("back.") + ext));
            QVERIFY(back.win.w.objects());
            QTRY_COMPARE(int(back.win.w.objects()->describe(0).size()), 1);
            QPointF center2;
            check(drawnInBox(back.win.w, box, &center2), center2, QStringLiteral("after the .") + ext + QStringLiteral(" copy is opened"));
        }
    }

    // A copy saved as .xls does not hold the pictures, and says so before it is made; one saved as .xlsx holds them.
    void theCopiesSayWhatBecomesOfThePictures()
    {
        OldWindow o;
        QVERIFY(o.open(oldBookWithPicture()));
        o.told.clear();
        o.lossQuestions.clear();
        QVERIFY(o.win.w.saveAs(o.folder.dir.filePath(QStringLiteral("copy.xls")), true));
        QTRY_VERIFY_WITH_TIMEOUT(!o.win.w.isSaving(), 60000);
        QVERIFY(!o.lossQuestions.isEmpty());
        QVERIFY2(o.lossQuestions.join(QLatin1Char('|')).contains(QLatin1String("will not be in the copy: pictures")), qPrintable(o.lossQuestions.join(QLatin1Char('|'))));
        // (an OpenDocument copy holds the picture, and says nothing is left out)
        o.lossQuestions.clear();
        QVERIFY(o.win.w.saveAs(o.folder.dir.filePath(QStringLiteral("copy.ods")), true));
        QTRY_VERIFY_WITH_TIMEOUT(!o.win.w.isSaving(), 60000);
        QVERIFY2(o.lossQuestions.isEmpty(), qPrintable(o.lossQuestions.join(QLatin1Char('|'))));
        {
            QFile ods(o.folder.dir.filePath(QStringLiteral("copy.ods")));
            QVERIFY(ods.open(QIODevice::ReadOnly));
            QMap<QString, QByteArray> odsParts;
            QVERIFY(jp::readZip(ods.readAll(), odsParts));
            QVERIFY(odsParts.value(QStringLiteral("content.xml")).contains("draw:image"));
        }
        o.answer = o.folder.dir.filePath(QStringLiteral("now.xlsx"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        QVERIFY(o.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        QVERIFY2(!o.told.join(QLatin1Char('|')).contains(QLatin1String("pictures")), qPrintable(o.told.join(QLatin1Char('|'))));
        QFile file(o.answer);
        QVERIFY(file.open(QIODevice::ReadOnly));
        jp::office::Package pkg;
        QString why;
        QVERIFY2(pkg.readLazy(file.readAll(), &why), qPrintable(why));
        QVERIFY(pkg.hasPart(QStringLiteral("/xl/media/image1.png")));
    }

    // A picture that is turned in an old workbook is saved as an .xlsx with its frame (the place and size its cells make) and how far it is turned, and the saved file opens with the picture, drawn.
    void aTurnedPictureIsSavedWithItsFrameAndTurnAndComesBack()
    {
        OldWindow o;
        QVERIFY(o.open(oldBookWithPicture(QByteArray(), {{0x0004, 0x001E0000}})));
        o.told.clear();
        o.answer = o.folder.dir.filePath(QStringLiteral("turned.xlsx"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        QVERIFY(o.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        QFile file(o.answer);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray bytes = file.readAll();
        file.close();
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(bytes, parts));
        const QString drawing = QString::fromUtf8(parts.value(QStringLiteral("xl/drawings/drawing1.xml")));
        QVERIFY2(drawing.contains(QStringLiteral("rot=\"1800000\"")), qPrintable(drawing));
        QVERIFY2(!drawing.contains(QStringLiteral("cx=\"0\"")) && !drawing.contains(QStringLiteral("cy=\"0\"")), qPrintable(drawing));
        // opened again through the window, the picture is there and draws something in the middle of its box
        OldWindow back;
        QVERIFY(back.open(bytes, QStringLiteral("back.xlsx")));
        crunch::SheetObjects *objects = back.win.w.objects();
        QVERIFY(objects);
        QTRY_COMPARE(int(objects->describe(0).size()), 1);
        QCOMPARE(int(objects->describe(0)[0].kind), int(jp::office::sheet::ObjectKind::Picture));
        std::vector<jp::grid::LayerObject> drawn = objects->printObjects(0);
        QCOMPARE(int(drawn.size()), 1);
        jp::grid::RenderRequest request;
        request.pixels = QSize(96, 48);
        request.units = QSizeF(96, 48);
        request.inner = QRectF(0, 0, 96, 48);
        if (drawn[0].settle) drawn[0].settle(&drawn[0]);
        QVERIFY(drawn[0].render);
        const QImage image = drawn[0].render(request);
        QVERIFY(!image.isNull());
        QVERIFY2(image.pixelColor(48, 24).alpha() > 0, "the picture draws nothing");
    }

    // A picture of 120 by 60 with a red corner at its top left, a green one at its bottom right, and blue between (marks of 12 by 12, in a picture 10 times as large as that is drawn).
    static QImage markedPicture()
    {
        QImage image(120, 60, QImage::Format_RGB32);
        image.fill(QColor(0x30, 0x40, 0xD0));
        for (int y = 0; y < 12; ++y)
            for (int x = 0; x < 12; ++x) {
                image.setPixelColor(x, y, QColor(0xE0, 0x20, 0x20));
                image.setPixelColor(119 - x, 59 - y, QColor(0x20, 0xC0, 0x20));
            }
        return image;
    }
    // The first object of the window's sheet drawn in a box of `box` (the grid's units at 100%), as the sheet's object layer asks for it: with the margin the object says, and the box inside that.
    static QImage drawnInBox(CrunchWindow &w, const QSizeF &box, QPointF *center)
    {
        crunch::SheetObjects *objects = w.objects();
        if (!objects) return QImage();
        std::vector<jp::grid::LayerObject> drawn = objects->printObjects(0);
        if (drawn.size() != 1) return QImage();
        if (drawn[0].settle) drawn[0].settle(&drawn[0]);
        const double m = std::ceil(drawn[0].margin);
        jp::grid::RenderRequest request;
        request.units = box;
        request.pixels = QSize(int(box.width() + 2 * m), int(box.height() + 2 * m));
        request.inner = QRectF(m, m, box.width(), box.height());
        *center = request.inner.center();
        return drawn[0].render ? drawn[0].render(request) : QImage();
    }
    // Whether the picture holds the mark's color within a few pixels of `where` (a point of the picture's own frame, from the frame's middle, as the frame is turned by `degrees`).
    static bool markAt(const QImage &image, const QPointF &center, const QPointF &where, double degrees, const QColor &color)
    {
        const double r = degrees * 3.14159265358979323846 / 180;
        const QPointF at(center.x() + where.x() * std::cos(r) - where.y() * std::sin(r), center.y() + where.x() * std::sin(r) + where.y() * std::cos(r));
        const QColor seen = image.pixelColor(int(std::floor(at.x())), int(std::floor(at.y())));
        return seen.alpha() > 250 && std::abs(seen.red() - color.red()) < 24 && std::abs(seen.green() - color.green()) < 24 && std::abs(seen.blue() - color.blue()) < 24;
    }
    // What a turned picture looks like when it is turned as a whole: a mark's place and nothing outside the frame, whatever the proportions of the box it is put in.
    void checkTurned(const QImage &image, const QPointF &center, const QSizeF &frame, double degrees)
    {
        QVERIFY(!image.isNull());
        const QColor red(0xE0, 0x20, 0x20), green(0x20, 0xC0, 0x20), blue(0x30, 0x40, 0xD0);
        const double hw = frame.width() / 2, hh = frame.height() / 2;
        QVERIFY2(markAt(image, center, QPointF(-hw + 5, -hh + 5), degrees, red), "the red corner is not where the turn puts it");
        QVERIFY2(markAt(image, center, QPointF(hw - 5, hh - 5), degrees, green), "the green corner is not where the turn puts it");
        QVERIFY2(markAt(image, center, QPointF(0, 0), degrees, blue), "the middle is not the picture");
        // the other two corners are blue, and just outside each side there is nothing (a sheared picture has its sides elsewhere)
        QVERIFY2(markAt(image, center, QPointF(hw - 5, -hh + 5), degrees, blue), "the top right corner is not blue");
        QVERIFY2(markAt(image, center, QPointF(-hw + 5, hh - 5), degrees, blue), "the bottom left corner is not blue");
        for (const QPointF &outside : {QPointF(0, -hh - 4), QPointF(0, hh + 4), QPointF(-hw - 4, 0), QPointF(hw + 4, 0), QPointF(hw + 4, hh + 4), QPointF(-hw - 4, -hh - 4)}) {
            const double r = degrees * 3.14159265358979323846 / 180;
            const int x = int(std::floor(center.x() + outside.x() * std::cos(r) - outside.y() * std::sin(r))), y = int(std::floor(center.y() + outside.x() * std::sin(r) + outside.y() * std::cos(r)));
            QVERIFY2(!image.rect().contains(x, y) || image.pixelColor(x, y).alpha() == 0, qPrintable(QStringLiteral("something is drawn outside the frame at %1,%2 (turn %3)").arg(x).arg(y).arg(degrees)));
        }
    }

    // The share of a picture cut off each side (properties 0x0100 top, 0x0101 bottom, 0x0102 left, 0x0103 right, each a fraction of the whole picture's height or width): what shows in the frame is the
    // rest, stretched over it. The picture is a gradient (red with the distance across, green with the distance down), so that every sample says which part of the picture it is.
    void theShareCutOffEachSideOfAPictureIsWhatTheFileSays()
    {
        QImage gradient(128, 64, QImage::Format_RGB32);
        for (int y = 0; y < gradient.height(); ++y)
            for (int x = 0; x < gradient.width(); ++x) gradient.setPixelColor(x, y, QColor(x * 2, y * 4, 0x80));
        const double left = 0.125, top = 0.25, right = 0.375, bottom = 0.0625;
        OldWindow o;
        QVERIFY(o.open(oldBookWithPicture(QByteArray(), {{0x0100, quint32(top * 65536)}, {0x0101, quint32(bottom * 65536)}, {0x0102, quint32(left * 65536)}, {0x0103, quint32(right * 65536)}}, gradient)));
        QVERIFY(o.win.w.objects());
        QTRY_COMPARE(int(o.win.w.objects()->describe(0).size()), 1);
        QPointF center;
        const QImage image = drawnInBox(o.win.w, QSizeF(100, 50), &center);
        QVERIFY(!image.isNull());
        const QPointF origin(center.x() - 50, center.y() - 25);
        for (const double u : {0.1, 0.5, 0.9})
            for (const double v : {0.1, 0.5, 0.9}) {
                const QColor seen = image.pixelColor(int(origin.x() + u * 100), int(origin.y() + v * 50));
                const double wantRed = 255 * (left + u * (1 - left - right)), wantGreen = 255 * (top + v * (1 - top - bottom));
                QVERIFY2(std::abs(seen.red() - wantRed) < 12 && std::abs(seen.green() - wantGreen) < 12,
                         qPrintable(QStringLiteral("at %1,%2 of the frame: red %3 (wanted %4), green %5 (wanted %6)").arg(u).arg(v).arg(seen.red()).arg(wantRed).arg(seen.green()).arg(wantGreen)));
            }
    }

    // A picture of an old workbook, turned 30, 90, and 180 degrees, is drawn as a whole frame turned: the box the sheet gives it is the frame, whatever its proportions.
    void aTurnedPictureOfAnOldWorkbookIsNotSheared_data()
    {
        QTest::addColumn<int>("degrees");
        QTest::newRow("0") << 0;
        QTest::newRow("30") << 30;
        QTest::newRow("90") << 90;
        QTest::newRow("180") << 180;
    }
    void aTurnedPictureOfAnOldWorkbookIsNotSheared()
    {
        QFETCH(int, degrees);
        OldWindow o;
        QVERIFY(o.open(oldBookWithPicture(QByteArray(), {{0x0004, quint32(degrees) << 16}}, markedPicture())));
        QVERIFY(o.win.w.objects());
        QTRY_COMPARE(int(o.win.w.objects()->describe(0).size()), 1);
        QPointF center;
        // (a box of 100 by 50 where the cells make the frame a different shape: the frame is put in the box without a shear)
        const QImage image = drawnInBox(o.win.w, QSizeF(100, 50), &center);
        checkTurned(image, center, QSizeF(100, 50), degrees);
    }

    // The same picture in a workbook of the newer kind that writes the box the turned frame covers as the anchor and the frame itself (its size) beside it: the frame is drawn in the middle of the box
    // at its own size.
    void aTurnedPictureWhoseAnchorIsWhatItCoversIsDrawnAtTheFramesSize_data()
    {
        QTest::addColumn<int>("degrees");
        QTest::newRow("30") << 30;
        QTest::newRow("90") << 90;
        QTest::newRow("180") << 180;
    }
    void aTurnedPictureWhoseAnchorIsWhatItCoversIsDrawnAtTheFramesSize()
    {
        QFETCH(int, degrees);
        // saved as the newer kind by the window, then its drawing is rewritten the way some programs write a turned picture
        OldWindow o;
        QVERIFY(o.open(oldBookWithPicture(QByteArray(), {{0x0004, quint32(degrees) << 16}}, markedPicture())));
        o.answer = o.folder.dir.filePath(QStringLiteral("turned.xlsx"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        QVERIFY(o.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        QFile file(o.answer);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(file.readAll(), parts));
        file.close();
        QString drawing = QString::fromUtf8(parts.value(QStringLiteral("xl/drawings/drawing1.xml")));
        QVERIFY2(drawing.contains(QStringLiteral("<xdr:twoCellAnchor")), qPrintable(drawing));
        // the frame is 120 by 60 pixels (EMU); the box it covers is what the request gives
        const double r = degrees * 3.14159265358979323846 / 180;
        const double cover = 120 * std::abs(std::cos(r)) + 60 * std::abs(std::sin(r)), coverHigh = 120 * std::abs(std::sin(r)) + 60 * std::abs(std::cos(r));
        const QRegularExpression frame(QStringLiteral("<a:ext cx=\"\\d+\" cy=\"\\d+\"/>"));
        QVERIFY2(frame.match(drawing).hasMatch(), qPrintable(drawing));
        drawing.replace(frame, QStringLiteral("<a:ext cx=\"%1\" cy=\"%2\"/>").arg(120 * 9525).arg(60 * 9525));
        parts[QStringLiteral("xl/drawings/drawing1.xml")] = drawing.toUtf8();
        jp::ZipWriter z;
        for (auto it = parts.begin(); it != parts.end(); ++it) z.add(it.key(), it.value(), true);
        OldWindow back;
        QVERIFY(back.open(z.finish(), QStringLiteral("back.xlsx")));
        QVERIFY(back.win.w.objects());
        QTRY_COMPARE(int(back.win.w.objects()->describe(0).size()), 1);
        QPointF center;
        // the box the turn covers
        const QImage image = drawnInBox(back.win.w, QSizeF(std::ceil(cover), std::ceil(coverHigh)), &center);
        checkTurned(image, center, QSizeF(120, 60), degrees);
    }

    // What the person is told says it plainly: the old format, that .xlsx is what is saved, and that the file is not changed; and it names no other program.
    void theExplanationIsInPlainWords()
    {
        const QString text = crunch::saveAsExplanation(QStringLiteral("Plan.xls"));
        QVERIFY(text.contains(QLatin1String("Plan.xls")));
        QVERIFY(text.contains(QLatin1String(".xlsx")));
        QVERIFY(text.contains(QLatin1String("not be changed")));
        QVERIFY(!text.contains(QLatin1String("macros")));
        const QString withMacros = crunch::saveAsExplanation(QStringLiteral("Plan.xls"), {QStringLiteral("macros"), QStringLiteral("charts")});
        QVERIFY2(withMacros.contains(QLatin1String("charts")) && withMacros.contains(QLatin1String("will not be in")), qPrintable(withMacros));
        // (the macros are kept, as bytes, by a copy saved as .xls or .xlsm, and the words say so and not that they are lost)
        QVERIFY2(withMacros.contains(QLatin1String("macros are kept")) && withMacros.contains(QLatin1String(".xlsm")) && !withMacros.contains(QLatin1String("macros, charts")) && !withMacros.contains(QLatin1String("as they are")), qPrintable(withMacros));
        const QString objects = crunch::notReadNotice({QStringLiteral("macros"), QStringLiteral("embedded objects")}, {}, true);
        QVERIFY2(objects.contains(QLatin1String("embedded objects")) && objects.contains(QLatin1String("A copy saved from here will not have these: embedded objects")) && !objects.contains(QLatin1String("as they are")), qPrintable(objects));
        // (a file that is not an old binary one says what it said)
        QVERIFY(crunch::notReadNotice({QStringLiteral("macros")}, {}, false).contains(QLatin1String("will not have them")));
        for (const QString &word : {QStringLiteral("Excel"), QStringLiteral("Microsoft"), QStringLiteral("Office")}) QVERIFY(!text.contains(word));  // (no other program is named)
        QVERIFY(crunch::notReadNotice({}).isEmpty());
        const QString notice = crunch::notReadNotice({QStringLiteral("charts"), QStringLiteral("comments")});
        QVERIFY(notice.contains(QLatin1String("charts, comments")));
        QVERIFY(!notice.contains(QLatin1String("Excel")));
    }

    // ---- a kept macro project of an old workbook is in the copies the window writes: Version History, the recovery copy, Email, and Pack and Go

    void anOldWorkbooksMacroProjectIsInEveryCopy()
    {
        const QByteArray old = oldBookWithKept(1);
        // what the macro-enabled kind needs: its own type, the link to the project, and a project that is a compound file
        auto holdsKind = [&](const QByteArray &zip) {
            jp::office::Package pk;
            if (!pk.read(zip)) return false;
            const auto links = pk.relationshipsOfType(pk.mainPart(), QStringLiteral("/vbaProject"));
            return jp::office::isMacroMainType(pk.contentType(pk.mainPart())) && links.size() == 1 && pk.part(links.first().target).startsWith(QByteArray("\xD0\xCF\x11\xE0", 4));
        };
        QTemporaryDir root;
        QVERIFY(root.isValid());
        jp::recovery::setRoot(root.path());
        jp::recovery::setCopySuffix(QStringLiteral(".xlsx"));
        const auto restore = qScopeGuard([] { jp::recovery::setRoot(QString()); });
        OldWindow o;
        QVERIFY(o.open(old));
        o.select(0, 0);
        o.enter(QStringLiteral("7"));
        QVERIFY(o.settle());
        // Version History
        jp::write::VersionStore store(o.path, QStringLiteral(".xlsx"));
        store.removeAll();
        QSignalSpy kept(&o.win.w, &CrunchWindow::versionKept);
        QVERIFY(o.win.w.saveVersion(QStringLiteral("v")));
        QTRY_VERIFY_WITH_TIMEOUT(kept.count() > 0, 60000);
        QVERIFY2(holdsKind(store.read(o.win.w.versions().first().file)), "version");
        // the recovery copy
        QSignalSpy written(&o.win.w, &CrunchWindow::recoveryWritten);
        o.win.w.autoRecover();
        QTRY_VERIFY_WITH_TIMEOUT(written.count() > 0, 60000);
        QFile copy(o.win.w.recoveryCopy());
        QVERIFY(copy.open(QIODevice::ReadOnly));
        QVERIFY2(holdsKind(copy.readAll()), "recovery");
        // Email: the kind that holds a project
        const QString eml = o.folder.dir.filePath(QStringLiteral("m.eml"));
        o.answer = eml;
        QVERIFY(o.win.w.exportEmail(CrunchWindow::EmailWhat::Workbook));
        QFile f(eml);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray attached = jptest::attachmentOf(f.readAll(), ".xlsm");
        QVERIFY2(!attached.isEmpty() && holdsKind(attached), "email");
        // Pack and Go
        const QString dest = o.folder.dir.filePath(QStringLiteral("dest"));
        QVERIFY(QDir().mkpath(dest));
        const jp::PackReport packed = o.win.w.packAndGoTo(dest, jp::PackMode::Folder);
        QVERIFY2(packed.ok, qPrintable(packed.error));
        QFile g(packed.path + QLatin1Char('/') + QFileInfo(o.path).completeBaseName() + QStringLiteral(".xlsm"));
        QVERIFY2(g.open(QIODevice::ReadOnly) && holdsKind(g.readAll()), "pack");
    }

    // An old workbook with no macro project is copied as it was before this change: a plain .xlsx kind in every copy, named .xlsx, with no project part.
    void anOldWorkbookWithNoProjectIsCopiedAsAPlainWorkbook()
    {
        const QByteArray old = oldBookWithKept(1, false);
        auto problem = [&](const QByteArray &zip) {
            jp::office::Package pk;
            if (!pk.read(zip)) return QStringLiteral("not a package");
            if (pk.contentType(pk.mainPart()) != QLatin1String("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml")) return QStringLiteral("main type ") + pk.contentType(pk.mainPart());
            if (!pk.relationshipsOfType(pk.mainPart(), QStringLiteral("/vbaProject")).isEmpty()) return QStringLiteral("has a project");
            return QString();
        };
        QTemporaryDir root;
        QVERIFY(root.isValid());
        jp::recovery::setRoot(root.path());
        jp::recovery::setCopySuffix(QStringLiteral(".xlsx"));
        const auto restore = qScopeGuard([] { jp::recovery::setRoot(QString()); });
        OldWindow o;
        QVERIFY(o.open(old));
        o.select(0, 0);
        o.enter(QStringLiteral("7"));
        QVERIFY(o.settle());
        jp::write::VersionStore store(o.path, QStringLiteral(".xlsx"));
        store.removeAll();
        QSignalSpy kept(&o.win.w, &CrunchWindow::versionKept);
        QVERIFY(o.win.w.saveVersion(QStringLiteral("v")));
        QTRY_VERIFY_WITH_TIMEOUT(kept.count() > 0, 60000);
        QVERIFY2(problem(store.read(o.win.w.versions().first().file)).isEmpty(), qPrintable(QStringLiteral("version: ") + problem(store.read(o.win.w.versions().first().file))));
        QSignalSpy written(&o.win.w, &CrunchWindow::recoveryWritten);
        o.win.w.autoRecover();
        QTRY_VERIFY_WITH_TIMEOUT(written.count() > 0, 60000);
        QVERIFY2(problem(readAll(o.win.w.recoveryCopy())).isEmpty(), qPrintable(QStringLiteral("recovery: ") + problem(readAll(o.win.w.recoveryCopy()))));
        const QString eml = o.folder.dir.filePath(QStringLiteral("m.eml"));
        o.answer = eml;
        QVERIFY(o.win.w.exportEmail(CrunchWindow::EmailWhat::Workbook));
        const QByteArray attached = jptest::attachmentOf(readAll(eml), ".xlsx");
        QVERIFY2(!attached.isEmpty() && problem(attached).isEmpty(), qPrintable(QStringLiteral("email: ") + problem(attached)));
        QVERIFY(o.win.w.emailMacrosNote().isEmpty());
        const QString dest = o.folder.dir.filePath(QStringLiteral("dest"));
        QVERIFY(QDir().mkpath(dest));
        const jp::PackReport packed = o.win.w.packAndGoTo(dest, jp::PackMode::Folder);
        QVERIFY2(packed.ok, qPrintable(packed.error));
        const QByteArray packedBytes = readAll(packed.path + QLatin1Char('/') + QFileInfo(o.path).completeBaseName() + QStringLiteral(".xlsx"));
        QVERIFY2(!packedBytes.isEmpty() && problem(packedBytes).isEmpty(), qPrintable(QStringLiteral("pack: ") + problem(packedBytes)));
    }

    // Work recovered from a copy of an old workbook with macros opens as a workbook with macros, and the person is told so once, with the old file untouched.
    void aRecoveredOldWorkbookWithMacrosSaysWhatItBecame()
    {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        jp::recovery::setRoot(root.path());
        jp::recovery::setCopySuffix(QStringLiteral(".xlsx"));
        const auto restore = qScopeGuard([] { jp::recovery::setRoot(QString()); });
        OldWindow o;
        QVERIFY(o.open(oldBookWithKept(1)));
        o.select(0, 0);
        o.enter(QStringLiteral("7"));
        QVERIFY(o.settle());
        const qsizetype toldBefore = o.told.size();   // (what opening the old workbook said)
        QSignalSpy written(&o.win.w, &CrunchWindow::recoveryWritten);
        o.win.w.autoRecover();
        QTRY_VERIFY_WITH_TIMEOUT(written.count() > 0, 60000);
        QCOMPARE(o.told.size(), toldBefore);   // (the recovery timer says nothing)
        jp::recovery::Recovered found;
        found.file = o.win.w.recoveryCopy();
        found.source = o.path;
        found.title = QStringLiteral("old");
        found.saved = QDateTime::currentDateTime();
        Window host;
        QVERIFY(host.w.newBlank());
        QSignalSpy loaded(&host.w, &CrunchWindow::loadFinished);
        QString err;
        QVERIFY2(host.w.openRecovered(found, &err), qPrintable(err));
        QTRY_VERIFY_WITH_TIMEOUT(loaded.count() > 0, 60000);
        QCOMPARE(host.told.size(), 1);
        QVERIFY2(host.told.first().contains(QLatin1String(".xls")) && host.told.first().contains(QLatin1String(".xlsm")) && host.told.first().contains(QLatin1String("hasn't been changed")), qPrintable(host.told.first()));
        QVERIFY(o.originalIsUntouched());
        host.w.setAsker([](const QString &, const QString &) { return CrunchWindow::Answer::Discard; });
        o.win.w.setAsker([](const QString &, const QString &) { return CrunchWindow::Answer::Discard; });
    }

    // ---- the macro project of an old workbook is kept, and what is not kept is told (v1 round 1)

    // Saved as an .xls copy through the window, every stream of the project's storage comes back as it was, the project is declared (ObProj) and the workbook and its sheet have their names in it; the
    // storages of the embedded objects are not kept, and the copy's loss question names them.
    void anXlsCopyKeepsTheMacroProjectByteForByteAndItsCodeNames()
    {
        const QByteArray old = oldBookWithKept(3);
        const QMap<QString, QByteArray> before = keptStreamsOf(old);
        QCOMPARE(before.size(), 5);   // (only the project's storage is kept)
        OldWindow o;
        QVERIFY(o.open(old));
        const QString copy = o.folder.dir.filePath(QStringLiteral("copy.xls"));
        QVERIFY(o.win.w.saveAs(copy, true));
        QTRY_VERIFY_WITH_TIMEOUT(!o.win.w.isSaving(), 60000);
        const QMap<QString, QByteArray> after = keptStreamsOf(readAll(copy));
        QCOMPARE(after.keys(), before.keys());
        for (auto it = before.begin(); it != before.end(); ++it) QVERIFY2(after.value(it.key()) == it.value(), qPrintable(it.key()));
        jp::cfb::File written;
        QVERIFY(jp::cfb::read(readAll(copy), &written));
        QVERIFY(written.find(QStringLiteral("Other")) < 0);
        QVERIFY(written.find(QStringLiteral("Workbook")) > 0);
        for (int c : written.entries[0].children) QVERIFY2(!jp::office::sheet::isObjectStorageName(written.entries[c].name), qPrintable(written.entries[c].name));
        // (the project is declared once, and the names are the workbook's and the sheet's: the one record of the workbook, before the first sheet, and the one of the sheet)
        const QList<QPair<quint16, QByteArray>> records = recordsOf(written.stream(QStringLiteral("Workbook")));
        int projects = 0;
        QStringList names;
        for (const auto &r : records) {
            if (r.first == 0x00D3) ++projects;
            if (r.first == 0x01BA) names << QString::fromLatin1(r.second.mid(3));
        }
        QCOMPARE(projects, 1);
        QCOMPARE(names, (QStringList{QStringLiteral("ThisWorkbook"), QStringLiteral("Sheet1")}));
        // (the copy is a workbook as before: it opens, keeps the project and the names, and keeps them again when it is saved on)
        jp::office::sheet::Workbook again;
        QString why;
        QVERIFY2(again.openFile(copy, &why), qPrintable(why));
        QVERIFY(again.oldKept() && again.oldKept()->hasProject());
        QCOMPARE(again.info().codeName, QStringLiteral("ThisWorkbook"));
        jp::office::sheet::Sheet sheet;
        QVERIFY(again.readSheet(0, &sheet));
        QCOMPARE(sheet.codeName, QStringLiteral("Sheet1"));
        QVERIFY2(o.lossQuestions.join(QLatin1Char('\n')).contains(QLatin1String("embedded objects")), qPrintable(o.lossQuestions.join(QLatin1Char('\n'))));
        QVERIFY(o.originalIsUntouched());
    }

    // The same names, in a copy of a workbook that has no project, are not written: a copy of an ordinary old workbook is as it was.
    void aWorkbookWithoutAProjectHasNoCodeNamesAndNoProjectRecord()
    {
        OldWindow o;
        QVERIFY(o.open(oldBook(true)));
        const QString copy = o.folder.dir.filePath(QStringLiteral("copy.xls"));
        QVERIFY(o.win.w.saveAs(copy, true));
        QTRY_VERIFY_WITH_TIMEOUT(!o.win.w.isSaving(), 60000);
        jp::cfb::File written;
        QVERIFY(jp::cfb::read(readAll(copy), &written));
        for (const auto &r : recordsOf(written.stream(QStringLiteral("Workbook")))) QVERIFY2(r.first != 0x00D3 && r.first != 0x01BA, "a record of a macro project");
    }

    // Saved as .xlsx, nothing of the project is in the file, and neither are the names or an empty defined name; the cell that calls a function of the project keeps its formula.
    void anXlsxSaveDropsTheMacrosAndSaysSoAndWritesNoEmptyName()
    {
        OldWindow o;
        QVERIFY(o.open(oldBookWithKept(2, true, true)));
        o.answer = o.folder.dir.filePath(QStringLiteral("copy.xlsx"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        pressStandard(&o.win.w, QKeySequence::Save);
        QVERIFY2(savedOk(saved), "the save failed");
        const QString said = o.told.join(QLatin1Char('\n'));
        QVERIFY2(said.contains(QLatin1String("macros")) && said.contains(QLatin1String("embedded objects")) && said.contains(QLatin1String("A copy saved as .xlsx or .ods will not have them")), qPrintable(said));
        QVERIFY2(!said.contains(QLatin1String("kept as they are")), qPrintable(said));
        jp::office::Package package;
        QString why;
        QVERIFY2(package.readLazy(readAll(o.answer), &why), qPrintable(why));
        QVERIFY(package.relationshipsOfType(package.mainPart(), QStringLiteral("/vbaProject")).isEmpty());
        QVERIFY(package.relationshipsOfType(package.mainPart(), QStringLiteral("/oldStorages")).isEmpty());
        for (const QString &part : package.partNames()) QVERIFY2(!part.toLower().contains(QLatin1String("vba")) && !part.toLower().contains(QLatin1String("oldstorages")), qPrintable(part));
        QVERIFY(!jp::office::isMacroMainType(package.contentType(package.mainPart())));
        const QByteArray workbook = package.part(package.mainPart());
        QVERIFY2(!workbook.contains("codeName") && !workbook.contains("DoubleIt") && !workbook.contains("<definedNames"), workbook.constData());
        QVERIFY(package.part(QStringLiteral("/xl/worksheets/sheet1.xml")).contains("DoubleIt(A3)"));
        QVERIFY(!package.part(QStringLiteral("/xl/worksheets/sheet1.xml")).contains("codeName"));
    }

    // Saved as .xlsm through the window's own Save: the project is the project part of a macro-enabled workbook, the kind is the macro-enabled one, the workbook and the sheet have their names in
    // the project, and no name is written with no formula (the file is one a program that refuses such a name opens with no repair); the formula that calls the function is as it was.
    void anXlsmSaveKeepsTheMacroProjectAndAttachesItsCode()
    {
        const QByteArray old = oldBookWithKept(2, true, true);
        const QMap<QString, QByteArray> project = projectStreamsOf(keptStreamsOf(old));
        QCOMPARE(project.size(), 5);
        OldWindow o;
        QVERIFY(o.open(old));
        o.answer = o.folder.dir.filePath(QStringLiteral("copy.xlsm"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        pressStandard(&o.win.w, QKeySequence::Save);
        QVERIFY2(savedOk(saved), "the save failed");
        QVERIFY2(o.filters.first().contains(QLatin1String("*.xlsm")), qPrintable(o.filters.first()));
        QCOMPARE(saved.first().at(0).toString(), o.answer);
        jp::office::Package package;
        QString why;
        QVERIFY2(package.readLazy(readAll(o.answer), &why), qPrintable(why));
        QVERIFY(jp::office::isMacroMainType(package.contentType(package.mainPart())));
        const QVector<jp::office::Relationship> projects = package.relationshipsOfType(package.mainPart(), QStringLiteral("/vbaProject"));
        QCOMPARE(projects.size(), 1);
        QCOMPARE(package.contentType(projects.first().target), QStringLiteral("application/vnd.ms-office.vbaProject"));
        jp::cfb::File inside;
        QVERIFY(jp::cfb::read(package.part(projects.first().target), &inside));
        QMap<QString, QByteArray> held;
        for (const QString &path : inside.streamPaths()) held.insert(path, inside.stream(path));
        QCOMPARE(held.keys(), project.keys());
        for (auto it = project.begin(); it != project.end(); ++it) QVERIFY2(held.value(it.key()) == it.value(), qPrintable(it.key()));
        // (and no part of ours is in a file other programs read)
        QVERIFY(package.relationshipsOfType(package.mainPart(), QStringLiteral("/oldStorages")).isEmpty());
        const QByteArray workbook = package.part(package.mainPart());
        QVERIFY2(workbook.contains("<workbookPr codeName=\"ThisWorkbook\"/>"), workbook.constData());
        QVERIFY2(package.part(QStringLiteral("/xl/worksheets/sheet1.xml")).contains("<sheetPr codeName=\"Sheet1\">"), package.part(QStringLiteral("/xl/worksheets/sheet1.xml")).constData());
        QVERIFY2(!workbook.contains("DoubleIt") && !workbook.contains("<definedNames"), workbook.constData());   // (never a name with no formula)
        QVERIFY(package.part(QStringLiteral("/xl/worksheets/sheet1.xml")).contains("DoubleIt(A3)"));
        // (the workbook is the same one: its cells)
        QCOMPARE(valueOf(o.answer, QString()), QStringLiteral("n:2"));
        QVERIFY(o.originalIsUntouched());
    }

    // A sheet a person edited before the save keeps its name in the project; a sheet added has none, and no two sheets have the same.
    void aSheetEditedBeforeTheSaveKeepsItsCodeName()
    {
        OldWindow o;
        QVERIFY(o.open(oldBookWithKept(0)));
        o.select(5, 3);
        o.enter(QStringLiteral("42"));
        QVERIFY(o.settle());
        o.answer = o.folder.dir.filePath(QStringLiteral("edited.xlsm"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        pressStandard(&o.win.w, QKeySequence::Save);
        QVERIFY2(savedOk(saved), "the save failed");
        jp::office::Package package;
        QString why;
        QVERIFY2(package.readLazy(readAll(o.answer), &why), qPrintable(why));
        const QByteArray sheet = package.part(QStringLiteral("/xl/worksheets/sheet1.xml"));
        QVERIFY2(sheet.contains("codeName=\"Sheet1\"") && sheet.contains("42"), sheet.constData());
    }

    // The names of the sheets are the sheets' alone: one that is not a name, or that two have, is left out of the second.
    void codeNamesAreNamesAndAreEachOnesAlone()
    {
        QVERIFY(jp::office::sheet::isCodeName(QStringLiteral("Sheet1")));
        QVERIFY(jp::office::sheet::isCodeName(QStringLiteral("a_b9")));
        QVERIFY(!jp::office::sheet::isCodeName(QString()));
        QVERIFY(!jp::office::sheet::isCodeName(QStringLiteral("1Sheet")));
        QVERIFY(!jp::office::sheet::isCodeName(QStringLiteral("My Sheet")));
        QVERIFY(!jp::office::sheet::isCodeName(QStringLiteral("a\"b")));
        QVERIFY(!jp::office::sheet::isCodeName(QString(32, QLatin1Char('a'))));
        QVERIFY(jp::office::sheet::isCodeName(QString(31, QLatin1Char('a'))));
        QCOMPARE(jp::office::sheet::uniqueCodeNames({QStringLiteral("ThisWorkbook"), QStringLiteral("Sheet1"), QStringLiteral("SHEET1"), QStringLiteral("bad name"), QStringLiteral("thisworkbook"), QStringLiteral("Sheet2")}),
                 (QStringList{QStringLiteral("ThisWorkbook"), QStringLiteral("Sheet1"), QString(), QString(), QString(), QStringLiteral("Sheet2")}));
    }

    // A workbook with no macro project is not offered .xlsm, and a name with that ending is refused with the words every other workbook gets.
    void aWorkbookWithoutAProjectIsNotOfferedXlsm()
    {
        OldWindow o;
        QVERIFY(o.open(oldBookWithKept(1, false)));
        o.answer = o.folder.dir.filePath(QStringLiteral("copy.xlsm"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        pressStandard(&o.win.w, QKeySequence::Save);
        QVERIFY2(savedOk(saved), "the save failed");
        QVERIFY2(!o.filters.first().section(QLatin1String(";;"), 0, 1).contains(QLatin1String("*.xlsm")), qPrintable(o.filters.first()));
        QCOMPARE(saved.first().at(0).toString(), o.folder.dir.filePath(QStringLiteral("copy.xlsx")));
        jp::office::Package package;
        QString why;
        QVERIFY2(package.readLazy(readAll(o.folder.dir.filePath(QStringLiteral("copy.xlsx"))), &why), qPrintable(why));
        QVERIFY(package.relationshipsOfType(package.mainPart(), QStringLiteral("/vbaProject")).isEmpty());
    }

    // An .ods copy has no place for the project or the objects, and the copy's own list of what it left out names them (the list is waited for, not read once).
    void anOdsCopyNamesTheMacrosAndObjectsItLeavesOut()
    {
        OldWindow o;
        QVERIFY(o.open(oldBookWithKept(1)));
        o.told.clear();   // (what the open said of them is not what the copy says)
        o.lossQuestions.clear();
        QVERIFY(o.win.w.saveAs(o.folder.dir.filePath(QStringLiteral("copy.ods")), true));
        QTRY_VERIFY_WITH_TIMEOUT(!o.win.w.isSaving(), 60000);
        QTRY_VERIFY_WITH_TIMEOUT((o.told.join(QLatin1Char('\n')) + o.lossQuestions.join(QLatin1Char('\n'))).contains(QLatin1String("embedded objects")), 20000);
        const QString all = o.told.join(QLatin1Char('\n')) + o.lossQuestions.join(QLatin1Char('\n'));
        QVERIFY2(all.contains(QLatin1String("macros")), qPrintable(all));
    }

    // The embedded objects are not kept in any copy: the open names them, the .xls copy has none of their storages and names them in what it left out, and the .xlsx save says so before it asks for a name.
    void embeddedObjectsAreToldAsNotKeptInEveryCopy()
    {
        OldWindow o;
        QVERIFY(o.open(oldBookWithKept(2, false)));
        const QString opened = o.told.join(QLatin1Char('\n'));
        QVERIFY2(opened.contains(QLatin1String("embedded objects")) && !opened.contains(QLatin1String("kept as they are")) && !opened.contains(QLatin1String("macros")), qPrintable(opened));
        QVERIFY2(opened.contains(QLatin1String("a copy saved from here will not have them")), qPrintable(opened));
        const QString copy = o.folder.dir.filePath(QStringLiteral("copy.xls"));
        QVERIFY(o.win.w.saveAs(copy, true));
        QTRY_VERIFY_WITH_TIMEOUT(!o.win.w.isSaving(), 60000);
        jp::cfb::File written;
        QVERIFY(jp::cfb::read(readAll(copy), &written));
        for (int c : written.entries[0].children) QVERIFY2(!jp::office::sheet::isObjectStorageName(written.entries[c].name), qPrintable(written.entries[c].name));
        QVERIFY2(o.lossQuestions.join(QLatin1Char('\n')).contains(QLatin1String("embedded objects")), qPrintable(o.lossQuestions.join(QLatin1Char('\n'))));
        o.told.clear();
        o.answer = o.folder.dir.filePath(QStringLiteral("copy.xlsx"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        pressStandard(&o.win.w, QKeySequence::Save);
        QVERIFY2(savedOk(saved), "the save failed");
        const QString said = o.told.join(QLatin1Char('\n'));
        QVERIFY2(said.contains(QLatin1String("These parts of the file will not be in the copy")) && said.contains(QLatin1String("embedded objects")), qPrintable(said));
    }

    // A workbook that arrives with a pivot table, opened and saved as .xls or .xlsx: the open says the table is not read, the question before each save names it, the cells it showed are kept as values,
    // and the file written holds no part of a table (no view record without its cache, no cache with no view). (#385)
    void aPivotTableOfAnOldWorkbookIsToldBeforeEachSaveAndLeavesNoHalf()
    {
        OldWindow o;
        QVERIFY(o.open(oldBookWithPivot()));
        QVERIFY2(o.told.join(QLatin1Char('\n')).contains(QLatin1String("pivot tables")), qPrintable(o.told.join(QLatin1Char('\n'))));
        const auto shown = [](CrunchWindow &w) {
            QStringList out;
            for (quint32 r = 2; r <= 4; ++r)
                for (quint32 c = 0; c < 2; ++c) {
                    w.view()->selectCell(r, c);
                    out << w.view()->activeCellText();
                }
            return out;
        };
        const QStringList cells{QStringLiteral("Region"), QStringLiteral("Total"), QStringLiteral("North"), QStringLiteral("5"), QStringLiteral("South"), QStringLiteral("7")};
        QCOMPARE(shown(o.win.w), cells);
        // (the question is asked while the copy does not exist yet)
        const QString xlsCopy = o.folder.dir.filePath(QStringLiteral("copy.xls"));
        bool beforeWrite = false;
        o.win.w.setLossAsker([&](const QString &, const QString &text) {
            o.lossQuestions << text;
            beforeWrite = !QFileInfo::exists(xlsCopy);
            return CrunchWindow::LossAnswer::Continue;
        });
        QVERIFY(o.win.w.saveAs(xlsCopy, true));
        QTRY_VERIFY_WITH_TIMEOUT(!o.win.w.isSaving(), 60000);
        QVERIFY2(o.lossQuestions.join(QLatin1Char('\n')).contains(QLatin1String("pivot tables")), qPrintable(o.lossQuestions.join(QLatin1Char('\n'))));
        QVERIFY(beforeWrite);
        QVERIFY2(pivotLeftoversOf(readAll(xlsCopy)).isEmpty(), qPrintable(pivotLeftoversOf(readAll(xlsCopy)).join(QLatin1Char('\n'))));
        {
            Window second;
            QVERIFY(second.open(o.copyOfSaved(QStringLiteral("copy.xls"), QStringLiteral("again.xls"))));
            QCOMPARE(shown(second.w), cells);
            QVERIFY2(second.told.isEmpty(), qPrintable(second.told.join(QLatin1Char('\n'))));
        }
        // the .xlsx save: said before it asks for a name, and no part of a table is written
        QVERIFY(o.activate());
        o.told.clear();
        o.answer = o.folder.dir.filePath(QStringLiteral("copy.xlsx"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        pressStandard(&o.win.w, QKeySequence::Save);
        QVERIFY2(savedOk(saved), "the save failed");
        const QString said = o.told.join(QLatin1Char('\n'));
        QVERIFY2(said.contains(QLatin1String("These parts of the file will not be in the copy")) && said.contains(QLatin1String("pivot tables")), qPrintable(said));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(readAll(o.folder.dir.filePath(QStringLiteral("copy.xlsx"))), parts));
        for (auto it = parts.begin(); it != parts.end(); ++it) QVERIFY2(!it.key().toLower().contains(QLatin1String("pivot")), qPrintable(it.key()));
        QVERIFY(!parts.value(QStringLiteral("xl/workbook.xml")).contains("pivotCache"));
        QVERIFY(!parts.value(QStringLiteral("[Content_Types].xml")).contains("pivot"));
        {
            Window third;
            QVERIFY(third.open(o.copyOfSaved(QStringLiteral("copy.xlsx"), QStringLiteral("again.xlsx"))));
            QCOMPARE(shown(third.w), cells);
            QVERIFY2(third.told.isEmpty(), qPrintable(third.told.join(QLatin1Char('\n'))));
        }
    }

    // A view record on a sheet with no cache stream in the file is still told as a pivot table (the open and the question), and nothing of it is written.
    void aPivotViewWithNoCacheIsTold()
    {
        OldWindow o;
        QVERIFY(o.open(oldBookWithPivot(false)));
        QVERIFY2(o.told.join(QLatin1Char('\n')).contains(QLatin1String("pivot tables")), qPrintable(o.told.join(QLatin1Char('\n'))));
        const QString copy = o.folder.dir.filePath(QStringLiteral("copy.xls"));
        QVERIFY(o.win.w.saveAs(copy, true));
        QTRY_VERIFY_WITH_TIMEOUT(!o.win.w.isSaving(), 60000);
        QVERIFY2(o.lossQuestions.join(QLatin1Char('\n')).contains(QLatin1String("pivot tables")), qPrintable(o.lossQuestions.join(QLatin1Char('\n'))));
        QVERIFY2(pivotLeftoversOf(readAll(copy)).isEmpty(), qPrintable(pivotLeftoversOf(readAll(copy)).join(QLatin1Char('\n'))));
    }

    // A chart sheet of an old workbook is a tab with its own name: shown, and kept in the .xlsx copy and in the .xls copy (a sheet of that name; the .xls copy has no chart, and the notes say so).
    // GUARD: behavior that already worked (the names were kept before); the test of the chart sheet in the copies the window saves is the one that breaks with the code off.
    void aChartSheetOfAnOldWorkbookKeepsItsTabInEveryCopy()
    {
        const auto tabs = [](Window &w) {
            QStringList out;
            for (int i = 0; i < w.w.sheetTabs()->count(); ++i) out << w.w.sheetTabs()->tabData(i).toString();
            return out;
        };
        const QString name = QStringLiteral("Sales chart");
        OldWindow o;
        QVERIFY(o.open(oldBookWithChart(0x1017, false, name)));
        QCOMPARE(tabs(o.win), QStringList({QStringLiteral("Data"), name}));
        // the .xls copy: a record for each sheet, the second of the kind that is a chart
        const QString xlsCopy = o.folder.dir.filePath(QStringLiteral("copy.xls"));
        QVERIFY(o.win.w.saveAs(xlsCopy, true));
        QTRY_VERIFY_WITH_TIMEOUT(!o.win.w.isSaving(), 60000);
        jp::cfb::File written;
        QVERIFY(jp::cfb::read(readAll(xlsCopy), &written));
        QStringList names;
        for (const auto &r : recordsOf(written.stream(QStringLiteral("Workbook"))))
            if (r.first == 0x0085) {
                const int count = quint8(r.second[6]);
                names << (quint8(r.second[7]) & 1 ? QString::fromUtf16(reinterpret_cast<const char16_t *>(r.second.constData() + 8), count) : QString::fromLatin1(r.second.constData() + 8, count));
            }
        QCOMPARE(names, QStringList({QStringLiteral("Data"), name}));
        const QString asked = o.lossQuestions.join(QLatin1Char('\n'));
        QVERIFY2(asked.contains(QLatin1String("charts")), qPrintable(asked));
        {
            Window second;
            QVERIFY(second.open(o.copyOfSaved(QStringLiteral("copy.xls"), QStringLiteral("again.xls"))));
            QCOMPARE(tabs(second), QStringList({QStringLiteral("Data"), name}));
        }
        // the .xlsx copy
        QVERIFY(o.activate());   // (the window that read the copy closed, and no window is the active one)
        o.answer = o.folder.dir.filePath(QStringLiteral("copy.xlsx"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        pressStandard(&o.win.w, QKeySequence::Save);
        QVERIFY2(savedOk(saved), "the save failed");
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(readAll(o.folder.dir.filePath(QStringLiteral("copy.xlsx"))), parts));
        const QByteArray workbook = parts.value(QStringLiteral("xl/workbook.xml"));
        QVERIFY2(workbook.contains("<sheet name=\"Data\"") && workbook.contains("<sheet name=\"Sales chart\""), workbook.constData());
        {
            Window third;
            QVERIFY(third.open(o.copyOfSaved(QStringLiteral("copy.xlsx"), QStringLiteral("again.xlsx"))));
            QCOMPARE(tabs(third), QStringList({QStringLiteral("Data"), name}));
        }
    }

    // A chart sheet of an old workbook stays a chart sheet in the copies saved through the window: the .xlsx copy has it as a sheet of its own kind (with its chart), and so has the .xls copy (the tab, with its
    // name); the reopened copy has the kind too.
    void aChartSheetOfAnOldWorkbookIsAChartSheetInTheCopiesTheWindowSaves()
    {
        const QString name = QStringLiteral("Sales chart");
        const auto kindsOf = [](const Window &w) {
            QStringList out;
            const auto *book = static_cast<const jp::office::sheet::Workbook *>(w.w.liveBookForTest());
            for (const int place : book->info().order) out << QString::number(int(book->info().sheets[place].kind));
            return out;
        };
        const QStringList chartKinds = {QString::number(int(jp::office::sheet::SheetKind::Worksheet)), QString::number(int(jp::office::sheet::SheetKind::Chartsheet))};
        OldWindow o;
        QVERIFY(o.open(oldBookWithChart(0x1017, false, name)));
        QCOMPARE(kindsOf(o.win), chartKinds);
        // the .xlsx copy
        o.answer = o.folder.dir.filePath(QStringLiteral("copy.xlsx"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        pressStandard(&o.win.w, QKeySequence::Save);
        QVERIFY2(savedOk(saved), "the save failed");
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(readAll(o.folder.dir.filePath(QStringLiteral("copy.xlsx"))), parts));
        QStringList chartSheetParts, chartParts;
        for (auto it = parts.cbegin(); it != parts.cend(); ++it) {
            if (it.key().startsWith(QLatin1String("xl/chartsheets/")) && it.key().endsWith(QLatin1String(".xml")) && !it.key().contains(QLatin1String("_rels"))) chartSheetParts << it.key();
            if (it.key().startsWith(QLatin1String("xl/charts/chart"))) chartParts << it.key();
        }
        QCOMPARE(chartSheetParts.size(), 1);
        QVERIFY(!chartParts.isEmpty());
        QVERIFY2(parts.value(QStringLiteral("xl/_rels/workbook.xml.rels")).contains("/chartsheet\""), parts.value(QStringLiteral("xl/_rels/workbook.xml.rels")).constData());
        QVERIFY(parts.value(QStringLiteral("[Content_Types].xml")).contains("spreadsheetml.chartsheet+xml"));
        {
            Window second;
            QVERIFY(second.open(o.copyOfSaved(QStringLiteral("copy.xlsx"), QStringLiteral("again.xlsx"))));
            QCOMPARE(kindsOf(second), chartKinds);
        }
        // the .xls copy: the sheet record of the second sheet is the kind that is a chart
        QVERIFY(o.activate());
        const QString xlsCopy = o.folder.dir.filePath(QStringLiteral("copy.xls"));
        QVERIFY(o.win.w.saveAs(xlsCopy, true));
        QTRY_VERIFY_WITH_TIMEOUT(!o.win.w.isSaving(), 60000);
        jp::cfb::File written;
        QVERIFY(jp::cfb::read(readAll(xlsCopy), &written));
        QList<int> types;
        for (const auto &r : recordsOf(written.stream(QStringLiteral("Workbook"))))
            if (r.first == 0x0085) types << quint8(r.second[5]);
        QCOMPARE(types, QList<int>({0, 2}));
        {
            Window third;
            QVERIFY(third.open(o.copyOfSaved(QStringLiteral("copy.xls"), QStringLiteral("again.xls"))));
            QCOMPARE(kindsOf(third), chartKinds);
            // (the copy's chart sheet holds a chart with no series: the reopened copy names "charts" among the parts it does not show, which is true of it)
            QVERIFY2(third.told.join(QLatin1Char('\n')).contains(QLatin1String("doesn't read yet: charts. They are not shown")), qPrintable(third.told.join(QLatin1Char('\n'))));
        }
    }

    // A chart sheet of an .xlsx opened in the window (the file is the one the window wrote above, so the chart sheet is the file's own kind, not one read from an .xls) is a chart sheet in the .xls copy: the
    // question before the copy says so with the sentence for chart sheets that are kept, and the copy's sheet record is the chart kind.
    void anXlsxChartSheetIsAChartSheetInTheXlsCopyAndTheQuestionSaysSo()
    {
        const QString name = QStringLiteral("Sales chart");
        QByteArray xlsx;
        {
            OldWindow first;
            QVERIFY(first.open(oldBookWithChart(0x1017, false, name)));
            first.answer = first.folder.dir.filePath(QStringLiteral("made.xlsx"));
            QSignalSpy saved(&first.win.w, &CrunchWindow::saved);
            pressStandard(&first.win.w, QKeySequence::Save);
            QVERIFY2(savedOk(saved), "the save failed");
            xlsx = readAll(first.folder.dir.filePath(QStringLiteral("made.xlsx")));
        }
        OldWindow o;
        QVERIFY(o.open(xlsx, QStringLiteral("book.xlsx")));
        const auto *book = static_cast<const jp::office::sheet::Workbook *>(o.win.w.liveBookForTest());
        QCOMPARE(int(book->info().sheets[book->info().order.last()].kind), int(jp::office::sheet::SheetKind::Chartsheet));
        const QString copy = o.folder.dir.filePath(QStringLiteral("copy.xls"));
        QVERIFY(o.win.w.saveAs(copy, true));
        QTRY_VERIFY_WITH_TIMEOUT(!o.win.w.isSaving(), 60000);
        const QString asked = o.lossQuestions.join(QLatin1Char('\n'));
        QVERIFY2(asked.contains(QLatin1String("each chart sheet is kept as a tab with its name, but with no chart on it")), qPrintable(asked));
        jp::cfb::File written;
        QVERIFY(jp::cfb::read(readAll(copy), &written));
        QList<int> types;
        for (const auto &r : recordsOf(written.stream(QStringLiteral("Workbook"))))
            if (r.first == 0x0085) types << quint8(r.second[5]);
        QCOMPARE(types, QList<int>({0, 2}));
    }

    // ---- the embedded objects of an old workbook

    // The streams under a storage of a compound file, by path (the bytes of an object, compared as they are).
    static QMap<QString, QByteArray> streamsOfObject(const QByteArray &file)
    {
        QMap<QString, QByteArray> out;
        jp::cfb::File f;
        if (!jp::cfb::read(file, &f)) return out;
        for (const QString &path : f.streamPaths()) out.insert(path, f.stream(path));
        return out;
    }

    // The storage the fixture gives an object of number `key`, as the streams it holds.
    static QMap<QString, QByteArray> streamsOfFixtureObject(quint32 key)
    {
        return {{QStringLiteral("\x01Ole10Native"), bytesOf(int(key) + 5, kOleDataBytes)}, {QStringLiteral("\x01" "CompObj"), compObjOf(QStringLiteral("Package"))}, {QStringLiteral("Inner/Data"), bytesOf(int(key) + 6, 64)}};
    }

    // The picture of an object as the sheet draws it, `size` pixels (the picture's own size, so that it is drawn as it is).
    static QImage objectDrawn(CrunchWindow &w, const QSize &size)
    {
        crunch::SheetEmbeds *embeds = w.objects() ? w.objects()->embeds() : nullptr;
        if (!embeds || embeds->countOf(0) != 1) return QImage();
        const auto lo = embeds->layerObjectOf(0, embeds->idsOf(0).front());
        if (!lo || !lo->prepare) return QImage();
        jp::grid::RenderRequest q;
        q.pixels = size;
        q.units = QSizeF(size);
        q.inner = QRectF(QPointF(0, 0), QSizeF(size));
        const std::function<QImage()> job = lo->prepare(q);
        return job ? job() : QImage();
    }

    static bool hasQuarters(const QImage &image)
    {
        if (image.isNull()) return false;
        const QImage want = quartersOf(image.width(), image.height());
        for (const QPoint &at : {QPoint(image.width() / 4, image.height() / 4), QPoint(3 * image.width() / 4, image.height() / 4), QPoint(image.width() / 4, 3 * image.height() / 4), QPoint(3 * image.width() / 4, 3 * image.height() / 4)}) {
            const QColor a = image.pixelColor(at), b = want.pixelColor(at);
            if (a.alpha() != 255 || std::abs(a.red() - b.red()) > 2 || std::abs(a.green() - b.green()) > 2 || std::abs(a.blue() - b.blue()) > 2) return false;
        }
        return true;
    }

    // An embedded object of an old workbook is an object of the sheet: its bytes, its program ID, and its picture (drawn in the sheet) come through the open, a save as .xlsx, and a reopen; the open does not
    // say it is left out, and the picture is not drawn a second time as a picture.
    void anEmbeddedObjectOfAnOldWorkbookIsKeptThroughASaveAsXlsx()
    {
        const QImage image = quartersOf();
        OldWindow o;
        // (the class the record has is the kind's short name; the program ID is the one the object's own stream gives)
        QVERIFY(o.open(oldBookWithOle(image, 0xA1, QStringLiteral("Item"), 1, QByteArray(), true, QStringLiteral("Package"))));
        crunch::SheetEmbeds *embeds = o.win.w.objects()->embeds();
        QTRY_COMPARE(embeds->countOf(0), 1);
        QCOMPARE(int(o.win.w.objects()->describe(0).size()), 0);   // (the object is the sheet's embedded object, and no picture is left beside it)
        const auto object = embeds->objectOf(0, embeds->idsOf(0).front());
        QVERIFY(object);
        QCOMPARE(object->progId, QStringLiteral("Package"));
        QVERIFY(!object->isOurs);
        QCOMPARE(streamsOfObject(object->partBytes), streamsOfFixtureObject(0xA1));
        QCOMPARE(object->previewPng, pngOf(image));
        QVERIFY2(!o.told.join(QLatin1Char('\n')).contains(QLatin1String("embedded objects")), qPrintable(o.told.join(QLatin1Char('\n'))));
        QVERIFY2(hasQuarters(objectDrawn(o.win.w, image.size())), "the picture of the object is not drawn in the sheet");
        // the save
        o.answer = o.folder.dir.filePath(QStringLiteral("copy.xlsx"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        pressStandard(&o.win.w, QKeySequence::Save);
        QVERIFY2(savedOk(saved), "the save failed");
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(readAll(o.folder.dir.filePath(QStringLiteral("copy.xlsx"))), parts));
        QStringList objectParts;
        for (auto it = parts.cbegin(); it != parts.cend(); ++it)
            if (it.key().startsWith(QLatin1String("xl/embeddings/"))) objectParts << it.key();
        QCOMPARE(objectParts.size(), 1);
        QCOMPARE(streamsOfObject(parts.value(objectParts.first())), streamsOfFixtureObject(0xA1));
        const QByteArray sheetXml = parts.value(QStringLiteral("xl/worksheets/sheet1.xml"));
        QVERIFY2(sheetXml.contains("<oleObject progId=\"Package\"") || sheetXml.contains("oleObject progId=\"Package\""), sheetXml.right(900).constData());
        // reopened
        {
            Window second;
            QVERIFY(second.open(o.copyOfSaved(QStringLiteral("copy.xlsx"), QStringLiteral("again.xlsx"))));
            crunch::SheetEmbeds *again = second.w.objects()->embeds();
            QTRY_COMPARE(again->countOf(0), 1);
            const auto back = again->objectOf(0, again->idsOf(0).front());
            QVERIFY(back);
            QCOMPARE(back->progId, QStringLiteral("Package"));
            QCOMPARE(streamsOfObject(back->partBytes), streamsOfFixtureObject(0xA1));
            QCOMPARE(back->previewPng, pngOf(image));
            QVERIFY2(hasQuarters(objectDrawn(second.w, image.size())), "the picture of the object is not drawn after the reopen");
        }
    }

    // What cannot be carried is told, never dropped in silence: a link, a control, data in the controls stream, an object with no class, a storage past the object core's bound, and a storage no picture names.
    // GUARD: behavior that already worked (nothing is carried in these cases, so the old code told them all); the tests of the review round are the ones that break with the code off.
    void anEmbeddedObjectThatCannotBeCarriedIsToldAndItsPictureStays_data()
    {
        QTest::addColumn<int>("flags");
        QTest::addColumn<QString>("className");
        QTest::addColumn<bool>("small");
        QTest::addColumn<bool>("storage");
        QTest::newRow("a link") << 0x02 << QStringLiteral("Package") << false << true;
        QTest::newRow("a control") << 0x10 << QStringLiteral("Package") << false << true;
        QTest::newRow("data in the controls stream") << 0x20 << QStringLiteral("Package") << false << true;
        QTest::newRow("no class") << 0x01 << QString() << false << true;
        QTest::newRow("past the bound") << 0x01 << QStringLiteral("Package") << true << true;
        QTest::newRow("a storage no picture names") << 0x01 << QStringLiteral("Package") << false << false;
    }
    void anEmbeddedObjectThatCannotBeCarriedIsToldAndItsPictureStays()
    {
        QFETCH(int, flags);
        QFETCH(QString, className);
        QFETCH(bool, small);
        QFETCH(bool, storage);
        struct Reset {
            ~Reset() { jp::office::ole::resetLimits(); }
        } reset;
        if (small) {
            jp::office::ole::Limits l = jp::office::ole::limits();
            l.objectBytes = 1000;   // (the object holds 3,000 bytes and its storage's entries)
            jp::office::ole::setLimits(l);
        }
        const QImage image = quartersOf();
        QByteArray file = oldBookWithOle(image, 0xA1, className, flags, QByteArray(), true);
        if (!storage) {
            // (the same file, the object record naming another number than the storage has)
            file = oldBookWithOle(image, 0xA1, className, flags, xlstest::oleObject(1, 0xB2, className, flags), true);
        }
        OldWindow o;
        QVERIFY(o.open(file));
        QCOMPARE(o.win.w.objects()->embeds()->countOf(0), 0);
        QVERIFY2(o.told.join(QLatin1Char('\n')).contains(QLatin1String("embedded objects")), qPrintable(o.told.join(QLatin1Char('\n'))));
        QVERIFY2(o.told.join(QLatin1Char('\n')).contains(QLatin1String("a copy saved from here will not have them")), qPrintable(o.told.join(QLatin1Char('\n'))));
        QTRY_COMPARE(int(o.win.w.objects()->describe(0).size()), 1);   // (what it shows stays: as the picture it was)
    }

    // The objects an .xls copy cannot hold are named in what it left out, and the copy has no storage of them; an object that was carried is named too.
    void anXlsCopyNamesTheEmbeddedObjectsItLeavesOut()
    {
        OldWindow o;
        QVERIFY(o.open(oldBookWithOle(quartersOf(), 0xA1, QStringLiteral("Package"), 1, QByteArray(), true, QStringLiteral("Package"))));
        QTRY_COMPARE(o.win.w.objects()->embeds()->countOf(0), 1);
        o.lossQuestions.clear();
        const QString copy = o.folder.dir.filePath(QStringLiteral("copy.xls"));
        QVERIFY(o.win.w.saveAs(copy, true));
        QTRY_VERIFY_WITH_TIMEOUT(!o.win.w.isSaving(), 60000);
        jp::cfb::File written;
        QVERIFY(jp::cfb::read(readAll(copy), &written));
        for (int c : written.entries[0].children) QVERIFY2(!jp::office::sheet::isObjectStorageName(written.entries[c].name), qPrintable(written.entries[c].name));
        const QString asked = o.lossQuestions.join(QLatin1Char('\n'));
        QVERIFY2(asked.contains(QLatin1String("embedded objects")), qPrintable(asked));
    }

    // An old workbook of cells alone, written by a program that puts the frame of a drawing in every file (a store with no pictures), opens without a word: nothing is left out of it. One that does have a
    // picture no sheet shows is still told about.
    void aWorkbookOfCellsAloneIsOpenedWithoutANotice()
    {
        for (const bool withPicture : {false, true}) {
            xlstest::Book b;
            b.after(xlstest::pictureStore(withPicture ? QList<QByteArray>{pngOf(quartersOf())} : QList<QByteArray>()));
            b.sheet(QStringLiteral("S"), xlstest::dimensions(2, 2) + xlstest::number(0, 0, 1) + xlstest::number(1, 1, 2));
            OldWindow o;
            QVERIFY(o.open(b.file()));
            QTRY_VERIFY(o.win.w.session());
            QCOMPARE(o.win.w.loadedBook()->book->skippedFeatures().isEmpty(), !withPicture);
            QTRY_COMPARE(o.told.size(), withPicture ? 1 : 0);
        }
    }

    // The picture an object of an old workbook shows, when it is not a PNG, is not decoded at the open: the object keeps the file's own picture, and the window decodes it when the object is first drawn, once
    // however many times it is drawn; a copy as .xlsx has the file's picture as it was, and the reopened object draws it again.
    void anObjectPictureThatIsNotAPngIsDecodedOnlyWhenTheObjectIsDrawn()
    {
        const QImage image = quartersOf(80, 60);
        QByteArray jpeg;
        {
            QBuffer buffer(&jpeg);
            buffer.open(QIODevice::WriteOnly);
            QVERIFY(image.save(&buffer, "JPEG", 100));
        }
        const auto drawnOf = [&](CrunchWindow &w, int id) {
            crunch::SheetEmbeds *embeds = w.objects()->embeds();
            const auto lo = embeds->layerObjectOf(0, id);
            jp::grid::RenderRequest q;
            q.pixels = image.size();
            q.units = QSizeF(image.size());
            q.inner = QRectF(QPointF(0, 0), QSizeF(image.size()));
            const std::function<QImage()> job = lo && lo->prepare ? lo->prepare(q) : std::function<QImage()>();
            return job ? job() : QImage();
        };
        const auto looksLikeQuarters = [&](const QImage &drawn) {
            if (drawn.isNull()) return false;
            const QImage want = quartersOf(drawn.width(), drawn.height());
            for (const QPoint &at : {QPoint(drawn.width() / 4, drawn.height() / 4), QPoint(3 * drawn.width() / 4, drawn.height() / 4), QPoint(drawn.width() / 4, 3 * drawn.height() / 4), QPoint(3 * drawn.width() / 4, 3 * drawn.height() / 4)}) {
                const QColor a = drawn.pixelColor(at), b = want.pixelColor(at);
                if (std::abs(a.red() - b.red()) > 25 || std::abs(a.green() - b.green()) > 25 || std::abs(a.blue() - b.blue()) > 25) return false;
            }
            return true;
        };
        const qint64 before = crunch::SheetEmbeds::previewReads();
        OldWindow o;
        // (the window draws nothing of its own meanwhile: on a slow machine it would draw the objects, and so decode them, before the count is looked at)
        o.win.w.view()->setUpdatesEnabled(false);
        QVERIFY(o.open(oldBookWithOles(jpeg, 5, 4)));
        crunch::SheetEmbeds *embeds = o.win.w.objects()->embeds();
        QTRY_COMPARE(embeds->countOf(0), 4);
        // nothing is decoded by the open, and each object holds the picture as the file had it
        QCOMPARE(crunch::SheetEmbeds::previewReads() - before, qint64(0));
        const std::vector<int> ids = embeds->idsOf(0);
        for (int id : ids) {
            const auto object = embeds->objectOf(0, id);
            QVERIFY(object);
            QVERIFY(object->previewPng.isEmpty());
            QCOMPARE(object->otherPicture, jpeg);
        }
        // drawn: decoded when the object is first drawn, and not again at the next drawing
        QVERIFY2(looksLikeQuarters(drawnOf(o.win.w, ids[0])), "the picture of the first object is not drawn");
        QCOMPARE(crunch::SheetEmbeds::previewReads() - before, qint64(1));
        QVERIFY(looksLikeQuarters(drawnOf(o.win.w, ids[0])));
        QCOMPARE(crunch::SheetEmbeds::previewReads() - before, qint64(1));
        // a copy as .xlsx keeps the file's picture, and the reopened object draws it
        o.answer = o.folder.dir.filePath(QStringLiteral("copy.xlsx"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        pressStandard(&o.win.w, QKeySequence::Save);
        QVERIFY2(savedOk(saved), "the save failed");
        Window second;
        second.w.view()->setUpdatesEnabled(false);
        QVERIFY(second.open(o.copyOfSaved(QStringLiteral("copy.xlsx"), QStringLiteral("again.xlsx"))));
        crunch::SheetEmbeds *again = second.w.objects()->embeds();
        QTRY_COMPARE(again->countOf(0), 4);
        const qint64 afterOpen = crunch::SheetEmbeds::previewReads();
        QVERIFY2(looksLikeQuarters(drawnOf(second.w, again->idsOf(0).front())), "the picture of the object is not drawn after the reopen");
        QCOMPARE(crunch::SheetEmbeds::previewReads() - afterOpen, qint64(1));
    }

    // Objects that show the same picture share one unpacked copy of it: 200 of them unpack it once. The picture goes when no object of the workbook holds it, an object given another picture shows
    // that one, and the objects that shared the old one keep it.
    void objectsWithTheSamePictureUnpackItOnce()
    {
        const auto jpegOf = [](const QImage &image) {
            QByteArray bytes;
            QBuffer buffer(&bytes);
            buffer.open(QIODevice::WriteOnly);
            image.save(&buffer, "JPEG", 100);
            return bytes;
        };
        const QByteArray jpeg = jpegOf(quartersOf(80, 60));
        QImage plain(80, 60, QImage::Format_RGB32);
        plain.fill(QColor(200, 30, 200));
        const QByteArray other = jpegOf(plain);
        QVERIFY(!jpeg.isEmpty() && !other.isEmpty());
        const int count = 200;
        OldWindow o;
        // (the window draws nothing of its own meanwhile: what is counted is what is drawn here)
        o.win.w.view()->setUpdatesEnabled(false);
        QVERIFY(o.open(oldBookWithOles(jpeg, 5, count, 64)));
        crunch::SheetEmbeds *embeds = o.win.w.objects()->embeds();
        QTRY_COMPARE(embeds->countOf(0), count);
        const std::vector<int> ids = embeds->idsOf(0);
        const auto drawnOf = [&](int id) {
            const auto lo = embeds->layerObjectOf(0, id);
            jp::grid::RenderRequest q;
            q.pixels = QSize(80, 60);
            q.units = QSizeF(80, 60);
            q.inner = QRectF(0, 0, 80, 60);
            const std::function<QImage()> job = lo && lo->prepare ? lo->prepare(q) : std::function<QImage()>();
            return job ? job() : QImage();
        };
        const qint64 before = crunch::SheetEmbeds::previewReads();
        const QImage first = drawnOf(ids.front());
        QVERIFY(!first.isNull());
        for (int id : ids) QCOMPARE(drawnOf(id), first);
        QCOMPARE(crunch::SheetEmbeds::previewReads() - before, qint64(1));
        // one is given another picture: it shows that one, and the rest still show theirs
        jp::office::ole::EmbeddedObject changed = *embeds->objectOf(0, ids[1]);
        changed.otherPicture = other;
        embeds->apply(0, ids[1], *embeds->stateChanged(0, ids[1], changed, 0).embed, false, false);
        const QColor shown = drawnOf(ids[1]).pixelColor(20, 15);
        QVERIFY2(std::abs(shown.red() - 200) < 25 && std::abs(shown.green() - 30) < 25 && std::abs(shown.blue() - 200) < 25, qPrintable(shown.name()));
        QCOMPARE(crunch::SheetEmbeds::previewReads() - before, qint64(2));
        QCOMPARE(drawnOf(ids[2]), first);
        QCOMPARE(crunch::SheetEmbeds::previewReads() - before, qint64(2));
        // the only object that shows the other picture is given the first one again: the other is let go of, so that showing it once more unpacks it once more
        jp::office::ole::EmbeddedObject back = changed;
        back.otherPicture = jpeg;
        embeds->apply(0, ids[1], *embeds->stateChanged(0, ids[1], back, 0).embed, false, false);
        QCOMPARE(drawnOf(ids[1]), first);
        QCOMPARE(crunch::SheetEmbeds::previewReads() - before, qint64(2));
        embeds->apply(0, ids[1], *embeds->stateChanged(0, ids[1], changed, 0).embed, false, false);
        QVERIFY(!drawnOf(ids[1]).isNull());
        QCOMPARE(crunch::SheetEmbeds::previewReads() - before, qint64(3));
    }

    // The objects of an old workbook are counted against one budget, the one the window holds them by (an object's bytes and the picture it keeps): one the budget does not hold is not carried, it stays as the
    // picture it was, and it is named among what is left out; never dropped in silence, at the open or after a copy as .xlsx.
    void anObjectOverTheBudgetStaysAPictureAndIsToldNotDroppedInSilence()
    {
        struct Reset {
            ~Reset() { jp::office::ole::resetLimits(); }
        } reset;
        const QByteArray file = oldBookWithOles(pngOf(quartersOf()), 6, 3, 5000);
        qint64 objectBytes = 0;
        {
            OldWindow measure;
            QVERIFY(measure.open(file));
            crunch::SheetEmbeds *embeds = measure.win.w.objects()->embeds();
            QTRY_COMPARE(embeds->countOf(0), 3);
            objectBytes = embeds->objectOf(0, embeds->idsOf(0).front())->partBytes.size();
        }
        QVERIFY(objectBytes > 5000);
        // room for the bytes of the three, and not for the pictures they keep beside them
        jp::office::ole::Limits limits = jp::office::ole::limits();
        limits.totalBytes = 3 * objectBytes + 100;
        jp::office::ole::setLimits(limits);
        OldWindow o;
        QVERIFY(o.open(file));
        crunch::SheetEmbeds *embeds = o.win.w.objects()->embeds();
        QTRY_COMPARE(embeds->countOf(0), 2);
        QTRY_COMPARE(int(o.win.w.objects()->describe(0).size()), 1);   // (the third stays the picture it was)
        QVERIFY2(o.told.join(QLatin1Char('\n')).contains(QLatin1String("embedded objects")), qPrintable(o.told.join(QLatin1Char('\n'))));
        o.answer = o.folder.dir.filePath(QStringLiteral("copy.xlsx"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        pressStandard(&o.win.w, QKeySequence::Save);
        QVERIFY2(savedOk(saved), "the save failed");
        Window second;
        QVERIFY(second.open(o.copyOfSaved(QStringLiteral("copy.xlsx"), QStringLiteral("again.xlsx"))));
        QTRY_COMPARE(second.w.objects()->embeds()->countOf(0), 2);
        QCOMPARE(int(second.w.objects()->describe(0).size()), 1);
    }

    // What the person is told when an object is not carried: it stays the picture it was, and the open names "embedded objects" among what is left out.
    static void verifyStaysAPictureAndIsTold(OldWindow &o)
    {
        QCOMPARE(o.win.w.objects()->embeds()->countOf(0), 0);
        QTRY_COMPARE(int(o.win.w.objects()->describe(0).size()), 1);
        QVERIFY2(o.told.join(QLatin1Char('\n')).contains(QLatin1String("embedded objects")), qPrintable(o.told.join(QLatin1Char('\n'))));
    }

    // A CompObj stream that cannot be read gives no program ID, and the short class name of the object record is not one: the object is not carried (it is told, and its picture stays), and no copy has the name.
    void anObjectWhoseCompObjCannotBeReadHasNoProgramIdAndIsNotCarried_data()
    {
        QTest::addColumn<QByteArray>("compObj");
        xlstest::W lie;
        lie.raw(QByteArray(28, '\0')).u32(0xFFFFFFFF).raw(QByteArray(8, 'A'));
        xlstest::W lieTwice;
        lieTwice.raw(QByteArray(28, '\0')).u32(7).raw(QByteArray("Object\0", 7)).u32(0xFFFFFFFF).u32(0xFFFFFFFF).u32(0x7FFFFFFF).raw(QByteArray(20, 'B'));
        QTest::newRow("a length past the stream") << QByteArray(lie);
        QTest::newRow("lengths past the stream, twice") << QByteArray(lieTwice);
        QTest::newRow("a stream too short to be one") << QByteArray(10, 'C');
    }
    void anObjectWhoseCompObjCannotBeReadHasNoProgramIdAndIsNotCarried()
    {
        QFETCH(QByteArray, compObj);
        OldWindow o;
        QVERIFY(o.open(oldBookWithOles(pngOf(quartersOf()), 6, 1, kOleDataBytes, false, compObj)));
        verifyStaysAPictureAndIsTold(o);
        o.answer = o.folder.dir.filePath(QStringLiteral("copy.xlsx"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        pressStandard(&o.win.w, QKeySequence::Save);
        QVERIFY2(savedOk(saved), "the save failed");
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(readAll(o.folder.dir.filePath(QStringLiteral("copy.xlsx"))), parts));
        for (auto it = parts.cbegin(); it != parts.cend(); ++it) QVERIFY2(!it.key().startsWith(QLatin1String("xl/embeddings/")) && !it.value().contains("progId=\"Item\""), qPrintable(it.key()));
    }

    // The bytes of an object are kept whether or not the picture that shows it is hidden.
    void aHiddenPictureOfAnObjectKeepsTheObjectsBytes()
    {
        OldWindow o;
        QVERIFY(o.open(oldBookWithOles(pngOf(quartersOf()), 6, 1, kOleDataBytes, true)));
        crunch::SheetEmbeds *embeds = o.win.w.objects()->embeds();
        QTRY_COMPARE(embeds->countOf(0), 1);
        const auto object = embeds->objectOf(0, embeds->idsOf(0).front());
        QVERIFY(object);
        QCOMPARE(object->progId, QStringLiteral("Package"));
        QCOMPARE(streamsOfObject(object->partBytes).value(QStringLiteral("\x01Ole10Native")), bytesOf(0x100 - 0x100 + 5, kOleDataBytes));
        QVERIFY2(!o.told.join(QLatin1Char('\n')).contains(QLatin1String("embedded objects")), qPrintable(o.told.join(QLatin1Char('\n'))));
        o.answer = o.folder.dir.filePath(QStringLiteral("copy.xlsx"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        pressStandard(&o.win.w, QKeySequence::Save);
        QVERIFY2(savedOk(saved), "the save failed");
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(readAll(o.folder.dir.filePath(QStringLiteral("copy.xlsx"))), parts));
        int embeddings = 0;
        for (auto it = parts.cbegin(); it != parts.cend(); ++it) embeddings += it.key().startsWith(QLatin1String("xl/embeddings/"));
        QCOMPARE(embeddings, 1);
    }

    // A storage nested deeper than the reader of compound files follows is cut by it: an object that has one is not carried (a shorter object is not what the file had), and it is told. One nested a few deep is carried whole.
    void anObjectWithStoragesNestedPastTheDepthTheReaderFollowsIsToldNotCutInSilence()
    {
        {
            OldWindow shallow;
            QVERIFY(shallow.open(oldBookWithOles(pngOf(quartersOf()), 6, 1, kOleDataBytes, false, QByteArray(), 3)));
            QTRY_COMPARE(shallow.win.w.objects()->embeds()->countOf(0), 1);
            crunch::SheetEmbeds *embeds = shallow.win.w.objects()->embeds();
            QVERIFY(streamsOfObject(embeds->objectOf(0, embeds->idsOf(0).front())->partBytes).contains(QStringLiteral("N0/N1/N2/Deep")));
        }
        OldWindow o;
        QVERIFY(o.open(oldBookWithOles(pngOf(quartersOf()), 6, 1, kOleDataBytes, false, QByteArray(), 40)));
        verifyStaysAPictureAndIsTold(o);
    }

    // A controls stream with nothing in it is not an object: a workbook that has one and no object is not told it has embedded objects.
    void anEmptyControlsStreamIsNotAnEmbeddedObject()
    {
        jp::cfb::File f;
        QVERIFY(jp::cfb::read(oldBook(), &f));
        addEntry(&f, 0, QStringLiteral("Ctls"), false, QByteArray());
        OldWindow o;
        QVERIFY(o.open(jp::cfb::write(f)));
        QVERIFY2(!o.told.join(QLatin1Char('\n')).contains(QLatin1String("embedded objects")), qPrintable(o.told.join(QLatin1Char('\n'))));
        // (with data in it, it is one that is named)
        jp::cfb::File g;
        QVERIFY(jp::cfb::read(oldBook(), &g));
        addEntry(&g, 0, QStringLiteral("Ctls"), false, bytesOf(1, 300));
        OldWindow named;
        QVERIFY(named.open(jp::cfb::write(g)));
        QVERIFY2(named.told.join(QLatin1Char('\n')).contains(QLatin1String("embedded objects")), qPrintable(named.told.join(QLatin1Char('\n'))));
    }

    // A project that has not the streams of a project (no VBA directory) is not kept and not offered as .xlsm, and it is told; never silent.
    void aProjectWithoutItsStreamsIsToldAsNotKept()
    {
        OldWindow o;
        QVERIFY(o.open(oldBookWithKept(0, true, false, false)));
        const QString opened = o.told.join(QLatin1Char('\n'));
        QVERIFY2(opened.contains(jp::office::sheet::macrosNotKeptText()), qPrintable(opened));
        const QString copy = o.folder.dir.filePath(QStringLiteral("copy.xls"));
        QVERIFY(o.win.w.saveAs(copy, true));
        QTRY_VERIFY_WITH_TIMEOUT(!o.win.w.isSaving(), 60000);
        jp::cfb::File written;
        QVERIFY(jp::cfb::read(readAll(copy), &written));
        QVERIFY(written.find(QStringLiteral("_VBA_PROJECT_CUR")) < 0);
        QVERIFY2(o.lossQuestions.join(QLatin1Char('\n')).contains(jp::office::sheet::macrosNotKeptText()), qPrintable(o.lossQuestions.join(QLatin1Char('\n'))));
        for (const auto &r : recordsOf(written.stream(QStringLiteral("Workbook")))) QVERIFY2(r.first != 0x00D3, "a project is declared that is not there");
        o.answer = o.folder.dir.filePath(QStringLiteral("copy.xlsm"));
        QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
        pressStandard(&o.win.w, QKeySequence::Save);
        QVERIFY2(savedOk(saved), "the save failed");
        QVERIFY2(!o.filters.last().section(QLatin1String(";;"), 0, 1).contains(QLatin1String("*.xlsm")), qPrintable(o.filters.last()));
    }

    // Each limit leaves the project out whole and says so once; nothing of it is half kept. (The bound is the project part's, and the entries one storage may have are the library's own, made small here.)
    void theProjectIsHeldToTheLimitsOfKeptContentAndTheNoteIsOnce()
    {
        struct Reset {
            ~Reset() { jp::office::ole::resetLimits(); }
        } reset;
        // too many entries
        jp::office::ole::Limits small = jp::office::ole::limits();
        small.packageEntries = 3;
        jp::office::ole::setLimits(small);
        {
            jp::cfb::File f;
            QVERIFY(jp::cfb::read(oldBookWithKept(2), &f));
            QStringList said;
            QVERIFY(!jp::office::sheet::keepOldStorages(f, &said));
            QCOMPARE(said, QStringList{jp::office::sheet::macrosNotKeptText()});
        }
        jp::office::ole::resetLimits();
        // too many bytes
        {
            jp::cfb::File f;
            QVERIFY(jp::cfb::read(oldBookWithKept(0, false), &f));
            const int p = addEntry(&f, 0, QStringLiteral("_VBA_PROJECT_CUR"), true);
            addEntry(&f, addEntry(&f, p, QStringLiteral("VBA"), true), QStringLiteral("dir"), false, bytesOf(3, 100));
            addEntry(&f, p, QStringLiteral("big"), false, QByteArray(int(jp::office::kMaxMacroPartBytes) + 1, 'a'));
            QStringList said;
            QVERIFY(!jp::office::sheet::keepOldStorages(f, &said));
            QCOMPARE(said.size(), 1);
        }
    }

    // A project over its bound is left out whole, the workbook's note says it is not kept (once, with its objects named), and the .xls copy has none of it.
    void aProjectPastItsBoundIsNotKeptAndTheCopyHasNoneOfIt()
    {
        jp::cfb::File f;
        QVERIFY(jp::cfb::read(oldBookWithKept(1, false), &f));
        const int p = addEntry(&f, 0, QStringLiteral("_VBA_PROJECT_CUR"), true);
        addEntry(&f, addEntry(&f, p, QStringLiteral("VBA"), true), QStringLiteral("dir"), false, bytesOf(3, 100));   // (the stream the open looks for to know a project is there)
        addEntry(&f, p, QStringLiteral("big"), false, QByteArray(int(jp::office::kMaxMacroPartBytes) + 1, 'a'));
        const QByteArray big = jp::cfb::write(f);
        jp::office::sheet::Workbook book;
        QString why;
        QVERIFY2(book.openBinary(big, &why), qPrintable(why));
        QVERIFY(!book.oldKept());
        QVERIFY(book.hasOldObjects());
        const QStringList notRead = book.skippedFeatures();
        QCOMPARE(notRead.filter(QStringLiteral("macros")), QStringList{jp::office::sheet::macrosNotKeptText()});
        QVERIFY(!notRead.contains(QStringLiteral("macros")));
        QVERIFY(book.info().codeName.isEmpty());
    }

    // A file with thousands of storages named as objects holds none of them, and the open says "embedded objects" once.
    void manyObjectNamesAreOnlyCountedAndToldOnce()
    {
        jp::cfb::File f;
        QVERIFY(jp::cfb::read(oldBook(), &f));
        for (int i = 0; i < 3000; ++i) {
            const int o = addEntry(&f, 0, QStringLiteral("MBD%1").arg(quint32(i), 8, 16, QLatin1Char('0')), true);
            addEntry(&f, o, QStringLiteral("d"), false, QByteArray(10, 'z'));
        }
        const QByteArray hostile = jp::cfb::write(f);
        jp::office::sheet::Workbook book;
        QString why;
        QVERIFY2(book.openBinary(hostile, &why), qPrintable(why));
        QVERIFY(!book.oldKept());
        QCOMPARE(book.skippedFeatures(), QStringList{QStringLiteral("embedded objects")});
        OldWindow o;
        QVERIFY(o.open(hostile));
        QVERIFY(o.told.join(QLatin1Char('\n')).size() < 600);
        const QString copy = o.folder.dir.filePath(QStringLiteral("copy.xls"));
        QVERIFY(o.win.w.saveAs(copy, true));
        QTRY_VERIFY_WITH_TIMEOUT(!o.win.w.isSaving(), 120000);
        jp::cfb::File written;
        QVERIFY(jp::cfb::read(readAll(copy), &written));
        QCOMPARE(written.entries[0].children.size(), 1);   // (the workbook's stream alone)
    }

    // A file a person opens that is one our own copy step made (it has the part of ours that holds a project) is read as any other: the part is not read, no project reaches an .xls copy from it, and the
    // copy's report names nothing of one.
    void aFileThatHasThePartOfOursIsReadAsAnyOther()
    {
        // (an .xlsx made the way the copy step makes it, from an old workbook that has a project)
        jp::office::sheet::Workbook old;
        QString why;
        QVERIFY2(old.openBinary(oldBookWithKept(1), &why), qPrintable(why));
        QVERIFY(old.oldKept());
        jp::office::sheet::SaveChanges changes;
        changes.keepOldStorages = true;
        QByteArray xlsx;
        jp::office::sheet::SaveReport report;
        QVERIFY2(jp::office::sheet::saveXlsx(old, changes, &xlsx, &why, &report), qPrintable(why));
        jp::office::Package package;
        QVERIFY2(package.readLazy(xlsx, &why), qPrintable(why));
        QCOMPARE(package.relationshipsOfType(package.mainPart(), QStringLiteral("/oldStorages")).size(), 1);
        // (read by the copy step's own workbook, it has the project; read as a file a person opens, it has none)
        jp::office::sheet::Workbook made, opened;
        made.readOldStorages();
        QVERIFY2(made.open(package, &why), qPrintable(why));
        QVERIFY(made.oldKept() && made.oldKept()->hasProject());
        QVERIFY2(opened.open(package, &why), qPrintable(why));
        QVERIFY(!opened.oldKept());
        // (through the window: the file is opened and saved as an .xls copy)
        OldWindow o;
        QVERIFY(o.open(xlsx, QStringLiteral("handmade.xlsx")));
        o.lossQuestions.clear();
        const QString copy = o.folder.dir.filePath(QStringLiteral("copy.xls"));
        QVERIFY(o.win.w.saveAs(copy, true));
        QTRY_VERIFY_WITH_TIMEOUT(!o.win.w.isSaving(), 60000);
        jp::cfb::File written;
        QVERIFY(jp::cfb::read(readAll(copy), &written));
        QVERIFY(written.find(QStringLiteral("_VBA_PROJECT_CUR")) < 0);
        for (const auto &r : recordsOf(written.stream(QStringLiteral("Workbook")))) QVERIFY2(r.first != 0x00D3, "a project is declared that is not there");
        QVERIFY2(!o.lossQuestions.join(QLatin1Char('\n')).contains(QLatin1String("macros")), qPrintable(o.lossQuestions.join(QLatin1Char('\n'))));
        QVERIFY(o.told.join(QLatin1Char('\n')).isEmpty() || !o.told.join(QLatin1Char('\n')).contains(QLatin1String("macros")));
    }

    // A name with no formula, as an old workbook has for a function of its macros, is never written by a save (.xlsx or .xlsm), whichever way it is made, and the formula that calls the function is as it was.
    void aNameWithNoFormulaIsNeverWritten()
    {
        for (const QString &ending : {QStringLiteral("xlsx"), QStringLiteral("xlsm")}) {
            OldWindow o;
            QVERIFY(o.open(oldBookWithKept(0, ending == QLatin1String("xlsm"), true)));
            o.answer = o.folder.dir.filePath(QStringLiteral("copy.") + ending);
            QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
            pressStandard(&o.win.w, QKeySequence::Save);
            QVERIFY2(savedOk(saved), "the save failed");
            jp::office::Package package;
            QString why;
            QVERIFY2(package.readLazy(readAll(o.answer), &why), qPrintable(why));
            const QByteArray workbook = package.part(package.mainPart());
            QVERIFY2(!workbook.contains("DoubleIt") && !workbook.contains("></definedName>") && !workbook.contains("<definedNames/>"), workbook.constData());
            QVERIFY(package.part(QStringLiteral("/xl/worksheets/sheet1.xml")).contains("DoubleIt(A3)"));
        }
    }

    // The era and regional date formats (numbers 27 to 36 and 50 to 81) are not all shown, but the cell keeps its number through open and save: in an .xlsx saved after a change of look, and in an old .xls saved as .xlsx.
    void theNumbersOfEraAndRegionalFormatsAreKeptThroughOpenAndSave()
    {
        QList<int> ids;
        for (int id = 27; id <= 36; ++id) ids << id;
        for (int id = 50; id <= 81; ++id) ids << id;
        // what a saved .xlsx says about each cell: the number its cell format has
        auto numbersOf = [&](const QByteArray &xlsx) {
            QMap<QString, QByteArray> parts;
            QMap<int, int> out;
            if (!jp::readZip(xlsx, parts)) return out;
            const QString styles = QString::fromUtf8(parts.value(QStringLiteral("xl/styles.xml")));
            const QString cellXfs = styles.mid(styles.indexOf(QLatin1String("<cellXfs")));
            QList<int> formats;
            const QRegularExpression xfRe(QStringLiteral("<xf [^>]*numFmtId=\"(\\d+)\""));
            for (auto m = xfRe.globalMatch(cellXfs.left(cellXfs.indexOf(QLatin1String("</cellXfs>")))); m.hasNext();) formats << m.next().captured(1).toInt();
            const QString sheet = QString::fromUtf8(parts.value(QStringLiteral("xl/worksheets/sheet1.xml")));
            const QRegularExpression cellRe(QStringLiteral("<c r=\"A(\\d+)\"[^>]* s=\"(\\d+)\""));
            for (auto m = cellRe.globalMatch(sheet); m.hasNext();) {
                const auto x = m.next();
                const int at = x.captured(2).toInt();
                if (at >= 0 && at < formats.size()) out.insert(x.captured(1).toInt(), formats.at(at));
            }
            return out;
        };
        // an .xlsx: a cell for each number, all of them made bold (so the styles are written again), then saved
        {
            QString xfs = QStringLiteral("<xf numFmtId=\"0\"/>"), rows;
            for (int i = 0; i < ids.size(); ++i) {
                xfs += QStringLiteral("<xf numFmtId=\"%1\" applyNumberFormat=\"1\"/>").arg(ids.at(i));
                rows += QStringLiteral("<row r=\"%1\"><c r=\"A%1\" s=\"%2\"><v>45000</v></c></row>").arg(i + 1).arg(i + 1);
            }
            // (a styles part with a font, a fill, and a border, as a bold look needs them)
            const QByteArray styles = ("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?><styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
                                       "<fonts count=\"1\"><font><sz val=\"11\"/><name val=\"Arial\"/></font></fonts><fills count=\"2\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill></fills>"
                                       "<borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders><cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>"
                                       "<cellXfs count=\"" + QString::number(ids.size() + 1) + "\">" + xfs + "</cellXfs></styleSheet>").toUtf8();
            OldWindow o;
            QVERIFY(o.open(sheettest::buildXlsx({sheettest::worksheet(rows)}, QByteArray(), QString(), QString(), styles), QStringLiteral("eras.xlsx")));
            QVERIFY(o.settle());
            // (a change of look, so that the styles part is written again, not kept as it came)
            jp::office::sheet::CellRange all;
            all.row1 = 0;
            all.col1 = 0;
            all.row2 = quint32(ids.size() - 1);
            all.col2 = 0;
            all.valid = true;
            jp::office::sheet::FormatChange bold;
            bold.bold = true;
            QVERIFY(o.win.w.session()->formatCells(0, all, bold, QStringLiteral("Formatting")).ok);
            QVERIFY(o.settle());
            QSignalSpy saved(&o.win.w, &CrunchWindow::saved);
            pressStandard(&o.win.w, QKeySequence::Save);
            QVERIFY2(savedOk(saved), "the save failed");
            const QByteArray saved1 = readAll(o.path);
            QMap<QString, QByteArray> parts;
            QVERIFY(jp::readZip(saved1, parts));
            QVERIFY(parts.value(QStringLiteral("xl/styles.xml")).contains("<b/>") || parts.value(QStringLiteral("xl/styles.xml")).contains("<b "));   // (the styles part was written again)
            const QMap<int, int> got = numbersOf(saved1);
            QCOMPARE(int(got.size()), int(ids.size()));
            for (int i = 0; i < ids.size(); ++i) QCOMPARE(got.value(i + 1, -1), ids.at(i));
        }
        // an old .xls (a cell format for each number after the sixteen a workbook has), saved as an .xlsx
        {
            xlstest::Book b;
            QByteArray globals, records = xlstest::dimensions(ids.size(), 1);
            for (int i = 0; i < ids.size(); ++i) {
                xlstest::XfSpec spec;
                spec.format = ids.at(i);
                globals += xlstest::xf(spec);
                records += xlstest::number(i, 0, 45000, 16 + i);
            }
            b.globals(globals);
            b.sheet(QStringLiteral("S"), records);
            OldWindow o;
            QVERIFY(o.open(b.file(), QStringLiteral("eras.xls")));
            QVERIFY(o.settle());
            const QString copy = o.folder.dir.filePath(QStringLiteral("copy.xlsx"));
            QVERIFY(o.win.w.saveAs(copy, true));
            QTRY_VERIFY_WITH_TIMEOUT(!o.win.w.isSaving(), 60000);
            const QMap<int, int> got = numbersOf(readAll(copy));
            QCOMPARE(int(got.size()), int(ids.size()));
            for (int i = 0; i < ids.size(); ++i) QCOMPARE(got.value(i + 1, -1), ids.at(i));
        }
    }
};

JP_TEST_CLASS(CrunchXlsTests)
#include "tst_crunch_xls.moc"
