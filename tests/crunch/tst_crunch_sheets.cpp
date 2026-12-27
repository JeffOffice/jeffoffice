// Tests of the sheets of a workbook as a person changes them through the edit session: a sheet inserted, copied, renamed, deleted, moved, hidden, shown, and given a color; each one step of
// Undo, the formulas that name a sheet following it, the names a sheet may have, and what is refused. The workbook is built here.
#include "app/crunchwindow.h"
#include "core/fonts.h"
#include "core/sheetobjects.h"
#include "sheet/drawingadd.h"
#include "core/datafolder.h"
#include "crunchbooks.h"
#include "crunchwindowhelpers.h"
#include "editwindow.h"
#include "grid/gridview.h"
#include "io/zip.h"
#include "sheetedit/formatfind.h"
#include "app/theme.h"
#include "findbooks.h"
#include "../sheet/hfpicturehelpers.h"
#include "../sheet/drawinghelpers.h"

#include <algorithm>

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QElapsedTimer>
#include <QLabel>
#include <QLineEdit>
#include <QTimer>
#include <QMenu>
#include <QSignalSpy>
#include <QToolButton>
#include <QWidgetAction>
#include "app/sheettabs.h"
#include <QUndoStack>
#include <QTranslator>

#include "savedok.h"
#include "../testrunner.h"
#include "../localepin.h"

using namespace jp;
using namespace crunchtest;
using namespace jp::office::sheet;

namespace {

QString cell(const QString &ref, const QString &value) { return QStringLiteral("<c r=\"%1\"><v>%2</v></c>").arg(ref, value); }
QString formula(const QString &ref, const QString &text) { return QStringLiteral("<c r=\"%1\"><f>%2</f><v>0</v></c>").arg(ref, text.toHtmlEscaped()); }
QString row(int n, const QString &cells) { return QStringLiteral("<row r=\"%1\">%2</row>").arg(n).arg(cells); }

//   Sheet1: A1 = 1, B1 = Sheet2!A1 + 1, C1 = SUM(Sheet2!A1:A2)
//   Sheet2: A1 = 10, A2 = Sheet1!A1 * 2
//   Sheet3: A1 = 7, C1 = Sheet1!A1 + Sheet3!A1
QByteArray sheetsBook(const QStringList &names = QStringList(), const QString &definedNames = QString(), const QString &bookViews = QString())
{
    const QByteArray one = worksheet(row(1, cell(QStringLiteral("A1"), QStringLiteral("1")) + formula(QStringLiteral("B1"), QStringLiteral("Sheet2!A1+1")) + formula(QStringLiteral("C1"), QStringLiteral("SUM(Sheet2!A1:A2)"))));
    const QByteArray two = worksheet(row(1, cell(QStringLiteral("A1"), QStringLiteral("10"))) + row(2, formula(QStringLiteral("A2"), QStringLiteral("Sheet1!A1*2"))));
    const QByteArray three = worksheet(row(1, cell(QStringLiteral("A1"), QStringLiteral("7")) + formula(QStringLiteral("C1"), QStringLiteral("Sheet1!A1+Sheet3!A1"))));
    return buildXlsx({one, two, three}, QByteArray(), QString(), QString(), QByteArray(), names, definedNames, QByteArray(), bookViews);
}

// A saved workbook, read again.
struct Saved {
    Package package;
    Workbook book;
    bool open(const QString &path)
    {
        QString why;
        return package.readLazyFile(path, &why) && book.open(package, &why);
    }
    QStringList names() const
    {
        QStringList out;
        for (const SheetEntry &e : book.info().sheets) out << e.name;
        return out;
    }
    QString formula(int sheet, const QString &ref) const
    {
        Sheet s;
        if (!book.readSheet(sheet, &s)) return QStringLiteral("unreadable");
        const std::optional<Cell> c = at(s, ref);
        return c ? s.formulaText(*c) : QStringLiteral("-");
    }
    QString shown(int sheet, const QString &ref) const
    {
        Sheet s;
        if (!book.readSheet(sheet, &s)) return QStringLiteral("unreadable");
        return show(s, book.sharedStrings(), ref);
    }
};

bool saveNow(EditWindow &e)
{
    if (!e.settle()) return false;
    QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
    if (!e.win.w.save()) return false;
    return saved.wait(20000) && saved.last().value(1).toBool();
}

QString valueOf(EditWindow &e, int sheet, const QString &ref)
{
    quint32 r = 0, c = 0;
    parseCellRef(ref, &r, &c);
    return e.win.w.session()->valueAt(sheet, r, c).debug();
}

QString textOf(EditWindow &e, int sheet, const QString &ref)
{
    quint32 r = 0, c = 0;
    parseCellRef(ref, &r, &c);
    return e.win.w.session()->editText(sheet, r, c);
}


// The sheet picked, copied to the other workbook through the window's own command.
void copyToOther(EditWindow &from, EditWindow &to, int sheet)
{
    from.win.w.setMoveCopyAsker([&](CrunchWindow::MoveCopyRequest *r) {
        r->copy = true;
        r->before = -1;
        r->toBook = &to.win.w;
        return true;
    });
    from.win.w.sheetTabs()->selectOnly(sheet);
    from.win.w.setActiveSheet(sheet);
    from.win.w.act(QStringLiteral("sheet.moveCopy"))->trigger();
}

// The sheet copied inside its own workbook through the window's own command (the box answers: copy, to the end, this workbook).
void copyHere(EditWindow &e, int sheet)
{
    e.win.w.setMoveCopyAsker([](CrunchWindow::MoveCopyRequest *r) {
        r->copy = true;
        r->before = -1;
        return true;
    });
    e.win.w.sheetTabs()->selectOnly(sheet);
    e.win.w.setActiveSheet(sheet);
    e.win.w.act(QStringLiteral("sheet.moveCopy"))->trigger();
}

// What the Move or Copy box says under the book list once Copy is chosen for this workbook (sheet `sheet` picked); the box is answered with Cancel.
QString noteOfTheBoxForACopyHere(EditWindow &e, int sheet)
{
    e.win.w.sheetTabs()->selectOnly(sheet);
    e.win.w.setActiveSheet(sheet);
    QString said;
    QTimer poll;
    poll.setInterval(20);
    QObject::connect(&poll, &QTimer::timeout, [&] {
        auto *box = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        auto *note = box ? box->findChild<QLabel *>(QStringLiteral("toBookNote")) : nullptr;
        auto *copy = box ? box->findChild<QCheckBox *>(QStringLiteral("makeCopy")) : nullptr;
        if (!note || !copy) return;
        poll.stop();
        copy->setChecked(true);
        said = note->text();
        box->reject();
    });
    poll.start();
    e.win.w.act(QStringLiteral("sheet.moveCopy"))->trigger();
    poll.stop();
    return said;
}

// The window saved under the name, and the file read again (false when the save failed).
bool saveWindowAs(CrunchWindow &w, const QString &path)
{
    QSignalSpy saved(&w, &CrunchWindow::saved);
    return w.saveAs(path) && savedOk(saved);
}

// The protection a saved file holds for its sheet.
SheetProtection protectionIn(const QString &path, int sheet)
{
    Saved f;
    Sheet s;
    if (!f.open(path) || !f.book.readSheet(sheet, &s)) return SheetProtection();
    return s.protection;
}

// The settings a sheet is protected with in the tests of what a copy carries: a password kept as the file stores it, a few things allowed, and a range left open.
SheetProtection sampleProtection()
{
    SheetProtection p;
    p.enabled = true;
    p.objects = false;
    p.allowFormatCells = true;
    p.allowSort = true;
    p.allowSelectLocked = false;
    p.password.algorithm = QStringLiteral("SHA-512");
    p.password.hash = QStringLiteral("aGFzaC1ieXRlcy1ub3QtYS1yZWFsLXBhc3N3b3Jk");
    p.password.salt = QStringLiteral("c2FsdHNhbHQ=");
    p.password.spin = 100000;
    EditRange r;
    r.title = QStringLiteral("Inputs");
    r.sqref = QStringLiteral("A1:B2");
    p.editRanges.push_back(r);
    return p;
}

// Data, with a picture and a shape that holds words (the picture is under the shape), and Other with one number.
QByteArray drawnBook(int extraShapes = 0)
{
    QString anchors = drawtest::twoCell(0, 6, 3, 10, drawtest::pictureElement(2, QStringLiteral("rIdP1"), QStringLiteral("Logo")))
                      + drawtest::twoCell(4, 1, 7, 4, drawtest::shapeElement(3, QStringLiteral("Note box"), QStringLiteral("rect"), QStringLiteral("Hello there")));
    for (int i = 0; i < extraShapes; ++i)
        anchors += drawtest::twoCell(8, 12, 9, 13, drawtest::shapeElement(10 + i, QStringLiteral("Extra %1").arg(i)));
    return drawtest::bookWithDrawing({drawtest::dataSheet(), worksheet(row(1, cell(QStringLiteral("A1"), QStringLiteral("100"))))}, drawtest::drawingPart(anchors),
                                     {drawtest::imageTarget(QStringLiteral("rIdP1"), 1, drawtest::pngBytes(8, 8, Qt::red))}, QStringList({QStringLiteral("Data"), QStringLiteral("Other")}));
}

// What the objects of a sheet are now, in the order they are drawn: kind and name.
QStringList objectsOf(CrunchWindow &w, int sheet)
{
    QStringList out;
    for (const crunch::SheetObjects::ObjectInfo &o : w.objects()->describe(sheet)) out << QStringLiteral("%1:%2").arg(int(o.kind)).arg(o.name);
    return out;
}

// The drawing a saved file holds for a sheet: its text, and the bytes of each picture it names.
bool drawingIn(const QString &path, int sheet, QString *xml, QList<QByteArray> *pictures, QList<QByteArray> *charts = nullptr)
{
    Saved f;
    if (!f.open(path)) return false;
    const QString part = f.book.info().sheets[sheet].part;
    const QVector<jp::office::Relationship> drawings = f.package.relationshipsOfType(part, QStringLiteral("/drawing"));
    if (drawings.isEmpty()) return false;
    *xml = QString::fromUtf8(f.package.part(drawings.first().target));
    for (const jp::office::Relationship &r : f.package.relationshipsOfType(drawings.first().target, QStringLiteral("/image"))) *pictures << f.package.part(r.target);
    if (charts)
        for (const jp::office::Relationship &r : f.package.relationshipsOfType(drawings.first().target, QStringLiteral("/chart"))) *charts << f.package.part(r.target);
    return true;
}

// Whether the saved drawing holds the picture and the shape with their words, the picture below the shape, and the picture's own bytes.
void checkDrawnFile(const QString &path, int sheet)
{
    QString xml;
    QList<QByteArray> pictures;
    QVERIFY2(drawingIn(path, sheet, &xml, &pictures), "the sheet has a drawing");
    QVERIFY(xml.contains(QStringLiteral("Hello there")));
    const int logo = xml.indexOf(QStringLiteral("name=\"Logo\"")), note = xml.indexOf(QStringLiteral("name=\"Note box\""));
    QVERIFY2(logo >= 0 && note > logo, "both are there, the picture at the back");
    QCOMPARE(pictures.size(), 1);
    QCOMPARE(pictures.first(), drawtest::pngBytes(8, 8, Qt::red));
}

// Data (a table of three columns, see drawtest::dataSheet) with a chart, and Other with three numbers. The chart has a series that reads Data and one that reads Other.
QByteArray chartedBook()
{
    drawtest::SeriesSpec own;
    own.nameRef = QStringLiteral("Data!$B$1");
    own.name = QStringLiteral("East");
    own.catRef = QStringLiteral("Data!$A$2:$A$4");
    own.categories = QStringList({QStringLiteral("Q1"), QStringLiteral("Q2"), QStringLiteral("Q3")});
    own.valRef = QStringLiteral("Data!$B$2:$B$4");
    own.values = {10, 20, 30};
    drawtest::SeriesSpec far;
    far.name = QStringLiteral("Elsewhere");
    far.catRef = QStringLiteral("Data!$A$2:$A$4");
    far.categories = own.categories;
    far.valRef = QStringLiteral("Other!$A$1:$A$3");
    far.values = {7, 8, 9};
    const QString anchors = drawtest::twoCell(4, 1, 10, 12, drawtest::chartFrame(2, QStringLiteral("rIdC1"), QStringLiteral("Sales chart")));
    const QByteArray other = worksheet(row(1, cell(QStringLiteral("A1"), QStringLiteral("7"))) + row(2, cell(QStringLiteral("A2"), QStringLiteral("8"))) + row(3, cell(QStringLiteral("A3"), QStringLiteral("9"))));
    return drawtest::bookWithDrawing({drawtest::dataSheet(), other}, drawtest::drawingPart(anchors), {drawtest::chartTarget(QStringLiteral("rIdC1"), 1, drawtest::chartPart(QStringLiteral("barChart"), {own, far}))},
                                     QStringList({QStringLiteral("Data"), QStringLiteral("Other")}));
}

// The first chart of a sheet, as the window has it now.
jp::office::Chart chartOn(CrunchWindow &w, int sheet)
{
    for (const crunch::SheetObjects::ObjectInfo &o : w.objects()->describe(sheet))
        if (o.kind == jp::office::sheet::ObjectKind::Chart) return w.objects()->chartNow(sheet, o.id);
    return jp::office::Chart();
}

// A chart of the sheet made from the first one with `change` applied, put on the sheet as a step (the chart it was made from stays); its place.
int addChartLike(CrunchWindow &w, int sheet, const std::function<void(jp::office::Chart *)> &change)
{
    jp::office::Chart chart = chartOn(w, sheet);
    change(&chart);
    const jp::office::sheet::DrawingAnchor anchor = w.objects()->anchorOf(sheet, w.objects()->describe(sheet).front().id);
    QString why;
    const int id = w.objects()->makeChart(sheet, chart, anchor, &why);
    if (id < 0) return -1;
    crunch::ObjectEdit e;
    e.sheet = sheet;
    e.id = id;
    e.before = w.objects()->stateOf(sheet, id);
    e.after = e.before;
    e.after.deleted = false;
    return w.session()->changeObjects({e}, QStringLiteral("Chart")).ok ? id : -1;
}

// The last chart of a sheet, as the window has it now.
jp::office::Chart lastChartOn(CrunchWindow &w, int sheet)
{
    jp::office::Chart out;
    for (const crunch::SheetObjects::ObjectInfo &o : w.objects()->describe(sheet))
        if (o.kind == jp::office::sheet::ObjectKind::Chart) out = w.objects()->chartNow(sheet, o.id);
    return out;
}

// The new windows of the program that are not in `before`.
QList<CrunchWindow *> newWindows(const QSet<QWidget *> &before)
{
    QList<CrunchWindow *> out;
    for (QWidget *w : QApplication::topLevelWidgets())
        if (auto *c = qobject_cast<CrunchWindow *>(w); c && !before.contains(c)) out << c;
    return out;
}
QSet<QWidget *> windowsNow()
{
    QSet<QWidget *> out;
    for (QWidget *w : QApplication::topLevelWidgets()) out.insert(w);
    return out;
}
// The sheets picked sent to a new workbook through the window's own command.
void sendToNew(EditWindow &src, const QSet<int> &picked, bool copy)
{
    src.win.w.setMoveCopyAsker([copy](CrunchWindow::MoveCopyRequest *r) {
        r->copy = copy;
        r->before = -1;
        r->toNew = true;
        return true;
    });
    src.win.w.sheetTabs()->setSelectedTabs(picked);
    src.win.w.setActiveSheet(*std::min_element(picked.begin(), picked.end()));
    src.win.told.clear();
    src.win.w.act(QStringLiteral("sheet.moveCopy"))->trigger();
}


// The sheets picked (their places), copied to the other workbook through the window's own command.
void copyManyToOther(EditWindow &from, EditWindow *to, const QSet<int> &sheets)
{
    from.win.w.setMoveCopyAsker([&](CrunchWindow::MoveCopyRequest *r) {
        r->copy = true;
        r->before = -1;
        r->toBook = &to->win.w;
        return true;
    });
    from.win.w.sheetTabs()->setSelectedTabs(sheets);
    from.win.w.setActiveSheet(*sheets.begin());
    from.win.w.act(QStringLiteral("sheet.moveCopy"))->trigger();
}

// What the first sheet of dataBook() holds besides cells: two rules of conditional formatting that stay on the sheet (a bold red look, and a formula that names the sheet itself) and one that reads
// the other sheet, a rule for whole numbers, a note, a link to a web page, a print setup, a tab color, a name of the sheet that reads the sheet itself, and one that reads the other sheet.
void dressDataSheet(EditWindow &src)
{
    crunch::EditSession *s = src.win.w.session();
    CondRule big;
    big.type = CondRule::Type::CellIs;
    big.op = CondRule::Operator::GreaterThan;
    big.formula1 = QStringLiteral("3");
    big.ranges.append(rangeOf(QStringLiteral("A1:B1")));
    DifferentialFormat boldRed;
    boldRed.bold = true;
    boldRed.fontColor = ColorSpec::fromRgb(0xFF0000);
    QVERIFY(s->addCondRule(0, big, boldRed).ok);
    CondRule own;
    own.type = CondRule::Type::Expression;
    own.formula1 = QStringLiteral("Data!$A$1>1");
    own.ranges.append(rangeOf(QStringLiteral("A2:A3")));
    DifferentialFormat italic;
    italic.italic = true;
    QVERIFY(s->addCondRule(0, own, italic).ok);
    CondRule far;
    far.type = CondRule::Type::Expression;
    far.formula1 = QStringLiteral("Other!$A$1>1");
    far.ranges.append(rangeOf(QStringLiteral("A4")));
    QVERIFY(s->addCondRule(0, far, italic).ok);
    Validation v;
    v.type = Validation::Type::Whole;
    v.compare = Validation::Compare::Between;
    v.formula1 = QStringLiteral("1");
    v.formula2 = QStringLiteral("10");
    v.showError = true;
    v.ranges.push_back(rangeOf(QStringLiteral("A5")));
    QVERIFY(s->setValidations(0, {v}, QStringLiteral("Validation")).ok);
    QVERIFY(s->setNote(0, 1, 0, QStringLiteral("check this"), QStringLiteral("Ann"), false, QStringLiteral("Note")).ok);
    LinkSpec link;
    link.range = rangeOf(QStringLiteral("A3"));
    link.target = QStringLiteral("https://example.org/");
    QVERIFY(s->setLink(0, link.range, link, QStringLiteral("Link")).ok);
    jp::office::sheet::PageSetup page = s->pages().sheet(0);
    page.orientation = PageOrientation::Landscape;
    page.scale = 80;
    page.printArea.append(rangeOf(QStringLiteral("A1:B3")));
    QVERIFY(s->setPageSetup(0, page, QStringLiteral("Page")).ok);
    QVERIFY(s->setTabColor(0, ColorSpec::fromRgb(0x336699)).ok);
    crunch::EditSession::NameDraft near, away;
    near.name = QStringLiteral("Local");
    near.scope = 0;
    near.text = QStringLiteral("=Data!$A$1");
    away.name = QStringLiteral("Faraway");
    away.scope = 0;
    away.text = QStringLiteral("=Other!$A$1");
    QVERIFY(s->defineName(near).ok);
    QVERIFY(s->defineName(away).ok);
    QVERIFY(src.settle());
}

// The sheet `sheet` of the window has what dressDataSheet gave the first sheet (`name`: what the copy is called), apart from the parts a file kind may not hold (`strict` false).
void checkDressedSheet(EditWindow &e, int sheet, const QString &name, bool strict)
{
    crunch::EditSession *s = e.win.w.session();
    const QVector<CondRule> rules = s->condRules(sheet);
    QCOMPARE(rules.size(), 2);
    const CondRule *big = nullptr, *own = nullptr;
    for (const CondRule &r : rules) (r.type == CondRule::Type::CellIs ? big : own) = &r;
    QVERIFY(big && own);
    const DifferentialFormat look = s->condLookOf(*big);
    QVERIFY2(look.bold.value_or(false), qPrintable(QStringLiteral("dxf %1 italic %2 rgb %3 kind %4 sheet %5 own %6").arg(big->dxf).arg(look.italic.value_or(false)).arg(look.fontColor.rgb).arg(int(look.fontColor.kind)).arg(sheet).arg(own->dxf)));
    QCOMPARE(look.fontColor.rgb, quint32(0xFF0000));
    QVERIFY2(own->formula1.contains(QStringLiteral("'") + name + QStringLiteral("'!$A$1")) || own->formula1.contains(name + QStringLiteral("!$A$1")), qPrintable(own->formula1));
    QCOMPARE(s->validationsOf(sheet).size(), 1);
    QCOMPARE(s->validationsOf(sheet).first().formula2, QStringLiteral("10"));
    const NoteInfo *note = s->anchors().noteAt(sheet, 1, 0);
    QVERIFY(note);
    QCOMPARE(note->text, QStringLiteral("check this"));
    QCOMPARE(s->anchors().links(sheet).size(), size_t(1));
    QCOMPARE(s->anchors().links(sheet).front().target, QStringLiteral("https://example.org/"));
    QCOMPARE(s->pages().sheet(sheet).orientation, PageOrientation::Landscape);
    QCOMPARE(s->pages().sheet(sheet).scale, 80);
    QCOMPARE(s->pages().sheet(sheet).printArea.size(), 1);
    QCOMPARE(e.win.w.calculation()->sheet(sheet).tabColor.rgb, quint32(0x336699));
    if (!strict) return;
    bool local = false, far = false;
    for (int id = 0; id < s->names().slots(); ++id) {
        const crunch::NameEntry &n = s->names().at(id);
        if (!n.alive || n.scope != sheet) continue;
        if (n.name == QLatin1String("Local")) {
            local = true;
            QVERIFY2(s->nameTextOf(id).contains(name), qPrintable(s->nameTextOf(id)));
        }
        far = far || n.name == QLatin1String("Faraway");
    }
    QVERIFY(local);
    QVERIFY(!far);
}

// A workbook of two sheets and a look:
//   Data:  A1 = 5 (bold, green fill), B1 = A1*2, C1 = Other!A1+1, D1 = Data!A1+1, A2 = "text", A3:B3 merged; column B is wide; 
//   Other: A1 = 100; with `withName` a third sheet has A1 = Total, a name of the workbook for Other!A1
QByteArray dataBook(bool withName = false, const QString &moreNames = QString())
{
    const QString fonts = QStringLiteral("<fonts count=\"2\"><font><sz val=\"11\"/><name val=\"Calibri\"/></font><font><b/><sz val=\"11\"/><name val=\"Calibri\"/></font></fonts>"
                                         "<fills count=\"3\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill>"
                                         "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FF00FF00\"/></patternFill></fill></fills>"
                                         "<borders count=\"1\"><border><left/><right/><top/><bottom/><diagonal/></border></borders>"
                                         "<cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles>");
    const QByteArray styles = stylesXml(QString(), QStringLiteral("<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/><xf numFmtId=\"0\" fontId=\"1\" fillId=\"2\" borderId=\"0\" xfId=\"0\" applyFont=\"1\" applyFill=\"1\"/>"), fonts);
    const QString a1 = QStringLiteral("<c r=\"A1\" s=\"1\"><v>5</v></c>");
    const QByteArray data = worksheet(row(1, a1 + formula(QStringLiteral("B1"), QStringLiteral("A1*2")) + formula(QStringLiteral("C1"), QStringLiteral("Other!A1+1")) + formula(QStringLiteral("D1"), QStringLiteral("Data!A1+1")))
                                         + row(2, QStringLiteral("<c r=\"A2\" t=\"inlineStr\"><is><t>text</t></is></c>")) + row(3, cell(QStringLiteral("A3"), QStringLiteral("1"))),
                                      QStringLiteral("<mergeCells count=\"1\"><mergeCell ref=\"A3:B3\"/></mergeCells>"), QStringLiteral("<cols><col min=\"2\" max=\"2\" width=\"30\" customWidth=\"1\"/></cols>"));
    const QByteArray other = worksheet(row(1, cell(QStringLiteral("A1"), QStringLiteral("100"))));
    const QByteArray third = worksheet(row(1, formula(QStringLiteral("A1"), QStringLiteral("Total"))));
    return withName ? buildXlsx({data, other, third}, QByteArray(), QString(), QString(), styles, QStringList({QStringLiteral("Data"), QStringLiteral("Other"), QStringLiteral("Third")}),
                                QStringLiteral("<definedName name=\"Total\">Other!$A$1</definedName>") + moreNames)
                    : buildXlsx({data, other}, QByteArray(), QString(), QString(), styles, QStringList({QStringLiteral("Data"), QStringLiteral("Other")}), moreNames);
}


// One sheet that is shown in its own way: no gridlines or headings or zeros, reading right to left, zoomed, with the first two rows and the first column held, and its own default sizes. The
// second sheet has nothing.
QByteArray viewBook()
{
    const QString head = QStringLiteral("<sheetViews><sheetView showGridLines=\"0\" showRowColHeaders=\"0\" showZeros=\"0\" rightToLeft=\"1\" zoomScale=\"150\" zoomScaleNormal=\"150\" workbookViewId=\"0\">"
                                        "<pane xSplit=\"1\" ySplit=\"2\" topLeftCell=\"B3\" activePane=\"bottomRight\" state=\"frozen\"/><selection pane=\"bottomRight\" activeCell=\"C4\" sqref=\"C4\"/></sheetView></sheetViews>"
                                        "<sheetFormatPr baseColWidth=\"8\" defaultColWidth=\"12\" defaultRowHeight=\"21\" customHeight=\"1\"/>");
    const QByteArray one = worksheet(row(1, cell(QStringLiteral("A1"), QStringLiteral("5"))) + row(4, cell(QStringLiteral("B4"), QStringLiteral("0"))), QString(), head);
    return buildXlsx({one, worksheet(QString())}, QByteArray(), QString(), QString(), QByteArray(), QStringList({QStringLiteral("Shown"), QStringLiteral("Empty")}));
}

// Three looks: a diagonal line going up (A1), one going down (A2), and a green fill (A3).
QByteArray lookBook()
{
    const QString fonts = QStringLiteral("<fonts count=\"1\"><font><sz val=\"11\"/><name val=\"Calibri\"/></font></fonts>"
                                         "<fills count=\"3\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill>"
                                         "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FF00FF00\"/></patternFill></fill></fills>"
                                         "<borders count=\"3\"><border><left/><right/><top/><bottom/><diagonal/></border>"
                                         "<border diagonalUp=\"1\"><left/><right/><top/><bottom/><diagonal style=\"thin\"><color rgb=\"FF000000\"/></diagonal></border>"
                                         "<border diagonalDown=\"1\"><left/><right/><top/><bottom/><diagonal style=\"thin\"><color rgb=\"FF000000\"/></diagonal></border></borders>"
                                         "<cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles>");
    const QByteArray styles = stylesXml(QString(), QStringLiteral("<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/>"
                                                                  "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"1\" xfId=\"0\" applyBorder=\"1\"/>"
                                                                  "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"2\" xfId=\"0\" applyBorder=\"1\"/>"
                                                                  "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"2\" borderId=\"0\" xfId=\"0\" applyFill=\"1\"/>"), fonts);
    auto styled = [](const QString &ref, int xf) { return QStringLiteral("<c r=\"%1\" s=\"%2\"><v>1</v></c>").arg(ref).arg(xf); };
    return buildXlsx({worksheet(row(1, styled(QStringLiteral("A1"), 1)) + row(2, styled(QStringLiteral("A2"), 2)) + row(3, styled(QStringLiteral("A3"), 3)))}, QByteArray(), QString(), QString(), styles,
                     QStringList({QStringLiteral("Looks")}));
}

// A sheet that reads a third workbook (a link its file has no part for: the stored result is what it shows), one with "[" inside a text, and one that reads another sheet.
QByteArray thirdBook()
{
    const QByteArray one = worksheet(row(1, cell(QStringLiteral("A1"), QStringLiteral("5")) + QStringLiteral("<c r=\"B1\"><f>[1]Elsewhere!A1+1</f><v>7</v></c>")
                                                + QStringLiteral("<c r=\"C1\" t=\"str\"><f>\"a[b]\"&amp;A1</f><v>a[b]5</v></c>") + formula(QStringLiteral("D1"), QStringLiteral("Other!A1+1"))));
    const QByteArray other = worksheet(row(1, cell(QStringLiteral("A1"), QStringLiteral("100"))));
    return buildXlsx({one, other}, QByteArray(), QString(), QString(), QByteArray(), QStringList({QStringLiteral("Mixed"), QStringLiteral("Other")}));
}

} // namespace

class CrunchSheetsTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() { jp::initCore(); }

    // A sheet inserted is before the one named (or last), has the next name, is empty, and can be typed into; Undo takes it away, Redo brings it back with its place, and the other sheets keep
    // their places throughout.
    void aSheetIsInsertedAndUndone()
    {
        EditWindow e;
        QVERIFY(e.open(sheetsBook()));
        crunch::EditSession *s = e.win.w.session();
        QSignalSpy changed(s, &crunch::EditSession::sheetsChanged);
        QCOMPARE(s->sheetOrder(), QVector<int>({0, 1, 2}));
        int made = -1;
        QVERIFY(s->insertSheet(1, QString(), &made).ok);
        QCOMPARE(made, 3);
        QCOMPARE(s->sheetOrder(), QVector<int>({0, 3, 1, 2}));
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Insert Sheet"));
        QCOMPARE(e.win.w.calculation()->sheetCount(), 4);
        QCOMPARE(e.win.w.loaded()->book->info().sheets[3].name, QStringLiteral("Sheet4"));
        QVERIFY(changed.count() >= 1);
        QVERIFY(s->canEditCell(3, 0, 0));
        QVERIFY(s->type(3, 0, 0, QStringLiteral("5")).ok);
        QVERIFY(s->type(0, 4, 0, QStringLiteral("=Sheet4!A1*2")).ok);
        QVERIFY(e.settle());
        QCOMPARE(valueOf(e, 0, QStringLiteral("A5")), QStringLiteral("n:10"));
        // Undo the entries and the sheet
        e.win.w.undoStack()->undo();
        e.win.w.undoStack()->undo();
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        QCOMPARE(s->sheetOrder(), QVector<int>({0, 1, 2}));
        QCOMPARE(e.win.w.calculation()->sheetCount(), 3);
        QCOMPARE(e.win.w.loaded()->book->info().sheets.size(), 3);
        // a sheet at the end, then Redo
        QVERIFY(s->insertSheet(-1, QStringLiteral("Totals")).ok);
        QCOMPARE(s->sheetOrder(), QVector<int>({0, 1, 2, 3}));
        e.win.w.undoStack()->undo();
        e.win.w.undoStack()->redo();
        QCOMPARE(s->sheetOrder(), QVector<int>({0, 1, 2, 3}));
        QCOMPARE(e.win.w.loaded()->book->info().sheets[3].name, QStringLiteral("Totals"));
        // the other sheets are as they were
        QVERIFY(e.settle());
        QCOMPARE(valueOf(e, 0, QStringLiteral("B1")), QStringLiteral("n:11"));
        QCOMPARE(valueOf(e, 2, QStringLiteral("C1")), QStringLiteral("n:8"));
    }

    // The names a sheet may have, and that a name that is refused changes nothing.
    // A file whose sheets are all hidden opens with its first sheet shown: a window always has a tab to work in.
    void aFileWithEverySheetHiddenOpensWithTheFirstShown()
    {
        EditWindow e;
        const QByteArray a = worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>"));
        const QByteArray b = worksheet(QStringLiteral("<row r=\"2\"><c r=\"B2\"><v>2</v></c></row>"));
        QVERIFY(e.open(buildXlsx({a, b}, QByteArray(), QString(), QString(), QByteArray(), QStringList(), QString(), QByteArray(), QString(), QList<int>{0, 1})));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        QCOMPARE(w.shownSheets(), QVector<int>{0});
        QCOMPARE(w.activeSheet(), 0);
        QCOMPARE(w.loaded()->book->info().sheets[1].state, SheetState::Hidden);
    }

    // A hidden sheet is not gone to by a reference: the person is told, and the sheet in view stays one with a tab. A sheet that was deleted is not either.
    void hiddenAndDeletedSheetsAreNotShown()
    {
        EditWindow e;
        const QByteArray a = worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>"));
        const QByteArray b = worksheet(QStringLiteral("<row r=\"2\"><c r=\"B2\"><v>2</v></c></row>"));
        const QByteArray c = worksheet(QStringLiteral("<row r=\"3\"><c r=\"C3\"><v>3</v></c></row>"));
        QVERIFY(e.open(buildXlsx({a, b, c}, QByteArray(), QString(), QString(), QByteArray(), QStringList(), QString(), QByteArray(), QString(), QList<int>{1})));
        QVERIFY(e.settle());
        CrunchWindow &w = e.win.w;
        QVERIFY(!w.goToReference(QStringLiteral("Sheet2!B2")));
        QCOMPARE(w.activeSheet(), 0);
        QVERIFY(!e.win.told.isEmpty());
        QVERIFY(w.shownSheets().contains(w.activeSheet()));
        w.setActiveSheet(1);
        QCOMPARE(w.activeSheet(), 0);
        QVERIFY(w.session()->deleteSheet(2).ok);
        QVERIFY(e.settle());
        w.setActiveSheet(2);
        QCOMPARE(w.activeSheet(), 0);
        QVERIFY(w.goToReference(QStringLiteral("Sheet1!A1")));
    }

    void sheetNamesAreChecked()
    {
        EditWindow e;
        QVERIFY(e.open(sheetsBook()));
        crunch::EditSession *s = e.win.w.session();
        QString why;
        QVERIFY(!s->validSheetName(QString(), -1, &why) && !why.isEmpty());
        QVERIFY(!s->validSheetName(QStringLiteral("   "), -1));
        QVERIFY(!s->validSheetName(QString(32, QLatin1Char('x')), -1, &why));
        QVERIFY(s->validSheetName(QString(31, QLatin1Char('x')), -1));
        for (const char *bad : {"a:b", "a\\b", "a/b", "a?b", "a*b", "a[b", "a]b", "'quoted", "quoted'", "History", "history"}) QVERIFY2(!s->validSheetName(QString::fromLatin1(bad), -1), bad);
        QVERIFY(!s->validSheetName(QStringLiteral("sheet2"), -1, &why));   // (any case)
        QVERIFY(why.contains(QStringLiteral("Sheet2")));
        QVERIFY(s->validSheetName(QStringLiteral("sheet2"), 1));            // (its own name is no clash)
        QVERIFY(s->validSheetName(QStringLiteral("Q1 2024 (draft)"), -1));
        QVERIFY(s->validSheetName(QStringLiteral("Ünïcode 売上"), -1));
        QCOMPARE(s->newSheetName(), QStringLiteral("Sheet4"));
        QCOMPARE(s->copyName(1), QStringLiteral("Sheet2 (2)"));
        const int steps = e.win.w.undoStack()->count();
        QVERIFY(!s->renameSheet(1, QStringLiteral("Sheet3")).ok);
        QVERIFY(!s->insertSheet(-1, QStringLiteral("a:b")).ok);
        QVERIFY(s->renameSheet(1, QStringLiteral("Sheet2")).ok);   // (the same name: nothing to do)
        QCOMPARE(e.win.w.undoStack()->count(), steps);
        // a copy's name counts up
        QVERIFY(s->copySheet(1, -1, QString()).ok);
        QCOMPARE(e.win.w.loaded()->book->info().sheets[3].name, QStringLiteral("Sheet2 (2)"));
        QCOMPARE(s->copyName(3), QStringLiteral("Sheet2 (3)"));
        QCOMPARE(s->copyName(1), QStringLiteral("Sheet2 (3)"));
    }

    // Renaming: the formulas that name the sheet name the new name, the values do not change, and Undo and Redo go both ways.
    void renamingRewritesTheFormulasThatNameTheSheet()
    {
        EditWindow e;
        QVERIFY(e.open(sheetsBook()));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(e.settle());
        QVERIFY(s->renameSheet(1, QStringLiteral("Data 2024")).ok);
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Rename Sheet"));
        QCOMPARE(textOf(e, 0, QStringLiteral("B1")), QStringLiteral("='Data 2024'!A1+1"));
        QCOMPARE(textOf(e, 0, QStringLiteral("C1")), QStringLiteral("=SUM('Data 2024'!A1:A2)"));
        QCOMPARE(textOf(e, 1, QStringLiteral("A2")), QStringLiteral("=Sheet1!A1*2"));
        QCOMPARE(valueOf(e, 0, QStringLiteral("B1")), QStringLiteral("n:11"));
        QCOMPARE(valueOf(e, 0, QStringLiteral("C1")), QStringLiteral("n:12"));
        QCOMPARE(e.win.w.loaded()->book->info().sheets[1].name, QStringLiteral("Data 2024"));
        QCOMPARE(e.win.w.loaded()->book->info().sheets[1].fileName, QStringLiteral("Sheet2"));
        // a formula typed names it as it is called now, and what is changed in it is read by the formulas
        QVERIFY(s->type(2, 2, 0, QStringLiteral("='Data 2024'!A1*3")).ok);
        QVERIFY(s->type(1, 0, 0, QStringLiteral("20")).ok);
        QVERIFY(e.settle());
        QCOMPARE(valueOf(e, 2, QStringLiteral("A3")), QStringLiteral("n:60"));
        QCOMPARE(valueOf(e, 0, QStringLiteral("B1")), QStringLiteral("n:21"));
        // Undo
        e.win.w.undoStack()->undo();
        e.win.w.undoStack()->undo();
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        QCOMPARE(textOf(e, 0, QStringLiteral("B1")), QStringLiteral("=Sheet2!A1+1"));
        QCOMPARE(e.win.w.loaded()->book->info().sheets[1].name, QStringLiteral("Sheet2"));
        QCOMPARE(valueOf(e, 0, QStringLiteral("B1")), QStringLiteral("n:11"));
        // Redo gives the new name again
        e.win.w.undoStack()->redo();
        QVERIFY(e.settle());
        QCOMPARE(textOf(e, 0, QStringLiteral("B1")), QStringLiteral("='Data 2024'!A1+1"));
        QCOMPARE(valueOf(e, 0, QStringLiteral("C1")), QStringLiteral("n:12"));
    }

    // Deleting: the formulas that read the sheet have #REF! (and so the error), the sheet keeps its place for Undo, the last sheet that is shown can't be deleted, and Undo gives it back with
    // everything it read.
    void deletingMakesRefsAndUndoGivesItBack()
    {
        EditWindow e;
        QVERIFY(e.open(sheetsBook()));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(e.settle());
        QVERIFY(s->sheetHasCells(1));
        QVERIFY(s->deleteSheet(1).ok);
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Delete Sheet"));
        QCOMPARE(s->sheetOrder(), QVector<int>({0, 2}));
        QCOMPARE(textOf(e, 0, QStringLiteral("B1")), QStringLiteral("=#REF!+1"));
        QCOMPARE(textOf(e, 0, QStringLiteral("C1")), QStringLiteral("=SUM(#REF!)"));
        QVERIFY(valueOf(e, 0, QStringLiteral("B1")).startsWith(QLatin1String("e:")));
        QCOMPARE(valueOf(e, 2, QStringLiteral("C1")), QStringLiteral("n:8"));   // (the third sheet keeps its place)
        QVERIFY(!s->canEditSheet(1));
        QVERIFY(!s->type(1, 0, 0, QStringLiteral("1")).ok);
        QCOMPARE(e.win.w.calculation()->sheetCount(), 3);
        // the name is free again
        QVERIFY(s->renameSheet(2, QStringLiteral("Sheet2")).ok);
        e.win.w.undoStack()->undo();
        // Undo
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        QCOMPARE(s->sheetOrder(), QVector<int>({0, 1, 2}));
        QCOMPARE(textOf(e, 0, QStringLiteral("B1")), QStringLiteral("=Sheet2!A1+1"));
        QCOMPARE(valueOf(e, 0, QStringLiteral("B1")), QStringLiteral("n:11"));
        QCOMPARE(valueOf(e, 0, QStringLiteral("C1")), QStringLiteral("n:12"));
        QVERIFY(s->canEditSheet(1));
        // Redo
        e.win.w.undoStack()->redo();
        QVERIFY(e.settle());
        QCOMPARE(textOf(e, 0, QStringLiteral("B1")), QStringLiteral("=#REF!+1"));
        // down to one sheet that is shown: the last can't go
        e.win.w.undoStack()->undo();
        QVERIFY(s->deleteSheet(1).ok);
        QVERIFY(s->deleteSheet(2).ok);
        const int steps = e.win.w.undoStack()->count();
        const auto last = s->deleteSheet(0);
        QVERIFY(!last.ok);
        QVERIFY(last.problem.contains(QStringLiteral("at least one")));
        QCOMPARE(e.win.w.undoStack()->count(), steps);
        QVERIFY(!s->setSheetHidden(0, true).ok);
    }

    void aSheetIsMovedHiddenAndColored()
    {
        EditWindow e;
        QVERIFY(e.open(sheetsBook()));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->moveSheet(0, -1).ok);
        QCOMPARE(s->sheetOrder(), QVector<int>({1, 2, 0}));
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Move Sheet"));
        const int steps = e.win.w.undoStack()->count();
        QVERIFY(s->moveSheet(0, -1).ok);                       // (already last: no step)
        QVERIFY(s->moveSheet(1, 2).ok);                        // (already before it: no step)
        QCOMPARE(e.win.w.undoStack()->count(), steps);
        QVERIFY(s->moveSheet(2, 1).ok);
        e.win.w.undoStack()->undo();
        QVERIFY(s->moveSheet(0, 1).ok);
        QCOMPARE(s->sheetOrder(), QVector<int>({0, 1, 2}));
        e.win.w.undoStack()->undo();
        e.win.w.undoStack()->undo();
        QCOMPARE(s->sheetOrder(), QVector<int>({0, 1, 2}));
        // hidden: the sheet stays in the order and its place; it can be shown again
        QVERIFY(s->setSheetHidden(1, true).ok);
        QCOMPARE(e.win.w.loaded()->book->info().sheets[1].state, SheetState::Hidden);
        QCOMPARE(s->sheetOrder(), QVector<int>({0, 1, 2}));
        QVERIFY(s->setSheetHidden(1, false).ok);
        QCOMPARE(e.win.w.loaded()->book->info().sheets[1].state, SheetState::Visible);
        e.win.w.undoStack()->undo();
        QCOMPARE(e.win.w.loaded()->book->info().sheets[1].state, SheetState::Hidden);
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Hide Sheet"));
        // a color
        QVERIFY(s->setTabColor(2, ColorSpec::fromRgb(0xC00000)).ok);
        QVERIFY(e.win.w.calculation()->sheet(2).tabColor == ColorSpec::fromRgb(0xC00000));
        e.win.w.undoStack()->undo();
        QVERIFY(!e.win.w.calculation()->sheet(2).tabColor.isSet());
        QVERIFY(s->setTabColor(2, ColorSpec()).ok);   // (none to none: no step)
    }

    // A copy: the cells, the formulas (that read the sheet they are on, and the sheets they named), put where asked; the copy is its own sheet, and Undo takes it away.
    void aSheetIsCopied()
    {
        EditWindow e;
        QVERIFY(e.open(sheetsBook()));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(e.settle());
        int made = -1;
        QVERIFY(s->copySheet(1, 2, QStringLiteral("Copy of two"), &made).ok);
        QCOMPARE(made, 3);
        QCOMPARE(s->sheetOrder(), QVector<int>({0, 1, 3, 2}));
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Copy Sheet"));
        QVERIFY(e.settle());
        QCOMPARE(valueOf(e, 3, QStringLiteral("A1")), QStringLiteral("n:10"));
        QCOMPARE(valueOf(e, 3, QStringLiteral("A2")), QStringLiteral("n:2"));
        QCOMPARE(textOf(e, 3, QStringLiteral("A2")), QStringLiteral("=Sheet1!A1*2"));
        QVERIFY(s->type(3, 0, 0, QStringLiteral("99")).ok);
        QVERIFY(e.settle());
        QCOMPARE(valueOf(e, 1, QStringLiteral("A1")), QStringLiteral("n:10"));
        QCOMPARE(valueOf(e, 0, QStringLiteral("B1")), QStringLiteral("n:11"));
        e.win.w.undoStack()->undo();
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.calculation()->sheetCount(), 3);
        QCOMPARE(s->sheetOrder(), QVector<int>({0, 1, 2}));
        QVERIFY(!s->copySheet(7, -1, QString()).ok);
    }

    // A sheet copied to ANOTHER open workbook (the first is only read): its cells, looks, merges, and sizes; a formula that reads another sheet of the first workbook is a link to its file, one that
    // reads the copied sheet stays on it (also when it names the sheet), and the whole is one step of Undo in the second workbook only. Saved and opened again by the app's own paths.
    void aSheetIsCopiedToAnotherOpenWorkbook()
    {
        EditWindow src, dst;
        QVERIFY(src.open(dataBook()));
        QVERIFY(dst.open(dataBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        crunch::EditSession *to = dst.win.w.session();
        const int sheetsBefore = dst.win.w.calculation()->sheetCount();
        copyToOther(src, dst, 0);
        QVERIFY2(src.win.told.size() == 1 && src.win.told.last().contains(QStringLiteral("become links")), qPrintable(src.win.told.join(QLatin1Char('|'))));
        QVERIFY(dst.settle());
        QCOMPARE(dst.win.w.calculation()->sheetCount(), sheetsBefore + 1);
        const int made = sheetsBefore;
        QCOMPARE(dst.win.w.loaded()->book->info().sheets[made].name, QStringLiteral("Data (2)"));
        QCOMPARE(valueOf(dst, made, QStringLiteral("A1")), QStringLiteral("n:5"));
        QCOMPARE(valueOf(dst, made, QStringLiteral("B1")), QStringLiteral("n:10"));     // (reads the copy's own A1)
        QCOMPARE(valueOf(dst, made, QStringLiteral("D1")), QStringLiteral("n:6"));      // (names its own sheet, whose name changed here: stays on the copy)
        QCOMPARE(textOf(dst, made, QStringLiteral("D1")), QStringLiteral("='Data (2)'!A1+1"));
        QCOMPARE(textOf(dst, made, QStringLiteral("C1")), QStringLiteral("=[1]Other!A1+1"));   // (reads another sheet of the first workbook: a link to its file)
        QTRY_COMPARE(valueOf(dst, made, QStringLiteral("C1")), QStringLiteral("n:101"));
        QCOMPARE(textOf(dst, made, QStringLiteral("A2")), QStringLiteral("text"));
        // the look came: the font and the fill the cell had, as formats of the second workbook
        {
            const Styles &was = src.win.w.loaded()->book->styles();
            const Calculation::CellContent s1 = src.win.w.calculation()->content(0, 0, 0);
            QVERIFY2(was.font(was.format(s1.style).font).bold, "the fixture has the look");
        }
        const Styles &styles = dst.win.w.loaded()->book->styles();
        const Calculation::CellContent a1 = dst.win.w.calculation()->content(made, 0, 0);
        QVERIFY(styles.font(styles.format(a1.style).font).bold);
        QCOMPARE(styles.resolve(styles.fill(styles.format(a1.style).fill).fg, 0), quint32(0x00FF00));
        QCOMPARE(dst.win.w.calculation()->mergesOf(made).size(), 1);
        QCOMPARE(dst.win.w.calculation()->mergesOf(made).first().col2, quint32(1));
        QVERIFY(dst.win.w.calculation()->columnRuns(made, 1, 1).front().customWidth);
        // the first workbook is as it was; the second has one step to undo
        QCOMPARE(src.win.w.calculation()->sheetCount(), 2);
        QCOMPARE(src.win.w.undoStack()->count(), 0);
        QCOMPARE(dst.win.w.undoStack()->undoText(), QStringLiteral("Copy Sheet to Another Workbook"));
        // Undo takes the sheet away
        dst.win.w.undoStack()->undo();
        QVERIFY(dst.settle());
        QCOMPARE(dst.win.w.calculation()->sheetCount(), sheetsBefore);
        QCOMPARE(to->sheetOrder().size(), sheetsBefore);
        dst.win.w.undoStack()->redo();
        QVERIFY(dst.settle());
        QCOMPARE(valueOf(dst, made, QStringLiteral("B1")), QStringLiteral("n:10"));
        // saved and opened again: the link has its part, naming the first file, and the sheet is in the file
        QVERIFY2(saveNow(dst), qPrintable(dst.win.told.join(QLatin1Char('|'))));
        Saved f;
        QVERIFY(f.open(dst.path));
        QCOMPARE(f.names().last(), QStringLiteral("Data (2)"));
        QCOMPARE(f.formula(made, QStringLiteral("C1")), QStringLiteral("[1]Other!A1+1"));
        QCOMPARE(f.formula(made, QStringLiteral("D1")), QStringLiteral("'Data (2)'!A1+1"));
        QFile file(dst.path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(file.readAll(), parts));
        QVERIFY(parts.contains(QStringLiteral("xl/externalLinks/externalLink1.xml")));
        QVERIFY2(QString::fromUtf8(parts.value(QStringLiteral("xl/externalLinks/_rels/externalLink1.xml.rels"))).contains(QFileInfo(src.path).fileName()), "the link names the first file");
        // (the part names the sheet the formulas read: a part with no sheet names is not one a spreadsheet program opens)
        QVERIFY2(QString::fromUtf8(parts.value(QStringLiteral("xl/externalLinks/externalLink1.xml"))).contains(QStringLiteral("<sheetName val=\"Other\"/>")), "the link part names the sheet");
        QVERIFY2(QString::fromUtf8(parts.value(QStringLiteral("xl/externalLinks/externalLink1.xml"))).contains(QStringLiteral("<v>100</v>")), "the link holds the value it read");
    }

    // What a sheet holds besides its cells goes with it: rules of conditional formatting (their looks are the second workbook's, their formulas name the copy), rules for what can be entered, notes,
    // links, the print setup, the tab color, and the names of the sheet; what reads other sheets stays behind and is told. One step of Undo there, and the first workbook is not changed. Saved by
    // the app as an .xlsx and as an .ods, and opened again.
    void aSheetKeepsItsRulesNotesNamesAndPrintSetupInAnotherWorkbook()
    {
        EditWindow src, dst;
        QVERIFY(src.open(dataBook()));
        QVERIFY(dst.open(dataBook()));
        dressDataSheet(src);
        QVERIFY(dst.settle());
        const int srcSteps = src.win.w.undoStack()->index();
        const int dstSteps = dst.win.w.undoStack()->index();
        src.win.told.clear();
        copyToOther(src, dst, 0);
        QVERIFY(dst.settle());
        const int made = 2;
        QCOMPARE(dst.win.w.loaded()->book->info().sheets[made].name, QStringLiteral("Data (2)"));
        const QString told = src.win.told.join(QLatin1Char('|'));
        QVERIFY2(told.contains(QStringLiteral("rules of conditional formatting that read other sheets, names, or tables"), Qt::CaseInsensitive), qPrintable(told));
        QVERIFY2(told.contains(QStringLiteral("names that belong to the sheet alone and read other sheets or names"), Qt::CaseInsensitive), qPrintable(told));
        QVERIFY2(!told.contains(QStringLiteral("page setup")) && !told.contains(QStringLiteral("notes")), qPrintable(told));
        QCOMPARE(src.win.w.undoStack()->index(), srcSteps);
        QCOMPARE(dst.win.w.undoStack()->index(), dstSteps + 1);
        checkDressedSheet(dst, made, QStringLiteral("Data (2)"), true);
        // Undo takes all of it away, Redo gives it back
        dst.win.w.undoStack()->undo();
        QVERIFY(dst.settle());
        QCOMPARE(dst.win.w.calculation()->sheetCount(), 2);
        QCOMPARE(dst.win.w.undoStack()->index(), dstSteps);
        dst.win.w.undoStack()->redo();
        QVERIFY(dst.settle());
        checkDressedSheet(dst, made, QStringLiteral("Data (2)"), true);
        // saved as an .xlsx by the app, and opened again
        QVERIFY2(saveNow(dst), qPrintable(dst.win.told.join(QLatin1Char('|'))));
        keepFile(dst.path, QStringLiteral("sheet-copy.xlsx"));
        {
            QFile f(dst.path);
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QByteArray bytes = f.readAll();
            EditWindow again;
            QVERIFY(again.open(bytes));
            QVERIFY(again.settle());
            checkDressedSheet(again, made, QStringLiteral("Data (2)"), true);
        }
        // and as an .ods copy
        const QString ods = QFileInfo(dst.path).absolutePath() + QStringLiteral("/copy.ods");
        QSignalSpy copied(&dst.win.w, &CrunchWindow::copyExported);
        dst.win.w.setSavePicker([&](const QString &, const QString &) { return ods; });
        QVERIFY(dst.win.w.saveCopy());
        QVERIFY(copied.count() > 0 || copied.wait(60000));
        QVERIFY(copied.first().at(1).toBool());
        {
            QFile f(ods);
            QVERIFY(f.open(QIODevice::ReadOnly));
            EditWindow again;
            QVERIFY(again.open(f.readAll(), QStringLiteral("copy.ods")));
            QVERIFY(again.settle());
            checkDressedSheet(again, made, QStringLiteral("Data (2)"), false);
        }
    }

    // A filter that hides rows goes with the sheet: the copy has the filter, and hides the same rows (also after the copy is saved and opened again).
    void aFilterGoesWithTheSheetAndHidesTheSameRows()
    {
        EditWindow src, dst;
        QVERIFY(src.open(dataBook()));
        QVERIFY(dst.open(dataBook()));
        AutoFilter f;
        f.ref = rangeOf(QStringLiteral("A1:A3"));
        FilterColumn c;
        c.kind = FilterColumn::Kind::Values;
        c.column = 0;
        c.values = QStringList{QStringLiteral("text")};
        f.columns.append(c);
        QVERIFY(src.win.w.session()->setFilter(0, f, QStringLiteral("Filtering")).ok);
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        auto hidden = [](EditWindow &e, int sheet, quint32 row) {
            for (const RowSpec &spec : e.win.w.session()->calculation()->rowSpecsIn(sheet, row, row))
                if (spec.row == row) return spec.hidden;
            return false;
        };
        QVERIFY(hidden(src, 0, 2));
        QVERIFY(!hidden(src, 0, 1));
        src.win.told.clear();
        copyToOther(src, dst, 0);
        QVERIFY(dst.settle());
        QVERIFY2(!src.win.told.join(QLatin1Char('|')).contains(QStringLiteral("filter")), qPrintable(src.win.told.join(QLatin1Char('|'))));
        QVERIFY(dst.win.w.calculation()->autoFilterOf(2).valid());
        QCOMPARE(dst.win.w.calculation()->autoFilterOf(2).columns.size(), 1);
        QVERIFY(hidden(dst, 2, 2));
        QVERIFY(!hidden(dst, 2, 1));
        QVERIFY2(saveNow(dst), qPrintable(dst.win.told.join(QLatin1Char('|'))));
        QFile file(dst.path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        EditWindow again;
        const QByteArray saved = file.readAll();
        QVERIFY(again.open(saved));
        QVERIFY(again.settle());
        QVERIFY(again.win.w.calculation()->autoFilterOf(2).valid());
        QVERIFY(hidden(again, 2, 2));
        QVERIFY(!hidden(again, 2, 1));
    }

    // The looks of the rules come as the colors they show when the two workbooks have other themes (the same as for the cells), and as they are when the themes are the same.
    void theLooksOfRulesFollowTheThemeOfTheWorkbookTheyGoTo()
    {
        EditWindow src, dst;
        QVERIFY(src.open(dataBook()));
        QVERIFY(dst.open(dataBook()));
        CondRule r;
        r.type = CondRule::Type::CellIs;
        r.op = CondRule::Operator::GreaterThan;
        r.formula1 = QStringLiteral("3");
        r.ranges.append(rangeOf(QStringLiteral("A1")));
        DifferentialFormat themed;
        themed.fontColor.kind = ColorSpec::Kind::Theme;
        themed.fontColor.index = 4;
        QVERIFY(src.win.w.session()->addCondRule(0, r, themed).ok);
        CondRule scale;
        scale.type = CondRule::Type::ColorScale;
        scale.ranges.append(rangeOf(QStringLiteral("B1:B3")));
        for (const CondValue::Type t : {CondValue::Type::Min, CondValue::Type::Max}) {
            CondValue v;
            v.type = t;
            scale.values.append(v);
            ColorSpec c;
            c.kind = ColorSpec::Kind::Theme;
            c.index = 5;
            scale.colors.append(c);
        }
        QVERIFY(src.win.w.session()->addCondRule(0, scale, DifferentialFormat()).ok);
        QVERIFY(src.settle());
        auto scaleOf = [](const QVector<CondRule> &rules) {
            for (const CondRule &x : rules)
                if (x.type == CondRule::Type::ColorScale) return x;
            return CondRule();
        };
        crunch::EditSession::SheetExport data = src.win.w.session()->exportSheet(0, src.path);
        QVERIFY(data.ok);
        QCOMPARE(data.condLooks.size(), size_t(2));
        QCOMPARE(data.condLooks[1].fontColor.kind, ColorSpec::Kind::Theme);
        QCOMPARE(data.condLooksResolved[1].fontColor.kind, ColorSpec::Kind::Rgb);
        data.themeKey = QStringLiteral("another theme");   // (the second workbook's theme is not this one)
        QVERIFY(dst.win.w.session()->importSheet(data, -1, QString()).ok);
        QVERIFY(dst.settle());
        const QVector<CondRule> got = dst.win.w.session()->condRules(2);
        QCOMPARE(got.size(), 2);
        QCOMPARE(scaleOf(got).colors.size(), 2);
        QCOMPARE(scaleOf(got).colors[0].kind, ColorSpec::Kind::Rgb);
        const DifferentialFormat look = dst.win.w.session()->condLookOf(got.last().type == CondRule::Type::CellIs ? got.last() : got.first());
        QCOMPARE(look.fontColor.kind, ColorSpec::Kind::Rgb);
        QCOMPARE(look.fontColor.rgb, data.condLooksResolved[1].fontColor.rgb);
        data.themeKey = crunch::themeKeyOf(dst.win.w.loaded()->book->styles());
        QVERIFY(dst.win.w.session()->importSheet(data, -1, QString()).ok);
        QVERIFY(dst.settle());
        const QVector<CondRule> same = dst.win.w.session()->condRules(3);
        QCOMPARE(scaleOf(same).colors[0].kind, ColorSpec::Kind::Theme);
        QCOMPARE(dst.win.w.session()->condLookOf(same.last().type == CondRule::Type::CellIs ? same.last() : same.first()).fontColor.kind, ColorSpec::Kind::Theme);
    }

    // What can't be carried is refused in words and nothing changes (a workbook that was never saved, dates counted from another year, a sheet past the cap); moving to another workbook is not done
    // yet.
    void copyingToAnotherWorkbookRefusesWhatItCannotCarry()
    {
        EditWindow src, dst;
        QVERIFY(src.open(dataBook()));
        QVERIFY(dst.open(sheetsBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        const int steps = dst.win.w.undoStack()->count();
        // changes not saved are no reason to refuse (the links name the file; see aSourceWithUnsavedChangesIsCopiedWithLinksToItsSavedFile)
        QVERIFY(src.win.w.session()->type(0, 5, 0, QStringLiteral("9")).ok);
        QVERIFY(src.settle());
        src.win.told.clear();
        copyToOther(src, dst, 0);
        QVERIFY2(!src.win.told.isEmpty() && src.win.told.last().contains(QStringLiteral("to keep these values")), qPrintable(src.win.told.join(QLatin1Char('|'))));
        QCOMPARE(dst.win.w.calculation()->sheetCount(), 4);
        dst.win.w.undoStack()->undo();
        QVERIFY(dst.settle());
        QCOMPARE(dst.win.w.undoStack()->index(), steps);
        QCOMPARE(dst.win.w.calculation()->sheetCount(), 3);
        // (a sheet that reads no other sheet is copied from it all the same)
        {
            const crunch::EditSession::SheetExport own = src.win.w.session()->exportSheet(1, src.path);
            QVERIFY(own.ok);
            QVERIFY(!own.readsOtherSheets);
            QVERIFY(dst.win.w.session()->checkImport(own).ok);
        }
        // a workbook that was never saved has no file to link to
        EditWindow blank;
        QVERIFY(blank.openBlank());
        QVERIFY(blank.settle());
        QVERIFY(blank.win.w.session()->insertSheet(-1, QString()).ok);
        QVERIFY(blank.win.w.session()->type(0, 0, 0, QStringLiteral("=Sheet2!A1")).ok);
        const crunch::EditSession::SheetExport unsaved = blank.win.w.session()->exportSheet(0, QString());
        QVERIFY(unsaved.ok && unsaved.readsOtherSheets);
        const crunch::EditSession::Outcome refused = dst.win.w.session()->checkImport(unsaved);
        QVERIFY(!refused.ok && refused.problem.contains(QStringLiteral("Save")));
        QVERIFY(!dst.win.w.session()->importSheet(unsaved, -1, QString()).ok);
        QCOMPARE(dst.win.w.calculation()->sheetCount(), 3);
        // dates counted from another year
        EditWindow old;
        QVERIFY(old.open(buildXlsx({worksheet(row(1, cell(QStringLiteral("A1"), QStringLiteral("1"))))}, QByteArray(), QStringLiteral("date1904=\"1\""))));
        QVERIFY(old.settle());
        const crunch::EditSession::Outcome years = dst.win.w.session()->checkImport(old.win.w.session()->exportSheet(0, old.path));
        QVERIFY2(!years.ok && years.problem.contains(QStringLiteral("1904")), qPrintable(years.problem));
        // more cells than the cap
        struct Cap {
            Cap() { crunch::EditSession::setTransferCapForTest(3); }
            ~Cap() { crunch::EditSession::setTransferCapForTest(0); }
        } cap;
        const crunch::EditSession::SheetExport big = src.win.w.session()->exportSheet(0, src.path);
        QVERIFY2(!big.ok && big.problem.contains(QStringLiteral("more cells")), qPrintable(big.problem));
        // a move is a copy there and a deletion here (the cap is back)
        crunch::EditSession::setTransferCapForTest(0);
        src.win.w.undoStack()->undo();
        QVERIFY(src.settle());
        src.win.told.clear();
        src.win.w.setMoveCopyAsker([&](CrunchWindow::MoveCopyRequest *r) {
            r->copy = false;
            r->toBook = &dst.win.w;
            return true;
        });
        src.win.w.sheetTabs()->selectOnly(0);
        src.win.w.setActiveSheet(0);
        src.win.w.act(QStringLiteral("sheet.moveCopy"))->trigger();
        QVERIFY(dst.settle());
        QCOMPARE(dst.win.w.calculation()->sheetCount(), 4);
        QVERIFY(src.win.w.loaded()->book->info().sheets[0].deleted);
    }

    // Move Sheet to another workbook: the sheet is put in there as one step of Undo, and taken out here as one step of Undo here; each Undo undoes only its own workbook's step. A move that would leave
    // this workbook with no sheet that is shown is refused, with nothing done.
    void aSheetIsMovedToAnotherWorkbookInOneStepEach()
    {
        EditWindow src, dst;
        QVERIFY(src.open(dataBook()));
        QVERIFY(dst.open(sheetsBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        const int srcSteps = src.win.w.undoStack()->index(), dstSteps = dst.win.w.undoStack()->index();
        auto move = [&](int sheet, EditWindow &to) {
            src.win.w.setMoveCopyAsker([&](CrunchWindow::MoveCopyRequest *r) {
                r->copy = false;
                r->before = -1;
                r->toBook = &to.win.w;
                return true;
            });
            src.win.w.sheetTabs()->selectOnly(sheet);
            src.win.w.setActiveSheet(sheet);
            src.win.w.act(QStringLiteral("sheet.moveCopy"))->trigger();
        };
        move(1, dst);   // (Other: a value, no formula that reads another sheet)
        QVERIFY(dst.settle());
        QVERIFY(src.settle());
        QCOMPARE(dst.win.w.calculation()->sheetCount(), 4);
        QCOMPARE(dst.win.w.loaded()->book->info().sheets[3].name, QStringLiteral("Other"));
        QCOMPARE(valueOf(dst, 3, QStringLiteral("A1")), QStringLiteral("n:100"));
        QVERIFY(src.win.w.loaded()->book->info().sheets[1].deleted);
        QCOMPARE(dst.win.w.undoStack()->index(), dstSteps + 1);
        QCOMPARE(dst.win.w.undoStack()->undoText(), QStringLiteral("Move Sheet to Another Workbook"));
        QCOMPARE(src.win.w.undoStack()->index(), srcSteps + 1);
        // the sheet that is left is the last that is shown: it can't be moved too
        src.win.told.clear();
        move(0, dst);
        QVERIFY2(!src.win.told.isEmpty() && src.win.told.last().contains(QStringLiteral("at least one sheet that is shown")), qPrintable(src.win.told.join(QLatin1Char('|'))));
        QCOMPARE(dst.win.w.calculation()->sheetCount(), 4);
        QCOMPARE(src.win.w.undoStack()->index(), srcSteps + 1);
        // Undo here brings the sheet back here only
        src.win.w.undoStack()->undo();
        QVERIFY(src.settle());
        QVERIFY(!src.win.w.loaded()->book->info().sheets[1].deleted);
        QCOMPARE(dst.win.w.calculation()->sheetCount(), 4);
        // Undo there takes it out there only
        dst.win.w.undoStack()->undo();
        QVERIFY(dst.settle());
        QCOMPARE(dst.win.w.undoStack()->index(), dstSteps);
        QCOMPARE(dst.win.w.session()->sheetOrder().size(), 3);
        QCOMPARE(valueOf(src, 1, QStringLiteral("A1")), QStringLiteral("n:100"));   // (the sheet is back here with what it held)
        dst.win.w.undoStack()->redo();   // (and Redo there puts it in again)
        QVERIFY(dst.settle());
        QCOMPARE(dst.win.w.session()->sheetOrder().size(), 4);
        dst.win.w.undoStack()->undo();
        QVERIFY(dst.settle());
        // moved again, saved there, and opened again
        move(1, dst);
        QVERIFY(dst.settle());
        QVERIFY2(saveNow(dst), qPrintable(dst.win.told.join(QLatin1Char('|'))));
        Saved f;
        QVERIFY(f.open(dst.path));
        QCOMPARE(f.names().last(), QStringLiteral("Other"));
        QCOMPARE(f.shown(f.names().size() - 1, QStringLiteral("A1")), QStringLiteral("n:100"));
    }

    // A move or a copy to a new workbook: the workbook is made with the sheet as its only sheet, one step of Undo there; a move takes the sheet out here. The window is shown when the sheet is in.
    void aSheetIsCopiedAndMovedToANewWorkbook()
    {
        EditWindow src;
        QVERIFY(src.open(dataBook()));
        QVERIFY(src.settle());
        auto fresh = [&](bool copy, int sheet) -> QPointer<CrunchWindow> {
            const QSet<QWidget *> before = windowsNow();
            sendToNew(src, {sheet}, copy);
            QPointer<CrunchWindow> made;
            QTest::qWaitFor([&] {
                const QList<CrunchWindow *> now = newWindows(before);
                if (!now.isEmpty()) made = now.first();
                return !made.isNull();
            }, 20000);
            return made;
        };
        QPointer<CrunchWindow> one = fresh(true, 1);
        QVERIFY(one);
        QTRY_VERIFY_WITH_TIMEOUT(one->isVisible(), 20000);
        QCOMPARE(one->loaded()->book->info().order.size(), 1);
        QCOMPARE(one->loaded()->book->info().sheets[one->loaded()->book->info().order[0]].name, QStringLiteral("Other"));
        QCOMPARE(one->session()->valueAt(one->loaded()->book->info().order[0], 0, 0).debug(), QStringLiteral("n:100"));
        QCOMPARE(one->undoStack()->count(), 1);
        QVERIFY(!src.win.w.loaded()->book->info().sheets[1].deleted);   // (a copy leaves it)
        delete one.data();
        QPointer<CrunchWindow> two = fresh(false, 1);
        QVERIFY(two);
        QTRY_VERIFY_WITH_TIMEOUT(two->isVisible(), 20000);
        QCOMPARE(two->loaded()->book->info().order.size(), 1);
        QTRY_VERIFY(src.win.w.loaded()->book->info().sheets[1].deleted);
        delete two.data();
    }

    // Protection goes with the sheet: what stays allowed, the stored proof of the password as it is, and the ranges left open. To an open workbook and to a new one, one step of Undo there, saved and read again.
    void aSheetKeepsItsProtectionInAnotherWorkbook()
    {
        EditWindow src, dst;
        QVERIFY(src.open(dataBook()));
        QVERIFY(dst.open(dataBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        const SheetProtection wanted = sampleProtection();
        QVERIFY(src.win.w.session()->setSheetProtection(0, wanted, QStringLiteral("Protect")).ok);
        const int dstSteps = dst.win.w.undoStack()->index();
        copyToOther(src, dst, 0);
        QVERIFY(dst.settle());
        QVERIFY(!src.win.told.join(QLatin1Char('|')).contains(QStringLiteral("rotection")));
        QCOMPARE(dst.win.w.undoStack()->index(), dstSteps + 1);
        QVERIFY(dst.win.w.session()->protectionOf(2) == wanted);
        dst.win.w.undoStack()->undo();
        QVERIFY(dst.settle());
        QCOMPARE(dst.win.w.calculation()->sheetCount(), 2);
        dst.win.w.undoStack()->redo();
        QVERIFY(dst.settle());
        QVERIFY(dst.win.w.session()->protectionOf(2) == wanted);
        QVERIFY(saveNow(dst));
        QVERIFY(protectionIn(dst.path, 2) == wanted);
        // a new workbook
        const QSet<QWidget *> before = windowsNow();
        sendToNew(src, {0}, true);
        QTRY_VERIFY_WITH_TIMEOUT(!newWindows(before).isEmpty() && newWindows(before).first()->isVisible(), 20000);
        QPointer<CrunchWindow> made = newWindows(before).first();
        QCOMPARE(made->undoStack()->count(), 1);
        const int place = made->loaded()->book->info().order[0];
        QVERIFY(made->session()->protectionOf(place) == wanted);
        const QString path = src.folder.dir.filePath(QStringLiteral("fresh.xlsx"));
        QVERIFY(saveWindowAs(*made, path));
        QVERIFY(protectionIn(path, 0) == wanted);
        delete made.data();
    }

    // The pictures and shapes of a sheet go with it: where they are, what they say, their pictures' own bytes, and which is in front. To an open workbook and to a new one, one step of Undo there (Redo
    // brings them back), saved and read again; a move leaves the first workbook with them after its Undo. The box no longer says they are left behind.
    void aSheetKeepsItsPicturesAndShapesInAnotherWorkbook()
    {
        EditWindow src, dst;
        QVERIFY(src.open(drawnBook()));
        QVERIFY(dst.open(dataBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        const QStringList wanted = objectsOf(src.win.w, 0);
        QCOMPARE(wanted.size(), 2);
        const DrawingAnchor logoAt = src.win.w.objects()->anchorOf(0, src.win.w.objects()->describe(0)[0].id);
        const int dstSteps = dst.win.w.undoStack()->index();
        copyToOther(src, dst, 0);
        QVERIFY(dst.settle());
        const QString told = src.win.told.join(QLatin1Char('|'));
        QVERIFY2(!told.contains(QStringLiteral("icture"), Qt::CaseInsensitive) && !told.contains(QStringLiteral("hape")), qPrintable(told));
        QCOMPARE(dst.win.w.undoStack()->index(), dstSteps + 1);
        const int made = 2;
        QCOMPARE(objectsOf(dst.win.w, made), wanted);
        QCOMPARE(dst.win.w.objects()->anchorOf(made, dst.win.w.objects()->describe(made)[0].id).from.row, logoAt.from.row);
        dst.win.w.undoStack()->undo();
        QVERIFY(dst.settle());
        QCOMPARE(dst.win.w.calculation()->sheetCount(), 2);
        QCOMPARE(dst.win.w.undoStack()->index(), dstSteps);
        dst.win.w.undoStack()->redo();
        QVERIFY(dst.settle());
        QCOMPARE(objectsOf(dst.win.w, made), wanted);
        QVERIFY(saveNow(dst));
        checkDrawnFile(dst.path, made);
        // a new workbook
        const QSet<QWidget *> before = windowsNow();
        sendToNew(src, {0}, true);
        QTRY_VERIFY_WITH_TIMEOUT(!newWindows(before).isEmpty() && newWindows(before).first()->isVisible(), 20000);
        QPointer<CrunchWindow> fresh = newWindows(before).first();
        QCOMPARE(fresh->undoStack()->count(), 1);
        QCOMPARE(objectsOf(*fresh, fresh->loaded()->book->info().order[0]), wanted);
        const QString path = src.folder.dir.filePath(QStringLiteral("fresh-drawn.xlsx"));
        QVERIFY(saveWindowAs(*fresh, path));
        checkDrawnFile(path, 0);
        delete fresh.data();
        // a move: the sheet and its objects go there, and Undo here brings them back
        EditWindow to;
        QVERIFY(to.open(dataBook()));
        QVERIFY(to.settle());
        src.win.w.setMoveCopyAsker([&](CrunchWindow::MoveCopyRequest *r) {
            r->copy = false;
            r->before = -1;
            r->toBook = &to.win.w;
            return true;
        });
        src.win.w.sheetTabs()->selectOnly(0);
        src.win.w.setActiveSheet(0);
        src.win.w.act(QStringLiteral("sheet.moveCopy"))->trigger();
        QVERIFY(to.settle());
        QVERIFY(src.win.w.loaded()->book->info().sheets[0].deleted);
        QCOMPARE(objectsOf(to.win.w, 2), wanted);
        src.win.w.undoStack()->undo();
        QVERIFY(src.settle());
        QVERIFY(!src.win.w.loaded()->book->info().sheets[0].deleted);
        QCOMPARE(objectsOf(src.win.w, 0), wanted);
    }

    // More objects than one save of the other workbook writes are not all sent: what is past the most is left out and said, not a failure of the whole copy.
    void aSheetWithTooManyShapesLeavesTheRestOutAndSaysSo()
    {
        EditWindow src, dst;
        QVERIFY(src.open(drawnBook(jp::office::sheet::kMaxAddedObjects)));
        QVERIFY(dst.open(dataBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        copyToOther(src, dst, 0);
        QVERIFY(dst.settle());
        const QString told = src.win.told.join(QLatin1Char('|'));
        QVERIFY2(told.contains(QStringLiteral("Shapes, text boxes, and lines")), qPrintable(told));
        QCOMPARE(int(objectsOf(dst.win.w, 2).size()), int(jp::office::sheet::kMaxAddedObjects));
    }

    // A chart goes with its sheet whole: what it reads on the sheet is read on the copy (whatever the copy is called), and what it reads on another sheet of the first workbook is not read at all but keeps the
    // numbers it showed, as a chart put in another workbook does; but a sheet that goes with it keeps being read, as its copy. One step of Undo, saved and read again.
    void aSheetKeepsItsChartInAnotherWorkbook()
    {
        EditWindow src, dst, both;
        QVERIFY(src.open(chartedBook()));
        QVERIFY(dst.open(dataBook()));
        QVERIFY(both.open(dataBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        QVERIFY(both.settle());
        const int dstSteps = dst.win.w.undoStack()->index();
        copyToOther(src, dst, 0);
        QVERIFY(dst.settle());
        const QString told = src.win.told.join(QLatin1Char('|'));
        QVERIFY2(!told.contains(QStringLiteral("hart"), Qt::CaseInsensitive), qPrintable(told));
        QCOMPARE(dst.win.w.undoStack()->index(), dstSteps + 1);
        const int made = 2;
        QCOMPARE(objectsOf(dst.win.w, made), objectsOf(src.win.w, 0));
        auto check = [&](CrunchWindow &w, const QString &own, int sheet) {
            const jp::office::Chart chart = chartOn(w, sheet);
            QVERIFY(!chart.plots.isEmpty() && chart.plots[0].series.size() == 2);
            const jp::office::ChartSeries &a = chart.plots[0].series[0], &b = chart.plots[0].series[1];
            QCOMPARE(a.valueRef, own + QStringLiteral("!$B$2:$B$4"));
            QCOMPARE(a.nameRef, own + QStringLiteral("!$B$1"));
            QVERIFY2(b.valueRef.isEmpty(), "a range on another sheet is not read");
            QCOMPARE(b.values, QVector<double>({7, 8, 9}));
        };
        check(dst.win.w, QStringLiteral("'Data (2)'"), made);
        dst.win.w.undoStack()->undo();
        QVERIFY(dst.settle());
        QCOMPARE(dst.win.w.calculation()->sheetCount(), 2);
        dst.win.w.undoStack()->redo();
        QVERIFY(dst.settle());
        check(dst.win.w, QStringLiteral("'Data (2)'"), made);
        QVERIFY(saveNow(dst));
        {
            QString xml;
            QList<QByteArray> pictures, charts;
            QVERIFY(drawingIn(dst.path, made, &xml, &pictures, &charts));
            QCOMPARE(charts.size(), 1);
            const QString part = QString::fromUtf8(charts.first());
            QVERIFY2(part.contains(QStringLiteral("'Data (2)'!$B$2:$B$4")) && !part.contains(QStringLiteral("Other!")), qPrintable(part));
            QVERIFY(part.contains(QStringLiteral("<c:v>9</c:v>")));
        }
        // a new workbook
        const QSet<QWidget *> before = windowsNow();
        sendToNew(src, {0}, true);
        QTRY_VERIFY_WITH_TIMEOUT(!newWindows(before).isEmpty() && newWindows(before).first()->isVisible(), 20000);
        QPointer<CrunchWindow> fresh = newWindows(before).first();
        QCOMPARE(fresh->undoStack()->count(), 1);
        check(*fresh, QStringLiteral("Data"), fresh->loaded()->book->info().order[0]);
        delete fresh.data();
        // both sheets together: the series that read Other read its copy
        copyManyToOther(src, &both, {0, 1});
        QVERIFY(both.settle());
        QCOMPARE(both.win.w.loaded()->book->info().sheets[3].name, QStringLiteral("Other (2)"));
        const jp::office::Chart together = chartOn(both.win.w, 2);
        QCOMPARE(together.plots[0].series[1].valueRef, QStringLiteral("'Other (2)'!$A$1:$A$3"));
        QCOMPARE(both.win.w.undoStack()->count(), 1);
    }

    // A table goes with its sheet instead of making the copy refuse: its name (the next free one when the other workbook has it), its columns and range, and the formulas of the copy that name it.
    // A formula that names the table of another sheet comes as the value it shows. One step of Undo, saved and read again.
    void aSheetKeepsItsTablesInAnotherWorkbook()
    {
        EditWindow src, dst;
        QVERIFY(src.open(buildXlsx({drawtest::dataSheet(), drawtest::dataSheet()})));
        QVERIFY(dst.open(buildXlsx({drawtest::dataSheet()})));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        crunch::EditSession *s = src.win.w.session();
        QVERIFY(s->makeTable(0, rangeOf(QStringLiteral("A1:C4")), true, QString()).ok);
        QVERIFY(s->makeTable(1, rangeOf(QStringLiteral("A1:C4")), true, QString()).ok);
        QVERIFY(s->type(0, 0, 4, QStringLiteral("=SUM(Table1[East])")).ok);
        QVERIFY(s->type(0, 1, 4, QStringLiteral("=SUM(Table2[East])")).ok);
        QVERIFY(dst.win.w.session()->makeTable(0, rangeOf(QStringLiteral("A1:C4")), true, QString()).ok);   // (this workbook has a Table1 too)
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        QCOMPARE(valueOf(src, 0, QStringLiteral("E1")), QStringLiteral("n:60"));
        const int dstSteps = dst.win.w.undoStack()->index();
        copyToOther(src, dst, 0);
        QVERIFY(dst.settle());
        QCOMPARE(dst.win.w.undoStack()->index(), dstSteps + 1);
        const int made = 1;
        auto tablesOn = [](CrunchWindow &w, int sheet) {
            QStringList out;
            for (const Table &t : w.loaded()->book->tables())
                if (t.sheet == sheet) out << t.name + QLatin1Char(':') + t.columns.join(QLatin1Char(',')) + QLatin1Char(':') + QString::number(t.row2 - t.row1 + 1);
            return out;
        };
        QCOMPARE(tablesOn(dst.win.w, made), QStringList({QStringLiteral("Table12:Region,East,West:4")}));
        QCOMPARE(textOf(dst, made, QStringLiteral("E1")), QStringLiteral("=SUM(Table12[East])"));
        QCOMPARE(valueOf(dst, made, QStringLiteral("E1")), QStringLiteral("n:60"));
        QCOMPARE(textOf(dst, made, QStringLiteral("E2")), QStringLiteral("60"));   // (it named a table of another sheet: the value it shows)
        QCOMPARE(int(dst.win.w.loaded()->book->tables().size()), 2);
        dst.win.w.undoStack()->undo();
        QVERIFY(dst.settle());
        QCOMPARE(int(dst.win.w.loaded()->book->tables().size()), 1);
        dst.win.w.undoStack()->redo();
        QVERIFY(dst.settle());
        QCOMPARE(tablesOn(dst.win.w, made), QStringList({QStringLiteral("Table12:Region,East,West:4")}));
        QVERIFY(saveNow(dst));
        {
            Saved f;
            QVERIFY(f.open(dst.path));
            QStringList names;
            for (const Table &t : f.book.tables()) names << t.name;
            QCOMPARE(names, QStringList({QStringLiteral("Table1"), QStringLiteral("Table12")}));
            QCOMPARE(f.formula(made, QStringLiteral("E1")), QStringLiteral("SUM(Table12[East])"));
        }
        // a new workbook: the name is kept
        const QSet<QWidget *> before = windowsNow();
        sendToNew(src, {0}, true);
        QTRY_VERIFY_WITH_TIMEOUT(!newWindows(before).isEmpty() && newWindows(before).first()->isVisible(), 20000);
        QPointer<CrunchWindow> fresh = newWindows(before).first();
        QCOMPARE(fresh->undoStack()->count(), 1);
        QCOMPARE(tablesOn(*fresh, fresh->loaded()->book->info().order[0]), QStringList({QStringLiteral("Table1:Region,East,West:4")}));
        const QString path = src.folder.dir.filePath(QStringLiteral("fresh-table.xlsx"));
        QVERIFY(saveWindowAs(*fresh, path));
        delete fresh.data();
        Saved g;
        QVERIFY(g.open(path));
        QCOMPARE(int(g.book.tables().size()), 1);
        QCOMPARE(g.formula(0, QStringLiteral("E1")), QStringLiteral("SUM(Table1[East])"));
    }

    // A chart series that reads a name: the name travels with the sheet only when it belongs to that sheet (as the names of a sheet do), and then the chart follows it; a name of the whole workbook is not
    // followed (the other workbook may have none, or one that means something else), so the series keeps the numbers it showed.
    void aChartThatReadsANameFollowsOnlyTheNamesThatTravel()
    {
        EditWindow src, dst;
        QVERIFY(src.open(chartedBook()));
        QVERIFY(dst.open(dataBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        crunch::EditSession::NameDraft local, wide;
        local.name = QStringLiteral("Local");
        local.scope = 0;
        local.text = QStringLiteral("=Data!$B$2:$B$4");
        wide.name = QStringLiteral("Sales");
        wide.text = QStringLiteral("=Data!$B$2:$B$4");
        QVERIFY(src.win.w.session()->defineName(local).ok);
        QVERIFY(src.win.w.session()->defineName(wide).ok);
        wide.text = QStringLiteral("=Data!$C$2:$C$4");   // (the other workbook has a Sales that means other cells)
        QVERIFY(dst.win.w.session()->defineName(wide).ok);
        QVERIFY(addChartLike(src.win.w, 0, [](jp::office::Chart *c) {
            c->plots[0].series[0].valueRef = QStringLiteral("Local");
            c->plots[0].series[1].valueRef = QStringLiteral("Sales");
            c->plots[0].series[1].categoryRef = QStringLiteral("Data!Sales");
        }) >= 0);
        QVERIFY(src.settle());
        const QVector<double> shown = lastChartOn(src.win.w, 0).plots[0].series[1].values;   // (what the name stands for in the first workbook)
        QVERIFY(!shown.isEmpty());
        copyToOther(src, dst, 0);
        QVERIFY(dst.settle());
        const jp::office::Chart chart = lastChartOn(dst.win.w, 2);
        QVERIFY(!chart.plots.isEmpty() && chart.plots[0].series.size() == 2);
        QCOMPARE(chart.plots[0].series[0].valueRef, QStringLiteral("Local"));
        QVERIFY2(chart.plots[0].series[1].valueRef.isEmpty(), qPrintable(chart.plots[0].series[1].valueRef));
        QVERIFY(chart.plots[0].series[1].categoryRef.isEmpty());
        QCOMPARE(chart.plots[0].series[1].values, shown);
    }

    // A chart that follows a pivot table, or holds the first workbook's file name, comes as a plain chart of the numbers it showed: nothing of the first workbook's name is written in the other.
    void aPivotChartComesWithoutTheFirstWorkbooksName()
    {
        EditWindow src, dst;
        QVERIFY(src.open(chartedBook()));
        QVERIFY(dst.open(dataBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        QVERIFY(addChartLike(src.win.w, 0, [](jp::office::Chart *c) {
            c->pivotName = QStringLiteral("[book.xlsx]Data!PivotSecret");
            c->pivotFmtId = 7;
            c->pivotButtons.set = true;
            c->pivotButtons.filterNames = QStringList({QStringLiteral("SecretField")});
        }) >= 0);
        QVERIFY(src.settle());
        copyToOther(src, dst, 0);
        QVERIFY(dst.settle());
        const jp::office::Chart chart = lastChartOn(dst.win.w, 2);
        QVERIFY(!chart.plots.isEmpty());
        QVERIFY(chart.pivotName.isEmpty() && chart.pivotTable < 0);
        QVERIFY(saveNow(dst));
        QString xml;
        QList<QByteArray> pictures, charts;
        QVERIFY(drawingIn(dst.path, 2, &xml, &pictures, &charts));
        QCOMPARE(charts.size(), 2);
        for (const QByteArray &part : charts) {
            const QString text = QString::fromUtf8(part);
            QVERIFY2(!text.contains(QStringLiteral("book.xlsx")) && !text.contains(QStringLiteral("PivotSecret")) && !text.contains(QStringLiteral("pivot")), qPrintable(text));
        }
    }

    // A copy inside the workbook takes the pictures and shapes too: where they are, what they say, their order, and the picture's own bytes (an object made here is written with its own copy of them). One step of Undo takes the
    // sheet and its objects away, Redo brings them back; saved and read again. The note no longer says they are left out, and the first sheet keeps its own.
    void aCopyInTheSameWorkbookKeepsPicturesAndShapes()
    {
        EditWindow e;
        QVERIFY(e.open(drawnBook()));
        QVERIFY(e.settle());
        const QStringList wanted = objectsOf(e.win.w, 0);
        QCOMPARE(wanted.size(), 2);
        const DrawingAnchor logoAt = e.win.w.objects()->anchorOf(0, e.win.w.objects()->describe(0)[0].id);
        const int steps = e.win.w.undoStack()->index();
        copyHere(e, 0);
        QVERIFY(e.settle());
        const QString told = e.win.told.join(QLatin1Char('|'));
        QVERIFY2(!told.contains(QStringLiteral("icture"), Qt::CaseInsensitive) && !told.contains(QStringLiteral("hape")), qPrintable(told));
        QCOMPARE(e.win.w.undoStack()->index(), steps + 1);
        const int made = 2;
        QCOMPARE(objectsOf(e.win.w, made), wanted);
        QCOMPARE(e.win.w.objects()->anchorOf(made, e.win.w.objects()->describe(made)[0].id).from.row, logoAt.from.row);
        QCOMPARE(objectsOf(e.win.w, 0), wanted);
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.calculation()->sheetCount(), 2);
        QCOMPARE(e.win.w.undoStack()->index(), steps);
        e.win.w.undoStack()->redo();
        QVERIFY(e.settle());
        QCOMPARE(objectsOf(e.win.w, made), wanted);
        QVERIFY(saveNow(e));
        checkDrawnFile(e.path, made);
        checkDrawnFile(e.path, 0);
    }

    // The same limit as for another workbook: more objects than one save writes are not all carried; the rest is left out, and said.
    void aCopyInTheSameWorkbookLeavesOutWhatIsPastTheMostAndSaysSo()
    {
        EditWindow e;
        QVERIFY(e.open(drawnBook(jp::office::sheet::kMaxAddedObjects)));
        QVERIFY(e.settle());
        copyHere(e, 0);
        QVERIFY(e.settle());
        const QString told = e.win.told.join(QLatin1Char('|'));
        QVERIFY2(told.contains(QStringLiteral("shapes, text boxes, and lines"), Qt::CaseInsensitive), qPrintable(told));
        QCOMPARE(int(objectsOf(e.win.w, 2).size()), int(jp::office::sheet::kMaxAddedObjects));
    }

    // A chart in a copy inside the workbook reads the copy where it read its own sheet, and still reads the other sheets of the workbook; a name of the whole workbook stays; a name of the first sheet
    // alone is the copy's own, and the chart reads that. One step of Undo, saved and read again.
    void aCopyInTheSameWorkbookKeepsItsChartReadingTheRightCells()
    {
        EditWindow e;
        QVERIFY(e.open(chartedBook()));
        QVERIFY(e.settle());
        crunch::EditSession::NameDraft local, wide;
        local.name = QStringLiteral("Local");
        local.scope = 0;
        local.text = QStringLiteral("=Data!$B$2:$B$4");
        wide.name = QStringLiteral("Sales");
        wide.text = QStringLiteral("=Data!$B$2:$B$4");
        QVERIFY(e.win.w.session()->defineName(local).ok);
        QVERIFY(e.win.w.session()->defineName(wide).ok);
        QVERIFY(addChartLike(e.win.w, 0, [](jp::office::Chart *c) {
            c->plots[0].series[0].valueRef = QStringLiteral("Data!Local");
            c->plots[0].series[1].valueRef = QStringLiteral("Sales");
        }) >= 0);
        QVERIFY(e.settle());
        const int steps = e.win.w.undoStack()->index();
        copyHere(e, 0);
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.undoStack()->index(), steps + 1);
        const int made = 2;
        QCOMPARE(e.win.told.join(QLatin1Char('|')).contains(QStringLiteral("hart"), Qt::CaseInsensitive), false);
        auto check = [&] {
            const jp::office::Chart plain = chartOn(e.win.w, made);
            QVERIFY(!plain.plots.isEmpty() && plain.plots[0].series.size() == 2);
            QCOMPARE(plain.plots[0].series[0].valueRef, QStringLiteral("'Data (2)'!$B$2:$B$4"));
            QCOMPARE(plain.plots[0].series[0].nameRef, QStringLiteral("'Data (2)'!$B$1"));
            QCOMPARE(plain.plots[0].series[1].valueRef, QStringLiteral("Other!$A$1:$A$3"));
            const jp::office::Chart names = lastChartOn(e.win.w, made);
            QCOMPARE(names.plots[0].series[0].valueRef, QStringLiteral("'Data (2)'!Local"));
            QCOMPARE(names.plots[0].series[1].valueRef, QStringLiteral("Sales"));
        };
        check();
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.calculation()->sheetCount(), 2);
        e.win.w.undoStack()->redo();
        QVERIFY(e.settle());
        check();
        QCOMPARE(chartOn(e.win.w, 0).plots[0].series[0].valueRef, QStringLiteral("Data!$B$2:$B$4"));   // (the first sheet's chart reads as it did)
        QVERIFY(saveNow(e));
        QString xml;
        QList<QByteArray> pictures, charts;
        QVERIFY(drawingIn(e.path, made, &xml, &pictures, &charts));
        QCOMPARE(charts.size(), 2);
        QVERIFY(QString::fromUtf8(charts.first()).contains(QStringLiteral("'Data (2)'!$B$2:$B$4")));
    }

    // The notes of a sheet come with a copy inside the workbook: words, author, whether shown, and the box's size and place. The sheet and its notes are one step of Undo, and a saved copy has them.
    void aCopyInTheSameWorkbookCarriesItsNotes()
    {
        EditWindow e;
        QVERIFY(e.open(dataBook()));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->setNote(0, 0, 0, QStringLiteral("hello"), QStringLiteral("Ann"), true, QStringLiteral("Note")).ok);
        const NoteBox box = {true, 0, 2, 5, 10, 3, 4, 8, 20};
        QVERIFY(s->setNoteBox(0, 0, 0, box, QStringLiteral("Size")).ok);
        QVERIFY(s->setNote(0, 1, 0, QStringLiteral("quiet"), QStringLiteral("Bo"), false, QStringLiteral("Note")).ok);
        const int steps = e.win.w.undoStack()->index();
        copyHere(e, 0);
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.undoStack()->index(), steps + 1);
        QVERIFY2(!e.win.told.join(QLatin1Char('|')).contains(QStringLiteral("notes"), Qt::CaseInsensitive), qPrintable(e.win.told.join(QLatin1Char('|'))));
        auto check = [&](crunch::EditSession *on) {
            const NoteInfo *a = on->anchors().noteAt(2, 0, 0), *b = on->anchors().noteAt(2, 1, 0);
            QVERIFY(a && b);
            QCOMPARE(a->text, QStringLiteral("hello"));
            QCOMPARE(a->author, QStringLiteral("Ann"));
            QVERIFY(a->shown && !b->shown);
            QVERIFY(a->box == box);
            QCOMPARE(b->text, QStringLiteral("quiet"));
        };
        check(s);
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.calculation()->sheetCount(), 2);
        e.win.w.undoStack()->redo();
        QVERIFY(e.settle());
        check(s);
        QVERIFY(s->anchors().noteAt(0, 0, 0));   // (the first sheet keeps its own)
        QVERIFY(saveNow(e));
        EditWindow again;
        QVERIFY(again.win.open(e.copyOfFile()));
        QVERIFY(again.settle());
        check(again.win.w.session());
    }

    // The names of a sheet alone come with a copy inside the workbook as names of the copy, reading the copy's cells; one that reads other sheets stays behind and is told. Saved, the copy has them.
    void aCopyInTheSameWorkbookCarriesTheNamesOfTheSheet()
    {
        EditWindow e;
        QVERIFY(e.open(dataBook()));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        crunch::EditSession::NameDraft near, away;
        near.name = QStringLiteral("Local");
        near.scope = 0;
        near.text = QStringLiteral("=Data!$A$1");
        away.name = QStringLiteral("Faraway");
        away.scope = 0;
        away.text = QStringLiteral("=Other!$A$1");
        QVERIFY(s->defineName(near).ok);
        QVERIFY(s->defineName(away).ok);
        const int steps = e.win.w.undoStack()->index();
        copyHere(e, 0);
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.undoStack()->index(), steps + 1);
        const QString told = e.win.told.join(QLatin1Char('|'));
        QVERIFY2(told.contains(QStringLiteral("names that belong to the sheet alone and read other sheets"), Qt::CaseInsensitive), qPrintable(told));
        auto namesOf = [](crunch::EditSession *on, int sheet) {
            QStringList out;
            for (int id = 0; id < on->names().slots(); ++id)
                if (on->names().at(id).alive && on->names().at(id).scope == sheet) out << on->names().at(id).name + QLatin1Char('=') + on->nameTextOf(id);
            return out;
        };
        auto check = [&](crunch::EditSession *on) {
            const QStringList copy = namesOf(on, 2);
            QCOMPARE(copy.size(), 1);
            QVERIFY2(copy[0].startsWith(QStringLiteral("Local=")) && copy[0].contains(QStringLiteral("Data (2)")) && copy[0].contains(QStringLiteral("$A$1")), qPrintable(copy[0]));
            QCOMPARE(namesOf(on, 0).size(), 2);   // (the first sheet keeps both, reading its own cells)
        };
        check(s);
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        QVERIFY(namesOf(s, 2).isEmpty());
        e.win.w.undoStack()->redo();
        QVERIFY(e.settle());
        check(s);
        QVERIFY(saveNow(e));
        EditWindow again;
        QVERIFY(again.win.open(e.copyOfFile()));
        QVERIFY(again.settle());
        check(again.win.w.session());
    }

    // A formula on the copy that uses a name of the first sheet alone which stayed behind (it reads another sheet) keeps reading the first sheet's name, also where the workbook has a name of the
    // same text; a name that came is read from the copy (the first sheet's A1 is changed after the copy, so the two read different numbers). Array formulas and the rules of validation and of
    // conditional formatting are the same. One step of Undo, and the saved copy reads the same.
    void aFormulaOnACopyKeepsReadingANameThatStayedBehind()
    {
        EditWindow e;
        QVERIFY(e.open(dataBook()));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        crunch::EditSession::NameDraft near, away, gone, wide, longer;
        near.name = QStringLiteral("Local");
        near.scope = 0;
        near.text = QStringLiteral("=Data!$A$1");
        away.name = QStringLiteral("Faraway");
        away.scope = 0;
        away.text = QStringLiteral("=Other!$A$1");
        gone.name = QStringLiteral("Beyond");
        gone.scope = 0;
        gone.text = QStringLiteral("=Other!$A$1");
        wide.name = QStringLiteral("Faraway");   // (the whole workbook's, of the same text, reading something else)
        wide.text = QStringLiteral("=Data!$A$1");
        longer.name = QStringLiteral("MyFaraway");   // (a name that has the other's letters inside it)
        longer.text = QStringLiteral("=Data!$A$1");
        for (const auto &d : {near, away, gone, wide, longer}) QVERIFY(s->defineName(d).ok);
        QVERIFY(s->type(0, 0, 5, QStringLiteral("=Faraway+1")).ok);
        QVERIFY(s->type(0, 1, 5, QStringLiteral("=beyond*2+Local")).ok);
        QVERIFY(s->type(0, 2, 5, QStringLiteral("=\"Faraway\"&LEN(\"Beyond\")")).ok);
        QVERIFY(s->type(0, 3, 5, QStringLiteral("=MyFaraway+Faraway")).ok);
        QVERIFY(s->typeArray(0, 4, 5, 5, 5, QStringLiteral("=Faraway*2")).ok);
        jp::office::sheet::Validation rule;
        rule.type = jp::office::sheet::Validation::Type::Whole;
        rule.compare = jp::office::sheet::Validation::Compare::Between;
        rule.formula1 = QStringLiteral("Faraway");
        rule.formula2 = QStringLiteral("Local");
        rule.ranges.push_back(rangeOf(QStringLiteral("H1")));
        QVERIFY(s->setValidations(0, {rule}, QStringLiteral("Validation")).ok);
        jp::office::sheet::CondRule cond;
        cond.type = jp::office::sheet::CondRule::Type::Expression;
        cond.formula1 = QStringLiteral("beyond>Local");
        cond.ranges.append(rangeOf(QStringLiteral("H2")));
        jp::office::sheet::DifferentialFormat look;
        look.bold = true;
        QVERIFY(s->addCondRule(0, cond, look).ok);
        QVERIFY(e.settle());
        QCOMPARE(valueOf(e, 0, QStringLiteral("F1")), QStringLiteral("n:101"));
        const int steps = e.win.w.undoStack()->index();
        copyHere(e, 0);
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.undoStack()->index(), steps + 1);
        QVERIFY(s->type(0, 0, 0, QStringLiteral("6")).ok);   // (the first sheet's A1 now differs from the copy's)
        QVERIFY(e.settle());
        auto check = [&](EditWindow &on) {
            crunch::EditSession *os = on.win.w.session();
            QCOMPARE(valueOf(on, 2, QStringLiteral("F1")), QStringLiteral("n:101"));   // (the first sheet's name, not the workbook's, which is 5)
            QCOMPARE(valueOf(on, 2, QStringLiteral("F2")), QStringLiteral("n:205"));   // (Beyond stayed behind: 200; Local came and reads the copy's A1, 5; the first sheet's is 6)
            QCOMPARE(valueOf(on, 0, QStringLiteral("F2")), QStringLiteral("n:206"));
            QVERIFY2(textOf(on, 2, QStringLiteral("F1")).contains(QStringLiteral("Data!Faraway"), Qt::CaseInsensitive), qPrintable(textOf(on, 2, QStringLiteral("F1"))));
            QCOMPARE(textOf(on, 2, QStringLiteral("F3")), textOf(on, 0, QStringLiteral("F3")));   // (a word in quotes is no name)
            // (a name with the other's letters inside it is no use of it: only the whole word is written with the sheet)
            QCOMPARE(textOf(on, 2, QStringLiteral("F4")), QString(textOf(on, 0, QStringLiteral("F4"))).replace(QStringLiteral("+Faraway"), QStringLiteral("+Data!Faraway")));
            QVERIFY2(textOf(on, 2, QStringLiteral("F4")).contains(QStringLiteral("MyFaraway+")), qPrintable(textOf(on, 2, QStringLiteral("F4"))));
            QCOMPARE(valueOf(on, 2, QStringLiteral("F5")), QStringLiteral("n:200"));   // (an array formula)
            QCOMPARE(valueOf(on, 2, QStringLiteral("F6")), QStringLiteral("n:200"));
            QVERIFY2(textOf(on, 2, QStringLiteral("F5")).contains(QStringLiteral("Data!Faraway"), Qt::CaseInsensitive), qPrintable(textOf(on, 2, QStringLiteral("F5"))));
            QCOMPARE(valueOf(on, 0, QStringLiteral("F5")), QStringLiteral("n:200"));
            const auto &rules = os->validationsOf(2);
            QVERIFY(rules.size() == 1);
            QVERIFY2(rules[0].formula1.contains(QStringLiteral("Data!Faraway"), Qt::CaseInsensitive) && !rules[0].formula2.contains(QLatin1Char('!')), qPrintable(rules[0].formula1 + QLatin1Char('|') + rules[0].formula2));   // (Local came)
            const auto formats = os->condRules(2);
            QVERIFY(formats.size() == 1);
            QVERIFY2(formats[0].formula1.contains(QStringLiteral("Data!beyond"), Qt::CaseInsensitive) || formats[0].formula1.contains(QStringLiteral("Data!Beyond"), Qt::CaseInsensitive), qPrintable(formats[0].formula1));
            QCOMPARE(valueOf(on, 0, QStringLiteral("F1")), QStringLiteral("n:101"));
        };
        check(e);
        e.win.w.undoStack()->undo();
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.calculation()->sheetCount(), 2);
        e.win.w.undoStack()->redo();
        e.win.w.undoStack()->redo();
        QVERIFY(e.settle());
        check(e);
        QVERIFY(saveNow(e));
        EditWindow again;
        QVERIFY(again.win.open(e.copyOfFile()));
        QVERIFY(again.settle());
        check(again);
    }

    // A first sheet whose name has a space or an apostrophe is written in quotes (the apostrophe doubled) in front of the name that stayed behind.
    void aNameThatStayedBehindIsWrittenWithAQuotedSheetName()
    {
        for (const QString &sheetName : {QStringLiteral("My Data"), QStringLiteral("Bob's Data")}) {
            EditWindow e;
            QVERIFY(e.open(dataBook()));
            QVERIFY(e.settle());
            crunch::EditSession *s = e.win.w.session();
            QVERIFY(s->renameSheet(0, sheetName).ok);
            crunch::EditSession::NameDraft away;
            away.name = QStringLiteral("Faraway");
            away.scope = 0;
            away.text = QStringLiteral("=Other!$A$1");
            QVERIFY(s->defineName(away).ok);
            QVERIFY(s->type(0, 0, 5, QStringLiteral("=Faraway+1")).ok);
            QVERIFY(e.settle());
            copyHere(e, 0);
            QVERIFY(e.settle());
            const QString quoted = QString(sheetName).replace(QLatin1Char('\''), QStringLiteral("''"));
            const QString want = QStringLiteral("'") + quoted + QStringLiteral("'!Faraway");
            auto check = [&] {
                QVERIFY2(textOf(e, 2, QStringLiteral("F1")).contains(want), qPrintable(sheetName + QLatin1Char(' ') + textOf(e, 2, QStringLiteral("F1"))));
                QCOMPARE(valueOf(e, 2, QStringLiteral("F1")), QStringLiteral("n:101"));
            };
            check();
            e.win.w.undoStack()->undo();
            QVERIFY(e.settle());
            e.win.w.undoStack()->redo();
            QVERIFY(e.settle());
            check();
        }
    }

    // Many names and many formulas: only a formula that holds a name's letters is looked at for it, and only the uses are written (counts: 60 names, 400 formulas, 4 uses).
    void aCopyWithManyNamesAndFormulasRewritesOnlyTheUses()
    {
        EditWindow e;
        QVERIFY(e.open(dataBook()));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        for (int i = 0; i < 60; ++i) {
            crunch::EditSession::NameDraft d;
            d.name = QStringLiteral("Fa_%1").arg(i);
            d.scope = 0;
            d.text = QStringLiteral("=Other!$A$1");
            QVERIFY(s->defineName(d).ok);
        }
        for (int r = 0; r < 400; ++r) QVERIFY(s->type(0, quint32(r), 7, r % 130 == 0 ? QStringLiteral("=Fa_%1+1").arg(r / 130 + 7) : QStringLiteral("=A1+%1").arg(r)).ok);
        QVERIFY(e.settle());
        copyHere(e, 0);
        QVERIFY(e.settle());
        int written = 0;
        for (int r = 1; r <= 400; ++r) {
            const QString on = textOf(e, 2, QStringLiteral("H%1").arg(r));
            if (on.contains(QStringLiteral("Data!Fa_"))) ++written;
            else QCOMPARE(on, textOf(e, 0, QStringLiteral("H%1").arg(r)));
        }
        QCOMPARE(written, 4);
    }

    // The sparklines of a sheet read the copy in a copy inside the workbook (those that read other sheets still read them); one step of Undo, and the saved copy has them.
    void aCopyInTheSameWorkbookCarriesItsSparklines()
    {
        EditWindow e;
        QVERIFY(e.open(dataBook()));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        SparklineGroup near, far;
        near.type = SparklineGroup::Type::Column;
        near.sparklines.append({0, 4, QStringLiteral("Data!A1:B1")});
        far.sparklines.append({1, 4, QStringLiteral("Other!A1:A3")});
        QVERIFY(s->setSparklines(0, {near, far}, QStringLiteral("Create Sparklines")).ok);
        const int steps = e.win.w.undoStack()->index();
        copyHere(e, 0);
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.undoStack()->index(), steps + 1);
        QVERIFY2(!e.win.told.join(QLatin1Char('|')).contains(QStringLiteral("sparklines"), Qt::CaseInsensitive), qPrintable(e.win.told.join(QLatin1Char('|'))));
        auto check = [&](crunch::EditSession *on) {
            QCOMPARE(on->sparklinesOf(2).size(), 2);
            QCOMPARE(on->sparklinesOf(2)[0].sparklines[0].source, QStringLiteral("'Data (2)'!A1:B1"));
            QCOMPARE(on->sparklinesOf(2)[1].sparklines[0].source, QStringLiteral("Other!A1:A3"));
            QCOMPARE(on->sparklinesOf(0)[0].sparklines[0].source, QStringLiteral("Data!A1:B1"));
        };
        check(s);
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.calculation()->sheetCount(), 2);
        e.win.w.undoStack()->redo();
        QVERIFY(e.settle());
        check(s);
        QVERIFY(saveNow(e));
        EditWindow again;
        QVERIFY(again.win.open(e.copyOfFile()));
        QVERIFY(again.settle());
        check(again.win.w.session());
    }

    // A chart that follows a pivot table comes in a copy inside the workbook as a plain chart of the numbers it showed (a copy of a sheet does not have its pivot tables, and a chart can't be made
    // to follow a table from here); the first sheet's chart keeps following.
    void aPivotChartInASameWorkbookCopyComesAsAPlainChart()
    {
        EditWindow e;
        QVERIFY(e.open(chartedBook()));
        QVERIFY(e.settle());
        QVERIFY(addChartLike(e.win.w, 0, [](jp::office::Chart *c) {
            c->pivotName = QStringLiteral("[book.xlsx]Data!PivotSecret");
            c->pivotFmtId = 7;
        }) >= 0);
        QVERIFY(e.settle());
        copyHere(e, 0);
        QVERIFY(e.settle());
        const jp::office::Chart chart = lastChartOn(e.win.w, 2);
        QVERIFY(!chart.plots.isEmpty());
        QVERIFY(chart.pivotName.isEmpty() && chart.pivotTable < 0);
        QVERIFY(!lastChartOn(e.win.w, 0).pivotName.isEmpty());
    }

    // A move that can't put the objects in (the other workbook holds the most it may) is refused whole: the other workbook is exactly as it was (no sheet, step, table, name, or object more) and this one keeps the sheet.
    void aMoveThatFailsMidwayLeavesBothWorkbooksAsTheyWere()
    {
        EditWindow src, dst;
        QVERIFY(src.open(drawnBook()));
        QVERIFY(dst.open(dataBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        QVERIFY(src.win.w.session()->makeTable(0, rangeOf(QStringLiteral("A1:C4")), true, QString()).ok);
        crunch::EditSession::NameDraft own;
        own.name = QStringLiteral("Mine");
        own.scope = 0;
        own.text = QStringLiteral("=Data!$A$1");
        QVERIFY(src.win.w.session()->defineName(own).ok);
        crunch::SheetObjects::Limits full;
        full.maxAdded = 1;
        dst.win.w.objects()->setLimits(full);
        QVERIFY(dst.win.w.insertShape(QStringLiteral("rect")));
        QVERIFY(dst.settle());
        const int steps = dst.win.w.undoStack()->index(), sheets = dst.win.w.calculation()->sheetCount(), tables = int(dst.win.w.loaded()->book->tables().size());
        auto aliveNames = [&] {
            int n = 0;
            for (int id = 0; id < dst.win.w.session()->names().slots(); ++id) n += dst.win.w.session()->names().at(id).alive;
            return n;
        };
        const int names = aliveNames(), objects = int(dst.win.w.objects()->describe(0).size());
        const int srcSteps = src.win.w.undoStack()->index();
        src.win.w.setMoveCopyAsker([&](CrunchWindow::MoveCopyRequest *r) {
            r->copy = false;
            r->before = -1;
            r->toBook = &dst.win.w;
            return true;
        });
        src.win.w.sheetTabs()->selectOnly(0);
        src.win.w.setActiveSheet(0);
        src.win.told.clear();
        src.win.w.act(QStringLiteral("sheet.moveCopy"))->trigger();
        QVERIFY(dst.settle());
        QVERIFY2(src.win.told.join(QLatin1Char('|')).contains(QStringLiteral("Nothing was changed")), qPrintable(src.win.told.join(QLatin1Char('|'))));
        QCOMPARE(dst.win.w.undoStack()->index(), steps);
        QCOMPARE(dst.win.w.calculation()->sheetCount(), sheets);
        QCOMPARE(int(dst.win.w.loaded()->book->tables().size()), tables);
        QCOMPARE(aliveNames(), names);
        QCOMPARE(int(dst.win.w.objects()->describe(0).size()), objects);
        QVERIFY(!src.win.w.loaded()->book->info().sheets[0].deleted);
        QCOMPARE(src.win.w.undoStack()->index(), srcSteps);
        QCOMPARE(int(src.win.w.objects()->describe(0).size()), 2);
    }

    // Two sheets that each hold a table, copied together: every table in the other workbook has its own name and id, and the formulas of each copy name the table of that copy.
    void twoSheetsWithTablesCopiedTogetherKeepTheirTablesApart()
    {
        EditWindow src, dst;
        QVERIFY(src.open(buildXlsx({drawtest::dataSheet(), drawtest::dataSheet()})));
        QVERIFY(dst.open(buildXlsx({drawtest::dataSheet()})));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        crunch::EditSession *s = src.win.w.session();
        QVERIFY(s->makeTable(0, rangeOf(QStringLiteral("A1:C4")), true, QString()).ok);
        QVERIFY(s->makeTable(1, rangeOf(QStringLiteral("A1:C4")), true, QString()).ok);
        QVERIFY(s->type(0, 0, 4, QStringLiteral("=SUM(Table1[East])")).ok);
        QVERIFY(s->type(1, 0, 4, QStringLiteral("=SUM(Table2[East])")).ok);
        QVERIFY(dst.win.w.session()->makeTable(0, rangeOf(QStringLiteral("A1:C4")), true, QString()).ok);
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        copyManyToOther(src, &dst, QSet<int>({0, 1}));
        QVERIFY(dst.settle());
        QSet<QString> names;
        QSet<int> ids;
        QCOMPARE(int(dst.win.w.loaded()->book->tables().size()), 3);
        QStringList onSheet[3];
        for (const Table &t : dst.win.w.loaded()->book->tables()) {
            names.insert(t.name.toCaseFolded());
            ids.insert(int(t.id));
            if (t.sheet >= 1 && t.sheet <= 2) onSheet[t.sheet] << t.name;
        }
        QCOMPARE(names.size(), 3);
        QCOMPARE(ids.size(), 3);
        QCOMPARE(onSheet[1].size(), 1);
        QCOMPARE(onSheet[2].size(), 1);
        QCOMPARE(textOf(dst, 1, QStringLiteral("E1")), QStringLiteral("=SUM(%1[East])").arg(onSheet[1].first()));
        QCOMPARE(textOf(dst, 2, QStringLiteral("E1")), QStringLiteral("=SUM(%1[East])").arg(onSheet[2].first()));
        QCOMPARE(valueOf(dst, 1, QStringLiteral("E1")), QStringLiteral("n:60"));
    }

    // The most bytes of pictures a copy puts in is reached: what is past it stays behind and is named, and what comes is whole.
    void thePictureBytesAreLimited()
    {
        EditWindow src, dst;
        QVERIFY(src.open(drawnBook()));
        QVERIFY(dst.open(dataBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        crunch::SheetObjects::Limits few;
        few.maxBytes = 10;   // (the picture is larger than this, the shape holds none)
        src.win.w.objects()->setLimits(few);
        copyToOther(src, dst, 0);
        QVERIFY(dst.settle());
        const QString told = src.win.told.join(QLatin1Char('|'));
        QVERIFY2(told.contains(QStringLiteral("pictures"), Qt::CaseInsensitive), qPrintable(told));
        QCOMPARE(objectsOf(dst.win.w, 2), QStringList({objectsOf(src.win.w, 0).last()}));
    }

    // (the same for the points of charts)
    void theChartPointsAreLimited()
    {
        EditWindow src, dst;
        QVERIFY(src.open(chartedBook()));
        QVERIFY(dst.open(dataBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        crunch::SheetObjects::Limits few;
        few.maxPoints = 1;
        src.win.w.objects()->setLimits(few);
        copyToOther(src, dst, 0);
        QVERIFY(dst.settle());
        const QString told = src.win.told.join(QLatin1Char('|'));
        QVERIFY2(told.contains(QStringLiteral("charts that JeffCrunch can't copy yet"), Qt::CaseInsensitive), qPrintable(told));
        QVERIFY(dst.win.w.objects()->describe(2).empty());
    }

    // What the box says is left behind is worked out once while it is open, not again at each choice of workbook or each tick of the copy box.
    void theMoveOrCopyBoxWorksOutWhatStaysBehindOnce()
    {
        EditWindow src, dst;
        QVERIFY(src.open(drawnBook()));
        QVERIFY(dst.open(dataBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        src.win.w.sheetTabs()->selectOnly(0);
        src.win.w.setActiveSheet(0);
        bool seen = false;
        QTimer poll;
        poll.setInterval(20);
        QObject::connect(&poll, &QTimer::timeout, [&] {
            auto *box = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!box) return;
            auto *to = box->findChild<QComboBox *>(QStringLiteral("toBook"));
            auto *copy = box->findChild<QCheckBox *>(QStringLiteral("makeCopy"));
            if (!to || !copy) return;
            poll.stop();
            seen = true;
            to->setCurrentIndex(1);
            for (int i = 0; i < 4; ++i) copy->toggle();
            to->setCurrentIndex(2);
            copy->toggle();
            box->reject();
        });
        poll.start();
        src.win.w.act(QStringLiteral("sheet.moveCopy"))->trigger();
        poll.stop();
        QVERIFY(seen);
        QCOMPARE(src.win.w.carriesMade(), 1);
    }

    // The copied sheet with each kind of object, saved as the older binary form and as the open form, and opened again: what a form holds comes back, and the explanation before the save names each kind it cannot hold.
    void theCopiedObjectsInTheOtherFormsAreHeldOrNamed()
    {
        auto run = [&](const QByteArray &book, const QString &ending, const QList<int> &held) {
            const bool drawn = book == drawnBook();
            EditWindow src, dst;
            QVERIFY(src.open(book));
            QVERIFY(dst.open(dataBook()));
            QVERIFY(src.settle());
            QVERIFY(dst.settle());
            QVERIFY(src.win.w.session()->makeTable(0, rangeOf(QStringLiteral("A1:C4")), true, QString()).ok);
            QVERIFY(src.win.w.session()->setSheetProtection(0, sampleProtection(), QStringLiteral("Protect")).ok);
            QVERIFY(src.settle());
            copyToOther(src, dst, 0);
            QVERIFY(dst.settle());
            const QString path = QFileInfo(dst.path).absolutePath() + QStringLiteral("/forms.") + ending;
            QSignalSpy copied(&dst.win.w, &CrunchWindow::copyExported);
            dst.win.w.setSavePicker([&](const QString &, const QString &) { return path; });
            dst.win.told.clear();
            QVERIFY(dst.win.w.saveCopy());
            QVERIFY(copied.count() > 0 || copied.wait(60000));
            QVERIFY(copied.first().at(1).toBool());
            const QString warning = dst.win.told.join(QLatin1Char('|'));
            QFile f(path);
            QVERIFY(f.open(QIODevice::ReadOnly));
            EditWindow again;
            QVERIFY(again.open(f.readAll(), QStringLiteral("forms.") + ending));
            QVERIFY(again.settle());
            int pictures = 0, shapes = 0, charts = 0;
            for (const crunch::SheetObjects::ObjectInfo &o : again.win.w.objects()->describe(2)) {
                pictures += o.kind == jp::office::sheet::ObjectKind::Picture;
                shapes += o.kind == jp::office::sheet::ObjectKind::Shape;
                charts += o.kind == jp::office::sheet::ObjectKind::Chart;
            }
            int tables = 0;
            for (const Table &t : again.win.w.loaded()->book->tables()) tables += t.sheet == 2;
            const bool protectedSheet = again.win.w.session()->protectionOf(2).enabled;
            // what the form holds comes back whole; each kind it can't hold is named before the save (and a form that holds a kind is not said to lose it)
            QCOMPARE(QList<int>({pictures, shapes, charts, tables}), held);
            const QStringList kinds = {QStringLiteral("pictures"), QStringLiteral("shapes"), QStringLiteral("charts"), QStringLiteral("tables")};
            const QList<int> had = {drawn ? 1 : 0, drawn ? 1 : 0, drawn ? 0 : 1, 1};
            for (int i = 0; i < 4; ++i) {
                if (had[i] > 0 && held[i] == 0) QVERIFY2(warning.contains(kinds[i]), qPrintable(kinds[i] + QStringLiteral(": ") + warning));
                if (held[i] > 0) QVERIFY2(!warning.contains(kinds[i]), qPrintable(kinds[i] + QStringLiteral(": ") + warning));
            }
            QVERIFY2(warning.contains(QStringLiteral("protection")), qPrintable(warning));   // (the open form keeps that a sheet is protected, not everything it allows)
            QVERIFY(protectedSheet || ending == QLatin1String("xls"));
            QVERIFY(!protectedSheet || ending == QLatin1String("ods"));
        };
        run(drawnBook(), QStringLiteral("xls"), {0, 0, 0, 0});
        run(drawnBook(), QStringLiteral("ods"), {1, 1, 0, 0});
        run(chartedBook(), QStringLiteral("xls"), {0, 0, 0, 0});
        run(chartedBook(), QStringLiteral("ods"), {0, 0, 1, 0});
    }

    // What the new workbook can't take is said before any window is made, and a refusal leaves no window and no step: a sheet that reads others of a workbook never saved, and dates from 1904.
    void aNewWorkbookIsRefusedBeforeAWindowIsMade()
    {
        EditWindow blank, old;
        QVERIFY(blank.openBlank());
        QVERIFY(blank.settle());
        QVERIFY(blank.win.w.session()->insertSheet(-1, QString()).ok);
        QVERIFY(blank.win.w.session()->type(0, 0, 0, QStringLiteral("=Sheet2!A1")).ok);
        QVERIFY(blank.settle());
        QVERIFY(old.open(buildXlsx({worksheet(row(1, cell(QStringLiteral("A1"), QStringLiteral("1"))))}, QByteArray(), QStringLiteral("date1904=\"1\""))));
        QVERIFY(old.win.w.session()->insertSheet(-1, QString()).ok);   // (a second sheet: a move leaves one that is shown)
        QVERIFY(old.settle());
        for (const bool copy : {true, false}) {
            const QSet<QWidget *> before = windowsNow();
            const int steps = blank.win.w.undoStack()->count();
            sendToNew(blank, {0}, copy);
            QVERIFY2(!blank.win.told.isEmpty() && blank.win.told.last().contains(QStringLiteral("Save")), qPrintable(blank.win.told.join(QLatin1Char('|'))));
            sendToNew(old, {0}, copy);
            QVERIFY2(!old.win.told.isEmpty() && old.win.told.last().contains(QStringLiteral("1904")), qPrintable(old.win.told.join(QLatin1Char('|'))));
            QCoreApplication::processEvents();
            QVERIFY2(newWindows(before).isEmpty(), "no window was made");
            QCOMPARE(blank.win.w.undoStack()->count(), steps);
            QVERIFY(!blank.win.w.loaded()->book->info().sheets[0].deleted);
        }
    }

    // A sheet that reads other sheets, sent to a new workbook from a saved one: the link is the program's own, so nothing asks whether to read the file; the window has it as links to the file, with the values.
    void aNewWorkbookFromASheetThatReadsOthersAsksNothing()
    {
        EditWindow src;
        QVERIFY(src.open(dataBook()));
        QVERIFY(src.settle());
        src.win.linksAnswer = false;
        const QSet<QWidget *> before = windowsNow();
        sendToNew(src, {0}, true);
        QTRY_VERIFY_WITH_TIMEOUT(!newWindows(before).isEmpty() && newWindows(before).first()->isVisible(), 20000);
        QPointer<CrunchWindow> made = newWindows(before).first();
        QCOMPARE(made->undoStack()->count(), 1);
        QCOMPARE(made->session()->editText(made->loaded()->book->info().order[0], 0, 2), QStringLiteral("=[1]Other!A1+1"));
        // (what a new window does when it is ready runs on the event loop: it is given its turns)
        for (int i = 0; i < 5; ++i) QCoreApplication::processEvents();
        QCOMPARE(src.win.linksAsked, 0);
        delete made.data();
    }

    // A refusal the other workbook makes after it is made (here a name no workbook takes) leaves no window, nothing to redo, and the sheet where it was.
    void aNewWorkbookThatRefusesLateLeavesNothingBehind()
    {
        const QByteArray book = buildXlsx({worksheet(row(1, cell(QStringLiteral("A1"), QStringLiteral("5")))), worksheet(row(1, cell(QStringLiteral("A1"), QStringLiteral("100"))))}, QByteArray(), QString(), QString(),
                                          QByteArray(), QStringList({QStringLiteral("Data"), QStringLiteral("Other")}), QStringLiteral("<definedName name=\"AB12\" localSheetId=\"0\">Data!$A$1</definedName>"));
        EditWindow src;
        QVERIFY(src.open(book));
        QVERIFY(src.settle());
        const QSet<QWidget *> before = windowsNow();
        const int steps = src.win.w.undoStack()->index();
        sendToNew(src, {0}, false);
        QTRY_VERIFY_WITH_TIMEOUT(!src.win.told.isEmpty(), 20000);
        QVERIFY2(src.win.told.last().contains(QStringLiteral("not moved")), qPrintable(src.win.told.join(QLatin1Char('|'))));
        QTRY_VERIFY(newWindows(before).isEmpty());
        QVERIFY(!src.win.w.loaded()->book->info().sheets[0].deleted);
        QCOMPARE(src.win.w.undoStack()->index(), steps);
    }

    // What is on the sheet when the new workbook is ready is what goes: an edit made while it was opening is not lost by a move.
    void anEditMadeWhileTheNewWorkbookOpensGoesWithTheSheet()
    {
        EditWindow src;
        QVERIFY(src.open(dataBook()));
        QVERIFY(src.settle());
        const QSet<QWidget *> before = windowsNow();
        sendToNew(src, {1}, false);
        QVERIFY(src.win.w.session()->type(1, 0, 0, QStringLiteral("77")).ok);   // (the new workbook is still being made: nothing has been put in it yet)
        QTRY_VERIFY_WITH_TIMEOUT(!newWindows(before).isEmpty() && newWindows(before).first()->isVisible(), 20000);
        QPointer<CrunchWindow> made = newWindows(before).first();
        QCOMPARE(made->session()->valueAt(made->loaded()->book->info().order[0], 0, 0).debug(), QStringLiteral("n:77"));
        delete made.data();
    }

    // A workbook with no formats to build on can't take the look of a sheet: a copy is told it comes without, and a move is refused before anything is done (it would lose the look).
    void aMoveIntoAWorkbookWithNoFormatsIsRefusedAndACopyIsTold()
    {
        EditWindow src, dst;
        QVERIFY(src.open(dataBook()));
        QVERIFY(dst.open(buildXlsx({worksheet(row(1, cell(QStringLiteral("A1"), QStringLiteral("1"))))}, QByteArray(), QString(), QString(), stylesXml(QString(), QString()))));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        const crunch::EditSession::SheetExport data = src.win.w.session()->exportSheet(1, src.path);
        QVERIFY(data.ok);
        const crunch::EditSession::SheetExport styled = src.win.w.session()->exportSheet(0, src.path);
        QVERIFY(!styled.looks.empty());
        const crunch::EditSession::Outcome move = dst.win.w.session()->checkImport(styled, true), copy = dst.win.w.session()->checkImport(styled, false);
        QVERIFY2(!move.ok && move.problem.contains(QStringLiteral("no formats to build on")), qPrintable(move.problem));
        QVERIFY2(copy.ok && copy.problem.contains(QStringLiteral("no formats to build on")), qPrintable(copy.problem));
        // through the window: the move changes nothing
        const int dstSteps = dst.win.w.undoStack()->index(), srcSteps = src.win.w.undoStack()->index();
        src.win.w.setMoveCopyAsker([&](CrunchWindow::MoveCopyRequest *r) {
            r->copy = false;
            r->toBook = &dst.win.w;
            return true;
        });
        src.win.w.sheetTabs()->selectOnly(1);
        src.win.w.setActiveSheet(1);
        src.win.w.sheetTabs()->selectOnly(0);
        src.win.w.setActiveSheet(0);
        src.win.told.clear();
        src.win.w.act(QStringLiteral("sheet.moveCopy"))->trigger();
        QVERIFY2(!src.win.told.isEmpty() && src.win.told.last().contains(QStringLiteral("no formats to build on")), qPrintable(src.win.told.join(QLatin1Char('|'))));
        QVERIFY(!src.win.w.loaded()->book->info().sheets[0].deleted);
        QCOMPARE(src.win.w.undoStack()->index(), srcSteps);
        QCOMPARE(dst.win.w.undoStack()->index(), dstSteps);
        QCOMPARE(dst.win.w.session()->sheetOrder().size(), 1);
    }

    // A sheet whose header has a picture is told it loses it; the drawing of the picture is not the drawing of notes.
    void aHeaderPictureIsToldAndNotTakenForNotes()
    {
        EditWindow src, dst;
        QVERIFY(src.open(bookWithHeaderPictures(QStringLiteral("<oddHeader>&amp;C&amp;G</oddHeader>"), {hfShape(QStringLiteral("CH"))}, {drawtest::pngBytes(8, 4, Qt::red)})));
        QVERIFY(dst.open(dataBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        const crunch::EditSession::SheetExport data = src.win.w.session()->exportSheet(0, src.path);
        QVERIFY(data.ok);
        QVERIFY2(data.notCopied.join(QLatin1Char('|')).contains(QStringLiteral("pictures in headers and footers")), qPrintable(data.notCopied.join(QLatin1Char('|'))));
        QVERIFY(!data.notCopied.contains(QStringLiteral("notes")));
        QVERIFY(dst.win.w.session()->checkImport(data, true).problem.contains(QStringLiteral("These will be lost:\n\u2022 Pictures in headers and footers.")));
    }

    // Sheets that go together keep reading each other: a formula of one that reads another of them reads its copy, never a link to the first file. Two and three sheets, copied and moved, in
    // either order, into a workbook with other names and into one where the names are taken; a workbook never saved needs no file for them.
    void sheetsThatGoTogetherKeepReadingEachOther()
    {
        auto place = [](EditWindow &w, const QString &name) {
            const auto &sheets = w.win.w.loaded()->book->info().sheets;
            for (int i = 0; i < int(sheets.size()); ++i)
                if (!sheets[i].deleted && sheets[i].name == name) return i;
            return -1;
        };
        auto send = [](EditWindow &from, EditWindow &to, const QSet<int> &picked, bool copy, bool reverse) {
            from.win.w.setMoveCopyAsker([&to, copy, reverse](CrunchWindow::MoveCopyRequest *r) {
                r->copy = copy;
                r->before = -1;
                r->toBook = &to.win.w;
                if (reverse) std::reverse(r->sheets.begin(), r->sheets.end());
                return true;
            });
            from.win.w.sheetTabs()->setSelectedTabs(picked);
            from.win.w.setActiveSheet(*std::min_element(picked.begin(), picked.end()));
            from.win.told.clear();
            from.win.w.act(QStringLiteral("sheet.moveCopy"))->trigger();
        };
        for (const bool copy : {true, false})
            for (const bool reverse : {false, true}) {
                const QByteArray tag = QByteArray(copy ? "copy" : "move") + (reverse ? " reversed" : " in order");
                EditWindow src, dst;
                QVERIFY2(src.open(sheetsBook()), tag.constData());
                QVERIFY(dst.open(dataBook()));
                QVERIFY(src.settle());
                QVERIFY(dst.settle());
                send(src, dst, {0, 1}, copy, reverse);
                QVERIFY(dst.settle());
                QVERIFY(src.settle());
                QVERIFY2(!src.win.told.join(QLatin1Char('|')).contains(QStringLiteral("links")), qPrintable(src.win.told.join(QLatin1Char('|'))));
                QCOMPARE(dst.win.w.calculation()->sheetCount(), 4);
                const int one = place(dst, QStringLiteral("Sheet1")), two = place(dst, QStringLiteral("Sheet2"));
                QVERIFY2(one >= 0 && two >= 0, tag.constData());
                QCOMPARE(textOf(dst, one, QStringLiteral("B1")), QStringLiteral("=Sheet2!A1+1"));
                QCOMPARE(textOf(dst, one, QStringLiteral("C1")), QStringLiteral("=SUM(Sheet2!A1:A2)"));
                QCOMPARE(textOf(dst, two, QStringLiteral("A2")), QStringLiteral("=Sheet1!A1*2"));
                QTRY_COMPARE(valueOf(dst, one, QStringLiteral("B1")), QStringLiteral("n:11"));
                QTRY_COMPARE(valueOf(dst, two, QStringLiteral("A2")), QStringLiteral("n:2"));
                QVERIFY2(saveNow(dst), qPrintable(dst.win.told.join(QLatin1Char('|'))));
                QFile file(dst.path);
                QVERIFY(file.open(QIODevice::ReadOnly));
                QMap<QString, QByteArray> parts;
                QVERIFY(jp::readZip(file.readAll(), parts));
                QVERIFY2(!parts.contains(QStringLiteral("xl/externalLinks/externalLink1.xml")), "no link to the first file");
                if (!copy) {
                    QVERIFY(src.win.w.loaded()->book->info().sheets[0].deleted);
                    QVERIFY(src.win.w.loaded()->book->info().sheets[1].deleted);
                    src.win.w.undoStack()->undo();   // (one step brings both back)
                    QVERIFY(src.settle());
                    QVERIFY(!src.win.w.loaded()->book->info().sheets[0].deleted && !src.win.w.loaded()->book->info().sheets[1].deleted);
                }
            }
        // names that are taken: the copies are called "Sheet1 (2)" and "Sheet2 (2)", and read each other by those names
        {
            EditWindow src, dst;
            QVERIFY(src.open(sheetsBook()));
            QVERIFY(dst.open(sheetsBook()));
            QVERIFY(src.settle());
            QVERIFY(dst.settle());
            send(src, dst, {0, 1}, true, false);
            QVERIFY(dst.settle());
            QCOMPARE(dst.win.w.calculation()->sheetCount(), 5);
            QCOMPARE(textOf(dst, 3, QStringLiteral("B1")), QStringLiteral("='Sheet2 (2)'!A1+1"));
            QCOMPARE(textOf(dst, 4, QStringLiteral("A2")), QStringLiteral("='Sheet1 (2)'!A1*2"));
            QTRY_COMPARE(valueOf(dst, 3, QStringLiteral("B1")), QStringLiteral("n:11"));
        }
        // three sheets, one of which reads another and itself
        {
            EditWindow src, dst;
            QVERIFY(src.open(sheetsBook()));
            QVERIFY(dst.open(dataBook()));
            QVERIFY(src.settle());
            QVERIFY(dst.settle());
            send(src, dst, {0, 1, 2}, true, true);
            QVERIFY(dst.settle());
            QCOMPARE(dst.win.w.calculation()->sheetCount(), 5);
            QCOMPARE(textOf(dst, place(dst, QStringLiteral("Sheet3")), QStringLiteral("C1")), QStringLiteral("=Sheet1!A1+Sheet3!A1"));
            QTRY_COMPARE(valueOf(dst, place(dst, QStringLiteral("Sheet3")), QStringLiteral("C1")), QStringLiteral("n:8"));
        }
        // a workbook that was never saved has no file to link to, and needs none for sheets that read only each other
        {
            EditWindow blank, dst;
            QVERIFY(blank.openBlank());
            QVERIFY(dst.open(dataBook()));
            QVERIFY(blank.settle());
            QVERIFY(dst.settle());
            QVERIFY(blank.win.w.session()->insertSheet(-1, QString()).ok);
            QVERIFY(blank.win.w.session()->type(1, 0, 0, QStringLiteral("5")).ok);
            QVERIFY(blank.win.w.session()->type(0, 0, 0, QStringLiteral("=Sheet2!A1+1")).ok);
            QVERIFY(blank.settle());
            send(blank, dst, {0, 1}, true, false);
            QVERIFY(dst.settle());
            QVERIFY2(blank.win.told.isEmpty(), qPrintable(blank.win.told.join(QLatin1Char('|'))));
            QCOMPARE(dst.win.w.calculation()->sheetCount(), 4);
            QTRY_COMPARE(valueOf(dst, 2, QStringLiteral("A1")), QStringLiteral("n:6"));
        }
    }

    // What a sheet holds inside its cells and beside them comes with it: runs of formatting inside a cell's text, sparklines made in the app (those that read other sheets are told), the cells left out
    // of Error Checking, and scenarios (those that name a number format of the first workbook are told). Saved by the app, and the saved parts hold them.
    void formattingInsideTextSparklinesIgnoredErrorsAndScenariosComeAlong()
    {
        EditWindow src, dst;
        QVERIFY(src.open(dataBook()));
        QVERIFY(dst.open(dataBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        crunch::EditSession *s = src.win.w.session();
        RichText rich;
        rich.text = QStringLiteral("text");
        FontSpec bold;
        bold.name = QStringLiteral("Calibri");
        bold.size = 11;
        bold.bold = true;
        bold.color = ColorSpec::fromRgb(0xFF0000);
        FontSpec unused = bold;
        unused.italic = true;
        rich.fonts = {unused, bold};
        rich.runs = {{0, 1}, {2, RichRun::kCellFont}};
        QVERIFY(s->setRichText(0, 1, 0, rich, QStringLiteral("Format Text")).ok);
        SparklineGroup near, far;
        near.type = SparklineGroup::Type::Column;
        near.series = ColorSpec::fromRgb(0x336699);
        near.sparklines.append({0, 4, QStringLiteral("Data!A1:B1")});
        far.sparklines.append({1, 4, QStringLiteral("Other!A1:A3")});
        QVERIFY(s->setSparklines(0, {near, far}, QStringLiteral("Create Sparklines")).ok);
        IgnoredError ignored;
        ignored.ranges.append(rangeOf(QStringLiteral("A1:B2")));
        ignored.kinds = IgnoredError::NumberStoredAsText;
        QVERIFY(s->setIgnoredErrors(0, {ignored}, QStringLiteral("Ignore")).ok);
        ScenarioList scenarios;
        scenarios.list = {Scenario{QStringLiteral("High"), QStringLiteral("Pat"), QString(), false, false, {{QStringLiteral("A1"), QStringLiteral("9")}}}};
        scenarios.sqref = QStringLiteral("A1");
        QVERIFY(s->setScenarios(0, scenarios, QStringLiteral("Scenarios")).ok);
        QVERIFY(src.settle());
        copyToOther(src, dst, 0);
        QVERIFY(dst.settle());
        const QString told = src.win.told.join(QLatin1Char('|'));
        QVERIFY2(told.contains(QStringLiteral("sparklines that read other sheets"), Qt::CaseInsensitive), qPrintable(told));
        QVERIFY2(!told.contains(QStringLiteral("scenarios")) && !told.contains(QStringLiteral("ignored")), qPrintable(told));
        QCOMPARE(dst.win.w.calculation()->sheetCount(), 3);
        crunch::EditSession *to = dst.win.w.session();
        const std::optional<RichText> got = to->richOf(2, 1, 0);
        QVERIFY(got.has_value());
        QCOMPARE(got->runs.size(), 2);
        QCOMPARE(got->fonts.size(), 1);   // (only the font a run names comes)
        QVERIFY(got->fonts[0].bold);
        QCOMPARE(got->runs[0].font, quint32(0));
        QCOMPARE(got->runs[1].font, RichRun::kCellFont);
        QCOMPARE(to->sparklinesOf(2).size(), 1);
        QCOMPARE(to->sparklinesOf(2)[0].sparklines[0].source, QStringLiteral("'Data (2)'!A1:B1"));
        QVERIFY(to->sparklinesOf(2)[0].series == ColorSpec::fromRgb(0x336699));
        QCOMPARE(to->ignoredErrorsOf(2).size(), 1);
        QCOMPARE(to->ignoredErrorsOf(2)[0].kinds, quint16(IgnoredError::NumberStoredAsText));
        QCOMPARE(to->scenariosOf(2).list.size(), 1);
        QCOMPARE(to->scenariosOf(2).list[0].name, QStringLiteral("High"));
        // the first workbook is as it was, and one Undo there takes all of it away
        QVERIFY(s->richOf(0, 1, 0).has_value());
        QCOMPARE(dst.win.w.undoStack()->undoText(), QStringLiteral("Copy Sheet to Another Workbook"));
        // saved by the app: the parts hold them
        QVERIFY2(saveNow(dst), qPrintable(dst.win.told.join(QLatin1Char('|'))));
        QFile file(dst.path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(file.readAll(), parts));
        QString all;
        for (auto it = parts.constBegin(); it != parts.constEnd(); ++it)
            if (it.key().startsWith(QStringLiteral("xl/worksheets/sheet")) || it.key() == QStringLiteral("xl/sharedStrings.xml")) all += QString::fromUtf8(it.value());
        QVERIFY2(all.contains(QStringLiteral("<ignoredError ")), qPrintable(QString::fromUtf8(parts.value(QStringLiteral("xl/worksheets/sheet3.xml")))));
        QVERIFY(all.contains(QStringLiteral("<scenario ")));
        QVERIFY(all.contains(QStringLiteral("sparkline>")));
        QVERIFY(all.contains(QStringLiteral("<r><rPr>")));
        // a scenario that names a number format of the first workbook is not carried, and is told
        ScenarioList custom = scenarios;
        custom.list[0].cells[0].numFmtId = 170;
        QVERIFY(s->setScenarios(0, custom, QStringLiteral("Scenarios")).ok);
        src.win.told.clear();
        copyToOther(src, dst, 0);
        QVERIFY(dst.settle());
        QVERIFY2(src.win.told.join(QLatin1Char('|')).contains(QStringLiteral("scenarios"), Qt::CaseInsensitive), qPrintable(src.win.told.join(QLatin1Char('|'))));
        QVERIFY(to->scenariosOf(3).list.isEmpty());
    }

    // A move never takes the sheet out before everything on it is in the other workbook. What the other workbook can't hold is said in the box, with Cancel, before anything is done; Cancel leaves both
    // workbooks as they were; OK goes on with what was said. A part the other workbook refuses that the box did not say undoes the whole move: the sheet stays, nothing is left to redo.
    void aMoveSaysWhatWillBeLostBeforeAndNeverDeletesTheSheetFirst()
    {
        EditWindow src, dst;
        QVERIFY(src.open(dataBook()));
        QVERIFY(dst.open(QByteArray("a,b\n1,2\n"), QStringLiteral("table.csv")));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        dressDataSheet(src);
        src.win.w.sheetTabs()->selectOnly(1);
        src.win.w.setActiveSheet(1);
        // the sheet that is moved has a note, a link, and a rule (the second sheet has none: the first is moved)
        src.win.w.sheetTabs()->selectOnly(0);
        src.win.w.setActiveSheet(0);
        const int dstSteps = dst.win.w.undoStack()->index(), srcSteps = src.win.w.undoStack()->index();
        QString said;
        bool seen = false;
        auto answer = [&](bool accept) {
            QTimer poll;
            poll.setInterval(20);
            QObject::connect(&poll, &QTimer::timeout, [&] {
                auto *box = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!box) return;
                auto *to = box->findChild<QComboBox *>(QStringLiteral("toBook"));
                auto *note = box->findChild<QLabel *>(QStringLiteral("toBookNote"));
                if (!to || !note) return;
                poll.stop();
                seen = true;
                to->setCurrentIndex(1);
                said = note->text();
                if (!accept && !qEnvironmentVariableIsEmpty("JC_SHOT_DIR")) {
                    applyUiTheme(1);
                    box->adjustSize();
                    saveShot(box, QStringLiteral("move-to-csv-will-be-lost"));
                }
                if (accept) box->accept();
                else box->reject();
            });
            poll.start();
            src.win.w.act(QStringLiteral("sheet.moveCopy"))->trigger();
            poll.stop();
        };
        answer(false);
        QVERIFY(seen);
        QVERIFY2(said.contains(QStringLiteral("These will be lost")) && said.contains(QStringLiteral("\u2022 Notes and links: a workbook opened from this kind of file can't hold them.\n\u2022 Conditional formats: save that workbook as an .xlsx workbook first to keep them.")), qPrintable(said));
        QVERIFY2(!said.contains(QStringLiteral("#REF!")), qPrintable(said));
        // (Cancel: nothing was done)
        QVERIFY(dst.settle());
        QCOMPARE(dst.win.w.calculation()->sheetCount(), 1);
        QCOMPARE(dst.win.w.undoStack()->index(), dstSteps);
        QCOMPARE(src.win.w.undoStack()->index(), srcSteps);
        QVERIFY(!src.win.w.loaded()->book->info().sheets[0].deleted);
        // a copy says "will not be copied" instead
        crunch::EditSession::SheetExport data = src.win.w.session()->exportSheet(0, src.path);
        QVERIFY(data.ok);
        QVERIFY(dst.win.w.session()->checkImport(data, false).problem.contains(QStringLiteral("These will not be copied")));
        QVERIFY(dst.win.w.session()->checkImport(data, true).problem.contains(QStringLiteral("These will be lost")));
        // OK: it goes on with what was said
        seen = false;
        answer(true);
        QVERIFY(seen);
        QVERIFY(dst.settle());
        QVERIFY(src.settle());
        QVERIFY2(dst.win.w.calculation()->sheetCount() == 2, qPrintable(src.win.told.join(QLatin1Char('|'))));
        QVERIFY(src.win.w.loaded()->book->info().sheets[0].deleted);
    }

    // A part the other workbook refuses that nobody was told of: a copy tells it afterward and goes on; a move is undone whole before the sheet leaves (here a name of the sheet that is no name here).
    void aMoveUndoneWhenTheOtherWorkbookRefusesAPartNotSaidBefore()
    {
        auto book = [] {
            const QByteArray data = worksheet(row(1, cell(QStringLiteral("A1"), QStringLiteral("5"))));
            const QByteArray other = worksheet(row(1, cell(QStringLiteral("A1"), QStringLiteral("100"))));
            return buildXlsx({data, other}, QByteArray(), QString(), QString(), QByteArray(), QStringList({QStringLiteral("Data"), QStringLiteral("Other")}),
                             QStringLiteral("<definedName name=\"AB12\" localSheetId=\"0\">Data!$A$1</definedName>"));
        };
        EditWindow src, dst;
        QVERIFY(src.open(book()));
        QVERIFY(dst.open(sheetsBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        const int dstSteps = dst.win.w.undoStack()->index(), srcSteps = src.win.w.undoStack()->index();
        auto send = [&](bool copy) {
            src.win.w.setMoveCopyAsker([&](CrunchWindow::MoveCopyRequest *r) {
                r->copy = copy;
                r->before = -1;
                r->toBook = &dst.win.w;
                return true;
            });
            src.win.w.sheetTabs()->selectOnly(0);
            src.win.w.setActiveSheet(0);
            src.win.told.clear();
            src.win.w.act(QStringLiteral("sheet.moveCopy"))->trigger();
        };
        send(false);
        QVERIFY(dst.settle());
        QVERIFY2(!src.win.told.isEmpty() && src.win.told.last().contains(QStringLiteral("not moved")), qPrintable(src.win.told.join(QLatin1Char('|'))));
        QVERIFY(!src.win.w.loaded()->book->info().sheets[0].deleted);
        QCOMPARE(src.win.w.undoStack()->index(), srcSteps);
        QCOMPARE(dst.win.w.calculation()->sheetCount(), 3);
        QCOMPARE(dst.win.w.undoStack()->index(), dstSteps);
        QCOMPARE(dst.win.w.undoStack()->count(), dstSteps);   // (nothing left to redo)
        QVERIFY(!dst.win.w.undoStack()->canRedo());
        // a copy goes on and tells
        send(true);
        QVERIFY(dst.settle());
        QCOMPARE(dst.win.w.calculation()->sheetCount(), 4);
        QVERIFY2(!src.win.told.isEmpty() && src.win.told.last().contains(QStringLiteral("could not be copied")), qPrintable(src.win.told.join(QLatin1Char('|'))));
    }

    // A move the other workbook refuses late leaves that workbook saving exactly as one that was never asked: the formats the sheet's look needed are taken back too (compared by the saved parts, not by steps).
    void aRefusedMoveLeavesTheOtherWorkbookSavingAsBefore()
    {
        const QByteArray data = worksheet(row(1, cell(QStringLiteral("A1"), QStringLiteral("5"))));
        const QByteArray other = worksheet(row(1, cell(QStringLiteral("A1"), QStringLiteral("100"))));
        const QByteArray book = buildXlsx({data, other}, QByteArray(), QString(), QString(), QByteArray(), QStringList({QStringLiteral("Data"), QStringLiteral("Other")}),
                                          QStringLiteral("<definedName name=\"AB12\" localSheetId=\"0\">Data!$A$1</definedName>"));
        EditWindow src, dst, control;
        QVERIFY(src.open(book));
        QVERIFY(dst.open(sheetsBook()));
        QVERIFY(control.open(sheetsBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        QVERIFY(control.settle());
        FormatChange look;
        look.italic = true;
        FillSpec fill;
        fill.pattern = PatternKind::Solid;
        fill.fg = ColorSpec::fromRgb(0x00AA33);
        look.fill = fill;
        look.fontColor = ColorSpec::fromRgb(0x3300AA);
        QVERIFY(src.win.w.session()->formatCells(0, rangeOf(QStringLiteral("A1")), look, QStringLiteral("Look")).ok);
        // (the same edit in both, so that both have something to save)
        for (EditWindow *w : {&dst, &control}) QVERIFY(w->win.w.session()->type(0, 20, 0, QStringLiteral("9")).ok);
        QVERIFY(dst.settle());
        QVERIFY(control.settle());
        const qint64 formats = dst.win.w.loaded()->book->styles().formats.size();
        src.win.w.setMoveCopyAsker([&](CrunchWindow::MoveCopyRequest *r) {
            r->copy = false;
            r->before = -1;
            r->toBook = &dst.win.w;
            return true;
        });
        src.win.w.sheetTabs()->selectOnly(0);
        src.win.w.setActiveSheet(0);
        src.win.told.clear();
        src.win.w.act(QStringLiteral("sheet.moveCopy"))->trigger();
        QVERIFY(dst.settle());
        QVERIFY2(!src.win.told.isEmpty() && src.win.told.last().contains(QStringLiteral("not moved")), qPrintable(src.win.told.join(QLatin1Char('|'))));
        QCOMPARE(qint64(dst.win.w.loaded()->book->styles().formats.size()), formats);
        QVERIFY2(saveNow(dst), qPrintable(dst.win.told.join(QLatin1Char('|'))));
        QVERIFY2(saveNow(control), qPrintable(control.win.told.join(QLatin1Char('|'))));
        Saved a, b;
        QVERIFY(a.open(dst.path));
        QVERIFY(b.open(control.path));
        QStringList names = a.package.partNames();
        names.sort();
        QStringList others = b.package.partNames();
        others.sort();
        QCOMPARE(names, others);
        for (const QString &part : names)
            if (!part.startsWith(QStringLiteral("docProps/"))) QVERIFY2(a.package.part(part) == b.package.part(part), qPrintable(part));
    }

    // The new workbook is found ready after the sheet was deleted, or after this window's workbook was replaced: nothing is put in it, no window stays, and the person is told what happened in words.
    void aSheetDeletedWhileTheNewWorkbookOpensIsToldPlainly()
    {
        EditWindow src;
        QVERIFY(src.open(dataBook()));
        QVERIFY(src.settle());
        const QSet<QWidget *> before = windowsNow();
        const int steps = src.win.w.undoStack()->index();
        sendToNew(src, {1}, false);
        QVERIFY(src.win.w.session()->deleteSheet(1).ok);
        const int afterDelete = src.win.w.undoStack()->index();
        QVERIFY(afterDelete > steps);
        QTRY_VERIFY_WITH_TIMEOUT(!src.win.told.isEmpty(), 20000);
        QVERIFY2(src.win.told.last().contains(QStringLiteral("A sheet was deleted while the new workbook was opening, so nothing was moved.")), qPrintable(src.win.told.join(QLatin1Char('|'))));
        QVERIFY2(!src.win.told.last().contains(QStringLiteral("no such sheet")), qPrintable(src.win.told.last()));
        QTRY_VERIFY(newWindows(before).isEmpty());
        QCOMPARE(src.win.w.undoStack()->index(), afterDelete);
    }

    void aWorkbookReplacedWhileTheNewWorkbookOpensGivesNothingToIt()
    {
        EditWindow src, other;
        QVERIFY(src.openBlank());
        QVERIFY(other.open(dataBook()));
        const QSet<QWidget *> before = windowsNow();
        sendToNew(src, {0}, true);
        QVERIFY(src.win.w.openFile(other.copyOfFile()));   // (the untouched blank is replaced by the file, before the new workbook is ready)
        QTRY_VERIFY_WITH_TIMEOUT(!src.win.told.isEmpty(), 20000);
        QVERIFY2(src.win.told.last().contains(QStringLiteral("closed or replaced while the new workbook was opening, so nothing was copied.")), qPrintable(src.win.told.join(QLatin1Char('|'))));
        QTRY_VERIFY(newWindows(before).isEmpty());
    }

    // A sheet with more notes than JeffCrunch changes holds only the first of them: the copy is told before, and a move says they will be lost.
    void aSheetWithMoreNotesThanAreKeptIsToldBeforeTheCopy()
    {
        QByteArray comments = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<comments xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><authors><author>Ann</author></authors><commentList>";
        for (int r = 1; r <= 20050; ++r) comments += "<comment ref=\"E" + QByteArray::number(r) + "\" authorId=\"0\" shapeId=\"0\"><text><t>n" + QByteArray::number(r) + "</t></text></comment>";
        comments += "</commentList></comments>";
        ExtraPart part;
        part.name = QStringLiteral("xl/comments1.xml");
        part.data = comments;
        part.contentType = QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.comments+xml");
        part.sheet = 0;
        part.relId = QStringLiteral("rIdC");
        part.relType = QStringLiteral("comments");
        part.relTarget = QStringLiteral("../comments1.xml");
        EditWindow src, dst;
        QVERIFY(src.open(withParts(dataBook(), {part})));
        QVERIFY(dst.open(dataBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        QVERIFY(src.win.w.session()->anchors().truncated(0));
        copyToOther(src, dst, 0);
        QVERIFY(dst.settle());
        QVERIFY2(!src.win.told.isEmpty() && src.win.told.last().contains(QStringLiteral("notes past the first"), Qt::CaseInsensitive), qPrintable(src.win.told.join(QLatin1Char('|'))));
    }

    // A copy inside the workbook has each link of the sheet once (the copy of the sheet already has them), and the note on a cell with a link comes too.
    void aCopyInTheSameWorkbookHasEachLinkOnce()
    {
        EditWindow e;
        QVERIFY(e.open(dataBook()));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        for (const char *where : {"A3", "A4"}) {
            LinkSpec link;
            link.range = rangeOf(QString::fromLatin1(where));
            link.target = QStringLiteral("https://example.org/") + QString::fromLatin1(where);
            QVERIFY(s->setLink(0, link.range, link, QStringLiteral("Link")).ok);
        }
        QVERIFY(s->setNote(0, 2, 0, QStringLiteral("on a link"), QStringLiteral("Ann"), false, QStringLiteral("Note")).ok);
        QCOMPARE(s->anchors().links(0).size(), size_t(2));
        copyHere(e, 0);
        QVERIFY(e.settle());
        QCOMPARE(s->anchors().links(2).size(), size_t(2));
        QCOMPARE(s->anchors().links(0).size(), size_t(2));
        QVERIFY(s->anchors().noteAt(2, 2, 0));
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        e.win.w.undoStack()->redo();
        QVERIFY(e.settle());
        QCOMPARE(s->anchors().links(2).size(), size_t(2));
    }

    // A copy inside the workbook keeps what the sheet has that reads other sheets or names (the copy is made whole, in the same workbook): the box and the message do not say it is left out.
    void aCopyInTheSameWorkbookDoesNotSayItLeavesOutWhatItKeeps()
    {
        EditWindow e;
        QVERIFY(e.open(dataBook(true)));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        DifferentialFormat italic;
        italic.italic = true;
        for (const char *formula : {"Other!$A$1>1", "Total>1"}) {
            CondRule rule;
            rule.type = CondRule::Type::Expression;
            rule.formula1 = QString::fromLatin1(formula);
            rule.ranges.append(rangeOf(QStringLiteral("A4")));
            QVERIFY(s->addCondRule(0, rule, italic).ok);
        }
        Validation v;
        v.type = Validation::Type::Whole;
        v.compare = Validation::Compare::Between;
        v.formula1 = QStringLiteral("Total");
        v.formula2 = QStringLiteral("Other!$A$1");
        v.ranges.push_back(rangeOf(QStringLiteral("A5")));
        QVERIFY(s->setValidations(0, {v}, QStringLiteral("Validation")).ok);
        AutoFilter filter;
        filter.ref = rangeOf(QStringLiteral("A1:C5"));
        FilterColumn column;
        column.kind = FilterColumn::Kind::Color;
        column.column = 0;
        column.color = ColorSpec::fromRgb(0xFF0000);
        filter.columns.append(column);
        QVERIFY(s->setFilter(0, filter, QStringLiteral("Filtering")).ok);
        ScenarioList scenarios;
        scenarios.list = {Scenario{QStringLiteral("Low"), QString(), QString(), false, false, {{QStringLiteral("B2"), QStringLiteral("1"), false, false, 170}}}};
        scenarios.sqref = QStringLiteral("B2");
        QVERIFY(s->setScenarios(0, scenarios, QStringLiteral("Scenarios")).ok);
        LinkSpec link;
        link.range = rangeOf(QStringLiteral("A7"));
        link.location = QStringLiteral("Other!A1");
        QVERIFY(s->setLink(0, link.range, link, QStringLiteral("Link")).ok);
        QVERIFY(e.settle());
        const crunch::EditSession::SheetExport data = s->exportSheet(0, e.win.w.filePath(), QStringList(), QStringList(), true);
        QVERIFY(data.ok);
        QVERIFY2(data.notCopied.isEmpty(), qPrintable(data.notCopied.join(QLatin1Char('|'))));
        const QString note = noteOfTheBoxForACopyHere(e, 0);
        QVERIFY2(note.isEmpty(), qPrintable(note));
        copyHere(e, 0);
        QVERIFY(e.settle());
        QVERIFY2(e.win.told.isEmpty(), qPrintable(e.win.told.join(QLatin1Char('|'))));
        QCOMPARE(s->condRules(3).size(), 2);
        QCOMPARE(s->validationsOf(3).size(), 1);
        QCOMPARE(e.win.w.calculation()->autoFilterOf(3).columns.size(), 1);
        QCOMPARE(s->scenariosOf(3).list.size(), 1);
        QCOMPARE(s->anchors().links(3).size(), size_t(1));
    }

    // The box note for a copy inside the workbook is made in one pass over the names: 40,000 names of the sheet are no more work than 40,000 (not 40,000 times 40,000).
    void aCopyInTheSameWorkbookPreparesManyNamesInOnePass()
    {
        QString names;
        for (int i = 0; i < 40000; ++i) names += QStringLiteral("<definedName name=\"N%1\" localSheetId=\"0\">Data!$A$1</definedName>").arg(i);
        EditWindow e;
        QVERIFY(e.open(dataBook(false, names)));
        QVERIFY(e.settle());
        QElapsedTimer clock;
        clock.start();
        const QString note = noteOfTheBoxForACopyHere(e, 0);
        const qint64 took = clock.elapsed();
        qInfo() << "box note for 40000 names took ms:" << took;
        QVERIFY2(note.isEmpty(), qPrintable(note));
        QVERIFY2(took < 8000, qPrintable(QString::number(took)));
    }

    // What the message says for what a copy inside the workbook could not put in reads as a sentence ("the name", not "the the name"), and lists no more than five of them, then how many more.
    void aCopyInTheSameWorkbookTellsWhatItCouldNotPutInInWords()
    {
        QString names;
        for (int i = 1; i <= 8; ++i) names += QStringLiteral("<definedName name=\"ZZZ%1\" localSheetId=\"0\">Data!$A$1</definedName>").arg(i);
        EditWindow e;
        QVERIFY(e.open(dataBook(false, names)));
        QVERIFY(e.settle());
        copyHere(e, 0);
        QVERIFY(e.settle());
        const QString told = e.win.told.join(QLatin1Char('|'));
        QVERIFY2(told.contains(QStringLiteral("The copy does not have the name ZZZ")), qPrintable(told));
        QVERIFY2(!told.contains(QStringLiteral("the the")), qPrintable(told));
        QCOMPARE(told.count(QStringLiteral("the name ZZZ")), 5);
        QVERIFY2(told.contains(QStringLiteral("and 3 more")), qPrintable(told));
    }

    // Choosing a copy inside the workbook says, in the box and before anything is made, what the copy will not have (here: notes past what the program holds), and Cancel changes nothing.
    void aCopyInTheSameWorkbookSaysBeforehandWhatItLeavesOut()
    {
        QByteArray comments = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<comments xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><authors><author>Ann</author></authors><commentList>";
        for (int r = 1; r <= 20050; ++r) comments += "<comment ref=\"E" + QByteArray::number(r) + "\" authorId=\"0\" shapeId=\"0\"><text><t>n" + QByteArray::number(r) + "</t></text></comment>";
        comments += "</commentList></comments>";
        ExtraPart part;
        part.name = QStringLiteral("xl/comments1.xml");
        part.data = comments;
        part.contentType = QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.comments+xml");
        part.sheet = 0;
        part.relId = QStringLiteral("rIdC");
        part.relType = QStringLiteral("comments");
        part.relTarget = QStringLiteral("../comments1.xml");
        EditWindow e;
        QVERIFY(e.open(withParts(dataBook(), {part})));
        QVERIFY(e.settle());
        e.win.w.sheetTabs()->selectOnly(0);
        e.win.w.setActiveSheet(0);
        const int steps = e.win.w.undoStack()->index();
        QString said, before;
        QTimer poll;
        poll.setInterval(20);
        QObject::connect(&poll, &QTimer::timeout, [&] {
            auto *box = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            auto *note = box ? box->findChild<QLabel *>(QStringLiteral("toBookNote")) : nullptr;
            auto *copy = box ? box->findChild<QCheckBox *>(QStringLiteral("makeCopy")) : nullptr;
            if (!note || !copy) return;
            poll.stop();
            before = note->text();
            copy->setChecked(true);
            said = note->text();
            box->reject();
        });
        poll.start();
        e.win.w.act(QStringLiteral("sheet.moveCopy"))->trigger();
        poll.stop();
        QVERIFY(before.isEmpty());
        QVERIFY2(said.contains(QStringLiteral("The copy will not have the notes past the first")) && said.contains(QStringLiteral("Cancel")), qPrintable(said));
        QCOMPARE(e.win.w.undoStack()->index(), steps);
        QCOMPARE(e.win.w.calculation()->sheetCount(), 2);
    }

    // A note keeps the place and size of its box in a copy.
    void aNoteKeepsItsBoxInACopy()
    {
        EditWindow src, dst;
        QVERIFY(src.open(dataBook()));
        QVERIFY(dst.open(dataBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        crunch::EditSession *s = src.win.w.session();
        QVERIFY(s->setNote(0, 0, 0, QStringLiteral("hello"), QStringLiteral("Ann"), true, QStringLiteral("Note")).ok);
        const NoteBox box = {true, 0, 2, 5, 10, 3, 4, 8, 20};
        QVERIFY(s->setNoteBox(0, 0, 0, box, QStringLiteral("Size")).ok);
        const int made = dst.win.w.calculation()->sheetCount();
        copyToOther(src, dst, 0);
        QVERIFY(dst.settle());
        const NoteInfo *copied = dst.win.w.session()->anchors().noteAt(made, 0, 0);
        QVERIFY(copied);
        QVERIFY(copied->box == box);
    }

    // The Move or Copy Sheet box lists this workbook, the other open ones, and "(new workbook)", asks whether to copy them or leave the originals, and says before it happens what a copy leaves behind and what a move does.
    // With JC_SHOT_DIR set, pictures of the box are kept there.
    void theMoveOrCopyBoxOffersTheOtherWorkbooksAndANewOne()
    {
        EditWindow src, dst;
        QVERIFY(src.open(dataBook()));
        QVERIFY(dst.open(sheetsBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        src.win.w.sheetTabs()->selectOnly(0);
        src.win.w.setActiveSheet(0);
        QStringList items;
        QString copyText, noteDst, noteNew, noteCopy;
        bool seen = false;
        QTimer poll;
        poll.setInterval(20);
        QObject::connect(&poll, &QTimer::timeout, [&] {
            auto *box = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!box) return;
            auto *to = box->findChild<QComboBox *>(QStringLiteral("toBook"));
            auto *note = box->findChild<QLabel *>(QStringLiteral("toBookNote"));
            auto *copy = box->findChild<QCheckBox *>(QStringLiteral("makeCopy"));
            if (!to || !note || !copy) return;
            poll.stop();
            seen = true;
            for (int i = 0; i < to->count(); ++i) items << to->itemText(i);
            copyText = copy->text();
            to->setCurrentIndex(1);
            noteDst = note->text();
            if (!qEnvironmentVariableIsEmpty("JC_SHOT_DIR")) {
                applyUiTheme(1);
                box->adjustSize();
                saveShot(box, QStringLiteral("move-copy-to-workbook"));
            }
            to->setCurrentIndex(2);
            noteNew = note->text();
            if (!qEnvironmentVariableIsEmpty("JC_SHOT_DIR")) {
                box->adjustSize();
                saveShot(box, QStringLiteral("move-copy-to-new-workbook"));
            }
            copy->setChecked(true);
            noteCopy = note->text();
            box->reject();
        });
        poll.start();
        src.win.w.act(QStringLiteral("sheet.moveCopy"))->trigger();
        poll.stop();
        QVERIFY(seen);
        QCOMPARE(items.size(), 3);
        QCOMPARE(items.first(), QStringLiteral("(this workbook)"));
        QCOMPARE(items.last(), QStringLiteral("(new workbook)"));
        QVERIFY2(copyText.contains(QStringLiteral("Copy them")), qPrintable(copyText));
        QVERIFY2(noteDst.contains(QStringLiteral("become links")), qPrintable(noteDst));
        QVERIFY2(noteDst.contains(QStringLiteral("taken out of this workbook")), qPrintable(noteDst));
        QVERIFY2(noteNew.contains(QStringLiteral("taken out of this workbook")) && noteNew.contains(QStringLiteral("become links")), qPrintable(noteNew));
        QVERIFY2(!noteDst.contains(QStringLiteral("#REF!")) && !noteNew.contains(QStringLiteral("#REF!")), qPrintable(noteNew));
        QVERIFY2(!noteCopy.contains(QStringLiteral("taken out")), qPrintable(noteCopy));
        QCOMPARE(src.win.w.calculation()->sheetCount(), 2);   // (cancelled: nothing was done)
    }

    // Pictures of the box for a .csv target (move and copy), a new workbook, and an ordinary workbook, in English and in the two languages with the longest words in the box. Only with JC_SHOT_DIR set.
    void theMoveOrCopyBoxPicturesInThreeLanguages()
    {
        if (qEnvironmentVariableIsEmpty("JC_SHOT_DIR")) QSKIP("pictures are made only when JC_SHOT_DIR is set");
        applyUiTheme(1);
        for (const QString &lang : {QStringLiteral("en"), QStringLiteral("fr"), QStringLiteral("it")}) {
            QTranslator translator;
            if (lang != QLatin1String("en")) {
                QVERIFY(translator.load(jp::dataFolder(QStringLiteral("i18n")) + QStringLiteral("/jeffoffice_%1.qm").arg(lang)));
                QVERIFY(QCoreApplication::installTranslator(&translator));
            }
            EditWindow src, csv, plain;
            QVERIFY(src.open(dataBook()));
            QVERIFY(csv.open(QByteArray("a,b\n1,2\n"), QStringLiteral("table.csv")));
            QVERIFY(plain.open(sheetsBook()));
            QVERIFY(src.settle());
            QVERIFY(csv.settle());
            QVERIFY(plain.settle());
            dressDataSheet(src);
            src.win.w.sheetTabs()->selectOnly(0);
            src.win.w.setActiveSheet(0);
            struct Shot {
                int target;   // the box's choice: 1 the first other workbook, 2 the next, and so on
                bool copy;
                const char *name;
            };
            // (the other workbooks are listed in the order the windows are found: the choice is made by name below)
            for (const Shot &shot : {Shot{0, false, "csv-move"}, Shot{0, true, "csv-copy"}, Shot{1, false, "new-move"}, Shot{2, false, "ordinary-move"}}) {
                bool seen = false;
                QTimer poll;
                poll.setInterval(20);
                QObject::connect(&poll, &QTimer::timeout, [&] {
                    auto *box = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                    if (!box) return;
                    auto *to = box->findChild<QComboBox *>(QStringLiteral("toBook"));
                    auto *copy = box->findChild<QCheckBox *>(QStringLiteral("makeCopy"));
                    if (!to || !copy) return;
                    poll.stop();
                    seen = true;
                    copy->setChecked(shot.copy);
                    int at = -1;
                    const QString want = shot.target == 0 ? QStringLiteral("table.csv") : shot.target == 1 ? QStringLiteral("(new workbook)") : QStringLiteral("book.xlsx");
                    for (int i = 1; i < to->count(); ++i)
                        if (to->itemText(i) == want) at = i;
                    if (at > 0) to->setCurrentIndex(at);
                    box->adjustSize();
                    saveShot(box, QStringLiteral("%1-%2").arg(QLatin1String(shot.name), lang));
                    box->reject();
                });
                poll.start();
                src.win.w.act(QStringLiteral("sheet.moveCopy"))->trigger();
                poll.stop();
                QVERIFY2(seen, shot.name);
            }
            QCoreApplication::removeTranslator(&translator);
        }
    }

    // A workbook open for reading only can be copied from but not to.
    void aWorkbookOpenForReadingOnlyIsCopiedFromNotTo()
    {
        EditWindow src, dst;
        QVERIFY(src.open(dataBook()));
        QVERIFY(dst.open(sheetsBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        src.win.w.setReadOnly(true);
        copyToOther(src, dst, 0);
        QVERIFY(dst.settle());
        QCOMPARE(dst.win.w.calculation()->sheetCount(), 4);
        dst.win.w.undoStack()->undo();
        dst.win.w.setReadOnly(true);
        src.win.w.setReadOnly(false);
        src.win.told.clear();
        copyToOther(src, dst, 0);
        QCOMPARE(dst.win.w.calculation()->sheetCount(), 3);
        QVERIFY2(!src.win.told.isEmpty(), "the person is told");
    }

    // The names a copy's formulas could not carry are said, and the cells keep their values: a formula that uses a name of the workbook comes as the value it shows.
    void aFormulaThatUsesANameComesAsItsValue()
    {
        EditWindow src, dst;
        QVERIFY(src.open(dataBook(true)));
        QVERIFY(dst.open(sheetsBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        const crunch::EditSession::SheetExport data = src.win.w.session()->exportSheet(2, src.path);
        QVERIFY(data.ok);
        QCOMPARE(data.frozen, qint64(1));
        const crunch::EditSession::Outcome o = dst.win.w.session()->checkImport(data);
        QVERIFY2(o.ok && o.problem.contains(QStringLiteral("use names of the other workbook")) && o.problem.contains(QStringLiteral("1 cell comes as the value it shows")), qPrintable(o.problem));
        QVERIFY(dst.win.w.session()->importSheet(data, -1, QString()).ok);
        QVERIFY(dst.settle());
        QCOMPARE(valueOf(dst, 3, QStringLiteral("A1")), QStringLiteral("n:100"));
        QCOMPARE(textOf(dst, 3, QStringLiteral("A1")), QStringLiteral("100"));
    }

    // Every cell a spill fills comes as the value it shows (not only the cell with the formula), and the box counts them all, naming only what was there (an array or a spill).
    void aSpillIsCopiedAsItsValues()
    {
        EditWindow src, dst;
        QVERIFY(src.open(dataBook()));
        QVERIFY(dst.open(dataBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        QVERIFY(src.win.w.session()->type(0, 5, 5, QStringLiteral("=SEQUENCE(3)")).ok);
        QVERIFY(src.settle());
        QCOMPARE(valueOf(src, 0, QStringLiteral("F8")), QStringLiteral("n:3"));
        const int made = dst.win.w.calculation()->sheetCount();
        copyToOther(src, dst, 0);
        QVERIFY(dst.settle());
        QVERIFY2(src.win.told.size() == 1 && src.win.told.last().contains(QStringLiteral("3 ")) && src.win.told.last().contains(QStringLiteral("are part of an array or a spill")), qPrintable(src.win.told.join(QLatin1Char('|'))));
        QVERIFY2(!src.win.told.last().contains(QStringLiteral("names")) && !src.win.told.last().contains(QStringLiteral("tables")), qPrintable(src.win.told.last()));
        for (const char *ref : {"F6", "F7", "F8"}) QCOMPARE(textOf(dst, made, QString::fromLatin1(ref)), QString::number(QString::fromLatin1(ref).mid(1).toInt() - 5));
        QCOMPARE(valueOf(dst, made, QStringLiteral("F8")), QStringLiteral("n:3"));
        QVERIFY2(saveNow(dst), qPrintable(dst.win.told.join(QLatin1Char('|'))));
        Saved f;
        QVERIFY(f.open(dst.path));
        QCOMPARE(f.shown(made, QStringLiteral("F7")), QStringLiteral("n:2"));
        QCOMPARE(f.shown(made, QStringLiteral("F8")), QStringLiteral("n:3"));
    }

    // How a sheet is shown comes with it: held rows and columns, zoom, gridlines, headings, zeros, the way it reads, and its default sizes (rows with no size of their own stay as tall).
    void aCopiedSheetIsShownAsTheOriginalWas()
    {
        EditWindow src, dst;
        QVERIFY(src.open(viewBook()));
        QVERIFY(dst.open(dataBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        const int made = dst.win.w.calculation()->sheetCount();
        copyToOther(src, dst, 0);
        QVERIFY(dst.settle());
        auto checkView = [&](const SheetView &v, const SheetFormat &f, const QString &where) {
            QVERIFY2(!v.showGridLines && !v.showHeadings && !v.showZeros && v.rightToLeft, qPrintable(where));
            QVERIFY2(v.zoom == 150 && v.frozen && v.frozenRows == 2 && v.frozenCols == 1, qPrintable(where));
            QVERIFY2(f.defaultRowHeight == 21 && f.defaultColWidth == 12 && f.customHeight, qPrintable(where));
        };
        checkView(dst.win.w.calculation()->sheet(made).view, dst.win.w.calculation()->sheet(made).format, QStringLiteral("in the second workbook"));
        // the window shows it so
        dst.win.w.setActiveSheet(made);
        QCOMPARE(dst.view()->viewState().frozenRows, qint64(2));
        QCOMPARE(dst.view()->viewState().frozenCols, qint64(1));
        QVERIFY(!dst.view()->showGridlines());
        QVERIFY(!dst.view()->showHeadings());
        // Undo takes it away, Redo gives it back
        dst.win.w.undoStack()->undo();
        QVERIFY(dst.settle());
        dst.win.w.undoStack()->redo();
        QVERIFY(dst.settle());
        checkView(dst.win.w.calculation()->sheet(made).view, dst.win.w.calculation()->sheet(made).format, QStringLiteral("after Redo"));
        // saved by the second workbook's own save and read again
        QVERIFY2(saveNow(dst), qPrintable(dst.win.told.join(QLatin1Char('|'))));
        Saved f;
        QVERIFY(f.open(dst.path));
        Sheet back;
        QVERIFY(f.book.readSheet(made, &back));
        checkView(back.view, back.format, QStringLiteral("in the saved file"));
    }

    // A shape made in this session, not yet in any file, goes with the sheet like one the file had, and the box does not name it.
    void aShapeMadeInThisSessionGoesWithTheCopy()
    {
        EditWindow src, dst;
        QVERIFY(src.open(dataBook()));
        QVERIFY(dst.open(dataBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        copyToOther(src, dst, 0);
        QVERIFY2(src.win.told.size() == 1 && !src.win.told.last().contains(QStringLiteral("shapes")), qPrintable(src.win.told.join(QLatin1Char('|'))));
        dst.win.w.undoStack()->undo();
        src.win.told.clear();
        QVERIFY(src.win.w.insertShape(QStringLiteral("rect")));
        QVERIFY(src.settle());
        copyToOther(src, dst, 0);
        QVERIFY(dst.settle());
        QVERIFY2(!src.win.told.last().contains(QStringLiteral("shapes"), Qt::CaseInsensitive), qPrintable(src.win.told.join(QLatin1Char('|'))));
        QCOMPARE(objectsOf(dst.win.w, 2).size(), 1);
    }

    // The direction of a diagonal border goes with its look, into the second workbook and through its save.
    void aDiagonalBorderKeepsItsDirection()
    {
        EditWindow src, dst;
        QVERIFY(src.open(lookBook()));
        QVERIFY(dst.open(dataBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        const int made = dst.win.w.calculation()->sheetCount();
        copyToOther(src, dst, 0);
        QVERIFY(dst.settle());
        auto direction = [](const Styles &styles, quint32 xf) { return QStringLiteral("%1%2").arg(styles.border(styles.format(xf).border).diagonalUp ? 'u' : '-').arg(styles.border(styles.format(xf).border).diagonalDown ? 'd' : '-'); };
        const Styles &now = dst.win.w.loaded()->book->styles();
        QCOMPARE(direction(now, dst.win.w.calculation()->content(made, 0, 0).style), QStringLiteral("u-"));
        QCOMPARE(direction(now, dst.win.w.calculation()->content(made, 1, 0).style), QStringLiteral("-d"));
        QVERIFY2(saveNow(dst), qPrintable(dst.win.told.join(QLatin1Char('|'))));
        Saved f;
        QVERIFY(f.open(dst.path));
        Sheet back;
        QVERIFY(f.book.readSheet(made, &back));
        QCOMPARE(direction(f.book.styles(), at(back, QStringLiteral("A1"))->style), QStringLiteral("u-"));
        QCOMPARE(direction(f.book.styles(), at(back, QStringLiteral("A2"))->style), QStringLiteral("-d"));
    }

    // The formats are asked for room before any is added: a workbook that has room for fewer than the sheet's looks refuses in words, with no format added, no sheet, and no step; one that has room
    // takes them, and what Undo leaves is those formats only (Redo adds no more).
    void aWorkbookCloseToItsFormatLimitIsAskedFirst()
    {
        auto fillTo = [](Workbook &book, qint64 formats) {
            for (int n = 0; qint64(book.styles().formats.size()) < formats && n < 70000; ++n) {
                FormatChange c;
                c.indent = n % 256;
                c.rotation = n / 256;
                book.formatWith(0, c);
            }
            return qint64(book.styles().formats.size()) == formats;
        };
        EditWindow src, tight, roomy;
        QVERIFY(src.open(lookBook()));
        QVERIFY(tight.open(dataBook()));
        QVERIFY(roomy.open(dataBook()));
        QVERIFY(src.settle());
        QVERIFY(tight.settle());
        QVERIFY(roomy.settle());
        // room for two, and the sheet has three looks
        Workbook &closed = *tight.win.w.loaded()->book;
        QVERIFY(fillTo(closed, kMaxCellFormatsWritten - 2));
        const int sheets = tight.win.w.calculation()->sheetCount();
        const int steps = tight.win.w.undoStack()->count();
        copyToOther(src, tight, 0);
        QVERIFY2(!src.win.told.isEmpty() && src.win.told.last().contains(QStringLiteral("Nothing was copied")), qPrintable(src.win.told.join(QLatin1Char('|'))));
        QCOMPARE(tight.win.w.calculation()->sheetCount(), sheets);
        QCOMPARE(tight.win.w.undoStack()->count(), steps);
        QCOMPARE(qint64(closed.styles().formats.size()), kMaxCellFormatsWritten - 2);
        // room for three
        src.win.told.clear();
        Workbook &room = *roomy.win.w.loaded()->book;
        QVERIFY(fillTo(room, kMaxCellFormatsWritten - 3));
        const int count = roomy.win.w.calculation()->sheetCount();
        copyToOther(src, roomy, 0);
        QVERIFY2(src.win.told.isEmpty() || !src.win.told.last().contains(QStringLiteral("Nothing was copied")), qPrintable(src.win.told.join(QLatin1Char('|'))));
        QVERIFY(roomy.settle());
        QCOMPARE(roomy.win.w.calculation()->sheetCount(), count + 1);
        const qint64 after = room.styles().formats.size();
        QVERIFY(after <= kMaxCellFormatsWritten && after > kMaxCellFormatsWritten - 3);
        roomy.win.w.undoStack()->undo();
        QVERIFY(roomy.settle());
        QCOMPARE(roomy.win.w.calculation()->sheetCount(), count);
        QCOMPARE(qint64(room.styles().formats.size()), after);   // (what Undo leaves: those formats, no more)
        roomy.win.w.undoStack()->redo();
        QVERIFY(roomy.settle());
        QCOMPARE(qint64(room.styles().formats.size()), after);
        QCOMPARE(roomy.win.w.calculation()->sheetCount(), count + 1);
    }

    // A sheet is counted by the cells that hold something, not by the rows and columns they reach: one cell far from the rest copies though the rows times the columns come to billions.
    void aSparseSheetIsCountedByItsCells()
    {
        struct Cap {
            Cap() { crunch::EditSession::setTransferCapForTest(5); }
            ~Cap() { crunch::EditSession::setTransferCapForTest(0); }
        } cap;
        const QByteArray far = worksheet(row(1, cell(QStringLiteral("A1"), QStringLiteral("1"))) + row(1048576, cell(QStringLiteral("XFD1048576"), QStringLiteral("42"))));
        EditWindow src, dst;
        QVERIFY(src.open(buildXlsx({far, worksheet(QString())})));
        QVERIFY(dst.open(dataBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        const int made = dst.win.w.calculation()->sheetCount();
        copyToOther(src, dst, 0);
        QVERIFY2(src.win.told.isEmpty() || !src.win.told.last().contains(QStringLiteral("larger")), qPrintable(src.win.told.join(QLatin1Char('|'))));
        QVERIFY(dst.settle());
        QCOMPARE(dst.win.w.calculation()->sheetCount(), made + 1);
        QCOMPARE(valueOf(dst, made, QStringLiteral("XFD1048576")), QStringLiteral("n:42"));
        // and the count of cells still holds: six cells are over the cap of five
        src.win.told.clear();
        QVERIFY(src.win.w.session()->type(0, 1, 0, QStringLiteral("2")).ok);
        QVERIFY(src.win.w.session()->type(0, 2, 0, QStringLiteral("3")).ok);
        QVERIFY(src.win.w.session()->type(0, 3, 0, QStringLiteral("4")).ok);
        QVERIFY(src.win.w.session()->type(0, 4, 0, QStringLiteral("5")).ok);
        const crunch::EditSession::SheetExport six = src.win.w.session()->exportSheet(0, src.path);
        QVERIFY2(!six.ok && six.problem.contains(QStringLiteral("more cells")), qPrintable(six.problem));
    }

    // A formula that reads a third workbook comes as the value it shows, and the box says exactly that (not "names or tables"); a "[" in a text in quotes is no link and the formula stays a formula.
    void aFormulaThatReadsAThirdWorkbookComesAsItsValue()
    {
        EditWindow src, dst;
        QVERIFY(src.open(thirdBook()));
        QVERIFY(dst.open(dataBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        const int made = dst.win.w.calculation()->sheetCount();
        copyToOther(src, dst, 0);
        QVERIFY(dst.settle());
        QVERIFY2(src.win.told.size() == 1 && src.win.told.last().contains(QStringLiteral("1 cell comes as the value it shows")) && src.win.told.last().contains(QStringLiteral("read cells of a third workbook")), qPrintable(src.win.told.join(QLatin1Char('|'))));
        QVERIFY2(!src.win.told.last().contains(QStringLiteral("names")) && !src.win.told.last().contains(QStringLiteral("tables")), qPrintable(src.win.told.last()));
        QCOMPARE(textOf(dst, made, QStringLiteral("B1")), QStringLiteral("7"));
        QCOMPARE(valueOf(dst, made, QStringLiteral("B1")), QStringLiteral("n:7"));
        QCOMPARE(textOf(dst, made, QStringLiteral("C1")), QStringLiteral("=\"a[b]\"&A1"));   // (still a formula)
        QCOMPARE(textOf(dst, made, QStringLiteral("D1")), QStringLiteral("=[1]Other!A1+1"));   // (and the one that reads another sheet is still the link)
    }

    // A workbook with a file and changes that are not saved is not refused: the links name its saved file, the box says so in a sentence, and the copy shows what the open workbook shows now. One
    // that was never saved is refused (it has no file to name).
    void aSourceWithUnsavedChangesIsCopiedWithLinksToItsSavedFile()
    {
        EditWindow src, dst;
        QVERIFY(src.open(dataBook()));
        QVERIFY(dst.open(dataBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        QVERIFY(src.win.w.session()->type(1, 0, 0, QStringLiteral("9")).ok);   // (Other!A1: not saved)
        QVERIFY(src.settle());
        QVERIFY(src.win.w.session()->isModified());
        const int made = dst.win.w.calculation()->sheetCount();
        copyToOther(src, dst, 0);
        QVERIFY(dst.settle());
        QVERIFY2(src.win.told.size() == 1 && src.win.told.last().contains(QStringLiteral("The copy shows the values book.xlsx has now.")) && src.win.told.last().contains(QStringLiteral("so save book.xlsx to keep these values")), qPrintable(src.win.told.join(QLatin1Char('|'))));
        QCOMPARE(dst.win.w.calculation()->sheetCount(), made + 1);
        QCOMPARE(textOf(dst, made, QStringLiteral("C1")), QStringLiteral("=[1]Other!A1+1"));
        QTRY_COMPARE(valueOf(dst, made, QStringLiteral("C1")), QStringLiteral("n:10"));   // (the open workbook's 9, plus 1: not the file's 100)
    }

    // One rule for a copy's values: the cell and the link part's cache both hold what the open workbook shows now, whether or not it has changes that are not saved (the values a program reads from
    // the saved copy without updating its links are the cell's own).
    void theLinkPartHoldsTheValuesTheCellShows()
    {
        for (const bool unsaved : {false, true}) {
            EditWindow src, dst;
            QVERIFY(src.open(dataBook()));
            QVERIFY(dst.open(dataBook()));
            QVERIFY(src.settle());
            QVERIFY(dst.settle());
            if (unsaved) {
                QVERIFY(src.win.w.session()->type(1, 0, 0, QStringLiteral("200")).ok);   // (Other!A1: not saved)
                QVERIFY(src.settle());
                QVERIFY(src.win.w.session()->isModified());
            }
            const int made = dst.win.w.calculation()->sheetCount();
            copyToOther(src, dst, 0);
            QVERIFY(dst.settle());
            const QString shown = unsaved ? QStringLiteral("n:201") : QStringLiteral("n:101");
            QTRY_COMPARE(valueOf(dst, made, QStringLiteral("C1")), shown);
            QVERIFY2(saveNow(dst), qPrintable(dst.win.told.join(QLatin1Char('|'))));
            QFile file(dst.path);
            QVERIFY(file.open(QIODevice::ReadOnly));
            QMap<QString, QByteArray> parts;
            QVERIFY(jp::readZip(file.readAll(), parts));
            file.close();
            const QString link = QString::fromUtf8(parts.value(QStringLiteral("xl/externalLinks/externalLink1.xml")));
            QVERIFY2(link.contains(QStringLiteral("<v>%1</v>").arg(unsaved ? 200 : 100)), qPrintable(link));
            QVERIFY2(!link.contains(QStringLiteral("<v>%1</v>").arg(unsaved ? 100 : 200)), qPrintable(link));
            Saved f;
            QVERIFY(f.open(dst.path));
            QCOMPARE(f.shown(made, QStringLiteral("C1")), shown);
        }
    }

    // The box's sentence about the cells that come as values reads right at one and at many, and its list has the last comma whatever the system's language does with lists.
    void theBoxCountsTheValueCellsAndJoinsItsListWithOxfordCommas()
    {
        PinnedLocale pin(QLocale(QLocale::English, QLocale::UnitedKingdom));
        EditWindow src, dst;
        QVERIFY(src.open(dataBook()));
        QVERIFY(dst.open(dataBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        crunch::EditSession::SheetExport data = src.win.w.session()->exportSheet(0, src.path);
        QVERIFY(data.ok);
        data.frozen = 1;
        data.frozenKinds = QStringList{QStringLiteral("aa")};
        QString said = dst.win.w.session()->checkImport(data).problem;
        QVERIFY2(said.contains(QStringLiteral("1 cell comes as the value it shows, not as a formula: one of those that aa.")), qPrintable(said));
        data.frozenKinds = QStringList{QStringLiteral("aa"), QStringLiteral("bb")};
        said = dst.win.w.session()->checkImport(data).problem;
        QVERIFY2(said.contains(QStringLiteral("one of those that aa and bb.")), qPrintable(said));
        data.frozen = 4;
        data.frozenKinds = QStringList{QStringLiteral("aa"), QStringLiteral("bb"), QStringLiteral("cc"), QStringLiteral("dd")};
        said = dst.win.w.session()->checkImport(data).problem;
        QVERIFY2(said.contains(QStringLiteral("4 ")) && said.contains(QStringLiteral("that aa, bb, cc, and dd.")), qPrintable(said));   // (the plural wording comes with the forms file)
        data.frozenKinds.clear();
        said = dst.win.w.session()->checkImport(data).problem;
        QVERIFY2(said.contains(QStringLiteral("4 ")) && !said.contains(QStringLiteral("one of those")), qPrintable(said));
    }

    // A copied link behaves as a link typed in the second workbook does, when the first workbook's cell changes and is saved: the same value, whichever it is.
    void aCopiedLinkBehavesAsATypedLinkDoes()
    {
        EditWindow src, dst;
        QVERIFY(src.open(dataBook()));
        QVERIFY(dst.open(dataBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        const int made = dst.win.w.calculation()->sheetCount();
        copyToOther(src, dst, 0);
        QVERIFY(dst.settle());
        QTRY_COMPARE(valueOf(dst, made, QStringLiteral("C1")), QStringLiteral("n:101"));
        // a link typed in the same workbook, to the same cell of the open workbook
        QVERIFY(dst.win.w.session()->type(made, 5, 0, QStringLiteral("=[book.xlsx]Other!A1+1")).ok);
        QVERIFY(dst.settle());
        QTRY_COMPARE(valueOf(dst, made, QStringLiteral("A6")), QStringLiteral("n:101"));
        // the first workbook's cell changes, and is saved
        QVERIFY(src.win.w.session()->type(1, 0, 0, QStringLiteral("200")).ok);
        QVERIFY(src.settle());
        QVERIFY2(saveNow(src), "the first workbook is saved");
        QVERIFY(dst.settle());
        for (int turns = 0; turns < 20; ++turns) QCoreApplication::processEvents();
        QCOMPARE(valueOf(dst, made, QStringLiteral("C1")), valueOf(dst, made, QStringLiteral("A6")));
        // (neither follows the first workbook's saved file by itself: both keep what they showed until the links are updated)
        QCOMPARE(valueOf(dst, made, QStringLiteral("C1")), QStringLiteral("n:101"));
    }

    // Several sheets are copied all or none: when the second is refused, the first is not put in; a workbook closed while the sheets were being chosen is told in words and nothing is copied.
    void severalSheetsAreCopiedAllOrNone()
    {
        EditWindow src, dst;
        QVERIFY(src.open(dataBook(true)));
        QVERIFY(dst.open(dataBook()));
        QVERIFY(src.settle());
        QVERIFY(dst.settle());
        // a block of sheets in a formula of the second sheet that is picked is refused
        QVERIFY(src.win.w.session()->type(1, 3, 0, QStringLiteral("=SUM(Data:Third!A1)")).ok);
        QVERIFY(src.settle());
        const int sheets = dst.win.w.calculation()->sheetCount();
        const int steps = dst.win.w.undoStack()->count();
        copyManyToOther(src, &dst, QSet<int>({0, 1}));
        QVERIFY2(!src.win.told.isEmpty() && src.win.told.last().contains(QStringLiteral("block of sheets")), qPrintable(src.win.told.join(QLatin1Char('|'))));
        QCOMPARE(dst.win.w.calculation()->sheetCount(), sheets);
        QCOMPARE(dst.win.w.undoStack()->count(), steps);
        // both pass when the refused one is taken away: one step of Undo for the two
        src.win.w.undoStack()->undo();
        QVERIFY(src.settle());
        src.win.told.clear();
        copyManyToOther(src, &dst, QSet<int>({0, 1}));
        QVERIFY(dst.settle());
        QCOMPARE(dst.win.w.calculation()->sheetCount(), sheets + 2);
        QCOMPARE(dst.win.w.undoStack()->count(), steps + 1);
        dst.win.w.undoStack()->undo();
        QVERIFY(dst.settle());
        QCOMPARE(dst.win.w.calculation()->sheetCount(), sheets);
        // the second workbook is closed before the copy is made
        auto gone = std::make_unique<EditWindow>();
        QVERIFY(gone->open(dataBook()));
        QVERIFY(gone->settle());
        src.win.told.clear();
        src.win.w.setMoveCopyAsker([&](CrunchWindow::MoveCopyRequest *r) {
            r->copy = true;
            r->toBook = &gone->win.w;
            r->toOther = true;
            gone.reset();   // (closed while the box was open)
            return true;
        });
        src.win.w.sheetTabs()->selectOnly(0);
        src.win.w.setActiveSheet(0);
        src.win.w.act(QStringLiteral("sheet.moveCopy"))->trigger();
        QVERIFY2(!src.win.told.isEmpty() && src.win.told.last().contains(QStringLiteral("was closed")), qPrintable(src.win.told.join(QLatin1Char('|'))));
        QCOMPARE(src.win.w.calculation()->sheetCount(), 3);
    }

    // A plain Insert Sheet is undone and redone; once the workbook is saved the step is not undoable (the saved file has the sheet, as it does a deleted row), and the session says it forgot it. The sheet
    // stays: this is the design, not a lost undo (checked through the window's own command and save).
    void anInsertedSheetIsUndoneUntilTheWorkbookIsSaved()
    {
        EditWindow e;
        QVERIFY(e.open(dataBook()));
        QVERIFY(e.settle());
        e.win.w.act(QStringLiteral("sheet.insertEnd"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.calculation()->sheetCount(), 3);
        QVERIFY(e.win.w.session()->canUndo());
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.calculation()->sheetCount(), 2);
        e.win.w.undoStack()->redo();
        QVERIFY(e.settle());
        QVERIFY2(saveNow(e), qPrintable(e.win.told.join(QLatin1Char('|'))));
        QVERIFY(!e.win.w.session()->canUndo());
        QCOMPARE(e.win.w.session()->stepsForgottenBySave(), 1);
        QCOMPARE(e.win.w.calculation()->sheetCount(), 3);
    }

    // A formula over a block of sheets is not given to adding, renaming, moving, or deleting (its meaning is by the order of the sheets).
    void aBlockOfSheetsRefusesTheChanges()
    {
        EditWindow e;
        QVERIFY(e.open(sheetsBook()));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->type(2, 5, 0, QStringLiteral("=SUM(Sheet1:Sheet3!A1)")).ok);
        QVERIFY(e.settle());
        const int steps = e.win.w.undoStack()->count();
        for (const auto &o : {s->insertSheet(-1, QString()), s->renameSheet(1, QStringLiteral("X")), s->deleteSheet(1), s->moveSheet(0, -1), s->copySheet(1, -1, QString())}) {
            QVERIFY(!o.ok);
            QVERIFY2(o.problem.contains(QStringLiteral("block of sheets")), qPrintable(o.problem));
        }
        QCOMPARE(e.win.w.undoStack()->count(), steps);
        QVERIFY(s->setSheetHidden(1, true).ok);   // (hiding and colors do not change what a formula reads)
    }

    // The file saved after sheets were added, renamed, moved, hidden, and colored: its list of sheets (in the order of the tabs, by the names they have, hidden ones marked), the formulas that
    // name a renamed sheet, a new sheet with what was put in it, the names that belong to one sheet at their places, and the tab that is open where it is now.
    void theSavedFileHasTheSheetsAsTheyAre()
    {
        EditWindow e;
        QVERIFY(e.open(sheetsBook(QStringList(), QStringLiteral("<definedName name=\"Everywhere\">Sheet2!$A$1:$A$2</definedName><definedName name=\"Local\" localSheetId=\"2\">Sheet3!$A$1</definedName>"),
                                  QStringLiteral("<workbookView activeTab=\"2\" firstSheet=\"1\"/>"))));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(e.settle());
        QVERIFY(s->renameSheet(1, QStringLiteral("Data 2024")).ok);
        int made = -1;
        QVERIFY(s->insertSheet(1, QStringLiteral("Totals"), &made).ok);
        QCOMPARE(made, 3);
        QVERIFY(s->type(3, 0, 0, QStringLiteral("5")).ok);
        QVERIFY(s->type(3, 1, 0, QStringLiteral("=A1+'Data 2024'!A1")).ok);
        QVERIFY(s->type(0, 4, 0, QStringLiteral("=Totals!A2*2")).ok);
        QVERIFY(s->moveSheet(2, 0).ok);            // Sheet3 first
        QVERIFY(s->setSheetHidden(0, true).ok);    // Sheet1 hidden
        QVERIFY(s->setTabColor(1, ColorSpec::fromRgb(0xC00000)).ok);
        QVERIFY(saveNow(e));
        Saved f;
        QVERIFY(f.open(e.path));
        // the places of the sheets in the new file are the order of the tabs
        QCOMPARE(f.names(), QStringList({QStringLiteral("Sheet3"), QStringLiteral("Sheet1"), QStringLiteral("Totals"), QStringLiteral("Data 2024")}));
        QCOMPARE(f.book.info().sheets[1].state, SheetState::Hidden);
        QCOMPARE(f.book.info().sheets[0].state, SheetState::Visible);
        // what names the renamed sheet follows it, in the cells, the names, and the new sheet
        QCOMPARE(f.formula(1, QStringLiteral("B1")), QStringLiteral("'Data 2024'!A1+1"));
        QCOMPARE(f.formula(1, QStringLiteral("C1")), QStringLiteral("SUM('Data 2024'!A1:A2)"));
        QCOMPARE(f.formula(0, QStringLiteral("C1")), QStringLiteral("Sheet1!A1+Sheet3!A1"));
        QCOMPARE(f.formula(1, QStringLiteral("A5")), QStringLiteral("Totals!A2*2"));
        QCOMPARE(f.shown(2, QStringLiteral("A1")), QStringLiteral("n:5"));
        QCOMPARE(f.formula(2, QStringLiteral("A2")), QStringLiteral("A1+'Data 2024'!A1"));
        QCOMPARE(f.shown(2, QStringLiteral("A2")), QStringLiteral("n:15"));
        QCOMPARE(f.shown(1, QStringLiteral("A5")), QStringLiteral("n:30"));
        QCOMPARE(f.shown(1, QStringLiteral("B1")), QStringLiteral("n:11"));
        // the names of the workbook: the one for all sheets follows the sheet's new name, the one for a sheet has that sheet's new place
        const QByteArray workbook = f.package.part(f.book.mainPart());
        QVERIFY2(workbook.contains(">'Data 2024'!$A$1:$A$2</definedName>") || workbook.contains(">&apos;Data 2024&apos;!$A$1:$A$2</definedName>"), workbook.constData());
        QVERIFY2(workbook.contains("localSheetId=\"0\""), workbook.constData());
        QVERIFY(!workbook.contains("localSheetId=\"2\""));
        // the sheet that was open (the third, Sheet3) is the first now
        QCOMPARE(f.book.info().activeTab, 0);
        // the file read back by the window: the same
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        QCOMPARE(second.w.shownSheets().size(), 3);   // (Sheet1 is hidden)
        QVERIFY(second.w.calculation()->sheet(3).tabColor == ColorSpec::fromRgb(0xC00000));   // (the color of "Data 2024", which is last now)
        QVERIFY(!second.w.calculation()->sheet(0).tabColor.isSet());
        // the new sheet has a part of its own, named in the content types and the relationships
        const SheetEntry &made2 = f.book.info().sheets[2];
        QVERIFY(!made2.part.isEmpty() && f.package.hasPart(made2.part));
        QVERIFY(f.package.contentType(made2.part).contains(QStringLiteral("worksheet")));
        QVERIFY(!f.package.relationship(f.book.mainPart(), made2.relId).id.isEmpty());
        // after the save Undo does not go back over what the file has made of the sheets (adding, renaming, and moving them), but over what a save can take back: the color and hiding
        QVERIFY(s->canUndo());
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Tab Color"));
        e.win.w.undoStack()->undo();
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Hide Sheet"));
        e.win.w.undoStack()->undo();
        QVERIFY(!s->canUndo());
        e.win.w.undoStack()->redo();
        e.win.w.undoStack()->redo();
        // a change after the save is put in as any other
        QVERIFY(s->type(3, 2, 0, QStringLiteral("8")).ok);
        QVERIFY(saveNow(e));
        Saved g;
        QVERIFY(g.open(e.path));
        QCOMPARE(g.shown(2, QStringLiteral("A3")), QStringLiteral("n:8"));
        QCOMPARE(g.names(), f.names());
    }

    // A sheet deleted is not in the saved file (nor are the parts only it had), what read it has #REF!, and the names that were its own are gone with it.
    void aDeletedSheetIsNotInTheSavedFile()
    {
        EditWindow e;
        QVERIFY(e.open(sheetsBook(QStringList(), QStringLiteral("<definedName name=\"Here\" localSheetId=\"1\">Sheet2!$A$1</definedName><definedName name=\"There\" localSheetId=\"2\">Sheet3!$A$1</definedName>"))));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(e.settle());
        const QString part = e.win.w.loaded()->book->info().sheets[1].part;
        QVERIFY(!part.isEmpty());
        QVERIFY(s->deleteSheet(1).ok);
        QVERIFY(saveNow(e));
        Saved f;
        QVERIFY(f.open(e.path));
        QCOMPARE(f.names(), QStringList({QStringLiteral("Sheet1"), QStringLiteral("Sheet3")}));
        QVERIFY(!f.package.hasPart(part));
        QCOMPARE(f.formula(0, QStringLiteral("B1")), QStringLiteral("#REF!+1"));
        QCOMPARE(f.formula(0, QStringLiteral("C1")), QStringLiteral("SUM(#REF!)"));
        QCOMPARE(f.formula(1, QStringLiteral("C1")), QStringLiteral("Sheet1!A1+Sheet3!A1"));
        const QByteArray workbook = f.package.part(f.book.mainPart());
        QVERIFY2(!workbook.contains("name=\"Here\""), workbook.constData());
        QVERIFY2(workbook.contains("name=\"There\"") && workbook.contains("localSheetId=\"1\""), workbook.constData());
        QVERIFY(!f.package.relationshipsOfType(f.book.mainPart(), QStringLiteral("/worksheet")).isEmpty());
        QCOMPARE(f.package.relationshipsOfType(f.book.mainPart(), QStringLiteral("/worksheet")).size(), 2);
        // the window reads it
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        QCOMPARE(second.w.shownSheets().size(), 2);
    }

    // A copy is saved whole: its cells and formulas (with the results the window had worked out), its sizes, and its place.
    void aCopyIsSavedWithItsCellsAndFormulas()
    {
        EditWindow e;
        QVERIFY(e.open(sheetsBook()));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(e.settle());
        crunch::EditSession::SizeChange by;
        by.setSize = true;
        by.size = 30;
        QVERIFY(s->resizeColumns(1, 0, 0, by, QStringLiteral("Changing column width")).ok);
        QVERIFY(s->copySheet(1, -1, QStringLiteral("Second copy")).ok);
        QVERIFY(e.settle());
        QVERIFY(saveNow(e));
        Saved f;
        QVERIFY(f.open(e.path));
        QCOMPARE(f.names(), QStringList({QStringLiteral("Sheet1"), QStringLiteral("Sheet2"), QStringLiteral("Sheet3"), QStringLiteral("Second copy")}));
        QCOMPARE(f.shown(3, QStringLiteral("A1")), QStringLiteral("n:10"));
        QCOMPARE(f.formula(3, QStringLiteral("A2")), QStringLiteral("Sheet1!A1*2"));
        QCOMPARE(f.shown(3, QStringLiteral("A2")), QStringLiteral("n:2"));
        Sheet copy;
        QVERIFY(f.book.readSheet(3, &copy));
        QVERIFY(!copy.columns.isEmpty());
        QCOMPARE(copy.columns.first().width, 30.0);
        // the file read again has the sheet in the window
        Window second;
        QVERIFY(second.open(e.copyOfFile()));
        QCOMPARE(second.w.shownSheets().size(), 4);
        QCOMPARE(second.w.session()->valueAt(3, 1, 0).debug(), QStringLiteral("n:2"));
    }

    // A copy of a sheet taken away by Undo while the worker is still working out its formulas leaves nothing behind: the results that come for it are dropped (they named a sheet that was
    // not there), and a sheet added at its place later starts with no values.
    void aSheetUndoneWhileItsFormulasAreWorkedOutLeavesNothingBehind()
    {
        EditWindow e;
        QVERIFY(e.open(sheetsBook()));
        crunch::EditSession *s = e.win.w.session();
        int made = -1;
        // at once, with no wait between (the worker may or may not have started on it)
        QVERIFY(s->copySheet(1, -1, QString(), &made).ok);
        QCOMPARE(made, 3);
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.calculation()->sheetCount(), 3);
        // again, with the copy worked out first: its values are there, and then they are not
        QVERIFY(s->copySheet(1, -1, QString(), &made).ok);
        QVERIFY(e.settle());
        QCOMPARE(valueOf(e, 3, QStringLiteral("A2")), QStringLiteral("n:2"));   // (the copy's A2 = Sheet1!A1*2)
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        QVERIFY(s->insertSheet(-1, QString(), &made).ok);
        QCOMPARE(made, 3);
        QVERIFY(e.settle());
        QCOMPARE(valueOf(e, 3, QStringLiteral("A2")), QStringLiteral("-"));
        QVERIFY(s->type(3, 1, 0, QStringLiteral("=1+1")).ok);
        QVERIFY(e.settle());
        QCOMPARE(valueOf(e, 3, QStringLiteral("A2")), QStringLiteral("n:2"));
        QVERIFY(saveNow(e));
        Saved f;
        QVERIFY(f.open(e.path));
        QCOMPARE(f.shown(3, QStringLiteral("A2")), QStringLiteral("n:2"));
    }

    // A sheet deleted takes its drawing, its chart, and its notes with it out of the saved package (and out of the list of content types); the sheet that is kept keeps its own, byte for
    // byte. Copying a sheet that has them says that they are not copied.
    void aDeletedSheetsDrawingsAndNotesAreLeftOutOfTheFile()
    {
        const QByteArray chart1 = "<?xml version=\"1.0\"?><c:chartSpace xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\"><c:chart/></c:chartSpace>";
        const QByteArray chart2 = "<?xml version=\"1.0\"?><c:chartSpace xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\"><c:chart><c:autoTitleDeleted val=\"1\"/></c:chart></c:chartSpace>";
        const QByteArray drawing = "<?xml version=\"1.0\"?><xdr:wsDr xmlns:xdr=\"http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing\"/>";
        const QByteArray comments = "<?xml version=\"1.0\"?><comments xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><authors><author>a</author></authors><commentList/></comments>";
        auto drawingRels = [](const QString &chart) {
            return QStringLiteral("<?xml version=\"1.0\"?><Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
                                  "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/chart\" Target=\"../charts/%1\"/></Relationships>").arg(chart).toUtf8();
        };
        const QString chartType = QStringLiteral("application/vnd.openxmlformats-officedocument.drawingml.chart+xml");
        const QString drawingType = QStringLiteral("application/vnd.openxmlformats-officedocument.drawing+xml");
        QVector<ExtraPart> parts;
        // Sheet2 (the second sheet): a drawing with a chart, and notes
        parts.append({QStringLiteral("xl/drawings/drawing1.xml"), drawing, drawingType, 1, QStringLiteral("rIdD"), QStringLiteral("drawing"), QStringLiteral("../drawings/drawing1.xml")});
        parts.append({QStringLiteral("xl/drawings/_rels/drawing1.xml.rels"), drawingRels(QStringLiteral("chart1.xml")), QString(), -1, QString(), QString(), QString()});
        parts.append({QStringLiteral("xl/charts/chart1.xml"), chart1, chartType, -1, QString(), QString(), QString()});
        parts.append({QStringLiteral("xl/comments1.xml"), comments, QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.comments+xml"), 1, QStringLiteral("rIdC"), QStringLiteral("comments"), QStringLiteral("../comments1.xml")});
        // Sheet1: its own drawing and chart
        parts.append({QStringLiteral("xl/drawings/drawing2.xml"), drawing, drawingType, 0, QStringLiteral("rIdD"), QStringLiteral("drawing"), QStringLiteral("../drawings/drawing2.xml")});
        parts.append({QStringLiteral("xl/drawings/_rels/drawing2.xml.rels"), drawingRels(QStringLiteral("chart2.xml")), QString(), -1, QString(), QString(), QString()});
        parts.append({QStringLiteral("xl/charts/chart2.xml"), chart2, chartType, -1, QString(), QString(), QString()});
        EditWindow e;
        QVERIFY(e.open(withParts(sheetsBook(), parts)));
        // a copy of the sheet says what is not copied
        crunch::EditSession *s = e.win.w.session();
        int made = -1;
        const crunch::EditSession::Outcome copied = s->copySheet(1, -1, QString(), &made);
        QVERIFY(copied.ok);
        QVERIFY2(copied.problem.contains(QStringLiteral("not copied")), qPrintable(copied.problem));
        e.win.w.undoStack()->undo();
        // and through the window's command, the notes come with it and are not told as left out
        e.win.w.setMoveCopyAsker([](CrunchWindow::MoveCopyRequest *r) {
            r->copy = true;
            r->before = -1;
            return true;
        });
        e.win.w.sheetTabs()->selectOnly(1);
        e.win.w.setActiveSheet(1);
        e.win.told.clear();
        e.win.w.act(QStringLiteral("sheet.moveCopy"))->trigger();
        QVERIFY2(!e.win.told.join(QLatin1Char('|')).contains(QStringLiteral("notes"), Qt::CaseInsensitive), qPrintable(e.win.told.join(QLatin1Char('|'))));
        e.win.w.undoStack()->undo();
        // delete the sheet, and save
        QVERIFY(s->deleteSheet(1).ok);
        QVERIFY(saveNow(e));
        QFile file(e.path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QMap<QString, QByteArray> out;
        QVERIFY(jp::readZip(file.readAll(), out));
        for (const char *gone : {"xl/worksheets/sheet2.xml", "xl/worksheets/_rels/sheet2.xml.rels", "xl/drawings/drawing1.xml", "xl/drawings/_rels/drawing1.xml.rels", "xl/charts/chart1.xml", "xl/comments1.xml"})
            QVERIFY2(!out.contains(QString::fromLatin1(gone)), gone);
        for (const char *kept : {"xl/worksheets/sheet1.xml", "xl/worksheets/sheet3.xml", "xl/worksheets/_rels/sheet1.xml.rels", "xl/drawings/drawing2.xml", "xl/drawings/_rels/drawing2.xml.rels", "xl/charts/chart2.xml"})
            QVERIFY2(out.contains(QString::fromLatin1(kept)), kept);
        QCOMPARE(out.value(QStringLiteral("xl/charts/chart2.xml")), chart2);
        const QString types = QString::fromUtf8(out.value(QStringLiteral("[Content_Types].xml")));
        for (const char *gone : {"/xl/worksheets/sheet2.xml", "/xl/drawings/drawing1.xml", "/xl/charts/chart1.xml", "/xl/comments1.xml"})
            QVERIFY2(!types.contains(QString::fromLatin1(gone)), gone);
        QVERIFY(types.contains(QStringLiteral("/xl/charts/chart2.xml")) && types.contains(QStringLiteral("/xl/worksheets/sheet3.xml")));
        Saved f;
        QVERIFY(f.open(e.path));
        QCOMPARE(f.names(), QStringList({QStringLiteral("Sheet1"), QStringLiteral("Sheet3")}));
    }
};

namespace {

QStringList tabNames(EditWindow &e)
{
    QStringList out;
    for (int i = 0; i < e.win.w.sheetTabs()->count(); ++i) out << e.win.w.sheetTabs()->tabData(i).toString();
    return out;
}

void run(EditWindow &e, const char *id)
{
    QAction *a = e.win.w.act(QString::fromLatin1(id));
    QVERIFY2(a && a->isEnabled(), id);
    a->trigger();
}

QMenu *menuOf(EditWindow &e, const char *name)
{
    const auto menus = e.win.w.findChildren<QMenu *>(QString::fromLatin1(name));
    return menus.isEmpty() ? nullptr : menus.first();
}

// The menu a tab's menu holds under the title, made ready to show.
QMenu *submenuOf(QMenu *menu, const QString &title)
{
    for (QAction *a : menu->actions())
        if (a->menu() && a->text() == title) {
            Q_EMIT a->menu()->aboutToShow();
            return a->menu();
        }
    return nullptr;
}

// The tab's menu, opened as a right click on a tab does.
QMenu *openTabMenu(EditWindow &e, int tab)
{
    Q_EMIT e.win.w.sheetTabs()->contextRequested(tab, QPoint(10, 10));
    return menuOf(e, "sheetMenu");
}

void clickTab(EditWindow &e, int tab, Qt::KeyboardModifiers m = Qt::NoModifier)
{
    crunch::SheetTabBar *tabs = e.win.w.sheetTabs();
    QTest::mouseClick(tabs, Qt::LeftButton, m, tabs->tabRect(tab).center());
}

} // namespace

class CrunchSheetTabsTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() { jp::initCore(); }

    // The tabs are the sheets that are shown, in the order of the tabs; Insert Sheet puts a sheet before the one that is open and opens it, the New Sheet button puts one at the end, and
    // Undo takes them away and opens a sheet that is there.
    void theTabsFollowTheSheetsAdded()
    {
        EditWindow e;
        QVERIFY(e.open(sheetsBook()));
        QCOMPARE(tabNames(e), QStringList({QStringLiteral("Sheet1"), QStringLiteral("Sheet2"), QStringLiteral("Sheet3")}));
        QVERIFY(e.win.w.findChild<QToolButton *>(QStringLiteral("addSheet")));
        clickTab(e, 1);
        QCOMPARE(e.win.w.activeSheet(), 1);
        run(e, "sheet.insert");
        QCOMPARE(tabNames(e), QStringList({QStringLiteral("Sheet1"), QStringLiteral("Sheet4"), QStringLiteral("Sheet2"), QStringLiteral("Sheet3")}));
        QCOMPARE(e.win.w.activeSheet(), 3);                      // (the new sheet is open)
        QCOMPARE(e.win.w.sheetTabs()->currentIndex(), 1);
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Insert Sheet"));
        run(e, "sheet.insertEnd");
        QCOMPARE(tabNames(e).last(), QStringLiteral("Sheet5"));
        QCOMPARE(e.win.w.activeSheet(), 4);
        // Undo: the sheet that was open is gone, and the one beside where it was is open
        e.win.w.undoStack()->undo();
        QCOMPARE(tabNames(e), QStringList({QStringLiteral("Sheet1"), QStringLiteral("Sheet4"), QStringLiteral("Sheet2"), QStringLiteral("Sheet3")}));
        QCOMPARE(e.win.w.activeSheet(), 2);
        e.win.w.undoStack()->undo();
        QCOMPARE(tabNames(e).size(), 3);
        QVERIFY(e.win.w.activeSheet() >= 0 && e.win.w.activeSheet() < 3);
        e.win.w.undoStack()->redo();
        QCOMPARE(tabNames(e).size(), 4);
        // typing into the sheet that is open goes to that sheet
        QVERIFY(e.settle());
        e.select(QStringLiteral("B2"));
        e.enter(QStringLiteral("12"));
        QVERIFY(e.settle());
        QCOMPARE(valueOf(e, e.win.w.activeSheet(), QStringLiteral("B2")), QStringLiteral("n:12"));
    }

    // Delete asks first when the sheet has cells (and says it can be undone), does nothing if the answer is no, and opens the sheet beside the one deleted; the last shown sheet is not deleted.
    void deletingASheetAsksAndOpensANeighbor()
    {
        EditWindow e;
        QVERIFY(e.open(sheetsBook()));
        QStringList asked;
        bool yes = false;
        e.win.w.setConfirmAsker([&](const QString &title, const QString &text) {
            asked << title + QStringLiteral(": ") + text;
            return yes;
        });
        clickTab(e, 1);
        run(e, "sheet.delete");
        QCOMPARE(asked.size(), 1);
        QVERIFY2(asked.first().contains(QStringLiteral("Sheet2")) && asked.first().contains(QStringLiteral("#REF!")) && asked.first().contains(QStringLiteral("undo")), qPrintable(asked.first()));
        QCOMPARE(tabNames(e).size(), 3);
        QCOMPARE(e.win.w.undoStack()->count(), 0);
        yes = true;
        run(e, "sheet.delete");
        QCOMPARE(tabNames(e), QStringList({QStringLiteral("Sheet1"), QStringLiteral("Sheet3")}));
        QCOMPARE(e.win.w.activeSheet(), 2);   // (the one that was after it)
        e.win.w.undoStack()->undo();
        QCOMPARE(tabNames(e).size(), 3);
        QCOMPARE(e.win.w.sheetTabs()->tabData(1).toString(), QStringLiteral("Sheet2"));
        // an empty sheet is deleted without asking
        run(e, "sheet.insert");
        const int steps = e.win.w.undoStack()->count();
        asked.clear();
        run(e, "sheet.delete");
        QVERIFY(asked.isEmpty());
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
        // down to the last shown sheet
        yes = true;
        clickTab(e, 0);
        run(e, "sheet.delete");
        run(e, "sheet.delete");
        QCOMPARE(tabNames(e).size(), 1);
        e.win.told.clear();
        run(e, "sheet.delete");
        QCOMPARE(tabNames(e).size(), 1);
        QVERIFY(!e.win.told.isEmpty() && e.win.told.last().contains(QStringLiteral("at least one")));
    }

    // Renaming by the tab: a double click opens a line over it, Enter makes the name (the formulas follow), Esc gives it up, and a name that is refused is told.
    void aTabIsRenamedByItsLine()
    {
        EditWindow e;
        QVERIFY(e.open(sheetsBook()));
        crunch::SheetTabBar *tabs = e.win.w.sheetTabs();
        QTest::mouseDClick(tabs, Qt::LeftButton, Qt::NoModifier, tabs->tabRect(1).center());
        QVERIFY(tabs->isRenaming());
        QLineEdit *edit = tabs->editor();
        QVERIFY(edit);
        QCOMPARE(edit->text(), QStringLiteral("Sheet2"));
        edit->setText(QStringLiteral("Q & A"));
        QTest::keyClick(edit, Qt::Key_Return);
        QVERIFY(!tabs->isRenaming());
        QCOMPARE(e.win.w.loaded()->book->info().sheets[1].name, QStringLiteral("Q & A"));
        QCOMPARE(tabs->tabText(1), QStringLiteral("Q && A"));   // (the & is shown, not made a key)
        QVERIFY(e.settle());
        QCOMPARE(textOf(e, 0, QStringLiteral("B1")), QStringLiteral("='Q & A'!A1+1"));
        // Esc gives it up
        tabs->beginRename(1);
        edit = tabs->editor();
        edit->setText(QStringLiteral("Nope"));
        QTest::keyClick(edit, Qt::Key_Escape);
        QVERIFY(!tabs->isRenaming());
        QCOMPARE(e.win.w.loaded()->book->info().sheets[1].name, QStringLiteral("Q & A"));
        // a name that is refused: told, and nothing changes
        const int steps = e.win.w.undoStack()->count();
        QVERIFY(!e.win.w.renameSheetTo(1, QStringLiteral("Sheet3")));
        QVERIFY(!e.win.told.isEmpty() && e.win.told.last().contains(QStringLiteral("Sheet3")));
        QVERIFY(!e.win.w.renameSheetTo(1, QStringLiteral("a:b")));
        QCOMPARE(e.win.w.undoStack()->count(), steps);
        QCOMPARE(tabNames(e)[1], QStringLiteral("Q & A"));
        // by the command (the ribbon and the menu): the line opens on the tab that is open
        clickTab(e, 2);
        run(e, "sheet.rename");
        QVERIFY(tabs->isRenaming());
        QTest::keyClick(tabs->editor(), Qt::Key_Escape);
    }

    // A drag of a tab whose release never came (focus lost, Esc, the tabs taken away) is over: tabs that move later are no drag, and the release that comes at last tells nothing.
    void aTabDragIsGivenUpWhenItsReleaseIsLost()
    {
        for (int how = 0; how < 4; ++how) {   // 0 released as usual, 1 focus out, 2 Esc, 3 the tabs cleared
            crunch::SheetTabBar tabs;
            for (const char *name : {"One", "Two", "Three"}) tabs.addTab(QString::fromLatin1(name));
            tabs.resize(400, 30);
            tabs.show();
            QSignalSpy dragged(&tabs, &crunch::SheetTabBar::tabDragged);
            QTest::mousePress(&tabs, Qt::LeftButton, Qt::NoModifier, tabs.tabRect(0).center());
            if (how == 1) {
                QFocusEvent out(QEvent::FocusOut, Qt::OtherFocusReason);
                QCoreApplication::sendEvent(&tabs, &out);
            }
            if (how == 2) QTest::keyClick(&tabs, Qt::Key_Escape);
            if (how == 3) {
                tabs.clearTabs();
                for (const char *name : {"One", "Two", "Three"}) tabs.addTab(QString::fromLatin1(name));
            }
            tabs.moveTab(0, 1);
            QTest::mouseRelease(&tabs, Qt::LeftButton, Qt::NoModifier, tabs.tabRect(1).center());
            QCOMPARE(dragged.count(), how == 0 ? 1 : 0);
        }
    }

    // Ctrl and Shift pick several tabs; Hide, Delete, Tab Color, and Move or Copy are for all of them, each as one step.
    void severalTabsArePickedAndTheCommandsAreForAll()
    {
        EditWindow e;
        QVERIFY(e.open(sheetsBook()));
        crunch::SheetTabBar *tabs = e.win.w.sheetTabs();
        QCOMPARE(tabs->selectedTabs(), QVector<int>({0}));
        clickTab(e, 2, Qt::ControlModifier);
        QCOMPARE(tabs->selectedTabs(), QVector<int>({0, 2}));
        QCOMPARE(e.win.w.selectedSheets(), QVector<int>({0, 2}));
        QCOMPARE(e.win.w.activeSheet(), 0);                 // (Ctrl keeps the sheet that is open)
        clickTab(e, 2, Qt::ControlModifier);                // (again: not picked)
        QCOMPARE(tabs->selectedTabs(), QVector<int>({0}));
        clickTab(e, 2, Qt::ShiftModifier);
        QCOMPARE(tabs->selectedTabs(), QVector<int>({0, 1, 2}));
        clickTab(e, 1);                                     // (a click on a tab among those picked keeps the group)
        QCOMPARE(tabs->selectedTabs(), QVector<int>({0, 1, 2}));
        QCOMPARE(e.win.w.activeSheet(), 1);
        tabs->selectOnly(1);
        clickTab(e, 2);                                     // (a click on a tab that is not picked picks it alone)
        QCOMPARE(tabs->selectedTabs(), QVector<int>({2}));
        QCOMPARE(e.win.w.activeSheet(), 2);

        // two sheets colored in one step
        clickTab(e, 0);
        tabs->setSelectedTabs({0, 2});
        QMenu *menu = openTabMenu(e, 0);
        QVERIFY(menu);
        QMenu *color = submenuOf(menu, QStringLiteral("Tab Color"));
        QVERIFY(color);
        QToolButton *red = nullptr;
        for (QToolButton *b : color->findChildren<QToolButton *>())
            if (b->accessibleName() == QStringLiteral("#C00000")) red = b;
        QVERIFY(red);
        const int steps = e.win.w.undoStack()->count();
        red->click();
        QCOMPARE(e.win.w.undoStack()->count(), steps + 1);
        QVERIFY(e.win.w.calculation()->sheet(0).tabColor.isSet() && e.win.w.calculation()->sheet(2).tabColor.isSet());
        QVERIFY(!e.win.w.calculation()->sheet(1).tabColor.isSet());
        QVERIFY(tabs->stripe(0).isValid() && tabs->stripe(2).isValid() && !tabs->stripe(1).isValid());
        delete menu;
        e.win.w.undoStack()->undo();
        QVERIFY(!e.win.w.calculation()->sheet(0).tabColor.isSet() && !e.win.w.calculation()->sheet(2).tabColor.isSet());
        QVERIFY(!tabs->stripe(0).isValid() && !tabs->stripe(2).isValid());

        // two sheets hidden in one step
        clickTab(e, 0);
        tabs->setSelectedTabs({0, 1});
        run(e, "sheet.hide");
        QCOMPARE(tabNames(e), QStringList({QStringLiteral("Sheet3")}));
        QCOMPARE(e.win.w.activeSheet(), 2);
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Hide Sheets"));
        e.win.w.undoStack()->undo();
        QCOMPARE(tabNames(e).size(), 3);

        // and the last that is shown is not hidden
        tabs->setSelectedTabs({0, 1, 2});
        e.win.told.clear();
        const int before = e.win.w.undoStack()->count();
        run(e, "sheet.hide");
        QVERIFY(!e.win.told.isEmpty() && e.win.told.last().contains(QStringLiteral("at least one")));
        QCOMPARE(tabNames(e).size(), 3);
        QCOMPARE(e.win.w.undoStack()->count(), before);

        // two sheets deleted in one step; saving then forgets the step as one
        bool asked = false;
        e.win.w.setConfirmAsker([&](const QString &, const QString &text) {
            asked = text.contains(QStringLiteral("2"));
            return true;
        });
        clickTab(e, 0);
        tabs->setSelectedTabs({0, 1});
        run(e, "sheet.delete");
        QVERIFY(asked);
        QCOMPARE(tabNames(e), QStringList({QStringLiteral("Sheet3")}));
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Delete Sheets"));
        QVERIFY(e.win.w.session()->canUndo());
        e.win.w.undoStack()->undo();
        QCOMPARE(tabNames(e).size(), 3);
        e.win.w.undoStack()->redo();
        QCOMPARE(tabNames(e).size(), 1);
        QVERIFY(saveNow(e));
        QVERIFY(!e.win.w.session()->canUndo());   // (the macro is forgotten whole)
        QCOMPARE(tabNames(e).size(), 1);
        Saved f;
        QVERIFY(f.open(e.path));
        QCOMPARE(f.names(), QStringList({QStringLiteral("Sheet3")}));
    }

    // Move or Copy: the sheets picked go before the sheet chosen (or to the end), or copies of them do; the copy is opened.
    void sheetsAreMovedAndCopiedBeforeAnother()
    {
        EditWindow e;
        QVERIFY(e.open(sheetsBook()));
        CrunchWindow::MoveCopyRequest seen;
        CrunchWindow::MoveCopyRequest answer;
        int asked = 0;
        e.win.w.setMoveCopyAsker([&](CrunchWindow::MoveCopyRequest *r) {
            seen = *r;
            ++asked;
            r->before = answer.before;
            r->copy = answer.copy;
            return true;
        });
        answer.before = -1;
        run(e, "sheet.moveCopy");
        QCOMPARE(asked, 1);
        QCOMPARE(seen.sheets, QVector<int>({0}));
        QCOMPARE(tabNames(e), QStringList({QStringLiteral("Sheet2"), QStringLiteral("Sheet3"), QStringLiteral("Sheet1")}));
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Move Sheet"));
        // two sheets before the third
        e.win.w.sheetTabs()->setSelectedTabs({1, 2});
        answer.before = 1;   // (before Sheet2, the place of the first sheet of the book, which is not one of the two: Sheet3 and Sheet1 go before it)
        run(e, "sheet.moveCopy");
        QCOMPARE(tabNames(e), QStringList({QStringLiteral("Sheet3"), QStringLiteral("Sheet1"), QStringLiteral("Sheet2")}));
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Move Sheets"));
        e.win.w.undoStack()->undo();
        QCOMPARE(tabNames(e), QStringList({QStringLiteral("Sheet2"), QStringLiteral("Sheet3"), QStringLiteral("Sheet1")}));
        // a copy, and the copy is open
        clickTab(e, 0);
        answer.before = 2;
        answer.copy = true;
        run(e, "sheet.moveCopy");
        QCOMPARE(tabNames(e), QStringList({QStringLiteral("Sheet2"), QStringLiteral("Sheet2 (2)"), QStringLiteral("Sheet3"), QStringLiteral("Sheet1")}));
        QCOMPARE(e.win.w.activeSheet(), 3);
        QVERIFY(e.settle());
        QCOMPARE(valueOf(e, 3, QStringLiteral("A1")), QStringLiteral("n:10"));
        // asked and given up: nothing done
        e.win.w.setMoveCopyAsker([](CrunchWindow::MoveCopyRequest *) { return false; });
        const int steps = e.win.w.undoStack()->count();
        run(e, "sheet.moveCopy");
        QCOMPARE(e.win.w.undoStack()->count(), steps);
        // a tab dragged past the others to the end moves its sheet, as one step, and is the one shown and picked
        crunch::SheetTabBar *tabs = e.win.w.sheetTabs();
        const int before = e.win.w.undoStack()->count();
        const QPoint start = tabs->tabRect(0).center();
        const QPoint end = tabs->tabRect(3).center();
        QTest::mousePress(tabs, Qt::LeftButton, Qt::NoModifier, start);
        for (int i = 1; i <= 12; ++i) QTest::mouseMove(tabs, start + (end - start) * i / 12);
        QTest::mouseRelease(tabs, Qt::LeftButton, Qt::NoModifier, end);
        QCOMPARE(tabNames(e), QStringList({QStringLiteral("Sheet2 (2)"), QStringLiteral("Sheet3"), QStringLiteral("Sheet1"), QStringLiteral("Sheet2")}));
        QCOMPARE(e.win.w.undoStack()->count(), before + 1);
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Move Sheet"));
        QCOMPARE(tabs->selectedTabs(), QVector<int>({3}));
        QCOMPARE(e.win.w.activeSheet(), 1);   // (Sheet2, which was dragged)
        e.win.w.undoStack()->undo();
        QCOMPARE(tabNames(e), QStringList({QStringLiteral("Sheet2"), QStringLiteral("Sheet2 (2)"), QStringLiteral("Sheet3"), QStringLiteral("Sheet1")}));
    }

    // The menu of a tab, and showing hidden sheets again from a menu of the hidden.
    void theTabMenuAndUnhide()
    {
        EditWindow e;
        QVERIFY(e.open(sheetsBook()));
        QVERIFY(e.win.w.session()->setSheetHidden(1, true).ok);
        QCOMPARE(tabNames(e), QStringList({QStringLiteral("Sheet1"), QStringLiteral("Sheet3")}));
        Q_EMIT e.win.w.sheetTabs()->contextRequested(1, QPoint(10, 10));
        QMenu *menu = e.win.w.findChild<QMenu *>(QStringLiteral("sheetMenu"));
        QVERIFY(menu);
        QStringList items;
        for (QAction *a : menu->actions()) items << a->text();
        for (const QString &want : {QStringLiteral("Insert Sheet"), QStringLiteral("Delete Sheet"), QStringLiteral("Rename Sheet"), QStringLiteral("Move or Copy Sheet…"), QStringLiteral("Hide Sheet"),
                                    QStringLiteral("Tab Color"), QStringLiteral("Unhide Sheet")})
            QVERIFY2(items.contains(want), qPrintable(want));
        QMenu *unhide = nullptr;
        for (QAction *a : menu->actions())
            if (a->menu() && a->text() == QStringLiteral("Unhide Sheet")) unhide = a->menu();
        QVERIFY(unhide);
        unhide->aboutToShow();
        QCOMPARE(unhide->actions().size(), 1);
        QCOMPARE(unhide->actions().first()->text(), QStringLiteral("Sheet2"));
        unhide->actions().first()->trigger();
        QCOMPARE(tabNames(e), QStringList({QStringLiteral("Sheet1"), QStringLiteral("Sheet2"), QStringLiteral("Sheet3")}));
        unhide->aboutToShow();
        QVERIFY(!unhide->actions().first()->isEnabled());   // (none are hidden: "No hidden sheets")
        delete menu;
        // the ribbon names the same menus, and every one of its parts is found
        QCOMPARE(e.win.w.ribbonErrors(), QString());
    }
};

JP_TEST_CLASS(CrunchSheetsTests)
JP_TEST_CLASS(CrunchSheetTabsTests)
#include "tst_crunch_sheets.moc"
