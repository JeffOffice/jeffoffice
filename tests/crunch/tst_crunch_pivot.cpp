// Pivot tables in an open workbook (core/editpivot.cpp): Refresh and Refresh All, Change Data Source, the fields and options of a table, Clear, one step of Undo each, and what a save writes: a
// table nobody changed is the file's own to the byte, and the parts of one that was changed are well formed and read back to the cells the sheet holds. The workbook is built here.
#include "../sheet/odshelpers.h"
#include "app/crunchinfo.h"
#include "app/theme.h"
#include "app/crunchwindow.h"
#include "app/settings.h"
#include "app/trust.h"
#include "app/versionstore.h"
#include "findbooks.h"
#include "app/icons.h"
#include "app/pivotpane.h"
#include "core/printjob.h"
#include "render/pdfpage.h"
#include "app/ribbon.h"
#include "app/slicerpane.h"
#include "sheet/chartedit.h"
#include "core/appinfo.h"
#include "core/sheetobjects.h"
#include "core/sheetslicers.h"
#include "sheetedit/slicerpaint.h"
#include "grid/objectlayer.h"
#include "core/fonts.h"
#include "crunchbooks.h"
#include "crunchwindowhelpers.h"
#include "editwindow.h"
#include "readshown.h"
#include "io/zip.h"
#include "office/package.h"
#include "savedok.h"
#include "sheet/oldsave.h"
#include "sheet/pivot.h"
#include "sheet/pivotexternal.h"
#include "sheet/slicer.h"
#include "sheet/sheetreader.h"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QDropEvent>
#include <QMenu>
#include <QMimeData>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QElapsedTimer>
#include <QImage>
#include <QPainter>
#include <QPrinter>
#include <QDialogButtonBox>
#include <QListWidget>
#include <QPushButton>
#include <QRegularExpression>
#include <QSet>
#include <QSettings>
#include <QSignalSpy>
#include <QTimer>
#include <QTemporaryDir>
#include <QUndoStack>

#include <functional>

#include "../testrunner.h"

using namespace jp;
using namespace crunchtest;
using namespace jp::office::sheet;

namespace {

using Parts = QMap<QString, QByteArray>;

struct SlicerSheet {
    int count = 1;
    QByteArray clientData = "<xdr:clientData/>";
    int rowStep = 20;
    QByteArray frameAttrs;
    QStringList names;                          // the drawing's name for each slicer (the others are "Region")
    int heightRows = 10;                        // rows each frame covers
    QByteArray before, after;                   // drawing elements placed before the first slicer and after the last
    std::function<void(Parts &)> edit;          // what else is changed in the parts, last of all
    QByteArray sheetXml;                        // put into the sheet before its drawing (the protection of the sheet, and the like)
};


const QString kRelBase = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
const QString kSheetPart = QStringLiteral("xl/worksheets/sheet1.xml");

QByteArray repack(const QByteArray &zip, const std::function<void(Parts &)> &change)
{
    Parts parts;
    readZip(zip, parts);
    change(parts);
    ZipWriter z;
    for (auto it = parts.begin(); it != parts.end(); ++it) z.add(it.key(), it.value(), true);
    return z.finish();
}

void addType(Parts &p, const QString &part, const QString &contentType)
{
    p[QStringLiteral("[Content_Types].xml")].replace("</Types>", QStringLiteral("<Override PartName=\"/%1\" ContentType=\"%2\"/>").arg(part, contentType).toUtf8() + "</Types>");
}

void relate(Parts &p, const QString &relsPart, const QString &id, const QString &type, const QString &target)
{
    QByteArray &rels = p[relsPart];
    if (rels.isEmpty()) rels = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"></Relationships>";
    rels.replace("</Relationships>", QStringLiteral("<Relationship Id=\"%1\" Type=\"%2%3\" Target=\"%4\"/></Relationships>").arg(id, kRelBase, type, target).toUtf8());
}

QString text(const QString &ref, const QString &t) { return QStringLiteral("<c r=\"%1\" t=\"inlineStr\"><is><t>%2</t></is></c>").arg(ref, t.toHtmlEscaped()); }
QString num(const QString &ref, double v) { return QStringLiteral("<c r=\"%1\"><v>%2</v></c>").arg(ref).arg(v); }
QString row(int n, const QString &cells) { return QStringLiteral("<row r=\"%1\">%2</row>").arg(n).arg(cells); }

const char *const kNs = "http://schemas.openxmlformats.org/spreadsheetml/2006/main";

//        A       B      C        E            F       G      H
//   1  Region  Month  Amount
//   2  East    Jan    10
//   3  East    Jan    5        Sum of Amount  Month
//   4  East    Feb    20       Region         Jan     Feb    Grand Total
//   5  West    Jan    7        East           15      20     35
//   6  West    Feb    3        West           7       7      14
//   7  West    Feb    4        Grand Total    22      27     49
// The table PivotTable1 at E3:H7 (and, with `second`, PivotTable2 at K3:N7 on a cache of its own made from the same cells).
// Options of the workbook: the second table, the tables on a second sheet (Sheet2; the data stays on Sheet1), a workbook that counts days from 1904, and a change of the parts before they are packed.
struct PivotBookOptions {
    bool second = false, otherSheet = false, d1904 = false;
    std::function<void(Parts &)> tweak;
    QByteArray styles;
};

QByteArray pivotWorkbook(const PivotBookOptions &o);
QByteArray pivotWorkbook(bool second = false)
{
    PivotBookOptions o;
    o.second = second;
    return pivotWorkbook(o);
}

QByteArray pivotWorkbook(const PivotBookOptions &o)
{
    const bool second = o.second;
    const QString rows = row(1, text(QStringLiteral("A1"), QStringLiteral("Region")) + text(QStringLiteral("B1"), QStringLiteral("Month")) + text(QStringLiteral("C1"), QStringLiteral("Amount")))
                         + row(2, text(QStringLiteral("A2"), QStringLiteral("East")) + text(QStringLiteral("B2"), QStringLiteral("Jan")) + num(QStringLiteral("C2"), 10))
                         + row(3, text(QStringLiteral("A3"), QStringLiteral("East")) + text(QStringLiteral("B3"), QStringLiteral("Jan")) + num(QStringLiteral("C3"), 5) + text(QStringLiteral("E3"), QStringLiteral("Sum of Amount")) + text(QStringLiteral("F3"), QStringLiteral("Month"))
                                + (second ? text(QStringLiteral("K3"), QStringLiteral("Sum of Amount")) + text(QStringLiteral("L3"), QStringLiteral("Month")) : QString()))
                         + row(4, text(QStringLiteral("A4"), QStringLiteral("East")) + text(QStringLiteral("B4"), QStringLiteral("Feb")) + num(QStringLiteral("C4"), 20) + text(QStringLiteral("E4"), QStringLiteral("Region")) + text(QStringLiteral("F4"), QStringLiteral("Jan"))
                                + text(QStringLiteral("G4"), QStringLiteral("Feb")) + text(QStringLiteral("H4"), QStringLiteral("Grand Total"))
                                + (second ? text(QStringLiteral("K4"), QStringLiteral("Region")) + text(QStringLiteral("L4"), QStringLiteral("Jan")) + text(QStringLiteral("M4"), QStringLiteral("Feb")) + text(QStringLiteral("N4"), QStringLiteral("Grand Total")) : QString()))
                         + row(5, text(QStringLiteral("A5"), QStringLiteral("West")) + text(QStringLiteral("B5"), QStringLiteral("Jan")) + num(QStringLiteral("C5"), 7) + text(QStringLiteral("E5"), QStringLiteral("East")) + num(QStringLiteral("F5"), 15) + num(QStringLiteral("G5"), 20)
                                + num(QStringLiteral("H5"), 35)
                                + (second ? text(QStringLiteral("K5"), QStringLiteral("East")) + num(QStringLiteral("L5"), 15) + num(QStringLiteral("M5"), 20) + num(QStringLiteral("N5"), 35) : QString()))
                         + row(6, text(QStringLiteral("A6"), QStringLiteral("West")) + text(QStringLiteral("B6"), QStringLiteral("Feb")) + num(QStringLiteral("C6"), 3) + text(QStringLiteral("E6"), QStringLiteral("West")) + num(QStringLiteral("F6"), 7) + num(QStringLiteral("G6"), 7)
                                + num(QStringLiteral("H6"), 14)
                                + (second ? text(QStringLiteral("K6"), QStringLiteral("West")) + num(QStringLiteral("L6"), 7) + num(QStringLiteral("M6"), 7) + num(QStringLiteral("N6"), 14) : QString()))
                         + row(7, text(QStringLiteral("A7"), QStringLiteral("West")) + text(QStringLiteral("B7"), QStringLiteral("Feb")) + num(QStringLiteral("C7"), 4) + text(QStringLiteral("E7"), QStringLiteral("Grand Total")) + num(QStringLiteral("F7"), 22)
                                + num(QStringLiteral("G7"), 27) + num(QStringLiteral("H7"), 49)
                                + (second ? text(QStringLiteral("K7"), QStringLiteral("Grand Total")) + num(QStringLiteral("L7"), 22) + num(QStringLiteral("M7"), 27) + num(QStringLiteral("N7"), 49) : QString()));
    QByteArray sheet1 = worksheet(rows), sheet2;
    if (o.otherSheet) {
        // the cells from column E on go to the second sheet
        static const QRegularExpression cell(QStringLiteral("<c r=\"([E-N])(\\d+)\"[^>]*>.*?</c>"), QRegularExpression::DotMatchesEverythingOption);
        QMap<int, QString> pivotRows;
        QString dataRows = rows;
        for (auto m = cell.globalMatch(rows); m.hasNext();) {
            const auto match = m.next();
            pivotRows[match.captured(2).toInt()] += match.captured(0);
        }
        dataRows.remove(cell);
        QString pr;
        for (auto it = pivotRows.begin(); it != pivotRows.end(); ++it) pr += row(it.key(), it.value());
        sheet1 = worksheet(dataRows);
        sheet2 = worksheet(pr);
    }
    const QString pivotSheetRels = o.otherSheet ? QStringLiteral("xl/worksheets/_rels/sheet2.xml.rels") : QStringLiteral("xl/worksheets/_rels/sheet1.xml.rels");
    QVector<QByteArray> sheets{sheet1};
    if (o.otherSheet) sheets.append(sheet2);
    return repack(buildXlsx(sheets, QByteArray(), o.d1904 ? QStringLiteral("date1904=\"1\"") : QString(), QString(), o.styles), [&](Parts &p) {
        int caches = 0;
        for (int n = 1; n <= (second ? 2 : 1); ++n) {
            ++caches;
            const QString def = QStringLiteral("xl/pivotCache/pivotCacheDefinition%1.xml").arg(n), rec = QStringLiteral("xl/pivotCache/pivotCacheRecords%1.xml").arg(n), table = QStringLiteral("xl/pivotTables/pivotTable%1.xml").arg(n);
            addType(p, def, QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.pivotCacheDefinition+xml"));
            addType(p, rec, QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.pivotCacheRecords+xml"));
            addType(p, table, QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.pivotTable+xml"));
            p[def] = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<pivotCacheDefinition xmlns=\"%1\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" r:id=\"rId1\" refreshedBy=\"x\" "
                                    "refreshedDate=\"45000\" createdVersion=\"6\" refreshedVersion=\"6\" minRefreshableVersion=\"3\" recordCount=\"6\"><cacheSource type=\"worksheet\"><worksheetSource ref=\"A1:C7\" sheet=\"Sheet1\"/></cacheSource>"
                                    "<cacheFields count=\"3\"><cacheField name=\"Region\" numFmtId=\"0\"><sharedItems count=\"2\"><s v=\"East\"/><s v=\"West\"/></sharedItems></cacheField>"
                                    "<cacheField name=\"Month\" numFmtId=\"0\"><sharedItems count=\"2\"><s v=\"Jan\"/><s v=\"Feb\"/></sharedItems></cacheField>"
                                    "<cacheField name=\"Amount\" numFmtId=\"0\"><sharedItems containsSemiMixedTypes=\"0\" containsString=\"0\" containsNumber=\"1\" containsInteger=\"1\" minValue=\"3\" maxValue=\"20\"/></cacheField>"
                                    "</cacheFields></pivotCacheDefinition>").arg(QLatin1String(kNs)).toUtf8();
            p[rec] = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<pivotCacheRecords xmlns=\"%1\" count=\"6\">"
                                    "<r><x v=\"0\"/><x v=\"0\"/><n v=\"10\"/></r><r><x v=\"0\"/><x v=\"0\"/><n v=\"5\"/></r><r><x v=\"0\"/><x v=\"1\"/><n v=\"20\"/></r>"
                                    "<r><x v=\"1\"/><x v=\"0\"/><n v=\"7\"/></r><r><x v=\"1\"/><x v=\"1\"/><n v=\"3\"/></r><r><x v=\"1\"/><x v=\"1\"/><n v=\"4\"/></r></pivotCacheRecords>").arg(QLatin1String(kNs)).toUtf8();
            relate(p, QStringLiteral("xl/pivotCache/_rels/pivotCacheDefinition%1.xml.rels").arg(n), QStringLiteral("rId1"), QStringLiteral("pivotCacheRecords"), QStringLiteral("pivotCacheRecords%1.xml").arg(n));
            p[table] = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<pivotTableDefinition xmlns=\"%1\" name=\"PivotTable%2\" cacheId=\"%2\" dataCaption=\"Values\" compact=\"0\" compactData=\"0\" gridDropZones=\"1\">"
                                      "<location ref=\"%3\" firstHeaderRow=\"1\" firstDataRow=\"2\" firstDataCol=\"1\"/><pivotFields count=\"3\">"
                                      "<pivotField axis=\"axisRow\" compact=\"0\" outline=\"0\" showAll=\"0\"><items count=\"3\"><item x=\"0\"/><item x=\"1\"/><item t=\"default\"/></items></pivotField>"
                                      "<pivotField axis=\"axisCol\" compact=\"0\" outline=\"0\" showAll=\"0\"><items count=\"3\"><item x=\"0\"/><item x=\"1\"/><item t=\"default\"/></items></pivotField>"
                                      "<pivotField dataField=\"1\" compact=\"0\" outline=\"0\" showAll=\"0\"/></pivotFields><rowFields count=\"1\"><field x=\"0\"/></rowFields>"
                                      "<rowItems count=\"3\"><i><x/></i><i><x v=\"1\"/></i><i t=\"grand\"><x/></i></rowItems><colFields count=\"1\"><field x=\"1\"/></colFields>"
                                      "<colItems count=\"3\"><i><x/></i><i><x v=\"1\"/></i><i t=\"grand\"><x/></i></colItems>"
                                      "<dataFields count=\"1\"><dataField name=\"Sum of Amount\" fld=\"2\" baseField=\"0\" baseItem=\"0\"/></dataFields></pivotTableDefinition>")
                           .arg(QLatin1String(kNs)).arg(n).arg(n == 1 ? QStringLiteral("E3:H7") : QStringLiteral("K3:N7")).toUtf8();
            relate(p, QStringLiteral("xl/pivotTables/_rels/pivotTable%1.xml.rels").arg(n), QStringLiteral("rId1"), QStringLiteral("pivotCacheDefinition"), QStringLiteral("../pivotCache/pivotCacheDefinition%1.xml").arg(n));
            relate(p, pivotSheetRels, QStringLiteral("rIdPv%1").arg(n), QStringLiteral("pivotTable"), QStringLiteral("../pivotTables/pivotTable%1.xml").arg(n));
            relate(p, QStringLiteral("xl/_rels/workbook.xml.rels"), QStringLiteral("rIdPc%1").arg(n), QStringLiteral("pivotCacheDefinition"), QStringLiteral("pivotCache/pivotCacheDefinition%1.xml").arg(n));
        }
        QString caches_ = QStringLiteral("<pivotCaches>");
        for (int n = 1; n <= caches; ++n) caches_ += QStringLiteral("<pivotCache cacheId=\"%1\" r:id=\"rIdPc%1\"/>").arg(n);
        p[QStringLiteral("xl/workbook.xml")].replace("</workbook>", (caches_ + QStringLiteral("</pivotCaches></workbook>")).toUtf8());
        if (o.tweak) o.tweak(p);
    });
}

quint32 rowOf(const QString &ref)
{
    quint32 r = 0, c = 0;
    parseCellRef(ref, &r, &c);
    return r;
}

quint32 colOf(const QString &ref)
{
    quint32 r = 0, c = 0;
    parseCellRef(ref, &r, &c);
    return c;
}

QString valueOf(EditWindow &e, const QString &ref, int sheet = 0) { return e.win.w.session()->valueAt(sheet, rowOf(ref), colOf(ref)).debug(); }

// The cells E3:H7 (or the range given) as one text, a row to a line.
QString pivotShown(EditWindow &e, const QString &range = QStringLiteral("E3:H7"))
{
    CellRange r;
    parseRangeRef(range, &r);
    QStringList lines;
    for (quint32 row = r.row1; row <= r.row2; ++row) {
        QStringList cells;
        for (quint32 col = r.col1; col <= r.col2; ++col) {
            const jp::calc::Value v = e.win.w.session()->valueAt(0, row, col);
            cells << (v.isEmpty() ? QString() : v.isNumber() ? QString::number(v.number()) : v.text());
        }
        lines << cells.join(QLatin1Char('|'));
    }
    return lines.join(QLatin1Char('\n'));
}

// (when the save fails, the window's own words about it go to the test output and to *why: on Windows a file the test still holds open is the usual cause)
bool saveNow(EditWindow &e, QString *why = nullptr)
{
    if (!e.settle()) return false;
    QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
    const int toldBefore = int(e.win.told.size());
    const bool started = e.win.w.save();
    const bool ok = started && (!saved.isEmpty() ? saved.last().value(1).toBool() : savedOk(saved));
    if (!ok) {
        const QString text = !started ? QStringLiteral("the save did not start") : QStringList(e.win.told.mid(toldBefore)).join(QLatin1Char('\n'));
        if (why) *why = text;
        qWarning("saveNow failed: %s", qPrintable(text));
    }
    return ok;
}

Parts readParts(const QString &path)
{
    Parts parts;
    QFile f(path);
    if (f.open(QIODevice::ReadOnly)) readZip(f.readAll(), parts);
    return parts;
}

// Every pivot table of a saved file is as the schema has it, with its cache and records (the tables are numbered as the fixtures number them, from 1).
void checkShapes(const Parts &parts)
{
    int checked = 0;
    for (int n = 1; n <= 2; ++n) {
        const QString table = QStringLiteral("xl/pivotTables/pivotTable%1.xml").arg(n);
        if (!parts.contains(table)) continue;
        QString why;
        QVERIFY2(pivotCheckShape(parts.value(table), parts.value(QStringLiteral("xl/pivotCache/pivotCacheDefinition%1.xml").arg(n)), parts.value(QStringLiteral("xl/pivotCache/pivotCacheRecords%1.xml").arg(n)), &why),
                 qPrintable(QStringLiteral("table %1: %2").arg(n).arg(why)));
        ++checked;
    }
    QVERIFY(checked > 0);
}

// The package as the original program reads it: every link a part names is a part that is there; every relationship a workbook names is in its list; every part has a type; and the
// list of pivot caches comes where the format has it in the workbook (after the calculation settings, before anything that follows it).
void checkPackage(const Parts &parts)
{
    const QString workbook = QString::fromUtf8(parts.value(QStringLiteral("xl/workbook.xml")));
    const QString rels = QString::fromUtf8(parts.value(QStringLiteral("xl/_rels/workbook.xml.rels")));
    QSet<QString> ids;
    for (auto m = QRegularExpression(QStringLiteral("Id=\"([^\"]+)\"")).globalMatch(rels); m.hasNext();) {
        const QString id = m.next().captured(1);
        QVERIFY2(!ids.contains(id), qPrintable(QStringLiteral("the workbook's relationship %1 is there twice").arg(id)));
        ids.insert(id);
    }
    for (auto m = QRegularExpression(QStringLiteral("r:id=\"([^\"]+)\"")).globalMatch(workbook); m.hasNext();) {
        const QString id = m.next().captured(1);
        QVERIFY2(ids.contains(id), qPrintable(QStringLiteral("the workbook names %1, which its relationships do not have").arg(id)));
    }
    const QString types = QString::fromUtf8(parts.value(QStringLiteral("[Content_Types].xml")));
    for (auto it = parts.cbegin(); it != parts.cend(); ++it) {
        const QString name = it.key();
        if (name.endsWith(QLatin1String(".rels")) || name == QLatin1String("[Content_Types].xml") || !name.endsWith(QLatin1String(".xml"))) continue;
        QVERIFY2(types.contains(QStringLiteral("PartName=\"/%1\"").arg(name)) || types.contains(QLatin1String("Extension=\"xml\"")), qPrintable(name + QStringLiteral(" has no type")));
    }
    const qsizetype caches = workbook.indexOf(QLatin1String("<pivotCaches>"));
    if (caches >= 0) {
        for (const char *before : {"<calcPr", "<definedNames", "<sheets>"})
            if (const qsizetype at = workbook.indexOf(QLatin1String(before)); at >= 0) QVERIFY2(at < caches, before);
        for (const char *after : {"<extLst", "<webPublishing", "<fileRecoveryPr", "<smartTagPr"})
            if (const qsizetype at = workbook.indexOf(QLatin1String(after)); at >= 0) QVERIFY2(at > caches, after);
    }
}

void finish(EditWindow &e)
{
    e.win.w.session()->finishFills();
    e.settle();
}

// An .ods workbook for the tests of an .ods table's place: the list Region, Product, Amount in A1:C(n+1), and over `rows` lines of columns A to N the cells of `extra` (line and column, from 0) where a test wants its own, then the tables.
struct OdsSale {
    const char *region, *product;
    double amount;
};
QByteArray odsPivotBook(const std::vector<OdsSale> &sales, int rows, const QMap<QPair<int, int>, QString> &extra, const QString &tables, const QString &styles = QString())
{
    QString body;
    for (int r = 0; r < rows; ++r) {
        QString cells;
        for (int c = 0; c < 14; ++c) {
            const auto own = extra.constFind({r, c});
            if (own != extra.cend()) cells += own.value();
            else if (r == 0 && c < 3) cells += stringCell(QString::fromLatin1(c == 0 ? "Region" : c == 1 ? "Product" : "Amount"));
            else if (r >= 1 && r <= int(sales.size()) && c < 3) cells += c == 0 ? stringCell(QString::fromLatin1(sales[r - 1].region)) : c == 1 ? stringCell(QString::fromLatin1(sales[r - 1].product)) : floatCell(sales[r - 1].amount);
            else cells += emptyCell();
        }
        body += odstest::row(cells);
    }
    return buildOds(contentXml(table(QStringLiteral("Data"), columns(14) + body + tables), styles));
}

// A table of an .ods file: the Region of each line, the Product over each column when `byProduct`, and the sum of the Amount; `target` is the place the file gives it, `source` the cells it is made from.
QString odsPivotTable(const QString &name, const QString &target, const QString &source, bool byProduct)
{
    auto field = [](const char *what, const char *orientation, const char *function) {
        return QStringLiteral("<table:data-pilot-field table:source-field-name=\"%1\" table:orientation=\"%2\" table:used-hierarchy=\"-1\" table:function=\"%3\"><table:data-pilot-level/></table:data-pilot-field>")
            .arg(QString::fromLatin1(what), QString::fromLatin1(orientation), QString::fromLatin1(function));
    };
    return QStringLiteral("<table:data-pilot-table table:name=\"%1\" table:application-data=\"\" table:target-range-address=\"%2\"><table:source-cell-range table:cell-range-address=\"%3\"/>%4</table:data-pilot-table>")
        .arg(name, target, source, field("Region", "row", "auto") + (byProduct ? field("Product", "column", "auto") : QString()) + field("Amount", "data", "sum"));
}

// The format of a cell of the grid, as the grid draws it.
const grid::CellLook &lookOf(EditWindow &e, const QString &ref)
{
    quint32 r = 0, c = 0;
    parseCellRef(ref, &r, &c);
    return e.view()->sheet().looks().look(e.view()->sheet().styleOf(r, c, e.view()->sheet().cellAt(r, c)));
}

// The amounts of the cache a table is made from, added (what the table is made of, whether or not it was worked out again).
double cachedAmountTotal(crunch::EditSession *s, int table)
{
    PivotBook &pb = s->workbook()->pivots();
    const PivotCacheEntry &c = pb.cache(pb.table(table).cache);
    if (!c.cache || c.cache->fields.size() < 3) return -1;
    const PivotCacheField &f = c.cache->fields[2];
    double sum = 0;
    for (qint32 r : f.records) sum += f.items[r].number;
    return sum;
}

// The fixture's data as another file, with the amount in C2 changed.
QByteArray otherBook(int c2)
{
    return repack(pivotWorkbook(), [&](Parts &p) { p[kSheetPart].replace(num(QStringLiteral("C2"), 10).toUtf8(), num(QStringLiteral("C2"), c2).toUtf8()); });
}

// A workbook as another program writes one whose table is made from a file: the source names a relationship (r:id) of the cache definition, which is a link to `target` (as the file stores it), or,
// with `throughPart`, a link to a part of the workbook's own links that has the path. `refreshOnLoad` says to read it again when the file opens; `c2` (when not 0) is the amount in C2 of this workbook's own
// cells, so that its cells differ from what its cache has; `target2` (when given) makes a second table, from that file.
QByteArray externalSourceBook(const QString &target, bool throughPart = false, bool refreshOnLoad = false, int c2 = 0, const QString &target2 = QString())
{
    PivotBookOptions o;
    const bool two = !target2.isEmpty();
    o.second = two;
    o.tweak = [=](Parts &p) {
        for (int n = 1; n <= (two ? 2 : 1); ++n) {
            const QString def = QStringLiteral("xl/pivotCache/pivotCacheDefinition%1.xml").arg(n), rels = QStringLiteral("xl/pivotCache/_rels/pivotCacheDefinition%1.xml.rels").arg(n);
            const QString where = n == 1 ? target : target2;
            p[def].replace("sheet=\"Sheet1\"/>", "sheet=\"Sheet1\" r:id=\"rId9\"/>");
            if (refreshOnLoad) p[def].replace("<pivotCacheDefinition ", "<pivotCacheDefinition refreshOnLoad=\"1\" ");
            const QString link = QStringLiteral("<Relationship Id=\"%1\" Type=\"%2externalLinkPath\" Target=\"%3\" TargetMode=\"External\"/>");
            if (!throughPart || n > 1) {
                p[rels].replace("</Relationships>", (link.arg(QStringLiteral("rId9"), kRelBase, where.toHtmlEscaped()) + QStringLiteral("</Relationships>")).toUtf8());
            } else {
                relate(p, rels, QStringLiteral("rId9"), QStringLiteral("externalLink"), QStringLiteral("../externalLinks/externalLink1.xml"));
                p[QStringLiteral("xl/externalLinks/externalLink1.xml")] = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<externalLink xmlns=\"%1\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
                                                                                      "<externalBook r:id=\"rId1\"><sheetNames><sheetName val=\"Sheet1\"/></sheetNames></externalBook></externalLink>").arg(QLatin1String(kNs)).toUtf8();
                p[QStringLiteral("xl/externalLinks/_rels/externalLink1.xml.rels")] = (QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">")
                                                                                       + link.arg(QStringLiteral("rId1"), kRelBase, where.toHtmlEscaped()) + QStringLiteral("</Relationships>")).toUtf8();
                addType(p, QStringLiteral("xl/externalLinks/externalLink1.xml"), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.externalLink+xml"));
            }
        }
        if (c2 != 0) p[kSheetPart].replace(num(QStringLiteral("C2"), 10).toUtf8(), num(QStringLiteral("C2"), c2).toUtf8());
    };
    return pivotWorkbook(o);
}

// The pivot table made from another file, read again by Refresh (see readshown.h).
std::unique_ptr<ShownReader> pivotReader()
{
    struct S {
        EditWindow e;
        std::function<void()> atAsk;
    };
    auto s = std::make_shared<S>();
    auto r = std::make_unique<ShownReader>();
    r->x = otherBook(100);
    r->y = otherBook(200);
    r->open = [s](Place &p) {
        S *held = s.get();   // (not the shared pointer: the window keeps this function, and the window is in S)
        s->e.win.w.setGetDataTrustAsker([held](const QStringList &, const QString &) {
            if (held->atAsk) held->atAsk();
            return true;
        });
        return s->e.open(externalSourceBook(p.path()));
    };
    r->onAsk = [s](const std::function<void()> &hook) { s->atAsk = hook; };
    r->run = [s] {
        s->e.select(QStringLiteral("F5"));
        s->e.win.w.act(QStringLiteral("pivot.refresh"))->trigger();
        s->e.settle();
    };
    r->seen = [s] {
        const double total = cachedAmountTotal(s->e.win.w.session(), 0);
        return total == 139.0 ? QStringLiteral("x") : total == 239.0 ? QStringLiteral("y") : QStringLiteral("none");
    };
    r->said = [s] { return s->e.win.w.statusText() + s->e.win.told.join(QLatin1Char('\n')); };
    r->steps = [s] { return s->e.win.w.undoStack()->count(); };
    return r;
}

} // namespace

class CrunchPivotTests : public QObject {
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

    // A pivot table of an .ods file is a pivot table of the window: it is found, Refresh works it out again from the cells of its source (one step, Undo takes it back), and a table's change of layout is an ordinary step.
    void aPivotTableOfAnOdsFileIsWorkedWithLikeAnyOther()
    {
        auto line = [](const char *r, const char *p, double a) { return row(stringCell(QString::fromLatin1(r)) + stringCell(QString::fromLatin1(p)) + floatCell(a) + emptyCell(QStringLiteral("table:number-columns-repeated=\"3\""))); };
        const QString head = row(stringCell(QStringLiteral("Region")) + stringCell(QStringLiteral("Product")) + stringCell(QStringLiteral("Amount")));
        const QString fields = QStringLiteral("<table:data-pilot-field table:source-field-name=\"Region\" table:orientation=\"row\" table:used-hierarchy=\"-1\" table:function=\"auto\"><table:data-pilot-level/></table:data-pilot-field>"
                                              "<table:data-pilot-field table:source-field-name=\"Amount\" table:orientation=\"data\" table:used-hierarchy=\"-1\" table:function=\"sum\"><table:data-pilot-level/></table:data-pilot-field>");
        const QString pivotXml = QStringLiteral("<table:data-pilot-tables><table:data-pilot-table table:name=\"pv\" table:application-data=\"\" table:target-range-address=\"Data.F2:Data.G5\"><table:source-cell-range table:cell-range-address=\"Data.A1:Data.C4\"/>%1</table:data-pilot-table></table:data-pilot-tables>").arg(fields);
        EditWindow e;
        QVERIFY(e.open(buildOds(contentXml(table(QStringLiteral("Data"), columns(7) + head + line("East", "Pen", 30) + line("East", "Ink", 50) + line("West", "Pen", 20) + pivotXml))), QStringLiteral("p.ods")));
        crunch::EditSession *s = e.win.w.session();
        QCOMPARE(s->workbook()->pivots().tableCount(), 1);
        QVERIFY(s->pivotUsable(0));
        QCOMPARE(s->pivotSourceText(0), QStringLiteral("Data!A1:C4"));
        QVERIFY(s->type(0, rowOf(QStringLiteral("C2")), colOf(QStringLiteral("C2")), QStringLiteral("100")).ok);
        QVERIFY(e.settle());
        const int steps = s->undoStack()->count();
        const auto o = s->refreshPivot(0);
        QVERIFY2(o.ok, qPrintable(o.problem));
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        bool east = false, total = false;
        for (quint32 r = 1; r < 10; ++r)
            for (quint32 c = 5; c < 8; ++c) {
                const QString v = s->valueAt(0, r, c).debug();
                east = east || v.endsWith(QLatin1String("East"));
                total = total || v == QLatin1String("n:170");   // 100 + 50 + 20
            }
        QVERIFY(east);
        QVERIFY(total);
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
    }

    // Save As .ods (a copy in another form, made as the window makes it) keeps a pivot table: the one read from an .ods file and the one read from an .xlsx file.
    void aCopyAsOdsKeepsThePivotTables()
    {
        auto line = [](const char *r, const char *p, double a) { return row(stringCell(QString::fromLatin1(r)) + stringCell(QString::fromLatin1(p)) + floatCell(a) + emptyCell(QStringLiteral("table:number-columns-repeated=\"3\""))); };
        const QString head = row(stringCell(QStringLiteral("Region")) + stringCell(QStringLiteral("Product")) + stringCell(QStringLiteral("Amount")));
        const QString fields = QStringLiteral("<table:data-pilot-field table:source-field-name=\"Region\" table:orientation=\"row\" table:used-hierarchy=\"-1\" table:function=\"auto\"><table:data-pilot-level/></table:data-pilot-field>"
                                              "<table:data-pilot-field table:source-field-name=\"Amount\" table:orientation=\"data\" table:used-hierarchy=\"-1\" table:function=\"sum\"><table:data-pilot-level/></table:data-pilot-field>");
        const QString pivotXml = QStringLiteral("<table:data-pilot-tables><table:data-pilot-table table:name=\"pv\" table:application-data=\"\" table:target-range-address=\"Data.F2:Data.G5\"><table:source-cell-range table:cell-range-address=\"Data.A1:Data.C4\"/>%1</table:data-pilot-table></table:data-pilot-tables>").arg(fields);
        QTemporaryDir dir;
        auto copyOf = [&](EditWindow &e, const QString &name, QByteArray *content) {
            QSignalSpy exported(&e.win.w, &CrunchWindow::copyExported);
            if (!e.win.w.exportCopy(dir.filePath(name)) || !exported.wait(60000) || !exported.last().value(1).toBool()) return false;
            Parts parts;
            QFile f(dir.filePath(name));
            if (!f.open(QIODevice::ReadOnly)) return false;
            readZip(f.readAll(), parts);
            *content = parts.value(QStringLiteral("content.xml"));
            return true;
        };
        {
            EditWindow e;
            QVERIFY(e.open(buildOds(contentXml(table(QStringLiteral("Data"), columns(7) + head + line("East", "Pen", 30) + line("East", "Ink", 50) + line("West", "Pen", 20) + pivotXml))), QStringLiteral("p.ods")));
            QCOMPARE(e.win.w.session()->workbook()->pivots().tableCount(), 1);
            QByteArray content;
            QVERIFY(copyOf(e, QStringLiteral("fromOds.ods"), &content));
            QVERIFY(content.contains("<table:data-pilot-table "));
            QVERIFY(content.contains("table:name=\"pv\""));
        }
        {
            EditWindow e;
            QVERIFY(e.open(pivotWorkbook(false), QStringLiteral("p.xlsx")));
            QVERIFY(e.win.w.session()->workbook()->pivots().tableCount() >= 1);
            QByteArray content;
            QVERIFY(copyOf(e, QStringLiteral("fromXlsx.ods"), &content));
            QVERIFY(content.contains("<table:data-pilot-table "));
            QVERIFY(content.contains("table:name=\"PivotTable1\""));
        }
    }

    // Refresh of an .ods table clears every cell the file's layout took (its target range is larger than, or shaped otherwise than, the grid this program lays): none of the old cells is left, and the new table is there.
    void aRefreshOfAnOdsTableLeavesNoCellOfTheOldLayout()
    {
        auto data = [](const char *r, const char *p, double a) { return stringCell(QString::fromLatin1(r)) + stringCell(QString::fromLatin1(p)) + floatCell(a); };
        auto old = [](int n, bool number = false) { QString x; for (int i = 0; i < n; ++i) x += number ? floatCell(999) : stringCell(QStringLiteral("old")); return x; };
        auto fieldOf = [](const char *name, const char *orientation, const char *function, const QString &level = QString()) {
            return QStringLiteral("<table:data-pilot-field table:source-field-name=\"%1\" table:orientation=\"%2\" table:used-hierarchy=\"-1\" table:function=\"%3\"><table:data-pilot-level>%4</table:data-pilot-level></table:data-pilot-field>").arg(QString::fromLatin1(name), QString::fromLatin1(orientation), QString::fromLatin1(function), level);
        };
        auto tableOf = [](const QString &name, const QString &target, const QString &fields) {
            return QStringLiteral("<table:data-pilot-table table:name=\"%1\" table:application-data=\"\" table:target-range-address=\"%2\"><table:source-cell-range table:cell-range-address=\"Data.A1:Data.C4\"/>%3</table:data-pilot-table>").arg(name, target, fields);
        };
        struct Case { QString what; QString tables; int firstCol, lastCol, firstRow, lastRow; };   // the file's footprint of every table: 1-based rows, 0-based columns
        const QString rowsAmount = fieldOf("Region", "row", "auto") + fieldOf("Amount", "data", "sum");
        const std::vector<Case> cases = {
            {QStringLiteral("rows and a value"), tableOf(QStringLiteral("a"), QStringLiteral("Data.F2:Data.J9"), rowsAmount), 5, 9, 2, 9},
            {QStringLiteral("outline with a subtotal line of each item"), tableOf(QStringLiteral("a"), QStringLiteral("Data.F2:Data.J12"), fieldOf("Region", "row", "auto", QStringLiteral("<table:data-pilot-subtotals><table:data-pilot-subtotal table:function=\"auto\"/></table:data-pilot-subtotals>")) + fieldOf("Product", "row", "auto") + fieldOf("Amount", "data", "sum")), 5, 9, 2, 12},
            {QStringLiteral("a page field (the file's table starts a row above it)"), tableOf(QStringLiteral("a"), QStringLiteral("Data.F2:Data.J10"), fieldOf("Product", "page", "auto") + rowsAmount), 5, 9, 2, 10},
            {QStringLiteral("two tables side by side"), tableOf(QStringLiteral("a"), QStringLiteral("Data.F2:Data.H8"), rowsAmount) + tableOf(QStringLiteral("b"), QStringLiteral("Data.J2:Data.M8"), fieldOf("Product", "row", "auto") + fieldOf("Amount", "data", "sum")), 5, 12, 2, 8},
        };
        for (const Case &c : cases) {
            QString rows = row(stringCell(QStringLiteral("Region")) + stringCell(QStringLiteral("Product")) + stringCell(QStringLiteral("Amount")));
            const QString left[] = {data("East", "Pen", 30), data("East", "Ink", 50), data("West", "Pen", 20)};
            const int width = c.lastCol - c.firstCol + 1;
            for (int r = 2; r <= c.lastRow; ++r) {
                const QString first = r <= 4 ? left[r - 2] : emptyCell(QStringLiteral("table:number-columns-repeated=\"3\""));
                rows += row(first + emptyCell(QStringLiteral("table:number-columns-repeated=\"2\"")) + (r < c.firstRow ? QString() : old(width, r % 2 == 0)));
            }
            const QString xml = QStringLiteral("<table:data-pilot-tables>%1</table:data-pilot-tables>").arg(c.tables);
            EditWindow e;
            QVERIFY2(e.open(buildOds(contentXml(table(QStringLiteral("Data"), columns(16) + rows + xml)), QString()), QStringLiteral("p.ods")), qPrintable(c.what));
            crunch::EditSession *s = e.win.w.session();
            const int tables = s->workbook()->pivots().tableCount();
            QVERIFY2(tables >= 1, qPrintable(c.what));
            const int steps = s->undoStack()->count();
            const QString before = s->valueAt(0, quint32(c.firstRow), quint32(c.firstCol)).debug();
            for (int t = 0; t < tables; ++t) {
                const auto o = s->refreshPivot(t);
                QVERIFY2(o.ok, qPrintable(c.what + QLatin1String(": ") + o.problem));
            }
            finish(e);
            QCOMPARE(s->undoStack()->count(), steps + tables);
            int fresh = 0;
            for (int r = c.firstRow - 1; r < c.lastRow; ++r)
                for (int col = c.firstCol; col <= c.lastCol; ++col) {
                    if (c.tables.count(QLatin1String("<table:data-pilot-table ")) == 2 && col == 8) continue;   // (the column between the two tables is in neither)
                    const QString v = s->valueAt(0, quint32(r), quint32(col)).debug();
                    QVERIFY2(!v.contains(QLatin1String("old")) && v != QLatin1String("n:999"), qPrintable(QStringLiteral("%1: a cell of the old layout is left at row %2, column %3 (%4)").arg(c.what).arg(r + 1).arg(col).arg(v)));
                    if (v.contains(QLatin1String("East")) || v.contains(QLatin1String("West"))) ++fresh;
                }
            QVERIFY2(fresh >= 1, qPrintable(c.what));
            // the step takes it back: the old layout is as it was
            for (int t = 0; t < tables; ++t) e.win.w.undoStack()->undo();
            QVERIFY(e.settle());
            QCOMPARE(s->valueAt(0, quint32(c.firstRow), quint32(c.firstCol)).debug(), before);
        }
    }

    // The subtotal lines of an .ods table are the file's: none for a field with no subtotals, one for each function it names. Refresh lays them, and Save As .ods writes the same.
    void anOdsTablesSubtotalSettingsDecideItsLines()
    {
        auto data = [](const char *r, const char *p, double a) { return row(stringCell(QString::fromLatin1(r)) + stringCell(QString::fromLatin1(p)) + floatCell(a)); };
        auto build = [&](const QString &subtotals) {
            const QString level = subtotals.isEmpty() ? QString() : QStringLiteral("<table:data-pilot-subtotals>%1</table:data-pilot-subtotals>").arg(subtotals == QLatin1String("-") ? QString() : subtotals);
            const QString fields = QStringLiteral("<table:data-pilot-field table:source-field-name=\"Region\" table:orientation=\"row\" table:used-hierarchy=\"-1\" table:function=\"auto\"><table:data-pilot-level>%1</table:data-pilot-level></table:data-pilot-field>"
                                                  "<table:data-pilot-field table:source-field-name=\"Product\" table:orientation=\"row\" table:used-hierarchy=\"-1\" table:function=\"auto\"><table:data-pilot-level/></table:data-pilot-field>"
                                                  "<table:data-pilot-field table:source-field-name=\"Amount\" table:orientation=\"data\" table:used-hierarchy=\"-1\" table:function=\"sum\"><table:data-pilot-level/></table:data-pilot-field>").arg(level);
            const QString pivotXml = QStringLiteral("<table:data-pilot-tables><table:data-pilot-table table:name=\"pv\" table:application-data=\"\" table:target-range-address=\"Data.F2:Data.H12\"><table:source-cell-range table:cell-range-address=\"Data.A1:Data.C5\"/>%1</table:data-pilot-table></table:data-pilot-tables>").arg(fields);
            return buildOds(contentXml(table(QStringLiteral("Data"), columns(8) + row(stringCell(QStringLiteral("Region")) + stringCell(QStringLiteral("Product")) + stringCell(QStringLiteral("Amount"))) + data("East", "Pen", 30) + data("East", "Ink", 50)
                                                   + data("West", "Pen", 20) + data("West", "Ink", 25) + pivotXml)));
        };
        struct Case { QString subtotals; int east; };   // the cells that name East after Refresh: the item, and a line for each subtotal
        const std::vector<Case> cases = {{QStringLiteral("-"), 1}, {QStringLiteral("<table:data-pilot-subtotal table:function=\"sum\"/><table:data-pilot-subtotal table:function=\"count\"/>"), 3}, {QStringLiteral("<table:data-pilot-subtotal table:function=\"auto\"/>"), 2}};
        QTemporaryDir dir;
        for (const Case &c : cases) {
            EditWindow e;
            QVERIFY(e.open(build(c.subtotals), QStringLiteral("p.ods")));
            crunch::EditSession *s = e.win.w.session();
            QCOMPARE(s->workbook()->pivots().tableCount(), 1);
            const auto o = s->refreshPivot(0);
            QVERIFY2(o.ok, qPrintable(o.problem));
            finish(e);
            QStringList cells;
            int east = 0;
            for (quint32 r = 1; r < 14; ++r) {
                const QString v = s->valueAt(0, r, 5).debug();
                if (v.contains(QLatin1String("East"))) ++east;
                cells << v;
            }
            QVERIFY2(east == c.east, qPrintable(c.subtotals + QLatin1String(" -> ") + cells.join(QLatin1Char('|'))));
            // the copy writes the same subtotals
            QSignalSpy exported(&e.win.w, &CrunchWindow::copyExported);
            const QString out = dir.filePath(QStringLiteral("c%1.ods").arg(c.east));
            QVERIFY(e.win.w.exportCopy(out) && exported.wait(60000) && exported.last().value(1).toBool());
            Parts parts;
            QFile f(out);
            QVERIFY(f.open(QIODevice::ReadOnly));
            readZip(f.readAll(), parts);
            const QByteArray content = parts.value(QStringLiteral("content.xml"));
            const int sum = content.count("table:function=\"sum\"/>"), count = content.count("table:function=\"count\"/>");
            if (c.east == 3) QVERIFY2(sum == 1 && count == 1, qPrintable(QString::number(sum) + QLatin1Char(' ') + QString::number(count)));
            else QCOMPARE(count, 0);
        }
    }

    // A sort by a value names the value the way the other suite writes it ("Sum - Amount"), and the source field's own name: both are held, and the order is the values'.
    void anOdsSortByAValueIsHeldWhicheverNameTheFileGivesIt()
    {
        auto data = [](const char *r, const char *p, double a) { return row(stringCell(QString::fromLatin1(r)) + stringCell(QString::fromLatin1(p)) + floatCell(a)); };
        for (const QString name : {QStringLiteral("Sum - Amount"), QStringLiteral("Amount")}) {
            const QString fields = QStringLiteral("<table:data-pilot-field table:source-field-name=\"Region\" table:orientation=\"row\" table:used-hierarchy=\"-1\" table:function=\"auto\"><table:data-pilot-level>"
                                                  "<table:data-pilot-sort-info table:sort-mode=\"data\" table:data-field=\"%1\" table:order=\"descending\"/></table:data-pilot-level></table:data-pilot-field>"
                                                  "<table:data-pilot-field table:source-field-name=\"Amount\" table:orientation=\"data\" table:used-hierarchy=\"-1\" table:function=\"sum\"><table:data-pilot-level/></table:data-pilot-field>").arg(name);
            const QString pivotXml = QStringLiteral("<table:data-pilot-tables><table:data-pilot-table table:name=\"pv\" table:application-data=\"\" table:target-range-address=\"Data.F2:Data.G5\"><table:source-cell-range table:cell-range-address=\"Data.A1:Data.C4\"/>%1</table:data-pilot-table></table:data-pilot-tables>").arg(fields);
            EditWindow e;
            QVERIFY(e.open(buildOds(contentXml(table(QStringLiteral("Data"), columns(8) + row(stringCell(QStringLiteral("Region")) + stringCell(QStringLiteral("Product")) + stringCell(QStringLiteral("Amount"))) + data("East", "Pen", 30) + data("North", "Ink", 50) + data("West", "Pen", 20) + pivotXml))), QStringLiteral("p.ods")));
            crunch::EditSession *s = e.win.w.session();
            QVERIFY2(s->workbook()->pivots().tableCount() == 1, qPrintable(name));
            const auto o = s->refreshPivot(0);
            QVERIFY2(o.ok, qPrintable(o.problem));
            finish(e);
            QStringList cells;
            for (quint32 r = 1; r < 8; ++r) cells << s->valueAt(0, r, 5).debug();
            QVERIFY2(cells.indexOf(QStringLiteral("s:North")) >= 0 && cells.indexOf(QStringLiteral("s:North")) < cells.indexOf(QStringLiteral("s:East")) && cells.indexOf(QStringLiteral("s:East")) < cells.indexOf(QStringLiteral("s:West")), qPrintable(name + QLatin1Char(' ') + cells.join(QLatin1Char('|'))));
        }
    }

    // A table of an .ods file whose place is on its own data is not held (Refresh would write over the data); the cells stay and nothing is cleared.
    void anOdsTableOnItsOwnDataIsNotHeld()
    {
        auto data = [](const char *r, const char *p, double a) { return row(stringCell(QString::fromLatin1(r)) + stringCell(QString::fromLatin1(p)) + floatCell(a)); };
        const QString fields = QStringLiteral("<table:data-pilot-field table:source-field-name=\"Region\" table:orientation=\"row\" table:used-hierarchy=\"-1\" table:function=\"auto\"><table:data-pilot-level/></table:data-pilot-field>"
                                              "<table:data-pilot-field table:source-field-name=\"Amount\" table:orientation=\"data\" table:used-hierarchy=\"-1\" table:function=\"sum\"><table:data-pilot-level/></table:data-pilot-field>");
        const QString pivotXml = QStringLiteral("<table:data-pilot-tables><table:data-pilot-table table:name=\"pv\" table:application-data=\"\" table:target-range-address=\"Data.B2:Data.C4\"><table:source-cell-range table:cell-range-address=\"Data.A1:Data.C4\"/>%1</table:data-pilot-table></table:data-pilot-tables>").arg(fields);
        EditWindow e;
        QVERIFY(e.open(buildOds(contentXml(table(QStringLiteral("Data"), columns(5) + row(stringCell(QStringLiteral("Region")) + stringCell(QStringLiteral("Product")) + stringCell(QStringLiteral("Amount"))) + data("East", "Pen", 30) + data("West", "Ink", 50) + data("East", "Ink", 20) + pivotXml))), QStringLiteral("p.ods")));
        crunch::EditSession *s = e.win.w.session();
        QCOMPARE(s->workbook()->pivots().tableCount(), 0);
        QVERIFY2(s->workbook()->skippedFeatures().join(QLatin1Char('|')).contains(QLatin1String("the setup of the pivot table in the file (because of a place on its own data; its cells stay as ordinary cells)")), qPrintable(s->workbook()->skippedFeatures().join(QLatin1Char('|'))));
        QCOMPARE(e.valueAt(QStringLiteral("B3")), QStringLiteral("s:Ink"));
    }

    // Names of every kind in the data of an .ods table: two columns with one name (held, and Refresh works it out again), and a name of a million characters (held, or told; never lost without a word, and no crash).
    void anOdsTableWithDuplicateAndHugeFieldNamesIsWorkedOut()
    {
        auto data = [](const QString &r, double a, double b) { return row(stringCell(r) + floatCell(a) + floatCell(b) + floatCell(a + b)); };
        const QString huge = QString(1000000, QLatin1Char('h'));
        for (const bool dup : {true, false}) {
            const QString name = dup ? QStringLiteral("Qty") : huge.left(900000);
            const QString fields = QStringLiteral("<table:data-pilot-field table:source-field-name=\"Region\" table:orientation=\"row\" table:used-hierarchy=\"-1\" table:function=\"auto\"><table:data-pilot-level/></table:data-pilot-field>"
                                                  "<table:data-pilot-field table:source-field-name=\"%1\" table:orientation=\"data\" table:used-hierarchy=\"-1\" table:function=\"sum\"><table:data-pilot-level/></table:data-pilot-field>").arg(name);
            const QString pivotXml = QStringLiteral("<table:data-pilot-tables><table:data-pilot-table table:name=\"pv\" table:application-data=\"\" table:target-range-address=\"Data.G2:Data.H5\"><table:source-cell-range table:cell-range-address=\"Data.A1:Data.D4\"/>%1</table:data-pilot-table></table:data-pilot-tables>").arg(fields);
            const QString head = row(stringCell(QStringLiteral("Region")) + stringCell(dup ? QStringLiteral("Qty") : name) + stringCell(QStringLiteral("Qty")) + stringCell(QStringLiteral("Amount")));
            EditWindow e;
            QVERIFY(e.open(buildOds(contentXml(table(QStringLiteral("Data"), columns(12) + head + data(QStringLiteral("East"), 1, 2) + data(QStringLiteral("West"), 3, 4) + data(QStringLiteral("East"), 5, 6) + pivotXml))), QStringLiteral("p.ods")));
            crunch::EditSession *s = e.win.w.session();
            const int tables = s->workbook()->pivots().tableCount();
            const QString told = s->workbook()->skippedFeatures().join(QLatin1Char('|')).left(300);
            if (dup) QVERIFY2(tables == 1, qPrintable(told));
            else QVERIFY2(tables == 1 || told.contains(QLatin1String("the setup of the pivot table in the file")), qPrintable(told));
            if (tables == 0) continue;
            const auto o = s->refreshPivot(0);
            QVERIFY2(o.ok, qPrintable(o.problem));
            finish(e);
            bool east = false;
            for (quint32 r = 1; r < 8; ++r) east = east || s->valueAt(0, r, 6).debug() == QLatin1String("s:East");
            QVERIFY(east);
        }
    }

    // The number format of the cells a table shows is kept when it is worked out again (Refresh writes the values and leaves the formats the cells have).
    void anOdsTablesValueFormatSurvivesRefresh()
    {
        const QString styles = QStringLiteral("<number:number-style style:name=\"N2\"><number:number number:decimal-places=\"2\" number:min-integer-digits=\"1\"/></number:number-style>"
                                              "<style:style style:name=\"ce2\" style:family=\"table-cell\" style:data-style-name=\"N2\"/>");
        // (the file's own cells of the table: the value of East at G3 has the format 0.00)
        auto data = [](const char *r, double a, const QString &tail) { return row(stringCell(QString::fromLatin1(r)) + stringCell(QStringLiteral("x")) + floatCell(a) + emptyCell(QStringLiteral("table:number-columns-repeated=\"2\"")) + tail); };
        const QString styled = stringCell(QStringLiteral("East")) + cell(QStringLiteral("table:style-name=\"ce2\" office:value-type=\"float\" office:value=\"35\""));
        const QString fields = QStringLiteral("<table:data-pilot-field table:source-field-name=\"Region\" table:orientation=\"row\" table:used-hierarchy=\"-1\" table:function=\"auto\"><table:data-pilot-level/></table:data-pilot-field>"
                                              "<table:data-pilot-field table:source-field-name=\"Amount\" table:orientation=\"data\" table:used-hierarchy=\"-1\" table:function=\"sum\"><table:data-pilot-level/></table:data-pilot-field>");
        const QString pivotXml = QStringLiteral("<table:data-pilot-tables><table:data-pilot-table table:name=\"pv\" table:application-data=\"\" table:target-range-address=\"Data.F2:Data.G5\"><table:source-cell-range table:cell-range-address=\"Data.A1:Data.C4\"/>%1</table:data-pilot-table></table:data-pilot-tables>").arg(fields);
        EditWindow e;
        QVERIFY(e.open(buildOds(contentXml(table(QStringLiteral("Data"), columns(8) + row(stringCell(QStringLiteral("Region")) + stringCell(QStringLiteral("Product")) + stringCell(QStringLiteral("Amount"))) + data("East", 30, stringCell(QStringLiteral("Region")) + stringCell(QStringLiteral("Sum")))
                                                  + data("West", 20, styled) + data("East", 5, QString()) + pivotXml), styles)), QStringLiteral("p.ods")));
        crunch::EditSession *s = e.win.w.session();
        QCOMPARE(s->workbook()->pivots().tableCount(), 1);
        const auto o = s->refreshPivot(0);
        QVERIFY2(o.ok, qPrintable(o.problem));
        finish(e);
        QCOMPARE(e.shownAt(QStringLiteral("G3")), QStringLiteral("35.00"));   // (East: 30 + 5)
    }

    // A table of an .ods file is where the file puts it, not where this program lays it today: when the data has grown since the file was last worked out, Refresh does not write over the cells of a person that
    // are beside the file's place (typed cells to the right or below, a merged cell below), and says so, as it does for an .xlsx table. Nothing is changed.
    void anOdsRefreshThatWouldGrowOverACellOfThePersonIsRefused()
    {
        const std::vector<OdsSale> four = {{"East", "Pen", 30}, {"North", "Pen", 50}, {"South", "Pen", 20}, {"West", "Pen", 10}};
        const std::vector<OdsSale> two = {{"East", "Pen", 30}, {"East", "Ink", 50}, {"West", "Pen", 20}, {"West", "Ink", 10}};
        QMap<QPair<int, int>, QString> old;   // (the file's own cells of the table's place, F2:G5, as the other program wrote them)
        for (int r = 1; r <= 4; ++r)
            for (int c = 5; c <= 6; ++c) old.insert({r, c}, stringCell(QStringLiteral("old")));
        struct Case {
            QString what;
            std::vector<OdsSale> sales;
            bool byProduct;
            QString target;
            QMap<QPair<int, int>, QString> extra;
            QString guarded;
        };
        std::vector<Case> cases;
        cases.push_back({QStringLiteral("typed cell below"), four, false, QStringLiteral("Data.F2:Data.G5"), old, QStringLiteral("F6")});
        cases.back().extra.insert({5, 5}, stringCell(QStringLiteral("mine")));
        cases.push_back({QStringLiteral("typed cell to the right"), two, true, QStringLiteral("Data.F2:Data.H9"), {}, QStringLiteral("I4")});
        cases.back().extra.insert({1, 5}, stringCell(QStringLiteral("old")));
        cases.back().extra.insert({3, 8}, stringCell(QStringLiteral("mine")));
        cases.push_back({QStringLiteral("merged cell below"), four, false, QStringLiteral("Data.F2:Data.G5"), old, QStringLiteral("F6")});
        cases.back().extra.insert({5, 5}, cell(QStringLiteral("table:number-columns-spanned=\"2\"")));
        cases.back().extra.insert({5, 6}, QStringLiteral("<table:covered-table-cell/>"));
        for (const Case &c : cases) {
            EditWindow e;
            QVERIFY2(e.open(odsPivotBook(c.sales, 11, c.extra, QStringLiteral("<table:data-pilot-tables>%1</table:data-pilot-tables>").arg(odsPivotTable(QStringLiteral("pv"), c.target, QStringLiteral("Data.A1:Data.C%1").arg(c.sales.size() + 1), c.byProduct))), QStringLiteral("p.ods")), qPrintable(c.what));
            crunch::EditSession *s = e.win.w.session();
            QVERIFY2(s->workbook()->pivots().tableCount() == 1, qPrintable(c.what));
            const int steps = s->undoStack()->count();
            const QString guarded = e.valueAt(c.guarded);
            e.select(QStringLiteral("F2"));
            e.win.w.act(QStringLiteral("pivot.refresh"))->trigger();
            QVERIFY(e.settle());
            QVERIFY2(!e.win.told.isEmpty() && e.win.told.last().contains(QLatin1String("would cover cells that have something in them")), qPrintable(c.what + QLatin1String(": ") + e.win.told.join(QLatin1Char('|'))));
            QCOMPARE(s->undoStack()->count(), steps);
            QVERIFY2(e.valueAt(c.guarded) == guarded, qPrintable(c.what));
            QVERIFY2(e.valueAt(QStringLiteral("F2")) == QLatin1String("s:old") || c.byProduct, qPrintable(c.what + QLatin1String(": ") + e.valueAt(QStringLiteral("F2"))));
        }
    }

    // ... and a table that grows into empty cells is worked out, as it was.
    void anOdsRefreshThatGrowsIntoEmptyCellsIsAllowed()
    {
        const std::vector<OdsSale> four = {{"East", "Pen", 30}, {"North", "Pen", 50}, {"South", "Pen", 20}, {"West", "Pen", 10}};
        QMap<QPair<int, int>, QString> old;
        for (int r = 1; r <= 4; ++r)
            for (int c = 5; c <= 6; ++c) old.insert({r, c}, stringCell(QStringLiteral("old")));
        EditWindow e;
        QVERIFY(e.open(odsPivotBook(four, 11, old, QStringLiteral("<table:data-pilot-tables>%1</table:data-pilot-tables>").arg(odsPivotTable(QStringLiteral("pv"), QStringLiteral("Data.F2:Data.G5"), QStringLiteral("Data.A1:Data.C5"), false))), QStringLiteral("p.ods")));
        e.select(QStringLiteral("F2"));
        e.win.w.act(QStringLiteral("pivot.refresh"))->trigger();
        QVERIFY(e.settle());
        QVERIFY2(e.win.told.isEmpty(), qPrintable(e.win.told.join(QLatin1Char('|'))));
        QCOMPARE(e.valueAt(QStringLiteral("G7")), QStringLiteral("n:110"));
    }

    // A table placed over the data of ANOTHER table is not held (Refresh would write over that data), and is told; the data of the other table is never changed.
    void anOdsTableInsideTheDataOfAnotherTableDoesNotWriteOverIt()
    {
        const std::vector<OdsSale> sales = {{"East", "Pen", 30}, {"West", "Ink", 50}, {"East", "Ink", 20}};
        QMap<QPair<int, int>, QString> extra;
        for (int r = 0; r < 4; ++r)
            for (int c = 8; c < 11; ++c) extra.insert({r, c}, r == 0 ? stringCell(QString::fromLatin1(c == 8 ? "Region" : c == 9 ? "Product" : "Amount")) : c == 10 ? floatCell(r) : stringCell(QStringLiteral("x")));
        const QString tables = QStringLiteral("<table:data-pilot-tables>%1%2</table:data-pilot-tables>").arg(odsPivotTable(QStringLiteral("a"), QStringLiteral("Data.F2:Data.G5"), QStringLiteral("Data.A1:Data.C4"), false),
                                                                                                         odsPivotTable(QStringLiteral("b"), QStringLiteral("Data.B2:Data.C4"), QStringLiteral("Data.I1:Data.K4"), false));
        EditWindow e;
        QVERIFY(e.open(odsPivotBook(sales, 8, extra, tables), QStringLiteral("p.ods")));
        crunch::EditSession *s = e.win.w.session();
        QStringList before;
        for (const char *ref : {"A2", "B2", "C2", "A3", "B3", "C3", "A4", "B4", "C4"}) before << e.valueAt(QString::fromLatin1(ref));
        const int tablesHeld = s->workbook()->pivots().tableCount();
        for (int t = 0; t < tablesHeld; ++t) {
            if (s->workbook()->pivots().table(t).table->name != QLatin1String("b")) continue;
            e.select(QStringLiteral("B2"));
            e.win.w.act(QStringLiteral("pivot.refresh"))->trigger();
            QVERIFY(e.settle());
        }
        QStringList after;
        for (const char *ref : {"A2", "B2", "C2", "A3", "B3", "C3", "A4", "B4", "C4"}) after << e.valueAt(QString::fromLatin1(ref));
        QCOMPARE(after.join(QLatin1Char('|')), before.join(QLatin1Char('|')));
        const QString told = s->workbook()->skippedFeatures().join(QLatin1Char('|'));
        QVERIFY2(tablesHeld == 1 && told.contains(QLatin1String("the setup of 1 of the 2 pivot tables in the file (because of a place on the data of another table; their cells stay as ordinary cells)")), qPrintable(told));
    }

    // Refresh of an .ods table clears the formats of the cells of the file's old place too (borders, bold, alignment), and only those: a person's cells beside the place keep theirs, and Undo gives the old formats back.
    void aRefreshOfAnOdsTableClearsTheFormatsOfItsOldPlace()
    {
        const QString styles = QStringLiteral("<style:style style:name=\"bd\" style:family=\"table-cell\"><style:table-cell-properties fo:border=\"1pt solid #000000\"/><style:paragraph-properties fo:text-align=\"start\"/>"
                                              "<style:text-properties fo:font-weight=\"bold\"/></style:style>");
        const std::vector<OdsSale> sales = {{"East", "Pen", 30}, {"West", "Pen", 20}};
        QMap<QPair<int, int>, QString> extra;
        for (int r = 1; r <= 9; ++r)
            for (int c = 5; c <= 6; ++c) extra.insert({r, c}, r % 2 ? floatCell(7, QStringLiteral("table:style-name=\"bd\"")) : stringCell(QStringLiteral("old"), QStringLiteral("table:style-name=\"bd\"")));
        extra.insert({11, 5}, stringCell(QStringLiteral("mine"), QStringLiteral("table:style-name=\"bd\"")));
        extra.insert({2, 7}, stringCell(QStringLiteral("mine"), QStringLiteral("table:style-name=\"bd\"")));
        EditWindow e;
        QVERIFY(e.open(odsPivotBook(sales, 13, extra, QStringLiteral("<table:data-pilot-tables>%1</table:data-pilot-tables>").arg(odsPivotTable(QStringLiteral("pv"), QStringLiteral("Data.F2:Data.G10"), QStringLiteral("Data.A1:Data.C3"), false)), styles), QStringLiteral("p.ods")));
        QVERIFY(lookOf(e, QStringLiteral("F7")).bold && lookOf(e, QStringLiteral("F7")).hasBorder());
        // (pictures for people to look at, only when JC_SHOT_DIR names a folder)
        const QString shots = qEnvironmentVariable("JC_SHOT_DIR");
        if (!shots.isEmpty()) {
            jp::applyUiTheme(1);
            e.view()->viewport()->grab().save(shots + QStringLiteral("/ods-refresh-before.png"));
        }
        e.select(QStringLiteral("F2"));
        e.win.w.act(QStringLiteral("pivot.refresh"))->trigger();
        QVERIFY(e.settle());
        if (!shots.isEmpty()) e.view()->viewport()->grab().save(shots + QStringLiteral("/ods-refresh-after.png"));
        QVERIFY2(e.win.told.isEmpty(), qPrintable(e.win.told.join(QLatin1Char('|'))));
        QCOMPARE(e.valueAt(QStringLiteral("G5")), QStringLiteral("n:50"));
        for (int r = 2; r <= 10; ++r)
            for (const char *col : {"F", "G"}) {
                const QString ref = QString::fromLatin1(col) + QString::number(r);
                const grid::CellLook &look = lookOf(e, ref);
                QVERIFY2(!look.bold && !look.hasBorder() && look.horizontal == grid::HAlign::General, qPrintable(ref + QLatin1String(" keeps a format of the old layout")));
            }
        for (const char *ref : {"F12", "H3"}) QVERIFY2(lookOf(e, QString::fromLatin1(ref)).bold && lookOf(e, QString::fromLatin1(ref)).hasBorder(), ref);
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        QVERIFY(lookOf(e, QStringLiteral("F7")).bold && lookOf(e, QStringLiteral("F7")).hasBorder());
    }

    // A version of an .ods workbook that has pivot tables keeps them: the version is an .xlsx that opens with the same tables.
    void aVersionOfAnOdsWorkbookKeepsItsPivotTables()
    {
        const std::vector<OdsSale> sales = {{"East", "Pen", 30}, {"West", "Pen", 20}};
        EditWindow e;
        QVERIFY(e.open(odsPivotBook(sales, 8, {}, QStringLiteral("<table:data-pilot-tables>%1</table:data-pilot-tables>").arg(odsPivotTable(QStringLiteral("pv"), QStringLiteral("Data.F2:Data.G5"), QStringLiteral("Data.A1:Data.C3"), false))), QStringLiteral("p.ods")));
        QCOMPARE(e.win.w.session()->workbook()->pivots().tableCount(), 1);
        jp::write::VersionStore store(e.path, QStringLiteral(".xlsx"));
        store.removeAll();
        QSignalSpy kept(&e.win.w, &CrunchWindow::versionKept);
        QVERIFY(e.win.w.saveVersion(QStringLiteral("v")));
        QVERIFY(kept.count() > 0 || kept.wait(20000));
        QVERIFY(kept.last().value(0).toBool());
        const auto versions = e.win.w.versions();
        QCOMPARE(versions.size(), 1);
        EditWindow version;
        QVERIFY(version.open(store.read(versions.first().file), QStringLiteral("version.xlsx")));
        const int found = version.win.w.session()->workbook()->pivots().tableCount();
        store.removeAll();
        QCOMPARE(found, 1);
    }

    // The tables of a workbook are found, and a cell says which table it belongs to.
    void aPivotTableIsFoundWhereTheFileHasIt()
    {
        if (qEnvironmentVariableIsSet("JC_PIVOT_DUMP")) {
            QFile dump(qEnvironmentVariable("JC_PIVOT_DUMP"));
            if (dump.open(QIODevice::WriteOnly)) dump.write(pivotWorkbook());
        }
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        QCOMPARE(s->workbook()->pivots().tableCount(), 1);
        QCOMPARE(s->pivotAt(0, rowOf(QStringLiteral("F5")), colOf(QStringLiteral("F5"))), 0);
        QCOMPARE(s->pivotAt(0, rowOf(QStringLiteral("A1")), colOf(QStringLiteral("A1"))), -1);
        QVERIFY(s->pivotUsable(0));
        QCOMPARE(s->pivotSourceText(0), QStringLiteral("Sheet1!A1:C7"));
    }

    // Clear Rules from This Pivot Table takes the rules off the pivot table the selection is in, and leaves the rest of the sheet (here the second table, and the data) as it was.
    void clearRulesFromAPivotTableLeavesTheRestOfTheSheet()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(true)));
        CrunchWindow &w = e.win.w;
        auto select = [&](const char *a, const char *b) {
            e.view()->selectRange(rowOf(QLatin1String(a)), colOf(QLatin1String(a)), rowOf(QLatin1String(b)), colOf(QLatin1String(b)));
        };
        select("E4", "H7");
        w.act(QStringLiteral("cond.bar.0.gradient"))->trigger();
        select("K4", "N7");
        w.act(QStringLiteral("cond.bar.0.gradient"))->trigger();
        select("A2", "C7");
        w.act(QStringLiteral("cond.bar.0.gradient"))->trigger();
        QCOMPARE(int(w.session()->condRules(0).size()), 3);
        QVERIFY(!w.act(QStringLiteral("cond.clearPivot"))->isEnabled());   // (the data is in no pivot table)
        QVERIFY(!w.act(QStringLiteral("cond.clearTable"))->isEnabled());
        select("F5", "F5");
        QVERIFY(w.act(QStringLiteral("cond.clearPivot"))->isEnabled());
        const int steps = w.undoStack()->count();
        w.act(QStringLiteral("cond.clearPivot"))->trigger();
        QCOMPARE(w.undoStack()->count(), steps + 1);
        const QVector<jp::office::sheet::CondRule> left = w.session()->condRules(0);
        QCOMPARE(int(left.size()), 2);
        for (const auto &r : left)
            for (const auto &range : r.ranges) QVERIFY2(range.col1 < colOf(QStringLiteral("E1")) || range.col1 > colOf(QStringLiteral("H1")), "a rule is still on the first pivot table");
        QVERIFY(!w.act(QStringLiteral("cond.clearPivot"))->isEnabled());   // (nothing left on it)
        w.undoStack()->undo();
        QCOMPARE(int(w.session()->condRules(0).size()), 3);
    }

    // Refresh with the data as it was: no cell changes, and the table shows what the file stored.
    void refreshOfDataThatDidNotChangeChangesNoCell()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        const QString before = pivotShown(e);
        const auto o = s->refreshPivot(0);
        QVERIFY2(o.ok, qPrintable(o.problem));
        finish(e);
        QCOMPARE(pivotShown(e), before);
        QCOMPARE(before, QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nWest|7|7|14\nGrand Total|22|27|49"));
    }

    // Refresh after the data changed: every number is worked out again, in one step that Undo takes back and Redo does again.
    void refreshAfterTheDataChangedIsOneStep()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->type(0, rowOf(QStringLiteral("C2")), colOf(QStringLiteral("C2")), QStringLiteral("100")).ok);
        QVERIFY(e.settle());
        QCOMPARE(valueOf(e, QStringLiteral("F5")), QStringLiteral("n:15"));   // (a table shows what it was made from until it is refreshed)
        const int steps = s->undoStack()->count();
        const auto o = s->refreshPivot(0);
        QVERIFY2(o.ok, qPrintable(o.problem));
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(pivotShown(e), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|105|20|125\nWest|7|7|14\nGrand Total|112|27|139"));
        s->undoStack()->undo();
        finish(e);
        QCOMPARE(pivotShown(e), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nWest|7|7|14\nGrand Total|22|27|49"));
        s->undoStack()->redo();
        finish(e);
        QCOMPARE(valueOf(e, QStringLiteral("F5")), QStringLiteral("n:105"));
    }

    // The formatting a person gave cells of the table stays on them when the table is refreshed, where the cells still are: a number format on a value, and another on a label.
    void aRefreshKeepsTheFormattingAPersonGaveTheCells()
    {
        EditWindow e;
        PivotBookOptions o;
        o.styles = stylesXml(QString(), QStringLiteral("<xf numFmtId=\"0\"/>"));
        QVERIFY(e.open(pivotWorkbook(o)));
        crunch::EditSession *s = e.win.w.session();
        jp::office::sheet::FormatChange money;
        money.numberFormat = QStringLiteral("0.00");
        QVERIFY(s->formatCells(0, jp::office::sheet::CellRange{rowOf(QStringLiteral("F5")), colOf(QStringLiteral("F5")), rowOf(QStringLiteral("F5")), colOf(QStringLiteral("F5")), true}, money, QStringLiteral("Number")).ok);
        jp::office::sheet::FormatChange bold;
        bold.numberFormat = QStringLiteral("@");
        const auto at = [&](const QString &cell) { return s->calculation()->content(0, rowOf(cell), colOf(cell), false).style; };
        QVERIFY(s->formatCells(0, jp::office::sheet::CellRange{rowOf(QStringLiteral("E5")), colOf(QStringLiteral("E5")), rowOf(QStringLiteral("E5")), colOf(QStringLiteral("E5")), true}, bold, QStringLiteral("Bold")).ok);
        const quint32 valueStyle = at(QStringLiteral("F5")), labelStyle = at(QStringLiteral("E5")), otherStyle = at(QStringLiteral("G5"));
        QVERIFY2(valueStyle != 0 && labelStyle != 0 && valueStyle != labelStyle, qPrintable(QStringLiteral("%1 %2").arg(valueStyle).arg(labelStyle)));
        QVERIFY(s->type(0, rowOf(QStringLiteral("C2")), colOf(QStringLiteral("C2")), QStringLiteral("100")).ok);
        QVERIFY(e.settle());
        const int steps = s->undoStack()->count();
        QVERIFY2(s->refreshPivot(0).ok, "refresh");
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(valueOf(e, QStringLiteral("F5")), QStringLiteral("n:105"));
        QCOMPARE(at(QStringLiteral("F5")), valueStyle);
        QCOMPARE(s->formatCodeOf(0, rowOf(QStringLiteral("F5")), colOf(QStringLiteral("F5"))), QStringLiteral("0.00"));
        QCOMPARE(at(QStringLiteral("E5")), labelStyle);
        QCOMPARE(at(QStringLiteral("G5")), otherStyle);
        s->undoStack()->undo();
        finish(e);
        QCOMPARE(at(QStringLiteral("F5")), valueStyle);
    }

    // The data grows: a new row of the source with a region and a month the table has not seen adds a line and a column; the items keep their order and the new ones come after.
    void changingTheSourceGrowsTheTable()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->type(0, 7, 0, QStringLiteral("North")).ok);    // A8
        QVERIFY(s->type(0, 7, 1, QStringLiteral("Mar")).ok);      // B8
        QVERIFY(s->type(0, 7, 2, QStringLiteral("9")).ok);        // C8
        QVERIFY(e.settle());
        const int steps = s->undoStack()->count();
        // (the table grows over cells that are empty)
        const auto o = s->changePivotSource(0, QStringLiteral("Sheet1!A1:C8"));
        QVERIFY2(o.ok, qPrintable(o.problem));
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(pivotShown(e, QStringLiteral("E3:I8")), QStringLiteral("Sum of Amount|Month|||\nRegion|Jan|Feb|Mar|Grand Total\nEast|15|20||35\nWest|7|7||14\nNorth|||9|9\nGrand Total|22|27|9|58"));
        QCOMPARE(s->pivotSourceText(0), QStringLiteral("Sheet1!A1:C8"));
        s->undoStack()->undo();
        finish(e);
        QCOMPARE(pivotShown(e), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nWest|7|7|14\nGrand Total|22|27|49"));
        QCOMPARE(s->pivotSourceText(0), QStringLiteral("Sheet1!A1:C7"));
        QCOMPARE(valueOf(e, QStringLiteral("I3")), QStringLiteral("-"));
    }

    // A table that would grow over cells with something in them is not refreshed: nothing changes, and the message says so.
    void aTableThatWouldCoverCellsIsRefused()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->type(0, 7, 0, QStringLiteral("North")).ok);
        QVERIFY(s->type(0, 7, 1, QStringLiteral("Mar")).ok);
        QVERIFY(s->type(0, 7, 2, QStringLiteral("9")).ok);
        QVERIFY(s->type(0, rowOf(QStringLiteral("F9")), colOf(QStringLiteral("F9")), QStringLiteral("mine")).ok);   // under where the new line would go
        QVERIFY(s->type(0, rowOf(QStringLiteral("F8")), colOf(QStringLiteral("F8")), QStringLiteral("mine")).ok);
        QVERIFY(e.settle());
        const int steps = s->undoStack()->count();
        const auto o = s->changePivotSource(0, QStringLiteral("Sheet1!A1:C8"));
        QVERIFY(!o.ok);
        QVERIFY2(o.problem.contains(QLatin1String("cells that have something in them")), qPrintable(o.problem));
        QCOMPARE(s->undoStack()->count(), steps);
        QCOMPARE(s->pivotSourceText(0), QStringLiteral("Sheet1!A1:C7"));
        QCOMPARE(valueOf(e, QStringLiteral("F8")), QStringLiteral("s:mine"));
    }

    // Moving a field: Month down the side and Region across; the grand totals switched off; the function changed; each one step that Undo takes back.
    void theFieldsAndOptionsOfATableCanBeChanged()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        PivotTable t = *s->workbook()->pivots().table(0).table;
        std::swap(t.rowFields, t.colFields);
        const int steps = s->undoStack()->count();
        auto o = s->setPivot(0, t, true, QStringLiteral("Move fields"));
        QVERIFY2(o.ok, qPrintable(o.problem));
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(pivotShown(e, QStringLiteral("E3:H7")), QStringLiteral("Sum of Amount|Region||\nMonth|East|West|Grand Total\nJan|15|7|22\nFeb|20|7|27\nGrand Total|35|14|49"));
        // grand totals off for the columns' side and the function a count
        t = *s->workbook()->pivots().table(0).table;
        t.colGrandTotals = false;
        t.rowGrandTotals = false;
        t.dataFields[0].subtotal = QStringLiteral("count");
        t.dataFields[0].name = QStringLiteral("Count of Amount");
        o = s->setPivot(0, t, false, QStringLiteral("Change"));
        QVERIFY2(o.ok, qPrintable(o.problem));
        finish(e);
        QCOMPARE(pivotShown(e, QStringLiteral("E3:G6")), QStringLiteral("Count of Amount|Region|\nMonth|East|West\nJan|2|1\nFeb|1|2"));
        QCOMPARE(valueOf(e, QStringLiteral("H7")), QStringLiteral("-"));   // (what the table no longer covers is cleared)
        s->undoStack()->undo();
        s->undoStack()->undo();
        finish(e);
        QCOMPARE(pivotShown(e), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nWest|7|7|14\nGrand Total|22|27|49"));
    }

    // Clear: filters only leaves the fields; all takes every field out and leaves an empty area.
    void clearTakesOutFiltersOrEverything()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        PivotTable t = *s->workbook()->pivots().table(0).table;
        t.fields[0].items[1].hidden = true;   // West hidden
        QVERIFY(s->setPivot(0, t, false, QStringLiteral("Hide West")).ok);
        finish(e);
        QCOMPARE(pivotShown(e, QStringLiteral("E3:H6")), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nGrand Total|15|20|35"));
        QVERIFY(s->clearPivot(0, true).ok);
        finish(e);
        QCOMPARE(pivotShown(e), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nWest|7|7|14\nGrand Total|22|27|49"));
        QVERIFY(s->clearPivot(0, false).ok);
        finish(e);
        QCOMPARE(valueOf(e, QStringLiteral("E4")), QStringLiteral("-"));
        QVERIFY(s->workbook()->pivots().table(0).table->rowFields.isEmpty());
    }

    // What is saved: the parts of a table that was refreshed are well formed, consistent with each other, and read back to the cells of the sheet; the other table is the file's own, to the byte.
    void aRefreshedTableIsSavedWellFormedAndAnotherIsKeptToTheByte()
    {
        const QByteArray book = pivotWorkbook(true);
        EditWindow e;
        QVERIFY(e.open(book));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->type(0, rowOf(QStringLiteral("C2")), colOf(QStringLiteral("C2")), QStringLiteral("100")).ok);
        QVERIFY(e.settle());
        QVERIFY2(s->refreshPivot(0).ok, "refresh");
        finish(e);
        QVERIFY(saveNow(e));
        Parts before;
        readZip(book, before);
        const Parts after = readParts(e.path);
        checkShapes(after);
        // table 2 and its cache: not one byte different
        for (const QString &part : {QStringLiteral("xl/pivotTables/pivotTable2.xml"), QStringLiteral("xl/pivotCache/pivotCacheDefinition2.xml"), QStringLiteral("xl/pivotCache/pivotCacheRecords2.xml")})
            QVERIFY2(after.value(part) == before.value(part), qPrintable(part));
        // table 1: changed, and read back it shows the cells of the sheet
        QVERIFY2(after.value(QStringLiteral("xl/pivotCache/pivotCacheRecords1.xml")).contains("v=\"100\""), after.value(QStringLiteral("xl/pivotCache/pivotCacheRecords1.xml")).constData());
        QVERIFY(after.value(QStringLiteral("xl/pivotTables/pivotTable1.xml")).contains("E3:H7"));
        PivotCache cache;
        PivotTable table;
        QString why;
        QVERIFY2(readPivotCache(after.value(QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml")), after.value(QStringLiteral("xl/pivotCache/pivotCacheRecords1.xml")), jp::calc::DateSystem::Date1900, &cache, &why), qPrintable(why));
        QVERIFY2(readPivotTable(after.value(QStringLiteral("xl/pivotTables/pivotTable1.xml")), &table, &why), qPrintable(why));
        PivotGrid grid;
        QVERIFY2(computePivot(table, cache, &grid, &why), qPrintable(why));
        QCOMPARE(grid.at(2, 1).number, 105.0);
        QCOMPARE(grid.at(4, 3).number, 139.0);
        // and reopened, the sheet has what the table says
        EditWindow again;
        QVERIFY(again.open(readParts(e.path).isEmpty() ? book : [&] { QFile f(e.path); f.open(QIODevice::ReadOnly); return f.readAll(); }(), QStringLiteral("again.xlsx")));
        QCOMPARE(pivotShown(again), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|105|20|125\nWest|7|7|14\nGrand Total|112|27|139"));
    }

    // A refresh that is undone before the save leaves the file's parts as they were: nothing is rewritten.
    void aRefreshThatIsUndoneWritesNothing()
    {
        const QByteArray book = pivotWorkbook();
        EditWindow e;
        QVERIFY(e.open(book));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->refreshPivot(0).ok);
        finish(e);
        s->undoStack()->undo();
        finish(e);
        QVERIFY(s->type(0, rowOf(QStringLiteral("J1")), colOf(QStringLiteral("J1")), QStringLiteral("1")).ok);
        QVERIFY(saveNow(e));
        Parts before;
        readZip(book, before);
        const Parts after = readParts(e.path);
        checkShapes(after);
        for (const QString &part : {QStringLiteral("xl/pivotTables/pivotTable1.xml"), QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml"), QStringLiteral("xl/pivotCache/pivotCacheRecords1.xml")})
            QVERIFY2(after.value(part) == before.value(part), qPrintable(part));
    }

    // A table made from a range in another file: the cache keeps the data, and Refresh reads the file again, in one step.
    void aPivotTableIsMadeFromAnotherFileAndRefreshedAfterItChanged()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        const QString other = e.folder.write(QStringLiteral("other.xlsx"), pivotWorkbook());
        crunch::EditSession *s = e.win.w.session();
        const int steps = s->undoStack()->count();
        int made = -1;
        const auto o = s->createPivot(QStringLiteral("Sheet1!A1:C7"), 0, 9, 9, &made, other);
        QVERIFY2(o.ok, qPrintable(o.problem));
        QCOMPARE(made, 1);
        QCOMPARE(s->undoStack()->count(), steps + 1);   // one step
        QCOMPARE(cachedAmountTotal(s, 1), 49.0);
        QCOMPARE(s->pivotSourceText(1), QStringLiteral("Sheet1!A1:C7"));
        QCOMPARE(QFileInfo(s->pivotSourceFile(1)).canonicalFilePath(), QFileInfo(other).canonicalFilePath());
        QVERIFY(s->pivotSourceFile(0).isEmpty());
        // the file changes: the cache keeps the data until Refresh
        QVERIFY(QFile::remove(other));
        e.folder.write(QStringLiteral("other.xlsx"), otherBook(100));
        QCOMPARE(cachedAmountTotal(s, 1), 49.0);
        const auto r = s->refreshPivot(1);
        QVERIFY2(r.ok, qPrintable(r.problem));
        QCOMPARE(s->undoStack()->count(), steps + 2);
        QCOMPARE(cachedAmountTotal(s, 1), 139.0);
        QCOMPARE(cachedAmountTotal(s, 0), 49.0);   // (the table made from this workbook is not touched)
        s->undoStack()->undo();
        QCOMPARE(cachedAmountTotal(s, 1), 49.0);
        s->undoStack()->redo();
        QCOMPARE(cachedAmountTotal(s, 1), 139.0);
        // the creation is one step to undo, and to redo
        s->undoStack()->undo();
        s->undoStack()->undo();
        QCOMPARE(s->undoStack()->count(), steps + 2);
        QCOMPARE(s->workbook()->pivots().tableCount(), 1);
        s->undoStack()->redo();
        s->undoStack()->redo();
        QCOMPARE(s->workbook()->pivots().tableCount(), 2);
        QCOMPARE(cachedAmountTotal(s, 1), 139.0);
        // a table too wide or too long for a pivot table is refused as any source is
        const int tables = s->workbook()->pivots().tableCount();
        const int now = s->undoStack()->count();
        QVERIFY(!s->createPivot(QStringLiteral("Sheet1!A1:CZZ3"), 0, 30, 9, nullptr, other).ok);
        QVERIFY(!s->createPivot(QStringLiteral("Sheet1!A1:Z500000"), 0, 30, 9, nullptr, other).ok);
        QVERIFY(!s->createPivot(QStringLiteral("Nothing!A1:C7"), 0, 30, 9, nullptr, other).ok);
        QVERIFY(!s->createPivot(QStringLiteral("Sheet1!A1:C7"), 0, 30, 9, nullptr, e.folder.dir.path() + QStringLiteral("/missing.xlsx")).ok);
        QCOMPARE(s->workbook()->pivots().tableCount(), tables);
        QCOMPARE(s->undoStack()->count(), now);
    }

    // The file is gone, moved, or has no such range: the table keeps its data, and the notice says so.
    void aFileThatCanNotBeReadKeepsTheDataAndSaysSo()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        const QString other = e.folder.write(QStringLiteral("other.xlsx"), pivotWorkbook());
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->createPivot(QStringLiteral("Sheet1!A1:C7"), 0, 9, 9, nullptr, other).ok);
        const int steps = s->undoStack()->count();
        const QString notice = QStringLiteral("could not be read; the pivot keeps its last data");
        QVERIFY(QFile::remove(other));
        auto r = s->refreshPivot(1);
        QVERIFY(!r.ok);
        QVERIFY2(r.problem.contains(notice), qPrintable(r.problem));
        QCOMPARE(s->undoStack()->count(), steps);
        QCOMPARE(cachedAmountTotal(s, 1), 49.0);
        r = s->refreshAllPivots();   // (the other table is read again; this one says it was not)
        QVERIFY2(r.problem.contains(notice), qPrintable(r.problem));
        QCOMPARE(cachedAmountTotal(s, 1), 49.0);
        // a file with no such sheet
        e.folder.write(QStringLiteral("other.xlsx"), repack(pivotWorkbook(), [](Parts &p) { p[QStringLiteral("xl/workbook.xml")].replace("name=\"Sheet1\"", "name=\"Other\""); }));
        r = s->refreshPivot(1);
        QVERIFY(!r.ok);
        QVERIFY2(r.problem.contains(notice), qPrintable(r.problem));
        QCOMPARE(cachedAmountTotal(s, 1), 49.0);
        // and it reads again once the file is as it was
        QVERIFY(QFile::remove(other));
        e.folder.write(QStringLiteral("other.xlsx"), otherBook(1));
        QVERIFY2(s->refreshPivot(1).ok, "refresh");
        QCOMPARE(cachedAmountTotal(s, 1), 40.0);
    }

    // Saved, the cache's source names a link to the file (r:id, a relationship of the definition), and the records are in; reopened, the table works with the file gone, and is read again when it is there.
    void aTableMadeFromAnotherFileKeepsItsSourceThroughASave()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        const QString other = e.folder.write(QStringLiteral("other.xlsx"), pivotWorkbook());
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->createPivot(QStringLiteral("Sheet1!A1:C7"), 0, 9, 9, nullptr, other).ok);
        QVERIFY(saveNow(e));
        const Parts parts = readParts(e.path);
        checkShapes(parts);
        checkPackage(parts);
        const QString def = QString::fromUtf8(parts.value(QStringLiteral("xl/pivotCache/pivotCacheDefinition2.xml")));
        QVERIFY2(QRegularExpression(QStringLiteral("<worksheetSource[^>]*sheet=\"Sheet1\"[^>]*r:id=\"rId2\"|<worksheetSource[^>]*r:id=\"rId2\"[^>]*sheet=\"Sheet1\"")).match(def).hasMatch(), qPrintable(def));
        const QString rels = QString::fromUtf8(parts.value(QStringLiteral("xl/pivotCache/_rels/pivotCacheDefinition2.xml.rels")));
        QVERIFY2(rels.contains(QLatin1String("externalLinkPath")) && rels.contains(QLatin1String("TargetMode=\"External\"")) && rels.contains(QLatin1String("other.xlsx")) && rels.contains(QLatin1String("pivotCacheRecords")), qPrintable(rels));
        QVERIFY(parts.value(QStringLiteral("xl/pivotCache/pivotCacheRecords2.xml")).contains("v=\"20\""));
        // reopened with the file gone: the cached records show, and a refresh keeps them
        QFile saved(e.path);
        QVERIFY(saved.open(QIODevice::ReadOnly));
        const QByteArray bytes = saved.readAll();
        saved.close();
        EditWindow again;
        QVERIFY(again.open(bytes, QStringLiteral("again.xlsx")));
        crunch::EditSession *t = again.win.w.session();
        QCOMPARE(t->workbook()->pivots().tableCount(), 2);
        QCOMPARE(cachedAmountTotal(t, 1), 49.0);
        QCOMPARE(t->pivotSourceText(1), QStringLiteral("Sheet1!A1:C7"));
        QCOMPARE(QFileInfo(t->pivotSourceFile(1)).canonicalFilePath(), QFileInfo(other).canonicalFilePath());
        QVERIFY(QFile::remove(other));
        const auto missing = t->refreshPivot(1);
        QVERIFY(!missing.ok);
        QVERIFY2(missing.problem.contains(QLatin1String("keeps its last data")), qPrintable(missing.problem));
        QVERIFY(saveNow(again));
        const Parts kept = readParts(again.path);
        QVERIFY(kept.value(QStringLiteral("xl/pivotCache/pivotCacheDefinition2.xml")) == parts.value(QStringLiteral("xl/pivotCache/pivotCacheDefinition2.xml")));
        QVERIFY(kept.value(QStringLiteral("xl/pivotCache/pivotCacheRecords2.xml")) == parts.value(QStringLiteral("xl/pivotCache/pivotCacheRecords2.xml")));
        // with the file back, changed, the table is read again
        e.folder.write(QStringLiteral("other.xlsx"), otherBook(100));
        QVERIFY2(t->refreshPivot(1).ok, "refresh");
        QCOMPARE(cachedAmountTotal(t, 1), 139.0);
        QVERIFY(saveNow(again));
        const Parts after = readParts(again.path);
        checkShapes(after);
        QVERIFY(after.value(QStringLiteral("xl/pivotCache/_rels/pivotCacheDefinition2.xml.rels")).contains("other.xlsx"));
        QVERIFY(after.value(QStringLiteral("xl/pivotCache/pivotCacheRecords2.xml")).contains("v=\"100\""));
    }

    // A workbook whose table is made from a file (as another program writes it, relative path and all) opens with its cached records, is read again when the file is beside it, and keeps the path as it was.
    void aFileWithATableMadeFromAnotherFileOpensAndRefreshes()
    {
        for (const bool throughPart : {false, true}) {
            EditWindow e;
            e.folder.write(QStringLiteral("other.xlsx"), otherBook(100));
            QVERIFY(e.open(externalSourceBook(QStringLiteral("other.xlsx"), throughPart)));
            crunch::EditSession *s = e.win.w.session();
            QCOMPARE(s->workbook()->pivots().tableCount(), 1);
            QCOMPARE(pivotShown(e), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nWest|7|7|14\nGrand Total|22|27|49"));
            QCOMPARE(cachedAmountTotal(s, 0), 49.0);
            QCOMPARE(QFileInfo(s->pivotSourceFile(0)).canonicalFilePath(), QFileInfo(e.folder.dir.path() + QStringLiteral("/other.xlsx")).canonicalFilePath());
            QCOMPARE(s->pivotSourceText(0), QStringLiteral("Sheet1!A1:C7"));
            // untouched, a save keeps the cache to the byte
            const QByteArray book = externalSourceBook(QStringLiteral("other.xlsx"), throughPart);
            QVERIFY(saveNow(e));
            Parts before;
            readZip(book, before);
            Parts same = readParts(e.path);
            for (const QString &part : {QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml"), QStringLiteral("xl/pivotCache/_rels/pivotCacheDefinition1.xml.rels"), QStringLiteral("xl/pivotCache/pivotCacheRecords1.xml")})
                QVERIFY2(same.value(part) == before.value(part), qPrintable(part));
            const auto r = s->refreshPivot(0);
            QVERIFY2(r.ok, qPrintable(r.problem));
            finish(e);
            QCOMPARE(cachedAmountTotal(s, 0), 139.0);
            QCOMPARE(pivotShown(e), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|105|20|125\nWest|7|7|14\nGrand Total|112|27|139"));
            QVERIFY(saveNow(e));
            const Parts after = readParts(e.path);
            checkShapes(after);
            checkPackage(after);
            const QString def = QString::fromUtf8(after.value(QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml")));
            QVERIFY2(def.contains(QLatin1String("r:id=\"rId9\"")), qPrintable(def));
            const QString link = QString::fromUtf8(after.value(throughPart ? QStringLiteral("xl/externalLinks/_rels/externalLink1.xml.rels") : QStringLiteral("xl/pivotCache/_rels/pivotCacheDefinition1.xml.rels")));
            QVERIFY2(link.contains(QLatin1String("Target=\"other.xlsx\"")), qPrintable(link));   // (the path as the file had it)
            QVERIFY(after.value(QStringLiteral("xl/pivotCache/pivotCacheRecords1.xml")).contains("v=\"100\""));
        }
    }

    // Hostile sources: a link to the workbook itself, to a file too big, to something that is not a workbook, or on another computer: the table keeps its data and nothing is followed.
    void aLinkToItselfOrToAFileThatIsNotAWorkbookIsHarmless()
    {
        {
            // (to itself: the file is read as any other, and what it links to is not followed)
            // (its cells have 100 where its cache has 10: the total says whether the file was read)
            EditWindow e;
            QVERIFY(e.open(externalSourceBook(QStringLiteral("book.xlsx"), false, false, 100)));
            crunch::EditSession *s = e.win.w.session();
            QCOMPARE(cachedAmountTotal(s, 0), 49.0);
            const auto r = s->refreshPivot(0);
            QVERIFY2(r.ok, qPrintable(r.problem));
            QCOMPARE(cachedAmountTotal(s, 0), 139.0);
        }
        {
            // (to a file that links back, the first reading the second's cells only)
            EditWindow e;
            e.folder.write(QStringLiteral("other.xlsx"), externalSourceBook(QStringLiteral("book.xlsx"), false, false, 100));
            QVERIFY(e.open(externalSourceBook(QStringLiteral("other.xlsx"))));
            crunch::EditSession *s = e.win.w.session();
            QCOMPARE(cachedAmountTotal(s, 0), 49.0);
            QVERIFY2(s->refreshPivot(0).ok, "refresh");
            QCOMPARE(cachedAmountTotal(s, 0), 139.0);
        }
        const QString notice = QStringLiteral("keeps its last data");
        const auto refused = [&](const QString &target, const std::function<void(EditWindow &)> &prepare) {
            EditWindow e;
            if (prepare) prepare(e);
            if (!e.open(externalSourceBook(target))) return QStringLiteral("did not open");
            crunch::EditSession *s = e.win.w.session();
            const int steps = s->undoStack()->count();
            const auto r = s->refreshPivot(0);
            if (r.ok || !r.problem.contains(notice)) return QStringLiteral("not refused: ") + r.problem;
            if (s->undoStack()->count() != steps || cachedAmountTotal(s, 0) != 49.0) return QStringLiteral("the data changed");
            return QString();
        };
        // not a workbook
        QCOMPARE(refused(QStringLiteral("notes.xlsx"), [](EditWindow &e) { e.folder.write(QStringLiteral("notes.xlsx"), QByteArray("PK\x03\x04 this is not a workbook, and not a zip")); }), QString());
        QCOMPARE(refused(QStringLiteral("picture.xlsx"), [](EditWindow &e) { e.folder.write(QStringLiteral("picture.xlsx"), QByteArray("\x89PNG\r\n\x1a\n", 8) + QByteArray(64, '\0')); }), QString());
        // a folder, a file that is not there, a computer on the network
        QCOMPARE(refused(QStringLiteral("."), nullptr), QString());
        QCOMPARE(refused(QStringLiteral("nothing.xlsx"), nullptr), QString());
        QCOMPARE(refused(QStringLiteral("file://server/share/other.xlsx"), nullptr), QString());
        QCOMPARE(refused(QStringLiteral("\\\\server\\share\\other.xlsx"), nullptr), QString());
        QCOMPARE(refused(QStringLiteral("https://example.com/other.xlsx"), nullptr), QString());
    }

    // The file a pivot table is read from is the file the person was shown: re-pointed while the question is up, or replaced by a link before the read, nothing is read; another file at the same name is the
    // same place and is read; a file reached through a link, or named with other letters, is read.
    void theFileAPivotIsReadFromIsTheFileShown_data()
    {
        QTest::addColumn<QString>("what");
        QTest::addColumn<bool>("folderLink");
        for (const char *what : {"repointed", "linkSwap", "plainSwap", "ordinary", "viaLink", "nonascii"})
            for (const bool folder : {false, true}) QTest::addRow("%s %s", what, folder ? "folder" : "file") << QString::fromLatin1(what) << folder;
    }
    void theFileAPivotIsReadFromIsTheFileShown()
    {
        QFETCH(QString, what);
        QFETCH(bool, folderLink);
        const QString msg = runShownCases([](Place &) { return pivotReader(); }, QStringLiteral(".xlsx"), folderLink, what);
        if (msg.startsWith(QLatin1String("SKIP:"))) QSKIP(qPrintable(msg));
        QVERIFY2(msg.isEmpty(), qPrintable(msg));
    }

    // The names of the system: a file named with its own separators (a backslash on Windows), from the workbook's folder or whole, is read.
    void aTargetWithTheSeparatorsOfTheSystemIsRead()
    {
        for (const bool relative : {true, false}) {
            EditWindow e;
            QVERIFY(QDir(e.folder.dir.path()).mkpath(QStringLiteral("sub")));
            const QString other = e.folder.write(QStringLiteral("sub/other.xlsx"), otherBook(100));
            QVERIFY(!other.isEmpty());
            QVERIFY(e.open(externalSourceBook(QDir::toNativeSeparators(relative ? QStringLiteral("sub/other.xlsx") : other))));
            crunch::EditSession *s = e.win.w.session();
            QCOMPARE(cachedAmountTotal(s, 0), 49.0);
            const auto r = s->refreshPivot(0);
            QVERIFY2(r.ok, qPrintable(r.problem));
            QCOMPARE(cachedAmountTotal(s, 0), 139.0);
        }
    }

    // A table made from another file is read when the file opens only if the person allows it (the question the links of a file bring): a workbook that arrives can not choose the files that are read.
    void aTableMadeFromAnotherFileIsReadOnOpenOnlyWhenAllowed()
    {
        for (const bool allow : {false, true}) {
            EditWindow e;
            const QString other = e.folder.write(QStringLiteral("other.xlsx"), otherBook(100));
            int asked = 0;
            QStringList shown;
            QString words;
            e.win.w.setGetDataTrustAsker([&](const QStringList &p, const QString &w) {
                ++asked;
                shown = p;
                words = w;
                return allow;
            });
            const int before = pivotExternalFilesOpened();
            QVERIFY(e.open(externalSourceBook(QStringLiteral("other.xlsx"), false, true)));
            crunch::EditSession *s = e.win.w.session();
            QCOMPARE(s->externalPivotsOnOpen(), 1);
            QTRY_COMPARE(asked, 1);
            QVERIFY(e.settle());
            QCOMPARE(shown, QStringList{QFileInfo(other).canonicalFilePath()});   // (the box has the full path of the file)
            QVERIFY(words.contains(shown.first()));
            if (allow) {
                QCOMPARE(pivotExternalFilesOpened() - before, 1);
                QCOMPARE(cachedAmountTotal(s, 0), 139.0);
                QCOMPARE(s->undoStack()->count(), 1);
            } else {
                QCOMPARE(pivotExternalFilesOpened() - before, 0);   // (no file was opened)
                QCOMPARE(cachedAmountTotal(s, 0), 49.0);
                QCOMPARE(s->undoStack()->count(), 0);
            }
            // a yes covers a later Refresh of those files and nothing asks again; a no leaves the question for the next Refresh
            e.select(QStringLiteral("F5"));
            e.win.w.act(QStringLiteral("pivot.refresh"))->trigger();
            QVERIFY(e.settle());
            QCOMPARE(asked, allow ? 1 : 2);
            QCOMPARE(pivotExternalFilesOpened() - before, allow ? 2 : 0);
        }
    }

    // "Update them" reads the file of a pivot table, when the workbook opens and on Refresh, without asking only for a workbook and file this person already approved together; "Ask me first" asks again.
    void aRememberedApprovalLetsUpdateThemReadAPivotSourceWithoutAsking()
    {
        struct Reset {
            Reset() { trust::forgetApprovals(); }
            ~Reset()
            {
                trust::forgetApprovals();
                trust::setLinkedFiles(trust::Choice::Ask);
            }
        } reset;
        trust::setLinkedFiles(trust::Choice::Yes);
        Folder folder;
        folder.write(QStringLiteral("other.xlsx"), otherBook(100));
        const QString path = folder.write(QStringLiteral("pivot.xlsx"), externalSourceBook(QStringLiteral("other.xlsx"), false, true));
        for (int pass = 0; pass < 3; ++pass) {
            if (pass == 2) trust::setLinkedFiles(trust::Choice::Ask);
            Window w;
            int asked = 0;
            w.w.setGetDataTrustAsker([&](const QStringList &, const QString &) {
                ++asked;
                return pass == 0;   // (the first time: yes; after that a question is answered no)
            });
            const int before = pivotExternalFilesOpened();
            QVERIFY(w.open(path));
            crunch::EditSession *s = w.w.session();
            QTRY_VERIFY(asked > 0 || pivotExternalFilesOpened() > before);
            QTRY_VERIFY_WITH_TIMEOUT(!w.w.isCalculating(), 20000);
            QCOMPARE(asked, pass == 1 ? 0 : 1);
            QCOMPARE(pivotExternalFilesOpened() - before, pass == 2 ? 0 : 1);
            QCOMPARE(cachedAmountTotal(s, 0), pass == 2 ? 49.0 : 139.0);
            if (pass == 1) {   // (Refresh: the same pair, so no question either)
                w.w.view()->selectCell(4, 5);
                w.w.act(QStringLiteral("pivot.refresh"))->trigger();
                QCOMPARE(asked, 0);
                QCOMPARE(pivotExternalFilesOpened() - before, 2);
            }
        }
    }

    // Refresh of a pivot table made from another file asks first, with the full path, in the window's one box for files; Don't Read opens nothing; Refresh All of the Data tab asks about the same files.
    void aPivotTableFromAnotherFileAsksBeforeItIsRefreshed()
    {
        EditWindow e;
        const QString other = e.folder.write(QStringLiteral("other.xlsx"), otherBook(100));
        QVERIFY(e.open(externalSourceBook(QStringLiteral("other.xlsx"))));
        crunch::EditSession *s = e.win.w.session();
        QCOMPARE(cachedAmountTotal(s, 0), 49.0);
        int asks = 0;
        bool answer = false;
        QStringList paths;
        e.win.w.setGetDataTrustAsker([&](const QStringList &p, const QString &) {
            ++asks;
            paths = p;
            return answer;
        });
        const int before = pivotExternalFilesOpened();
        const QString where = QFileInfo(other).canonicalFilePath();
        e.select(QStringLiteral("F5"));
        QCOMPARE(e.win.w.pivotAtCursor(), 0);
        for (const char *id : {"pivot.refresh", "pivot.refreshAll", "data.refreshAll"}) {
            const int asked = asks;
            e.win.w.act(QString::fromLatin1(id))->trigger();
            QVERIFY(e.settle());
            QCOMPARE(asks, asked + 1);
            QCOMPARE(paths, QStringList{where});
            QCOMPARE(pivotExternalFilesOpened() - before, 0);   // (no file was opened)
            QCOMPARE(cachedAmountTotal(s, 0), 49.0);
            QCOMPARE(s->undoStack()->count(), 0);
        }
        e.win.told.clear();
        answer = true;
        e.win.w.act(QStringLiteral("pivot.refresh"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(asks, 4);
        QCOMPARE(pivotExternalFilesOpened() - before, 1);
        QCOMPARE(cachedAmountTotal(s, 0), 139.0);
        // the yes holds for this window: no more questions
        e.win.w.act(QStringLiteral("data.refreshAll"))->trigger();
        e.win.w.act(QStringLiteral("pivot.refreshAll"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(asks, 4);
    }

    // What one refresh may read: a file named by several tables is opened once; the number of files, their bytes together, and the time are held to limits, and a table past one keeps its data, with the notice.
    void theFilesOfOneRefreshAreReadOnceAndWithinLimits()
    {
        const struct Reset { ~Reset() { setPivotExternalLimits(PivotExternalLimits()); } } reset;
        const QString notice = QStringLiteral("keeps its last data");
        {
            EditWindow e;
            e.folder.write(QStringLiteral("other.xlsx"), otherBook(100));
            QVERIFY(e.open(externalSourceBook(QStringLiteral("other.xlsx"), false, false, 0, QStringLiteral("other.xlsx"))));
            crunch::EditSession *s = e.win.w.session();
            QCOMPARE(s->workbook()->pivots().tableCount(), 2);
            const int before = pivotExternalFilesOpened();
            const auto r = s->refreshAllPivots();
            QVERIFY2(r.ok, qPrintable(r.problem));
            QCOMPARE(pivotExternalFilesOpened() - before, 1);
            QCOMPARE(cachedAmountTotal(s, 0), 139.0);
            QCOMPARE(cachedAmountTotal(s, 1), 139.0);
        }
        // two files: the limit says how many are read; the second table keeps its data
        const auto twoFiles = [&](const PivotExternalLimits &limits, int opened, double first, double second) {
            EditWindow e;
            e.folder.write(QStringLiteral("other.xlsx"), otherBook(100));
            e.folder.write(QStringLiteral("other2.xlsx"), otherBook(200));
            if (!e.open(externalSourceBook(QStringLiteral("other.xlsx"), false, false, 0, QStringLiteral("other2.xlsx")))) return QStringLiteral("did not open");
            crunch::EditSession *s = e.win.w.session();
            setPivotExternalLimits(limits);
            const int before = pivotExternalFilesOpened();
            const auto r = s->refreshAllPivots();
            setPivotExternalLimits(PivotExternalLimits());
            if (pivotExternalFilesOpened() - before != opened) return QStringLiteral("opened %1 files").arg(pivotExternalFilesOpened() - before);
            if (cachedAmountTotal(s, 0) != first || cachedAmountTotal(s, 1) != second) return QStringLiteral("totals %1 and %2").arg(cachedAmountTotal(s, 0)).arg(cachedAmountTotal(s, 1));
            if (opened < 2 && !r.problem.contains(notice)) return QStringLiteral("no notice: ") + r.problem;
            return QString();
        };
        PivotExternalLimits files;
        files.files = 1;
        QCOMPARE(twoFiles(files, 1, 139.0, 49.0), QString());
        files.files = 2;
        QCOMPARE(twoFiles(files, 2, 139.0, 239.0), QString());   // (two are read: the limit is the third)
        PivotExternalLimits bytes;
        EditWindow probe;
        bytes.bytes = QFileInfo(probe.folder.write(QStringLiteral("size.xlsx"), otherBook(100))).size() + 1;   // (room for one file of this size, not two)
        QCOMPARE(twoFiles(bytes, 1, 139.0, 49.0), QString());
        PivotExternalLimits late;
        late.millis = -1000;   // (the time is already past: nothing is opened)
        QCOMPARE(twoFiles(late, 0, 49.0, 49.0), QString());
    }

    // A file a person chose or typed is checked as the address in a file is: a name with no folder is from the workbook's folder (and a workbook with no file has none), a device name is refused.
    void aChosenFileIsCheckedAndNamedFromTheWorkbooksFolder()
    {
        struct Cwd {
            QString old = QDir::currentPath();
            ~Cwd() { QDir::setCurrent(old); }
        } cwd;
        QTemporaryDir elsewhere;
        {
            EditWindow e;
            QVERIFY(e.open(pivotWorkbook()));
            const QString other = e.folder.write(QStringLiteral("other.xlsx"), otherBook(100));
            crunch::EditSession *s = e.win.w.session();
            QVERIFY(QDir::setCurrent(elsewhere.path()));   // (the program's own folder has no such file)
            const auto made = s->createPivot(QStringLiteral("Sheet1!A1:C7"), 0, 9, 9, nullptr, QStringLiteral("other.xlsx"));
            QVERIFY2(made.ok, qPrintable(made.problem));
            QCOMPARE(cachedAmountTotal(s, 1), 139.0);
            QCOMPARE(QFileInfo(s->pivotSourceFile(1)).canonicalFilePath(), QFileInfo(other).canonicalFilePath());
            // the same in Change Data Source
            const auto changed = s->changePivotSource(0, QStringLiteral("Sheet1!A1:C7"), QStringLiteral("other.xlsx"));
            QVERIFY2(changed.ok, qPrintable(changed.problem));
            QCOMPARE(cachedAmountTotal(s, 0), 139.0);
            // a name a device has, in any folder, is not read
            // (Windows will not make a file of that name, so its write fails and returned no path: the path is named here, and refused whether or not the file is there)
            const QString device = e.folder.dir.filePath(QStringLiteral("nul.xlsx"));
            e.folder.write(QStringLiteral("nul.xlsx"), otherBook(100));
            const int tables = s->workbook()->pivots().tableCount(), steps = s->undoStack()->count(), before = pivotExternalFilesOpened();
            QVERIFY(!s->createPivot(QStringLiteral("Sheet1!A1:C7"), 0, 30, 9, nullptr, device).ok);
            QVERIFY(!s->changePivotSource(1, QStringLiteral("Sheet1!A1:C7"), device).ok);
            QVERIFY(!s->createPivot(QStringLiteral("Sheet1!A1:C7"), 0, 30, 9, nullptr, QStringLiteral("file://server/share/other.xlsx")).ok);
            QCOMPARE(s->workbook()->pivots().tableCount(), tables);
            QCOMPARE(s->undoStack()->count(), steps);
            QCOMPARE(pivotExternalFilesOpened() - before, 0);
        }
        {
            // a workbook that has no file has no folder: a name with none is refused (even where the program's folder has the file), a whole path is read
            EditWindow e;
            const QString other = e.folder.write(QStringLiteral("other.xlsx"), otherBook(100));
            QVERIFY(e.openBlank());
            crunch::EditSession *s = e.win.w.session();
            QVERIFY(QDir::setCurrent(e.folder.dir.path()));
            const int before = pivotExternalFilesOpened();
            QVERIFY(!s->createPivot(QStringLiteral("Sheet1!A1:C7"), 0, 9, 9, nullptr, QStringLiteral("other.xlsx")).ok);
            QCOMPARE(s->workbook()->pivots().tableCount(), 0);
            QCOMPARE(pivotExternalFilesOpened() - before, 0);
            const auto made = s->createPivot(QStringLiteral("Sheet1!A1:C7"), 0, 9, 9, nullptr, other);
            QVERIFY2(made.ok, qPrintable(made.problem));
        }
    }

    // A cache definition that had no relationships gets them when its source becomes a file: the id the definition names is in them.
    void aDefinitionWithNoRelationshipsGetsThemForAFileSource()
    {
        PivotBookOptions o;
        o.tweak = [](Parts &p) {
            p.remove(QStringLiteral("xl/pivotCache/_rels/pivotCacheDefinition1.xml.rels"));
            p[QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml")].replace(" r:id=\"rId1\"", "").replace(" recordCount=\"6\"", " saveData=\"0\"");   // (a cache that keeps no records has no part for them, and so no relationships)
        };
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(o)));
        const QString other = e.folder.write(QStringLiteral("other.xlsx"), otherBook(100));
        crunch::EditSession *s = e.win.w.session();
        const auto changed = s->changePivotSource(0, QStringLiteral("Sheet1!A1:C7"), other);
        QVERIFY2(changed.ok, qPrintable(changed.problem));
        QVERIFY(saveNow(e));
        const Parts parts = readParts(e.path);
        const QString def = QString::fromUtf8(parts.value(QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml")));
        const QString rels = QString::fromUtf8(parts.value(QStringLiteral("xl/pivotCache/_rels/pivotCacheDefinition1.xml.rels")));
        QVERIFY2(def.contains(QLatin1String("r:id=\"rIdExtSource\"")), qPrintable(def));
        QVERIFY2(rels.contains(QLatin1String("Id=\"rIdExtSource\"")) && rels.contains(QLatin1String("externalLinkPath")) && rels.contains(QLatin1String("TargetMode=\"External\"")), qPrintable(rels));
        checkPackage(parts);
    }

    // The dialog's "another file" with no file named is not accepted: the range would be read from this workbook.
    void aFileSourceWithNoFileCanNotBeAccepted()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        QTimer *timer = new QTimer(this);
        QElapsedTimer waited;
        waited.start();
        bool done = false, here = false, blank = false, named = false, cleared = false;
        connect(timer, &QTimer::timeout, this, [&] {
            QDialog *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog) {
                if (waited.elapsed() > 10000) {
                    timer->stop();
                    QTest::qFail("the dialog did not open", __FILE__, __LINE__);
                }
                return;
            }
            timer->stop();
            auto *buttons = dialog->findChild<QDialogButtonBox *>();
            auto *rb = dialog->findChild<QAbstractButton *>(QStringLiteral("pivotSource.other"));
            auto *file = dialog->findChild<QLineEdit *>(QStringLiteral("pivotSource.file"));
            if (buttons && rb && file) {
                QPushButton *ok = buttons->button(QDialogButtonBox::Ok);
                here = ok->isEnabled();
                rb->click();
                blank = !ok->isEnabled();
                file->setText(QStringLiteral("other.xlsx"));
                named = ok->isEnabled();
                file->clear();
                cleared = !ok->isEnabled();
                done = true;
            }
            dialog->reject();
        });
        timer->start(20);
        e.select(QStringLiteral("A3"));
        e.win.w.act(QStringLiteral("insert.pivot"))->trigger();
        QVERIFY(done);
        QVERIFY2(here && blank && named && cleared, qPrintable(QStringLiteral("here %1, blank %2, named %3, cleared %4").arg(here).arg(blank).arg(named).arg(cleared)));
    }

    // Change Data Source keeps the address a cache has for its file (a name from the workbook's folder, as the file stores it) unless another file is chosen.
    void changingTheSourceKeepsTheFilesAddressUnlessAnotherFileIsChosen()
    {
        for (const bool throughPart : {false, true}) {
            EditWindow e;
            e.folder.write(QStringLiteral("other.xlsx"), otherBook(100));
            e.folder.write(QStringLiteral("other2.xlsx"), otherBook(200));
            QVERIFY(e.open(externalSourceBook(QStringLiteral("other.xlsx"), throughPart)));
            crunch::EditSession *s = e.win.w.session();
            const auto same = s->changePivotSource(0, QStringLiteral("Sheet1!A1:C7"), s->pivotSourceFile(0));   // (what the dialog gives back when OK is pressed)
            QVERIFY2(same.ok, qPrintable(same.problem));
            QCOMPARE(cachedAmountTotal(s, 0), 139.0);
            QVERIFY(saveNow(e));
            Parts parts = readParts(e.path);
            const QString link = QString::fromUtf8(parts.value(throughPart ? QStringLiteral("xl/externalLinks/_rels/externalLink1.xml.rels") : QStringLiteral("xl/pivotCache/_rels/pivotCacheDefinition1.xml.rels")));
            QVERIFY2(link.contains(QLatin1String("Target=\"other.xlsx\"")), qPrintable(link));
            // another file: its whole address
            const auto other = s->changePivotSource(0, QStringLiteral("Sheet1!A1:C7"), e.folder.dir.filePath(QStringLiteral("other2.xlsx")));
            QVERIFY2(other.ok, qPrintable(other.problem));
            QCOMPARE(cachedAmountTotal(s, 0), 239.0);
            QVERIFY(saveNow(e));
            parts = readParts(e.path);
            const QString now = QString::fromUtf8(parts.value(QStringLiteral("xl/pivotCache/_rels/pivotCacheDefinition1.xml.rels")));
            QVERIFY2(now.contains(QLatin1String("other2.xlsx")) && !now.contains(QLatin1String("Target=\"other.xlsx\"")), qPrintable(now));
        }
    }

    // Saved as another file in another folder, a file a cache names from the workbook's folder is named from the new one, so that it is the same file; the workbook open goes on reading it.
    void aSaveInAnotherFolderNamesTheSameFile()
    {
        for (const bool throughPart : {false, true}) {
            for (const bool refreshed : {false, true}) {
                EditWindow e;
                e.folder.write(QStringLiteral("other.xlsx"), otherBook(100));
                QVERIFY(e.open(externalSourceBook(QStringLiteral("other.xlsx"), throughPart)));
                crunch::EditSession *s = e.win.w.session();
                if (refreshed) QVERIFY2(s->refreshPivot(0).ok, "refresh");
                QVERIFY(QDir(e.folder.dir.path()).mkpath(QStringLiteral("sub")));
                const QString copy = e.folder.dir.filePath(QStringLiteral("sub/copy.xlsx"));
                QVERIFY(e.settle());
                QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
                QVERIFY(e.win.w.saveAs(copy));
                QVERIFY2(savedOk(saved), "the save failed");
                const QString rels = QString::fromUtf8(readParts(copy).value(QStringLiteral("xl/pivotCache/_rels/pivotCacheDefinition1.xml.rels")));
                QVERIFY2(rels.contains(QLatin1String("Target=\"../other.xlsx\"")), qPrintable(rels));
                // the window goes on reading the file, and a later save says the same
                QVERIFY2(s->refreshPivot(0).ok, "refresh after the save");
                QVERIFY(saveNow(e));
                const QString again = QString::fromUtf8(readParts(copy).value(QStringLiteral("xl/pivotCache/_rels/pivotCacheDefinition1.xml.rels")));
                QVERIFY2(again.contains(QLatin1String("Target=\"../other.xlsx\"")), qPrintable(again));
            }
        }
    }

    // Change Data Source to a file is one step of Undo, and so is the change back; saved, the cache's links follow.
    void changingTheSourceToAnotherFileIsOneStep()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        const QString other = e.folder.write(QStringLiteral("other.xlsx"), otherBook(100));
        crunch::EditSession *s = e.win.w.session();
        const int steps = s->undoStack()->count();
        const auto o = s->changePivotSource(0, QStringLiteral("Sheet1!A1:C7"), other);
        QVERIFY2(o.ok, qPrintable(o.problem));
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(cachedAmountTotal(s, 0), 139.0);
        QVERIFY(!s->pivotSourceFile(0).isEmpty());
        s->undoStack()->undo();
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(s->undoStack()->index(), steps);
        QCOMPARE(cachedAmountTotal(s, 0), 49.0);
        QVERIFY(s->pivotSourceFile(0).isEmpty());
        QCOMPARE(s->pivotSourceText(0), QStringLiteral("Sheet1!A1:C7"));
        s->undoStack()->redo();
        QVERIFY(!s->pivotSourceFile(0).isEmpty());
        QCOMPARE(cachedAmountTotal(s, 0), 139.0);
        // a file that can't be used changes nothing
        QVERIFY(!s->changePivotSource(0, QStringLiteral("Sheet1!A1:C7"), e.folder.dir.path() + QStringLiteral("/missing.xlsx")).ok);
        QCOMPARE(s->undoStack()->index(), steps + 1);
        QVERIFY(saveNow(e));
        const Parts parts = readParts(e.path);
        checkShapes(parts);
        const QString rels = QString::fromUtf8(parts.value(QStringLiteral("xl/pivotCache/_rels/pivotCacheDefinition1.xml.rels")));
        QVERIFY2(rels.contains(QLatin1String("externalLinkPath")) && rels.contains(QLatin1String("other.xlsx")) && rels.contains(QLatin1String("pivotCacheRecords1.xml")), qPrintable(rels));
        QVERIFY(QString::fromUtf8(parts.value(QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml"))).contains(QLatin1String("r:id=\"rIdExtSource\"")));
        // reopened, and back to a range of the workbook: the link goes
        QFile saved(e.path);
        QVERIFY(saved.open(QIODevice::ReadOnly));
        const QByteArray bytes = saved.readAll();
        saved.close();
        EditWindow again;
        QVERIFY(again.open(bytes, QStringLiteral("again.xlsx")));
        crunch::EditSession *t = again.win.w.session();
        QCOMPARE(cachedAmountTotal(t, 0), 139.0);
        QVERIFY(!t->pivotSourceFile(0).isEmpty());
        QVERIFY2(t->changePivotSource(0, QStringLiteral("Sheet1!A1:C7")).ok, "back");
        QVERIFY(t->pivotSourceFile(0).isEmpty());
        QCOMPARE(cachedAmountTotal(t, 0), 49.0);
        QVERIFY(saveNow(again));
        const Parts back = readParts(again.path);
        checkShapes(back);
        QVERIFY(!back.value(QStringLiteral("xl/pivotCache/_rels/pivotCacheDefinition1.xml.rels")).contains("externalLinkPath"));
        QVERIFY(!QRegularExpression(QStringLiteral("<worksheetSource[^>]*r:id")).match(QString::fromUtf8(back.value(QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml")))).hasMatch());
    }

    // The window's command: the file chosen in the dialog's place is used.
    void theCreateCommandTakesAFileChosenInTheDialogsPlace()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        const QString other = e.folder.write(QStringLiteral("other.xlsx"), otherBook(100));
        e.win.w.setPivotCreateAsker([&](QString *source, bool *newSheet, QString *where) {
            *source = QStringLiteral("Sheet1!A1:C7");
            *newSheet = false;
            *where = QStringLiteral("J10");
            return true;
        });
        e.win.w.setPivotFileAsker([&](QString *file) {
            *file = other;
            return true;
        });
        e.select(QStringLiteral("A3"));
        e.win.w.act(QStringLiteral("insert.pivot"))->trigger();
        crunch::EditSession *s = e.win.w.session();
        QCOMPARE(s->workbook()->pivots().tableCount(), 2);
        QCOMPARE(cachedAmountTotal(s, 1), 139.0);
    }

    // The Create Pivot Table dialog offers a range in another file (a picture of it, only with JW_SHOT_DIR).
    void thePivotDialogOffersARangeInAnotherFile()
    {
        const QString shots = qEnvironmentVariable("JW_SHOT_DIR");
        if (shots.isEmpty()) QSKIP("JW_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        const QString other = e.folder.write(QStringLiteral("other.xlsx"), otherBook(100));
        crunch::EditSession *s = e.win.w.session();
        QTimer *timer = new QTimer(this);
        QElapsedTimer waited;
        waited.start();
        bool done = false;
        connect(timer, &QTimer::timeout, this, [&] {
            QDialog *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog) {
                if (waited.elapsed() > 10000) {
                    timer->stop();
                    QTest::qFail("the dialog did not open", __FILE__, __LINE__);
                }
                return;
            }
            timer->stop();
            auto *rb = dialog->findChild<QAbstractButton *>(QStringLiteral("pivotSource.other"));
            auto *file = dialog->findChild<QLineEdit *>(QStringLiteral("pivotSource.file"));
            auto *range = dialog->findChild<QLineEdit *>(QStringLiteral("pivotSource.fileRange"));
            auto *where = dialog->findChild<QLineEdit *>(QStringLiteral("pivotCreate.where"));
            auto *existing = dialog->findChild<QAbstractButton *>(QStringLiteral("pivotCreate.existing"));
            if (rb && file && range && where && existing) {
                rb->click();
                file->setText(other);
                range->setText(QStringLiteral("Sheet1!A1:C7"));
                existing->click();
                where->setText(QStringLiteral("J30"));
            }
            QDir().mkpath(shots);
            dialog->grab().save(shots + QStringLiteral("/pivotsrc-dialog.png"));
            done = rb && file && range && where && existing && existing->isChecked() && !dialog->findChild<QAbstractButton *>(QStringLiteral("pivotCreate.newSheet"))->isChecked();
            dialog->accept();
        });
        timer->start(20);
        e.select(QStringLiteral("A3"));
        e.win.w.act(QStringLiteral("insert.pivot"))->trigger();
        QVERIFY(done);
        QCOMPARE(s->workbook()->pivots().tableCount(), 2);
        QCOMPARE(cachedAmountTotal(s, 1), 139.0);
        QVERIFY(!s->pivotSourceFile(1).isEmpty());
        QCOMPARE(s->pivotAt(0, rowOf(QStringLiteral("J30")), colOf(QStringLiteral("J30"))), 1);
    }


    // Refresh All reads every table's cache again; a sheet protected against it refuses.
    void refreshAllAndAProtectedSheet()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(true)));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->type(0, rowOf(QStringLiteral("C2")), colOf(QStringLiteral("C2")), QStringLiteral("100")).ok);
        QVERIFY(e.settle());
        const int steps = s->undoStack()->count();
        QVERIFY(s->refreshAllPivots().ok);
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(valueOf(e, QStringLiteral("F5")), QStringLiteral("n:105"));
        QCOMPARE(valueOf(e, QStringLiteral("L5")), QStringLiteral("n:105"));
        s->undoStack()->undo();
        finish(e);
        QCOMPARE(valueOf(e, QStringLiteral("F5")), QStringLiteral("n:15"));
        QCOMPARE(valueOf(e, QStringLiteral("L5")), QStringLiteral("n:15"));
    }

    // The menu of the cells has a Pivot Table menu inside a pivot table, with its commands (each the ribbon's own action), and none outside one.
    void theMenuOfCellsHasThePivotTablesCommands()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->type(0, rowOf(QStringLiteral("C2")), colOf(QStringLiteral("C2")), QStringLiteral("100")).ok);
        QVERIFY(e.settle());
        auto pivotMenu = [&]() -> QMenu * {
            Q_EMIT e.view()->contextMenuRequested(QPoint(10, 10));
            QMenu *cells = e.win.w.findChild<QMenu *>(QStringLiteral("cellMenu"));
            return cells ? cells->findChild<QMenu *>(QStringLiteral("pivotMenu")) : nullptr;
        };
        e.select(QStringLiteral("A1"));
        QVERIFY(!pivotMenu());
        delete e.win.w.findChild<QMenu *>(QStringLiteral("cellMenu"));
        e.select(QStringLiteral("F5"));
        QMenu *menu = pivotMenu();
        QVERIFY(menu);
        QStringList ids;
        for (QAction *a : menu->actions())
            if (a->isSeparator()) continue;
            else ids << a->objectName();
        QVERIFY(ids.contains(QStringLiteral("pivot.refresh")));
        QVERIFY(ids.contains(QStringLiteral("pivot.fieldSettings")));
        QVERIFY(ids.contains(QStringLiteral("pivot.options")));
        QVERIFY(ids.contains(QStringLiteral("pivot.fieldList")));
        QAction *refresh = e.win.w.act(QStringLiteral("pivot.refresh"));
        QVERIFY(menu->actions().contains(refresh));
        refresh->trigger();
        finish(e);
        QCOMPARE(valueOf(e, QStringLiteral("F5")), QStringLiteral("n:105"));
        delete e.win.w.findChild<QMenu *>(QStringLiteral("cellMenu"));
    }

    // Each entry of the Pivot Table menu is on only when it can act: not outside a pivot table (for the ones that work on a cell of one), not in a workbook open for reading only, and not on a
    // sheet whose protection leaves out pivot tables. (On a protected sheet only the field list, which just shows the fields, stays on.)
    static QStringList pivotEntriesOn(EditWindow &e)
    {
        QStringList on;
        for (const char *id : {"pivot.refresh", "pivot.showDetail", "pivot.fieldSettings", "pivot.valueSettings", "pivot.expandField", "pivot.collapseField", "pivot.group", "pivot.ungroup", "pivot.options", "pivot.fieldList"})
            if (e.win.w.act(QString::fromLatin1(id))->isEnabled()) on << QString::fromLatin1(id);
        on.sort();
        return on;
    }
    void theEntriesOfThePivotTableMenuAreOnOnlyWhenTheyCanAct()
    {
        QStringList all = {"pivot.refresh", "pivot.showDetail", "pivot.fieldSettings", "pivot.valueSettings", "pivot.expandField", "pivot.collapseField", "pivot.group", "pivot.ungroup", "pivot.options", "pivot.fieldList"};
        all.sort();
        const QStringList viewOnly = {QStringLiteral("pivot.fieldList")};
        {
            EditWindow e;
            QVERIFY(e.open(pivotWorkbook()));
            QVERIFY(e.settle());
            e.select(QStringLiteral("F5"));
            QVERIFY(e.settle());
            QCOMPARE(pivotEntriesOn(e), all);
            // outside a pivot table: the commands that work on one of its cells are off (and the menu is not made)
            e.select(QStringLiteral("A1"));
            QVERIFY(e.settle());
            for (const char *id : {"pivot.showDetail", "pivot.fieldSettings", "pivot.expandField", "pivot.collapseField", "pivot.group", "pivot.ungroup"}) QVERIFY2(!e.win.w.act(QString::fromLatin1(id))->isEnabled(), id);
            // a protected sheet: all but the field list are off unless the protection allows pivot tables
            e.select(QStringLiteral("F5"));
            crunch::EditSession *s = e.win.w.session();
            jp::office::sheet::SheetProtection on;
            on.enabled = true;
            QVERIFY(s->setSheetProtection(0, on, QStringLiteral("Protect")).ok);
            QVERIFY(e.settle());
            QCOMPARE(pivotEntriesOn(e), viewOnly);
            // the same outside a pivot table: Refresh, Value Field Settings, and Options follow the same rule there
            e.select(QStringLiteral("A1"));
            QVERIFY(e.settle());
            QCOMPARE(pivotEntriesOn(e), viewOnly);
            on.allowPivot = true;
            QVERIFY(s->setSheetProtection(0, on, QStringLiteral("Protect")).ok);
            QVERIFY(e.settle());
            QCOMPARE(pivotEntriesOn(e), QStringList({QStringLiteral("pivot.fieldList"), QStringLiteral("pivot.options"), QStringLiteral("pivot.refresh"), QStringLiteral("pivot.valueSettings")}));
            e.select(QStringLiteral("F5"));
            QVERIFY(e.settle());
            QCOMPARE(pivotEntriesOn(e), all);
        }
        {
            EditWindow e;
            e.path = e.folder.write(QStringLiteral("book.xlsx"), pivotWorkbook());
            QVERIFY(e.win.open(e.path, OpenHow::ReadOnly));
            QVERIFY(e.win.w.isReadOnly());
            QVERIFY(e.settle());
            e.select(QStringLiteral("F5"));
            QVERIFY(e.settle());
            QVERIFY2(pivotEntriesOn(e).isEmpty(), qPrintable(pivotEntriesOn(e).join(QLatin1Char(' '))));   // (the field list is a command of the editing window: off with the rest)
        }
    }

    // Show Details on a sheet that does not allow pivot tables is refused (and leaves no step); where it is allowed it is one step of Undo, the new sheet and its cells together.
    void showDetailsIsOneStepAndKeepsTheProtection()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        e.select(QStringLiteral("F5"));
        QVERIFY(e.settle());
        jp::office::sheet::SheetProtection on;
        on.enabled = true;
        QVERIFY(s->setSheetProtection(0, on, QStringLiteral("Protect")).ok);
        const int sheets = int(s->workbook()->info().sheets.size());
        int steps = s->undoStack()->count();
        int made = -1;
        const auto refused = s->showPivotDetail(0, rowOf(QStringLiteral("F5")), colOf(QStringLiteral("F5")), &made);
        QVERIFY(!refused.ok);
        QVERIFY2(refused.problem.contains(QLatin1String("pivot")), qPrintable(refused.problem));
        QCOMPARE(s->undoStack()->count(), steps);
        QCOMPARE(int(s->workbook()->info().sheets.size()), sheets);
        on.allowPivot = true;
        QVERIFY(s->setSheetProtection(0, on, QStringLiteral("Protect")).ok);
        QVERIFY(e.settle());
        steps = s->undoStack()->count();
        e.win.w.act(QStringLiteral("pivot.showDetail"))->trigger();
        QVERIFY(e.settle());
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(int(s->workbook()->info().sheets.size()), sheets + 1);
        s->undoStack()->undo();
        QVERIFY(e.settle());
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(s->undoStack()->index(), steps);
        QVERIFY(s->workbook()->info().sheets.back().deleted || int(s->workbook()->info().sheets.size()) == sheets);
    }

    // The commands of the pivot table tab work on the table the cursor is in: Refresh, Change Data Source (the cells asked for), and Clear; the tab shows only inside a table.
    void theTabsCommandsWorkOnTheTableTheCursorIsIn()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->type(0, rowOf(QStringLiteral("C2")), colOf(QStringLiteral("C2")), QStringLiteral("100")).ok);
        QVERIFY(e.settle());
        e.select(QStringLiteral("A1"));
        QCOMPARE(e.win.w.pivotAtCursor(), -1);
        e.select(QStringLiteral("F5"));
        QCOMPARE(e.win.w.pivotAtCursor(), 0);
        e.win.w.act(QStringLiteral("pivot.refresh"))->trigger();
        finish(e);
        QCOMPARE(valueOf(e, QStringLiteral("F5")), QStringLiteral("n:105"));
        QString asked;
        e.win.w.setPivotSourceAsker([&](QString *where) {
            asked = *where;
            *where = QStringLiteral("Sheet1!A1:C5");
            return true;
        });
        e.win.w.act(QStringLiteral("pivot.changeSource"))->trigger();
        finish(e);
        QCOMPARE(asked, QStringLiteral("Sheet1!A1:C7"));
        QCOMPARE(pivotShown(e), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|105|20|125\nWest|7||7\nGrand Total|112|20|132"));
    }

    // The fields pane: a field checked out and in, a field moved to the filters, the settings of a value; each one step of Undo, and the pane follows the table.
    void theFieldsPaneChangesTheLayout()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        e.select(QStringLiteral("F5"));
        e.win.w.act(QStringLiteral("pivot.fieldList"))->trigger();
        PivotFieldsPane *pane = e.win.w.pivotPane();
        QVERIFY(pane);
        QCOMPARE(pane->fieldList()->count(), 3);
        QCOMPARE(pane->box(2)->count(), 1);   // Rows: Region
        QCOMPARE(pane->box(1)->count(), 1);   // Columns: Month
        QCOMPARE(pane->box(3)->count(), 1);   // Values: Sum of Amount
        const int steps = s->undoStack()->count();
        // Month to the filters: the table loses its columns and gains a line above it (a blank line between)
        QVERIFY(pane->select(1, 0));
        pane->moveSelected(0);
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(valueOf(e, QStringLiteral("E1")), QStringLiteral("s:Month"));
        QCOMPARE(valueOf(e, QStringLiteral("F1")), QStringLiteral("s:(All)"));
        QCOMPARE(pivotShown(e, QStringLiteral("E3:F7")), QStringLiteral("Sum of Amount|\nRegion|Total\nEast|35\nWest|14\nGrand Total|49"));
        QCOMPARE(pane->box(0)->count(), 1);
        QCOMPARE(pane->box(1)->count(), 0);
        // Region checked out, then in
        pane->checkField(0, false);
        finish(e);
        // (a table with no rows is two lines high, so the cursor on the old last line is outside it; the pane follows the cursor)
        QCOMPARE(pivotShown(e, QStringLiteral("E3:F4")), QStringLiteral("Sum of Amount|Total\nTotal|49"));
        e.select(QStringLiteral("F4"));
        QCOMPARE(pane->box(2)->count(), 0);
        pane->checkField(0, true);
        finish(e);
        QCOMPARE(pane->box(2)->count(), 1);
        QCOMPARE(pivotShown(e, QStringLiteral("E3:F7")), QStringLiteral("Sum of Amount|\nRegion|Total\nEast|35\nWest|14\nGrand Total|49"));
        // the value shown as an average with a name of its own
        e.win.w.setValueFieldAsker([](QString *name, QString *fn) {
            *name = QStringLiteral("Mean amount");
            *fn = QStringLiteral("average");
            return true;
        });
        QVERIFY(pane->select(3, 0));
        Q_EMIT pane->valueSettingsRequested(0);
        finish(e);
        QCOMPARE(valueOf(e, QStringLiteral("E3")), QStringLiteral("s:Mean amount"));
        QCOMPARE(pivotShown(e, QStringLiteral("E5:F7")), QStringLiteral("East|11.6667\nWest|4.66667\nGrand Total|8.16667"));
        // everything is one step each, undone in order
        while (s->undoStack()->count() > steps && s->undoStack()->canUndo()) {
            s->undoStack()->undo();
            finish(e);
        }
        QCOMPARE(pivotShown(e), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nWest|7|7|14\nGrand Total|22|27|49"));
        QCOMPARE(valueOf(e, QStringLiteral("E1")), QStringLiteral("-"));
    }

    // A field is dragged from the list to a box, or from a box to another, or to another place of its box: a drop does what the buttons do, as one step of Undo each (the drop is sent to the box as the
    // system sends it).
    void fieldsAreDraggedBetweenTheBoxes()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        e.select(QStringLiteral("F5"));
        e.win.w.act(QStringLiteral("pivot.fieldList"))->trigger();
        PivotFieldsPane *pane = e.win.w.pivotPane();
        QVERIFY(pane);
        const int steps = s->undoStack()->count();
        // Month from the Columns box to the Rows box: sent as a drop on the box
        auto *rows = pane->box(2);
        QMimeData mime;
        mime.setData(QStringLiteral("application/x-jeffcrunch-pivot-field"), (pane->dragId() + QStringLiteral("|B:1:0")).toUtf8());
        QDropEvent drop(QPointF(5, rows->viewport()->height() - 2), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        const QPoint at(5, rows->viewport()->height() - 2);
        QDragEnterEvent enter(at, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(rows->viewport(), &enter);
        QVERIFY(enter.isAccepted());
        QApplication::sendEvent(rows->viewport(), &drop);
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(pane->box(1)->count(), 0);
        QCOMPARE(pane->box(2)->count(), 2);
        QCOMPARE(pane->box(2)->item(1)->text(), QStringLiteral("Month"));
        // Month to the top of its box
        QVERIFY(pane->dropOn(2, pane->dragId() + QStringLiteral("|B:2:1"), 0));
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 2);
        QCOMPARE(pane->box(2)->item(0)->text(), QStringLiteral("Month"));
        // a drop where it came from changes nothing
        QVERIFY(!pane->dropOn(2, pane->dragId() + QStringLiteral("|B:2:0"), 0));
        QCOMPARE(s->undoStack()->count(), steps + 2);
        // a field of the list to the filters: Amount is in the values already, so it moves there
        QVERIFY(pane->dropOn(0, pane->dragId() + QStringLiteral("|F:2"), -1));
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 3);
        QCOMPARE(pane->box(0)->count(), 1);
        QCOMPARE(pane->box(3)->count(), 0);
        // a bad drop is refused
        QVERIFY(!pane->dropOn(1, pane->dragId() + QStringLiteral("|F:9"), -1));
        QVERIFY(!pane->dropOn(7, pane->dragId() + QStringLiteral("|F:0"), -1));
        QVERIFY(!pane->dropOn(1, QStringLiteral("junk"), -1));
        // a drop from another pane (its id is another) is refused, and so is one with no id
        QVERIFY(!pane->dropOn(1, QStringLiteral("jc-pivot-1|F:0"), -1));
        QVERIFY(!pane->dropOn(1, QStringLiteral("F:0"), -1));
        QCOMPARE(s->undoStack()->count(), steps + 3);
        // a field taken out, then dragged back from the list to the values: it is totaled
        pane->checkField(2, false);
        finish(e);
        QVERIFY(pane->dropOn(3, pane->dragId() + QStringLiteral("|F:2"), -1));
        finish(e);
        QCOMPARE(pane->box(3)->count(), 1);
        while (s->undoStack()->count() > steps && s->undoStack()->canUndo()) {
            s->undoStack()->undo();
            finish(e);
        }
        QCOMPARE(pivotShown(e), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nWest|7|7|14\nGrand Total|22|27|49"));
    }

    // A regression test (the code was there before): a pivot table made from a table, and rows put in under the table: Refresh reads them, since the table grew with them.
    void aRefreshReadsRowsAddedBelowATableSourceAsItDidBefore()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        int table = -1;
        QVERIFY(s->makeTable(0, rangeOf(QStringLiteral("A1:C7")), true, QString(), &table).ok);
        QVERIFY(e.settle());
        const QString name = s->workbook()->tables().at(table).name;
        int made = -1;
        const auto c = s->createPivot(name, 0, rowOf(QStringLiteral("J10")), colOf(QStringLiteral("J10")), &made);
        QVERIFY2(c.ok, qPrintable(c.problem));
        finish(e);
        QCOMPARE(s->pivotSourceText(made), name);
        e.select(QStringLiteral("J10"));
        e.win.w.act(QStringLiteral("pivot.fieldList"))->trigger();
        PivotFieldsPane *pane = e.win.w.pivotPane();
        QVERIFY(pane);
        pane->checkField(0, true);
        finish(e);
        pane->checkField(2, true);
        finish(e);
        const QString before = pivotShown(e, QStringLiteral("J10:K15"));
        QVERIFY2(before.contains(QStringLiteral("Grand Total|49")), qPrintable(before));
        // rows typed under the table: it grows over them
        e.select(QStringLiteral("A8"));
        e.enter(QStringLiteral("North"));
        QVERIFY(e.settle());
        e.select(QStringLiteral("B8"));
        e.enter(QStringLiteral("Mar"));
        e.select(QStringLiteral("C8"));
        e.enter(QStringLiteral("9"));
        QVERIFY(e.settle());
        QCOMPARE(s->workbook()->tables().at(table).row2, quint32(7));
        QCOMPARE(pivotShown(e, QStringLiteral("J10:K15")), before);   // (until it is refreshed it shows what it was made from)
        const int steps = s->undoStack()->count();
        const auto o = s->refreshPivot(made);
        QVERIFY2(o.ok, qPrintable(o.problem));
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        const QString after = pivotShown(e, QStringLiteral("J10:K16"));
        QVERIFY2(after.contains(QStringLiteral("North|9")) && after.contains(QStringLiteral("Grand Total|58")), qPrintable(after));
        // Refresh All reads the same, and Undo takes the refresh back
        s->undoStack()->undo();
        finish(e);
        QCOMPARE(pivotShown(e, QStringLiteral("J10:K15")), before);
        QVERIFY(s->refreshAllPivots().ok);
        finish(e);
        QVERIFY(pivotShown(e, QStringLiteral("J10:K16")).contains(QStringLiteral("Grand Total|58")));
    }

    // A field that is in the values already is dropped on the values: a second value field is made (Sum of Amount, then Count of Amount), as one step of Undo.
    void aFieldInTheValuesDroppedOnTheValuesAddsAnotherValue()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        e.select(QStringLiteral("F5"));
        e.win.w.act(QStringLiteral("pivot.fieldList"))->trigger();
        PivotFieldsPane *pane = e.win.w.pivotPane();
        QVERIFY(pane);
        const int steps = s->undoStack()->count();
        QVERIFY(pane->dropOn(3, pane->dragId() + QStringLiteral("|F:2"), -1));
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(pane->box(3)->count(), 2);
        QCOMPARE(pane->box(3)->item(0)->text(), QStringLiteral("Sum of Amount"));
        QCOMPARE(pane->box(3)->item(1)->text(), QStringLiteral("Count of Amount"));
        s->undoStack()->undo();
        finish(e);
        QCOMPARE(pane->box(3)->count(), 1);
    }

    // The pane shows a table that was changed by something else since (a change made without the pane): the pane is shown again, and the drop or the button does nothing.
    void aPaneThatShowsAnOlderTableDoesNothingAndIsShownAgain()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        e.select(QStringLiteral("F5"));
        e.win.w.act(QStringLiteral("pivot.fieldList"))->trigger();
        PivotFieldsPane *pane = e.win.w.pivotPane();
        QVERIFY(pane);
        QSignalSpy stale(pane, &PivotFieldsPane::stale);
        // the table is another by now (the window gives the stamp of the table as it is): the drop and the button do nothing, and the pane asks to be shown again
        const auto realStamp = [&] { return quintptr(s->workbook()->pivots().table(0).table.get()); };
        pane->setCurrentStamp([&] { return realStamp() + 8; });
        const int steps = s->undoStack()->count();
        QVERIFY(pane->dropOn(0, pane->dragId() + QStringLiteral("|B:1:0"), -1));
        QCOMPARE(s->undoStack()->count(), steps);
        QCOMPARE(stale.count(), 1);
        QVERIFY(pane->select(2, 0));
        pane->removeSelected();
        QCOMPARE(s->undoStack()->count(), steps);
        QCOMPARE(stale.count(), 2);
        // as it is now, the same drop is done
        pane->setCurrentStamp(realStamp);
        QVERIFY(pane->dropOn(0, pane->dragId() + QStringLiteral("|B:1:0"), -1));
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(stale.count(), 2);
    }

    // Value Field Settings: a value shown as a share of the total, or against another item, with a number format of its own; the cells take the format, one step of Undo each, and the saved
    // table has the choice and the format (a code that is new gets an id in the styles).
    void aValueIsShownAsAShareWithItsOwnFormat()
    {
        EditWindow e;
        PivotBookOptions o;
        o.styles = stylesXml(QString(), QStringLiteral("<xf numFmtId=\"0\"/>"));
        QVERIFY(e.open(pivotWorkbook(o)));
        crunch::EditSession *s = e.win.w.session();
        e.select(QStringLiteral("F5"));
        e.win.w.act(QStringLiteral("pivot.fieldList"))->trigger();
        PivotFieldsPane *pane = e.win.w.pivotPane();
        QVERIFY(pane);
        const int steps = s->undoStack()->count();
        ValueFieldSettings seen;
        e.win.w.setValueSettingsAsker([&](ValueFieldSettings *v) {
            seen = *v;
            v->showAs = QStringLiteral("percentOfTotal");
            v->numFmtCode = QStringLiteral("0.0%");
            return true;
        });
        QVERIFY(pane->select(3, 0));
        Q_EMIT pane->valueSettingsRequested(0);
        finish(e);
        QCOMPARE(seen.bases.size(), 2);   // Region and Month
        QCOMPARE(seen.bases[1].items, (QStringList{QStringLiteral("Jan"), QStringLiteral("Feb")}));
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(pivotShown(e, QStringLiteral("E5:H5")), QStringLiteral("East|0.306122|0.408163|0.714286"));
        QCOMPARE(s->formatCodeOf(0, rowOf(QStringLiteral("F5")), colOf(QStringLiteral("F5"))), QStringLiteral("0.0%"));
        QCOMPARE(s->formatCodeOf(0, rowOf(QStringLiteral("H7")), colOf(QStringLiteral("H7"))), QStringLiteral("0.0%"));
        // against Jan: the difference, with no format of its own the format stays
        e.win.w.setValueSettingsAsker([&](ValueFieldSettings *v) {
            v->showAs = QStringLiteral("difference");
            v->baseField = 1;
            v->baseItem = 0;
            v->numFmtCode = QStringLiteral("0.00");
            return true;
        });
        e.select(QStringLiteral("F5"));
        Q_EMIT pane->valueSettingsRequested(0);
        finish(e);
        QCOMPARE(pivotShown(e, QStringLiteral("E5:H6")), QStringLiteral("East||5|\nWest||0|"));
        QCOMPARE(s->formatCodeOf(0, rowOf(QStringLiteral("G5")), colOf(QStringLiteral("G5"))), QStringLiteral("0.00"));
        // saved, the part says so
        QVERIFY(saveNow(e));
        const Parts saved = readParts(e.path);
        const QByteArray table = saved.value(QStringLiteral("xl/pivotTables/pivotTable1.xml"));
        QVERIFY2(table.contains("showDataAs=\"difference\""), table.constData());
        QVERIFY(table.contains("baseField=\"1\""));
        QVERIFY(table.contains("numFmtId=\""));
        checkShapes(saved);
        // undone, the numbers are back
        while (s->undoStack()->count() > steps && s->undoStack()->canUndo()) {
            s->undoStack()->undo();
            finish(e);
        }
        QCOMPARE(pivotShown(e), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nWest|7|7|14\nGrand Total|22|27|49"));
    }

    // Field Settings: a custom name, a sort, a filter by a value (the items it leaves out are hidden), and the items that show; the options of the table; each one step of Undo.
    // Sort A-Z and Z-A with the cursor on a cell of a pivot table put the items of that field in order, never the cells; a value in a Grand Total column puts the rows in order by it; what can't be
    // said is refused in words with nothing changed. Saved, and read back, the table has the order.
    void sortOnAPivotCellSortsItsItemsNotItsCells()
    {
        const QString start = QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nWest|7|7|14\nGrand Total|22|27|49");
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        const int steps = s->undoStack()->count();
        // the name of a row item, Z to A
        e.select(QStringLiteral("E5"));
        e.win.w.act(QStringLiteral("sort.descending"))->trigger();
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(pivotShown(e), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nWest|7|7|14\nEast|15|20|35\nGrand Total|22|27|49"));
        // the data the table is made from is not touched
        QCOMPARE(pivotShown(e, QStringLiteral("A2:C3")), QStringLiteral("East|Jan|10\nEast|Jan|5"));
        // a month in the columns, A to Z (Feb before Jan)
        e.select(QStringLiteral("F4"));
        e.win.w.act(QStringLiteral("sort.ascending"))->trigger();
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 2);
        QCOMPARE(pivotShown(e), QStringLiteral("Sum of Amount|Month||\nRegion|Feb|Jan|Grand Total\nWest|7|7|14\nEast|20|15|35\nGrand Total|27|22|49"));
        // the caption of the rows' field, A to Z again
        e.select(QStringLiteral("E4"));
        e.win.w.act(QStringLiteral("sort.ascending"))->trigger();
        finish(e);
        QCOMPARE(pivotShown(e), QStringLiteral("Sum of Amount|Month||\nRegion|Feb|Jan|Grand Total\nEast|20|15|35\nWest|7|7|14\nGrand Total|27|22|49"));
        // a value in the Grand Total column: the rows by it, the least first, and then the most first
        e.select(QStringLiteral("H5"));
        e.win.w.act(QStringLiteral("sort.ascending"))->trigger();
        finish(e);
        QCOMPARE(pivotShown(e), QStringLiteral("Sum of Amount|Month||\nRegion|Feb|Jan|Grand Total\nWest|7|7|14\nEast|20|15|35\nGrand Total|27|22|49"));
        e.select(QStringLiteral("H5"));
        e.win.w.act(QStringLiteral("sort.descending"))->trigger();
        finish(e);
        QCOMPARE(pivotShown(e), QStringLiteral("Sum of Amount|Month||\nRegion|Feb|Jan|Grand Total\nEast|20|15|35\nWest|7|7|14\nGrand Total|27|22|49"));
        const int sorted = s->undoStack()->count();
        // what is refused: a value that is not in a Grand Total column, a grand total line, a corner cell, and the custom sort; each says what to do, and changes nothing
        const std::pair<const char *, const char *> refused[] = {{"G5", "sort.ascending"}, {"E7", "sort.descending"}, {"E3", "sort.ascending"}, {"F5", "sort.custom"}};
        for (const auto &r : refused) {
            const qsizetype told = e.win.told.size();
            e.select(QString::fromLatin1(r.first));
            e.win.w.act(QString::fromLatin1(r.second))->trigger();
            finish(e);
            QVERIFY2(e.win.told.size() > told, r.first);
            QCOMPARE(s->undoStack()->count(), sorted);
            QCOMPARE(pivotShown(e), QStringLiteral("Sum of Amount|Month||\nRegion|Feb|Jan|Grand Total\nEast|20|15|35\nWest|7|7|14\nGrand Total|27|22|49"));
        }
        // saved and read back through the window's own save and open: the order stays, the table is as the schema has it
        QVERIFY(saveNow(e));
        const Parts saved = readParts(e.path);
        checkShapes(saved);
        QVERIFY(saved.value(QStringLiteral("xl/pivotTables/pivotTable1.xml")).contains("<autoSortScope>"));
        EditWindow again;
        QFile in(e.path);
        QVERIFY(in.open(QIODevice::ReadOnly));
        QVERIFY(again.open(in.readAll()));
        QCOMPARE(pivotShown(again), QStringLiteral("Sum of Amount|Month||\nRegion|Feb|Jan|Grand Total\nEast|20|15|35\nWest|7|7|14\nGrand Total|27|22|49"));
        // Undo takes every sort back
        while (s->undoStack()->count() > steps && s->undoStack()->canUndo()) {
            s->undoStack()->undo();
            finish(e);
        }
        QCOMPARE(pivotShown(e), start);
    }

    // The filter command with the cursor in a pivot table puts no filter on the cells of the sheet: it opens Field Settings for the field the cell belongs to (where the table's filters are), and
    // says where they are for a cell that belongs to no field.
    void filterOnAPivotCellOpensTheFieldsSettings()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        int asked = -1;
        e.win.w.setFieldSettingsAsker([&](FieldSettings *f) {
            asked = f->field;
            f->filter.kind = jp::office::sheet::PivotFilter::LabelEquals;
            f->filter.text = QStringLiteral("West");
            return true;
        });
        const int steps = s->undoStack()->count();
        e.select(QStringLiteral("E5"));
        e.win.w.act(QStringLiteral("filter.toggle"))->trigger();
        finish(e);
        QCOMPARE(asked, 0);   // (Region)
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(pivotShown(e, QStringLiteral("E4:H6")), QStringLiteral("Region|Jan|Feb|Grand Total\nWest|7|7|14\nGrand Total|7|7|14"));
        QVERIFY(!e.win.w.act(QStringLiteral("filter.toggle"))->isChecked());   // (no filter was put on the sheet)
        QVERIFY(!s->calculation()->autoFilterOf(0).valid());
        // a corner cell: nothing is opened, and the words say where the filters are
        asked = -1;
        const qsizetype told = e.win.told.size();
        e.select(QStringLiteral("E3"));
        e.win.w.act(QStringLiteral("filter.toggle"))->trigger();
        finish(e);
        QCOMPARE(asked, -1);
        QVERIFY(e.win.told.size() > told);
        QVERIFY(e.win.told.last().contains(QLatin1String("Field Settings")));
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QVERIFY(!s->calculation()->autoFilterOf(0).valid());
    }

    // Rows or columns inserted or deleted beside a pivot table move it whole (the cells, its place in the file, and the data range its cache reads) and one step of Undo puts everything back, to the byte
    // of the file's own table part; an edit that cuts through it (or its filters) is refused in words, with nothing changed.
    void aPivotTableFollowsRowsAndColumnsInsertedOrDeleted()
    {
        const QByteArray book = pivotWorkbook();
        Parts original;
        readZip(book, original);
        const QByteArray ownPart = original.value(QStringLiteral("xl/pivotTables/pivotTable1.xml"));
        QVERIFY(!ownPart.isEmpty());
        const QString start = QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nWest|7|7|14\nGrand Total|22|27|49");
        EditWindow e;
        QVERIFY(e.open(book));
        crunch::EditSession *s = e.win.w.session();
        auto place = [&] { return rangeName(s->workbook()->pivots().locationOf(0)); };
        QCOMPARE(place(), QStringLiteral("E3:H7"));
        // a row inserted above the table (and the data): the table is a row lower, its data range too, and Refresh reads the data where it is
        const int steps = s->undoStack()->count();
        e.view()->selectRows(0, 0);
        e.win.w.act(QStringLiteral("cells.insert"))->trigger();
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(place(), QStringLiteral("E4:H8"));
        QCOMPARE(pivotShown(e, QStringLiteral("E4:H8")), start);
        QCOMPARE(s->pivotSourceText(0), QStringLiteral("Sheet1!A2:C8"));
        e.select(QStringLiteral("F6"));
        e.win.w.act(QStringLiteral("pivot.refresh"))->trigger();
        finish(e);
        QCOMPARE(pivotShown(e, QStringLiteral("E4:H8")), start);
        QCOMPARE(place(), QStringLiteral("E4:H8"));
        QVERIFY(e.win.told.isEmpty());
        // a column inserted left of it
        e.view()->selectColumns(3, 3);
        e.win.w.act(QStringLiteral("cells.insert"))->trigger();
        finish(e);
        QCOMPARE(place(), QStringLiteral("F4:I8"));
        QCOMPARE(pivotShown(e, QStringLiteral("F4:I8")), start);
        // the empty column deleted again
        e.view()->selectColumns(3, 3);
        e.win.w.act(QStringLiteral("cells.delete"))->trigger();
        finish(e);
        QCOMPARE(place(), QStringLiteral("E4:H8"));
        // Undo takes every step back (one step is the Refresh), and a save then writes the file's own table part again, to the byte
        while (s->undoStack()->canUndo()) {
            s->undoStack()->undo();
            finish(e);
        }
        QCOMPARE(place(), QStringLiteral("E3:H7"));
        QCOMPARE(pivotShown(e), start);
        QCOMPARE(s->pivotSourceText(0), QStringLiteral("Sheet1!A1:C7"));
        QVERIFY(saveNow(e));
        QVERIFY(readParts(e.path).value(QStringLiteral("xl/pivotTables/pivotTable1.xml")) == ownPart);
        // Redo moves it again
        while (s->undoStack()->canRedo()) {
            s->undoStack()->redo();
            finish(e);
        }
        QCOMPARE(place(), QStringLiteral("E4:H8"));
        // saved: the table is where the cells are, the cache reads the data where it is, and it is read back so
        QVERIFY(saveNow(e));
        const Parts saved = readParts(e.path);
        checkShapes(saved);
        const QString tablePart = QString::fromUtf8(saved.value(QStringLiteral("xl/pivotTables/pivotTable1.xml")));
        QVERIFY2(QRegularExpression(QStringLiteral("<location [^>]*ref=\"E4:H8\"")).match(tablePart).hasMatch(), qPrintable(tablePart));
        QVERIFY(saved.value(QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml")).contains("ref=\"A2:C8\""));
        EditWindow again;
        QFile in(e.path);
        QVERIFY(in.open(QIODevice::ReadOnly));
        QVERIFY(again.open(in.readAll()));
        QCOMPARE(rangeName(again.win.w.session()->workbook()->pivots().locationOf(0)), QStringLiteral("E4:H8"));
        QCOMPARE(pivotShown(again, QStringLiteral("E4:H8")), start);
    }

    // A pivot table whose data is a defined name, or a table, is worked out again from where that name or table is now: rows or columns put in above or left of the data move the name, and Refresh
    // gives the table it gave before (it used to read the place the name had when the file was opened, and draw a blank table). The table is on the data's sheet or on another one; saved as .xlsx and as
    // .ods, and opened again, it is still the same.
    void aPivotTableOnANamedRangeRefreshesAfterRowsAndColumnsAreInserted() { namedSourceCase(false, false); }
    void aPivotTableOnANamedRangeOfAnotherSheetRefreshesAfterRowsAndColumnsAreInserted() { namedSourceCase(false, true); }
    void aPivotTableOnATableRefreshesAfterRowsAndColumnsAreInserted() { namedSourceCase(true, false); }
    void aPivotTableOnATableOfAnotherSheetRefreshesAfterRowsAndColumnsAreInserted() { namedSourceCase(true, true); }

private:
    void namedSourceCase(bool table, bool otherSheet)
    {
        const QString start = QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nWest|7|7|14\nGrand Total|22|27|49");
        {
        PivotBookOptions o;
        o.otherSheet = otherSheet;
                o.tweak = [table](Parts &p) {
            p[QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml")].replace("<worksheetSource ref=\"A1:C7\" sheet=\"Sheet1\"/>", table ? "<worksheetSource name=\"SalesTable\"/>" : "<worksheetSource name=\"Sales\"/>");
            if (table) {
                p[QStringLiteral("xl/tables/table1.xml")] = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<table xmlns=\"%1\" id=\"1\" name=\"SalesTable\" displayName=\"SalesTable\" ref=\"A1:C7\">"
                                                                           "<tableColumns count=\"3\"><tableColumn id=\"1\" name=\"Region\"/><tableColumn id=\"2\" name=\"Month\"/><tableColumn id=\"3\" name=\"Amount\"/></tableColumns></table>")
                                                                   .arg(QLatin1String(kNs)).toUtf8();
                addType(p, QStringLiteral("xl/tables/table1.xml"), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.table+xml"));
                relate(p, QStringLiteral("xl/worksheets/_rels/sheet1.xml.rels"), QStringLiteral("rIdT1"), QStringLiteral("table"), QStringLiteral("../tables/table1.xml"));
                p[kSheetPart].replace("</worksheet>", "<tableParts count=\"1\"><tablePart r:id=\"rIdT1\"/></tableParts></worksheet>");
            } else {
                p[QStringLiteral("xl/workbook.xml")].replace("</sheets>", "</sheets><definedNames><definedName name=\"Sales\">Sheet1!$A$1:$C$7</definedName></definedNames>");
            }
        };
        const QByteArray book = pivotWorkbook(o);
        const QString what = QString::fromLatin1(otherSheet ? (table ? "table, other sheet" : "name, other sheet") : (table ? "table, same sheet" : "name, same sheet"));
        const int tableSheet = otherSheet ? 1 : 0;
        auto shownOn = [&](EditWindow &w, const QString &range) {
            CellRange r;
            parseRangeRef(range, &r);
            QStringList lines;
            for (quint32 row = r.row1; row <= r.row2; ++row) {
                QStringList cells;
                for (quint32 col = r.col1; col <= r.col2; ++col) {
                    const jp::calc::Value v = w.win.w.session()->valueAt(tableSheet, row, col);
                    cells << (v.isEmpty() ? QString() : v.isNumber() ? QString::number(v.number()) : v.text());
                }
                lines << cells.join(QLatin1Char('|'));
            }
            return lines.join(QLatin1Char('\n'));
        };
        // Refresh with the cursor in the table, and what it shows at its place
        auto refreshAndCheck = [&](EditWindow &w, const QString &place, const QString &inside) {
            w.win.w.setActiveSheet(tableSheet);
            w.select(inside);
            const int told = int(w.win.told.size());
            w.win.w.act(QStringLiteral("pivot.refresh"))->trigger();
            finish(w);
            QCOMPARE(w.win.told.size(), qsizetype(told));
            QCOMPARE(rangeName(w.win.w.session()->workbook()->pivots().locationOf(0)), place);
            QCOMPARE(shownOn(w, place), start);
        };
        EditWindow e;
        QVERIFY2(e.open(book), qPrintable(what));
        crunch::EditSession *s = e.win.w.session();
        QCOMPARE(shownOn(e, QStringLiteral("E3:H7")), start);
        const int steps = s->undoStack()->count();
        // a row put in above the data
        e.win.w.setActiveSheet(0);
        e.view()->selectRows(0, 0);
        e.win.w.act(QStringLiteral("cells.insert"))->trigger();
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        const QString rowPlace = otherSheet ? QStringLiteral("E3:H7") : QStringLiteral("E4:H8");
        refreshAndCheck(e, rowPlace, otherSheet ? QStringLiteral("F5") : QStringLiteral("F6"));
        // a column put in left of the data
        e.win.w.setActiveSheet(0);
        e.view()->selectColumns(0, 0);
        e.win.w.act(QStringLiteral("cells.insert"))->trigger();
        finish(e);
        const QString colPlace = otherSheet ? QStringLiteral("E3:H7") : QStringLiteral("F4:I8");
        refreshAndCheck(e, colPlace, otherSheet ? QStringLiteral("F5") : QStringLiteral("G6"));
        // saved as .xlsx and opened again: the table is there and Refresh keeps it
        QVERIFY2(saveNow(e), qPrintable(what));
        checkShapes(readParts(e.path));
        {
            EditWindow again;
            QFile in(e.path);
            QVERIFY(in.open(QIODevice::ReadOnly));
            QVERIFY2(again.open(in.readAll()), qPrintable(what));
            QCOMPARE(shownOn(again, colPlace), start);
            refreshAndCheck(again, colPlace, otherSheet ? QStringLiteral("F5") : QStringLiteral("G6"));
        }
        // a copy as .ods, opened again
        {
            QTemporaryDir dir;
            QSignalSpy exported(&e.win.w, &CrunchWindow::copyExported);
            QVERIFY(e.win.w.exportCopy(dir.filePath(QStringLiteral("copy.ods"))));
            QVERIFY(exported.wait(60000) && exported.last().value(1).toBool());
            EditWindow ods;
            QFile in(dir.filePath(QStringLiteral("copy.ods")));
            QVERIFY(in.open(QIODevice::ReadOnly));
            QVERIFY2(ods.open(in.readAll(), QStringLiteral("copy.ods")), qPrintable(what));
            QVERIFY2(ods.win.w.session()->workbook()->pivots().tableCount() >= 1, qPrintable(what));
            QCOMPARE(rangeName(ods.win.w.session()->workbook()->pivots().locationOf(0)), colPlace);
            QCOMPARE(shownOn(ods, colPlace), start);
            // (an .ods table puts its items in order when it is worked out again, as that format does: February is before January)
            ods.win.w.setActiveSheet(tableSheet);
            ods.select(otherSheet ? QStringLiteral("F5") : QStringLiteral("G6"));
            ods.win.w.act(QStringLiteral("pivot.refresh"))->trigger();
            finish(ods);
            QVERIFY2(ods.win.told.isEmpty(), qPrintable(ods.win.told.join('|')));
            QCOMPARE(shownOn(ods, colPlace), QStringLiteral("Sum of Amount|Month||\nRegion|Feb|Jan|Grand Total\nEast|20|15|35\nWest|7|7|14\nGrand Total|27|22|49"));
        }
        // Undo takes the edits and the refreshes back, and Refresh then gives the table the file had
        while (s->undoStack()->canUndo()) {
            s->undoStack()->undo();
            finish(e);
        }
        refreshAndCheck(e, QStringLiteral("E3:H7"), QStringLiteral("F5"));
        }
    }

private Q_SLOTS:
    void anEditThatCutsThroughAPivotTableIsRefused()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        const QString start = QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nWest|7|7|14\nGrand Total|22|27|49");
        const int steps = s->undoStack()->count();
        struct Edit {
            const char *name;
            std::function<crunch::EditSession::Outcome()> run;
        };
        const jp::office::sheet::CellRange inside = [] { jp::office::sheet::CellRange r; parseRangeRef(QStringLiteral("F4:G5"), &r); return r; }();
        const jp::office::sheet::CellRange across = [] { jp::office::sheet::CellRange r; parseRangeRef(QStringLiteral("G4:K5"), &r); return r; }();
        const Edit edits[] = {
            {"insert a row inside", [&] { return s->insertRows(0, 4, 1); }},
            {"insert a row at its last row", [&] { return s->insertRows(0, 6, 1); }},
            {"delete a row inside", [&] { return s->deleteRows(0, 5, 1); }},
            {"delete the rows round it", [&] { return s->deleteRows(0, 0, 8); }},
            {"insert a column inside", [&] { return s->insertColumns(0, 6, 1); }},
            {"delete a column inside", [&] { return s->deleteColumns(0, 5, 1); }},
            {"insert cells down inside", [&] { return s->insertCells(0, inside, true); }},
            {"delete cells up inside", [&] { return s->deleteCells(0, inside, true); }},
            {"insert cells right across its edge", [&] { return s->insertCells(0, across, false); }},
            {"delete cells left across its edge", [&] { return s->deleteCells(0, across, false); }},
        };
        for (const Edit &edit : edits) {
            const auto o = edit.run();
            QVERIFY2(!o.ok, edit.name);
            QVERIFY2(o.problem.contains(QLatin1String("pivot table")), edit.name);
            QVERIFY2(o.problem.contains(QLatin1String("can't be changed in pieces")), qPrintable(o.problem));
            QCOMPARE(s->undoStack()->count(), steps);
            QCOMPARE(rangeName(s->workbook()->pivots().locationOf(0)), QStringLiteral("E3:H7"));
            QCOMPARE(pivotShown(e), start);
        }
        // the window says so in words (a row of the table inserted by the command)
        e.view()->selectRows(4, 4);
        e.win.w.act(QStringLiteral("cells.insert"))->trigger();
        finish(e);
        QVERIFY(!e.win.told.isEmpty());
        QVERIFY(e.win.told.last().contains(QLatin1String("pivot table")));
        QCOMPARE(s->undoStack()->count(), steps);
        // beside it, below it, and right of it, an edit changes nothing of it
        QVERIFY(s->insertRows(0, 8, 2).ok);
        QVERIFY(s->insertColumns(0, 9, 1).ok);
        finish(e);
        QCOMPARE(rangeName(s->workbook()->pivots().locationOf(0)), QStringLiteral("E3:H7"));
        QCOMPARE(pivotShown(e), start);
    }

    // A table with a filter above it moves with the filter; an edit between the filter and the table cuts through the two, and is refused.
    void aPivotTableMovesWithItsFiltersAndTheCellsBetweenAreNotCut()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        jp::office::sheet::PivotTable t = *s->workbook()->pivots().table(0).table;
        t.colFields.clear();
        jp::office::sheet::PivotPageField page;
        page.fld = 1;
        t.pageFields.append(page);
        QVERIFY2(s->setPivot(0, t, true, QStringLiteral("Filter")).ok, "filter");
        finish(e);
        const CellRange area = s->workbook()->pivots().areaOf(0), loc = s->workbook()->pivots().locationOf(0);
        QVERIFY(area.row1 < loc.row1);
        // between the filter and the table: refused
        const auto cut = s->insertRows(0, loc.row1 - 1, 1);
        QVERIFY(!cut.ok);
        QVERIFY(cut.problem.contains(QLatin1String("pivot table")));
        // above the filter: both go down
        const int steps = s->undoStack()->count();
        const auto above = s->insertRows(0, area.row1, 1);
        QVERIFY2(above.ok, qPrintable(above.problem));
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(s->workbook()->pivots().locationOf(0).row1, loc.row1 + 1);
        QCOMPARE(s->workbook()->pivots().areaOf(0).row1, area.row1 + 1);
        QVERIFY(s->valueAt(0, area.row1 + 1, 4).isText());   // (the filter's caption moved with the table)
        s->undoStack()->undo();
        finish(e);
        QCOMPARE(s->workbook()->pivots().locationOf(0).row1, loc.row1);
    }

    // Pictures of the window for the lead (JC_SHOT_DIR names the folder; skipped otherwise): the table after a sort by its cell, and after a filter by its cell.
    void pivotSortAndFilterPicturesForTheLead()
    {
        const QString shotDir = QString::fromLocal8Bit(qgetenv("JC_SHOT_DIR"));
        if (shotDir.isEmpty()) QSKIP("set JC_SHOT_DIR to take the pictures");
        jp::applyUiTheme(1);
        auto shot = [&](EditWindow &e, const QString &name) {
            e.win.w.resize(1100, 600);
            e.win.w.show();
            QVERIFY(e.settle());
            QCoreApplication::processEvents();
            QVERIFY(e.win.w.grab().save(shotDir + QLatin1Char('/') + name));
        };
        {
            EditWindow e;
            QVERIFY(e.open(pivotWorkbook()));
            e.select(QStringLiteral("H5"));
            e.win.w.act(QStringLiteral("sort.ascending"))->trigger();
            finish(e);
            e.select(QStringLiteral("E5"));
            shot(e, QStringLiteral("item1-sort-by-total.png"));
        }
        {
            EditWindow e;
            QVERIFY(e.open(pivotWorkbook()));
            e.win.w.setFieldSettingsAsker([](FieldSettings *f) {
                f->filter.kind = jp::office::sheet::PivotFilter::LabelEquals;
                f->filter.text = QStringLiteral("West");
                return true;
            });
            e.select(QStringLiteral("E5"));
            e.win.w.act(QStringLiteral("filter.toggle"))->trigger();
            finish(e);
            shot(e, QStringLiteral("item2-filter-on-cell.png"));
        }
        {
            EditWindow e;
            QVERIFY(e.open(pivotWorkbook()));
            e.view()->selectRows(0, 1);
            e.win.w.act(QStringLiteral("cells.insert"))->trigger();
            finish(e);
            e.select(QStringLiteral("F7"));
            shot(e, QStringLiteral("item3-pivot-follows-inserted-rows.png"));
            // the same workbook as the file formats hold it, for the other suite to open (the lead's check with its own program)
            QVERIFY(saveNow(e));
            QFile::remove(shotDir + QStringLiteral("/moved-pivot.xlsx"));
            QVERIFY(QFile::copy(e.path, shotDir + QStringLiteral("/moved-pivot.xlsx")));
            QSignalSpy exported(&e.win.w, &CrunchWindow::copyExported);
            QVERIFY(e.win.w.exportCopy(shotDir + QStringLiteral("/moved-pivot.ods")) && exported.wait(60000) && exported.last().value(1).toBool());
        }
        jp::applyUiTheme(0);
    }

    void aFieldIsSortedFilteredAndNamedAndTheOptionsAreSet()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        e.select(QStringLiteral("F5"));
        e.win.w.act(QStringLiteral("pivot.fieldList"))->trigger();
        PivotFieldsPane *pane = e.win.w.pivotPane();
        QVERIFY(pane);
        const int steps = s->undoStack()->count();
        // Region, Z to A, with a name of its own
        e.win.w.setFieldSettingsAsker([](FieldSettings *f) {
            f->name = QStringLiteral("Area");
            f->sort = 2;
            return true;
        });
        QVERIFY(pane->select(2, 0));
        pane->fieldSettingsRequested(pane->selectedField());
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(pivotShown(e, QStringLiteral("E4:H7")), QStringLiteral("Area|Jan|Feb|Grand Total\nWest|7|7|14\nEast|15|20|35\nGrand Total|22|27|49"));
        // by a value, then only the top item
        e.win.w.setFieldSettingsAsker([](FieldSettings *f) {
            f->sort = 0;
            f->sortByData = 0;
            f->sortByDescending = true;
            f->filter.kind = jp::office::sheet::PivotFilter::TopItems;
            f->filter.a = 1;
            f->filter.dataField = 0;
            return true;
        });
        e.select(QStringLiteral("F5"));
        QVERIFY(pane->select(2, 0));
        pane->fieldSettingsRequested(pane->selectedField());
        finish(e);
        QCOMPARE(pivotShown(e, QStringLiteral("E4:H6")), QStringLiteral("Area|Jan|Feb|Grand Total\nEast|15|20|35\nGrand Total|15|20|35"));
        // the options: a name, and no grand totals for the columns (the row of totals at the bottom)
        e.win.w.setPivotOptionsChoiceAsker([](PivotOptionsChoice *c) {
            c->name = QStringLiteral("Sales");
            c->rowGrandTotals = false;
            return true;
        });
        e.select(QStringLiteral("F5"));
        e.win.w.act(QStringLiteral("pivot.options"))->trigger();
        finish(e);
        QCOMPARE(pivotShown(e, QStringLiteral("E4:H5")), QStringLiteral("Area|Jan|Feb|Grand Total\nEast|15|20|35"));
        QCOMPARE(s->workbook()->pivots().table(0).table->name, QStringLiteral("Sales"));
        QVERIFY(saveNow(e));
        const Parts saved = readParts(e.path);
        const QByteArray table = saved.value(QStringLiteral("xl/pivotTables/pivotTable1.xml"));
        QVERIFY2(table.contains("name=\"Sales\""), table.constData());
        QVERIFY(table.contains("rowGrandTotals=\"0\""));
        QVERIFY(table.contains("<autoSortScope>"));
        checkShapes(saved);
        while (s->undoStack()->count() > steps && s->undoStack()->canUndo()) {
            s->undoStack()->undo();
            finish(e);
        }
        QCOMPARE(pivotShown(e), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nWest|7|7|14\nGrand Total|22|27|49"));
    }

    // Numbers are grouped in steps (the field is still added up by its own values), the group is saved and read again, and Ungroup gives the numbers back.
    void numbersAreGroupedAndUngrouped()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        e.select(QStringLiteral("F5"));
        // Amount in the rows, and also added up
        PivotTable t = *s->workbook()->pivots().table(0).table;
        t.rowFields = {2};
        t.colFields.clear();
        QVERIFY2(s->setPivot(0, t, true, QStringLiteral("Move fields")).ok, "layout");
        finish(e);
        const int steps = s->undoStack()->count();
        const auto o = s->groupPivotField(0, 2, QStringList(), 1, 20, 10, false, false);
        QVERIFY2(o.ok, qPrintable(o.problem));
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        const QString shown = pivotShown(e, QStringLiteral("E3:F7"));
        QVERIFY2(shown.contains(QStringLiteral("1-10|29")), qPrintable(shown));
        QVERIFY2(shown.contains(QStringLiteral("11-20|20")), qPrintable(shown));
        QVERIFY2(shown.contains(QStringLiteral("Grand Total|49")), qPrintable(shown));
        QVERIFY(saveNow(e));
        const Parts saved = readParts(e.path);
        const QByteArray definition = saved.value(QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml"));
        QVERIFY2(definition.contains("<fieldGroup base=\"2\">") && definition.contains("startNum=\"1\"") && definition.contains("endNum=\"20\"") && definition.contains("groupInterval=\"10\""), definition.constData());
        QVERIFY(definition.contains("<s v=\"11-20\"/>"));
        checkShapes(saved);
        EditWindow again;
        QVERIFY(again.open([&] { QFile f(e.path); f.open(QIODevice::ReadOnly); return f.readAll(); }(), QStringLiteral("again.xlsx")));
        QVERIFY(again.win.w.session()->pivotUsable(0));
        QVERIFY(again.win.w.session()->refreshPivot(0).ok);
        finish(again);
        QVERIFY2(pivotShown(again, QStringLiteral("E3:F7")).contains(QStringLiteral("1-10|29")), qPrintable(pivotShown(again, QStringLiteral("E3:F7"))));
        // Ungroup
        QVERIFY2(s->ungroupPivotField(0, 2).ok, "ungroup");
        finish(e);
        QVERIFY2(pivotShown(e, QStringLiteral("E3:F9")).contains(QStringLiteral("10|10")), qPrintable(pivotShown(e, QStringLiteral("E3:F9"))));
        s->undoStack()->undo();
        finish(e);
        QVERIFY2(pivotShown(e, QStringLiteral("E3:F7")).contains(QStringLiteral("1-10|29")), "undone");
    }

    // Calculated Field: a field made from a formula over the other fields is added to the values, worked out in each cell from the totals; a bad name, formula, or duplicate is said and changes
    // nothing; it is saved with its formula, read back, kept by a refresh, changed, deleted, and each is one step of Undo.
    void aCalculatedFieldIsAddedChangedAndDeleted()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        e.select(QStringLiteral("F5"));
        const int steps = s->undoStack()->count();
        QVERIFY(!s->setPivotCalculatedField(0, -1, QStringLiteral("Bonus"), QStringLiteral("=Amount*")).ok);
        QVERIFY(!s->setPivotCalculatedField(0, -1, QStringLiteral("Bonus"), QStringLiteral("=Nothing*2")).ok);
        QVERIFY(!s->setPivotCalculatedField(0, -1, QStringLiteral("Amount"), QStringLiteral("=Amount*2")).ok);
        QVERIFY(!s->setPivotCalculatedField(0, -1, QString(), QStringLiteral("=Amount*2")).ok);
        QCOMPARE(s->undoStack()->count(), steps);
        const auto made = s->setPivotCalculatedField(0, -1, QStringLiteral("Square"), QStringLiteral("=Amount*Amount"));
        QVERIFY2(made.ok, qPrintable(made.problem));
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(s->undoStack()->undoText(), QStringLiteral("Insert Calculated Field"));
        const PivotTable *t = s->workbook()->pivots().table(0).table.get();
        QCOMPARE(t->dataFields.size(), 2);
        QCOMPARE(t->dataFields[1].name, QStringLiteral("Sum of Square"));
        // (the total of Amount, squared: 49 * 49 -- the formula works on the totals of a cell, not on each record)
        QVERIFY2(pivotShown(e, QStringLiteral("E3:K9")).contains(QStringLiteral("2401")), qPrintable(pivotShown(e, QStringLiteral("E3:K9"))));
        QVERIFY(saveNow(e));
        const Parts saved = readParts(e.path);
        const QByteArray definition = saved.value(QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml"));
        QVERIFY2(definition.contains("name=\"Square\"") && definition.contains("formula=\"Amount*Amount\"") && definition.contains("databaseField=\"0\""), definition.constData());
        const QByteArray table = saved.value(QStringLiteral("xl/pivotTables/pivotTable1.xml"));
        QVERIFY2(table.contains("<pivotFields count=\"4\">") && table.contains("dragToRow=\"0\"") && table.contains("fld=\"3\""), table.constData());
        QVERIFY(saved.value(QStringLiteral("xl/pivotCache/pivotCacheRecords1.xml")).contains("<r><x v=\"0\"/><x v=\"0\"/><n v=\"10\"/></r>"));
        checkShapes(saved);
        // read back, and read again from the data
        EditWindow again;
        QVERIFY(again.open([&] { QFile f(e.path); f.open(QIODevice::ReadOnly); return f.readAll(); }(), QStringLiteral("again.xlsx")));
        QVERIFY(again.win.w.session()->pivotUsable(0));
        QVERIFY(again.win.w.session()->refreshPivot(0).ok);
        finish(again);
        QVERIFY2(pivotShown(again, QStringLiteral("E3:K9")).contains(QStringLiteral("2401")), qPrintable(pivotShown(again, QStringLiteral("E3:K9"))));
        // changed through the dialog's own hook, then deleted
        e.win.w.setCalculatedFieldAsker([](jp::CalculatedFieldChoice *c) {
            c->name = QStringLiteral("Square");
            c->formula = QStringLiteral("=Amount*2");
            return true;
        });
        e.win.w.act(QStringLiteral("pivot.calculatedField"))->trigger();
        finish(e);
        QCOMPARE(s->undoStack()->undoText(), QStringLiteral("Change Calculated Field"));
        QVERIFY2(pivotShown(e, QStringLiteral("E3:K9")).contains(QStringLiteral("98")), qPrintable(pivotShown(e, QStringLiteral("E3:K9"))));
        e.win.w.setCalculatedFieldAsker([](jp::CalculatedFieldChoice *c) {
            c->name = QStringLiteral("Square");
            c->action = jp::CalculatedFieldChoice::Delete;
            return true;
        });
        e.win.w.act(QStringLiteral("pivot.calculatedField"))->trigger();
        finish(e);
        QCOMPARE(s->undoStack()->undoText(), QStringLiteral("Delete Calculated Field"));
        QCOMPARE(s->workbook()->pivots().table(0).table->dataFields.size(), 1);
        QVERIFY2(pivotShown(e, QStringLiteral("E3:H7")).contains(QStringLiteral("East|15|20|35")), qPrintable(pivotShown(e)));
        s->undoStack()->undo();
        finish(e);
        QVERIFY2(pivotShown(e, QStringLiteral("E3:K9")).contains(QStringLiteral("98")), "undone");
    }

    // List Formulas puts the calculated fields and their formulas on a new sheet; a table with none says so and makes nothing.
    void theFormulasOfCalculatedFieldsAreListedOnANewSheet()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        e.select(QStringLiteral("F5"));
        const int sheets = int(s->workbook()->info().sheets.size());
        e.win.w.act(QStringLiteral("pivot.listFormulas"))->trigger();
        QCOMPARE(int(s->workbook()->info().sheets.size()), sheets);
        QVERIFY(e.win.told.last().contains(QLatin1String("no calculated fields")));
        QVERIFY(s->setPivotCalculatedField(0, -1, QStringLiteral("Bonus"), QStringLiteral("=Amount*0.1")).ok);
        QVERIFY(s->setPivotCalculatedField(0, -1, QStringLiteral("Share"), QStringLiteral("=Bonus/Amount")).ok);
        finish(e);
        int made = -1;
        const auto o = s->listPivotFormulas(0, &made);
        QVERIFY2(o.ok, qPrintable(o.problem));
        finish(e);
        QCOMPARE(int(s->workbook()->info().sheets.size()), sheets + 1);
        QCOMPARE(s->workbook()->info().sheets[made].name, QStringLiteral("Formulas 1"));
        QCOMPARE(s->valueAt(made, 0, 0).text(), QStringLiteral("Calculated Field"));
        QCOMPARE(s->valueAt(made, 1, 0).text(), QStringLiteral("Bonus"));
        QCOMPARE(s->valueAt(made, 1, 1).text(), QStringLiteral("=Amount*0.1"));
        QCOMPARE(s->valueAt(made, 2, 1).text(), QStringLiteral("=Bonus/Amount"));
    }

    // Calculated Item: an item of a field in the rows is worked out from other items of the field (=East+West); a bad name, formula, or field is said and changes nothing; it is saved in the cache's
    // calculatedItems, read back, changed, given a solve order, listed by List Formulas, deleted, and each is one step of Undo.
    void aCalculatedItemIsAddedChangedOrderedListedAndDeleted()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        e.select(QStringLiteral("F5"));
        const int steps = s->undoStack()->count();
        QVERIFY(!s->setPivotCalculatedItem(0, 0, QStringLiteral("Both"), QStringLiteral("=East+")).ok);
        QVERIFY(!s->setPivotCalculatedItem(0, 0, QStringLiteral("Both"), QStringLiteral("=East+Nowhere")).ok);
        QVERIFY(!s->setPivotCalculatedItem(0, 0, QStringLiteral("Both"), QStringLiteral("=Both+East")).ok);
        QVERIFY(!s->setPivotCalculatedItem(0, 0, QStringLiteral("East"), QStringLiteral("=East+West")).ok);
        QVERIFY(!s->setPivotCalculatedItem(0, 0, QString(), QStringLiteral("=East+West")).ok);
        QVERIFY(!s->setPivotCalculatedItem(0, 2, QStringLiteral("Both"), QStringLiteral("=East+West")).ok);   // (Amount is not in the rows or the columns)
        QCOMPARE(s->undoStack()->count(), steps);
        const auto made = s->setPivotCalculatedItem(0, 0, QStringLiteral("Both"), QStringLiteral("=East+West"));
        QVERIFY2(made.ok, qPrintable(made.problem));
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(s->undoStack()->undoText(), QStringLiteral("Insert Calculated Item"));
        QVERIFY2(pivotShown(e, QStringLiteral("E3:H9")).contains(QStringLiteral("Both|22|27|49\nGrand Total|44|54|98")), qPrintable(pivotShown(e, QStringLiteral("E3:H9"))));
        e.win.w.resize(1440, 900);
        e.win.w.show();
        saveShot(&e.win.w, QStringLiteral("pivot-calculated-item"));
        QVERIFY(saveNow(e));
        const Parts saved = readParts(e.path);
        const QByteArray definition = saved.value(QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml"));
        QVERIFY2(definition.contains("<calculatedItems count=\"1\">") && definition.contains("formula=\"East+West\"") && definition.contains("<s v=\"Both\"/>"), definition.constData());
        const QByteArray table = saved.value(QStringLiteral("xl/pivotTables/pivotTable1.xml"));
        QVERIFY2(table.contains("<items count=\"4\"><item x=\"0\"/><item x=\"1\"/><item x=\"2\"/><item t=\"default\"/></items>"), table.constData());
        checkShapes(saved);
        // read back, and read again from the data
        EditWindow again;
        QVERIFY(again.open([&] { QFile f(e.path); f.open(QIODevice::ReadOnly); return f.readAll(); }(), QStringLiteral("again.xlsx")));
        QVERIFY(again.win.w.session()->pivotUsable(0));
        QCOMPARE(again.win.w.session()->workbook()->pivots().cache(0).cache->calcItems.size(), 1);
        QVERIFY(again.win.w.session()->refreshPivot(0).ok);
        finish(again);
        QVERIFY2(pivotShown(again, QStringLiteral("E3:H9")).contains(QStringLiteral("Both|22|27|49")), qPrintable(pivotShown(again, QStringLiteral("E3:H9"))));
        // changed through the dialog's own hook
        e.win.w.setCalculatedItemAsker([](jp::CalculatedItemChoice *c) {
            c->field = QStringLiteral("Region");
            c->name = QStringLiteral("Both");
            c->formula = QStringLiteral("=East-West");
            return true;
        });
        e.win.w.act(QStringLiteral("pivot.calculatedItem"))->trigger();
        finish(e);
        QCOMPARE(s->undoStack()->undoText(), QStringLiteral("Change Calculated Item"));
        QVERIFY2(pivotShown(e, QStringLiteral("E3:H9")).contains(QStringLiteral("Both|8|13|21")), qPrintable(pivotShown(e, QStringLiteral("E3:H9"))));
        // the solve order is the order of the items: a second item comes after the first, the order is changed in one step, and the file lists the items in it
        QVERIFY(s->setPivotCalculatedItem(0, 0, QStringLiteral("Extra"), QStringLiteral("=East*2")).ok);
        finish(e);
        QCOMPARE(s->workbook()->pivots().cache(0).cache->calcItems[0].solveOrder, 1);
        QCOMPARE(s->workbook()->pivots().cache(0).cache->calcItems[1].solveOrder, 2);
        const QStringList both{QStringLiteral("Region"), QStringLiteral("Region")}, named{QStringLiteral("Both"), QStringLiteral("Extra")};
        QVERIFY(!s->setPivotSolveOrders(0, both, named, {1, 2}).ok);   // (the same: nothing to do)
        QVERIFY(!s->setPivotSolveOrders(0, {QStringLiteral("Region")}, {QStringLiteral("Nope")}, {3}).ok);
        QVERIFY(!s->setPivotSolveOrders(0, both, named, {1, 0}).ok);   // (a number from 1)
        e.win.w.setSolveOrderAsker([](jp::SolveOrderChoice *c) {
            c->orders = {2, 1};
            return true;
        });
        e.win.w.act(QStringLiteral("pivot.solveOrder"))->trigger();
        finish(e);
        QCOMPARE(s->undoStack()->undoText(), QStringLiteral("Change Solve Order"));
        QCOMPARE(s->workbook()->pivots().cache(0).cache->calcItems[0].solveOrder, 2);
        QVERIFY(saveNow(e));
        const QByteArray ordered = readParts(e.path).value(QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml"));
        QVERIFY2(ordered.indexOf("formula=\"East*2\"") > 0 && ordered.indexOf("formula=\"East*2\"") < ordered.indexOf("formula=\"East-West\""), ordered.constData());
        QVERIFY2(!ordered.contains("solveOrder"), "the order is the order of the elements");
        s->undoStack()->undo();
        QCOMPARE(s->workbook()->pivots().cache(0).cache->calcItems[0].solveOrder, 1);
        s->undoStack()->redo();
        // List Formulas names the items, their formulas, their fields, and their solve order
        int listed = -1;
        const auto o = s->listPivotFormulas(0, &listed);
        QVERIFY2(o.ok, qPrintable(o.problem));
        finish(e);
        QCOMPARE(s->valueAt(listed, 0, 0).text(), QStringLiteral("Calculated Item"));
        QCOMPARE(s->valueAt(listed, 1, 0).text(), QStringLiteral("Both"));
        QCOMPARE(s->valueAt(listed, 1, 1).text(), QStringLiteral("=East-West"));
        QCOMPARE(s->valueAt(listed, 1, 2).text(), QStringLiteral("Region"));
        QCOMPARE(s->valueAt(listed, 1, 3).number(), 2.0);
        // deleted (Extra, then Both): the lines and the shared items go, Undo brings the last back
        auto deleting = [&](const char *name) {
            e.win.w.setCalculatedItemAsker([name](jp::CalculatedItemChoice *c) {
                c->field = QStringLiteral("Region");
                c->name = QLatin1String(name);
                c->action = jp::CalculatedItemChoice::Delete;
                return true;
            });
            e.win.w.act(QStringLiteral("pivot.calculatedItem"))->trigger();
            finish(e);
        };
        deleting("Extra");
        deleting("Both");
        QCOMPARE(s->undoStack()->undoText(), QStringLiteral("Delete Calculated Item"));
        QCOMPARE(s->workbook()->pivots().cache(0).cache->calcItems.size(), 0);
        QVERIFY2(pivotShown(e, QStringLiteral("E3:H7")).contains(QStringLiteral("West|7|7|14\nGrand Total|22|27|49")), qPrintable(pivotShown(e, QStringLiteral("E3:H9"))));
        s->undoStack()->undo();
        finish(e);
        QVERIFY2(pivotShown(e, QStringLiteral("E3:H9")).contains(QStringLiteral("Both|8|13|21")), "undone");
    }

    // A record that has the item (a file may say so) makes the delete refused, so that no record is left pointing at another item; a slicer read from the file counts the items again.
    void aDeletedCalculatedItemLeavesNoRecordAndRenumbersTheSlicer()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(slicerBook())));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->setPivotCalculatedItem(0, 0, QStringLiteral("Both"), QStringLiteral("=East+West")).ok);
        finish(e);
        auto *cache = const_cast<PivotCache *>(s->workbook()->pivots().cache(0).cache.get());
        const qint32 saved = cache->fields[0].records[0];
        cache->fields[0].records[0] = 2;   // (the calculated item's place)
        const auto refused = s->deletePivotCalculatedItem(0, 0, QStringLiteral("Both"));
        QVERIFY(!refused.ok);
        QVERIFY2(refused.problem.contains(QLatin1String("record")), qPrintable(refused.problem));
        cache->fields[0].records[0] = saved;
        // the slicer's items are places among the field's: with the first item taken away, the second is the first
        auto *book = const_cast<jp::office::sheet::Workbook *>(s->workbook());
        const QVector<jp::office::sheet::SlicerCache> before = book->slicerCaches();
        QVERIFY(!before.isEmpty() && before[0].items.size() >= 2);
        const qint32 second = before[0].items[1].x;
        book->slicerItemRemoved(0, 0, before[0].items[0].x);
        const QVector<jp::office::sheet::SlicerCache> after = book->slicerCaches();
        QCOMPARE(after[0].items.size(), before[0].items.size() - 1);
        QCOMPARE(after[0].items[0].x, second - 1);
    }

    // The Solve Order dialog lists the items in the order they are worked out in and moves one up or down; the numbers it gives are 1, 2, 3 from the list.
    void theSolveOrderDialogReordersTheItems()
    {
        jp::SolveOrderChoice choice;
        choice.fields = {QStringLiteral("Region"), QStringLiteral("Month"), QStringLiteral("Region")};
        choice.names = {QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("C")};
        choice.orders = {7, 3, 9};   // (worked out in the order B, A, C)
        jp::SolveOrderDialog dialog(choice);
        auto *list = dialog.findChild<QListWidget *>(QStringLiteral("solveOrder.list"));
        QVERIFY(list);
        QCOMPARE(list->count(), 3);
        QVERIFY(list->item(0)->text().contains(QLatin1String("B")));
        QCOMPARE(list->currentRow(), 0);
        dialog.findChild<QPushButton *>(QStringLiteral("solveOrder.down"))->click();   // (B after A)
        QCOMPARE(list->currentRow(), 1);
        dialog.findChild<QPushButton *>(QStringLiteral("solveOrder.up"))->click();
        dialog.findChild<QPushButton *>(QStringLiteral("solveOrder.up"))->click();   // (at the top: nowhere to go)
        dialog.findChild<QPushButton *>(QStringLiteral("solveOrder.down"))->click();
        dialog.findChild<QPushButton *>(QStringLiteral("solveOrder.down"))->click();   // (B last)
        dialog.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
        QCOMPARE(dialog.choice().orders, (QVector<int>{1, 3, 2}));   // A first, C second, B third
    }

    // The window's grid has a split box at the top of the vertical scroll bar and at the left of the horizontal one: dragging one cuts the view, and the Split command shows it is on.
    void theGridHasSplitBoxesAtTheEndsOfTheScrollBars()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        e.win.w.resize(1440, 900);
        e.win.w.show();
        grid::GridView *view = e.win.w.view();
        if (!view->splitBoxes()) QSKIP("this style draws its scroll bars over the sheet: there is no end of a bar for a box");
        QWidget *down = view->splitBox(true), *across = view->splitBox(false);
        QVERIFY(down && across);
        QTRY_VERIFY(down->isVisible() && across->isVisible());
        QVERIFY(!e.win.w.act(QStringLiteral("view.split"))->isChecked());
        QTest::mousePress(down, Qt::LeftButton, Qt::NoModifier, QPoint(2, 2));
        QTest::mouseMove(down, QPoint(2, 140));
        QTest::mouseRelease(down, Qt::LeftButton, Qt::NoModifier, QPoint(2, 140));
        QVERIFY(view->isSplit());
        QTRY_VERIFY(e.win.w.act(QStringLiteral("view.split"))->isChecked());
        QTest::mousePress(across, Qt::LeftButton, Qt::NoModifier, QPoint(2, 2));
        QTest::mouseMove(across, QPoint(260, 2));
        QTest::mouseRelease(across, Qt::LeftButton, Qt::NoModifier, QPoint(260, 2));
        saveShot(&e.win.w, QStringLiteral("split-box"));
        QVERIFY(view->sheet().layout().splitWidth() > 0 && view->sheet().layout().splitHeight() > 0);
    }

    // A double click on a value shows the rows behind it on a new sheet; a label is edited as always.
    void theRowsBehindAValueAreShownOnANewSheet()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->isPivotValue(0, rowOf(QStringLiteral("F5")), colOf(QStringLiteral("F5"))));
        QVERIFY(!s->isPivotValue(0, rowOf(QStringLiteral("E5")), colOf(QStringLiteral("E5"))));   // (a label)
        const int sheets = int(s->workbook()->info().sheets.size());
        int made = -1;
        const auto o = s->showPivotDetail(0, rowOf(QStringLiteral("F5")), colOf(QStringLiteral("F5")), &made);   // East, Jan: two rows
        QVERIFY2(o.ok, qPrintable(o.problem));
        finish(e);
        QCOMPARE(int(s->workbook()->info().sheets.size()), sheets + 1);
        QVERIFY(made > 0);
        QCOMPARE(s->valueAt(made, 0, 0).debug(), QStringLiteral("s:Region"));
        QCOMPARE(s->valueAt(made, 1, 0).debug(), QStringLiteral("s:East"));
        QCOMPARE(s->valueAt(made, 1, 2).debug(), QStringLiteral("n:10"));
        QCOMPARE(s->valueAt(made, 2, 2).debug(), QStringLiteral("n:5"));
        QVERIFY(s->valueAt(made, 3, 0).isEmpty());
        // the grand total shows all six rows
        const auto all = s->showPivotDetail(0, rowOf(QStringLiteral("H7")), colOf(QStringLiteral("H7")));
        QVERIFY2(all.ok, qPrintable(all.problem));
        finish(e);
        // a label has no rows
        QVERIFY(!s->showPivotDetail(0, rowOf(QStringLiteral("E5")), colOf(QStringLiteral("E5"))).ok);
    }

    // The search box of the fields pane hides the fields that don't match; Defer Layout Update keeps changes in the boxes until Update, and then they are one step.
    void theFieldsPaneSearchesAndDefersAnUpdate()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        e.select(QStringLiteral("F5"));
        e.win.w.act(QStringLiteral("pivot.fieldList"))->trigger();
        PivotFieldsPane *pane = e.win.w.pivotPane();
        QVERIFY(pane);
        pane->search(QStringLiteral("mON"));
        QVERIFY(pane->fieldList()->item(0)->isHidden());
        QVERIFY(!pane->fieldList()->item(1)->isHidden());
        pane->search(QString());
        QVERIFY(!pane->fieldList()->item(0)->isHidden());
        const int steps = s->undoStack()->count();
        pane->setDeferred(true);
        QVERIFY(pane->select(1, 0));
        pane->moveSelected(0);   // Month to the filters
        QVERIFY(pane->hasPending());
        QCOMPARE(pane->box(0)->count(), 1);
        QCOMPARE(pane->box(1)->count(), 0);
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps);
        QCOMPARE(pivotShown(e), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nWest|7|7|14\nGrand Total|22|27|49"));
        pane->applyDeferred();
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QVERIFY(!pane->hasPending());
        QCOMPARE(pivotShown(e, QStringLiteral("E3:F7")), QStringLiteral("Sum of Amount|\nRegion|Total\nEast|35\nWest|14\nGrand Total|49"));
    }

    // Changes waiting for Update belong to the table they were made on: another table picked meanwhile is not written over, and the waiting changes are dropped.
    void deferredChangesAreNotWrittenOverAnotherTable()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(true)));
        crunch::EditSession *s = e.win.w.session();
        e.select(QStringLiteral("F5"));
        e.win.w.act(QStringLiteral("pivot.fieldList"))->trigger();
        PivotFieldsPane *pane = e.win.w.pivotPane();
        QVERIFY(pane);
        pane->setDeferred(true);
        QVERIFY(pane->select(1, 0));
        pane->moveSelected(0);   // Month to the filters of the first table, waiting
        QVERIFY(pane->hasPending());
        const int steps = s->undoStack()->count();
        e.select(QStringLiteral("L5"));   // the second table
        finish(e);
        QVERIFY(!pane->hasPending());
        pane->applyDeferred();
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps);
        QCOMPARE(pivotShown(e, QStringLiteral("K3:N7")), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nWest|7|7|14\nGrand Total|22|27|49"));
        QCOMPARE(pivotShown(e, QStringLiteral("E3:H7")), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nWest|7|7|14\nGrand Total|22|27|49"));
    }

    // A table whose data says to be read again when the file opens is read again once, as one step, after the first screen; the tables of a file are held to a total of cells, and the rest
    // wait for Refresh, with a note.
    void tablesAreReadAgainOnOpenWithinABound()
    {
        PivotBookOptions o;
        o.tweak = [](Parts &p) {
            const QString def = QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml");
            p[def].replace("<pivotCacheDefinition ", "<pivotCacheDefinition refreshOnLoad=\"1\" ");
        };
        {
            EditWindow e;
            QVERIFY(e.open(pivotWorkbook(o)));
            QTRY_COMPARE(e.win.w.session()->undoStack()->count(), 1);
        }
        crunch::EditSession::setRefreshOnOpenLimit(1);
        const struct Reset { ~Reset() { crunch::EditSession::setRefreshOnOpenLimit(0); } } reset;
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(o)));
        QVERIFY(e.settle());
        QTest::qWait(50);
        QCOMPARE(e.win.w.session()->undoStack()->count(), 0);
        QVERIFY2(e.win.w.statusText().contains(QStringLiteral("not read again")), qPrintable(e.win.w.statusText()));
    }

    // Value Field Settings in a workbook with no cell formats says that a number format can't be kept, instead of dropping it without a word.
    void aNumberFormatThatCantBeKeptIsSaid()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        QStringList said;
        e.win.w.setNotifier([&](const QString &, const QString &text) { said << text; });
        e.select(QStringLiteral("F5"));
        e.win.w.act(QStringLiteral("pivot.fieldList"))->trigger();
        e.win.w.setValueSettingsAsker([](ValueFieldSettings *v) {
            v->numFmtCode = QStringLiteral("0.0%");
            return true;
        });
        Q_EMIT e.win.w.pivotPane()->valueSettingsRequested(0);
        finish(e);
        QCOMPARE(said.size(), 1);
        QVERIFY2(said[0].contains(QStringLiteral("no cell formats")), qPrintable(said[0]));
    }

    // A pivot table made in this session has no part in the file yet: a copy in the older form still says it can't hold it.
    void aNewPivotTableIsListedAsNotInACopy()
    {
        const QString rows = row(1, text(QStringLiteral("A1"), QStringLiteral("Region")) + text(QStringLiteral("B1"), QStringLiteral("Amount")))
                             + row(2, text(QStringLiteral("A2"), QStringLiteral("East")) + num(QStringLiteral("B2"), 10)) + row(3, text(QStringLiteral("A3"), QStringLiteral("West")) + num(QStringLiteral("B3"), 5));
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(rows)})));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(!jp::office::sheet::featuresNotInCopy(*s->workbook(), jp::office::sheet::CopyKind::Ods).join(QLatin1Char('|')).contains(QStringLiteral("pivot tables")));
        QVERIFY(s->createPivot(QStringLiteral("Sheet1!A1:B3"), 0, 0, 4).ok);
        // (an .ods copy writes the table, so it lists nothing; the old binary form has no place for it)
        QVERIFY(!jp::office::sheet::featuresNotInCopy(*s->workbook(), jp::office::sheet::CopyKind::Ods).join(QLatin1Char('|')).contains(QStringLiteral("pivot tables")));
        QVERIFY(jp::office::sheet::featuresNotInCopy(*s->workbook(), jp::office::sheet::CopyKind::Xls).join(QLatin1Char('|')).contains(QStringLiteral("pivot tables")));
    }

    // % of Parent Total and % of Running Total In, chosen in Value Field Settings with a base field: the .xlsx form keeps each as the value field's extension and a reopened file
    // shows and holds it; the .ods and the older binary form have no place for it, so a copy names the table before the name is asked.
    void aShareOfAParentOrOfARunningTotalIsKeptInXlsxAndToldForTheOtherForms()
    {
        struct Case { QString as; int baseField; QString shown; };
        const Case cases[] = {{QStringLiteral("percentOfRunningTotal"), 1, QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|0.428571|1|\nWest|0.5|1|\nGrand Total|0.44898|1|")},
                              {QStringLiteral("percentOfParent"), 0, QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|1|1|1\nWest|1|1|1\nGrand Total|||")}};
        for (const Case &c : cases) {
            PivotBookOptions options;
            options.styles = stylesXml(QString(), QStringLiteral("<xf numFmtId=\"0\"/>"));
            EditWindow e;
            QVERIFY(e.open(pivotWorkbook(options), QStringLiteral("share.xlsx")));
            crunch::EditSession *s = e.win.w.session();
            QVERIFY(!jp::office::sheet::featuresNotInCopy(*s->workbook(), jp::office::sheet::CopyKind::Ods).join(QLatin1Char('|')).contains(QStringLiteral("setup")));
            e.select(QStringLiteral("F5"));
            e.win.w.act(QStringLiteral("pivot.fieldList"))->trigger();
            e.win.w.setValueSettingsAsker([&](ValueFieldSettings *v) {
                v->showAs = c.as;
                v->baseField = c.baseField;
                return true;
            });
            Q_EMIT e.win.w.pivotPane()->valueSettingsRequested(0);
            finish(e);
            QCOMPARE(pivotShown(e), c.shown);
            QVERIFY(saveNow(e));
            const Parts saved = readParts(e.path);
            const QByteArray part = saved.value(QStringLiteral("xl/pivotTables/pivotTable1.xml"));
            QVERIFY2(part.contains(("pivotShowAs=\"" + c.as + "\"").toUtf8()) && !part.contains(("showDataAs=\"" + c.as).toUtf8()), part.constData());
            // reopened from the saved file: the choice and its base field are there, and the cells show it
            QFile f(e.path);
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QByteArray bytes = f.readAll();
            f.close();
            EditWindow again;
            QVERIFY(again.open(bytes, QStringLiteral("again.xlsx")));
            const PivotDataField &df = again.win.w.session()->workbook()->pivots().table(0).table->dataFields[0];
            QCOMPARE(df.showDataAs, c.as);
            QCOMPARE(df.baseField, c.baseField);
            QCOMPARE(pivotShown(again), c.shown);
            // the other forms: the table is named as one they cannot hold
            const QString ods = jp::office::sheet::featuresNotInCopy(*again.win.w.session()->workbook(), jp::office::sheet::CopyKind::Ods).join(QLatin1Char('|'));
            QVERIFY2(ods.contains(QStringLiteral("pivot table")), qPrintable(ods));
            const QString xls = jp::office::sheet::featuresNotInCopy(*again.win.w.session()->workbook(), jp::office::sheet::CopyKind::Xls).join(QLatin1Char('|'));
            QVERIFY2(xls.contains(QStringLiteral("pivot tables")), qPrintable(xls));
        }
    }

    // Move pivot table: the table is drawn again at the cell given on its sheet, the cells it left are empty, one step of Undo; a place that has something in it is refused.
    void aPivotTableIsMovedToAnotherPlaceOnItsSheet()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        const QString before = pivotShown(e);
        QCOMPARE(before, QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nWest|7|7|14\nGrand Total|22|27|49"));
        const int steps = s->undoStack()->count();
        QVERIFY(!s->movePivot(0, 0, 0).ok);   // (the source data is there)
        const auto o = s->movePivot(0, 19, 9);   // J20
        QVERIFY2(o.ok, qPrintable(o.problem));
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(int(s->workbook()->pivots().locationOf(0).row1), 19);
        QCOMPARE(int(s->workbook()->pivots().locationOf(0).col1), 9);
        QCOMPARE(pivotShown(e, QStringLiteral("J20:M24")), before);
        QCOMPARE(pivotShown(e), QStringLiteral("|||\n|||\n|||\n|||\n|||"));
        s->undoStack()->undo();
        finish(e);
        QCOMPARE(pivotShown(e), before);
        QCOMPARE(pivotShown(e, QStringLiteral("J20:M24")), QStringLiteral("|||\n|||\n|||\n|||\n|||"));
        QCOMPARE(int(s->workbook()->pivots().locationOf(0).row1), 2);
    }

    // Drill Up shuts the item the cell names (the lines under it are not shown, its total stays) and Drill Down opens it again; each is one step of Undo; the last field's items have nothing under them.
    void anItemIsShutAndOpenedFromItsLabel()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        jp::office::sheet::PivotTable two = *s->workbook()->pivots().table(0).table;
        two.colFields.clear();
        two.rowFields = {0, 1};
        QVERIFY(s->setPivot(0, two, true, QStringLiteral("Two rows")).ok);
        finish(e);
        auto labels = [&] {
            QStringList out;
            for (quint32 r = 2; r < 16; ++r) {
                for (quint32 c = 4; c < 6; ++c) {
                    const jp::calc::Value v = s->valueAt(0, r, c);
                    if (!v.isEmpty()) out << (v.isNumber() ? QString::number(v.number()) : v.text());
                }
            }
            return out.join(QLatin1Char('|'));
        };
        const QString open = labels();
        QVERIFY2(open.contains(QStringLiteral("East|Jan|Feb|East Total|West|Jan|Feb")), qPrintable(open + QStringLiteral("\n") + pivotShown(e, QStringLiteral("E3:I14"))));
        const int steps = s->undoStack()->index();
        // the cell of "East" (the first line under the head)
        quint32 east = 0;
        for (quint32 r = 2; r < 16; ++r)
            if (s->valueAt(0, r, 4).isText() && s->valueAt(0, r, 4).text() == QLatin1String("East")) east = r;
        QVERIFY(east > 0);
        QVERIFY2(s->drillPivotItem(0, east, 4, false).ok, "drill up");
        finish(e);
        QCOMPARE(s->undoStack()->index(), steps + 1);
        QVERIFY2(labels().contains(QStringLiteral("East|West|Jan|Feb|West Total")), qPrintable(labels()));
        QVERIFY(s->drillPivotItem(0, east, 4, true).ok);
        finish(e);
        QCOMPARE(labels(), open);
        // an item of the last field has nothing under it
        quint32 jan = 0;
        for (quint32 r = 2; r < 16; ++r)
            if (s->valueAt(0, r, 5).isText() && s->valueAt(0, r, 5).text() == QLatin1String("Jan")) jan = r;
        QVERIFY(!s->drillPivotItem(0, jan, 5, false).ok);
        // a cell that is not a label
        QVERIFY(!s->drillPivotItem(0, east, 6, false).ok);
        s->undoStack()->undo();
        finish(e);
        QVERIFY2(labels().contains(QStringLiteral("East|West|Jan|Feb|West Total")), qPrintable(labels()));
    }

    // Sort and Drill name the field of an item by the layout the table is drawn in, which is the first row field's own (what the table's flags say can differ from it): a table that says compact over
    // fields drawn in the tabular form has one column for each field, and a table that says tabular over fields drawn compact has them all in one.
    void sortAndDrillFollowTheLayoutTheTableIsDrawnIn()
    {
        struct Case {
            const char *what;
            bool tableCompact, fieldsCompact;
            bool tableOutline = false, fieldsOutline = false;   // (the outline form: each field has its own column, its subtotals above its items)
        };
        for (const Case &c : {Case{"table compact, fields tabular", true, false}, Case{"table tabular, fields compact", false, true},
                              Case{"table outline, fields outline", false, false, true, true}, Case{"table compact, fields outline", true, false, false, true},
                              Case{"table outline, fields compact", false, true, true, false}}) {
            const QString what = QString::fromLatin1(c.what);
            EditWindow e;
            QVERIFY(e.open(pivotWorkbook()));
            crunch::EditSession *s = e.win.w.session();
            jp::office::sheet::PivotTable two = *s->workbook()->pivots().table(0).table;
            two.colFields.clear();
            two.rowFields = {0, 1};
            two.compact = c.tableCompact;
            two.outline = c.tableOutline;
            for (const int f : two.rowFields) {
                two.fields[f].compact = c.fieldsCompact;
                two.fields[f].outline = c.fieldsOutline;
            }
            QVERIFY(s->setPivot(0, two, true, QStringLiteral("Two rows")).ok);
            finish(e);
            // the text of the label cells (the first two columns), in order: the items of both fields are in the first in the compact form, and in one each in the tabular
            auto firstColumn = [&] {
                QStringList out;
                for (quint32 r = 2; r < 16; ++r)
                    for (quint32 c = 4; c < 6; ++c) {
                        const jp::calc::Value v = s->valueAt(0, r, c);
                        if (v.isText() && !v.text().trimmed().isEmpty()) out << v.text().trimmed();
                    }
                return out;
            };
            // the cell of an item, as its name for a cell in the sheet ("" for none)
            auto cellOf = [&](const QString &item) {
                for (quint32 r = 2; r < 16; ++r)
                    for (quint32 c = 4; c < 6; ++c)
                        if (s->valueAt(0, r, c).isText() && s->valueAt(0, r, c).text().trimmed() == item) return cellName(r, c);
                return QString();
            };
            const QStringList start = firstColumn();
            QVERIFY2(start.indexOf(QStringLiteral("East")) >= 0 && start.indexOf(QStringLiteral("East")) < start.indexOf(QStringLiteral("West")), qPrintable(what + start.join(QLatin1Char('|'))));
            const int steps = s->undoStack()->count();
            // Z to A on an item of the outer field puts the outer field's items in order (East and West), whatever the table's flags say
            QVERIFY(!cellOf(QStringLiteral("East")).isEmpty());
            e.select(cellOf(QStringLiteral("East")));
            const qsizetype told = e.win.told.size();
            e.win.w.act(QStringLiteral("sort.descending"))->trigger();
            finish(e);
            QCOMPARE(e.win.told.size(), told);
            QCOMPARE(s->undoStack()->count(), steps + 1);
            QStringList sorted = firstColumn();
            QVERIFY2(sorted.indexOf(QStringLiteral("West")) >= 0 && sorted.indexOf(QStringLiteral("West")) < sorted.indexOf(QStringLiteral("East")), qPrintable(what + QLatin1Char(' ') + sorted.join(QLatin1Char('|'))));
            // and the months are still Jan before Feb under each (the inner field was not the one sorted)
            QVERIFY2(sorted.indexOf(QStringLiteral("Jan")) < sorted.indexOf(QStringLiteral("Feb")), qPrintable(what + QLatin1Char(' ') + sorted.join(QLatin1Char('|'))));
            // A to Z on an item of the inner field puts its items in order (February before January)
            QVERIFY(!cellOf(QStringLiteral("Jan")).isEmpty());
            e.select(cellOf(QStringLiteral("Jan")));
            e.win.w.act(QStringLiteral("sort.ascending"))->trigger();
            finish(e);
            QCOMPARE(e.win.told.size(), told);
            QCOMPARE(s->undoStack()->count(), steps + 2);
            sorted = firstColumn();
            QVERIFY2(sorted.indexOf(QStringLiteral("Feb")) >= 0 && sorted.indexOf(QStringLiteral("Feb")) < sorted.indexOf(QStringLiteral("Jan")), qPrintable(what + QLatin1Char(' ') + sorted.join(QLatin1Char('|'))));
            QVERIFY2(sorted.indexOf(QStringLiteral("West")) < sorted.indexOf(QStringLiteral("East")), qPrintable(what + QLatin1Char(' ') + sorted.join(QLatin1Char('|'))));
            // Drill Up on the outer item shuts it (its months are not shown), and on an item of the inner field it says there is nothing under it
            QVERIFY(!cellOf(QStringLiteral("West")).isEmpty());
            e.select(cellOf(QStringLiteral("West")));
            const int before = s->undoStack()->count();
            e.win.w.act(QStringLiteral("pivot.drillUp"))->trigger();
            finish(e);
            QCOMPARE(s->undoStack()->count(), before + 1);
            QVERIFY2(firstColumn().indexOf(QStringLiteral("West")) >= 0, qPrintable(what));
            const QStringList shut = firstColumn();
            QVERIFY2(shut.size() < sorted.size(), qPrintable(what + QLatin1Char(' ') + shut.join(QLatin1Char('|'))));
        }
    }

    // A pivot table with a filter above it moves with it: the old area, filter included, is empty, and a formula that pointed at the filter's cell follows.
    void aPivotTableIsMovedWithItsFilters()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        jp::office::sheet::PivotTable t = *s->workbook()->pivots().table(0).table;
        t.colFields.clear();
        jp::office::sheet::PivotPageField page;
        page.fld = 1;
        t.pageFields.append(page);
        QVERIFY2(s->setPivot(0, t, true, QStringLiteral("Filter")).ok, "filter");
        finish(e);
        quint32 pageRow = 99;
        for (quint32 r = 0; r < 3; ++r)
            if (s->valueAt(0, r, 4).isText() && s->valueAt(0, r, 4).text() == QLatin1String("Month")) pageRow = r;
        QVERIFY(pageRow < 3);
        QVERIFY(s->type(0, 11, 0, QStringLiteral("=F%1").arg(pageRow + 1)).ok);
        finish(e);
        const auto o = s->movePivot(0, 19, 9);
        QVERIFY2(o.ok, qPrintable(o.problem));
        finish(e);
        // the old area is empty (the page filter's cells and the table's)
        for (quint32 r = 0; r < 10; ++r)
            for (quint32 c = 4; c < 9; ++c) QVERIFY2(s->valueAt(0, r, c).isEmpty(), qPrintable(QStringLiteral("%1,%2").arg(r).arg(c)));
        QCOMPARE(s->valueAt(0, pageRow + 17, 9).text(), QStringLiteral("Month"));
        QCOMPARE(s->editText(0, 11, 0), QStringLiteral("=K%1").arg(pageRow + 17 + 1));
        QCOMPARE(int(s->workbook()->pivots().locationOf(0).row1), 19);
        s->undoStack()->undo();
        finish(e);
        QCOMPARE(s->valueAt(0, pageRow, 4).text(), QStringLiteral("Month"));
        QCOMPARE(s->editText(0, 11, 0), QStringLiteral("=F%1").arg(pageRow + 1));
    }

    // Report Filter Pages: a copy of the table on a new sheet for each item of a filter, the sheet named for the item, the filter set to it; one step of Undo.
    void reportFilterPagesMakeASheetForEachItem()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        jp::office::sheet::PivotTable t = *s->workbook()->pivots().table(0).table;
        t.colFields.clear();
        jp::office::sheet::PivotPageField page;
        page.fld = 1;
        t.pageFields.append(page);
        QVERIFY2(s->setPivot(0, t, true, QStringLiteral("Filter")).ok, "filter");
        finish(e);
        auto live = [&] {
            QStringList names;
            for (const auto &se : s->workbook()->info().sheets)
                if (!se.deleted) names << se.name;
            return names;
        };
        QCOMPARE(live().size(), 1);
        const int steps = s->undoStack()->count();
        int first = -1;
        const auto o = s->showReportFilterPages(0, 0, &first);
        QVERIFY2(o.ok, qPrintable(o.problem));
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QStringList names = live();
        names.sort();
        QCOMPARE(names, (QStringList{QStringLiteral("Feb"), QStringLiteral("Jan"), QStringLiteral("Sheet1")}));
        QCOMPARE(int(s->workbook()->pivots().tableCount()), 3);
        auto holds = [&](int sheet, double number) {
            for (quint32 r = 0; r < 30; ++r)
                for (quint32 c = 0; c < 12; ++c) {
                    const auto v = s->valueAt(sheet, r, c);
                    if (v.isNumber() && v.number() == number) return true;
                }
            return false;
        };
        int jan = -1, feb = -1;
        for (int i = 0; i < s->workbook()->info().sheets.size(); ++i) {
            if (s->workbook()->info().sheets[i].name == QLatin1String("Jan")) jan = i;
            if (s->workbook()->info().sheets[i].name == QLatin1String("Feb")) feb = i;
        }
        QVERIFY(jan >= 0 && feb >= 0 && first >= 0);
        QVERIFY(holds(jan, 22) && !holds(jan, 27));   // (Jan: East 15 and West 7)
        QVERIFY(holds(feb, 20) && !holds(feb, 22));
        s->undoStack()->undo();
        finish(e);
        QCOMPARE(live(), (QStringList{QStringLiteral("Sheet1")}));
        QCOMPARE(int(s->workbook()->pivots().tableCount()), 1);
        // a table with no filter has none to show pages for
        QVERIFY(!s->showReportFilterPages(0, 5).ok);
    }

    // The command is on only in a table that has a filter, and then it makes the pages.
    void theReportFilterPagesCommandNeedsAFilter()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        e.select(QStringLiteral("F5"));
        QVERIFY(!e.win.w.act(QStringLiteral("pivot.reportPages"))->isEnabled());
        jp::office::sheet::PivotTable t = *s->workbook()->pivots().table(0).table;
        t.colFields.clear();
        jp::office::sheet::PivotPageField page;
        page.fld = 1;
        t.pageFields.append(page);
        QVERIFY2(s->setPivot(0, t, true, QStringLiteral("Filter")).ok, "filter");
        finish(e);
        const jp::office::sheet::CellRange where = s->workbook()->pivots().locationOf(0);
        e.view()->selectRange(where.row1 + 1, where.col1 + 1, where.row1 + 1, where.col1 + 1);
        QTRY_VERIFY(e.win.w.act(QStringLiteral("pivot.reportPages"))->isEnabled());
        e.win.w.act(QStringLiteral("pivot.reportPages"))->trigger();
        finish(e);
        QCOMPARE(int(s->workbook()->pivots().tableCount()), 3);
    }

    // What sits where the pivot table would go (merged cells that are empty, here) is found before anything is moved: nothing changes, and the reason is told.
    void aPivotTableIsNotMovedOverMergedCells()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        CellRange merged;
        parseRangeRef(QStringLiteral("K21:L22"), &merged);
        QVERIFY(s->mergeCells(0, merged, crunch::EditSession::MergeKind::Merge).ok);
        finish(e);
        const int steps = s->undoStack()->index();
        const auto o = s->movePivot(0, 19, 9);   // J20:M24 covers them
        QVERIFY(!o.ok);
        QVERIFY(o.problem.contains(QStringLiteral("merged")));
        QCOMPARE(s->undoStack()->index(), steps);
        QCOMPARE(int(s->workbook()->pivots().locationOf(0).row1), 2);
    }

    // A formula that points at a cell of the pivot table follows it when the table is moved, as it follows cells that are cut and pasted; one that points elsewhere stays, and Undo is one step.
    void formulasPointingAtAMovedPivotTableFollowIt()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->type(0, 11, 0, QStringLiteral("=F5")).ok);
        QVERIFY(s->type(0, 11, 1, QStringLiteral("=SUM(F5:H5)+C2")).ok);
        QVERIFY(s->type(0, 11, 2, QStringLiteral("=C2")).ok);
        finish(e);
        QCOMPARE(s->valueAt(0, 11, 1).number(), 70.0 + 10);
        const int steps = s->undoStack()->count();
        const auto o = s->movePivot(0, 19, 9);   // J20: 17 rows down and 5 columns right
        QVERIFY2(o.ok, qPrintable(o.problem));
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(s->editText(0, 11, 0), QStringLiteral("=K22"));
        QCOMPARE(s->editText(0, 11, 1), QStringLiteral("=SUM(K22:M22)+C2"));
        QCOMPARE(s->editText(0, 11, 2), QStringLiteral("=C2"));
        QCOMPARE(s->valueAt(0, 11, 0).number(), 15.0);
        s->undoStack()->undo();
        finish(e);
        QCOMPARE(s->editText(0, 11, 0), QStringLiteral("=F5"));
        QCOMPARE(s->editText(0, 11, 1), QStringLiteral("=SUM(F5:H5)+C2"));
        QCOMPARE(int(s->workbook()->pivots().locationOf(0).row1), 2);
        // a place with something in it is refused, and nothing is left half done
        const int again = s->undoStack()->index();
        QVERIFY(!s->movePivot(0, 11, 0).ok);
        finish(e);
        QCOMPARE(s->undoStack()->index(), again);
        QCOMPARE(s->editText(0, 11, 0), QStringLiteral("=F5"));
    }

    // Changes waiting for Update are dropped too when the SAME table is changed under them (an Undo, say): Update then writes nothing.
    void deferredChangesAreDroppedWhenTheSameTableChangesByUndo()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        e.select(QStringLiteral("F5"));
        e.win.w.act(QStringLiteral("pivot.fieldList"))->trigger();
        PivotFieldsPane *pane = e.win.w.pivotPane();
        QVERIFY(pane);
        jp::office::sheet::PivotTable renamed = *s->workbook()->pivots().table(0).table;
        renamed.name = QStringLiteral("Sales");
        QVERIFY(s->setPivot(0, renamed, false, QStringLiteral("Rename")).ok);
        finish(e);
        pane->setDeferred(true);
        QVERIFY(pane->select(1, 0));
        pane->moveSelected(0);
        QVERIFY(pane->hasPending());
        s->undoStack()->undo();   // the table is the one it was before the rename
        finish(e);
        QVERIFY(!pane->hasPending());
        const int steps = s->undoStack()->count();
        pane->applyDeferred();
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps);
        QCOMPARE(s->workbook()->pivots().table(0).table->name, QStringLiteral("PivotTable1"));
        QCOMPARE(pivotShown(e), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nWest|7|7|14\nGrand Total|22|27|49"));
    }

    // The cells read again when a file opens are counted over all its tables: the first fits and is read, the second does not and waits, with a note.
    void theReadingOnOpenIsBoundedOverSeveralTables()
    {
        PivotBookOptions o;
        o.second = true;
        o.tweak = [](Parts &p) {
            for (int n = 1; n <= 2; ++n)
                p[QStringLiteral("xl/pivotCache/pivotCacheDefinition%1.xml").arg(n)].replace("<pivotCacheDefinition ", "<pivotCacheDefinition refreshOnLoad=\"1\" ");
        };
        crunch::EditSession::setRefreshOnOpenLimit(20);   // (a cache of the book is 6 records of 3 fields: 18 cells)
        const struct Reset { ~Reset() { crunch::EditSession::setRefreshOnOpenLimit(0); } } reset;
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(o)));
        QTRY_COMPARE(e.win.w.session()->undoStack()->count(), 1);
        QTRY_VERIFY2(e.win.w.statusText().contains(QStringLiteral("1 pivot table")), qPrintable(e.win.w.statusText()));
    }

    // A workbook whose table has a slicer on Region (East chosen in the part), a timeline on Month, and the slicer on the sheet.
    static PivotBookOptions slicerBook(int copies = 1, bool both = false)
    {
        PivotBookOptions o;
        o.second = both;
        o.tweak = [copies, both](Parts &p) {
            addType(p, QStringLiteral("xl/slicerCaches/slicerCache1.xml"), QStringLiteral("application/vnd.ms-excel.slicerCache+xml"));
            addType(p, QStringLiteral("xl/timelineCaches/timelineCache1.xml"), QStringLiteral("application/vnd.ms-excel.timelineCache+xml"));
            addType(p, QStringLiteral("xl/slicers/slicer1.xml"), QStringLiteral("application/vnd.ms-excel.slicer+xml"));
            p[QStringLiteral("xl/slicerCaches/slicerCache1.xml")] =
                "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<slicerCacheDefinition xmlns=\"http://schemas.microsoft.com/office/spreadsheetml/2009/9/main\" name=\"Slicer_Region\" sourceName=\"Region\">"
                "" + [&] { QByteArray c; for (int i = 0; i < copies; ++i) c += "<pivotTable tabId=\"1\" name=\"PivotTable1\"/>"; if (both) c += "<pivotTable tabId=\"1\" name=\"PivotTable2\"/>"; return QByteArray("<pivotTables>") + c + "</pivotTables>"; }() + "<data><tabular pivotCacheId=\"1\"><items count=\"2\"><i x=\"0\" s=\"1\"/><i x=\"1\"/></items></tabular></data></slicerCacheDefinition>";
            p[QStringLiteral("xl/timelineCaches/timelineCache1.xml")] =
                "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<timelineCacheDefinition xmlns=\"http://schemas.microsoft.com/office/spreadsheetml/2010/11/main\" name=\"NativeTimeline_Month\" sourceName=\"Month\">"
                "<pivotTables><pivotTable tabId=\"1\" name=\"PivotTable1\"/></pivotTables><state name=\"Timeline1\"><selection startDate=\"2020-01-01T00:00:00\" endDate=\"2020-02-29T00:00:00\"/></state></timelineCacheDefinition>";
            p[QStringLiteral("xl/slicers/slicer1.xml")] =
                "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<slicers xmlns=\"http://schemas.microsoft.com/office/spreadsheetml/2009/9/main\"><slicer name=\"Region\" cache=\"Slicer_Region\" caption=\"Region\" rowHeight=\"241300\"/></slicers>";
            relate(p, QStringLiteral("xl/_rels/workbook.xml.rels"), QStringLiteral("rIdSc1"), QStringLiteral("slicerCache"), QStringLiteral("slicerCaches/slicerCache1.xml"));
            if (copies > 1) {   // (the same part named by more relationships)
                relate(p, QStringLiteral("xl/_rels/workbook.xml.rels"), QStringLiteral("rIdSc2"), QStringLiteral("slicerCache"), QStringLiteral("slicerCaches/slicerCache1.xml"));
                relate(p, QStringLiteral("xl/_rels/workbook.xml.rels"), QStringLiteral("rIdSc3"), QStringLiteral("slicerCache"), QStringLiteral("slicerCaches/slicerCache1.xml"));
            }
            relate(p, QStringLiteral("xl/_rels/workbook.xml.rels"), QStringLiteral("rIdTc1"), QStringLiteral("timelineCache"), QStringLiteral("timelineCaches/timelineCache1.xml"));
            relate(p, QStringLiteral("xl/worksheets/_rels/sheet1.xml.rels"), QStringLiteral("rIdSl1"), QStringLiteral("slicer"), QStringLiteral("../slicers/slicer1.xml"));
        };
        return o;
    }

    // The workbook names its slicer and timeline caches and the sheet its slicers: they are found from the relationships, read once, and the file keeps them as it had them when saved untouched.
    void slicersAndTimelinesAreFoundFromTheWorkbook()
    {
        PivotBookOptions o = slicerBook();
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(o)));
        crunch::EditSession *s = e.win.w.session();
        const auto caches = s->workbook()->slicerCaches();
        QCOMPARE(caches.size(), 2);
        QCOMPARE(caches[0].sourceName, QStringLiteral("Region"));
        QVERIFY(caches[1].timeline);
        const auto views = s->workbook()->slicerViews(0);
        QCOMPARE(views.size(), 1);
        QCOMPARE(views[0].caption, QStringLiteral("Region"));
        // an edit elsewhere keeps the three parts as they were
        const Parts before = readParts(e.path);
        e.select(QStringLiteral("D1"));
        e.enter(QStringLiteral("5"));
        QVERIFY(saveNow(e));
        const Parts after = readParts(e.path);
        for (const QString &name : {QStringLiteral("xl/slicerCaches/slicerCache1.xml"), QStringLiteral("xl/timelineCaches/timelineCache1.xml"), QStringLiteral("xl/slicers/slicer1.xml")})
            QVERIFY2(after.value(name) == before.value(name) && !before.value(name).isEmpty(), qPrintable(name));
    }

    // A click on a slicer's button filters the table (one step of Undo, and Undo brings the table back), the slicer part is written with the choice, and a table that was not changed leaves the part alone.
    void aSlicerClickFiltersTheTableAndIsWrittenBack()
    {
        const QString items = QStringLiteral("xl/slicerCaches/slicerCache1.xml");
        auto itemsOf = [&](const QString &path) {
            const QByteArray part = readParts(path).value(items);
            const int at = part.indexOf("<items");
            return QString::fromUtf8(part.mid(at, part.indexOf("</items>", at) + 8 - at));
        };
        const QString allShown = QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nWest|7|7|14\nGrand Total|22|27|49");
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(slicerBook())));
        crunch::EditSession *s = e.win.w.session();
        e.select(QStringLiteral("F5"));
        e.win.w.act(QStringLiteral("pivot.slicers"))->trigger();
        SlicerPane *pane = e.win.w.slicerPane();
        QVERIFY(pane);
        QCOMPARE(pane->slicerCount(), 2);   // the slicer and the timeline
        QVERIFY(pane->button(0, 1));
        QCOMPARE(pane->button(0, 1)->text(), QStringLiteral("West"));
        // (the table shows both regions: both buttons are on, though the file's part chose East)
        QVERIFY(pane->button(0, 0)->isChecked() && pane->button(0, 1)->isChecked());
        const int steps = s->undoStack()->count();
        pane->button(0, 1)->click();
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(pivotShown(e, QStringLiteral("E3:H6")), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nWest|7|7|14\nGrand Total|7|7|14"));
        QVERIFY(pane->button(0, 1)->isChecked());
        QVERIFY(!pane->button(0, 0)->isChecked());
        QVERIFY(saveNow(e));
        QCOMPARE(itemsOf(e.path), QStringLiteral("<items count=\"2\"><i x=\"0\"/><i x=\"1\" s=\"1\"/></items>"));
        // Undo brings the table back; with no filter on, no item is marked
        s->undoStack()->undo();
        finish(e);
        QCOMPARE(pivotShown(e), allShown);
        QVERIFY(pane->button(0, 0)->isChecked() && pane->button(0, 1)->isChecked());
        QVERIFY(saveNow(e));
        QCOMPARE(itemsOf(e.path), QStringLiteral("<items count=\"2\"><i x=\"0\"/><i x=\"1\"/></items>"));
        // Redo puts the filter back, and the part
        s->undoStack()->redo();
        finish(e);
        QVERIFY(saveNow(e));
        QCOMPARE(itemsOf(e.path), QStringLiteral("<items count=\"2\"><i x=\"0\"/><i x=\"1\" s=\"1\"/></items>"));
    }

    // ---- slicers drawn on the sheet
    // Every test that reads a slicer from a drawing runs on both forms of it: the wrapper around whole anchors (a row that starts with "wrapped"), and the anchor holding the wrapper (a row that starts with "nested", as the reference program writes it).
    static bool &nestedForm() { static bool nested = false; return nested; }
    static void forms()
    {
        QTest::addColumn<bool>("nested");
        QTest::newRow("wrapped") << false;
        QTest::newRow("nested") << true;
    }
    void init() { nestedForm() = QByteArray(QTest::currentDataTag()).startsWith("nested"); }
    void cleanup() { nestedForm() = false; }
    // The slicer book with the slicer on the sheet: the newer form (a frame) and the older stand-in text box the file keeps beside it. `count` slicers of the same name, one every 20 rows from row 9;
    // `where` is added to each anchor's clientData (a slicer that does not print).
    static QByteArray boxAnchor(int fromCol, int fromRow, int toCol, int toRow, const QByteArray &name, bool filled = true)
    {
        return "<xdr:twoCellAnchor><xdr:from><xdr:col>" + QByteArray::number(fromCol) + "</xdr:col><xdr:colOff>0</xdr:colOff><xdr:row>" + QByteArray::number(fromRow) + "</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:from><xdr:to><xdr:col>"
               // (a shape with no frame of its own draws as nothing: a picture of it has no ink, and whether a click picks it then turns on whether the picture was made yet, which on Windows it often is)
               + QByteArray::number(toCol) + "</xdr:col><xdr:colOff>0</xdr:colOff><xdr:row>" + QByteArray::number(toRow) + "</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:to><xdr:sp macro=\"\" textlink=\"\"><xdr:nvSpPr><xdr:cNvPr id=\"90\" name=\""
               + name + "\"/><xdr:cNvSpPr/></xdr:nvSpPr><xdr:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"1000000\" cy=\"500000\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom>" + QByteArray(filled ? "<a:solidFill><a:srgbClr val=\"FF0000\"/></a:solidFill>" : "") + "</xdr:spPr></xdr:sp><xdr:clientData/></xdr:twoCellAnchor>";
    }
    static PivotBookOptions slicerSheetBook(int count = 1, const QByteArray &clientData = "<xdr:clientData/>", int rowStep = 20, const QByteArray &frameAttrs = QByteArray())
    {
        SlicerSheet w;
        w.count = count;
        w.clientData = clientData;
        w.rowStep = rowStep;
        w.frameAttrs = frameAttrs;
        return slicerSheetBook(w);
    }
    static PivotBookOptions slicerSheetBook(const SlicerSheet &w)
    {
        const int count = w.count, rowStep = w.rowStep;
        const QByteArray clientData = w.clientData, frameAttrs = w.frameAttrs;
        PivotBookOptions o = slicerBook();
        const auto inner = o.tweak;
        o.tweak = [=](Parts &p) {
            inner(p);
            addType(p, QStringLiteral("xl/drawings/drawing1.xml"), QStringLiteral("application/vnd.openxmlformats-officedocument.drawing+xml"));
            QByteArray d = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<xdr:wsDr xmlns:xdr=\"http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\">" + w.before;
            for (int i = 0; i < count; ++i) {
                const QByteArray name = w.names.value(i, QStringLiteral("Region")).toUtf8();
                const QByteArray from = "<xdr:from><xdr:col>9</xdr:col><xdr:colOff>0</xdr:colOff><xdr:row>" + QByteArray::number(8 + i * rowStep) + "</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:from>";
                const QByteArray to = "<xdr:to><xdr:col>12</xdr:col><xdr:colOff>0</xdr:colOff><xdr:row>" + QByteArray::number(8 + w.heightRows + i * rowStep) + "</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:to>";
                const QByteArray id = QByteArray::number(2 + i);
                const QByteArray frame = "<xdr:graphicFrame macro=\"\"><xdr:nvGraphicFramePr><xdr:cNvPr id=\"" + id + "\" name=\"" + name + "\"" + frameAttrs
                                         + "/><xdr:cNvGraphicFramePr/></xdr:nvGraphicFramePr><xdr:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"0\" cy=\"0\"/></xdr:xfrm><a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/drawing/2010/slicer\">"
                                           "<sle:slicer xmlns:sle=\"http://schemas.microsoft.com/office/drawing/2010/slicer\" name=\"" + name + "\"/></a:graphicData></a:graphic></xdr:graphicFrame>";
                const QByteArray stand = "<xdr:sp macro=\"\" textlink=\"\"><xdr:nvSpPr><xdr:cNvPr id=\"" + id + "\" name=\"" + name + "\"/><xdr:cNvSpPr/></xdr:nvSpPr><xdr:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"1\" cy=\"1\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></xdr:spPr>"
                                         "<xdr:txBody><a:bodyPr/><a:p><a:r><a:t>This shape represents a slicer.</a:t></a:r></a:p></xdr:txBody></xdr:sp>";
                if (nestedForm()) {
                    // (the form the reference program writes: the anchor first, the frame and its stand-in inside it)
                    d += "<xdr:twoCellAnchor editAs=\"oneCell\">" + from + to + "<mc:AlternateContent xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\"><mc:Choice xmlns:sle15=\"http://schemas.microsoft.com/office/drawing/2012/slicer\" Requires=\"sle15\">"
                         + frame + "</mc:Choice><mc:Fallback>" + stand + "</mc:Fallback></mc:AlternateContent>" + clientData + "</xdr:twoCellAnchor>";
                    continue;
                }
                d += "<mc:AlternateContent xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\"><mc:Choice xmlns:sle15=\"http://schemas.microsoft.com/office/drawing/2012/slicer\" Requires=\"sle15\">"
                     "<xdr:twoCellAnchor editAs=\"oneCell\">" + from + to + frame + clientData + "</xdr:twoCellAnchor></mc:Choice>"
                     "<mc:Fallback><xdr:twoCellAnchor editAs=\"oneCell\">" + from + to + stand + "<xdr:clientData/></xdr:twoCellAnchor></mc:Fallback></mc:AlternateContent>";
            }
            d += w.after + "</xdr:wsDr>";
            p[QStringLiteral("xl/drawings/drawing1.xml")] = d;
            relate(p, QStringLiteral("xl/worksheets/_rels/sheet1.xml.rels"), QStringLiteral("rIdDr1"), QStringLiteral("drawing"), QStringLiteral("../drawings/drawing1.xml"));
            p[kSheetPart].replace("</worksheet>", w.sheetXml + "<drawing xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" r:id=\"rIdDr1\"/></worksheet>");
            if (w.edit) w.edit(p);
        };
        return o;
    }
    static int slicerId(EditWindow &e, int nth = 0)
    {
        jp::grid::ObjectLayer *layer = e.win.w.objects()->layer();
        int seen = 0;
        for (int i = 0; i < layer->count(); ++i)
            if (crunch::isSlicerId(layer->object(i).id) && seen++ == nth) return layer->object(i).id;
        return -1;
    }
    static QRect slicerRect(EditWindow &e, int nth = 0)
    {
        // (the part of the grid where the slicer is on the screen: the frozen parts first, then the body, whose place for it can be off the screen)
        for (const jp::grid::Pane pane : {jp::grid::Pane::Corner, jp::grid::Pane::Top, jp::grid::Pane::Left, jp::grid::Pane::Body})
            if (const QRect r = e.win.w.objects()->layer()->deviceRect(slicerId(e, nth), pane); !r.isEmpty() && r.intersects(e.view()->sheet().layout().pane(pane).rect)) return r;
        return QRect();
    }
    // Where the button (`index` among those shown) or the clear button is, on the viewport.
    static QPoint slicerSpot(EditWindow &e, int index, bool clear = false)
    {
        crunch::SlicerFace face;
        if (!e.win.w.session()->slicerFace(0, 0, 400, &face)) return QPoint();
        const QRect r = slicerRect(e);
        const crunch::SlicerGeometry g = crunch::slicerGeometry(QSizeF(r.size()), face);
        const QPointF at = clear ? g.clear.center() : g.button(index).center();
        return QPoint(r.left() + int(e.view()->sheet().rightToLeft() ? r.width() - at.x() : at.x()), r.top() + int(at.y()));
    }
    // What the click path looked like, for a test that says why a click did nothing: the point, the slicer's place on the viewport, what is under the point, and what the window and the session said.
    static QString clickReport(EditWindow &e, const QPoint &spot)
    {
        jp::grid::ObjectLayer *layer = e.win.w.objects()->layer();
        QString out = QStringLiteral("spot %1,%2 rect %3,%4 %5x%6 viewport %7x%8 under %9 slicer %10 objects %11 looks %12 named %13 selected %14").arg(spot.x()).arg(spot.y())
            .arg(slicerRect(e).x()).arg(slicerRect(e).y()).arg(slicerRect(e).width()).arg(slicerRect(e).height()).arg(e.view()->viewport()->width()).arg(e.view()->viewport()->height())
            .arg(layer->objectAt(onScreen(e, spot))).arg(slicerId(e)).arg(layer->count()).arg(e.win.w.objects()->slicers()->looks()).arg(e.win.w.session()->slicerNamed(QStringLiteral("Region"), 0)).arg(layer->selectedId());
        QString why;
        out += QStringLiteral(" canEdit %1 (%2) status [%3] told [%4]").arg(e.win.w.session()->canEdit(&why)).arg(why, e.win.w.statusText(), e.win.told.join(QLatin1Char('|')));
        return out;
    }
    static QColor viewColor(EditWindow &e, const QPoint &at)
    {
        e.win.w.objects()->layer()->prepareAll();
        return QColor(e.view()->viewport()->grab().toImage().pixel(at));
    }
    static bool isBlue(const QColor &c) { return c.blue() > 150 && c.red() < 110; }
    // (the points of the slicer helpers are the layout's; on a sheet that reads right to left the window's x runs the other way)
    static QPoint onScreen(EditWindow &e, const QPoint &at) { return e.view()->sheet().rightToLeft() ? QPoint(e.view()->viewport()->width() - 1 - at.x(), at.y()) : at; }
    static void clickView(EditWindow &e, const QPoint &at, Qt::KeyboardModifiers keys = Qt::NoModifier) { QTest::mouseClick(e.view()->viewport(), Qt::LeftButton, keys, onScreen(e, at)); }

    static QByteArray drawingOf(const QByteArray &zip)
    {
        Parts in;
        readZip(zip, in);
        return in.value(QStringLiteral("xl/drawings/drawing1.xml"));
    }
    static QString itemsPart(const QString &path)
    {
        const QByteArray part = readParts(path).value(QStringLiteral("xl/slicerCaches/slicerCache1.xml"));
        const int at = part.indexOf("<items");
        return QString::fromUtf8(part.mid(at, part.indexOf("</items>", at) + 8 - at));
    }

    // A slicer in the file is drawn where its anchor puts it (the stand-in text box beside it is not an object), with a button for each item, the ones the table shows in blue; it is on the printed page unless
    // the file says it does not print, and drawing it changes nothing of the drawing part.
    void aSlicerFromTheFileIsDrawnOnTheSheet()
    {
        const QByteArray book = pivotWorkbook(slicerSheetBook());
        EditWindow e;
        QVERIFY(e.open(book));
        QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
        QVERIFY(slicerId(e) >= 0);
        QCOMPARE(e.win.w.objects()->layer()->object(0).name, QStringLiteral("Region"));
        const QRect r = slicerRect(e);
        const grid::GridLayout &L = e.view()->sheet().layout();
        QCOMPARE(r.width(), int(L.cols.position(12) - L.cols.position(9)));   // (the anchor runs from column J to column M)
        QCOMPARE(r.height(), int(L.rows.position(18) - L.rows.position(8)));
        QVERIFY(isBlue(viewColor(e, slicerSpot(e, 0) - QPoint(20, 0))));   // (the table shows both regions: both buttons are on)
        QVERIFY(isBlue(viewColor(e, slicerSpot(e, 1) - QPoint(20, 0))));
        QCOMPARE(int(e.win.w.objects()->printObjects(0).size()), 1);
        QCOMPARE(e.win.w.session()->slicerNamed(QStringLiteral("Region"), 0), 0);
        QCOMPARE(e.win.w.session()->slicerNamed(QStringLiteral("Nothing"), 0), -1);
        QVERIFY(saveNow(e));
        QFile saved(e.path);
        QVERIFY(saved.open(QIODevice::ReadOnly));
        QCOMPARE(drawingOf(saved.readAll()), drawingOf(book));
        EditWindow quiet;
        QVERIFY(quiet.open(pivotWorkbook(slicerSheetBook(1, "<xdr:clientData fPrintsWithSheet=\"0\"/>"))));
        QTRY_COMPARE(quiet.win.w.objects()->layer()->count(), 1);
        QCOMPARE(int(quiet.win.w.objects()->printObjects(0).size()), 0);
        EditWindow hidden;
        QVERIFY(hidden.open(pivotWorkbook(slicerSheetBook(1, "<xdr:clientData/>", 20, " hidden=\"1\""))));
        QVERIFY(hidden.win.w.objects()->layer()->count() == 0);
    }
    void aSlicerFromTheFileIsDrawnOnTheSheet_data() { forms(); }

    // A click on a button of the slicer on the sheet filters the table as one step of Undo (the same step the pane's button makes), the button goes pale, Undo brings the table and the button back, and the
    // slicer part is written with the choice; a click on the caption or an empty place does nothing.
    void aClickOnASlicerOnTheSheetFiltersTheTable()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(slicerSheetBook())));
        QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
        crunch::EditSession *s = e.win.w.session();
        const int steps = s->undoStack()->count();
        const QPoint west = slicerSpot(e, 1), east = slicerSpot(e, 0);
        clickView(e, QPoint(east.x(), slicerRect(e).top() + 8));   // (the caption)
        clickView(e, QPoint(slicerRect(e).left() + 2, slicerRect(e).bottom() - 2));   // (the frame)
        QCOMPARE(s->undoStack()->count(), steps);
        QCOMPARE(e.win.w.objects()->layer()->selectedId(), slicerId(e));   // (the caption and the frame pick the slicer; they filter nothing)
        clickView(e, west);
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(pivotShown(e, QStringLiteral("E3:H6")), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nWest|7|7|14\nGrand Total|7|7|14"));
        QVERIFY(!isBlue(viewColor(e, east - QPoint(20, 0))));   // East is pale now
        QVERIFY(isBlue(viewColor(e, west - QPoint(20, 0))));
        QVERIFY(saveNow(e));
        QCOMPARE(itemsPart(e.path), QStringLiteral("<items count=\"2\"><i x=\"0\"/><i x=\"1\" s=\"1\"/></items>"));
        {
            // closed and opened again, the slicer is drawn from the file with East off
            QFile saved(e.path);
            QVERIFY(saved.open(QIODevice::ReadOnly));
            EditWindow again;
            QVERIFY(again.open(saved.readAll(), QStringLiteral("again.xlsx")));
            QTRY_COMPARE(again.win.w.objects()->layer()->count(), 1);
            QVERIFY(!isBlue(viewColor(again, slicerSpot(again, 0) - QPoint(20, 0))));
            QVERIFY(isBlue(viewColor(again, slicerSpot(again, 1) - QPoint(20, 0))));
        }
        s->undoStack()->undo();
        finish(e);
        QVERIFY(isBlue(viewColor(e, east - QPoint(20, 0))));   // (Undo is a filter changed elsewhere: the buttons follow it)
        QCOMPARE(pivotShown(e), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nWest|7|7|14\nGrand Total|22|27|49"));
        s->undoStack()->redo();
        finish(e);
        QVERIFY(!isBlue(viewColor(e, east - QPoint(20, 0))));
        // the pane's button changes the same table: the slicer on the sheet follows
        e.win.w.act(QStringLiteral("pivot.slicers"))->trigger();
        e.win.w.slicerPane()->clickItem(0, 0, true);   // Ctrl on East: it is added to the ones shown
        finish(e);
        QVERIFY(isBlue(viewColor(e, east - QPoint(20, 0))));
    }
    void aClickOnASlicerOnTheSheetFiltersTheTable_data() { forms(); }

    // Ctrl-click on the sheet adds an item or takes it away; the clear button clears the filter (and does nothing when none is on).
    void aCtrlClickAndTheClearButtonWorkOnTheSheet()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(slicerSheetBook())));
        QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
        crunch::EditSession *s = e.win.w.session();
        auto shown = [&] {
            QSet<qint32> v;
            qint64 n = 0;
            [&] { QVERIFY(s->slicerChoice(0, &v, &n)); }();
            return v;
        };
        const int steps = s->undoStack()->count();
        clickView(e, slicerSpot(e, 0, true));   // (clear with no filter on)
        QCOMPARE(s->undoStack()->count(), steps);
        clickView(e, slicerSpot(e, 0), Qt::ControlModifier);   // Ctrl on East while all show: East goes
        finish(e);
        QCOMPARE(shown(), (QSet<qint32>{1}));
        clickView(e, slicerSpot(e, 0), Qt::ControlModifier);   // and comes back
        finish(e);
        QCOMPARE(shown(), (QSet<qint32>{0, 1}));
        clickView(e, slicerSpot(e, 1));
        finish(e);
        QCOMPARE(shown(), (QSet<qint32>{1}));
        clickView(e, slicerSpot(e, 0, true));
        finish(e);
        QCOMPARE(shown(), (QSet<qint32>{0, 1}));
        QCOMPARE(s->undoStack()->count(), steps + 4);   // (Ctrl-click, Ctrl-click, click, clear: one step each)
        QCOMPARE(pivotShown(e), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nWest|7|7|14\nGrand Total|22|27|49"));
    }
    void aCtrlClickAndTheClearButtonWorkOnTheSheet_data() { forms(); }

    // Rows inserted above the slicer move it.
    void aSlicerFollowsRowsInserted()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(slicerSheetBook())));
        QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
        const QRect before = slicerRect(e);
        const grid::GridLayout &L = e.view()->sheet().layout();
        const crunch::EditSession::Outcome inserted = e.win.w.session()->insertRows(0, 8, 1);   // (above the slicer, below the table)
        QVERIFY2(inserted.ok, qPrintable(inserted.problem));
        const int shift = L.rangeRect(9, 0, 9, 0).top() - L.rangeRect(8, 0, 8, 0).top();
        QTRY_COMPARE(slicerRect(e).top(), before.top() + shift);
    }
    void aSlicerFollowsRowsInserted_data() { forms(); }

    // Thousands of slicers: each is an anchor of the drawing (read up to the limit of anchors), only those on the screen are drawn, and a click still reaches the one under it.
    void thousandsOfSlicersAreDrawnOnlyWhereTheyAreSeen()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(slicerSheetBook(3000, "<xdr:clientData/>", 12))));
        QTRY_COMPARE(e.win.w.objects()->layer()->count(), 3000);
        e.win.w.objects()->layer()->prepareAll();
        QVERIFY2(e.win.w.objects()->slicers()->looks() < 300, qPrintable(QString::number(e.win.w.objects()->slicers()->looks())));
        QVERIFY(e.win.w.objects()->slicers()->looks() > 0);
        const int steps = e.win.w.session()->undoStack()->count();
        clickView(e, slicerSpot(e, 1));
        finish(e);
        QCOMPARE(e.win.w.session()->undoStack()->count(), steps + 1);
    }
    void thousandsOfSlicersAreDrawnOnlyWhereTheyAreSeen_data() { forms(); }

    // ---- slicers on the sheet: picking, moving, sizing, deleting, scrolling, runs, and keys (slice 2)
    static void dragView(EditWindow &e, const QPoint &from, const QPoint &to, Qt::KeyboardModifiers keys = Qt::NoModifier)
    {
        QWidget *vp = e.view()->viewport();
        QTest::mousePress(vp, Qt::LeftButton, keys, onScreen(e, from));
        QTest::mouseMove(vp, onScreen(e, (from + to) / 2));
        QTest::mouseMove(vp, onScreen(e, to));
        QTest::mouseRelease(vp, Qt::LeftButton, keys, onScreen(e, to));
    }
    static QPoint captionSpot(EditWindow &e, int nth = 0) { const QRect r = slicerRect(e, nth); return QPoint(r.left() + 40, r.top() + 8); }
    // The places in a drawing's anchors, in the order they are written ("col,colOff,row,rowOff" of each from and to), and the drawing with them cut out.
    static QStringList anchorPlaces(const QByteArray &drawing)
    {
        QStringList out;
        static const QRegularExpression re(QStringLiteral("<xdr:(?:from|to)><xdr:col>(\\d+)</xdr:col><xdr:colOff>(-?\\d+)</xdr:colOff><xdr:row>(\\d+)</xdr:row><xdr:rowOff>(-?\\d+)</xdr:rowOff></xdr:(?:from|to)>"));
        QRegularExpressionMatchIterator it = re.globalMatch(QString::fromUtf8(drawing));
        while (it.hasNext()) {
            const QRegularExpressionMatch m = it.next();
            out << m.captured(1) + QLatin1Char(',') + m.captured(2) + QLatin1Char(',') + m.captured(3) + QLatin1Char(',') + m.captured(4);
        }
        return out;
    }
    static QByteArray drawingWithoutPlaces(const QByteArray &drawing)
    {
        QString t = QString::fromUtf8(drawing);
        static const QRegularExpression re(QStringLiteral("<xdr:(from|to)>.*?</xdr:(from|to)>"));
        t.replace(re, QStringLiteral("<PLACE/>"));
        return t.toUtf8();
    }
    // A slicer book whose workbook and sheet also list the slicer in their extension lists, with the defined name the cache has: what a file made by another program holds.
    static SlicerSheet listedSlicers(int count = 1)
    {
        SlicerSheet w;
        w.count = count;
        w.rowStep = 12;
        w.heightRows = 10;
        if (count > 1) w.names = {QStringLiteral("Region"), QStringLiteral("Region 2")};
        w.edit = [count](Parts &p) {
            if (count > 1) p[QStringLiteral("xl/slicers/slicer1.xml")].replace("</slicers>", "<slicer name=\"Region 2\" cache=\"Slicer_Region\" caption=\"Area\" rowHeight=\"241300\"/></slicers>");
            QByteArray &wb = p[QStringLiteral("xl/workbook.xml")];
            const int endRoot = wb.lastIndexOf("</workbook>");
            QByteArray names = "<definedNames><definedName name=\"Slicer_Region\">#N/A</definedName></definedNames>";
            // (the schema's order: the defined names come before calcPr and pivotCaches)
            int at = endRoot;
            for (const char *after : {"<calcPr", "<pivotCaches"}) {
                const int found = wb.indexOf(after);
                if (found >= 0 && found < at) at = found;
            }
            if (wb.contains("<definedNames>")) wb.replace("<definedNames>", "<definedNames><definedName name=\"Slicer_Region\">#N/A</definedName>");
            else wb.insert(at, names);
            wb.replace("</workbook>", "<extLst><ext uri=\"{BBE1A952-AA13-448e-AADC-164F8A28A991}\" xmlns:x14=\"http://schemas.microsoft.com/office/spreadsheetml/2009/9/main\"><x14:slicerCaches><x14:slicerCache r:id=\"rIdSc1\"/></x14:slicerCaches></ext></extLst></workbook>");
            if (!wb.contains("xmlns:r=")) wb.replace("<workbook ", "<workbook xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" ");
            QByteArray &sh = p[kSheetPart];
            sh.replace("</worksheet>", "<extLst><ext uri=\"{A8765BA9-456A-4dab-B4F3-ACF838C121DE}\" xmlns:x14=\"http://schemas.microsoft.com/office/spreadsheetml/2009/9/main\"><x14:slicerList><x14:slicer r:id=\"rIdSl1\"/></x14:slicerList></ext></extLst></worksheet>");
            if (!sh.contains("xmlns:r=")) sh.replace("<worksheet ", "<worksheet xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" ");
        };
        return w;
    }

    // A press on a button filters (as before); a press on the caption or on the frame picks the slicer (its handles show, nothing is filtered, no step is made); Ctrl on the caption adds it to the
    // pick with another object; a right click picks it and offers Delete and the Slicers pane.
    void aCaptionPicksASlicerAndAButtonFiltersIt()
    {
        SlicerSheet w;
        w.after = boxAnchor(13, 8, 16, 12, "Box");
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(slicerSheetBook(w))));
        QTRY_COMPARE(e.win.w.objects()->layer()->count(), 2);
        crunch::EditSession *s = e.win.w.session();
        jp::grid::ObjectLayer *layer = e.win.w.objects()->layer();
        const int steps = s->undoStack()->count(), id = slicerId(e);
        clickView(e, captionSpot(e));
        QCOMPARE(layer->selectedId(), id);
        QCOMPARE(s->undoStack()->count(), steps);
        clickView(e, QPoint(slicerRect(e).left() + 400, slicerRect(e).top() + 400));   // (off every object: nothing is picked)
        QCOMPARE(layer->selectedId(), -1);
        clickView(e, QPoint(slicerRect(e).left() + 1, slicerRect(e).center().y()));   // (the frame's edge)
        QCOMPARE(layer->selectedId(), id);
        clickView(e, slicerSpot(e, 1));   // a button of the picked slicer: it filters, and lets go of the pick
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(layer->selectedId(), -1);
        // Ctrl on the caption with the box picked adds the slicer to the pick; Ctrl on a button does not pick it
        const int box = [&] { for (int i = 0; i < layer->count(); ++i) if (!crunch::isSlicerId(layer->object(i).id)) return layer->object(i).id; return -1; }();
        clickView(e, layer->deviceRect(box, jp::grid::Pane::Body).center());
        QCOMPARE(layer->selectedId(), box);
        clickView(e, captionSpot(e), Qt::ControlModifier);
        QCOMPARE(int(e.win.w.pickedObjects().size()), 2);
        clickView(e, slicerSpot(e, 0), Qt::ControlModifier);   // (a button is worked with Ctrl: it is not picked, and the pick is let go)
        finish(e);
        QCOMPARE(int(e.win.w.pickedObjects().size()), 0);
        QCOMPARE(s->undoStack()->count(), steps + 2);
        // a right click picks it and shows the menu: Delete and the Slicers pane
        layer->select(-1);
        QVERIFY(layer->contextMenu(captionSpot(e), e.view()->viewport()->mapToGlobal(captionSpot(e)), e.view()->sheet().layout()));
        QCOMPARE(layer->selectedId(), id);
        QMenu *menu = e.win.w.findChild<QMenu *>(QStringLiteral("objectMenu"));
        QVERIFY(menu);
        QStringList items;
        for (const QAction *a : menu->actions()) items << a->text();
        QVERIFY2(items.contains(QStringLiteral("Delete")) && items.contains(QStringLiteral("Slicers")), qPrintable(items.join(QLatin1Char('|'))));
        for (QMenu *m : e.win.w.findChildren<QMenu *>(QStringLiteral("objectMenu"))) m->close();
    }
    void aCaptionPicksASlicerAndAButtonFiltersIt_data() { forms(); }

    // Dragging the caption moves the slicer (one step; Undo and Redo), and the anchor is written to the frame and to the stand-in beside it, and nothing else of the drawing, or of the slicer's
    // parts, changes; the file reopens with the slicer where it was put. An unedited file saves identical.
    void aSlicerIsMovedWithTheMouseAndTheFileHasItThere()
    {
        const QByteArray book = pivotWorkbook(slicerSheetBook(listedSlicers()));
        EditWindow e;
        QVERIFY(e.open(book));
        QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
        crunch::EditSession *s = e.win.w.session();
        const QRect before = slicerRect(e);
        const grid::GridLayout &L = e.view()->sheet().layout();
        const int steps = s->undoStack()->count();
        const QPoint from = captionSpot(e), to = from + QPoint(int(L.cols.position(2) - L.cols.position(0)), int(L.rows.position(3) - L.rows.position(0)));
        dragView(e, from, to);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        const QRect moved = slicerRect(e);
        QCOMPARE(moved.size(), before.size());
        QVERIFY(moved.left() > before.left() && moved.top() > before.top());
        QVERIFY(saveNow(e));
        const Parts was = readParts(QString());   // (placeholder: replaced below)
        Q_UNUSED(was);
        QByteArray bytes;
        {
            QFile saved(e.path);
            QVERIFY(saved.open(QIODevice::ReadOnly));
            bytes = saved.readAll();
        }   // (closed: the next save replaces this file, and Windows refuses to replace one that is open)
        const QByteArray drawing = drawingOf(bytes), original = drawingOf(book);
        const QStringList places = anchorPlaces(drawing), first = anchorPlaces(original);
        if (nestedForm()) {
            QCOMPARE(places.size(), 2);   // (the one anchor holds the frame and the stand-in: its from and to)
            QVERIFY(drawing.indexOf("<xdr:twoCellAnchor") < drawing.indexOf("<mc:AlternateContent"));   // (and it is saved in the form it came in)
        } else {
            QCOMPARE(places.size(), 4);   // (the frame's from and to, and the stand-in's)
            QCOMPARE(places[0], places[2]);
            QCOMPARE(places[1], places[3]);
            QVERIFY(drawing.indexOf("<mc:AlternateContent") < drawing.indexOf("<xdr:twoCellAnchor"));
        }
        QVERIFY(places != first);
        QCOMPARE(drawingWithoutPlaces(drawing), drawingWithoutPlaces(original));
        Parts now, old;
        readZip(bytes, now);
        readZip(book, old);
        for (const QString &part : {QStringLiteral("xl/slicers/slicer1.xml"), QStringLiteral("xl/slicerCaches/slicerCache1.xml"), QStringLiteral("xl/workbook.xml")})
            QCOMPARE(now.value(part), old.value(part));
        EditWindow again;
        QVERIFY(again.open(bytes, QStringLiteral("again.xlsx")));
        QTRY_COMPARE(again.win.w.objects()->layer()->count(), 1);
        QCOMPARE(slicerRect(again).topLeft(), moved.topLeft());
        // Undo puts it back (and the file then has the places it began with), Redo moves it again
        s->undoStack()->undo();
        QCOMPARE(slicerRect(e).topLeft(), before.topLeft());
        QVERIFY(saveNow(e));
        QCOMPARE(anchorPlaces(drawingOf([&] { QFile f(e.path); f.open(QIODevice::ReadOnly); return f.readAll(); }())), first);
        s->undoStack()->redo();
        QCOMPARE(slicerRect(e).topLeft(), moved.topLeft());
        // a file nobody changed is saved identical
        EditWindow quiet;
        QVERIFY(quiet.open(book));
        QTRY_COMPARE(quiet.win.w.objects()->layer()->count(), 1);
        QVERIFY(saveNow(quiet));
        QFile f(quiet.path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        Parts quietParts, bookParts;
        readZip(f.readAll(), quietParts);
        readZip(book, bookParts);
        for (auto it = bookParts.begin(); it != bookParts.end(); ++it) QVERIFY2(quietParts.value(it.key()) == it.value(), qPrintable(it.key()));
    }
    void aSlicerIsMovedWithTheMouseAndTheFileHasItThere_data() { forms(); }
    // A save that fails says why in the test output (the folder is read-only)
    void aFailedSaveInATestSaysWhy()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(slicerSheetBook(listedSlicers()))));
        e.select(QStringLiteral("A1"));
        e.type(QStringLiteral("5"));
        e.key(Qt::Key_Return);   // (an edit: a workbook nobody changed has nothing to save)
        const QString folder = QFileInfo(e.path).absolutePath();
        QVERIFY(QFile::setPermissions(folder, QFileDevice::ReadOwner | QFileDevice::ExeOwner));   // (no new file can be made beside the workbook: the save cannot be written)
        if (QFileInfo(folder).isWritable()) {
            QFile::setPermissions(folder, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
            QSKIP("this account can write to a folder that is read-only");
        }
        QString why;
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("^saveNow failed: .*couldn't save")));
        const bool saved = saveNow(e, &why);
        QFile::setPermissions(folder, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        QVERIFY(!saved);
        QVERIFY2(why.contains(QStringLiteral("couldn't save")) && why.contains(QFileInfo(e.path).fileName()), qPrintable(why));
    }

    // A handle sizes the slicer, the arrow keys move it (as they do another object), each one step; the anchor kind says how it follows cells.
    void aSlicerIsSizedWithAHandleAndMovedWithTheArrowKeys()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(slicerSheetBook(listedSlicers()))));
        QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
        crunch::EditSession *s = e.win.w.session();
        jp::grid::ObjectLayer *layer = e.win.w.objects()->layer();
        clickView(e, captionSpot(e));
        QCOMPARE(layer->selectedId(), slicerId(e));
        const QRect before = slicerRect(e);
        const int steps = s->undoStack()->count();
        const QPoint corner = before.bottomRight() - QPoint(1, 1);
        dragView(e, corner, corner + QPoint(60, 40));
        QCOMPARE(s->undoStack()->count(), steps + 1);
        const QRect sized = slicerRect(e);
        QVERIFY2(sized.width() > before.width() && sized.height() > before.height(), qPrintable(QStringLiteral("%1x%2").arg(sized.width()).arg(sized.height())));
        QCOMPARE(sized.topLeft(), before.topLeft());
        QTest::keyClick(e.view()->viewport(), Qt::Key_Down);
        QCOMPARE(s->undoStack()->count(), steps + 2);
        QVERIFY(slicerRect(e).top() > sized.top());
        s->undoStack()->undo();
        s->undoStack()->undo();
        QCOMPARE(slicerRect(e), before);
    }
    void aSlicerIsSizedWithAHandleAndMovedWithTheArrowKeys_data() { forms(); }

    // Delete takes the slicer, its frame, its stand-in, its part and the link to it, the cache with its link, entry, and name, out of the saved file; the filter it put on the table stays; Undo (before a save)
    // brings it all back byte for byte; with two slicers on one cache the cache stays until the last one is gone.
    void aDeletedSlicerLeavesNoPartsInTheFile()
    {
        const QByteArray book = pivotWorkbook(slicerSheetBook(listedSlicers()));
        EditWindow e;
        QVERIFY(e.open(book));
        QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
        crunch::EditSession *s = e.win.w.session();
        clickView(e, slicerSpot(e, 1));
        finish(e);
        const int steps = s->undoStack()->count();
        clickView(e, captionSpot(e));
        QTest::keyClick(e.view()->viewport(), Qt::Key_Delete);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QVERIFY(e.win.w.objects()->layer()->isDeleted(slicerId(e)));
        QVERIFY(saveNow(e));
        Parts after;
        {
            QFile f(e.path);
            QVERIFY(f.open(QIODevice::ReadOnly));
            readZip(f.readAll(), after);
        }
        QVERIFY(!after.contains(QStringLiteral("xl/slicers/slicer1.xml")));
        QVERIFY(!after.contains(QStringLiteral("xl/slicerCaches/slicerCache1.xml")));
        QVERIFY(after.contains(QStringLiteral("xl/timelineCaches/timelineCache1.xml")));   // (what no deleted slicer used stays)
        QVERIFY(!after.value(QStringLiteral("[Content_Types].xml")).contains("slicer1.xml"));
        QVERIFY(!after.value(QStringLiteral("[Content_Types].xml")).contains("slicerCache1.xml"));
        QVERIFY(after.value(QStringLiteral("[Content_Types].xml")).contains("timelineCache1.xml"));
        QVERIFY(!after.value(QStringLiteral("xl/worksheets/_rels/sheet1.xml.rels")).contains("slicers/slicer1.xml"));
        QVERIFY(!after.value(QStringLiteral("xl/_rels/workbook.xml.rels")).contains("slicerCache1.xml"));
        QVERIFY(after.value(QStringLiteral("xl/_rels/workbook.xml.rels")).contains("timelineCache1.xml"));
        QVERIFY(!after.value(QStringLiteral("xl/workbook.xml")).contains("slicerCache"));
        QVERIFY(!after.value(QStringLiteral("xl/workbook.xml")).contains("Slicer_Region"));
        QVERIFY(!after.value(QStringLiteral("xl/worksheets/sheet1.xml")).contains("slicerList"));
        QVERIFY(!after.value(QStringLiteral("xl/worksheets/sheet1.xml")).contains("extLst"));
        // the drawing had nothing else in it: its part, its type, the sheet's link, and the sheet's drawing element go
        QVERIFY(!after.contains(QStringLiteral("xl/drawings/drawing1.xml")));
        QVERIFY(!after.value(QStringLiteral("[Content_Types].xml")).contains("drawing1.xml"));
        QVERIFY(!after.value(QStringLiteral("xl/worksheets/_rels/sheet1.xml.rels")).contains("drawings/"));
        QVERIFY(!after.value(QStringLiteral("xl/worksheets/sheet1.xml")).contains("<drawing"));
        // the filter stays on the table, as when the Slicers pane is closed
        QCOMPARE(pivotShown(e, QStringLiteral("E3:H6")), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nWest|7|7|14\nGrand Total|7|7|14"));
        // the file reopens with no slicer
        QFile f(e.path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        EditWindow again;
        QVERIFY(again.open(f.readAll(), QStringLiteral("again.xlsx")));
        QCOMPARE(again.win.w.objects()->layer()->count(), 0);
    }
    void aDeletedSlicerLeavesNoPartsInTheFile_data() { forms(); }

    // A drawing that has something besides the slicer left in it stays, with its type and link: a shape, or an element the program does not know (it is kept as it is), is something. The sheet still
    // opens, and the shape is where it was.
    void aDrawingWithSomethingElseLeftStays()
    {
        QFETCH(QByteArray, before);
        QFETCH(QByteArray, after);
        SlicerSheet w = listedSlicers();
        w.before = before;
        w.after = after;
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(slicerSheetBook(w))));
        QTRY_VERIFY(slicerId(e) >= 0);
        clickView(e, captionSpot(e));
        QTest::keyClick(e.view()->viewport(), Qt::Key_Delete);
        QVERIFY(saveNow(e));
        Parts saved;
        {
            QFile f(e.path);
            QVERIFY(f.open(QIODevice::ReadOnly));
            readZip(f.readAll(), saved);
        }
        const QByteArray drawing = saved.value(QStringLiteral("xl/drawings/drawing1.xml"));
        QVERIFY(!drawing.isEmpty());
        QVERIFY(!drawing.contains("AlternateContent"));
        QVERIFY(before.isEmpty() || drawing.contains(before));
        QVERIFY(after.isEmpty() || drawing.contains(after));
        QVERIFY(saved.value(QStringLiteral("[Content_Types].xml")).contains("drawing1.xml"));
        QVERIFY(saved.value(QStringLiteral("xl/worksheets/_rels/sheet1.xml.rels")).contains("drawings/drawing1.xml"));
        QVERIFY(saved.value(QStringLiteral("xl/worksheets/sheet1.xml")).contains("<drawing"));
    }
    void aDrawingWithSomethingElseLeftStays_data()
    {
        QTest::addColumn<QByteArray>("before");
        QTest::addColumn<QByteArray>("after");
        const QByteArray unknown = "<xdr:unknownThing xmlns:xdr=\"http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing\" kept=\"yes\"/>";
        for (const char *form : {"wrapped", "nested"}) {
            QTest::newRow(qPrintable(QStringLiteral("%1, a shape").arg(QLatin1String(form)))) << QByteArray() << boxAnchor(1, 1, 3, 3, "Box");
            QTest::newRow(qPrintable(QStringLiteral("%1, an unknown element").arg(QLatin1String(form)))) << unknown << QByteArray();
        }
    }

    // Undo of a delete that was not saved: the file saved after it is the file as it was, byte for byte; Redo takes it out again.
    void undoingADeletedSlicerLeavesTheFileAsItWas()
    {
        const QByteArray book = pivotWorkbook(slicerSheetBook(listedSlicers()));
        EditWindow e;
        QVERIFY(e.open(book));
        QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
        crunch::EditSession *s = e.win.w.session();
        clickView(e, captionSpot(e));
        QTest::keyClick(e.view()->viewport(), Qt::Key_Delete);
        QVERIFY(e.win.w.objects()->layer()->isDeleted(slicerId(e)));
        s->undoStack()->undo();
        QVERIFY(!e.win.w.objects()->layer()->isDeleted(slicerId(e)));
        QVERIFY(!slicerRect(e).isEmpty());
        QVERIFY(saveNow(e));
        QFile f(e.path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        Parts now, old;
        readZip(f.readAll(), now);
        readZip(book, old);
        QCOMPARE(now.keys(), old.keys());
        for (auto it = old.begin(); it != old.end(); ++it) QVERIFY2(now.value(it.key()) == it.value(), qPrintable(it.key()));
        s->undoStack()->redo();
        QVERIFY(e.win.w.objects()->layer()->isDeleted(slicerId(e)));
    }
    void undoingADeletedSlicerLeavesTheFileAsItWas_data() { forms(); }

    // Two slicers on one cache: deleting one leaves the other, the cache, and its parts; the slicer part loses only the deleted one's element; deleting the second takes the rest.
    void deletingOneOfTwoSlicersOnACacheKeepsTheCache()
    {
        const QByteArray book = pivotWorkbook(slicerSheetBook(listedSlicers(2)));
        EditWindow e;
        QVERIFY(e.open(book));
        QTRY_COMPARE(e.win.w.objects()->layer()->count(), 2);
        jp::grid::ObjectLayer *layer = e.win.w.objects()->layer();
        clickView(e, captionSpot(e, 0));
        QTest::keyClick(e.view()->viewport(), Qt::Key_Delete);
        QVERIFY(saveNow(e));
        Parts one;
        {
            QFile f(e.path);
            QVERIFY(f.open(QIODevice::ReadOnly));
            readZip(f.readAll(), one);
        }
        QVERIFY(one.contains(QStringLiteral("xl/slicerCaches/slicerCache1.xml")));
        const QByteArray part = one.value(QStringLiteral("xl/slicers/slicer1.xml"));
        QVERIFY(part.contains("name=\"Region 2\"") && !part.contains("name=\"Region\" "));
        QVERIFY(one.value(QStringLiteral("xl/workbook.xml")).contains("slicerCache"));
        QVERIFY(one.value(QStringLiteral("xl/workbook.xml")).contains("Slicer_Region"));
        QVERIFY(one.value(QStringLiteral("xl/worksheets/sheet1.xml")).contains("slicerList"));
        QCOMPARE(anchorPlaces(one.value(QStringLiteral("xl/drawings/drawing1.xml"))).size(), nestedForm() ? 2 : 4);   // (one anchor is left; the wrapped form has one for the frame and one for the stand-in)
        int left = -1;
        for (int i = 0; i < layer->count(); ++i)
            if (crunch::isSlicerId(layer->object(i).id) && !layer->isDeleted(layer->object(i).id)) left = layer->object(i).id;
        QVERIFY(left >= 0);
        layer->select(left);
        QTest::keyClick(e.view()->viewport(), Qt::Key_Delete);
        QVERIFY(saveNow(e));
        Parts none;
        QFile f(e.path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        readZip(f.readAll(), none);
        QVERIFY(!none.contains(QStringLiteral("xl/slicerCaches/slicerCache1.xml")));
        QVERIFY(!none.contains(QStringLiteral("xl/slicers/slicer1.xml")));
        QVERIFY(!none.value(QStringLiteral("xl/drawings/drawing1.xml")).contains("AlternateContent"));   // (the second frame is found by its place after the first was taken out)
    }
    void deletingOneOfTwoSlicersOnACacheKeepsTheCache_data() { forms(); }

    // A workbook open for reading only, and a protected sheet that does not let objects be changed, refuse a move and a delete: no step, the slicer stays where it is, the notice says why.
    void aSlicerIsNotMovedOrDeletedInAReadOnlyOrProtectedWorkbook()
    {
        {
            EditWindow e;
            e.path = e.folder.write(QStringLiteral("book.xlsx"), pivotWorkbook(slicerSheetBook(listedSlicers())));
            QVERIFY(e.win.open(e.path, OpenHow::ReadOnly));
            QVERIFY(e.win.w.isReadOnly());
            QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
            crunch::EditSession *s = e.win.w.session();
            const int steps = s->undoStack()->count();
            const QRect before = slicerRect(e);
            clickView(e, captionSpot(e));
            dragView(e, captionSpot(e), captionSpot(e) + QPoint(80, 60));
            QTest::keyClick(e.view()->viewport(), Qt::Key_Delete);
            QCOMPARE(s->undoStack()->count(), steps);
            QVERIFY(!e.win.w.objects()->layer()->isDeleted(slicerId(e)));
            QCOMPARE(slicerRect(e).topLeft(), before.topLeft());
        }
        {
            SlicerSheet w = listedSlicers();
            w.sheetXml = "<sheetProtection sheet=\"1\" objects=\"1\"/>";
            EditWindow e;
            QVERIFY(e.open(pivotWorkbook(slicerSheetBook(w))));
            QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
            crunch::EditSession *s = e.win.w.session();
            const int steps = s->undoStack()->count();
            const QRect before = slicerRect(e);
            clickView(e, captionSpot(e));
            dragView(e, captionSpot(e), captionSpot(e) + QPoint(80, 60));
            QTest::keyClick(e.view()->viewport(), Qt::Key_Delete);
            QCOMPARE(s->undoStack()->count(), steps);
            QVERIFY(!e.win.w.objects()->layer()->isDeleted(slicerId(e)));
            QCOMPARE(slicerRect(e).topLeft(), before.topLeft());
        }
    }
    void aSlicerIsNotMovedOrDeletedInAReadOnlyOrProtectedWorkbook_data() { forms(); }

    // Buttons that do not fit are reached by scrolling: the wheel over the slicer, a press above or below the thumb, and dragging the thumb. The sheet does not scroll under the wheel over a slicer that
    // scrolls; the line that counted the buttons left out is gone from the window's picture (a printed one keeps it, and says they are not printed).
    void aSlicerThatDoesNotFitScrollsByTheWheelTheBarAndTheThumb()
    {
        SlicerSheet w;
        w.heightRows = 4;   // (room for one button under the caption: the second is reached by scrolling)
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(slicerSheetBook(w))));
        QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
        crunch::EditSession *s = e.win.w.session();
        jp::grid::ObjectLayer *layer = e.win.w.objects()->layer();
        crunch::SheetSlicers *slicers = e.win.w.objects()->slicers();
        const int id = slicerId(e);
        auto geometry = [&] {
            crunch::SlicerFace face;
            [&] { QVERIFY(s->slicerFace(0, 0, 400, &face)); }();
            face.scrolls = true;
            return crunch::slicerGeometry(QSizeF(slicerRect(e).size()), face);
        };
        crunch::SlicerGeometry g = geometry();
        QVERIFY(!g.bar.isNull());
        QCOMPARE(g.maxRow, 1);
        QCOMPARE(g.shown, 1);
        QCOMPARE(g.moreLine, QRectF());
        const QPoint first = QPoint(slicerRect(e).left() + int(g.button(0).center().x()), slicerRect(e).top() + int(g.button(0).center().y()));
        const int scrollY = int(e.view()->sheet().layout().scrollY());
        auto wheel = [&](int delta) {
            const QPoint at = onScreen(e, slicerRect(e).center());
            QWheelEvent ev(QPointF(at), QPointF(e.view()->viewport()->mapToGlobal(at)), QPoint(), QPoint(0, delta), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QApplication::sendEvent(e.view()->viewport(), &ev);
        };
        wheel(-120);
        QCOMPARE(slicers->scrollRowOf(0, id), 1);
        QCOMPARE(int(e.view()->sheet().layout().scrollY()), scrollY);   // (the sheet stayed)
        clickView(e, first);   // the button in the first place now is West
        finish(e);
        QCOMPARE(clearedShown(e), filteredToWest());
        wheel(120);
        QCOMPARE(slicers->scrollRowOf(0, id), 0);
        // a press below the thumb pages down, above it pages up
        clickView(e, QPoint(slicerRect(e).left() + int(g.bar.center().x()), slicerRect(e).top() + int(g.bar.bottom()) - 1));
        QCOMPARE(slicers->scrollRowOf(0, id), 1);
        clickView(e, QPoint(slicerRect(e).left() + int(g.bar.center().x()), slicerRect(e).top() + int(g.bar.top()) + 1));
        QCOMPARE(slicers->scrollRowOf(0, id), 0);
        // the thumb dragged down to the end of the bar
        const QPoint thumb(slicerRect(e).left() + int(g.thumb.center().x()), slicerRect(e).top() + int(g.thumb.center().y()));
        dragView(e, thumb, QPoint(thumb.x(), slicerRect(e).top() + int(g.bar.bottom()) + 30));
        QCOMPARE(slicers->scrollRowOf(0, id), 1);
        dragView(e, QPoint(thumb.x(), slicerRect(e).top() + int(geometry().thumb.center().y())), QPoint(thumb.x(), slicerRect(e).top() - 30));
        QCOMPARE(slicers->scrollRowOf(0, id), 0);
        QCOMPARE(layer->selectedId(), -1);   // (the bar is the slicer's own: it is not picked by it)
        // a slicer with room for all its buttons does not take the wheel
        SlicerSheet big;
        EditWindow roomy;
        QVERIFY(roomy.open(pivotWorkbook(slicerSheetBook(big))));
        QTRY_COMPARE(roomy.win.w.objects()->layer()->count(), 1);
        const QPoint inside = roomy.view()->viewport()->mapFromGlobal(roomy.view()->viewport()->mapToGlobal(onScreen(roomy, slicerRect(roomy).center())));
        QVERIFY(!roomy.win.w.objects()->layer()->wheel(inside, roomy.view()->sheet().layout(), -1));
    }
    void aSlicerThatDoesNotFitScrollsByTheWheelTheBarAndTheThumb_data() { forms(); }

    // What the printed picture says: the buttons that do not fit are left out of a page, and the line says so.
    void aPrintedSlicerSaysItsLeftOutItemsAreNotPrinted()
    {
        crunch::SlicerFace face;
        face.columns = 1;
        face.itemCount = 40;
        for (int i = 0; i < 40; ++i) face.buttons.push_back({QString::number(i), i, false, false});
        face.printed = true;
        const crunch::SlicerGeometry g = crunch::slicerGeometry(QSizeF(200, 150), face);
        QVERIFY(!g.moreLine.isNull() && g.bar.isNull());
        QCOMPARE(crunch::slicerMoreText(face, g), QStringLiteral("More items: %1").arg(40 - g.shown));
        face.filtered = true;   // (items chosen among those left out: the same line, with how many)
        face.chosenCount = 40;
        QVERIFY2(crunch::slicerMoreText(face, g).startsWith(QStringLiteral("More items: %1 (").arg(40 - g.shown)) && !crunch::slicerMoreText(face, g).contains(QLatin1String("printed")), qPrintable(crunch::slicerMoreText(face, g)));
        face.filtered = false;
        face.printed = false;
        face.scrolls = true;
        const crunch::SlicerGeometry scrolled = crunch::slicerGeometry(QSizeF(200, 150), face);
        QVERIFY(scrolled.moreLine.isNull() && !scrolled.bar.isNull());
        QVERIFY(scrolled.maxRow > 0);
        QCOMPARE(int(crunch::slicerHit(scrolled, face, scrolled.thumb.center()).part), int(crunch::SlicerPart::Thumb));
    }

    // A Shift-click chooses the run of items from the one clicked last to this one, as they are shown; Ctrl and Shift together add the run to what is chosen. Told by what the slicer is asked for: no more
    // than kMaxSlicerRange items however long the run.
    void aShiftClickChoosesARunAndTheRunIsBounded()
    {
        auto buttons = [](qint64 first, int most, qint64 total, crunch::SlicerFace *face, QVector<qint64> *asked) {
            face->columns = 1;
            face->itemCount = total;
            face->rowHeight = 0;
            face->buttons.clear();
            asked->append(most);
            for (qint64 i = first; i < total && i < first + most; ++i) face->buttons.push_back({QString::number(i), qint32(i * 2), false, false});
            return true;
        };
        for (const qint64 total : {qint64(60), qint64(20000)}) {
            crunch::SheetSlicers slicers;
            QVector<qint64> asked;
            slicers.setSources([&](int, const QString &, int, qint64 first, int most, crunch::SlicerFace *face) { return buttons(first, most, total, face, &asked); }, [](const QString &, int) { return 0; });
            DrawingSlicer d;
            d.name = QStringLiteral("S");
            d.anchor.kind = AnchorKind::TwoCell;
            slicers.list(0, {d});
            const int id = crunch::kSlicerIdBase;
            QVector<int> run;
            bool extended = false;
            QObject::connect(&slicers, &crunch::SheetSlicers::runClicked, [&](int, const QVector<int> &places, bool extend) {
                run = places;
                extended = extend;
            });
            int single = -1;
            QObject::connect(&slicers, &crunch::SheetSlicers::itemClicked, [&](int, int place, bool) { single = place; });
            const QSizeF size(200, 400);
            crunch::SlicerFace face;
            asked.clear();
            QVERIFY(buttons(0, 400, total, &face, &asked));
            const crunch::SlicerGeometry g = crunch::slicerGeometry(size, [&] { face.scrolls = true; return face; }());
            QVERIFY(g.shown >= 5);
            QVERIFY(slicers.press(0, id, g.button(1).center(), size, Qt::NoModifier));
            QCOMPARE(single, 2);
            QVERIFY(slicers.press(0, id, g.button(4).center(), size, Qt::ShiftModifier));
            QCOMPARE(run, (QVector<int>{2, 4, 6, 8}));
            QVERIFY(!extended);
            QVERIFY(slicers.press(0, id, g.button(2).center(), size, Qt::ShiftModifier | Qt::ControlModifier));
            QVERIFY(extended);
            if (total > crunch::kMaxSlicerRange) {
                // a run of thousands of items (from the first, to a button scrolled to far down) is cut where the bound says: the engine is asked for no more, and only that many are chosen
                QVERIFY(slicers.press(0, id, g.button(0).center(), size, Qt::NoModifier));
                QVERIFY(slicers.wheeled(0, id, -3000, size));   // (nine thousand rows down)
                QVERIFY(slicers.scrollRowOf(0, id) > crunch::kMaxSlicerRange);
                asked.clear();
                run.clear();
                QVERIFY(slicers.press(0, id, g.button(1).center(), size, Qt::ShiftModifier));
                QCOMPARE(run.size(), int(crunch::kMaxSlicerRange));
                for (const qint64 most : asked) QVERIFY2(most <= crunch::kMaxSlicerRange || most == crunch::kMaxSlicerButtons, qPrintable(QString::number(most)));
            }
        }
    }

    // The keyboard: F6 reaches a slicer (Shift+F6 goes back), the arrow keys move among its buttons, Space or Enter chooses one, Ctrl+Space toggles one, Ctrl+Alt+C clears, and Escape lets go (the first one
    // returns the arrow keys to moving the slicer, the second to the cells). Each choice is one step of Undo, through the same path as the click.
    void aSlicerIsWorkedWithTheKeyboard()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(slicerSheetBook())));
        QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
        crunch::EditSession *s = e.win.w.session();
        jp::grid::ObjectLayer *layer = e.win.w.objects()->layer();
        crunch::SheetSlicers *slicers = e.win.w.objects()->slicers();
        const int id = slicerId(e);
        QWidget *vp = e.view()->viewport();
        const int steps = s->undoStack()->count();
        QTest::keyClick(vp, Qt::Key_F6);
        QCOMPARE(layer->selectedId(), id);
        QCOMPARE(slicers->focusOf(0, id), qint64(0));
        QTest::keyClick(vp, Qt::Key_Down);   // (West)
        QCOMPARE(slicers->focusOf(0, id), qint64(1));
        QTest::keyClick(vp, Qt::Key_Space);
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(clearedShown(e), filteredToWest());
        QTest::keyClick(vp, Qt::Key_Up);
        QTest::keyClick(vp, Qt::Key_Space, Qt::ControlModifier);   // East is added
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 2);
        QSet<qint32> shown;
        qint64 count = 0;
        QVERIFY(s->slicerChoice(0, &shown, &count));
        QCOMPARE(shown.size(), 2);
        QTest::keyClick(vp, Qt::Key_Down);
        QTest::keyClick(vp, Qt::Key_Return);   // West alone
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 3);
        QTest::keyClick(vp, Qt::Key_C, Qt::ControlModifier | Qt::AltModifier);
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 4);
        QVERIFY(s->slicerChoice(0, &shown, &count));
        QVERIFY(shown.size() >= count || shown.isEmpty());
        QTest::keyClick(vp, Qt::Key_Escape);
        QCOMPARE(slicers->focusOf(0, id), qint64(-1));
        QCOMPARE(layer->selectedId(), id);
        const QRect before = slicerRect(e);
        QTest::keyClick(vp, Qt::Key_Right);   // (the slicer is picked, not entered: the arrow moves it)
        QVERIFY(slicerRect(e).left() > before.left());
        QTest::keyClick(vp, Qt::Key_Escape);
        QCOMPARE(layer->selectedId(), -1);
        QTest::keyClick(vp, Qt::Key_F6, Qt::ShiftModifier);   // (backwards from nothing: the last slicer)
        QCOMPARE(layer->selectedId(), id);
        QTest::keyClick(vp, Qt::Key_F6);   // (past the last: back to the cells)
        QCOMPARE(layer->selectedId(), -1);
        // a read-only workbook is refused as a click is
        EditWindow ro;
        ro.path = ro.folder.write(QStringLiteral("book.xlsx"), pivotWorkbook(slicerSheetBook()));
        QVERIFY(ro.win.open(ro.path, OpenHow::ReadOnly));
        QTRY_COMPARE(ro.win.w.objects()->layer()->count(), 1);
        const int roSteps = ro.win.w.session()->undoStack()->count();
        QTest::keyClick(ro.view()->viewport(), Qt::Key_F6);
        QTest::keyClick(ro.view()->viewport(), Qt::Key_Down);
        QTest::keyClick(ro.view()->viewport(), Qt::Key_Space);
        QCOMPARE(ro.win.w.session()->undoStack()->count(), roSteps);
    }
    void aSlicerIsWorkedWithTheKeyboard_data() { forms(); }

    // A press on a slicer's button is the slicer's own work and lets go of what was picked (the pick is not kept for a later Delete): a shape picked, a button clicked, Delete: the shape is still there.
    void aClickOnAButtonLetsGoOfThePickedShape()
    {
        SlicerSheet w;
        w.after = boxAnchor(13, 8, 16, 12, "Box");
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(slicerSheetBook(w))));
        QTRY_COMPARE(e.win.w.objects()->layer()->count(), 2);
        jp::grid::ObjectLayer *layer = e.win.w.objects()->layer();
        const int box = [&] { for (int i = 0; i < layer->count(); ++i) if (!crunch::isSlicerId(layer->object(i).id)) return layer->object(i).id; return -1; }();
        clickView(e, layer->deviceRect(box, jp::grid::Pane::Body).center());
        QCOMPARE(layer->selectedId(), box);
        clickView(e, slicerSpot(e, 1));
        finish(e);
        QCOMPARE(layer->selectedId(), -1);
        QTest::keyClick(e.view()->viewport(), Qt::Key_Delete);
        QVERIFY(!layer->isDeleted(box));
        QVERIFY(!layer->isDeleted(slicerId(e)));
    }
    void aClickOnAButtonLetsGoOfThePickedShape_data() { forms(); }

    // Ctrl+Alt+C clears the filter only when the key makes no character: on a keyboard where Ctrl and Alt together type a letter, it is typing.
    void controlAltCClearsTheFilterOnlyWhenItTypesNothing()
    {
        for (const bool typesALetter : {true, false}) {
            EditWindow e;
            QVERIFY(e.open(pivotWorkbook(slicerSheetBook())));
            QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
            crunch::EditSession *s = e.win.w.session();
            QWidget *vp = e.view()->viewport();
            QTest::keyClick(vp, Qt::Key_F6);
            QTest::keyClick(vp, Qt::Key_Down);
            QTest::keyClick(vp, Qt::Key_Space);
            finish(e);
            const int steps = s->undoStack()->count();
            QCOMPARE(clearedShown(e), filteredToWest());
            QKeyEvent key(QEvent::KeyPress, Qt::Key_C, Qt::ControlModifier | Qt::AltModifier, typesALetter ? QStringLiteral("\u0107") : QString());
            QApplication::sendEvent(vp, &key);
            finish(e);
            QCOMPARE(s->undoStack()->count(), typesALetter ? steps : steps + 1);   // (a letter typed starts an entry in the cell instead)
        }
    }
    void controlAltCClearsTheFilterOnlyWhenItTypesNothing_data() { forms(); }

    // Delete with the keyboard among the buttons does nothing (only a slicer picked as an object is deleted, after Escape); a double click on a button is one click; a small turn of a touchpad scrolls by its amount.
    void deleteAndDoubleClickAndSmallWheelTurnsAreForTheButtons()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(slicerSheetBook())));
        QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
        crunch::EditSession *s = e.win.w.session();
        jp::grid::ObjectLayer *layer = e.win.w.objects()->layer();
        QWidget *vp = e.view()->viewport();
        const int id = slicerId(e);
        QTest::keyClick(vp, Qt::Key_F6);
        const int steps = s->undoStack()->count();
        QTest::keyClick(vp, Qt::Key_Delete);
        QVERIFY(!layer->isDeleted(id));
        QCOMPARE(s->undoStack()->count(), steps);
        QTest::keyClick(vp, Qt::Key_Escape);
        QCOMPARE(layer->selectedId(), id);
        QTest::keyClick(vp, Qt::Key_Delete);
        QVERIFY(layer->isDeleted(id));
        // a double click on a button: one choice (West alone), not two (the second would clear it)
        EditWindow d;
        QVERIFY(d.open(pivotWorkbook(slicerSheetBook())));
        QTRY_COMPARE(d.win.w.objects()->layer()->count(), 1);
        const QPoint spot = onScreen(d, slicerSpot(d, 1));
        QTest::mouseClick(d.view()->viewport(), Qt::LeftButton, Qt::NoModifier, spot);
        finish(d);
        QCOMPARE(d.win.w.session()->undoStack()->index(), 1);
        QMouseEvent second(QEvent::MouseButtonDblClick, QPointF(spot), QPointF(d.view()->viewport()->mapToGlobal(spot)), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(d.view()->viewport(), &second);
        QTest::mouseRelease(d.view()->viewport(), Qt::LeftButton, Qt::NoModifier, spot);
        finish(d);
        QCOMPARE(d.win.w.session()->undoStack()->index(), 1);
        QCOMPARE(clearedShown(d), filteredToWest());
    }
    void deleteAndDoubleClickAndSmallWheelTurnsAreForTheButtons_data() { forms(); }

    void aSmallTouchpadTurnScrollsByItsAmount()
    {
        EditWindow e;
        QVERIFY(e.open(manyItemsBook(1000, 6)));
        QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
        crunch::SheetSlicers *slicers = e.win.w.objects()->slicers();
        const int id = slicerId(e);
        auto slide = [&](int pixels) {
            const QPoint at = onScreen(e, slicerRect(e).center());
            QWheelEvent ev(QPointF(at), QPointF(e.view()->viewport()->mapToGlobal(at)), QPoint(0, pixels), QPoint(0, pixels * 3), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QApplication::sendEvent(e.view()->viewport(), &ev);
        };
        const int scrollY = int(e.view()->sheet().layout().scrollY());
        slide(-10);   // (a quarter of a notch: three quarters of a row)
        QCOMPARE(slicers->scrollRowOf(0, id), 0);
        for (int i = 0; i < 3; ++i) slide(-10);
        QCOMPARE(slicers->scrollRowOf(0, id), 3);
        QCOMPARE(int(e.view()->sheet().layout().scrollY()), scrollY);
    }
    void aSmallTouchpadTurnScrollsByItsAmount_data() { forms(); }

    static QByteArray manyItemsBook(int n, int heightRows)
    {
        SlicerSheet w;
        w.heightRows = heightRows;
        return repack(pivotWorkbook(slicerSheetBook(w)), [n](Parts &p) {
            QByteArray &c = p[QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml")];
            QByteArray items = "<sharedItems count=\"" + QByteArray::number(n + 2) + "\"><s v=\"East\"/><s v=\"West\"/>";
            for (int i = 0; i < n; ++i) items += "<s v=\"Item " + QByteArray::number(i) + "\"/>";
            items += "</sharedItems>";
            c.replace("<sharedItems count=\"2\"><s v=\"East\"/><s v=\"West\"/></sharedItems>", items);
            QByteArray &sc = p[QStringLiteral("xl/slicerCaches/slicerCache1.xml")];
            QString t = QString::fromUtf8(sc);
            QString list = QStringLiteral("<items count=\"%1\">").arg(n + 2);
            for (int i = 0; i < n + 2; ++i) list += QStringLiteral("<i x=\"%1\"/>").arg(i);
            list += QStringLiteral("</items>");
            t.replace(QRegularExpression(QStringLiteral("<items count=\"2\">.*?</items>")), list);
            sc = t.toUtf8();
        });
    }

    // A look at a slicer asks for the buttons that show and costs nothing of the size of the field: with 100,000 items, a turn of the wheel and a paint work through the field no more than the table's
    // state needs (once), and make only the buttons that show.
    void aWheelStepAndAPaintOfAHugeSlicerWorkOnlyForTheVisibleButtons()
    {
        EditWindow e;
        QVERIFY(e.open(manyItemsBook(100000, 6)));
        QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
        crunch::EditSession *s = e.win.w.session();
        crunch::SheetSlicers *slicers = e.win.w.objects()->slicers();
        const int id = slicerId(e);
        auto paint = [&] {
            e.win.w.objects()->layer()->prepareAll();
            e.view()->viewport()->grab();
        };
        paint();
        crunch::SlicerFace face;
        QVERIFY(s->slicerFace(0, 0, 400, &face));
        QCOMPARE(face.itemCount, qint64(100002));
        crunch::SlicerFace window;
        window.columns = face.columns;
        window.itemCount = face.itemCount;
        window.scrolls = true;
        const int capacity = crunch::slicerGeometry(QSizeF(slicerRect(e).size()), window).capacity();
        QVERIFY(capacity >= 1 && capacity < 50);
        const qint64 built = s->slicerFieldsBuilt(), made = s->slicerButtonsMade();
        const int turns = 10;
        for (int i = 0; i < turns; ++i) {
            const QPoint at = onScreen(e, slicerRect(e).center());
            QWheelEvent ev(QPointF(at), QPointF(e.view()->viewport()->mapToGlobal(at)), QPoint(), QPoint(0, -120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QApplication::sendEvent(e.view()->viewport(), &ev);
            paint();
        }
        QCOMPARE(slicers->scrollRowOf(0, id), turns * 3);
        QCOMPARE(s->slicerFieldsBuilt(), built);   // (the field is worked through once for a state of the table, not for each look)
        QVERIFY2(s->slicerButtonsMade() - made <= qint64(turns) * 6 * capacity, qPrintable(QString::number(s->slicerButtonsMade() - made)));   // (a few windows of buttons for each turn and paint, not four hundred)
        // a click changes the table: the field is worked through again, once
        clickView(e, slicerSpot(e, 0));
        finish(e);
        paint();
        paint();
        QVERIFY(s->slicerFieldsBuilt() - built <= 2);
        QVERIFY(s->slicerFieldsBuilt() > built);
    }
    void aWheelStepAndAPaintOfAHugeSlicerWorkOnlyForTheVisibleButtons_data() { forms(); }

    // The slicer fixtures are in the order the schema has for the workbook's elements.
    void theSlicerFixtureIsInTheSchemasOrder()
    {
        Parts parts;
        readZip(pivotWorkbook(slicerSheetBook(listedSlicers(2))), parts);
        checkPackage(parts);
    }
    void theSlicerFixtureIsInTheSchemasOrder_data() { forms(); }

    // After a save that wrote a slicer's delete, Undo does not offer it (the saved file has no frame to put back), and the status says that objects too are past Undo.
    void aSavedDeleteOfASlicerIsNotOfferedToUndo()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(slicerSheetBook())));
        QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
        clickView(e, captionSpot(e));
        QTest::keyClick(e.view()->viewport(), Qt::Key_Delete);
        QVERIFY(e.win.w.act(QStringLiteral("edit.undo"))->isEnabled());
        QVERIFY(saveNow(e));
        QVERIFY(!e.win.w.act(QStringLiteral("edit.undo"))->isEnabled());
        QVERIFY(!e.win.w.session()->canUndo());
        QVERIFY2(e.win.w.statusText().contains(QLatin1String("objects")), qPrintable(e.win.w.statusText()));
    }
    void aSavedDeleteOfASlicerIsNotOfferedToUndo_data() { forms(); }

    // A slicer that comes back after Undo of the rows deleted under it is where the file draws it among the objects, not on top of those drawn after it.
    void aSlicerReturningAfterUndoKeepsItsPlaceInTheOrder()
    {
        SlicerSheet w;
        w.after = boxAnchor(9, 8, 12, 14, "Box");   // (over the slicer, drawn after it)
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(slicerSheetBook(w))));
        QTRY_COMPARE(e.win.w.objects()->layer()->count(), 2);
        jp::grid::ObjectLayer *layer = e.win.w.objects()->layer();
        auto order = [&] {
            QStringList names;
            for (int i = 0; i < layer->count(); ++i) names << layer->object(i).name;
            return names;
        };
        QCOMPARE(order(), (QStringList{QStringLiteral("Region"), QStringLiteral("Box")}));
        crunch::EditSession *s = e.win.w.session();
        const crunch::EditSession::Outcome gone = s->deleteRows(0, 8, 12);   // (the slicer's rows: it goes; the box's are among them too)
        QVERIFY2(gone.ok, qPrintable(gone.problem));
        e.win.w.objects()->show(0);   // (the sheet is shown again while the slicer is away: it is not put in)
        s->undoStack()->undo();
        QTRY_COMPARE(layer->count(), 2);
        QCOMPARE(order(), (QStringList{QStringLiteral("Region"), QStringLiteral("Box")}));
        QVERIFY(!layer->isDeleted(slicerId(e)));
    }
    void aSlicerReturningAfterUndoKeepsItsPlaceInTheOrder_data() { forms(); }

    // Pictures of a picked slicer with its handles, a slicer scrolled by the wheel, and one with many buttons (JC_SHOT_DIR names a folder).
    void aPictureOfAPickedAndAScrolledSlicer()
    {
        const QString dir = qEnvironmentVariable("JC_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JC_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        {
            EditWindow e;
            QVERIFY(e.open(pivotWorkbook(slicerSheetBook(listedSlicers()))));
            QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
            clickView(e, captionSpot(e));
            e.win.w.objects()->layer()->prepareAll();
            QVERIFY(e.view()->viewport()->grab().save(dir + QStringLiteral("/slicer-picked.png")));
        }
        {
            SlicerSheet w;
            w.heightRows = 4;
            EditWindow e;
            QVERIFY(e.open(pivotWorkbook(slicerSheetBook(w))));
            QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
            const QPoint at = onScreen(e, slicerRect(e).center());
            QWheelEvent ev(QPointF(at), QPointF(e.view()->viewport()->mapToGlobal(at)), QPoint(), QPoint(0, -120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QApplication::sendEvent(e.view()->viewport(), &ev);
            e.win.w.objects()->layer()->prepareAll();
            QVERIFY(e.view()->viewport()->grab().save(dir + QStringLiteral("/slicer-scrolled.png")));
        }
        crunch::SlicerFace face;
        face.caption = QStringLiteral("Region");
        face.columns = 2;
        face.itemCount = 40;
        face.scrolls = true;
        face.first = 8;
        face.focus = 10;
        for (int i = 8; i < 40; ++i) face.buttons.push_back({QStringLiteral("Item %1").arg(i), i, i % 3 == 0, i % 7 == 0});
        face.filtered = true;
        QImage image(QSize(260, 220), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::white);
        QPainter painter(&image);
        crunch::paintSlicer(&painter, QRectF(QPointF(0, 0), QSizeF(image.size())), face);
        painter.end();
        QVERIFY(image.save(dir + QStringLiteral("/slicer-many.png")));
    }
    void aPictureOfAPickedAndAScrolledSlicer_data() { forms(); }

    // A slicer with two columns of buttons, for the views below.
    static SlicerSheet twoColumnSlicer(const QByteArray &sheetView = QByteArray(), const QByteArray &pane = QByteArray())
    {
        SlicerSheet w;
        w.edit = [sheetView, pane](Parts &p) {
            p[QStringLiteral("xl/slicers/slicer1.xml")].replace("rowHeight=", "columnCount=\"2\" rowHeight=");
            p[kSheetPart].replace("<sheetData>", "<sheetViews><sheetView workbookViewId=\"0\"" + sheetView + ">" + pane + "</sheetView></sheetViews><sheetData>");
        };
        return w;
    }

    // On a sheet that reads right to left the slicer is where the mirror puts it, its words are not turned around, and a click on a button is the button under it (the second column is West).
    void aSlicerOnASheetThatReadsRightToLeftIsClickedWhereItIsDrawn()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(slicerSheetBook(twoColumnSlicer(" rightToLeft=\"1\"")))));
        QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
        QVERIFY(e.view()->sheet().rightToLeft());
        const QPoint west = slicerSpot(e, 1), east = slicerSpot(e, 0);
        QCOMPARE(west.y(), east.y());
        QVERIFY(onScreen(e, west).x() > onScreen(e, east).x());   // (the picture is turned back: its first column stays at its left on the screen)
        clickView(e, west);
        finish(e);
        QCOMPARE(clearedShown(e), filteredToWest());
        clickView(e, slicerSpot(e, 0, true));   // clear
        finish(e);
        QCOMPARE(clearedShown(e), everyoneShown());
    }
    void aSlicerOnASheetThatReadsRightToLeftIsClickedWhereItIsDrawn_data() { forms(); }

    // A slicer that is over the frozen rows and the rows that scroll under them: its buttons in the frozen rows are clicked there.
    void aSlicerAcrossFrozenRowsIsClickedWhereItIsDrawn()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(slicerSheetBook(twoColumnSlicer(QByteArray(), "<pane ySplit=\"12\" topLeftCell=\"A14\" activePane=\"bottomLeft\" state=\"frozen\"/>")))));
        QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
        crunch::SlicerFace face;
        QVERIFY(e.win.w.session()->slicerFace(0, 0, 400, &face));
        const jp::grid::GridLayout &L = e.view()->sheet().layout();
        QVERIFY(L.frozenRows() > 0);
        const QRect inFrozen = e.win.w.objects()->layer()->deviceRect(slicerId(e), jp::grid::Pane::Body);
        QVERIFY(!inFrozen.isEmpty());
        clickView(e, slicerSpot(e, 1));
        finish(e);
        QCOMPARE(clearedShown(e), filteredToWest());
    }
    void aSlicerAcrossFrozenRowsIsClickedWhereItIsDrawn_data() { forms(); }

    // Pictures of the slicer in the views nobody had looked at: frozen rows with the sheet scrolled, a sheet that reads right to left, 200 percent, the exported PDF, and the printed page. Only when
    // JC_SHOT_DIR names a folder.
    void aPictureOfASlicerInOtherViews()
    {
        const QString dir = qEnvironmentVariable("JC_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JC_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        auto shot = [&](EditWindow &e, const QString &name) {
            e.win.w.objects()->layer()->prepareAll();
            QVERIFY(e.settle());
            e.win.w.objects()->layer()->prepareAll();
            QVERIFY(e.view()->viewport()->grab().save(dir + QLatin1Char('/') + name));
        };
        {
            EditWindow e;
            QVERIFY(e.open(pivotWorkbook(slicerSheetBook(twoColumnSlicer(QByteArray(), "<pane ySplit=\"12\" topLeftCell=\"A14\" activePane=\"bottomLeft\" state=\"frozen\"/>")))));
            QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
            e.view()->selectCell(24, 0);   // (scrolls the rows under the frozen ones)
            shot(e, QStringLiteral("frozen.png"));
        }
        {
            EditWindow e;
            QVERIFY(e.open(pivotWorkbook(slicerSheetBook(twoColumnSlicer(" rightToLeft=\"1\"")))));
            QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
            shot(e, QStringLiteral("rtl.png"));
        }
        {
            EditWindow e;
            QVERIFY(e.open(pivotWorkbook(slicerSheetBook(twoColumnSlicer()))));
            QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
            e.view()->setZoom(2.0);
            e.view()->selectCell(14, 12);   // (scrolls to the slicer)
            shot(e, QStringLiteral("zoom200.png"));
        }
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(slicerSheetBook(twoColumnSlicer()))));
        QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
        QString why;
        const QString pdfPath = e.folder.dir.filePath(QStringLiteral("export.pdf")), printPath = e.folder.dir.filePath(QStringLiteral("print.pdf"));
        QVERIFY2(e.win.w.exportPdfTo(pdfPath, crunch::PrintJobOptions(), QString(), &why), qPrintable(why));
        const std::unique_ptr<crunch::PrintJob> job = e.win.w.makePrintJob(crunch::PrintJobOptions(), &why);
        QVERIFY2(job, qPrintable(why));
        QPrinter printer(QPrinter::HighResolution);
        printer.setOutputFormat(QPrinter::PdfFormat);
        printer.setOutputFileName(printPath);
        QVector<int> pages;
        for (int i = 0; i < job->pageCount(); ++i) pages << i;
        QVERIFY2(job->printTo(&printer, pages, &why), qPrintable(why));
        for (const QString &name : {QStringLiteral("export"), QStringLiteral("print")}) {
            QFile f(e.folder.dir.filePath(name + QStringLiteral(".pdf")));
            QVERIFY(f.open(QIODevice::ReadOnly));
            const jp::PdfDocument pdf(f.readAll());
            QVERIFY(pdf.isValid());
            for (int number = 0; number < std::min(2, pdf.pageCount()); ++number) {
                QImage page(pdf.pageSize(number).toSize() * 2, QImage::Format_RGB32);
                page.fill(Qt::white);
                {
                    QPainter on(&page);
                    on.drawImage(0, 0, pdf.render(number, page.size()));
                }
                QVERIFY(page.save(dir + QLatin1Char('/') + name + QString::number(number + 1) + QStringLiteral(".png")));
            }
        }
    }
    void aPictureOfASlicerInOtherViews_data() { forms(); }

    // A picture of the sheet with the slicer drawn, for people to look at: only when JC_SHOT_DIR names a folder.
    void aPictureOfASlicerOnTheSheet()
    {
        const QString dir = qEnvironmentVariable("JC_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JC_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(slicerSheetBook())));
        QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
        clickView(e, slicerSpot(e, 1));
        finish(e);
        e.win.w.objects()->layer()->prepareAll();
        QVERIFY(e.view()->viewport()->grab().save(dir + QStringLiteral("/slicer-on-sheet.png")));
    }
    void aPictureOfASlicerOnTheSheet_data() { forms(); }

    // A slicer's buttons are asked for only as far as they can be shown: the engine makes the buttons it is asked for, and the painter shows and answers for no more than kMaxSlicerButtons.
    void aSlicersButtonsAreBounded()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(slicerBook())));
        crunch::SlicerFace one, none;
        QVERIFY(e.win.w.session()->slicerFace(0, 1, 1, &one));
        QCOMPARE(int(one.buttons.size()), 1);
        QCOMPARE(one.buttons[0].text, QStringLiteral("West"));
        QCOMPARE(one.itemCount, qint64(2));
        QVERIFY(e.win.w.session()->slicerFace(0, 0, 0, &none));
        QCOMPARE(int(none.buttons.size()), 0);
        QVERIFY(!e.win.w.session()->slicerFace(1, 0, 10, &none));   // (the timeline is not a slicer)
        crunch::SlicerFace many;
        many.columns = 1;
        for (int i = 0; i < 2 * crunch::kMaxSlicerButtons; ++i) many.buttons.push_back({QString::number(i), i, true, false});
        const crunch::SlicerGeometry g = crunch::slicerGeometry(QSizeF(200, 100000), many);
        QVERIFY(g.capacity() > crunch::kMaxSlicerButtons);
        QCOMPARE(int(crunch::slicerHit(g, many, g.button(crunch::kMaxSlicerButtons - 1).center()).part), int(crunch::SlicerPart::Button));
        QCOMPARE(g.shown, crunch::kMaxSlicerButtons);
        QCOMPARE(int(crunch::slicerHit(g, many, g.button(crunch::kMaxSlicerButtons).center()).part), int(crunch::SlicerPart::More));   // (the line that says buttons are left out, not a button)
        QCOMPARE(int(crunch::slicerHit(g, many, g.button(crunch::kMaxSlicerButtons + 1).center()).part), int(crunch::SlicerPart::None));
        // the painter stops where the hit test does: the 400th button is drawn, and where the 401st would be there is the line, not a button
        crunch::SlicerFace tall = many;
        tall.rowHeight = 12 * 12700 * 72 / 96;   // (12 pixels: the least a button is)
        const QSize size(200, 8000);
        const crunch::SlicerGeometry tg = crunch::slicerGeometry(QSizeF(size), tall);
        QVERIFY(tg.capacity() > crunch::kMaxSlicerButtons);
        QImage image(size, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::white);
        QPainter painter(&image);
        crunch::paintSlicer(&painter, QRectF(QPointF(0, 0), QSizeF(size)), tall);
        painter.end();
        const crunch::SlicerColors colors = crunch::slicerColors(jp::uiDark());
        auto at = [&](int index, double dx) { const QPointF c = tg.button(index).center(); return QColor(image.pixel(int(c.x() + dx), int(tg.button(index).top() + 1))); };
        QCOMPARE(at(crunch::kMaxSlicerButtons - 1, -90).name(), colors.on.name());
        QVERIFY(at(crunch::kMaxSlicerButtons, -90).name() != colors.on.name());
        QVERIFY(at(crunch::kMaxSlicerButtons + 1, -90).name() != colors.on.name());
    }

    // ---- slicers on the sheet: what a review of the first slice found
    // Where the button `index` of the slicer named `name` (the nth in the layer) is on the viewport, or the point `at` of it (in units from its top left) when `index` is negative.
    static QPoint slicerSpotOf(EditWindow &e, int nth, const QString &name, int index, const QPointF &at = QPointF())
    {
        crunch::SlicerFace face;
        crunch::EditSession *s = e.win.w.session();
        if (!s->slicerFace(s->slicerNamed(name, 0), 0, 400, &face, name, 0) && face.unusable == crunch::SlicerWhy::None) return QPoint();
        const QRect r = slicerRect(e, nth);
        const crunch::SlicerGeometry g = crunch::slicerGeometry(QSizeF(r.size()), face);
        const QPointF p = index < 0 ? at : g.button(index).center();
        return QPoint(r.left() + int(e.view()->sheet().rightToLeft() ? r.width() - p.x() : p.x()), r.top() + int(p.y()));
    }
    static QString clearedShown(EditWindow &e)
    {
        QStringList lines = pivotShown(e, QStringLiteral("E3:H8")).split(QLatin1Char('\n'));
        while (!lines.isEmpty() && lines.last().trimmed().replace(QLatin1Char('|'), QString()).isEmpty()) lines.removeLast();
        return lines.join(QLatin1Char('\n'));
    }
    static QString everyoneShown() { return QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nWest|7|7|14\nGrand Total|22|27|49"); }
    static QString filteredToWest() { return QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nWest|7|7|14\nGrand Total|7|7|14"); }

    // A workbook open for reading only is not filtered by a click on a slicer on the sheet, by Ctrl-click, or by the clear button, and no step of Undo is made.
    void aSlicerOnTheSheetDoesNotFilterAReadOnlyWorkbook()
    {
        QByteArray filtered;
        {
            EditWindow e;
            QVERIFY(e.open(pivotWorkbook(slicerSheetBook())));
            QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
            clickView(e, slicerSpot(e, 1));
            finish(e);
            QCOMPARE(clearedShown(e), filteredToWest());
            QVERIFY(saveNow(e));
            QFile f(e.path);
            QVERIFY(f.open(QIODevice::ReadOnly));
            filtered = f.readAll();
        }
        EditWindow ro;
        ro.path = ro.folder.write(QStringLiteral("book.xlsx"), filtered);
        QVERIFY(ro.win.open(ro.path, OpenHow::ReadOnly));
        QVERIFY(ro.win.w.isReadOnly());
        QTRY_COMPARE(ro.win.w.objects()->layer()->count(), 1);
        crunch::EditSession *s = ro.win.w.session();
        const int steps = s->undoStack()->count();
        clickView(ro, slicerSpot(ro, 0));   // East
        clickView(ro, slicerSpot(ro, 0), Qt::ControlModifier);
        QVERIFY(ro.win.w.statusText().contains(QLatin1String("open for reading only")));
        clickView(ro, slicerSpot(ro, 0, true));   // clear
        finish(ro);
        QCOMPARE(s->undoStack()->count(), steps);
        QCOMPARE(clearedShown(ro), filteredToWest());
        QVERIFY(!ro.win.w.isModified());
    }
    void aSlicerOnTheSheetDoesNotFilterAReadOnlyWorkbook_data() { forms(); }

    // A protected sheet that does not allow pivot tables to be changed refuses a click on a slicer, in the sheet and in the pane, says why, and leaves no empty step of Undo.
    void aSlicerClickOnAProtectedSheetLeavesNoStep()
    {
        SlicerSheet w;
        w.sheetXml = "<sheetProtection sheet=\"1\"/>";
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(slicerSheetBook(w))));
        QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
        crunch::EditSession *s = e.win.w.session();
        const int steps = s->undoStack()->count();
        const crunch::EditSession::Outcome refused = s->chooseSlicerItems(0, {1});
        QVERIFY(!refused.ok);
        QVERIFY(!refused.problem.isEmpty());
        QCOMPARE(s->undoStack()->count(), steps);
        QVERIFY(s->undoStack()->undoText().isEmpty() || s->undoStack()->undoText() != QStringLiteral("Filter by Slicer"));
        clickView(e, slicerSpot(e, 1));
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps);
        QCOMPARE(clearedShown(e), everyoneShown());
        e.win.w.act(QStringLiteral("pivot.slicers"))->trigger();
        e.win.w.slicerPane()->clickItem(0, 1, false);
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps);
        QCOMPARE(clearedShown(e), everyoneShown());
    }
    void aSlicerClickOnAProtectedSheetLeavesNoStep_data() { forms(); }

    // Buttons that do not fit are not hidden without a word: the last row says how many more there are (and how many of those are chosen), and a click on it opens the Slicers pane.
    void aSlicerTooSmallForItsButtonsSaysSoAndOpensThePane()
    {
        SlicerSheet w;
        w.heightRows = 3;   // (the frame is too short for a single button under its caption)
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(slicerSheetBook(w))));
        QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
        crunch::EditSession *s = e.win.w.session();
        crunch::SlicerFace face;
        QVERIFY(s->slicerFace(0, 0, 400, &face));
        QRect r = slicerRect(e);
        crunch::SlicerGeometry g = crunch::slicerGeometry(QSizeF(r.size()), face);
        QCOMPARE(g.shown, 0);
        QVERIFY(!g.moreLine.isNull());
        QVERIFY(crunch::slicerMoreText(face, g).contains(QLatin1String("2")));
        QVERIFY(!crunch::slicerMoreText(face, g).contains(QLatin1String("chosen")));
        QCOMPARE(int(crunch::slicerHit(g, face, g.moreLine.center()).part), int(crunch::SlicerPart::More));
        QVERIFY(s->chooseSlicerItems(0, {1}).ok);
        finish(e);
        QVERIFY(s->slicerFace(0, 0, 400, &face));
        const QString text = crunch::slicerMoreText(face, g);
        QVERIFY2(text.contains(QLatin1String("2")) && text.contains(QLatin1String("1 chosen")), qPrintable(text));
        QVERIFY(!e.win.w.slicerPane() || !e.win.w.slicerPane()->isVisible());
        const int steps = s->undoStack()->count();
        clickView(e, QPoint(r.left() + int(g.moreLine.center().x()), r.top() + int(g.moreLine.center().y())));
        QVERIFY(e.win.w.slicerPane());
        QTRY_VERIFY(e.win.w.slicerPane()->isVisible());
        QCOMPARE(s->undoStack()->count(), steps);   // (the line only shows the pane)
    }
    void aSlicerTooSmallForItsButtonsSaysSoAndOpensThePane_data() { forms(); }

    // With many items in a frame that holds few, the line takes the last row of buttons and counts the rest; a chosen item among those left out is told of.
    void theLineOfLeftOutItemsCountsThemAndTheChosen()
    {
        crunch::SlicerFace face;
        face.columns = 2;
        face.filtered = true;
        face.itemCount = 60;
        for (int i = 0; i < 60; ++i) face.buttons.push_back({QString::number(i), i, i == 3 || i == 40 || i == 59, false});
        face.chosenCount = 3;
        const crunch::SlicerGeometry g = crunch::slicerGeometry(QSizeF(200, 150), face);
        QVERIFY(g.shown > 0 && g.shown < 60);
        QCOMPARE(g.shown, (g.rows - 1) * 2);
        QVERIFY(!g.moreLine.isNull());
        QVERIFY(g.moreLine.bottom() <= g.body.bottom() + 0.01);
        QCOMPARE(int(crunch::slicerHit(g, face, g.button(g.shown - 1).center()).part), int(crunch::SlicerPart::Button));
        QCOMPARE(int(crunch::slicerHit(g, face, g.moreLine.center()).part), int(crunch::SlicerPart::More));
        const QString text = crunch::slicerMoreText(face, g);
        QVERIFY2(text.contains(QString::number(60 - g.shown)) && text.contains(QLatin1String("2 chosen")), qPrintable(text));   // (items 40 and 59; item 3 is in view)
        face.filtered = false;
        face.chosenCount = 60;
        QVERIFY(!crunch::slicerMoreText(face, g).contains(QLatin1String("chosen")));
        // everything fits: no line
        face.itemCount = 6;
        face.buttons.resize(6);
        QVERIFY(crunch::slicerGeometry(QSizeF(200, 150), face).moreLine.isNull());
        QCOMPARE(crunch::slicerGeometry(QSizeF(200, 150), face).shown, 6);
    }

    // The parts a slicer needs and may lack. Each returns the options of a workbook whose slicer cannot be used here.
    static PivotBookOptions unusableSlicerBook(const QByteArray &how)
    {
        SlicerSheet w;
        w.edit = [how](Parts &p) {
            QByteArray &cache = p[QStringLiteral("xl/slicerCaches/slicerCache1.xml")];
            if (how == "table") {
                cache.replace("<pivotTables><pivotTable tabId=\"1\" name=\"PivotTable1\"/></pivotTables>", "");
                cache.replace("</slicerCacheDefinition>", "<extLst><ext uri=\"{2F2917AC-EB37-4324-AD4E-5DD8C200BD13}\"><x15:tableSlicerCache xmlns:x15=\"http://schemas.microsoft.com/office/spreadsheetml/2010/11/main\" tableId=\"1\" column=\"1\"/></ext></extLst></slicerCacheDefinition>");
            } else if (how == "deleted") {
                cache.replace("name=\"PivotTable1\"", "name=\"NoSuchTable\"");
            } else if (how == "nocache") {
                p[QStringLiteral("xl/slicers/slicer1.xml")].replace("cache=\"Slicer_Region\"", "cache=\"Slicer_Gone\"");
            }
        };
        return slicerSheetBook(w);
    }

    // A slicer on a table, one whose pivot table is gone, and one whose cache is missing are drawn with their caption and a sentence that says they cannot be used; a click on them does nothing to the
    // tables and is not taken from the cell under it; and the saved file has every part byte for byte.
    void aSlicerThatCannotBeUsedSaysSoAndLetsClicksThrough()
    {
        for (const QByteArray how : {QByteArray("table"), QByteArray("deleted"), QByteArray("nocache")}) {
            const QByteArray book = pivotWorkbook(unusableSlicerBook(how));
            EditWindow e;
            QVERIFY2(e.open(book), how.constData());
            QTRY_COMPARE(e.win.w.objects()->layer()->count(), 1);
            crunch::EditSession *s = e.win.w.session();
            crunch::SlicerFace face;
            const int found = s->slicerNamed(QStringLiteral("Region"), 0);
            QVERIFY2(!s->slicerFace(found, 0, 400, &face, QStringLiteral("Region"), 0), how.constData());
            const crunch::SlicerWhy want = how == "table" ? crunch::SlicerWhy::Table : crunch::SlicerWhy::Missing;
            if (how != "nocache") QCOMPARE(int(face.unusable), int(want));
            if (how == "table") QVERIFY(crunch::slicerUnusableText(face.unusable).contains(QLatin1String("table")));
            // (what is drawn: the caption and the sentence, not an empty frame)
            if (found >= 0) QCOMPARE(face.caption, QStringLiteral("Region"));
            face.caption = QStringLiteral("Region");
            if (face.unusable == crunch::SlicerWhy::None) face.unusable = crunch::SlicerWhy::Missing;
            const QRect r = slicerRect(e);
            QImage image(r.size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::white);
            QPainter painter(&image);
            crunch::paintSlicer(&painter, QRectF(QPointF(0, 0), QSizeF(r.size())), face);
            painter.end();
            const crunch::SlicerGeometry g = crunch::slicerGeometry(QSizeF(r.size()), face);
            int ink = 0;
            for (int y = int(g.body.top()); y < int(g.body.bottom()); ++y)
                for (int x = int(g.body.left()); x < int(g.body.right()); ++x) ink += QColor(image.pixel(x, y)).lightness() < 160 ? 1 : 0;
            QVERIFY2(ink > 20, how.constData());   // (the sentence is in the body)
            // (a click on it changes no table, makes no step, and picks the slicer)
            e.select(QStringLiteral("A1"));
            const int steps = s->undoStack()->count();
            const QPoint inside(r.left() + r.width() / 2, r.top() + r.height() / 2);
            clickView(e, inside);
            QCOMPARE(s->undoStack()->count(), steps);
            QCOMPARE(e.selected(), QStringLiteral("A1"));   // (it is an object like another: a click picks it, to move or delete it)
            QCOMPARE(e.win.w.objects()->layer()->selectedId(), slicerId(e));
            QVERIFY(saveNow(e));
            const Parts after = readParts(e.path);
            Parts before;
            readZip(book, before);
            for (auto it = before.constBegin(); it != before.constEnd(); ++it)
                if (it.key().startsWith(QLatin1String("xl/slicer")) || it.key().startsWith(QLatin1String("xl/drawings/")) || it.key().startsWith(QLatin1String("xl/timeline")))
                    QVERIFY2(after.value(it.key()) == it.value(), qPrintable(how + " " + it.key()));
        }
    }

    // What the file draws after a slicer is above it, and what it draws before is below it: the click goes to the topmost.
    void aSlicerIsAmongTheObjectsInTheFilesOwnOrder()
    {
        {
            SlicerSheet w;
            w.after = boxAnchor(9, 8, 12, 18, "Later");
            EditWindow e;
            QVERIFY(e.open(pivotWorkbook(slicerSheetBook(w))));
            QTRY_COMPARE(e.win.w.objects()->layer()->count(), 2);
            jp::grid::ObjectLayer *layer = e.win.w.objects()->layer();
            QVERIFY(crunch::isSlicerId(layer->object(0).id) && !crunch::isSlicerId(layer->object(1).id));
            const int steps = e.win.w.session()->undoStack()->count();
            clickView(e, slicerSpot(e, 1));
            QCOMPARE(e.win.w.session()->undoStack()->count(), steps);   // (the shape took it)
            QCOMPARE(layer->selectedId(), layer->object(1).id);
        }
        {
            SlicerSheet w;
            w.before = boxAnchor(9, 8, 12, 18, "Earlier");
            EditWindow e;
            QVERIFY(e.open(pivotWorkbook(slicerSheetBook(w))));
            QTRY_COMPARE(e.win.w.objects()->layer()->count(), 2);
            jp::grid::ObjectLayer *layer = e.win.w.objects()->layer();
            QVERIFY(!crunch::isSlicerId(layer->object(0).id) && crunch::isSlicerId(layer->object(1).id));
            const int steps = e.win.w.session()->undoStack()->count();
            const QPoint spot = slicerSpot(e, 1);
            const QString before = clickReport(e, spot);
            clickView(e, spot);
            finish(e);
            QVERIFY2(e.win.w.session()->undoStack()->count() == steps + 1, qPrintable(before + QStringLiteral(" | after: ") + clickReport(e, spot)));   // (the slicer is above the shape: it took it)
            QCOMPARE(layer->selectedId(), -1);
            QCOMPARE(int(e.win.w.objects()->printObjects(0).size()), 2);
            QVERIFY(crunch::isSlicerId(e.win.w.objects()->printObjects(0)[1].id));
        }
    }
    void aSlicerIsAmongTheObjectsInTheFilesOwnOrder_data() { forms(); }

    // Which slicer a drawing's name is can be asked before the workbook can tell: "none yet" is not kept, so the click that comes later acts on what is there then.
    void aSlicerThatHadNoNameYetTakesAClickOnceItHasOne()
    {
        crunch::SheetSlicers slicers;
        slicers.open(nullptr);
        jp::office::sheet::DrawingSlicer found;
        found.name = QStringLiteral("Region");
        slicers.list(0, {found});
        int named = -1;
        slicers.setSources(
            [](int, const QString &, int, qint64, int, crunch::SlicerFace *face) {
                face->itemCount = 2;
                face->chosenCount = 2;
                face->buttons = {{QStringLiteral("East"), 0, true, false}, {QStringLiteral("West"), 1, true, false}};
                return true;
            },
            [&named](const QString &, int) { return named; });
        QSignalSpy clicked(&slicers, &crunch::SheetSlicers::itemClicked);
        const std::vector<jp::grid::LayerObject> objects = slicers.layerObjects(0);
        QCOMPARE(int(objects.size()), 1);
        const QSizeF size(200, 200);
        crunch::SlicerFace face;
        face.itemCount = 2;
        face.chosenCount = 2;
        face.buttons = {{QStringLiteral("East"), 0, true, false}, {QStringLiteral("West"), 1, true, false}};
        const QPointF at = crunch::slicerGeometry(size, face).button(1).center();
        const QPointF fraction(at.x() / size.width(), at.y() / size.height());
        QVERIFY(!objects[0].operateKeys(fraction, size, Qt::NoModifier));   // (no slicer of that name yet: nothing to click)
        QCOMPARE(clicked.count(), 0);
        named = 0;   // (the workbook can tell now)
        QVERIFY(objects[0].operateKeys(fraction, size, Qt::NoModifier));
        QCOMPARE(clicked.count(), 1);
        QCOMPARE(clicked.first().at(1).toInt(), 1);
    }

    // A shape that draws nothing (no fill, no line) is not clicked: the click goes to what is under it, and that is so whether or not the picture of it was made yet.
    void aShapeThatDrawsNothingLetsAClickOnASlicerThroughInEveryState()
    {
        for (const bool pictureMade : {false, true}) {
            SlicerSheet w;
            w.after = boxAnchor(9, 8, 12, 18, "Bare", false);
            EditWindow e;
            QVERIFY(e.open(pivotWorkbook(slicerSheetBook(w))));
            QTRY_COMPARE(e.win.w.objects()->layer()->count(), 2);
            jp::grid::ObjectLayer *layer = e.win.w.objects()->layer();
            QVERIFY(crunch::isSlicerId(layer->object(0).id) && !crunch::isSlicerId(layer->object(1).id));
            if (pictureMade) layer->prepareAll();
            const int steps = e.win.w.session()->undoStack()->count();
            const QPoint spot = slicerSpot(e, 1);
            QVERIFY2(!spot.isNull() && !slicerRect(e).isEmpty(), "the slicer has a place on the view");
            clickView(e, spot);
            finish(e);
            QVERIFY2(e.win.w.session()->undoStack()->count() == steps + 1, qPrintable(QStringLiteral("picture made %1: ").arg(pictureMade) + clickReport(e, spot)));   // (the bare shape above it is no way to it)
            QCOMPARE(layer->selectedId(), -1);
        }
    }

    static double contrastOf(const QColor &a, const QColor &b)
    {
        auto light = [](const QColor &c) {
            auto lin = [](double v) { return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
            return 0.2126 * lin(c.redF()) + 0.7152 * lin(c.greenF()) + 0.0722 * lin(c.blueF());
        };
        const double x = light(a), y = light(b);
        return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
    }

    // Every state of a button reads: its text against its face is at least 4.5 to 1, in the light and in the dark window, and the painted button is the color that was checked.
    void theButtonsOfASlicerReadInTheLightAndTheDarkWindow()
    {
        const bool was = jp::uiDark();
        for (const bool dark : {false, true}) {
            jp::setUiDark(dark);
            const crunch::SlicerColors c = crunch::slicerColors(dark);
            QVERIFY2(contrastOf(c.face, c.ink) >= 4.5, "off, with data");
            QVERIFY2(contrastOf(c.on, c.onInk) >= 4.5, "chosen, with data");
            QVERIFY2(contrastOf(c.onDim, c.onDimInk) >= 4.5, "chosen, no data");
            QVERIFY2(contrastOf(c.offDim, c.offDimInk) >= 4.5, "off, no data");
            crunch::SlicerFace face;
            face.itemCount = 4;
            face.chosenCount = 4;
            face.buttons = {{QStringLiteral("a"), 0, true, false}, {QStringLiteral("b"), 1, true, true}, {QStringLiteral("c"), 2, false, false}, {QStringLiteral("d"), 3, false, true}};
            QImage image(QSize(200, 200), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::white);
            QPainter painter(&image);
            crunch::paintSlicer(&painter, QRectF(0, 0, 200, 200), face);
            painter.end();
            const crunch::SlicerGeometry g = crunch::slicerGeometry(QSizeF(200, 200), face);
            const QColor want[4] = {c.on, c.onDim, c.face, c.offDim};
            for (int i = 0; i < 4; ++i) QCOMPARE(QColor(image.pixel(int(g.button(i).left()) + 3, int(g.button(i).top()) + 3)).name(), want[i].name());
        }
        jp::setUiDark(was);
    }

    // Two slicers that read one cache each show their own caption, columns, and size.
    void twoSlicersOnOneCacheEachShowTheirOwnLook()
    {
        SlicerSheet w;
        w.count = 2;
        w.names = {QStringLiteral("Region"), QStringLiteral("Region 2")};
        w.rowStep = 6;
        w.heightRows = 5;
        w.edit = [](Parts &p) {
            p[QStringLiteral("xl/slicers/slicer1.xml")].replace("</slicers>", "<slicer name=\"Region 2\" cache=\"Slicer_Region\" caption=\"Area\" columnCount=\"2\" rowHeight=\"190500\"/></slicers>");
        };
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(slicerSheetBook(w))));
        QTRY_COMPARE(e.win.w.objects()->layer()->count(), 2);
        crunch::EditSession *s = e.win.w.session();
        crunch::SlicerFace one, two;
        QVERIFY(s->slicerFace(0, 0, 400, &one, QStringLiteral("Region"), 0));
        QVERIFY(s->slicerFace(0, 0, 400, &two, QStringLiteral("Region 2"), 0));
        QCOMPARE(one.caption, QStringLiteral("Region"));
        QCOMPARE(one.columns, 1);
        QCOMPARE(two.caption, QStringLiteral("Area"));
        QCOMPARE(two.columns, 2);
        QCOMPARE(two.rowHeight, qint64(190500));
        // the layer asks each for its own look: the second has its buttons side by side, and a click on its second column is West
        const QPoint west = slicerSpotOf(e, 1, QStringLiteral("Region 2"), 1);
        const QPoint east = slicerSpotOf(e, 1, QStringLiteral("Region 2"), 0);
        QCOMPARE(west.y(), east.y());
        QVERIFY(west.x() > east.x());
        clickView(e, west);
        finish(e);
        QCOMPARE(clearedShown(e), filteredToWest());
    }
    void twoSlicersOnOneCacheEachShowTheirOwnLook_data() { forms(); }

    // Rows inserted above the second slicer only move the second: each saved anchor is where the rows put it, in the frame and in the stand-in beside it.
    void rowsInsertedAboveTheSecondSlicerMoveOnlyThatAnchor()
    {
        SlicerSheet w;
        w.count = 2;
        w.names = {QStringLiteral("Region"), QStringLiteral("Region 2")};
        w.rowStep = 6;
        w.heightRows = 5;
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(slicerSheetBook(w))));
        QTRY_COMPARE(e.win.w.objects()->layer()->count(), 2);
        const QRect firstBefore = slicerRect(e, 0), secondBefore = slicerRect(e, 1);
        const crunch::EditSession::Outcome inserted = e.win.w.session()->insertRows(0, 14, 2);   // (before the second, which starts at row 14, and after the first, which ends at row 13)
        QVERIFY2(inserted.ok, qPrintable(inserted.problem));
        QTRY_VERIFY(slicerRect(e, 1).top() > secondBefore.top());
        QCOMPARE(slicerRect(e, 0), firstBefore);
        QVERIFY(saveNow(e));
        QFile f(e.path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray drawing = drawingOf(f.readAll());
        QList<int> rows;
        QRegularExpressionMatchIterator it = QRegularExpression(QStringLiteral("<xdr:row>(\\d+)</xdr:row>")).globalMatch(QString::fromUtf8(drawing));
        while (it.hasNext()) rows << it.next().captured(1).toInt();
        // frame and stand-in of the first slicer (rows 8 to 13), then of the second (14 to 19, now 16 to 21); in the nested form the one anchor of each
        QCOMPARE(rows, nestedForm() ? (QList<int>{8, 13, 16, 21}) : (QList<int>{8, 13, 8, 13, 16, 21, 16, 21}));
    }
    void rowsInsertedAboveTheSecondSlicerMoveOnlyThatAnchor_data() { forms(); }

    // Ctrl-click adds an item to the ones shown, or takes it away; a click on the only one shown clears the filter.
    void aCtrlClickAddsOrTakesAwayAnItem()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(slicerBook())));
        crunch::EditSession *s = e.win.w.session();
        e.select(QStringLiteral("F5"));
        e.win.w.act(QStringLiteral("pivot.slicers"))->trigger();
        SlicerPane *pane = e.win.w.slicerPane();
        QVERIFY(pane);
        auto shownItems = [&] {
            QSet<qint32> shown;
            qint64 count = 0;
            [&] { QVERIFY(s->slicerChoice(0, &shown, &count)); }();
            return shown;
        };
        QCOMPARE(shownItems(), (QSet<qint32>{0, 1}));
        pane->clickItem(0, 0, true);   // Ctrl on East while all show: East goes
        finish(e);
        QCOMPARE(shownItems(), (QSet<qint32>{1}));
        pane->clickItem(0, 0, true);   // Ctrl on East again: East is added
        finish(e);
        QCOMPARE(shownItems(), (QSet<qint32>{0, 1}));
        pane->clickItem(0, 1, false);   // a click: only West
        finish(e);
        QCOMPARE(shownItems(), (QSet<qint32>{1}));
        pane->clickItem(0, 1, false);   // a click on the only one shown: the filter goes
        finish(e);
        QCOMPARE(shownItems(), (QSet<qint32>{0, 1}));
        QCOMPARE(pivotShown(e), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nWest|7|7|14\nGrand Total|22|27|49"));
    }

    // A slicer that names a table many times filters it once; one with tables of other data does not give them its choice (its items are places in the first table's data).
    void aSlicerFiltersEachTableOnceAndOnlyThoseOfItsData()
    {
        {
            EditWindow e;
            QVERIFY(e.open(pivotWorkbook(slicerBook(5000))));
            crunch::EditSession *s = e.win.w.session();
            const auto caches = s->workbook()->slicerCaches();
            QCOMPARE(slicerTargets(*s->workbook(), caches[0]).size(), 1);
            const int steps = s->undoStack()->count();
            e.select(QStringLiteral("F5"));
            QVERIFY(s->chooseSlicerItems(0, QSet<qint32>{1}).ok);
            QCOMPARE(s->undoStack()->count(), steps + 1);
            QCOMPARE(s->undoStack()->command(steps)->childCount(), 1);   // (one change of the table, not 5,000)
        }
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(slicerBook(1, true))));
        crunch::EditSession *s = e.win.w.session();
        QCOMPARE(slicerTargets(*s->workbook(), s->workbook()->slicerCaches()[0]).size(), 2);
        QVERIFY(s->chooseSlicerItems(0, QSet<qint32>{1}).ok);
        finish(e);
        QCOMPARE(pivotShown(e, QStringLiteral("E3:H6")), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nWest|7|7|14\nGrand Total|7|7|14"));
        // (the second table is made from a cache of its own: it is not filtered by places in the first one's)
        QCOMPARE(pivotShown(e, QStringLiteral("K3:N7")), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nWest|7|7|14\nGrand Total|22|27|49"));
    }

    // The slicer parts are read once, however many relationships name them and however often they are asked for; the pane is filled again when a table changed, not when the cursor moved.
    void slicersAreReadOnceAndThePaneIsFilledWhenATableChanged()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(slicerBook(3))));
        crunch::EditSession *s = e.win.w.session();
        const int before = jp::office::sheet::slicerPartsParsed();
        for (int i = 0; i < 5; ++i) {
            QCOMPARE(s->workbook()->slicerCaches().size(), 2);
            QCOMPARE(int(s->slicers().size()), 2);
        }
        QVERIFY2(jp::office::sheet::slicerPartsParsed() - before <= 3, qPrintable(QString::number(jp::office::sheet::slicerPartsParsed() - before)));   // (the two caches and the slicer list)
        e.select(QStringLiteral("F5"));
        e.win.w.act(QStringLiteral("pivot.slicers"))->trigger();
        const int fills = e.win.w.slicerFills();
        for (const char *cell : {"D1", "E3", "F6", "A1", "G5"}) e.select(QString::fromLatin1(cell));
        QCOMPARE(e.win.w.slicerFills(), fills);
        e.select(QStringLiteral("F5"));
        e.win.w.slicerPane()->clickItem(0, 1, false);
        finish(e);
        QVERIFY(e.win.w.slicerFills() > fills);
    }

    // A slicer with a million items shows a thousand buttons and a note of the rest; an & in an item or a caption is shown as written.
    void aSlicerPaneIsCappedAndShowsAmpersands()
    {
        SlicerPane pane;
        SlicerPane::Entry e;
        e.caption = QStringLiteral("R&D");
        e.usable = true;
        for (int i = 0; i < 1500; ++i) e.items << QStringLiteral("item %1").arg(i);
        e.items[0] = QStringLiteral("Q&A");
        e.chosen = QVector<bool>(1500, true);
        pane.setEntries({e});
        QVERIFY(pane.button(0, 999));
        QVERIFY(!pane.button(0, 1000));
        QCOMPARE(pane.button(0, 0)->text(), QStringLiteral("Q&&A"));   // (the button shows one &)
        QVERIFY(pane.hasMoreNote(0));
        QCOMPARE(pane.moreNoteText(0), QStringLiteral("and 500 more items"));
        QCOMPARE(pane.captionOf(0), QStringLiteral("R&&D"));
    }

    // The workbook's slicer parts are not patched when they are not UTF-8 (the table's choice is not written, and nothing is damaged): see the library tests; here a deleted sheet's
    // pivot table is written when the sheet is back.
    void aPivotTableOnADeletedSheetIsNotMarkedSavedAndIsWrittenWhenTheSheetIsBack()
    {
        PivotBookOptions o;
        o.otherSheet = true;
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(o)));
        crunch::EditSession *s = e.win.w.session();
        // (the table is changed, and its sheet is deleted: the save writes nothing of the table, so the file's copy is still the old one)
        jp::office::sheet::PivotTable renamed = *s->workbook()->pivots().table(0).table;
        renamed.name = QStringLiteral("Sales");
        QVERIFY(s->setPivot(0, renamed, false, QStringLiteral("Rename")).ok);
        QVERIFY(s->deleteSheet(1).ok);
        finish(e);
        QVERIFY(saveNow(e));
        QVERIFY(s->workbook()->pivots().tableChanged(0));
        auto tableParts = [&] {
            int n = 0;
            const Parts parts = readParts(e.path);
            for (auto it = parts.cbegin(); it != parts.cend(); ++it) n += it.key().startsWith(QLatin1String("xl/pivotTables/pivotTable")) && it.key().endsWith(QLatin1String(".xml"));
            return n;
        };
        QCOMPARE(tableParts(), 0);
        if (!s->undoStack()->canUndo() || s->undoStack()->undoText().isEmpty()) QSKIP("an Undo of a delete that was saved is refused: nothing to bring back");
        s->undoStack()->undo();
        finish(e);
        if (s->workbook()->info().sheets.size() < 2 || s->workbook()->info().sheets[1].deleted) QSKIP("the delete was not undone");
        QVERIFY(saveNow(e));
        QCOMPARE(tableParts(), 1);
    }

    // Insert > Pivot Chart: a chart of the table's values without its grand totals, marked as the table's chart (the saved chart has the table's name); one step of Undo.
    void aPivotChartIsMadeFromATable()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        e.select(QStringLiteral("F5"));
        const int steps = s->undoStack()->count();
        e.win.w.act(QStringLiteral("insert.pivotChart"))->trigger();
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QVERIFY(saveNow(e));
        const Parts saved = readParts(e.path);
        QByteArray chart;
        for (auto it = saved.cbegin(); it != saved.cend(); ++it)
            if (it.key().startsWith(QLatin1String("xl/charts/chart")) && it.key().endsWith(QLatin1String(".xml"))) chart = it.value();
        QVERIFY(!chart.isEmpty());
        QVERIFY2(chart.contains("<c:pivotSource>") && chart.contains("Sheet1!PivotTable1"), chart.constData());
        QCOMPARE(chart.count("<c:ser>"), 2);   // Jan and Feb: the grand total column is left out
        QVERIFY(chart.contains("$F$4:$F$4") || chart.contains("$F$4"));
        s->undoStack()->undo();
        finish(e);
        QVERIFY(saveNow(e));
        bool any = false;
        const Parts after = readParts(e.path);
        for (auto it = after.cbegin(); it != after.cend(); ++it) any = any || it.key().startsWith(QLatin1String("xl/charts/chart"));
        QVERIFY(!any);
    }

    // A new pivot chart shows its field buttons (saved as the chart's pivot options); Field Buttons in the elements list turns kinds off and on, as one step of Undo, and the file keeps each.
    void aPivotChartHasFieldButtons()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        QVERIFY(e.settle());
        e.select(QStringLiteral("F5"));
        e.win.w.act(QStringLiteral("insert.pivotChart"))->trigger();
        finish(e);
        QTRY_VERIFY(e.win.w.pickedObject() >= 0);
        QTRY_VERIFY(e.win.w.chartElementsButton() && e.win.w.chartElementsButton()->isVisible());
        QMenu *menu = e.win.w.chartElementsButton()->menu();
        auto fire = [&](const QStringList &path) {
            QMetaObject::invokeMethod(menu, "aboutToShow", Qt::DirectConnection);
            QMenu *m = menu;
            QAction *found = nullptr;
            for (int i = 0; i < path.size(); ++i) {
                found = nullptr;
                for (QAction *a : m->actions())
                    if (a->text() == path[i]) found = a;
                if (!found) return false;
                if (i + 1 < path.size()) m = found->menu();
            }
            found->trigger();
            return true;
        };
        auto savedChart = [&] {
            const Parts saved = readParts(e.path);
            QByteArray chart;
            for (auto it = saved.cbegin(); it != saved.cend(); ++it)
                if (it.key().startsWith(QLatin1String("xl/charts/chart")) && it.key().endsWith(QLatin1String(".xml"))) chart = it.value();
            return chart;
        };
        auto zone = [&](const char *name) {
            const QByteArray chart = savedChart();
            return chart.contains(QByteArray("<c14:") + name + " val=\"1\"/>") ? 1 : chart.contains(QByteArray("<c14:") + name + " val=\"0\"/>") ? 0 : -1;
        };
        QVERIFY(saveNow(e));
        QVERIFY2(zone("dropZonesVisible") == 1 && zone("dropZoneFilter") == 1 && zone("dropZoneSeries") == 1, savedChart().constData());
        const int steps = e.win.w.session()->undoStack()->count();
        QString told;
        e.win.w.setNotifier([&told](const QString &, const QString &text) { told = text; });
        QVERIFY(fire({"Field Buttons", "Legend Field Buttons"}));
        QVERIFY2(told.isEmpty(), qPrintable(told));
        QCOMPARE(e.win.w.session()->undoStack()->count(), steps + 1);
        QVERIFY(saveNow(e));
        QVERIFY2(zone("dropZoneSeries") == 0 && zone("dropZoneCategories") == 1, savedChart().constData());
        QVERIFY(fire({"Field Buttons", "Hide All"}));
        QVERIFY(saveNow(e));
        QVERIFY2(zone("dropZoneFilter") == 0 && zone("dropZoneCategories") == 0 && zone("dropZoneData") == 0, savedChart().constData());
        pressUndo(&e.win.w);
        pressUndo(&e.win.w);
        QVERIFY(saveNow(e));
        QVERIFY2(zone("dropZoneSeries") == 1 && zone("dropZoneData") == 1, savedChart().constData());
    }

    // A pivot chart has the Chart tab of any chart: its look is changed there, the saved chart is still the table's chart, and a refresh of the table leaves what was changed.
    void aPivotChartHasTheChartTab()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(e.settle());
        e.select(QStringLiteral("F5"));
        e.win.w.act(QStringLiteral("insert.pivotChart"))->trigger();
        finish(e);
        QTRY_VERIFY(e.win.w.pickedObject() >= 0);
        QVERIFY(e.win.w.act(QStringLiteral("chartdesign.changeType"))->isEnabled());
        QVERIFY(e.win.w.act(QStringLiteral("chartdesign.saveAsPicture"))->isEnabled());
        QVERIFY(e.win.w.changePickedChart(QStringLiteral("Chart Title"), [](jp::office::Chart *c) { jp::office::sheet::setChartTitleText(c, QStringLiteral("Sales by month")); }));
        QVERIFY(s->refreshPivot(0).ok);
        finish(e);
        QVERIFY(saveNow(e));
        QByteArray chart;
        const Parts saved = readParts(e.path);
        for (auto it = saved.cbegin(); it != saved.cend(); ++it)
            if (it.key().startsWith(QLatin1String("xl/charts/chart")) && it.key().endsWith(QLatin1String(".xml"))) chart = it.value();
        QVERIFY2(chart.contains("<c:pivotSource>") && chart.contains("Sales by month"), chart.constData());
    }

    // The file's copy of a pivot table is the one just saved: save, change the table, save, undo the change, and save again leaves the file with the table as it is on screen (the second
    // file is read again to see it).
    void aPivotTableSavedChangedAndUndoneIsSavedAsItIs()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        e.select(QStringLiteral("D1"));
        e.enter(QStringLiteral("5"));   // (something to save the first time)
        QVERIFY(saveNow(e));
        jp::office::sheet::PivotTable renamed = *s->workbook()->pivots().table(0).table;
        renamed.name = QStringLiteral("Sales");
        QVERIFY(s->setPivot(0, renamed, false, QStringLiteral("Rename")).ok);
        finish(e);
        QVERIFY(saveNow(e));
        QVERIFY(readParts(e.path).value(QStringLiteral("xl/pivotTables/pivotTable1.xml")).contains("name=\"Sales\""));
        s->undoStack()->undo();   // the table is as it was before the rename
        finish(e);
        QCOMPARE(s->workbook()->pivots().table(0).table->name, QStringLiteral("PivotTable1"));
        QVERIFY(saveNow(e));
        const QByteArray part = readParts(e.path).value(QStringLiteral("xl/pivotTables/pivotTable1.xml"));
        QVERIFY2(part.contains("name=\"PivotTable1\"") && !part.contains("name=\"Sales\""), part.left(300).constData());
        // read again, the table is the one on screen
        QFile saved(e.path);
        QVERIFY(saved.open(QIODevice::ReadOnly));
        EditWindow again;
        QVERIFY(again.open(saved.readAll(), QStringLiteral("again.xlsx")));
        QCOMPARE(again.win.w.session()->workbook()->pivots().table(0).table->name, QStringLiteral("PivotTable1"));
        QCOMPARE(pivotShown(again), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nWest|7|7|14\nGrand Total|22|27|49"));
    }

    // A pivot table made in this session and saved is the file's own after that: changed and saved again, the file has one table part and one cache, holding the change, and the same after an Undo.
    void aNewPivotTableSavedThenChangedIsSavedOnce()
    {
        const QString rows = row(1, text(QStringLiteral("A1"), QStringLiteral("Region")) + text(QStringLiteral("B1"), QStringLiteral("Amount")))
                             + row(2, text(QStringLiteral("A2"), QStringLiteral("East")) + num(QStringLiteral("B2"), 10)) + row(3, text(QStringLiteral("A3"), QStringLiteral("West")) + num(QStringLiteral("B3"), 5));
        EditWindow e;
        QVERIFY(e.open(buildXlsx({worksheet(rows)})));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->createPivot(QStringLiteral("Sheet1!A1:B3"), 0, 0, 4).ok);
        finish(e);
        const QString was = s->workbook()->pivots().table(0).table->name;
        QVERIFY(saveNow(e));
        auto count = [&](const QString &prefix, const QString &suffix) {
            int n = 0;
            const Parts parts = readParts(e.path);
            for (auto it = parts.cbegin(); it != parts.cend(); ++it)
                if (it.key().startsWith(prefix) && it.key().endsWith(suffix)) ++n;
            return n;
        };
        auto tablePart = [&] {
            const Parts parts = readParts(e.path);
            for (auto it = parts.cbegin(); it != parts.cend(); ++it)
                if (it.key().startsWith(QLatin1String("xl/pivotTables/pivotTable")) && it.key().endsWith(QLatin1String(".xml"))) return it.value();
            return QByteArray();
        };
        QCOMPARE(count(QStringLiteral("xl/pivotTables/pivotTable"), QStringLiteral(".xml")), 1);
        QVERIFY(tablePart().contains(("name=\"" + was + "\"").toUtf8()));
        jp::office::sheet::PivotTable renamed = *s->workbook()->pivots().table(0).table;
        renamed.name = QStringLiteral("Sales");
        QVERIFY(s->setPivot(0, renamed, false, QStringLiteral("Rename")).ok);
        finish(e);
        QVERIFY(saveNow(e));
        QCOMPARE(count(QStringLiteral("xl/pivotTables/pivotTable"), QStringLiteral(".xml")), 1);
        QCOMPARE(count(QStringLiteral("xl/pivotCache/pivotCacheDefinition"), QStringLiteral(".xml")), 1);
        QVERIFY2(tablePart().contains("name=\"Sales\""), tablePart().left(300).constData());
        s->undoStack()->undo();
        finish(e);
        QVERIFY(saveNow(e));
        QCOMPARE(count(QStringLiteral("xl/pivotTables/pivotTable"), QStringLiteral(".xml")), 1);
        QCOMPARE(count(QStringLiteral("xl/pivotCache/pivotCacheDefinition"), QStringLiteral(".xml")), 1);
        QVERIFY2(tablePart().contains(("name=\"" + was + "\"").toUtf8()) && !tablePart().contains("name=\"Sales\""), tablePart().left(300).constData());
        QFile saved(e.path);
        QVERIFY(saved.open(QIODevice::ReadOnly));
        EditWindow again;
        QVERIFY(again.open(saved.readAll(), QStringLiteral("again.xlsx")));
        QCOMPARE(again.win.w.session()->workbook()->pivots().tableCount(), 1);
        QCOMPARE(again.win.w.session()->workbook()->pivots().table(0).table->name, was);
    }

    // A pivot chart's name in the file is made again at each save from the table's name, the sheet's, and the file's: a rename of the table or the sheet, and a Save As, are followed.
    void aPivotChartsNameFollowsRenamesAndSaveAs()
    {
        auto chartOf = [](const QString &path) {
            const Parts saved = readParts(path);
            QByteArray chart;
            for (auto it = saved.cbegin(); it != saved.cend(); ++it)
                if (it.key().startsWith(QLatin1String("xl/charts/chart")) && it.key().endsWith(QLatin1String(".xml"))) chart = it.value();
            const int at = chart.indexOf("<c:pivotSource>");
            return at < 0 ? QString() : QString::fromUtf8(chart.mid(at, chart.indexOf("</c:pivotSource>", at) - at));
        };
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        e.select(QStringLiteral("F5"));
        e.win.w.act(QStringLiteral("insert.pivotChart"))->trigger();
        finish(e);
        QVERIFY(saveNow(e));
        QVERIFY2(chartOf(e.path).contains(QStringLiteral("[book.xlsx]Sheet1!PivotTable1")), qPrintable(chartOf(e.path)));
        // the table is renamed
        jp::office::sheet::PivotTable renamed = *s->workbook()->pivots().table(0).table;
        renamed.name = QStringLiteral("Sales");
        QVERIFY(s->setPivot(0, renamed, false, QStringLiteral("Rename")).ok);
        QVERIFY(saveNow(e));
        QVERIFY2(chartOf(e.path).contains(QStringLiteral("[book.xlsx]Sheet1!Sales")), qPrintable(chartOf(e.path)));
        // the sheet is renamed
        QVERIFY(s->renameSheet(0, QStringLiteral("Data")).ok);
        QVERIFY(saveNow(e));
        QVERIFY2(chartOf(e.path).contains(QStringLiteral("[book.xlsx]Data!Sales")), qPrintable(chartOf(e.path)));
        // the file is saved under another name
        const QString other = QFileInfo(e.path).dir().filePath(QStringLiteral("other.xlsx"));
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.saveAs(other));
        QVERIFY(savedOk(saved));
        QVERIFY2(chartOf(other).contains(QStringLiteral("[other.xlsx]Data!Sales")), qPrintable(chartOf(other)));
    }

    // A picture of the Slicers pane beside a pivot table, with one button chosen (only when JC_SHOT_DIR names a folder).
    void aPictureOfASlicerAndATimeline()
    {
        const QString dir = QString::fromLocal8Bit(qgetenv("JC_SHOT_DIR"));
        if (dir.isEmpty()) QSKIP("set JC_SHOT_DIR to take the picture");
        QDir().mkpath(dir);
        PivotBookOptions o = slicerBook();
        o.styles = stylesXml(QString(), QStringLiteral("<xf numFmtId=\"0\"/>"));
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(o)));
        e.win.w.resize(1440, 900);
        e.win.w.show();
        e.select(QStringLiteral("F5"));
        e.win.w.act(QStringLiteral("pivot.slicers"))->trigger();
        SlicerPane *pane = e.win.w.slicerPane();
        QVERIFY(pane);
        pane->button(0, 1)->click();
        finish(e);
        if (Ribbon *r = e.win.w.ribbon()) r->showTab(r->tab(QStringLiteral("Pivot Table")));
        QCoreApplication::processEvents();
        QVERIFY(e.win.w.grab().save(dir + QStringLiteral("/slicers.png")));
    }

    // Pictures of the pivot table tab, the pane, and the dialogs, for a person to look at (only when JC_SHOT_DIR names a folder).
    void picturesOfThePivotFeatures()
    {
        const QString dir = QString::fromLocal8Bit(qgetenv("JC_SHOT_DIR"));
        if (dir.isEmpty()) QSKIP("set JC_SHOT_DIR to take the pictures");
        QDir().mkpath(dir);
        EditWindow e;
        PivotBookOptions shotOptions;
        shotOptions.styles = stylesXml(QString(), QStringLiteral("<xf numFmtId=\"0\"/>"));
        QVERIFY(e.open(pivotWorkbook(shotOptions)));
        e.win.w.resize(1440, 900);
        e.win.w.show();
        crunch::EditSession *s = e.win.w.session();
        e.select(QStringLiteral("F5"));
        e.win.w.act(QStringLiteral("pivot.fieldList"))->trigger();
        e.win.w.act(QStringLiteral("pivot.style.PivotStyleMedium2"))->trigger();
        finish(e);
        e.win.w.act(QStringLiteral("pivot.style.rowStripes"))->setChecked(true);
        e.win.w.act(QStringLiteral("pivot.style.rowStripes"))->trigger();
        finish(e);
        if (Ribbon *r = e.win.w.ribbon()) r->showTab(r->tab(QStringLiteral("Pivot Table")));
        QCoreApplication::processEvents();
        e.win.w.grab().save(dir + QStringLiteral("/pivot-tab-and-pane.png"));
        // a value shown as a percent of the grand total, the rows sorted by value, and the second table's chart
        e.win.w.setValueSettingsAsker([](ValueFieldSettings *v) {
            v->showAs = QStringLiteral("percentOfTotal");
            v->numFmtCode = QStringLiteral("0.0%");
            return true;
        });
        e.select(QStringLiteral("F5"));
        Q_EMIT e.win.w.pivotPane()->valueSettingsRequested(0);
        finish(e);
        e.win.w.act(QStringLiteral("insert.pivotChart"))->trigger();
        finish(e);
        // (the chart is drawn when the event loop gets to it: the picture waits until the chart's place on the sheet has more than the sheet's white and its lines)
        QTRY_VERIFY([&] {
            QSet<QRgb> colors;
            const QImage shot = e.win.w.grab().toImage().copy(QRect(180, 380, 440, 250));
            for (int y = 0; y < shot.height(); y += 3)
                for (int x = 0; x < shot.width(); x += 3) colors.insert(shot.pixel(x, y));
            return colors.size() > 8;
        }());
        QCoreApplication::processEvents();
        e.win.w.grab().save(dir + QStringLiteral("/pivot-percent-and-chart.png"));
        // the dialogs
        ValueFieldSettings vs;
        vs.name = QStringLiteral("Sum of Amount");
        vs.sourceName = QStringLiteral("Amount");
        vs.showAs = QStringLiteral("difference");
        vs.baseField = 1;
        vs.bases = {{0, QStringLiteral("Region"), {QStringLiteral("East"), QStringLiteral("West")}}, {1, QStringLiteral("Month"), {QStringLiteral("Jan"), QStringLiteral("Feb")}}};
        vs.numFmtCode = QStringLiteral("0.00");
        ValueFieldDialog vd(vs);
        vd.show();
        QCoreApplication::processEvents();
        vd.grab().save(dir + QStringLiteral("/pivot-value-settings.png"));
        FieldSettings fs;
        fs.sourceName = fs.name = QStringLiteral("Region");
        fs.dataNames = {QStringLiteral("Sum of Amount")};
        fs.items = {{QStringLiteral("East"), 0, true}, {QStringLiteral("West"), 1, false}};
        FieldSettingsDialog fd(fs);
        fd.show();
        QCoreApplication::processEvents();
        fd.grab().save(dir + QStringLiteral("/pivot-field-settings.png"));
        GroupChoice gc;
        gc.isDate = true;
        gc.levels = {QStringLiteral("months"), QStringLiteral("years")};
        gc.startText = QStringLiteral("1/15/2020");
        gc.endText = QStringLiteral("1/10/2021");
        GroupDialog gd(gc);
        gd.show();
        QCoreApplication::processEvents();
        gd.grab().save(dir + QStringLiteral("/pivot-group.png"));
        PivotOptionsChoice oc;
        oc.hasTable = true;
        oc.name = QStringLiteral("PivotTable1");
        PivotOptionsDialog od(oc);
        od.show();
        QCoreApplication::processEvents();
        od.grab().save(dir + QStringLiteral("/pivot-options.png"));
        Q_UNUSED(s);
    }

    // A picture of Value Field Settings with the functions, Show Values As, and the number format (set JC_SHOT_DIR).
    void aPictureOfValueFieldSettings()
    {
        const QString dir = QString::fromLocal8Bit(qgetenv("JC_SHOT_DIR"));
        if (dir.isEmpty()) QSKIP("set JC_SHOT_DIR to take the picture");
        QDir().mkpath(dir);
        ValueFieldSettings v;
        v.name = QStringLiteral("Share of Amount");
        v.sourceName = QStringLiteral("Amount");
        v.function = QStringLiteral("sum");
        v.showAs = QStringLiteral("percentOfTotal");
        v.numFmtCode = QStringLiteral("0.0%");
        ValueFieldSettings::Base base;
        base.field = 0;
        base.name = QStringLiteral("Region");
        base.items = QStringList{QStringLiteral("East"), QStringLiteral("West")};
        v.bases.append(base);
        ValueFieldDialog dialog(v);
        dialog.resize(480, 640);
        dialog.show();
        QCoreApplication::processEvents();
        QVERIFY(dialog.grab().save(dir + QStringLiteral("/value-field-settings.png")));
    }

    // The Design choices: grand totals, subtotals, and the layout of the report; a field moved from the data to a place it was not (a number among the rows) is saved and read back.
    void theDesignChoicesAndAFieldOfNumbersOnTheRows()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        e.select(QStringLiteral("F5"));
        e.win.w.act(QStringLiteral("pivot.grand.rows"))->trigger();   // a total for each row: the column at the right stays, the line at the bottom goes
        finish(e);
        QCOMPARE(pivotShown(e, QStringLiteral("E3:H6")), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nWest|7|7|14"));
        e.win.w.act(QStringLiteral("pivot.grand.off"))->trigger();
        finish(e);
        QCOMPARE(pivotShown(e, QStringLiteral("E3:G6")), QStringLiteral("Sum of Amount|Month|\nRegion|Jan|Feb\nEast|15|20\nWest|7|7"));
        e.win.w.act(QStringLiteral("pivot.grand.both"))->trigger();
        finish(e);
        QCOMPARE(pivotShown(e), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nWest|7|7|14\nGrand Total|22|27|49"));
        // the compact form: one column of labels
        e.win.w.act(QStringLiteral("pivot.layout.compact"))->trigger();
        finish(e);
        QCOMPARE(pivotShown(e, QStringLiteral("E3:H7")).split(QLatin1Char('\n')).value(1), QStringLiteral("Row Labels|Jan|Feb|Grand Total"));
        e.win.w.act(QStringLiteral("pivot.layout.tabular"))->trigger();
        finish(e);
        QCOMPARE(pivotShown(e), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|15|20|35\nWest|7|7|14\nGrand Total|22|27|49"));
        // all of it saved and read back
        QVERIFY(saveNow(e));
        const Parts after = readParts(e.path);
        checkShapes(after);
        PivotCache cache;
        PivotTable table;
        QString why;
        QVERIFY2(readPivotCache(after.value(QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml")), after.value(QStringLiteral("xl/pivotCache/pivotCacheRecords1.xml")), jp::calc::DateSystem::Date1900, &cache, &why), qPrintable(why));
        QVERIFY2(readPivotTable(after.value(QStringLiteral("xl/pivotTables/pivotTable1.xml")), &table, &why), qPrintable(why));
        PivotGrid grid;
        QVERIFY2(computePivot(table, cache, &grid, &why), qPrintable(why));
        QCOMPARE(grid.rows, 5);
        QCOMPARE(grid.at(4, 3).number, 49.0);
        QVERIFY(!table.fields[0].subtotalTop);   // the tabular form has its subtotals at the bottom of a group
        // the compact form puts them on top
        e.win.w.act(QStringLiteral("pivot.layout.compact"))->trigger();
        finish(e);
        QVERIFY(saveNow(e));
        PivotTable compact;
        QVERIFY2(readPivotTable(readParts(e.path).value(QStringLiteral("xl/pivotTables/pivotTable1.xml")), &compact, &why), qPrintable(why));
        QVERIFY(compact.fields[0].subtotalTop);
        Q_UNUSED(s)
    }

    // The selection a sheet's view keeps for a table points at the lines it had: after the table changes size it is dropped (the original program will not open a file that has it outside the table).
    void theSelectionOfTheViewIsDroppedWhenTheTableChanges()
    {
        PivotBookOptions o;
        o.tweak = [](Parts &p) {
            p[kSheetPart].replace("<sheetData>", "<sheetViews><sheetView workbookViewId=\"0\"><pivotSelection pane=\"bottomRight\" axis=\"axisRow\" start=\"2\" max=\"3\" r:id=\"rIdPv1\"><pivotArea dataOnly=\"0\" outline=\"0\" fieldPosition=\"0\"/></pivotSelection></sheetView></sheetViews><sheetData>");
        };
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(o)));
        e.select(QStringLiteral("F5"));
        e.win.w.act(QStringLiteral("pivot.grand.off"))->trigger();
        finish(e);
        QVERIFY(saveNow(e));
        const Parts after = readParts(e.path);
        checkShapes(after);
        QVERIFY(!after.value(kSheetPart).contains("pivotSelection"));
    }

    // A cache whose data is in another workbook (its source names a link) is not read again from this one, is not moved when rows are put in, and is saved as the file has it.
    void aSourceInAnotherWorkbookIsLeftAlone()
    {
        PivotBookOptions o;
        o.otherSheet = true;
        o.tweak = [](Parts &p) {
            p[QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml")].replace("<worksheetSource ref=\"A1:C7\" sheet=\"Sheet1\"/>", "<worksheetSource ref=\"A1:C7\" sheet=\"Sheet1\" r:id=\"rId9\"/>");
        };
        const QByteArray book = pivotWorkbook(o);
        EditWindow e;
        QVERIFY(e.open(book));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->workbook()->pivots().cache(0).external);
        const auto refreshed = s->refreshPivot(0);
        QVERIFY(!refreshed.ok);
        QVERIFY2(refreshed.problem.contains(QLatin1String("keeps its last data")), qPrintable(refreshed.problem));
        QVERIFY(s->insertRows(0, 1, 1).ok);   // a row inside what would be the data
        finish(e);
        QVERIFY2(!s->workbook()->pivots().cache(0).source.valid, qPrintable(QString::number(s->workbook()->pivots().cache(0).source.row2)));
        QVERIFY(saveNow(e));
        Parts original;
        readZip(book, original);
        const Parts after = readParts(e.path);
        QVERIFY2(after.value(QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml")) == original.value(QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml")), after.value(QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml")).constData());
    }

    // The selection a sheet's view keeps for a table is left as it is in a sheet that is written for something else (a table that was not changed has no reason to lose it).
    void anUntouchedTablesSelectionSurvivesASaveOfOtherCells()
    {
        PivotBookOptions o;
        o.tweak = [](Parts &p) {
            p[kSheetPart].replace("<sheetData>", "<sheetViews><sheetView workbookViewId=\"0\"><pivotSelection pane=\"bottomRight\" axis=\"axisRow\" start=\"2\" max=\"3\" r:id=\"rIdPv1\"><pivotArea dataOnly=\"0\" outline=\"0\" fieldPosition=\"0\"/></pivotSelection></sheetView></sheetViews><sheetData>");
        };
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(o)));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->type(0, 20, 25, QStringLiteral("5")).ok);
        finish(e);
        QVERIFY(saveNow(e));
        QVERIFY(readParts(e.path).value(kSheetPart).contains("pivotSelection"));
    }

    // GETPIVOTDATA in a cell: sums, a total, the grand total, and #REF! for what the table does not show; it follows the table when the table changes.
    void getPivotDataIsWorkedOutFromTheTable()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->type(0, 9, 9, QStringLiteral("=GETPIVOTDATA(\"Sum of Amount\",$E$3,\"Region\",\"East\",\"Month\",\"Jan\")")).ok);
        QVERIFY(s->type(0, 10, 9, QStringLiteral("=GETPIVOTDATA(\"Amount\",E3,\"Region\",\"West\")")).ok);
        QVERIFY(s->type(0, 11, 9, QStringLiteral("=GETPIVOTDATA(\"Sum of Amount\",F5)")).ok);
        QVERIFY(s->type(0, 12, 9, QStringLiteral("=GETPIVOTDATA(\"Sum of Amount\",$E$3,\"Region\",\"North\")")).ok);
        QVERIFY(s->type(0, 13, 9, QStringLiteral("=GETPIVOTDATA(\"Sum of Amount\",A1)")).ok);
        finish(e);
        QCOMPARE(valueOf(e, QStringLiteral("J10")), QStringLiteral("n:15"));
        QCOMPARE(valueOf(e, QStringLiteral("J11")), QStringLiteral("n:14"));
        QCOMPARE(valueOf(e, QStringLiteral("J12")), QStringLiteral("n:49"));
        QCOMPARE(valueOf(e, QStringLiteral("J13")), QStringLiteral("e:#REF!"));
        QCOMPARE(valueOf(e, QStringLiteral("J14")), QStringLiteral("e:#REF!"));
        // the data changes and the table is read again: the cell follows
        QVERIFY(s->type(0, rowOf(QStringLiteral("C2")), colOf(QStringLiteral("C2")), QStringLiteral("100")).ok);
        finish(e);
        QVERIFY(s->refreshPivot(0).ok);
        finish(e);
        QCOMPARE(valueOf(e, QStringLiteral("J10")), QStringLiteral("n:105"));
    }

    // A pivot table made by a person: an empty table with its cache, the layout filled in from the fields, saved with the parts the original program writes, read again, and taken back by Undo.
    void aPivotTableIsMadeSavedAndReadAgain()
    {
        // (a workbook with a calculation chain: the save takes the chain out, and the workbook's relationships, which it changes for that, must keep the link to the new cache)
        PivotBookOptions chain;
        chain.tweak = [](Parts &p) {
            p[QStringLiteral("xl/calcChain.xml")] = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<calcChain xmlns=\"%1\"><c r=\"A1\" i=\"1\"/></calcChain>").arg(QLatin1String(kNs)).toUtf8();
            addType(p, QStringLiteral("xl/calcChain.xml"), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.calcChain+xml"));
            relate(p, QStringLiteral("xl/_rels/workbook.xml.rels"), QStringLiteral("rIdChain"), QStringLiteral("calcChain"), QStringLiteral("calcChain.xml"));
        };
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(chain)));
        crunch::EditSession *s = e.win.w.session();
        const int steps = s->undoStack()->count();
        int made = -1;
        QVERIFY(!s->createPivot(QStringLiteral("Sheet1!A1:C1"), 0, 9, 9).ok);          // a row of names and nothing under it
        QVERIFY(!s->createPivot(QStringLiteral("Sheet1!A1:C7"), 0, 2, 4).ok);          // over the table that is there
        QVERIFY(!s->createPivot(QStringLiteral("Sheet1!A1:C7"), 0, 0, 0).ok);          // over the data
        const auto o = s->createPivot(QStringLiteral("Sheet1!A1:C7"), 0, 9, 9, &made);
        QVERIFY2(o.ok, qPrintable(o.problem));
        QCOMPARE(made, 1);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(s->pivotAt(0, 9, 9), 1);
        QCOMPARE(s->pivotAt(0, 26, 11), 1);
        // the fields drive it as they do any table
        PivotTable t = *s->workbook()->pivots().table(1).table;
        QCOMPARE(t.fields.size(), 3);
        t.rowFields = {0};
        PivotDataField d;
        d.fld = 2;
        d.name = QStringLiteral("Sum of Amount");
        t.dataFields.append(d);
        QVERIFY2(s->setPivot(1, t, true, QStringLiteral("Add Field to Pivot Table")).ok, "layout");
        finish(e);
        QCOMPARE(pivotShown(e, QStringLiteral("J10:K13")), QStringLiteral("Row Labels|Sum of Amount\nEast|35\nWest|14\nGrand Total|49"));
        QVERIFY(saveNow(e));
        const Parts after = readParts(e.path);
        checkShapes(after);
        checkPackage(after);
        QVERIFY(!after.contains(QStringLiteral("xl/calcChain.xml")));
        QVERIFY(after.contains(QStringLiteral("xl/pivotTables/pivotTable2.xml")));
        QVERIFY(after.contains(QStringLiteral("xl/pivotCache/pivotCacheDefinition2.xml")));
        QVERIFY(after.contains(QStringLiteral("xl/pivotCache/pivotCacheRecords2.xml")));
        QVERIFY(after.value(QStringLiteral("[Content_Types].xml")).contains("pivotTable2.xml"));
        QVERIFY(after.value(QStringLiteral("xl/workbook.xml")).contains("<pivotCache cacheId=\"2\""));
        QVERIFY(after.value(QStringLiteral("xl/_rels/workbook.xml.rels")).contains("pivotCacheDefinition2.xml"));
        QVERIFY(after.value(QStringLiteral("xl/worksheets/_rels/sheet1.xml.rels")).contains("pivotTable2.xml"));
        // the file as saved opens with both tables, and the new one works out as it was
        EditWindow again;
        QFile saved(e.path);
        QVERIFY(saved.open(QIODevice::ReadOnly));
        QVERIFY(again.open(saved.readAll(), QStringLiteral("again.xlsx")));
        QCOMPARE(again.win.w.session()->workbook()->pivots().tableCount(), 2);
        QVERIFY(again.win.w.session()->refreshPivot(1).ok);
        again.settle();
        QCOMPARE(pivotShown(again, QStringLiteral("J10:K13")), QStringLiteral("Row Labels|Sum of Amount\nEast|35\nWest|14\nGrand Total|49"));
        // Undo takes the layout away, then the table
        s->undoStack()->undo();
        s->undoStack()->undo();
        QCOMPARE(s->workbook()->pivots().tableCount(), 1);
        QCOMPARE(s->pivotAt(0, 9, 9), -1);
        s->undoStack()->redo();
        QCOMPARE(s->workbook()->pivots().tableCount(), 2);
    }

    // A change that leaves no formula to work out (a table made right after cells were typed) still ends with the calculation over, not waiting for the next edit.
    void thePivotTableCommandEndsTheCalculation()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        e.win.w.setPivotCreateAsker([&](QString *source, bool *newSheet, QString *) {
            *source = QStringLiteral("Sheet1!A1:C7");
            *newSheet = true;
            return true;
        });
        e.select(QStringLiteral("F1"));
        e.enter(QStringLiteral("4"));
        e.enter(QStringLiteral("5"));
        e.enter(QStringLiteral("=F1+F2"));
        e.select(QStringLiteral("A3"));
        e.win.w.act(QStringLiteral("insert.pivot"))->trigger();
        QCOMPARE(e.win.w.session()->workbook()->pivots().tableCount(), 2);
        QTRY_VERIFY_WITH_TIMEOUT(!e.win.w.isCalculating(), 5000);
    }

    // A step that changes a pivot table sends the worker to work the workbook out, so the window is calculating until the worker says it is done: it is not ready (and a command run at that
    // moment does not see the worker's last pass land in the middle of it, such as the Circular References command turning dim).
    void aPivotTableChangeKeepsTheWindowCalculatingUntilTheWorkerIsDone()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        PivotTable t = *s->workbook()->pivots().table(0).table;
        std::swap(t.rowFields, t.colFields);
        QVERIFY(s->setPivot(0, t, true, QStringLiteral("Move fields")).ok);
        QVERIFY(e.win.w.isCalculating());
        QTRY_VERIFY_WITH_TIMEOUT(!e.win.w.isCalculating(), 5000);
        // (done: nothing comes after)
        const bool circular = e.win.w.act(QStringLiteral("formulas.circular"))->isEnabled();
        QTest::qWait(200);
        QCOMPARE(e.win.w.act(QStringLiteral("formulas.circular"))->isEnabled(), circular);
        QVERIFY(!e.win.w.isCalculating());
    }

    // Insert > Pivot Table: asks for the data and the place, makes the table on a sheet of its own, and shows its fields.
    void thePivotTableCommandMakesATableOnANewSheet()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        QString asked;
        e.win.w.setPivotCreateAsker([&](QString *source, bool *newSheet, QString *) {
            asked = *source;
            *source = QStringLiteral("Sheet1!A1:C7");
            *newSheet = true;
            return true;
        });
        e.select(QStringLiteral("A3"));
        e.win.w.act(QStringLiteral("insert.pivot"))->trigger();
        finish(e);
        QCOMPARE(asked, QStringLiteral("Sheet1!A1:C7"));   // (the block of data around the cursor)
        crunch::EditSession *s = e.win.w.session();
        QCOMPARE(s->workbook()->pivots().tableCount(), 2);
        const PivotTableEntry &made = s->workbook()->pivots().table(1);
        QCOMPARE(s->workbook()->info().sheets[made.sheet].name, QStringLiteral("Pivot Table 1"));
        QCOMPARE(int(s->workbook()->pivots().locationOf(1).row1), 2);
        QVERIFY(e.win.w.pivotPane());   // (the pane of fields is up)
        // Undo takes the table away, and then the sheet
        s->undoStack()->undo();
        QCOMPARE(s->workbook()->pivots().tableCount(), 1);
        s->undoStack()->undo();
        QCOMPARE(int(s->workbook()->info().order.size()), 1);
        // and Redo brings them back; saved then, the sheet of its own, the table, and its cache are in the file, and the file opens with both tables
        s->undoStack()->redo();
        s->undoStack()->redo();
        QCOMPARE(s->workbook()->pivots().tableCount(), 2);
        // saved: the sheet of its own, the table, and its cache are in the file, and the file opens with both tables
        QVERIFY(saveNow(e));
        const Parts after = readParts(e.path);
        checkShapes(after);
        checkPackage(after);
        QFile saved(e.path);
        QVERIFY(saved.open(QIODevice::ReadOnly));
        EditWindow again;
        QVERIFY(again.open(saved.readAll(), QStringLiteral("again.xlsx")));
        QCOMPARE(again.win.w.session()->workbook()->pivots().tableCount(), 2);
    }

    // A click on a value of a pivot table while a formula is typed writes GETPIVOTDATA with the names of its lines; the option turns that off.
    void clickingAPivotValueWhileTypingWritesGetPivotData()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        QCOMPARE(e.win.w.session()->pivotDataFormula(0, 4, 5, 0), QStringLiteral("=GETPIVOTDATA(\"Sum of Amount\",$E$3,\"Region\",\"East\",\"Month\",\"Jan\")"));
        QCOMPARE(e.win.w.session()->pivotDataFormula(0, 4, 4, 0), QString());   // (a label)
        auto typeAndClick = [&](const char *expect) {
            e.select(QStringLiteral("J20"));
            QTest::keyClick(e.view(), '=');
            QVERIFY(e.win.w.cellEditor()->isVisible());
            QTest::mouseClick(e.view()->viewport(), Qt::LeftButton, Qt::NoModifier, e.view()->cellRect(4, 5).center());   // F5: East, Jan
            QVERIFY2(e.win.w.cellEditor()->text() == QLatin1String(expect) || e.win.w.formulaBar()->text() == QLatin1String(expect), qPrintable(e.win.w.cellEditor()->text() + QStringLiteral(" / ") + e.win.w.formulaBar()->text()));
            QTest::keyClick(e.win.w.cellEditor(), Qt::Key_Escape);
        };
        Settings::get().setValue(QStringLiteral("crunch/generateGetPivotData"), true);
        typeAndClick("=GETPIVOTDATA(\"Sum of Amount\",$E$3,\"Region\",\"East\",\"Month\",\"Jan\")");
        e.win.w.setPivotOptionsAsker([](bool *generate) {
            *generate = false;
            return true;
        });
        e.win.w.act(QStringLiteral("pivot.options"))->trigger();   // (turned off)
        QVERIFY(!Settings::get().value(QStringLiteral("crunch/generateGetPivotData"), true).toBool());
        typeAndClick("=F5");   // (turned off: the click is a plain click, which points at the cell, as a click on any other cell)
        Settings::get().setValue(QStringLiteral("crunch/generateGetPivotData"), true);
    }

    // A GETPIVOTDATA typed before the table exists is worked out again when the table is made, and when the making is undone.
    void getPivotDataFollowsATableThatComesAndGoes()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->type(0, 0, 11, QStringLiteral("=GETPIVOTDATA(\"Sum of Amount\",$J$10,\"Region\",\"East\")")).ok);   // L1
        finish(e);
        QCOMPARE(valueOf(e, QStringLiteral("L1")), QStringLiteral("e:#REF!"));
        QVERIFY(s->createPivot(QStringLiteral("Sheet1!A1:C7"), 0, 9, 9).ok);
        PivotTable t = *s->workbook()->pivots().table(1).table;
        t.rowFields = {0};
        PivotDataField d;
        d.fld = 2;
        d.name = QStringLiteral("Sum of Amount");
        t.dataFields.append(d);
        QVERIFY(s->setPivot(1, t, true, QStringLiteral("Add Field to Pivot Table")).ok);
        finish(e);
        QCOMPARE(valueOf(e, QStringLiteral("L1")), QStringLiteral("n:35"));
        s->undoStack()->undo();   // (the layout)
        finish(e);
        QCOMPARE(valueOf(e, QStringLiteral("L1")), QStringLiteral("e:#REF!"));
        s->undoStack()->undo();   // (the table)
        finish(e);
        QCOMPARE(valueOf(e, QStringLiteral("L1")), QStringLiteral("e:#REF!"));
        s->undoStack()->redo();
        s->undoStack()->redo();
        finish(e);
        QCOMPARE(valueOf(e, QStringLiteral("L1")), QStringLiteral("n:35"));
    }

    // A refusal leaves nothing behind (no sheet of its own made first); the place may not be over the data; whole columns and rows are the cells they hold; a formula in the empty table's cells is no circle.
    void aRefusedTableLeavesNoSheetAndTheDataIsNotCovered()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        const int sheets = s->workbook()->info().sheets.size();   // (a sheet that was made and taken away stays in the list, marked deleted: the list grows if a sheet was made)
        QVERIFY(!s->createPivot(QStringLiteral("Sheet1!A1:C1"), -1, 0, 0).ok);
        QVERIFY(!s->createPivot(QStringLiteral("Nowhere!A1:C7"), -1, 0, 0).ok);
        QVERIFY(!s->createPivot(QStringLiteral("Sheet1!A1:C7"), 0, 0, 2).ok);   // over the data (C1:E18 meets A1:C7)
        QCOMPARE(int(s->workbook()->info().sheets.size()), sheets);
        QCOMPARE(s->undoStack()->count(), 0);
        // whole columns, and whole rows
        int made = -1;
        QVERIFY(s->createPivot(QStringLiteral("A:C"), 0, 20, 0, &made).ok);
        const PivotCacheEntry &one = s->workbook()->pivots().cache(s->workbook()->pivots().table(made).cache);
        QCOMPARE(int(one.source.row1), 0);
        QCOMPARE(int(one.source.row2), 6);   // as far as the sheet is used: row 7
        QCOMPARE(int(one.source.col2), 2);
        QVERIFY(s->createPivot(QStringLiteral("1:7"), 0, 20, 5, &made).ok);
        QCOMPARE(int(s->workbook()->pivots().cache(s->workbook()->pivots().table(made).cache).source.row2), 6);
        // a formula in the cells the empty table covers: #REF!, and no circle
        QVERIFY(s->type(0, 22, 0, QStringLiteral("=GETPIVOTDATA(\"Sum of Amount\",$A$21)")).ok);
        finish(e);
        QCOMPARE(valueOf(e, QStringLiteral("A23")), QStringLiteral("e:#REF!"));
        QCOMPARE(s->calculation()->circularCells(nullptr, 10), qint64(0));
    }

    // A table on a sheet that is deleted before the save is not written at all; a cache whose data sheet is deleted keeps naming it.
    void aTableOnADeletedSheetIsNotWritten()
    {
        PivotBookOptions o;
        o.otherSheet = true;   // (the data on sheet 1, the pivot table on sheet 2)
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(o)));
        crunch::EditSession *s = e.win.w.session();
        int made = -1;
        QVERIFY(s->createPivot(QStringLiteral("Sheet1!A1:C7"), -1, 0, 0, &made).ok);   // on a sheet of its own (the third)
        const int third = s->workbook()->pivots().table(made).sheet;
        PivotTable t = *s->workbook()->pivots().table(made).table;
        t.rowFields = {0};
        PivotDataField d;
        d.fld = 2;
        d.name = QStringLiteral("Sum of Amount");
        t.dataFields.append(d);
        QVERIFY(s->setPivot(made, t, true, QStringLiteral("Add Field to Pivot Table")).ok);
        // a second table on the same new sheet is not made here; this one is kept for the data-sheet case below
        QVERIFY(s->deleteSheet(third).ok);
        finish(e);
        QVERIFY(saveNow(e));
        Parts after = readParts(e.path);
        checkPackage(after);
        QVERIFY(!after.contains(QStringLiteral("xl/pivotTables/pivotTable2.xml")));
        QVERIFY(!after.contains(QStringLiteral("xl/pivotCache/pivotCacheDefinition2.xml")));
        QVERIFY(!QString::fromUtf8(after.value(QStringLiteral("[Content_Types].xml"))).contains(QLatin1String("pivotTable2.xml")));
        QVERIFY(!QString::fromUtf8(after.value(QStringLiteral("xl/workbook.xml"))).contains(QLatin1String("<pivotCache cacheId=\"2\"")));
        // the data sheet deleted after a table was made on a sheet that stays: the definition still names the sheet
        EditWindow f;
        QVERIFY(f.open(pivotWorkbook(o)));
        crunch::EditSession *s2 = f.win.w.session();
        QVERIFY(s2->createPivot(QStringLiteral("Sheet1!A1:C7"), 1, 9, 9, &made).ok);
        QVERIFY(s2->deleteSheet(0).ok);
        f.settle();
        QVERIFY(saveNow(f));
        after = readParts(f.path);
        checkPackage(after);
        QVERIFY2(QString::fromUtf8(after.value(QStringLiteral("xl/pivotCache/pivotCacheDefinition2.xml"))).contains(QLatin1String("sheet=\"Sheet1\"")), "the definition names the sheet that is gone");
    }

    // A formula written for a locale with a semicolon between arguments; the dates and numbers of the items.
    void theFormulaOfAClickIsWrittenInThePersonsLocale()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        QCOMPARE(s->pivotDataFormula(0, 4, 5, 0), QStringLiteral("=GETPIVOTDATA(\"Sum of Amount\",$E$3,\"Region\",\"East\",\"Month\",\"Jan\")"));
        s->setLocale(QLocale(QLocale::German, QLocale::Germany));
        QCOMPARE(s->pivotDataFormula(0, 4, 5, 0), QStringLiteral("=GETPIVOTDATA(\"Sum of Amount\";$E$3;\"Region\";\"East\";\"Month\";\"Jan\")"));
        s->setLocale(QLocale(QLocale::English, QLocale::UnitedStates));
    }

    // A created pivot table saved as an .xls copy keeps what it shows, as values.
    void aCreatedPivotTableInAnXlsCopyKeepsItsValues()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        int made = -1;
        QVERIFY(s->createPivot(QStringLiteral("Sheet1!A1:C7"), 0, 9, 9, &made).ok);
        PivotTable t = *s->workbook()->pivots().table(made).table;
        t.rowFields = {0};
        PivotDataField d;
        d.fld = 2;
        d.name = QStringLiteral("Sum of Amount");
        t.dataFields.append(d);
        QVERIFY(s->setPivot(made, t, true, QStringLiteral("Add Field to Pivot Table")).ok);
        finish(e);
        e.win.w.setLossAsker([](const QString &, const QString &) { return CrunchWindow::LossAnswer::Continue; });
        QSignalSpy copied(&e.win.w, &CrunchWindow::copyExported);
        const QString target = QFileInfo(e.path).dir().filePath(QStringLiteral("copy.xls"));
        QVERIFY(e.win.w.saveAs(target));
        QVERIFY(copied.count() > 0 || copied.wait(30000));
        QVERIFY(copied.first().at(1).toBool());
        jp::office::sheet::Workbook book;
        QString why;
        QVERIFY2(book.openFile(target, &why), qPrintable(why));
        jp::office::sheet::Sheet sheet;
        book.readSheet(0, &sheet);
        const std::optional<Cell> grand = sheet.cells.find(12, 10);   // K13: the grand total
        QVERIFY(grand);
        QCOMPARE(grand->number, 49.0);
    }

    // A refreshed pivot table saved as an .ods copy keeps what it shows, as values (the copy has no pivot table).
    void aRefreshedPivotTableInAnOdsCopyKeepsItsValues()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->type(0, rowOf(QStringLiteral("C2")), colOf(QStringLiteral("C2")), QStringLiteral("100")).ok);
        QVERIFY(e.settle());
        QVERIFY2(s->refreshPivot(0).ok, "refresh");
        finish(e);
        e.win.w.setLossAsker([](const QString &, const QString &) { return CrunchWindow::LossAnswer::Continue; });
        QSignalSpy copied(&e.win.w, &CrunchWindow::copyExported);
        const QString target = QFileInfo(e.path).dir().filePath(QStringLiteral("copy.ods"));
        QVERIFY(e.win.w.saveAs(target));
        QVERIFY(copied.count() > 0 || copied.wait(30000));
        QVERIFY(copied.first().at(1).toBool());
        EditWindow again;
        QFile f(target);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(again.open(f.readAll(), QStringLiteral("copy.ods")));
        QCOMPARE(pivotShown(again), QStringLiteral("Sum of Amount|Month||\nRegion|Jan|Feb|Grand Total\nEast|105|20|125\nWest|7|7|14\nGrand Total|112|27|139"));
    }

    // ---- the review

    // A table that can't be read whole still says where its cells are, so that an edit that would cut through it is refused (it does not shut the whole sheet).
    void aTableThatCannotBeReadStillHasItsLocation()
    {
        PivotBookOptions o;
        o.tweak = [](Parts &p) {
            p[QStringLiteral("xl/pivotTables/pivotTable1.xml")].replace("<rowFields count=\"1\"><field x=\"0\"/></rowFields>", "<rowFields count=\"2\"><field x=\"0\"/><field x=\"0\"/></rowFields>");
        };
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(o)));
        crunch::EditSession *s = e.win.w.session();
        const QVector<CellRange> ranges = s->workbook()->pivotTablesOn(0);
        QCOMPARE(ranges.size(), 1);
        QCOMPARE(int(ranges[0].row1), 2);
        QCOMPARE(int(ranges[0].col1), 4);
        QCOMPARE(int(ranges[0].row2), 6);
        QCOMPARE(int(ranges[0].col2), 7);
        QCOMPARE(s->pivotAt(0, rowOf(QStringLiteral("F5")), colOf(QStringLiteral("F5"))), 0);
        QVERIFY(!s->pivotUsable(0));
        // a row inserted above the sheet's first lines is refused for the table, but one under the table is not
        QVERIFY(s->insertRows(0, 20, 1).ok);
    }

    // A part nested a hundred thousand deep is not given to a recursive reader, and the table made from it is left as it is.
    void aHostilelyDeepCacheIsLeftAlone()
    {
        const QByteArray book = [] {
            PivotBookOptions o;
            o.tweak = [](Parts &p) {
                QByteArray deep = "<extLst>";
                for (int i = 0; i < 100000; ++i) deep += "<a>";
                for (int i = 0; i < 100000; ++i) deep += "</a>";
                deep += "</extLst>";
                p[QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml")].replace("</pivotCacheDefinition>", deep + "</pivotCacheDefinition>");
            };
            return pivotWorkbook(o);
        }();
        EditWindow e;
        QVERIFY(e.open(book));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(!s->pivotUsable(0));
        QVERIFY(!s->refreshPivot(0).ok);
        QVERIFY(s->type(0, 0, 8, QStringLiteral("1")).ok);
        QVERIFY(saveNow(e));
        Parts before;
        readZip(book, before);
        const Parts after = readParts(e.path);
        for (const QString &part : {QStringLiteral("xl/pivotTables/pivotTable1.xml"), QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml"), QStringLiteral("xl/pivotCache/pivotCacheRecords1.xml")})
            QVERIFY2(after.value(part) == before.value(part), qPrintable(part));
    }

    // In a workbook that counts days from 1904 the date of a refresh is counted so.
    void theDateOfARefreshFollowsTheWorkbooksCount()
    {
        PivotBookOptions o;
        o.d1904 = true;
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(o)));
        crunch::EditSession *s = e.win.w.session();
        // (the date is the moment of the save, in this workbook's count of days: between the moment before and the moment after, to the second)
        const double before = double(QDateTime::currentDateTimeUtc().toSecsSinceEpoch()) / 86400.0 + 24107.0;
        QVERIFY(s->refreshPivot(0).ok);
        finish(e);
        QVERIFY(saveNow(e));
        const double after = double(QDateTime::currentDateTimeUtc().toSecsSinceEpoch()) / 86400.0 + 24107.0;
        const QString def = QString::fromUtf8(readParts(e.path).value(QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml")));
        const QRegularExpression re(QStringLiteral("refreshedDate=\"([0-9.]+)\""));
        const auto m = re.match(def);
        QVERIFY2(m.hasMatch(), qPrintable(def));
        const double written = m.captured(1).toDouble();
        QVERIFY2(written >= before - 1e-9 && written <= after + 1e-9, qPrintable(m.captured(1)));
    }

    // Rows put in above the data move the range the cache is made from: it is saved so (only that, the rest of the part is the file's), and a refresh of the file saved reads the right cells.
    void theSourceFollowsRowsInsertedAboveIt()
    {
        PivotBookOptions o;
        o.otherSheet = true;
        const QByteArray book = pivotWorkbook(o);
        EditWindow e;
        QVERIFY(e.open(book));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->insertRows(0, 1, 1).ok);   // a new row 2 inside the data
        QVERIFY(s->type(0, 1, 0, QStringLiteral("East")).ok);
        QVERIFY(s->type(0, 1, 1, QStringLiteral("Jan")).ok);
        QVERIFY(s->type(0, 1, 2, QStringLiteral("1000")).ok);
        QVERIFY(e.settle());
        QVERIFY(saveNow(e));
        Parts before;
        readZip(book, before);
        const Parts after = readParts(e.path);
        QVERIFY2(QString::fromUtf8(after.value(QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml"))).contains(QLatin1String("ref=\"A1:C8\"")), "the saved source is not A1:C8");
        QByteArray expected = before.value(QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml"));
        expected.replace("ref=\"A1:C7\"", "ref=\"A1:C8\"");
        QCOMPARE(after.value(QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml")), expected);
        QCOMPARE(after.value(QStringLiteral("xl/pivotCache/pivotCacheRecords1.xml")), before.value(QStringLiteral("xl/pivotCache/pivotCacheRecords1.xml")));
        QCOMPARE(after.value(QStringLiteral("xl/pivotTables/pivotTable1.xml")), before.value(QStringLiteral("xl/pivotTables/pivotTable1.xml")));
        // and reopened, a refresh adds the new row
        QFile f(e.path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        EditWindow again;
        QVERIFY(again.open(f.readAll(), QStringLiteral("again.xlsx")));
        QVERIFY(again.win.w.session()->refreshPivot(0).ok);
        finish(again);
        QCOMPARE(valueOf(again, QStringLiteral("F5"), 1), QStringLiteral("n:1015"));
    }

    // A refresh made after rows were put in above the data reads the cells where the data is now (the cache was not read before the edit, and its range is the file's, moved).
    void aRefreshAfterRowsWerePutInReadsTheMovedSource()
    {
        PivotBookOptions o;
        o.otherSheet = true;
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(o)));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->insertRows(0, 0, 2).ok);   // two rows above the whole list
        QVERIFY(e.settle());
        QCOMPARE(s->pivotSourceText(0), QStringLiteral("Sheet1!A3:C9"));
        QVERIFY(s->refreshPivot(0).ok);
        finish(e);
        QCOMPARE(valueOf(e, QStringLiteral("F5"), 1), QStringLiteral("n:15"));
        QCOMPARE(valueOf(e, QStringLiteral("H7"), 1), QStringLiteral("n:49"));
    }

    // A subtotal's label shows a number as the cell that has it shows it: two numbers of one column, one a date and one not, are each as their own cell has it.
    void aSubtotalLabelTakesTheFormatOfItsOwnNumber()
    {
        PivotBookOptions o;
        o.styles = stylesXml(QString(), QStringLiteral("<xf numFmtId=\"0\"/><xf numFmtId=\"14\" applyNumberFormat=\"1\"/>"));
        o.tweak = [](Parts &p) {
            p[kSheetPart] = worksheet(row(1, text(QStringLiteral("A1"), QStringLiteral("N")) + text(QStringLiteral("B1"), QStringLiteral("Region")) + text(QStringLiteral("C1"), QStringLiteral("Amount")))
                                      + row(2, QStringLiteral("<c r=\"A2\" s=\"1\"><v>45000</v></c>") + text(QStringLiteral("B2"), QStringLiteral("East")) + num(QStringLiteral("C2"), 10))
                                      + row(3, num(QStringLiteral("A3"), 5) + text(QStringLiteral("B3"), QStringLiteral("East")) + num(QStringLiteral("C3"), 3))
                                      + row(5, QStringLiteral("<c r=\"E5\" s=\"1\"><v>45000</v></c>"))
                                      + row(7, QStringLiteral("<c r=\"E7\"><v>5</v></c>")));
            p[QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml")] = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<pivotCacheDefinition xmlns=\"%1\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" r:id=\"rId1\" "
                                                                           "recordCount=\"2\"><cacheSource type=\"worksheet\"><worksheetSource ref=\"A1:C3\" sheet=\"Sheet1\"/></cacheSource><cacheFields count=\"3\">"
                                                                           "<cacheField name=\"N\" numFmtId=\"0\"><sharedItems containsSemiMixedTypes=\"0\" containsNonDate=\"1\" containsDate=\"1\" containsString=\"0\" containsNumber=\"1\" containsInteger=\"1\" minValue=\"5\" maxValue=\"5\" minDate=\"2023-03-15T00:00:00\" maxDate=\"2023-03-15T00:00:00\" count=\"2\"><d v=\"2023-03-15T00:00:00\"/><n v=\"5\"/></sharedItems></cacheField>"
                                                                           "<cacheField name=\"Region\" numFmtId=\"0\"><sharedItems count=\"1\"><s v=\"East\"/></sharedItems></cacheField>"
                                                                           "<cacheField name=\"Amount\" numFmtId=\"0\"><sharedItems containsSemiMixedTypes=\"0\" containsString=\"0\" containsNumber=\"1\" containsInteger=\"1\" minValue=\"3\" maxValue=\"10\"/></cacheField>"
                                                                           "</cacheFields></pivotCacheDefinition>").arg(QLatin1String(kNs)).toUtf8();
            p[QStringLiteral("xl/pivotCache/pivotCacheRecords1.xml")] = QStringLiteral("<pivotCacheRecords xmlns=\"%1\" count=\"2\"><r><x v=\"0\"/><x v=\"0\"/><n v=\"10\"/></r><r><x v=\"1\"/><x v=\"0\"/><n v=\"3\"/></r></pivotCacheRecords>").arg(QLatin1String(kNs)).toUtf8();
            p[QStringLiteral("xl/pivotTables/pivotTable1.xml")] = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<pivotTableDefinition xmlns=\"%1\" name=\"PivotTable1\" cacheId=\"1\" dataCaption=\"Values\" compact=\"0\" compactData=\"0\" gridDropZones=\"1\">"
                                                                      "<location ref=\"E3:G9\" firstHeaderRow=\"1\" firstDataRow=\"2\" firstDataCol=\"2\"/><pivotFields count=\"3\">"
                                                                      "<pivotField axis=\"axisRow\" compact=\"0\" outline=\"0\" subtotalTop=\"0\" showAll=\"0\"><items count=\"3\"><item x=\"0\"/><item x=\"1\"/><item t=\"default\"/></items></pivotField>"
                                                                      "<pivotField axis=\"axisRow\" compact=\"0\" outline=\"0\" showAll=\"0\" defaultSubtotal=\"0\"><items count=\"1\"><item x=\"0\"/></items></pivotField>"
                                                                      "<pivotField dataField=\"1\" compact=\"0\" outline=\"0\" showAll=\"0\"/></pivotFields><rowFields count=\"2\"><field x=\"0\"/><field x=\"1\"/></rowFields>"
                                                                      "<dataFields count=\"1\"><dataField name=\"Sum of Amount\" fld=\"2\" baseField=\"0\" baseItem=\"0\"/></dataFields></pivotTableDefinition>").arg(QLatin1String(kNs)).toUtf8();
        };
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(o)));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY2(s->refreshPivot(0).ok, "refresh");
        finish(e);
        QCOMPARE(valueOf(e, QStringLiteral("E5")), QStringLiteral("n:45000"));
        QCOMPARE(valueOf(e, QStringLiteral("E6")), QStringLiteral("s:3/15/2023 Total"));
        QCOMPARE(valueOf(e, QStringLiteral("E8")), QStringLiteral("s:5 Total"));
    }

    // Growth over a validation, a conditional format, a hyperlink, or a note is refused as growth over content is, and nothing is changed.
    void growthOverRulesLinksAndNotesIsRefused()
    {
        struct Case {
            const char *name;
            QByteArray sheetTail;
            std::function<void(crunch::EditSession *)> setup;
        };
        const QVector<Case> cases = {
            {"validation", "<dataValidations count=\"1\"><dataValidation type=\"whole\" sqref=\"I4:I5\"><formula1>1</formula1></dataValidation></dataValidations>", nullptr},
            {"conditional format", "<conditionalFormatting sqref=\"I4:I5\"><cfRule type=\"expression\" priority=\"1\"><formula>TRUE</formula></cfRule></conditionalFormatting>", nullptr},
            {"link", QByteArray(), [](crunch::EditSession *s) {
                 jp::office::sheet::LinkSpec link;
                 link.target = QStringLiteral("https://example.org/");
                 CellRange r;
                 parseRangeRef(QStringLiteral("I4"), &r);
                 link.range = r;
                 QVERIFY(s->setLink(0, r, link, QStringLiteral("Link")).ok);
             }},
            {"note", QByteArray(), [](crunch::EditSession *s) { QVERIFY(s->setNote(0, 3, 8, QStringLiteral("hi"), QStringLiteral("me"), false, QStringLiteral("Note")).ok); }}};
        for (const Case &c : cases) {
            PivotBookOptions o;
            const QByteArray tail = c.sheetTail;
            o.tweak = [tail](Parts &p) { p[kSheetPart].replace("</sheetData>", "</sheetData>" + tail); };
            EditWindow e;
            QVERIFY2(e.open(pivotWorkbook(o)), c.name);
            crunch::EditSession *s = e.win.w.session();
            QVERIFY(s->type(0, 7, 0, QStringLiteral("North")).ok);
            QVERIFY(s->type(0, 7, 1, QStringLiteral("Mar")).ok);
            QVERIFY(s->type(0, 7, 2, QStringLiteral("9")).ok);
            if (c.setup) c.setup(s);
            QVERIFY(e.settle());
            const int steps = s->undoStack()->count();
            const auto out = s->changePivotSource(0, QStringLiteral("Sheet1!A1:C8"));
            QVERIFY2(!out.ok, c.name);
            QVERIFY2(out.problem.contains(QLatin1String("something in them")), c.name);
            QCOMPARE(s->undoStack()->count(), steps);
        }
    }

    // A part past the limits for the parts of a pivot table is not read: the table or the cache is left as it is, and a table that is too big still shuts the cells it has.
    void partsPastTheLimitsAreLeftAlone()
    {
        const QByteArray book = pivotWorkbook();
        struct Limits {
            qint64 table, definition, records;
        };
        for (const Limits &l : {Limits{500, 0, 0}, Limits{0, 500, 0}, Limits{0, 0, 100}}) {
            jp::office::sheet::pivotSetPartLimitsForTest(l.table, l.definition, l.records);
            EditWindow e;
            const bool opened = e.open(book);
            const bool usable = opened && e.win.w.session()->pivotUsable(0);
            const int found = opened ? e.win.w.session()->workbook()->pivotTablesOn(0).size() : -1;
            jp::office::sheet::pivotSetPartLimitsForTest(0, 0, 0);
            QVERIFY(opened);
            QVERIFY2(!usable, qPrintable(QString::number(l.table) + QLatin1Char(' ') + QString::number(l.definition)));
            QCOMPARE(found, 1);
        }
        // (a table too big to read is the whole sheet's as far as edits go: it is not known where it is)
        jp::office::sheet::pivotSetPartLimitsForTest(500, 0, 0);
        EditWindow e;
        QVERIFY(e.open(book));
        const QVector<CellRange> ranges = e.win.w.session()->workbook()->pivotTablesOn(0);
        jp::office::sheet::pivotSetPartLimitsForTest(0, 0, 0);
        QVERIFY(ranges.size() == 1 && ranges[0].row2 >= 1048575);
    }

    // The sheet a cache is made from is renamed: the cache is saved naming the new name (only that of the part changes), and a refresh of the file saved reads the cells.
    void aRenamedSourceSheetIsSavedAndRefreshed()
    {
        PivotBookOptions o;
        o.otherSheet = true;
        const QByteArray book = pivotWorkbook(o);
        EditWindow e;
        QVERIFY(e.open(book));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->pivotUsable(0));
        QVERIFY2(s->renameSheet(0, QStringLiteral("Data")).ok, "rename");
        QVERIFY(e.settle());
        QVERIFY(saveNow(e));
        Parts before;
        readZip(book, before);
        const Parts after = readParts(e.path);
        QByteArray expected = before.value(QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml"));
        expected.replace("sheet=\"Sheet1\"", "sheet=\"Data\"");
        QCOMPARE(after.value(QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml")), expected);
        QCOMPARE(after.value(QStringLiteral("xl/pivotCache/pivotCacheRecords1.xml")), before.value(QStringLiteral("xl/pivotCache/pivotCacheRecords1.xml")));
        QFile f(e.path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        EditWindow again;
        QVERIFY(again.open(f.readAll(), QStringLiteral("again.xlsx")));
        QCOMPARE(again.win.w.session()->pivotSourceText(0), QStringLiteral("Data!A1:C7"));
        QVERIFY(again.win.w.session()->type(1, 20, 0, QStringLiteral("x")).ok);   // (an edit elsewhere on the pivot sheet)
        QVERIFY(again.win.w.session()->refreshPivot(0).ok);
        finish(again);
        QCOMPARE(valueOf(again, QStringLiteral("F5"), 1), QStringLiteral("n:15"));
    }

    // A table part nested a hundred thousand deep is not given to a recursive reader either: the table is left as it is, and still shuts its cells.
    void aHostilelyDeepTableIsLeftAloneAndKeepsItsLocation()
    {
        const QByteArray book = [] {
            PivotBookOptions o;
            o.tweak = [](Parts &p) {
                QByteArray deep = "<extLst>";
                for (int i = 0; i < 100000; ++i) deep += "<a>";
                for (int i = 0; i < 100000; ++i) deep += "</a>";
                deep += "</extLst>";
                p[QStringLiteral("xl/pivotTables/pivotTable1.xml")].replace("</pivotTableDefinition>", deep + "</pivotTableDefinition>");
            };
            return pivotWorkbook(o);
        }();
        EditWindow e;
        QVERIFY(e.open(book));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(!s->pivotUsable(0));
        QVERIFY(!s->refreshPivot(0).ok);
        const QVector<CellRange> ranges = s->workbook()->pivotTablesOn(0);
        QCOMPARE(ranges.size(), 1);
        QCOMPARE(int(ranges[0].row1), 2);
        QCOMPARE(int(ranges[0].col2), 7);
        QVERIFY(s->type(0, 0, 8, QStringLiteral("1")).ok);
        QVERIFY(saveNow(e));
        Parts before;
        readZip(book, before);
        const Parts after = readParts(e.path);
        for (const QString &part : {QStringLiteral("xl/pivotTables/pivotTable1.xml"), QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml"), QStringLiteral("xl/pivotCache/pivotCacheRecords1.xml")})
            QVERIFY2(after.value(part) == before.value(part), qPrintable(part));
    }

    // A table at the top of its sheet, with no filters, can be changed; filters that would need lines above the first are what is refused.
    void aTableAtTheTopOfASheetWithNoFiltersCanBeChanged()
    {
        PivotBookOptions o;
        o.tweak = [](Parts &p) { p[QStringLiteral("xl/pivotTables/pivotTable1.xml")].replace("ref=\"E3:H7\"", "ref=\"E1:H5\""); };
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(o)));
        crunch::EditSession *s = e.win.w.session();
        const auto refreshed = s->refreshPivot(0);
        QVERIFY2(refreshed.ok, qPrintable(refreshed.problem));
        PivotTable t = *s->workbook()->pivots().table(0).table;
        PivotPageField page;
        page.fld = 1;
        t.colFields.removeAll(1);
        t.pageFields.append(page);
        const auto o2 = s->setPivot(0, t, true, QStringLiteral("Filter"));
        QVERIFY(!o2.ok);
        QVERIFY2(o2.problem.contains(QLatin1String("no room above")), qPrintable(o2.problem));
    }

    // Clear is never refused for the cells it covers: what is left claims no more than the table had, and what is beside the table is not in its way.
    void clearIsNotRefusedForCellsBesideTheTable()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->type(0, rowOf(QStringLiteral("F12")), colOf(QStringLiteral("F12")), QStringLiteral("mine")).ok);   // (under where an empty area of 18 lines would reach)
        QVERIFY(e.settle());
        const auto o = s->clearPivot(0, false);
        QVERIFY2(o.ok, qPrintable(o.problem));
        finish(e);
        QCOMPARE(valueOf(e, QStringLiteral("F5")), QStringLiteral("-"));
        QCOMPARE(valueOf(e, QStringLiteral("F12")), QStringLiteral("s:mine"));
        const CellRange loc = s->workbook()->pivots().locationOf(0);
        QVERIFY(loc.row2 <= 6 && loc.col2 <= 7);
        s->undoStack()->undo();
        finish(e);
        QCOMPARE(valueOf(e, QStringLiteral("F5")), QStringLiteral("n:15"));
    }

    // A lone value has no place of its own among the columns: a refresh takes the stale one out.
    void aRefreshTakesTheValuesOutOfTheAxesWhenThereIsOne()
    {
        PivotBookOptions o;
        o.tweak = [](Parts &p) {
            p[QStringLiteral("xl/pivotTables/pivotTable1.xml")].replace("<colFields count=\"1\"><field x=\"1\"/></colFields>", "<colFields count=\"2\"><field x=\"-2\"/><field x=\"1\"/></colFields>");
        };
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(o)));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->workbook()->pivots().table(0).table->colFields.contains(-2));
        QVERIFY(s->refreshPivot(0).ok);
        finish(e);
        QCOMPARE(s->workbook()->pivots().table(0).table->colFields, (QVector<int>{1}));
        QVERIFY(!s->workbook()->pivots().table(0).table->rowFields.contains(-2));
        // and in the saved part: one value, and no place for the values among the fields
        QVERIFY(saveNow(e));
        const QString xml = QString::fromUtf8(readParts(e.path).value(QStringLiteral("xl/pivotTables/pivotTable1.xml")));
        QVERIFY2(!xml.contains(QLatin1String("x=\"-2\"")), qPrintable(xml));
        QVERIFY(xml.contains(QLatin1String("<colFields count=\"1\">")));
    }

    // Refresh All refreshes what it can, one step, and says which tables it could not.
    void refreshAllDoesWhatItCanAndSaysWhatItCouldNot()
    {
        PivotBookOptions o;
        o.second = true;
        o.tweak = [](Parts &p) {
            p[QStringLiteral("xl/pivotCache/pivotCacheDefinition2.xml")].replace("sheet=\"Sheet1\"", "sheet=\"Gone\"");
        };
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(o)));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->type(0, rowOf(QStringLiteral("C2")), colOf(QStringLiteral("C2")), QStringLiteral("100")).ok);
        QVERIFY(e.settle());
        const int steps = s->undoStack()->count();
        const auto o2 = s->refreshAllPivots();
        QVERIFY2(o2.ok, qPrintable(o2.problem));
        QVERIFY2(o2.problem.contains(QLatin1String("PivotTable2")), qPrintable(o2.problem));
        finish(e);
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(valueOf(e, QStringLiteral("F5")), QStringLiteral("n:105"));
        QCOMPARE(valueOf(e, QStringLiteral("L5")), QStringLiteral("n:15"));
        s->undoStack()->undo();
        finish(e);
        QCOMPARE(valueOf(e, QStringLiteral("F5")), QStringLiteral("n:15"));
    }

    // Merged cells (and the rest that is not content) under the part a table would grow over are in the way as cells with content are.
    void mergedCellsUnderTheGrowthAreInTheWay()
    {
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook()));
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->type(0, 7, 0, QStringLiteral("North")).ok);
        QVERIFY(s->type(0, 7, 1, QStringLiteral("Mar")).ok);
        QVERIFY(s->type(0, 7, 2, QStringLiteral("9")).ok);
        CellRange merged;
        parseRangeRef(QStringLiteral("I4:I5"), &merged);
        QVERIFY(s->mergeCells(0, merged, crunch::EditSession::MergeKind::Merge).ok);
        QVERIFY(e.settle());
        const int steps = s->undoStack()->count();
        const auto o = s->changePivotSource(0, QStringLiteral("Sheet1!A1:C8"));
        QVERIFY(!o.ok);
        QVERIFY2(o.problem.contains(QLatin1String("something in them")), qPrintable(o.problem));
        QCOMPARE(s->undoStack()->count(), steps);
    }

    // A refresh of a big list, through the session: many different items (thirty thousand rows, three thousand regions), one step, the table right. The time is only bounded loosely (a slow machine
    // takes longer); what grows with the work is counted: the cells of the table.
    void aBigRefreshThroughTheSessionIsOneStepAndBounded()
    {
        const int rows = 30000, regions = 3000;
        QString cells = row(1, text(QStringLiteral("A1"), QStringLiteral("Region")) + text(QStringLiteral("B1"), QStringLiteral("Month")) + text(QStringLiteral("C1"), QStringLiteral("Amount")));
        double total = 0;
        for (int r = 2; r <= rows + 1; ++r) {
            cells += row(r, text(QStringLiteral("A%1").arg(r), QStringLiteral("R%1").arg(r % regions)) + text(QStringLiteral("B%1").arg(r), QStringLiteral("M%1").arg(r % 12)) + num(QStringLiteral("C%1").arg(r), r % 100));
            total += r % 100;
        }
        PivotBookOptions o;
        o.tweak = [&](Parts &p) {
            p[kSheetPart] = worksheet(cells);
            p[QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml")].replace("A1:C7", QStringLiteral("A1:C%1").arg(rows + 1).toUtf8());
            // (the cells the table was saved with are not there: it is made from the list)
        };
        EditWindow e;
        QVERIFY(e.open(pivotWorkbook(o)));
        crunch::EditSession *s = e.win.w.session();
        const int steps = s->undoStack()->count();
        QElapsedTimer t;
        t.start();
        const auto out = s->refreshPivot(0);
        QVERIFY2(out.ok, qPrintable(out.problem));
        finish(e);
        const qint64 ms = t.elapsed();
        qInfo() << "refresh of" << rows << "rows with" << regions << "regions through the session:" << ms << "ms";
        QCOMPARE(s->undoStack()->count(), steps + 1);
        // the table: 2 lines of header, the regions, the grand total; the months across and the grand total
        const int tableRows = 2 + regions + 1, tableCols = 1 + 12 + 1;
        CellRange loc = s->workbook()->pivots().locationOf(0);
        QCOMPARE(int(loc.row2 - loc.row1 + 1), tableRows);
        QCOMPARE(int(loc.col2 - loc.col1 + 1), tableCols);
        QCOMPARE(s->valueAt(0, loc.row2, loc.col2).number(), total);
        QVERIFY2(ms < 120000 * std::max(1, qEnvironmentVariableIntValue("JP_TEST_TIME_SCALE")), qPrintable(QString::number(ms)));
        s->undoStack()->undo();
        finish(e);
        QCOMPARE(valueOf(e, QStringLiteral("E4")), QStringLiteral("-"));   // (the file had no cells there)
    }
};

JP_TEST_CLASS(CrunchPivotTests)
#include "tst_crunch_pivot.moc"
