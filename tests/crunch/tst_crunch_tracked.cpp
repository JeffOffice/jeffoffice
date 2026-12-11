// Tracked changes in a workbook (plan item I14), slices 1 and 2: nothing is shown or recorded yet. What is promised: an .xlsx keeps the parts that hold its revision history in every save and
// copy; an .ods and an old .xls keep theirs in a copy of the same kind, while the rows, columns, and sheets it names stand where they were; the tracked changes of the three kinds are counted (and
// the count has limits); and a read or a copy that leaves them out says so in plain words. Every file is made here; a file the other suite made, and a real one, are tried only when
// JC_TRACKED_OTHER, JC_TRACKED_OTHER_ODS, and JC_TRACKED_REAL name them.
#include "../sheet/odshelpers.h"
#include "../sheet/sheethelpers.h"
#include "../sheet/xlshelpers.h"
#include "app/crunchinfo.h"
#include "app/crunchwindow.h"
#include "app/settings.h"
#include "core/appinfo.h"
#include "core/fonts.h"
#include "grid/gridview.h"
#include "io/cfb.h"
#include "sheetedit/editsession.h"
#include "io/zip.h"
#include "io/zipindex.h"
#include "savedok.h"
#include "sheet/trackedchanges.h"
#include "testrunner.h"

#include <QFile>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace jp;
using namespace sheettest;
using jp::office::sheet::TrackedChangesInfo;

// (so that a failed comparison prints both sides)
namespace QTest {
template <>
inline char *toString(const jp::office::sheet::TrackedChangesInfo &i)
{
    return toString(QStringLiteral("{%1, leftOut %2}").arg(i.records).arg(i.leftOut));
}
} // namespace QTest

namespace {

using Parts = QMap<QString, QByteArray>;

QByteArray fileBytes(const QString &p)
{
    QFile f(p);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

struct Win {
    QTemporaryDir dir;
    CrunchWindow w;
    QStringList told;
    QString path, answer;
    Win()
    {
        w.setNotifier([this](const QString &title, const QString &text) { told << title + QStringLiteral(": ") + text; });
        w.setSavePicker([this](const QString &, const QString &) { return answer; });
        w.setLossAsker([this](const QString &title, const QString &text) {
            told << title + QStringLiteral(": ") + text;
            return CrunchWindow::LossAnswer::Continue;
        });
        w.resize(1100, 640);
        w.show();
    }
    bool open(const QByteArray &bytes, const QString &name)
    {
        path = dir.filePath(name);
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly)) return false;
        f.write(bytes);
        f.close();
        QSignalSpy first(&w, &CrunchWindow::firstScreenShown), done(&w, &CrunchWindow::calculationFinished), loaded(&w, &CrunchWindow::loadFinished);
        if (!w.openFile(path)) return false;
        if (!(first.wait(20000) && (loaded.count() > 0 || loaded.wait(20000)) && (done.count() > 0 || done.wait(20000)))) return false;
        w.activateWindow();
        return QTest::qWaitForWindowActive(&w);
    }
    void edit(quint32 r, quint32 c, const QString &text)
    {
        w.view()->selectCell(r, c);
        QTest::keyClick(w.view(), text.at(0).toLatin1());
        if (text.size() > 1) QTest::keyClicks(w.cellEditor(), text.mid(1));
        QTest::keyClick(w.cellEditor(), Qt::Key_Return);
        QTest::qWaitFor([&] { return !w.isCalculating(); }, 20000);
    }
    // A copy written under `name` in the folder; its bytes, empty if it was not made.
    QByteArray copyAs(const QString &name)
    {
        const QString to = dir.filePath(name);
        QSignalSpy exported(&w, &CrunchWindow::copyExported);
        if (!w.saveAs(to, true)) return QByteArray();
        if (exported.count() == 0 && !exported.wait(20000)) return QByteArray();
        return fileBytes(to);
    }
    // What was told that names tracked changes.
    QStringList toldOfChanges() const
    {
        QStringList out;
        for (const QString &t : told)
            if (t.contains(QLatin1String("tracked changes ("))) out << t;
        return out;
    }
};

Parts rawParts(const QByteArray &zip)
{
    Parts out;
    QVector<ZipEntry> dir;
    if (readZipDirectory(zip, &dir))
        for (const ZipEntry &e : dir) out.insert(e.name, zip.mid(int(e.dataAt), int(e.csize)));
    return out;
}

bool isRevisionPart(const QString &name) { return name.startsWith(QLatin1String("xl/revisions/")); }

const char *kRevNs = "xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"";
const QString kRelBase = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
const QByteArray kXmlHead = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n";

// The log of the first session: a cell change and a row inserted. The second: a move, a format, and a defined name.
const QByteArray kLog1 = "<rcc rId=\"1\" sId=\"1\"><oc r=\"A1\" t=\"n\"><v>1</v></oc><nc r=\"A1\" t=\"n\"><v>5</v></nc></rcc><rrc rId=\"2\" sId=\"1\" ref=\"3:3\" action=\"insertRow\"/>";
const QByteArray kLog2 = "<rm rId=\"3\" sheetId=\"1\" source=\"A1:A2\" destination=\"C1:C2\" sourceSheetId=\"1\"/><rfmt sheetId=\"1\" sqref=\"B2\"/><rdn rId=\"4\" localSheetId=\"1\" customView=\"0\" name=\"X\" oldFormula=\"A1\"/>";

// The size of the part a log of this body makes.
qint64 logSize(const QByteArray &body) { return qint64(kXmlHead.size() + QByteArray(QByteArray("<revisions ") + kRevNs + ">").size() + body.size() + QByteArray("</revisions>").size()); }

// A workbook (two sheets) with the parts a shared workbook has: the headers, one log for each body given, the user list. A log may be left out of the package (`absent`: the headers name it
// still, as Excel's do for the history it dropped).
QByteArray xlsxWithRevisions(const QVector<QByteArray> &logBodies = {kLog1, kLog2}, int absent = -1)
{
    Parts p;
    readZip(buildXlsx({worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>5</v></c></row>")), worksheet(QString())}), p);
    QByteArray headers = kXmlHead + "<headers " + kRevNs + " guid=\"{611960EF-40C6-4E90-B807-98D0F2B41B9F}\" diskRevisions=\"1\" revisionId=\"7\" version=\"2\">";
    QByteArray rels = kXmlHead + "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">";
    QByteArray types;
    for (int i = 1; i <= int(logBodies.size()); ++i) {
        headers += "<header guid=\"{223D1D69-DA0A-4443-8C3D-49373408FB" + QByteArray::number(i % 100).rightJustified(2, '0') + "}\" dateTime=\"2026-03-01T10:38:12\" maxSheetId=\"3\" userName=\"Ann\" r:id=\"rId"
                   + QByteArray::number(i) + "\"><sheetIdMap count=\"2\"><sheetId val=\"1\"/><sheetId val=\"2\"/></sheetIdMap></header>";
        rels += QStringLiteral("<Relationship Id=\"rId%1\" Type=\"%2revisionLog\" Target=\"revisionLog%1.xml\"/>").arg(i).arg(kRelBase).toUtf8();
        if (i - 1 == absent) continue;
        p[QStringLiteral("xl/revisions/revisionLog%1.xml").arg(i)] = kXmlHead + "<revisions " + kRevNs + ">" + logBodies[i - 1] + "</revisions>";
        types += "<Override PartName=\"/xl/revisions/revisionLog" + QByteArray::number(i) + ".xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.revisionLog+xml\"/>";
    }
    headers += "</headers>";
    rels += "</Relationships>";
    p[QStringLiteral("xl/revisions/revisionHeaders.xml")] = headers;
    p[QStringLiteral("xl/revisions/_rels/revisionHeaders.xml.rels")] = rels;
    p[QStringLiteral("xl/revisions/userNames.xml")] = kXmlHead + "<users " + kRevNs + " count=\"1\"><userInfo guid=\"{A}\" name=\"Ann\" id=\"1\" dateTime=\"2026-03-01T10:00:00\"/></users>";
    QByteArray all = p.value(QStringLiteral("[Content_Types].xml"));
    all.replace("</Types>", "<Override PartName=\"/xl/revisions/revisionHeaders.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.revisionHeaders+xml\"/>"
                            "<Override PartName=\"/xl/revisions/userNames.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.userNames+xml\"/>" + types + "</Types>");
    p[QStringLiteral("[Content_Types].xml")] = all;
    QByteArray wr = p.value(QStringLiteral("xl/_rels/workbook.xml.rels"));
    wr.replace("</Relationships>", QStringLiteral("<Relationship Id=\"rId90\" Type=\"%1revisionHeaders\" Target=\"revisions/revisionHeaders.xml\"/><Relationship Id=\"rId91\" Type=\"%1usernames\" Target=\"revisions/userNames.xml\"/></Relationships>").arg(kRelBase).toUtf8());
    p[QStringLiteral("xl/_rels/workbook.xml.rels")] = wr;
    ZipWriter z;
    for (auto it = p.begin(); it != p.end(); ++it) z.add(it.key(), it.value(), true);
    return z.finish();
}

QByteArray plainXlsx() { return buildXlsx({worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>5</v></c></row>"))}); }

QString trackedXml(const QString &records) { return QStringLiteral("<table:tracked-changes table:track-changes=\"true\">%1</table:tracked-changes>").arg(records); }
const QString kOdsRecords = QStringLiteral(
    "<table:cell-content-change table:id=\"ct1\"><table:cell-address table:column=\"0\" table:row=\"0\" table:table=\"0\"/><office:change-info><dc:creator>Ann</dc:creator><dc:date>2026-03-01T10:00:00</dc:date></office:change-info>"
    "<table:previous><table:change-track-table-cell office:value-type=\"float\" office:value=\"1\"><text:p>1</text:p></table:change-track-table-cell></table:previous></table:cell-content-change>"
    "<table:insertion table:id=\"ct2\" table:type=\"row\" table:position=\"2\" table:table=\"0\"><office:change-info><dc:creator>Bob</dc:creator><dc:date>2026-03-02T10:00:00</dc:date></office:change-info></table:insertion>"
    "<table:deletion table:id=\"ct3\" table:type=\"column\" table:position=\"3\" table:table=\"0\"><office:change-info><dc:creator>Bob</dc:creator><dc:date>2026-03-03T10:00:00</dc:date></office:change-info>"
    "<table:deletions><table:cell-content-deletion><table:cell-address table:column=\"3\" table:row=\"0\" table:table=\"0\"/></table:cell-content-deletion></table:deletions></table:deletion>"
    "<table:movement table:id=\"ct4\"><table:source-range-address table:column=\"0\" table:row=\"0\" table:table=\"0\"/><table:target-range-address table:column=\"2\" table:row=\"0\" table:table=\"0\"/></table:movement>");

QByteArray odsBook(const QString &tracked = QString(), const QString &insideTable = QString())
{
    return buildOds(contentXml(table(QStringLiteral("S"), columns(2) + row(floatCell(5) + stringCell(QStringLiteral("x"))) + row(floatCell(2)) + insideTable), QString(), tracked));
}

QByteArray xlsBook(bool withLog)
{
    xlstest::Book b;
    b.sheet(QStringLiteral("S"), xlstest::number(0, 0, 2) + xlstest::number(1, 0, 3));
    return withLog ? b.file({QString::fromLatin1(office::sheet::kXlsRevisionStream)}) : b.file();
}

// An old workbook whose revision log is these bytes.
QByteArray xlsBookWithLog(const QByteArray &log)
{
    jp::cfb::File f;
    QString why;
    if (!jp::cfb::read(xlsBook(true), &f, &why)) return QByteArray();
    for (jp::cfb::Entry &e : f.entries)
        if (e.name == QString::fromLatin1(office::sheet::kXlsRevisionStream)) e.data = log;
    return jp::cfb::write(f);
}

// The log of a shared workbook as a test makes it: bytes that no part of a copy would make by chance.
QByteArray someLog(int size = 5000)
{
    QByteArray b;
    quint32 x = 12345;
    for (int i = 0; i < size; ++i) {
        x = x * 1664525u + 1013904223u;
        b += char(x >> 24);
    }
    return b;
}

QByteArray revisionLogOf(const QByteArray &xls)
{
    jp::cfb::File f;
    return jp::cfb::read(xls, &f, nullptr) ? f.stream(QString::fromLatin1(office::sheet::kXlsRevisionStream)) : QByteArray();
}

// Two sheets, and records that name the first (tables count from 0).
QByteArray odsTwoSheets(const QString &tracked)
{
    return buildOds(contentXml(table(QStringLiteral("S"), columns(2) + row(floatCell(5) + stringCell(QStringLiteral("x"))) + row(floatCell(2))) + table(QStringLiteral("T"), columns(2) + row(floatCell(7))), QString(), tracked));
}

// The element of the tracked changes in an .ods, as written (empty if there is none).
QByteArray trackedElementOf(const QByteArray &ods)
{
    Parts parts;
    readZip(ods, parts);
    const QByteArray content = parts.value(QStringLiteral("content.xml"));
    const qsizetype from = content.indexOf("<table:tracked-changes");
    const qsizetype to = content.indexOf("</table:tracked-changes>");
    if (from < 0 || to < 0) return QByteArray();
    return content.mid(from, to + 24 - from);
}

TrackedChangesInfo trackedOf(const QByteArray &bytes, const QString &name)
{
    office::sheet::Workbook wb;
    QString why;
    if (!openBytes(bytes, name, &wb, &why)) {
        qWarning("not opened: %s", qPrintable(why));
        return {-1, false};
    }
    return wb.info().trackedChanges;
}

QByteArray fileNamed(const char *variable) { return qEnvironmentVariableIsSet(variable) ? fileBytes(qEnvironmentVariable(variable)) : QByteArray(); }

} // namespace

class CrunchTrackedTests : public QObject {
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
    void cleanup() { office::sheet::setTrackedLimitsForTest(); }

    // ---- an .xlsx keeps what it holds

    // Every part of the revision history is the same to the byte after a cell is changed elsewhere and the workbook is saved, and in a copy: the parts, their relationships, and their types.
    void anXlsxKeepsItsRevisionPartsThroughASaveAndACopy_data()
    {
        QTest::addColumn<QByteArray>("book");
        QTest::addRow("made here") << xlsxWithRevisions();
        QTest::addRow("a log the headers name is gone") << xlsxWithRevisions({kLog1, kLog2}, 1);
        QTest::addRow("a history with no records") << xlsxWithRevisions({QByteArray()});
        if (const QByteArray other = fileNamed("JC_TRACKED_OTHER"); !other.isEmpty()) QTest::addRow("made by the other suite") << other;
        if (const QByteArray real = fileNamed("JC_TRACKED_REAL"); !real.isEmpty()) QTest::addRow("a real file") << real;
    }
    void anXlsxKeepsItsRevisionPartsThroughASaveAndACopy()
    {
        QFETCH(QByteArray, book);
        Win o;
        QVERIFY(o.open(book, QStringLiteral("book.xlsx")));
        o.edit(5, 5, QStringLiteral("42"));
        QSignalSpy saved(&o.w, &CrunchWindow::saved);
        QVERIFY(o.w.save());
        QVERIFY(savedOk(saved));
        const QByteArray copy = o.copyAs(QStringLiteral("copy.xlsx"));
        QVERIFY(!copy.isEmpty());
        const Parts was = rawParts(book);
        int kept = 0;
        for (const QByteArray &now : {fileBytes(o.path), copy}) {
            const Parts after = rawParts(now);
            for (auto it = was.begin(); it != was.end(); ++it) {
                if (!isRevisionPart(it.key())) continue;
                QVERIFY2(after.contains(it.key()), qPrintable(it.key() + QStringLiteral(" is gone")));
                QVERIFY2(after.value(it.key()) == it.value(), qPrintable(it.key() + QStringLiteral(" changed")));
                ++kept;
            }
            for (auto it = after.begin(); it != after.end(); ++it)
                if (isRevisionPart(it.key())) QVERIFY2(was.contains(it.key()), qPrintable(it.key() + QStringLiteral(" is new")));
        }
        QVERIFY(kept > 0);
        // the workbook still says where the history is, and the types name its parts
        Parts decoded;
        readZip(copy, decoded);
        QVERIFY(decoded.value(QStringLiteral("xl/_rels/workbook.xml.rels")).contains("revisions/revisionHeaders.xml"));
        QVERIFY(decoded.value(QStringLiteral("[Content_Types].xml")).contains("revisionHeaders+xml"));
        // and nothing was said to the person: this kind keeps them
        QVERIFY2(o.toldOfChanges().isEmpty(), qPrintable(o.toldOfChanges().join('\n')));
    }

    // A workbook that has none is saved as it always was: no revision part appears, and nothing is told of them, in any kind of copy.
    void aWorkbookWithNoTrackedChangesGainsNothingAndIsToldNothing()
    {
        Win o;
        QVERIFY(o.open(plainXlsx(), QStringLiteral("book.xlsx")));
        o.edit(5, 5, QStringLiteral("42"));
        QSignalSpy saved(&o.w, &CrunchWindow::saved);
        QVERIFY(o.w.save());
        QVERIFY(savedOk(saved));
        const Parts after = rawParts(fileBytes(o.path));
        for (auto it = after.begin(); it != after.end(); ++it) QVERIFY2(!isRevisionPart(it.key()), qPrintable(it.key()));
        for (const QString &name : {QStringLiteral("a.ods"), QStringLiteral("a.xls")}) QVERIFY2(!o.copyAs(name).isEmpty(), qPrintable(name));
        QVERIFY2(o.toldOfChanges().isEmpty(), qPrintable(o.toldOfChanges().join('\n')));
        // an .ods (with an empty list of changes, too) and an .xls with none say nothing when they open
        const QVector<QPair<QByteArray, QString>> files = {{odsBook(), QStringLiteral("a.ods")}, {odsBook(trackedXml(QString())), QStringLiteral("empty.ods")}, {xlsBook(false), QStringLiteral("a.xls")}};
        for (const auto &file : files) {
            Win other;
            QVERIFY(other.open(file.first, file.second));
            QVERIFY2(other.toldOfChanges().isEmpty(), qPrintable(file.second));
        }
    }

    // ---- they are counted

    void theRecordsOfEachKindOfFileAreCounted()
    {
        // .xlsx: the records directly under each log's root (what is inside a record is not counted)
        QCOMPARE(trackedOf(xlsxWithRevisions(), QStringLiteral("a.xlsx")), (TrackedChangesInfo{5, false}));
        QCOMPARE(trackedOf(xlsxWithRevisions({kLog1, kLog2}, 1), QStringLiteral("a.xlsx")), (TrackedChangesInfo{2, false}));   // (the second log is not in the package)
        QCOMPARE(trackedOf(xlsxWithRevisions({QByteArray()}), QStringLiteral("a.xlsx")), (TrackedChangesInfo{0, false}));
        QCOMPARE(trackedOf(plainXlsx(), QStringLiteral("a.xlsx")), (TrackedChangesInfo{0, false}));
        // .ods: the children of the list; what is inside them is not
        QCOMPARE(trackedOf(odsBook(trackedXml(kOdsRecords)), QStringLiteral("a.ods")), (TrackedChangesInfo{4, false}));
        QCOMPARE(trackedOf(odsBook(trackedXml(QString())), QStringLiteral("a.ods")), (TrackedChangesInfo{0, false}));
        QCOMPARE(trackedOf(odsBook(), QStringLiteral("a.ods")), (TrackedChangesInfo{0, false}));
        // a record where a record can't be (inside a table, not at the top of the sheets) is not one
        QCOMPARE(trackedOf(odsBook(QString(), QStringLiteral("<table:table-row><table:insertion table:id=\"x\"/></table:table-row>")), QStringLiteral("a.ods")), (TrackedChangesInfo{0, false}));
        // .xls: only that the stream is there
        QCOMPARE(trackedOf(xlsBook(true), QStringLiteral("a.xls")), (TrackedChangesInfo{0, true}));
        QCOMPARE(trackedOf(xlsBook(false), QStringLiteral("a.xls")), (TrackedChangesInfo{0, false}));
        // a file the other suite made, and a real one (scratch checks)
        if (const QByteArray other = fileNamed("JC_TRACKED_OTHER"); !other.isEmpty()) QCOMPARE(trackedOf(other, QStringLiteral("o.xlsx")).records, qint64(3));
        if (const QByteArray real = fileNamed("JC_TRACKED_REAL"); !real.isEmpty()) QVERIFY(trackedOf(real, QStringLiteral("r.xlsx")).records > 0);
    }

    // A log with a million records, records that point outside any sheet, elements nested without end, and more logs than are read are counted in one pass, and what is past a limit is left out
    // and said to be.
    void hostileHistoriesAreCountedWithinTheirLimits()
    {
        // a million records (the work is one scan of the part)
        QByteArray million;
        million.reserve(15'000'000);
        for (int i = 0; i < 1'000'000; ++i) million += "<ris rId=\"1\"/>";
        QCOMPARE(trackedOf(xlsxWithRevisions({million}), QStringLiteral("a.xlsx")), (TrackedChangesInfo{1'000'000, false}));
        // positions outside the sheet and the workbook are counted and not followed
        const QByteArray outside = "<rcc rId=\"1\" sId=\"99999\"><nc r=\"XFE1048577\" t=\"n\"><v>1</v></nc></rcc><rrc rId=\"2\" sId=\"-4\" ref=\"99999999:99999999\" action=\"deleteRow\"/>"
                                   "<rm rId=\"3\" sheetId=\"9\" source=\"ZZ9:A1\" destination=\"A1:A1\" sourceSheetId=\"7\"/>";
        QCOMPARE(trackedOf(xlsxWithRevisions({outside}), QStringLiteral("a.xlsx")), (TrackedChangesInfo{3, false}));
        // elements that open and never close (a million deep): one record, no recursion, no failure; a close with nothing open ends the count
        QByteArray deep;
        for (int i = 0; i < 1'000'000; ++i) deep += "<rrc>";
        QCOMPARE(trackedOf(xlsxWithRevisions({deep}), QStringLiteral("a.xlsx")).records, qint64(1));
        QCOMPARE(trackedOf(xlsxWithRevisions({QByteArray("</rcc></rcc><rcc/><rcc/>")}), QStringLiteral("a.xlsx")).records, qint64(0));
        // the logs a headers part names: past the limit the rest are left out, and the count says it may be more
        const QByteArray five = xlsxWithRevisions({kLog1, kLog1, kLog1, kLog1, kLog1});
        office::sheet::setTrackedLimitsForTest(0, 0, 3);
        QCOMPARE(trackedOf(five, QStringLiteral("a.xlsx")), (TrackedChangesInfo{6, true}));
        office::sheet::setTrackedLimitsForTest();
        QCOMPARE(trackedOf(five, QStringLiteral("a.xlsx")), (TrackedChangesInfo{10, false}));
        // a log past its limit is not read; the logs together past theirs stop the rest
        office::sheet::setTrackedLimitsForTest(logSize(kLog1) + 10, 0, 0);
        QCOMPARE(trackedOf(xlsxWithRevisions({kLog1, kLog1 + kLog1 + kLog1, kLog1}), QStringLiteral("a.xlsx")), (TrackedChangesInfo{4, true}));
        office::sheet::setTrackedLimitsForTest(0, 2 * logSize(kLog1) + 10, 0);
        QCOMPARE(trackedOf(xlsxWithRevisions({kLog1, kLog1, kLog1}), QStringLiteral("a.xlsx")), (TrackedChangesInfo{4, true}));
        office::sheet::setTrackedLimitsForTest();
        // an .ods of a hundred thousand records, all pointing outside every table
        QString many;
        for (int i = 0; i < 100'000; ++i) many += QStringLiteral("<table:insertion table:id=\"c%1\" table:type=\"row\" table:position=\"99999999\" table:table=\"77\"/>").arg(i);
        QCOMPARE(trackedOf(odsBook(trackedXml(many)), QStringLiteral("a.ods")), (TrackedChangesInfo{100'000, false}));
    }

    // ---- what is left out is said

    void anOdsOrAnOldWorkbookSaysAtOpenWhatItDoesNotKeep()
    {
        for (const QPair<QByteArray, QString> &file : QVector<QPair<QByteArray, QString>>{{odsBook(trackedXml(kOdsRecords)), QStringLiteral("book.ods")}, {xlsBook(true), QStringLiteral("book.xls")}}) {
            Win o;
            QVERIFY(o.open(file.first, file.second));
            QCOMPARE(o.toldOfChanges().size(), 1);
            QVERIFY2(o.toldOfChanges().first().contains(QLatin1String("doesn't read yet")), qPrintable(o.toldOfChanges().first()));
        }
    }

    // A copy of another kind asks about the changes it will not have, as it asks about the rest, and is made all the same. (A copy of the same kind keeps them: see below.)
    void aCopyThatCannotHoldTheChangesSaysSo_data()
    {
        QTest::addColumn<QByteArray>("book");
        QTest::addColumn<QString>("name");
        QTest::addColumn<QString>("copy");
        QTest::addRow("xlsx to ods") << xlsxWithRevisions() << QStringLiteral("a.xlsx") << QStringLiteral("c.ods");
        QTest::addRow("xlsx to xls") << xlsxWithRevisions() << QStringLiteral("a.xlsx") << QStringLiteral("c.xls");
        QTest::addRow("ods to xls") << odsBook(trackedXml(kOdsRecords)) << QStringLiteral("a.ods") << QStringLiteral("c.xls");
        QTest::addRow("xls to ods") << xlsBook(true) << QStringLiteral("a.xls") << QStringLiteral("c.ods");
    }
    void aCopyThatCannotHoldTheChangesSaysSo()
    {
        QFETCH(QByteArray, book);
        QFETCH(QString, name);
        QFETCH(QString, copy);
        Win o;
        QVERIFY(o.open(book, name));
        o.told.clear();   // (what was told at open is the other test's)
        QVERIFY(!o.copyAs(copy).isEmpty());
        QVERIFY2(!o.toldOfChanges().isEmpty(), qPrintable(o.told.join('\n')));
        QVERIFY2(o.toldOfChanges().first().contains(QLatin1String("will not be in the copy")), qPrintable(o.toldOfChanges().first()));
    }

    // Save on an .ods or an old workbook says before it asks for the .xlsx name that the changes will not be in it, and the .xlsx has no revision part.
    void savingAsAnXlsxSaysTheChangesAreNotKept_data()
    {
        QTest::addColumn<QByteArray>("book");
        QTest::addColumn<QString>("name");
        QTest::addRow("ods") << odsBook(trackedXml(kOdsRecords)) << QStringLiteral("book.ods");
        QTest::addRow("xls") << xlsBook(true) << QStringLiteral("book.xls");
    }
    void savingAsAnXlsxSaysTheChangesAreNotKept()
    {
        QFETCH(QByteArray, book);
        QFETCH(QString, name);
        Win o;
        QVERIFY(o.open(book, name));
        o.told.clear();
        o.edit(5, 5, QStringLiteral("42"));
        o.answer = o.dir.filePath(QStringLiteral("saved"));
        QSignalSpy saved(&o.w, &CrunchWindow::saved);
        QVERIFY(o.w.save());
        QVERIFY(savedOk(saved));
        QVERIFY2(!o.toldOfChanges().isEmpty(), qPrintable(o.told.join('\n')));
        QVERIFY2(o.toldOfChanges().first().contains(QLatin1String("will not be in the copy")), qPrintable(o.toldOfChanges().first()));
        const Parts after = rawParts(fileBytes(o.dir.filePath(QStringLiteral("saved.xlsx"))));
        QVERIFY(!after.isEmpty());
        for (auto it = after.begin(); it != after.end(); ++it) QVERIFY2(!isRevisionPart(it.key()), qPrintable(it.key()));
    }
    // ---- an .ods and an old .xls keep their history in a copy of the same kind

    // The element of the list is written back as it was (the same bytes, when the file used the prefixes our writer does), after an edit of a cell the records name, and a copy of the copy is
    // the same again. Nothing is told, the copy opens with the same count, and the sheets and cells are what the person has.
    void anOdsKeepsItsTrackedChangesInACopyOfTheSameKind()
    {
        const QByteArray original = trackedXml(kOdsRecords).toUtf8();
        Win o;
        QVERIFY(o.open(odsBook(trackedXml(kOdsRecords)), QStringLiteral("book.ods")));
        o.told.clear();
        o.edit(0, 0, QStringLiteral("9"));   // (A1 is the cell the first record names: a change of a cell leaves what was said of it true)
        const QByteArray copy = o.copyAs(QStringLiteral("c.ods"));
        QVERIFY(!copy.isEmpty());
        QVERIFY2(o.toldOfChanges().isEmpty(), qPrintable(o.told.join('\n')));
        QCOMPARE(trackedElementOf(copy), original);
        QCOMPARE(trackedOf(copy, QStringLiteral("c.ods")), (TrackedChangesInfo{4, false}));
        Win again;
        QVERIFY(again.open(copy, QStringLiteral("c.ods")));
        const QByteArray second = again.copyAs(QStringLiteral("d.ods"));
        QVERIFY(!second.isEmpty());
        QCOMPARE(trackedElementOf(second), original);
        // and as a template
        QVERIFY(!o.copyAs(QStringLiteral("t.ots")).isEmpty());
        QVERIFY2(o.toldOfChanges().isEmpty(), qPrintable(o.told.join('\n')));
        // (the cell the person typed is in the copy: the history was not a snapshot of the file)
        const QByteArray content = [&] {
            Parts p;
            readZip(copy, p);
            return p.value(QStringLiteral("content.xml"));
        }();
        QVERIFY(content.contains("office:value=\"9\""));
    }

    // A file may use other prefixes, a namespace our writer does not declare, and names of styles: the element comes back with our prefixes, the other namespace declared where it is used, and no
    // names of styles (the copy has styles of its own). What the records say is the same.
    void theElementIsWrittenWithThePrefixesOfOurWriter()
    {
        const QString odd = QStringLiteral(
            "<t:tracked-changes xmlns:t=\"urn:oasis:names:tc:opendocument:xmlns:table:1.0\" xmlns:zz=\"urn:other\" xmlns:o=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" xmlns:tx=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" t:track-changes=\"true\">"
            "<t:cell-content-change t:id=\"ct1\" zz:note=\"a &amp; b &lt; c &quot;d&quot;\"><t:cell-address t:column=\"0\" t:row=\"0\" t:table=\"0\"/>"
            "<o:change-info><zz:who>Ann &amp; Bob</zz:who></o:change-info>"
            "<t:previous><t:change-track-table-cell t:style-name=\"ce1\" o:value-type=\"float\" o:value=\"1\"><tx:p tx:style-name=\"P1\">1</tx:p></t:change-track-table-cell></t:previous></t:cell-content-change></t:tracked-changes>");
        const QByteArray expected =
            "<table:tracked-changes table:track-changes=\"true\"><table:cell-content-change table:id=\"ct1\" x1:note=\"a &amp; b &lt; c &quot;d&quot;\" xmlns:x1=\"urn:other\">"
            "<table:cell-address table:column=\"0\" table:row=\"0\" table:table=\"0\"/><office:change-info><x1:who xmlns:x1=\"urn:other\">Ann &amp; Bob</x1:who></office:change-info>"
            "<table:previous><table:change-track-table-cell office:value-type=\"float\" office:value=\"1\"><text:p>1</text:p></table:change-track-table-cell></table:previous></table:cell-content-change></table:tracked-changes>";
        Win o;
        QVERIFY(o.open(odsBook(odd), QStringLiteral("book.ods")));
        const QByteArray copy = o.copyAs(QStringLiteral("c.ods"));
        QVERIFY(!copy.isEmpty());
        QCOMPARE(trackedElementOf(copy), expected);
        if (qEnvironmentVariableIsSet("JC_TRACKED_DUMP")) {
            QFile f(qEnvironmentVariable("JC_TRACKED_DUMP") + QStringLiteral("/ours.ods"));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(copy);
        }
        QCOMPARE(trackedOf(copy, QStringLiteral("c.ods")), (TrackedChangesInfo{1, false}));
        // the one made by the other suite, when there is one (a scratch check)
        if (const QByteArray other = fileNamed("JC_TRACKED_OTHER_ODS"); !other.isEmpty()) {
            Win x;
            QVERIFY(x.open(other, QStringLiteral("other.ods")));
            const QByteArray made = x.copyAs(QStringLiteral("o.ods"));
            QVERIFY(!made.isEmpty());
            QCOMPARE(trackedOf(made, QStringLiteral("o.ods")).records, trackedOf(other, QStringLiteral("other.ods")).records);
            // (a scratch check: the copy is kept where the other suite can be asked to open it)
            if (qEnvironmentVariableIsSet("JC_TRACKED_DUMP")) {
                QFile f(qEnvironmentVariable("JC_TRACKED_DUMP") + QStringLiteral("/ours-from-other.ods"));
                QVERIFY(f.open(QIODevice::WriteOnly));
                f.write(made);
            }
        }
    }

    // While the rows, columns, and sheets the records name stand where they were, the history is kept; an edit that moves them makes it a history of other cells, and the copy does not have it and
    // says why. (A sheet at the end, or a change on a sheet no record names, moves nothing.)
    void anEditThatMovesWhatTheRecordsNameDropsThemWithAReason_data()
    {
        QTest::addColumn<int>("edit");
        QTest::addColumn<bool>("kept");
        QTest::addRow("a cell they name") << 0 << true;
        QTest::addRow("a row inserted on the sheet they name") << 1 << false;
        QTest::addRow("a column deleted on the sheet they name") << 2 << false;
        QTest::addRow("a row inserted on another sheet") << 3 << true;
        QTest::addRow("a sheet renamed") << 4 << false;
        QTest::addRow("a sheet added at the end") << 5 << true;
        QTest::addRow("a row inserted, then taken out by Undo") << 6 << true;
    }
    void anEditThatMovesWhatTheRecordsNameDropsThemWithAReason()
    {
        QFETCH(int, edit);
        QFETCH(bool, kept);
        Win o;
        QVERIFY(o.open(odsTwoSheets(trackedXml(kOdsRecords)), QStringLiteral("book.ods")));
        o.told.clear();
        crunch::EditSession *s = o.w.session();
        switch (edit) {
        case 0: o.edit(0, 0, QStringLiteral("9")); break;
        case 1: QVERIFY(s->insertRows(0, 0, 1).ok); break;
        case 2: QVERIFY(s->deleteColumns(0, 1, 1).ok); break;
        case 3: QVERIFY(s->insertRows(1, 0, 1).ok); break;
        case 4: QVERIFY(o.w.renameSheetTo(1, QStringLiteral("U"))); break;
        case 5: o.w.act(QStringLiteral("sheet.insertEnd"))->trigger(); break;
        case 6:
            QVERIFY(s->insertRows(0, 0, 1).ok);
            o.w.act(QStringLiteral("edit.undo"))->trigger();
            break;
        }
        const QByteArray copy = o.copyAs(QStringLiteral("c.ods"));
        QVERIFY(!copy.isEmpty());
        if (kept) {
            QVERIFY2(o.toldOfChanges().isEmpty(), qPrintable(o.told.join('\n')));
            QCOMPARE(trackedElementOf(copy), trackedXml(kOdsRecords).toUtf8());
        } else {
            QVERIFY2(!o.toldOfChanges().isEmpty(), qPrintable(o.told.join('\n')));
            QVERIFY2(o.toldOfChanges().first().contains(QLatin1String("no longer match")), qPrintable(o.toldOfChanges().first()));
            QVERIFY2(o.toldOfChanges().first().contains(QLatin1String("will not be in the copy")), qPrintable(o.toldOfChanges().first()));
            QVERIFY(trackedElementOf(copy).isEmpty());
        }
    }

    // A copy of an .ods as an .xls does not have the list (and says so), and an .xls copy of an .xls keeps the stream, byte for byte, unless rows, columns, or sheets were changed (its log is not read,
    // so which sheets it names is not known: any such change drops it, said in the same words).
    void anOldWorkbookKeepsItsRevisionLogInACopyOfTheSameKind()
    {
        const QByteArray log = someLog();
        Win o;
        QVERIFY(o.open(xlsBookWithLog(log), QStringLiteral("book.xls")));
        o.told.clear();
        o.edit(5, 5, QStringLiteral("42"));
        const QByteArray copy = o.copyAs(QStringLiteral("c.xls"));
        QVERIFY(!copy.isEmpty());
        QVERIFY2(o.toldOfChanges().isEmpty(), qPrintable(o.told.join('\n')));
        QCOMPARE(revisionLogOf(copy), log);
        // the copy opens, and says it has a history
        QCOMPARE(trackedOf(copy, QStringLiteral("c.xls")), (TrackedChangesInfo{0, true}));
        Win again;
        QVERIFY(again.open(copy, QStringLiteral("c.xls")));
        QCOMPARE(revisionLogOf(again.copyAs(QStringLiteral("d.xls"))), log);
        // a row put in drops it, with the reason
        QVERIFY(o.w.session()->insertRows(0, 0, 1).ok);
        o.told.clear();
        const QByteArray moved = o.copyAs(QStringLiteral("e.xls"));
        QVERIFY(!moved.isEmpty());
        QVERIFY(revisionLogOf(moved).isEmpty());
        QVERIFY2(!o.toldOfChanges().isEmpty() && o.toldOfChanges().first().contains(QLatin1String("no longer match")), qPrintable(o.told.join('\n')));
    }

    // A workbook with no history gets none in a copy of its own kind, whatever was edited: the copy has no list and no stream.
    void aWorkbookWithNoHistoryGainsNoneInACopy()
    {
        Win o;
        QVERIFY(o.open(odsBook(), QStringLiteral("a.ods")));
        o.edit(5, 5, QStringLiteral("42"));
        QVERIFY(trackedElementOf(o.copyAs(QStringLiteral("c.ods"))).isEmpty());
        Win x;
        QVERIFY(x.open(xlsBook(false), QStringLiteral("a.xls")));
        x.edit(5, 5, QStringLiteral("42"));
        QVERIFY(revisionLogOf(x.copyAs(QStringLiteral("c.xls"))).isEmpty());
        QVERIFY2(o.toldOfChanges().isEmpty() && x.toldOfChanges().isEmpty(), "told of changes that are not there");
    }

    // A history past the limit of what is held (or a file with a million records) is counted, and is left out of a copy with the words "too many to keep"; the file is still copied.
    void aHistoryPastTheLimitIsLeftOutOfACopyAndSaid()
    {
        // a limit of one megabyte in place of the program's 64 (a hundred megabytes of records took longer than the open may wait when the checked build ran beside others): 20,000 records of about 85 bytes each come to more than it
        office::sheet::setTrackedLimitsForTest(0, 0, 0, 1 << 20);
        QString many;
        many.reserve(2'000'000);
        for (int i = 0; i < 20'000; ++i) many += QStringLiteral("<table:insertion table:id=\"c%1\" table:type=\"row\" table:position=\"2\" table:table=\"0\"/>").arg(i);
        {
            Win o;
            QVERIFY(o.open(odsBook(trackedXml(many)), QStringLiteral("big.ods")));
            o.told.clear();
            const QByteArray copy = o.copyAs(QStringLiteral("c.ods"));
            QVERIFY(!copy.isEmpty());
            QVERIFY2(o.toldOfChanges().size() == 1 && o.toldOfChanges().first().contains(QLatin1String("too many to keep")), qPrintable(o.told.join('\n')));
            QVERIFY(trackedElementOf(copy).isEmpty());
        }
        // a smaller limit, for the element of a short list, and for the stream of an old workbook
        office::sheet::setTrackedLimitsForTest(0, 0, 0, 300);
        {
            Win o;
            QVERIFY(o.open(odsBook(trackedXml(kOdsRecords)), QStringLiteral("a.ods")));
            o.told.clear();
            QVERIFY(trackedElementOf(o.copyAs(QStringLiteral("c.ods"))).isEmpty());
            QVERIFY2(!o.toldOfChanges().isEmpty() && o.toldOfChanges().first().contains(QLatin1String("too many to keep")), qPrintable(o.told.join('\n')));
        }
        office::sheet::setTrackedLimitsForTest(1000);
        {
            Win o;
            QVERIFY(o.open(xlsBookWithLog(someLog(5000)), QStringLiteral("a.xls")));
            o.told.clear();
            QVERIFY(revisionLogOf(o.copyAs(QStringLiteral("c.xls"))).isEmpty());
            QVERIFY2(!o.toldOfChanges().isEmpty() && o.toldOfChanges().first().contains(QLatin1String("too many to keep")), qPrintable(o.told.join('\n')));
        }
        office::sheet::setTrackedLimitsForTest();
        // and with the limits as they are, a short list is kept
        Win k;
        QVERIFY(k.open(odsBook(trackedXml(kOdsRecords)), QStringLiteral("a.ods")));
        QVERIFY(!trackedElementOf(k.copyAs(QStringLiteral("c.ods"))).isEmpty());
    }

    // Records that point far outside every sheet, nested items, and many records are held and written back as they are (nothing follows an address); records naming a table that is not there are
    // touched by no edit of the sheets that are.
    void hostileHistoriesAreHeldWithinTheirLimits()
    {
        QString many;
        for (int i = 0; i < 100'000; ++i) many += QStringLiteral("<table:insertion table:id=\"c%1\" table:type=\"row\" table:position=\"99999999\" table:table=\"77\"/>").arg(i);
        QString deep = QStringLiteral("<table:deletion table:id=\"d\" table:type=\"row\" table:position=\"1\" table:table=\"-5\">");
        for (int i = 0; i < 149; ++i) deep += QStringLiteral("<table:deletions>");
        deep += QStringLiteral("<table:deletions/>");
        for (int i = 0; i < 149; ++i) deep += QStringLiteral("</table:deletions>");
        deep += QStringLiteral("</table:deletion>");
        {
            Win o;
            QVERIFY(o.open(odsBook(trackedXml(many)), QStringLiteral("a.ods")));
            o.told.clear();
            QVERIFY(o.w.session()->insertRows(0, 0, 1).ok);   // (table 77 is not a sheet of the workbook)
            const QByteArray copy = o.copyAs(QStringLiteral("c.ods"));
            QCOMPARE(trackedElementOf(copy), trackedXml(many).toUtf8());
            QVERIFY2(o.toldOfChanges().isEmpty(), qPrintable(o.told.join('\n')));
        }
        {
            // a table number that is not a number names no table in particular: any edit of rows touches it
            Win o;
            QVERIFY(o.open(odsBook(trackedXml(deep)), QStringLiteral("a.ods")));
            o.told.clear();
            QCOMPARE(trackedElementOf(o.copyAs(QStringLiteral("c.ods"))), trackedXml(deep).toUtf8());
            QVERIFY(o.w.session()->insertRows(0, 0, 1).ok);
            QVERIFY(trackedElementOf(o.copyAs(QStringLiteral("d.ods"))).isEmpty());
            QVERIFY2(!o.toldOfChanges().isEmpty(), qPrintable(o.told.join('\n')));
        }
    }

    // The words at open do not say that a copy of the same kind will lack the history.
    void theOpenNoticeSaysTheHistoryIsKeptInTheSameKind()
    {
        for (const QPair<QByteArray, QString> &file : QVector<QPair<QByteArray, QString>>{{odsBook(trackedXml(kOdsRecords)), QStringLiteral("book.ods")}, {xlsBook(true), QStringLiteral("book.xls")}}) {
            Win o;
            QVERIFY(o.open(file.first, file.second));
            QCOMPARE(o.toldOfChanges().size(), 1);
            const QString text = o.toldOfChanges().first();
            QVERIFY2(!text.contains(QLatin1String("a copy saved from here will not have them")), qPrintable(text));
            QVERIFY2(text.contains(QLatin1String("kept in a copy saved as the same kind of file")), qPrintable(text));
            QVERIFY2(text.contains(file.second.endsWith(QLatin1String("ods")) ? QLatin1String("(.ods)") : QLatin1String("(.xls)")), qPrintable(text));
        }
    }
};

JP_TEST_CLASS(CrunchTrackedTests)
#include "tst_crunch_tracked.moc"
