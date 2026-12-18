// Tests of JeffWrite's objects of other apps (Insert > Object, Paste Special as an object, double-click to edit, the list). Every file is made here in code; no other program is started
// (the edit's opener is a stand-in that notes the path).
#include "../isolatesettings.h"
#include "../withdialog.h"
#include "../pagesheethelpers.h"
#include "../sheetvisittabs.h"
#include "app/objects.h"
#include "app/ribbon.h"
#include "app/objectsdialog.h"
#include "app/clipboardhistory.h"
#include "app/chartedit.h"
#include "app/pageview.h"
#include "app/worksheetgrid.h"
#include "app/theme.h"
#include "app/writeinfo.h"
#include "app/writewindow.h"
#include "core/appinfo.h"
#include "core/chartobject.h"
#include "core/chartimport.h"
#include "core/editops.h"
#include "core/fonts.h"
#include "core/equationops.h"
#include "core/pictureops.h"
#include "core/reviewops.h"
#include "core/writeprops.h"
#include "core/tableops.h"
#include "core/trackpolicy.h"
#include "core/textexport.h"
#include "io/zip.h"
#include "office/chart.h"
#include "office/chart_write.h"
#include "office/package.h"
#include "ole/embedobj.h"
#include "office/theme.h"

#include <QApplication>
#include <QClipboard>
#include <QCryptographicHash>
#include <memory>
#include <QMenu>
#include <QWidgetAction>
#include <QImage>
#include <QDialogButtonBox>
#include <QLineEdit>
#include <QTableWidget>
#include <QMessageBox>
#include <QScopeGuard>
#include <QMimeData>
#include <QPushButton>
#include <QSettings>
#include <QSignalSpy>
#include <QStatusBar>
#include <QBuffer>
#include <QTemporaryDir>
#include <QtTest>

using namespace jp;
using namespace jp::write;
namespace ole = jp::office::ole;

namespace {

objects::Grid gridOf(const QStringList &texts, int columns)
{
    objects::Grid grid;
    for (int i = 0; i < texts.size(); i += columns) {
        QVector<objects::CellValue> row;
        for (int c = 0; c < columns && i + c < texts.size(); ++c) {
            objects::CellValue v;
            v.text = texts[i + c];
            bool number = false;
            v.value = v.text.toDouble(&number);
            v.number = number;
            row.push_back(v);
        }
        grid.push_back(row);
    }
    return grid;
}

QByteArray withChart(const QByteArray &zip)
{
    QMap<QString, QByteArray> parts;
    readZip(zip, parts);
    parts[QStringLiteral("xl/charts/chart1.xml")] = office::writeChartPart(office::blankChart(office::defaultTheme()));
    QByteArray types = parts.value(QStringLiteral("[Content_Types].xml"));
    types.replace("</Types>", "<Override PartName=\"/xl/charts/chart1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.drawingml.chart+xml\"/></Types>");
    parts[QStringLiteral("[Content_Types].xml")] = types;
    ZipWriter zw;
    for (auto it = parts.cbegin(); it != parts.cend(); ++it) zw.add(it.key(), it.value(), true);
    return zw.finish();
}

QByteArray docxOf(const QStringList &paragraphs)
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    QByteArray body;
    for (const QString &p : paragraphs) body += "<w:p><w:r><w:t xml:space=\"preserve\">" + p.toUtf8() + "</w:t></w:r></w:p>";
    w.addPart(QStringLiteral("/word/document.xml"),
              QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?><w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"><w:body>") + body + "</w:body></w:document>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    return w.finish();
}

QString saved(const QTemporaryDir &dir, const QString &name, const QByteArray &bytes)
{
    const QString path = dir.filePath(name);
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return QString();
    f.write(bytes);
    return path;
}

std::unique_ptr<WriteDoc> openDocx(const QByteArray &zip)
{
    QString err;
    return WriteDoc::fromDocx(zip, &err);
}

struct Win {
    WriteWindow w;
    Win()
    {
        w.resize(1100, 800);
        w.show();
        w.setDocument(openDocx(docxOf({QStringLiteral("Hello world")})), QString());
        QTextCursor c(w.document()->story());
        c.setPosition(5);
        w.view()->setCursor(c);
    }
    QVector<int> objectsNow() { return w.view()->objectPositions(); }
};

int partsNamed(const QByteArray &zip, const QString &part)
{
    office::Package p;
    p.read(zip);
    int n = 0;
    for (const QString &name : p.partNames())
        if (name.contains(part)) ++n;
    return n;
}


// What a document holds of the kinds that are copied between windows, as one line each: the kind and what makes it that one (a chart's numbers, an object's package, an equation's line).
QStringList heldKinds(WriteDoc &doc)
{
    QStringList out;
    QTextDocument *story = doc.story();
    for (int at = 0; at < story->characterCount() - 1; ++at) {
        if (const QString line = equationAt(doc, at); !line.isEmpty()) out << QStringLiteral("equation:") + line;
        if (const auto object = objectAt(doc, at)) {
            out << QStringLiteral("object:") + QString::fromLatin1(QCryptographicHash::hash(object->partBytes, QCryptographicHash::Sha1).toHex());
            continue;
        }
        if (!isDrawnObjectAt(story, at)) continue;
        const PictureInfo info = pictureAt(doc, story, at);
        if (info.kind == DrawnKind::Chart) {
            const office::sheet::ChartInfo chart = chartAt(doc, at);
            QString numbers;
            for (const QVector<double> &row : chart.data.values)
                for (double v : row) numbers += QString::number(v) + QLatin1Char(',');
            out << QStringLiteral("chart:") + (chart.valid ? numbers : QStringLiteral("unreadable"));
        } else if (info.kind == DrawnKind::TextBox) {
            out << QStringLiteral("textbox");
        } else if (info.kind == DrawnKind::Picture) {
            out << QStringLiteral("picture");
        } else {
            out << QStringLiteral("drawn");
        }
    }
    int cells = 0;
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next()) cells += inTable(b) ? 1 : 0;
    if (cells > 0) out << QStringLiteral("table:%1").arg(cells);
    return out;
}

// How many insertions of the saved text hold `what` (the text of the drawing that is the chart).
int insertionsAround(const QByteArray &docx, const char *what)
{
    office::Package p;
    p.read(docx);
    const QByteArray x = p.part(p.mainPart());
    int n = 0;
    for (qsizetype at = x.indexOf("<w:ins "); at >= 0; at = x.indexOf("<w:ins ", at + 1)) {
        const qsizetype end = x.indexOf("</w:ins>", at);
        const qsizetype inside = x.indexOf(what, at);
        if (end >= 0 && inside >= 0 && inside < end) ++n;
    }
    return n;
}

int chartsHeld(WriteDoc &doc)
{
    int n = 0;
    for (const QString &k : heldKinds(doc)) n += k.startsWith(QLatin1String("chart:")) ? 1 : 0;
    return n;
}

// Puts a kind in a document at the caret (a position of "Hello world"); false if it could not be put in.
bool putKind(WriteDoc &doc, const QString &kind)
{
    QTextCursor c(doc.story());
    c.setPosition(5);
    if (kind == QLatin1String("chart")) return insertChart(doc, c, ChartForm::Column) == PictureResult::Ok;
    if (kind == QLatin1String("picture")) {
        QImage image(40, 30, QImage::Format_RGB32);
        image.fill(Qt::red);
        return insertPictureImage(doc, c, image) == PictureResult::Ok;
    }
    if (kind == QLatin1String("equation")) return insertEquation(doc, c, QStringLiteral("x^2+1"));
    if (kind == QLatin1String("textbox")) return insertTextBox(doc, c, textBoxDesigns().first()) == PictureResult::Ok;
    if (kind == QLatin1String("table")) return insertTable(doc, c, NewTable());
    return false;
}

// Copies the first thing of the kind in the first window and pastes it at the end of the second: what the second window holds after.
QStringList copyAcrossWindows(const QString &kind, WriteWindow &a, WriteWindow &b)
{
    QTextCursor c(a.document()->story());
    c.setPosition(5);
    c.setPosition(6, QTextCursor::KeepAnchor);
    if (kind == QLatin1String("table")) {
        c.setPosition(0);
        c.setPosition(a.document()->story()->characterCount() - 1, QTextCursor::KeepAnchor);
    }
    if (kind == QLatin1String("equation") || kind == QLatin1String("textbox") || kind == QLatin1String("object")) {
        c.setPosition(5);
        c.setPosition(6, QTextCursor::KeepAnchor);
    }
    a.view()->setCursor(c);
    a.view()->copy();
    QTextCursor d(b.document()->story());
    d.setPosition(b.document()->story()->characterCount() - 1);
    b.view()->setCursor(d);
    b.view()->paste();
    return heldKinds(*b.document());
}

// The chart of a saved file and the workbook it keeps, as bytes (the first chart part).
struct SavedChart {
    QByteArray chart, book;
    int charts = 0, books = 0;
};
SavedChart chartsOfFile(const QString &path)
{
    SavedChart out;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return out;
    office::Package p;
    if (!p.read(f.readAll())) return out;
    for (const QString &name : p.partNames()) {
        if (!name.startsWith(QLatin1String("/word/charts/")) || !name.endsWith(QLatin1String(".xml"))) continue;
        ++out.charts;
        if (out.chart.isEmpty()) out.chart = p.part(name);
        for (const office::Relationship &r : p.relationships(name)) {
            ++out.books;
            if (out.book.isEmpty()) out.book = p.part(r.target);
        }
    }
    return out;
}

// Holds the kept-chart limits lower for a test and puts them back whatever happens.
struct LimitsLowered {
    explicit LimitsLowered(int workbooks) { jp::setKeptChartLimitsForTest(workbooks); }
    ~LimitsLowered() { jp::setKeptChartLimitsForTest(); }
};


// Selects the one character at the caret's place of a window's text (a chart put there) and copies it.
void copyTheChart(WriteWindow &w, int from = 5, int to = 6)
{
    QTextCursor c(w.document()->story());
    c.setPosition(from);
    c.setPosition(to, QTextCursor::KeepAnchor);
    w.view()->setCursor(c);
    w.view()->copy();
}

Clip clipOfTheChart(WriteWindow &w)
{
    QTextCursor c(w.document()->story());
    c.setPosition(5);
    c.setPosition(6, QTextCursor::KeepAnchor);
    return copySelection(*w.document(), c);
}

void caretAtEnd(WriteWindow &w)
{
    QTextCursor d(w.document()->story());
    d.setPosition(w.document()->story()->characterCount() - 1);
    w.view()->setCursor(d);
}

// The name of the first chart part of a document.
QString chartPartOf(const WriteDoc &doc)
{
    for (const office::Relationship &r : doc.mainRelationships())
        if (!r.external && r.type.endsWith(QLatin1String("/chart"))) return r.target;
    return QString();
}

// Every part of a saved document and its relationships, checked for what makes a file look damaged: a part of no bytes, a link to a part that is not there.
QStringList damageIn(const QByteArray &saved)
{
    QStringList out;
    office::Package p;
    if (!p.read(saved)) return {QStringLiteral("unreadable")};
    for (const QString &name : p.partNames()) {
        if (p.part(name).isEmpty()) out << QStringLiteral("empty part ") + name;
        for (const office::Relationship &r : p.relationships(name))
            if (!r.external && p.part(r.target).isEmpty()) out << QStringLiteral("dangling ") + name + QLatin1Char(' ') + r.target;
    }
    return out;
}

// What a test of a limit on the objects of a document restores.
struct ObjectLimitLowered {
    explicit ObjectLimitLowered(int objects)
    {
        office::ole::Limits l;
        l.objects = objects;
        office::ole::setLimits(l);
    }
    ~ObjectLimitLowered() { office::ole::resetLimits(); }
};

} // namespace

class ObjectWindowTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void initTestCase()
    {
        Q_INIT_RESOURCE(resources);
        Q_INIT_RESOURCE(write);
        setAppInfo(writeAppInfo());
        initCore();
    }

    // A thing copied in one window comes whole into another window's document (the inventory, one kind a time).
    void everyKindCopiedInOneWindowArrivesInAnother_data()
    {
        QTest::addColumn<QString>("kind");
        for (const char *k : {"chart", "picture", "equation", "textbox", "table"}) QTest::newRow(k) << QString::fromLatin1(k);
    }
    void everyKindCopiedInOneWindowArrivesInAnother()
    {
        QFETCH(QString, kind);
        Win a, b;
        QVERIFY(putKind(*a.w.document(), kind));
        const QStringList had = heldKinds(*a.w.document());
        QVERIFY(!had.isEmpty());
        const QStringList now = copyAcrossWindows(kind, a.w, b.w);
        qInfo().noquote() << "INVENTORY" << kind << "source" << had.join(QLatin1Char(' ')) << "second" << now.join(QLatin1Char(' '));
        QCOMPARE(now, had);
        QApplication::clipboard()->clear();
    }

    // The chart copied in one window comes whole into another window's document: its numbers and its workbook, in one step of Undo, after the second document is saved and opened again; the first is
    // unchanged, and editing the numbers of one does not change the other.
    void aChartCopiedInOneWindowIsWholeAndItsOwnInAnother()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Win a, b;
        QVERIFY(putKind(*a.w.document(), QStringLiteral("chart")));
        const QString first = dir.filePath(QStringLiteral("a.docx"));
        QVERIFY(a.w.saveTo(first, true));
        const SavedChart before = chartsOfFile(first);
        QCOMPARE(before.charts, 1);
        QVERIFY(before.book.startsWith("PK"));
        const QString plainBefore = b.w.document()->story()->toPlainText();
        QStringList told;
        QObject::connect(b.w.view(), &PageView::notice, [&](const QString &text) { told << text; });
        const QStringList now = copyAcrossWindows(QStringLiteral("chart"), a.w, b.w);
        QCOMPARE(now.size(), 1);
        QVERIFY(now[0].startsWith(QLatin1String("chart:4.3,")));
        QVERIFY(told.isEmpty());
        // The second document, saved and opened again in a window of its own.
        const QString second = dir.filePath(QStringLiteral("b.docx"));
        QVERIFY(b.w.saveTo(second, true));
        const SavedChart after = chartsOfFile(second);
        QCOMPARE(after.charts, 1);
        QCOMPARE(after.books, 1);
        QCOMPARE(after.chart, before.chart);
        QCOMPARE(after.book, before.book);
        {
            WriteWindow again;
            QVERIFY(again.openFile(second));
            QCOMPARE(heldKinds(*again.document()), now);
        }
        // The first document is as it was.
        const QString firstAfter = dir.filePath(QStringLiteral("a2.docx"));
        QVERIFY(a.w.saveTo(firstAfter, true));
        const SavedChart unchanged = chartsOfFile(firstAfter);
        QCOMPARE(unchanged.chart, before.chart);
        QCOMPARE(unchanged.book, before.book);
        // Each has its own: the numbers of the pasted one changed leave the first's alone.
        int at = -1;
        for (int i = 0; i < b.w.document()->story()->characterCount() - 1 && at < 0; ++i)
            if (isDrawnObjectAt(b.w.document()->story(), i)) at = i;
        QVERIFY(at >= 0);
        office::sheet::ChartData data = chartAt(*b.w.document(), at).data;
        data.values[0][0] = 99;
        QVERIFY(setChartData(*b.w.document(), at, data));
        QVERIFY(heldKinds(*b.w.document())[0].startsWith(QLatin1String("chart:99,")));
        QVERIFY(heldKinds(*a.w.document())[0].startsWith(QLatin1String("chart:4.3,")));
        QVERIFY(b.w.saveTo(second, true));
        QVERIFY(chartsOfFile(second).book != before.book);
        // One step of Undo takes the chart (and the edit before it) out.
        b.w.view()->undo();
        b.w.view()->undo();
        QCOMPARE(b.w.document()->story()->toPlainText(), plainBefore);
        QVERIFY(heldKinds(*b.w.document()).isEmpty());
        QApplication::clipboard()->clear();
    }

    // A chart that would pass what the document keeps is left out whole, and the person is told why.
    void aChartThatDoesNotFitTheDocumentIsRefusedInWords()
    {
        Win a, b;
        QVERIFY(putKind(*a.w.document(), QStringLiteral("chart")));
        QVERIFY(putKind(*b.w.document(), QStringLiteral("chart")));
        const QString plainBefore = b.w.document()->story()->toPlainText();
        const QStringList held = heldKinds(*b.w.document());
        QCOMPARE(held.size(), 1);
        const LimitsLowered lowered(1);   // (one workbook is the most: the second document already keeps one)
        QStringList told;
        QObject::connect(b.w.view(), &PageView::notice, [&](const QString &text) { told << text; });
        const QStringList now = copyAcrossWindows(QStringLiteral("chart"), a.w, b.w);
        QCOMPARE(now, held);
        QCOMPARE(told.size(), 1);
        QVERIFY2(told[0].contains(QLatin1String("Nothing is pasted")), qPrintable(told.join(QLatin1Char('|'))));
        QCOMPARE(b.w.document()->story()->toPlainText(), plainBefore);
        // (nothing half-pasted: the document saves with the one chart and the one workbook it had)
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("b.docx"));
        QVERIFY(b.w.saveTo(path, true));
        const SavedChart saved = chartsOfFile(path);
        QCOMPARE(saved.charts, 1);
        QCOMPARE(saved.books, 1);
        QApplication::clipboard()->clear();
    }

    // A chart whose part links to parts that are not in the document (a missing part, a path that climbs out of the file, a link to another file) is pasted without those links: no part of no bytes, and
    // nothing the new file names that is not there.
    void aChartWithLinksToPartsThatAreNotThereIsPastedWithoutThem()
    {
        Win a, b;
        QVERIFY(putKind(*a.w.document(), QStringLiteral("chart")));
        WriteDoc &da = *a.w.document();
        const QString part = chartPartOf(da);
        QVERIFY(!part.isEmpty());
        QVector<office::Relationship> rels = da.relationshipsOfPart(part);
        const int real = int(rels.size());
        QVERIFY(real >= 1);
        const QString type = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/package");
        for (const QString &target : {QStringLiteral("/word/gone.bin"), QStringLiteral("../../etc/passwd"), QStringLiteral("/../x.bin")}) {
            office::Relationship r;
            r.id = QStringLiteral("rIdGone%1").arg(rels.size());
            r.type = type;
            r.target = target;
            rels.push_back(r);
        }
        office::Relationship outside;
        outside.id = QStringLiteral("rIdOutside");
        outside.type = type;
        outside.target = QStringLiteral("https://example.com/book.xlsx");
        outside.external = true;
        rels.push_back(outside);
        da.setPartRelationships(part, rels);
        QString contentType;
        QByteArray xml = da.partData(part, &contentType);
        const qsizetype close = xml.lastIndexOf("</c:chartSpace>");
        QVERIFY(close > 0);
        xml.insert(close, "<c:userShapes r:id=\"rIdGone%1\"/>");
        xml.replace("%1", QByteArray::number(real));
        da.putPackagePart(part, contentType, xml);
        QCOMPARE(int(da.relationshipsOfPart(part).size()), int(rels.size()));
        QStringList told;
        QObject::connect(b.w.view(), &PageView::notice, [&](const QString &text) { told << text; });
        const QStringList now = copyAcrossWindows(QStringLiteral("chart"), a.w, b.w);
        QCOMPARE(now.size(), 1);
        QVERIFY(told.isEmpty());
        const QByteArray saved = b.w.document()->toDocx();
        QCOMPARE(damageIn(saved), QStringList());
        office::Package p;
        QVERIFY(p.read(saved));
        int charts = 0;
        for (const QString &name : p.partNames()) {
            if (!name.startsWith(QLatin1String("/word/charts/")) || !name.endsWith(QLatin1String(".xml"))) continue;
            ++charts;
            // (only the link to the workbook that is there is made; nothing names an Id the file does not have)
            QCOMPARE(int(p.relationships(name).size()), real);
            QVERIFY(!p.part(name).contains("rIdGone"));
            QVERIFY(!p.part(name).contains("userShapes"));
            for (const office::Relationship &r : p.relationships(name)) {
                QVERIFY(!r.external);
                QVERIFY(!p.part(r.target).isEmpty());
            }
        }
        QCOMPARE(charts, 1);
        QApplication::clipboard()->clear();
    }

    // Two charts copied together go in together or not at all: when the document has room for one and not the other, neither is pasted, and the person is told once.
    void twoChartsThatDoNotBothFitAreNeitherPasted()
    {
        Win a, b;
        QVERIFY(putKind(*a.w.document(), QStringLiteral("chart")));
        QVERIFY(putKind(*a.w.document(), QStringLiteral("chart")));
        QCOMPARE(heldKinds(*a.w.document()).size(), 2);
        const QString plainBefore = b.w.document()->story()->toPlainText();
        QStringList told;
        QObject::connect(b.w.view(), &PageView::notice, [&](const QString &text) { told << text; });
        {
            const LimitsLowered lowered(1);   // (one workbook is the most: each chart keeps one)
            copyTheChart(a.w, 5, 7);
            caretAtEnd(b.w);
            b.w.view()->paste();
            QCOMPARE(heldKinds(*b.w.document()), QStringList());
            QCOMPARE(b.w.document()->story()->toPlainText(), plainBefore);
            QCOMPARE(told.size(), 1);
        }
        // (with room for both, both arrive)
        told.clear();
        caretAtEnd(b.w);
        b.w.view()->paste();
        QCOMPARE(heldKinds(*b.w.document()).size(), 2);
        QVERIFY(told.isEmpty());
        QApplication::clipboard()->clear();
    }

    // The same paste into a document with changes tracked is tracked as a picture's is: an insertion, in the file.
    void aChartPastedWithChangesTrackedIsAnInsertion()
    {
        Win a, b;
        QVERIFY(putKind(*a.w.document(), QStringLiteral("chart")));
        b.w.document()->setTrackChanges(true);
        const QStringList now = copyAcrossWindows(QStringLiteral("chart"), a.w, b.w);
        QCOMPARE(now.size(), 1);
        office::Package p;
        QVERIFY(p.read(b.w.document()->toDocx()));
        const QByteArray x = p.part(p.mainPart());
        const qsizetype ins = x.indexOf("<w:ins ");
        QVERIFY2(ins >= 0, "no insertion in the saved text");
        const qsizetype chart = x.indexOf("c:chart ");
        QVERIFY(chart > ins);
        QVERIFY(x.indexOf("</w:ins>", ins) > chart);
        QApplication::clipboard()->clear();
    }

    // A chart put in with Insert > Chart or Insert > Chart > From File while changes are tracked is an inserted change: marked in the text, kept through save and open, taken away by Reject, kept by Accept.
    void aChartPutInWithChangesTrackedIsAnInsertionThatAcceptAndRejectSettle()
    {
        for (const bool fromFile : {false, true}) {
            QByteArray source;
            if (fromFile) {
                Win a;
                QVERIFY(a.w.view()->insertChartObject(ChartForm::Column));
                source = a.w.document()->toDocx();
            }
            Win b;
            WriteDoc &doc = *b.w.document();
            doc.setTrackChanges(true);
            QString problem;
            const jp::ChartFile file = jp::openChartFileBytes(source);
            QVERIFY(fromFile ? file.ok() && b.w.view()->insertChartFromFile(file, 0, &problem) : b.w.view()->insertChartObject(ChartForm::Column));
            QCOMPARE(chartsHeld(doc), 1);
            const QByteArray saved = doc.toDocx();
            QCOMPARE(insertionsAround(saved, "c:chart "), 1);
            // (the chart is the one selected, and the caret is just after it)
            QCOMPARE(b.w.view()->selectedPicture(), 6);
            // (saved and opened again, it is still marked)
            {
                Win r;
                r.w.setDocument(openDocx(saved), QString());
                QCOMPARE(chartsHeld(*r.w.document()), 1);
                QCOMPARE(insertionsAround(r.w.document()->toDocx(), "c:chart "), 1);
                QVERIFY(acceptAll(*r.w.document()) > 0);
                QCOMPARE(chartsHeld(*r.w.document()), 1);
                QCOMPARE(insertionsAround(r.w.document()->toDocx(), "c:chart "), 0);
            }
            {
                Win r;
                r.w.setDocument(openDocx(saved), QString());
                QVERIFY(rejectAll(*r.w.document()) > 0);
                QCOMPARE(chartsHeld(*r.w.document()), 0);
                QCOMPARE(r.w.document()->story()->toPlainText().trimmed(), QStringLiteral("Hello world"));
            }
            // (one step of Undo takes the chart and its mark away together)
            QVERIFY(doc.undo());
            QCOMPARE(chartsHeld(doc), 0);
            QCOMPARE(insertionsAround(doc.toDocx(), "c:chart "), 0);
        }
    }

    // A picture put in with Insert > Pictures while changes are tracked is an inserted change, as a chart is: marked in the text, saved by the app as an insertion around the drawing, still marked when
    // the file is opened, taken away by Reject and kept by Accept; the status bar does not say that the change was not recorded.
    void aPicturePutInWithChangesTrackedIsAnInsertionThatSurvivesSaveAndOpen()
    {
        QImage image(40, 30, QImage::Format_RGB32);
        image.fill(Qt::red);
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        image.save(&buffer, "PNG");
        buffer.close();
        auto picturesIn = [](WriteDoc &doc) {
            int n = 0;
            for (const QString &k : heldKinds(doc)) n += k == QLatin1String("picture") ? 1 : 0;
            return n;
        };
        for (const bool fromBytes : {true, false}) {
            Win b;
            WriteDoc &doc = *b.w.document();
            doc.setTrackChanges(true);
            b.w.statusBar()->clearMessage();
            QVERIFY(fromBytes ? b.w.view()->insertPictureBytes(png, QStringLiteral("red.png")) : b.w.view()->insertPictureImage(image));
            QCOMPARE(picturesIn(doc), 1);
            QCOMPARE(int(revisionsIn(doc.story()).size()), 1);
            QCOMPARE(int(revisionsIn(doc.story()).first().kind), int(Revision::Insertion));
            // (saved through the window's own save, as a .docx file)
            QTemporaryDir dir;
            const QString path = dir.filePath(QStringLiteral("tracked.docx"));
            QVERIFY(b.w.saveTo(path, true));
            QFile file(path);
            QVERIFY(file.open(QIODevice::ReadOnly));
            const QByteArray saved = file.readAll();
            file.close();
            QCOMPARE(insertionsAround(saved, "pic:pic"), 1);
            Win r;
            QVERIFY(r.w.openFile(path));
            QCOMPARE(picturesIn(*r.w.document()), 1);
            QCOMPARE(int(revisionsIn(r.w.document()->story()).size()), 1);
            QCOMPARE(insertionsAround(r.w.document()->toDocx(), "pic:pic"), 1);
            QVERIFY(rejectAll(*r.w.document()) > 0);
            QCOMPARE(picturesIn(*r.w.document()), 0);
            QCOMPARE(r.w.document()->story()->toPlainText().remove(QChar::ParagraphSeparator).trimmed(), QStringLiteral("Hello world"));
            Win a;
            a.w.setDocument(openDocx(saved), QString());
            QVERIFY(acceptAll(*a.w.document()) > 0);
            QCOMPARE(picturesIn(*a.w.document()), 1);
            QCOMPARE(insertionsAround(a.w.document()->toDocx(), "pic:pic"), 0);
            // (one Undo takes the picture and its mark away together)
            QVERIFY(doc.undo());
            QCOMPARE(picturesIn(doc), 0);
            QCOMPARE(int(revisionsIn(doc.story()).size()), 0);
        }
        for (const char *id : {"insert.picture", "insert.pictureClipboard", "edit.pastePicture"})
            QCOMPARE(int(trackPolicyOf(QString::fromLatin1(id))), int(TrackPolicy::Tracked));
    }

    // A chart put in over selected text with changes tracked is what typing over the text is: the deletion and the insertion are two changes, each settled on its own, and rejecting both gives the
    // words back (Insert > Chart and Insert > Chart > From File, live and after save and open).
    void aChartPutInOverSelectedTextIsTwoChangesSettledOnTheirOwn()
    {
        const QByteArray source = [] {
            Win a;
            a.w.view()->insertChartObject(ChartForm::Column);
            return a.w.document()->toDocx();
        }();
        auto words = [](WriteDoc &doc) { return doc.story()->toPlainText().remove(QChar::ObjectReplacementCharacter).remove(QChar::ParagraphSeparator).trimmed(); };
        auto kinds = [](WriteDoc &doc) {
            QStringList k;
            for (const Revision &r : revisionsIn(doc.story())) k << (r.isDeletion() ? QStringLiteral("del") : r.kind == Revision::Insertion ? QStringLiteral("ins") : QStringLiteral("other"));
            return k;
        };
        auto settle = [](WriteDoc &doc, bool insertion, bool accept) {
            QVector<Revision> which;
            for (const Revision &r : revisionsIn(doc.story()))
                if (r.isDeletion() != insertion) which << r;
            return resolveRevisions(doc, doc.story(), which, accept);
        };
        for (const bool fromFile : {false, true}) {
            auto made = [&]() {
                auto w = std::make_unique<Win>();
                w->w.document()->setTrackChanges(true);
                QTextCursor c(w->w.document()->story());
                c.setPosition(6);
                c.setPosition(11, QTextCursor::KeepAnchor);
                w->w.view()->setCursor(c);
                QString problem;
                const jp::ChartFile file = jp::openChartFileBytes(source);
                const bool ok = fromFile ? file.ok() && w->w.view()->insertChartFromFile(file, 0, &problem) : w->w.view()->insertChartObject(ChartForm::Column);
                return ok ? std::move(w) : nullptr;
            };
            // (what is put in: a deletion of the words, then an insertion that holds the chart and nothing else)
            {
                auto w = made();
                QVERIFY(w);
                WriteDoc &doc = *w->w.document();
                QCOMPARE(kinds(doc), (QStringList{QStringLiteral("del"), QStringLiteral("ins")}));
                QCOMPARE(chartsHeld(doc), 1);
                const QByteArray x = doc.toDocx();
                QCOMPARE(insertionsAround(x, "c:chart "), 1);
                QCOMPARE(insertionsAround(x, "world"), 0);
            }
            for (const bool reopened : {false, true}) {
                auto open = [&]() -> std::unique_ptr<Win> {
                    auto w = made();
                    if (!w || !reopened) return w;
                    auto back = std::make_unique<Win>();
                    back->w.setDocument(openDocx(w->w.document()->toDocx()), QString());
                    return back;
                };
                {   // Reject All: the words as they were, no chart
                    auto w = open();
                    QVERIFY(w);
                    WriteDoc &doc = *w->w.document();
                    QVERIFY(rejectAll(doc) > 0);
                    QCOMPARE(words(doc), QStringLiteral("Hello world"));
                    QCOMPARE(chartsHeld(doc), 0);
                }
                {   // Accept All: the words gone, the chart kept, nothing left to settle
                    auto w = open();
                    QVERIFY(w);
                    WriteDoc &doc = *w->w.document();
                    QVERIFY(acceptAll(doc) > 0);
                    QCOMPARE(words(doc), QStringLiteral("Hello"));
                    QCOMPARE(chartsHeld(doc), 1);
                    QCOMPARE(revisionCount(doc.story()), 0);
                }
                {   // only the insertion rejected: no chart, the deletion still waits; then the deletion too
                    auto w = open();
                    QVERIFY(w);
                    WriteDoc &doc = *w->w.document();
                    QVERIFY(settle(doc, true, false) > 0);
                    QCOMPARE(chartsHeld(doc), 0);
                    QCOMPARE(kinds(doc), (QStringList{QStringLiteral("del")}));
                    QVERIFY(settle(doc, false, false) > 0);
                    QCOMPARE(words(doc), QStringLiteral("Hello world"));
                }
                {   // only the deletion rejected: the words back, the chart still waits to be accepted or rejected
                    auto w = open();
                    QVERIFY(w);
                    WriteDoc &doc = *w->w.document();
                    QVERIFY(settle(doc, false, false) > 0);
                    QCOMPARE(words(doc), QStringLiteral("Hello world"));
                    QCOMPARE(chartsHeld(doc), 1);
                    QCOMPARE(kinds(doc), (QStringList{QStringLiteral("ins")}));
                }
                {   // only the insertion accepted: the chart is kept, the words still wait; then the deletion accepted
                    auto w = open();
                    QVERIFY(w);
                    WriteDoc &doc = *w->w.document();
                    QVERIFY(settle(doc, true, true) > 0);
                    QCOMPARE(chartsHeld(doc), 1);
                    QCOMPARE(kinds(doc), (QStringList{QStringLiteral("del")}));
                    QVERIFY(settle(doc, false, true) > 0);
                    QCOMPARE(words(doc), QStringLiteral("Hello"));
                    QCOMPARE(chartsHeld(doc), 1);
                }
            }
        }
    }

    // A chart put in with changes tracked inside a table's cell is an insertion there: the table stays whole on Reject, and the chart stays on Accept, live and after save and open.
    void aChartPutInWithChangesTrackedInATableCellIsAnInsertionThere()
    {
        Win a;
        {
            QTextCursor c(a.w.document()->story());
            c.setPosition(5);
            NewTable t;
            QVERIFY(insertTable(*a.w.document(), c, t));
        }
        // (the caret in the first cell)
        int cell = -1;
        for (QTextBlock b = a.w.document()->story()->begin(); b.isValid() && cell < 0; b = b.next())
            if (inTable(b)) cell = b.position();
        QVERIFY(cell >= 0);
        a.w.document()->setTrackChanges(true);
        QTextCursor c(a.w.document()->story());
        c.setPosition(cell);
        a.w.view()->setCursor(c);
        QVERIFY(a.w.view()->insertChartObject(ChartForm::Column));
        WriteDoc &doc = *a.w.document();
        QCOMPARE(chartsHeld(doc), 1);
        QCOMPARE(doc.story()->toPlainText().count(QChar::ObjectReplacementCharacter) >= 3, true);
        const QByteArray saved = doc.toDocx();
        QCOMPARE(insertionsAround(saved, "c:chart "), 1);
        QVERIFY2(QString::fromLatin1(saved).contains(QStringLiteral("<w:tc>")) || partsNamed(saved, QStringLiteral("/word/document.xml")) == 1, "a cell");
        const int cellsBefore = [&] { int n = 0; for (QTextBlock b = doc.story()->begin(); b.isValid(); b = b.next()) n += inTable(b) ? 1 : 0; return n; }();
        QVERIFY(cellsBefore > 1);
        for (const bool reopened : {false, true}) {
            auto open = [&]() -> std::unique_ptr<WriteDoc> {
                if (!reopened) {
                    Win w2;
                    w2.w.setDocument(openDocx(saved), QString());
                    return openDocx(w2.w.document()->toDocx());
                }
                return openDocx(saved);
            };
            auto rejected = open();
            QVERIFY(rejected);
            QVERIFY(rejectAll(*rejected) > 0);
            QCOMPARE(chartsHeld(*rejected), 0);
            int cells = 0;
            for (QTextBlock b = rejected->story()->begin(); b.isValid(); b = b.next()) cells += inTable(b) ? 1 : 0;
            QCOMPARE(cells, cellsBefore);
            auto accepted = open();
            QVERIFY(accepted);
            QVERIFY(acceptAll(*accepted) > 0);
            QCOMPARE(chartsHeld(*accepted), 1);
            QCOMPARE(revisionCount(accepted->story()), 0);
        }
    }

    // A tracked chart is saved in each format JeffWrite writes: kept as a marked insertion where the format holds the chart and tracked changes, and told where it does not.
    void aTrackedChartIsSavedInEachFormatKeptOrToldOf()
    {
        Win a;
        a.w.document()->setTrackChanges(true);
        QVERIFY(a.w.view()->insertChartObject(ChartForm::Column));
        QTemporaryDir dir;
        QStringList notices;
        a.w.setNotifier([&](const QString &, const QString &text) { notices << text; });
        a.w.setTextFormChooser([](TextForm *, const QByteArray *) { return true; });
        for (const char *name : {"docx", "docm", "dotx", "dotm", "odt", "ott", "rtf", "txt"}) {
            const QString ending = QLatin1String(name);
            notices.clear();
            const QString path = dir.filePath(QStringLiteral("tracked.") + ending);
            QVERIFY2(a.w.saveTo(path, true), name);
            Win r;
            QVERIFY2(r.w.openFile(path), name);
            WriteDoc &back = *r.w.document();
            if (ending == QLatin1String("rtf") || ending == QLatin1String("txt")) {
                // (these hold no chart: the person is told, and the file keeps what it can)
                QCOMPARE(chartsHeld(back), 0);
                QVERIFY2(!notices.isEmpty(), name);
                const QString said = notices.join(QLatin1Char('\n'));
                if (ending == QLatin1String("rtf")) QVERIFY2(said.contains(QStringLiteral("tracked changes")) && said.contains(QStringLiteral("drawings")), qPrintable(said));
                else QVERIFY2(said.contains(QStringLiteral("plain text file")) && said.contains(QStringLiteral("pictures")), qPrintable(said));
            } else {
                // (these hold the chart and the change: one chart, marked as one insertion, and nothing is said to be lost)
                QCOMPARE(chartsHeld(back), 1);
                const QVector<Revision> changes = revisionsIn(back.story());
                QCOMPARE(int(changes.size()), 1);
                QCOMPARE(int(changes.first().kind), int(Revision::Insertion));
                QVERIFY2(notices.isEmpty(), qPrintable(notices.join(QLatin1Char('\n'))));
                // (and Reject takes the chart away, Accept keeps it)
                QVERIFY(rejectAll(back) > 0);
                QCOMPARE(chartsHeld(back), 0);
            }
        }
    }

    // A chart put in with changes tracked is marked the way a picture pasted with changes tracked is: the same kind of change, the same author, in the same place in the text (the page shows the change bar
    // in the margin for both; neither has a color or a line of its own).
    void aTrackedChartIsMarkedTheWayATrackedPastedPictureIs()
    {
        auto drawnAt = [](WriteDoc &doc) {
            for (int at = 0; at < doc.story()->characterCount() - 1; ++at)
                if (isDrawnObjectAt(doc.story(), at)) return at;
            return -1;
        };
        Win source;
        {
            QTextCursor c(source.w.document()->story());
            c.setPosition(5);
            QImage image(40, 30, QImage::Format_RGB32);
            image.fill(Qt::red);
            QVERIFY(insertPictureImage(*source.w.document(), c, image) == PictureResult::Ok);
            c.setPosition(5);
            c.setPosition(6, QTextCursor::KeepAnchor);
            source.w.view()->setCursor(c);
            source.w.view()->copy();
        }
        Win pasted;
        pasted.w.document()->setTrackChanges(true);
        pasted.w.view()->paste();
        Win charted;
        charted.w.document()->setTrackChanges(true);
        QVERIFY(charted.w.view()->insertChartObject(ChartForm::Column));
        const int p = drawnAt(*pasted.w.document()), c = drawnAt(*charted.w.document());
        QVERIFY(p >= 0 && c >= 0);
        const RevisionLook pasteLook = revisionLookAt(pasted.w.document()->story()->findBlock(p), p), chartLook = revisionLookAt(charted.w.document()->story()->findBlock(c), c);
        QCOMPARE(pasteLook.kind, 1);
        QCOMPARE(chartLook.kind, pasteLook.kind);
        QCOMPARE(chartLook.deleted, pasteLook.deleted);
        QCOMPARE(chartLook.author, pasteLook.author);
        const QVector<Revision> a = revisionsIn(pasted.w.document()->story()), b = revisionsIn(charted.w.document()->story());
        QCOMPARE(int(b.size()), int(a.size()));
        QCOMPARE(int(b.first().kind), int(a.first().kind));
        QCOMPARE(b.first().to - b.first().from, a.first().to - a.first().from);
        QCOMPARE(pasted.w.document()->story()->characterAt(a.first().from), QChar(QChar::ObjectReplacementCharacter));
        QTRY_VERIFY(pasted.w.view()->isVisible());
        shotOf(&pasted.w, QStringLiteral("tracked-pasted-picture"));
        shotOf(&charted.w, QStringLiteral("tracked-chart"));
    }

    // With changes not tracked a chart put in is marked as nothing.
    void aChartPutInWithChangesNotTrackedIsNotMarked()
    {
        Win a;
        QVERIFY(a.w.view()->insertChartObject(ChartForm::Column));
        const QByteArray source = a.w.document()->toDocx();
        QCOMPARE(chartsHeld(*a.w.document()), 1);
        QCOMPARE(insertionsAround(source, "c:chart "), 0);
        QVERIFY(!QString::fromLatin1(source).contains(QStringLiteral("<w:ins ")));
        Win b;
        QString problem;
        const jp::ChartFile file = jp::openChartFileBytes(source);
        QVERIFY(file.ok() && b.w.view()->insertChartFromFile(file, 0, &problem));
        QCOMPARE(insertionsAround(b.w.document()->toDocx(), "c:chart "), 0);
    }

    // A title typed past what the chart keeps is told once it is typed; one of exactly the limit says nothing; what the chart keeps after save and open is what was told.
    void aTitleTheChartWouldKeepShorterIsToldWhileItIsTyped()
    {
        Win win;
        QVERIFY(win.w.view()->insertChartObject(ChartForm::Column));
        win.w.act("chart.title")->trigger();
        const int at = win.w.view()->selectedPicture();
        for (const int n : {500, 600}) {
            const QString typed(n, QLatin1Char('t'));
            QTRY_VERIFY(win.w.act("chart.editTitle")->isEnabled());
            withDialog([&] { win.w.act("chart.editTitle")->trigger(); }, QStringLiteral("chartTitleDialog"), [&](QDialog *d) {
                auto *edit = d->findChild<QLineEdit *>(QStringLiteral("chartTitleEdit"));
                auto *note = d->findChild<QLabel *>(QStringLiteral("chartLabelCutNote"));
                QVERIFY(edit && note);
                QVERIFY(note->text().isEmpty());
                edit->setText(typed);
                QCOMPARE(!note->text().isEmpty(), n > 500);
                if (n > 500) QVERIFY2(note->text().contains(QStringLiteral("longer than 500 characters")), qPrintable(note->text()));
            });
            QCOMPARE(chartAt(*win.w.document(), at).title.size(), 500);
            const auto back = openDocx(win.w.document()->toDocx());
            QVERIFY(back);
            QCOMPARE(chartAt(*back, at).title.size(), 500);
        }
    }

    // The title box tells nothing when it opens, even for words that already have a line break; it tells once the person changes them; and its note never moves the buttons or changes the box's size.
    void theTitleBoxSaysNothingAtOpenAndKeepsItsRoomForTheNote()
    {
        QString title = QStringLiteral("first\nsecond");
        withDialog([&] { jp::askChartTitle(nullptr, &title); }, QStringLiteral("chartTitleDialog"), [&](QDialog *d) {
            auto *edit = d->findChild<QLineEdit *>(QStringLiteral("chartTitleEdit"));
            auto *note = d->findChild<QLabel *>(QStringLiteral("chartLabelCutNote"));
            auto *buttons = d->findChild<QDialogButtonBox *>();
            QVERIFY(edit && note && buttons);
            QVERIFY(note->text().isEmpty());
            const QSize size = d->size();
            const int buttonsTop = buttons->geometry().top();
            shotOf(d, QStringLiteral("chart-title-box-before"));
            edit->setText(QString(600, QLatin1Char('t')) + QLatin1Char('\n'));
            QVERIFY(!note->text().isEmpty());
            QVERIFY(note->text().contains(QStringLiteral("line break")));
            QVERIFY(note->text().contains(QStringLiteral("longer than 500 characters")));
            // (the room was there before: the box is the same size, the buttons are where they were, and the words end above them, with no turn of the event loop between)
            QCOMPARE(d->size(), size);
            QCOMPARE(buttons->geometry().top(), buttonsTop);
            const QRect room = note->geometry();
            const int needed = note->heightForWidth(note->width());
            QVERIFY2(room.top() + needed <= buttonsTop, qPrintable(QStringLiteral("%1 + %2 > %3").arg(room.top()).arg(needed).arg(buttonsTop)));
            shotOf(d, QStringLiteral("chart-title-box-both-notes"));
            QCoreApplication::processEvents();
            QCOMPARE(d->size(), size);
            QCOMPARE(buttons->geometry().top(), buttonsTop);
            edit->setText(QStringLiteral("short"));
            QVERIFY(note->text().isEmpty());
            QCOMPARE(buttons->geometry().top(), buttonsTop);
        });
    }

    // The grid of a chart's numbers tells the names and words it would keep shorter or on one line while they are typed.
    void theChartDataGridTellsTheLabelsItWouldCut()
    {
        office::sheet::ChartData data = office::sheet::sampleChartData();
        withDialog([&] {
            QString notice;
            jp::askChartData(nullptr, &data, &notice);
        }, QStringLiteral("chartDataDialog"), [&](QDialog *d) {
            auto *table = d->findChild<QTableWidget *>(QStringLiteral("chartDataTable"));
            auto *note = d->findChild<QLabel *>(QStringLiteral("chartLabelCutNote"));
            QStringList names;
            for (const QObject *o : d->findChildren<QObject *>()) names << QString::fromLatin1(o->metaObject()->className()) + QLatin1Char(':') + o->objectName();
            QVERIFY2(table && note, qPrintable(names.join(QLatin1Char(' '))));
            QVERIFY(!note->isVisibleTo(d));
            table->item(0, 1)->setText(QString(256, QLatin1Char('n')));
            QVERIFY(!note->isVisibleTo(d));
            table->item(0, 1)->setText(QString(257, QLatin1Char('n')));
            QVERIFY(note->isVisibleTo(d));
            QVERIFY2(note->text().contains(QStringLiteral("longer than 256 characters")), qPrintable(note->text()));
            table->item(1, 0)->setText(QStringLiteral("a\nb"));
            QVERIFY(note->isVisibleTo(d));
            table->item(0, 1)->setText(QStringLiteral("short"));
            table->item(1, 0)->setText(QStringLiteral("short"));
            QVERIFY(!note->isVisibleTo(d));
        });
    }

    // A chart pasted in a table cell, a header, and a footnote comes whole (its parts are the document's, not the story's), and the file after save and open holds the parts with their own content types.
    void aChartPastedInACellAHeaderAndAFootnoteIsWhole()
    {
        Win a;
        QVERIFY(putKind(*a.w.document(), QStringLiteral("chart")));
        copyTheChart(a.w);
        const Clip clip = clipOfTheChart(a.w);
        QCOMPARE(int(clip.links.size()), 1);
        for (const char *where : {"cell", "header", "footnote"}) {
            Win b;
            WriteDoc &db = *b.w.document();
            QTextCursor c(db.story());
            c.setPosition(5);
            QTextDocument *story = db.story();
            if (QByteArray(where) == "cell") {
                QVERIFY(insertTable(db, c, NewTable()));
                story = db.story();
                for (QTextBlock blk = story->begin(); blk.isValid(); blk = blk.next())
                    if (inTable(blk)) {
                        c.setPosition(blk.position());
                        break;
                    }
            } else if (QByteArray(where) == "header") {
                QVERIFY(db.createHeaderFooter(0, false, 0));
                story = db.editableHeaderFooter(0, false, 0);
                QVERIFY(story);
                c = QTextCursor(story);
            } else {
                story = insertFootnote(db, c);
                QVERIFY(story);
                c = QTextCursor(story);
                c.movePosition(QTextCursor::End);
            }
            QVERIFY(pasteClip(db, c, clip));
            const QByteArray saved = db.toDocx();
            QCOMPARE(damageIn(saved), QStringList());
            office::Package p;
            QVERIFY(p.read(saved));
            int charts = 0, books = 0;
            for (const QString &name : p.partNames()) {
                if (name.startsWith(QLatin1String("/word/charts/")) && name.endsWith(QLatin1String(".xml"))) {
                    ++charts;
                    QCOMPARE(p.contentType(name), QStringLiteral("application/vnd.openxmlformats-officedocument.drawingml.chart+xml"));
                }
                if (name.startsWith(QLatin1String("/word/embeddings/"))) {
                    ++books;
                    QCOMPARE(p.contentType(name), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet"));
                }
            }
            QCOMPARE(charts, 1);
            QCOMPARE(books, 1);
            // (the chart is in the part of the story it was put in)
            bool inPart = false;
            const QString prefix = QByteArray(where) == "cell" ? QStringLiteral("/word/document.xml") : QByteArray(where) == "header" ? QStringLiteral("/word/header") : QStringLiteral("/word/footnotes.xml");
            for (const QString &name : p.partNames())
                if (name.startsWith(prefix) && p.part(name).contains("c:chart ")) inPart = true;
            QVERIFY2(inPart, where);
        }
        QApplication::clipboard()->clear();
    }

    // An object that does not fit the document (a test sets the limit to one object) is not pasted, the paste is refused whole with the sentence, and the Spike keeps what it held.
    void anObjectThatDoesNotFitTheDocumentIsRefusedInWords()
    {
        QTemporaryDir dir;
        const QString book = saved(dir, QStringLiteral("book.xlsx"), objects::rangePackage(gridOf({"Name", "Total", "North", "12"}, 2)));
        Win a, b;
        QVERIFY(a.w.insertObjectFrom(objects::Source::Range, book, QStringLiteral("A1:B2")));
        QVERIFY(b.w.insertObjectFrom(objects::Source::Range, book, QStringLiteral("A1:B2")));
        const QStringList held = heldKinds(*b.w.document());
        QCOMPARE(held.size(), 1);
        const QString plainBefore = b.w.document()->story()->toPlainText();
        QStringList told;
        QObject::connect(b.w.view(), &PageView::notice, [&](const QString &text) { told << text; });
        const ObjectLimitLowered lowered(1);
        const QStringList now = copyAcrossWindows(QStringLiteral("object"), a.w, b.w);
        QCOMPARE(now, held);
        QCOMPARE(told.size(), 1);
        QVERIFY2(told[0].contains(QLatin1String("Nothing is pasted")), qPrintable(told.join(QLatin1Char('|'))));
        QCOMPARE(b.w.document()->story()->toPlainText(), plainBefore);
        QApplication::clipboard()->clear();
    }

    // A chart cut to the Spike counts at its bytes (its workbook too) against the Spike's byte limit: a cut that would pass the limit is refused, in words, and the chart stays where it was.
    void aChartCutToTheSpikeIsCountedByItsBytes()
    {
        Win a;
        QVERIFY(putKind(*a.w.document(), QStringLiteral("chart")));
        copyTheChart(a.w);
        const Clip clip = clipOfTheChart(a.w);
        const qint64 kept = clip.links.first().chart.bytes();   // (the chart's own bytes, not the count the Spike makes of them)
        QCOMPARE(int(clip.links.size()), 1);
        QVERIFY(kept > 1000);
        PageView::emptySpike();
        const auto restore = qScopeGuard([] { PageView::emptySpike(); PageView::setSpikeByteLimit(64 * 1024 * 1024); });
        PageView::setSpikeByteLimit(kept / 2);
        QStringList told;
        QObject::connect(a.w.view(), &PageView::notice, [&](const QString &text) { told << text; });
        a.w.view()->cutToSpike();
        QCOMPARE(PageView::spikeCount(), 0);
        QCOMPARE(told.size(), 1);
        QVERIFY(told[0].contains(QLatin1String("The Spike is full")));
        QCOMPARE(heldKinds(*a.w.document()).size(), 1);
        // (with room for it, it is cut)
        PageView::setSpikeByteLimit(kept * 2);
        a.w.view()->cutToSpike();
        QCOMPARE(PageView::spikeCount(), 1);
        QCOMPARE(heldKinds(*a.w.document()).size(), 0);
    }

    // The Spike pasted into a document that has no room for its chart pastes nothing, tells the person once, and keeps the Spike; the same paste into a document with room brings the chart whole.
    void theSpikePastedWhereTheChartDoesNotFitIsRefusedAndKept()
    {
        Win a, b;
        QVERIFY(putKind(*a.w.document(), QStringLiteral("chart")));
        QVERIFY(putKind(*b.w.document(), QStringLiteral("chart")));
        PageView::emptySpike();
        const auto restore = qScopeGuard([] { PageView::emptySpike(); });
        copyTheChart(a.w);
        a.w.view()->cutToSpike();
        QCOMPARE(PageView::spikeCount(), 1);
        const QString plainBefore = b.w.document()->story()->toPlainText();
        QStringList told;
        QObject::connect(b.w.view(), &PageView::notice, [&](const QString &text) { told << text; });
        {
            const LimitsLowered lowered(1);
            caretAtEnd(b.w);
            b.w.view()->pasteSpike();
            QCOMPARE(told.size(), 1);
            QVERIFY(told[0].contains(QLatin1String("Nothing is pasted")));
            QCOMPARE(PageView::spikeCount(), 1);
            QCOMPARE(b.w.document()->story()->toPlainText(), plainBefore);
            QCOMPARE(heldKinds(*b.w.document()).size(), 1);
        }
        told.clear();
        caretAtEnd(b.w);
        b.w.view()->pasteSpike();
        QVERIFY(told.isEmpty());
        QCOMPARE(heldKinds(*b.w.document()).size(), 2);
        QCOMPARE(PageView::spikeCount(), 0);
    }

    // A chart copied in one window and pasted after that window is closed arrives whole, with the second window open at the time or opened later (when the last document closes the store of kept bytes the
    // copy's formats refer to is emptied, unless a copy still holds it): the copy owns its bytes.
    void aChartCopiedInAWindowThatIsClosedStillPastes_data()
    {
        QTest::addColumn<bool>("otherOpenFirst");
        QTest::newRow("another window was open") << true;
        QTest::newRow("the last window was closed") << false;
    }
    void aChartCopiedInAWindowThatIsClosedStillPastes()
    {
        QFETCH(bool, otherOpenFirst);
        std::unique_ptr<Win> b;
        if (otherOpenFirst) b = std::make_unique<Win>();
        const quint64 generationOpen = byteStoreGeneration();
        {
            Win a;
            QVERIFY(putKind(*a.w.document(), QStringLiteral("chart")));
            copyTheChart(a.w);
        }
        // (The difference: with no other window the last document closing is what changed the store before.)
        qInfo().noquote() << "CLOSED store generation before" << generationOpen << "after the source closed" << byteStoreGeneration() << (otherOpenFirst ? "(another window open)" : "(none open)");
        QCOMPARE(byteStoreGeneration(), generationOpen);
        if (!b) b = std::make_unique<Win>();
        caretAtEnd(b->w);
        QStringList told;
        QObject::connect(b->w.view(), &PageView::notice, [&](const QString &text) { told << text; });
        b->w.view()->paste();
        QCOMPARE(heldKinds(*b->w.document()).size(), 1);
        QVERIFY(told.isEmpty());
        QApplication::clipboard()->clear();
    }

    // Charts copied again and again are kept by the history within its one total: the bytes of a chart's workbook count, the oldest copies let go of theirs (and stay in the list), and what one of them
    // pastes is refused in words, not lost without a word.
    void theClipboardHistoryHoldsChartBytesWithinItsTotal()
    {
        const QVariant collecting = QSettings().value(QStringLiteral("clipboard/collectWhenClosed"));
        const auto restore = qScopeGuard([collecting] {
            if (collecting.isValid()) QSettings().setValue(QStringLiteral("clipboard/collectWhenClosed"), collecting);
            else QSettings().remove(QStringLiteral("clipboard/collectWhenClosed"));
        });
        delete ClipboardHistory::instance();
        ClipboardHistory *h = ClipboardHistory::instance();
        h->setCollectWhenClosed(false);
        h->addOpenPane(1);
        h->setOwnerCheckForTest([] { return true; });
        const auto end = qScopeGuard([h] { delete h; QApplication::clipboard()->clear(); });
        Win a, b;
        QVERIFY(putKind(*a.w.document(), QStringLiteral("chart")));
        // A workbook of 3 MB: 24 copies of it are more than the history keeps in all.
        WriteDoc &da = *a.w.document();
        const QString part = chartPartOf(da);
        const QVector<office::Relationship> rels = da.relationshipsOfPart(part);
        QVERIFY(!rels.isEmpty());
        QString bookType;
        QByteArray book = da.partData(rels.first().target, &bookType);
        book.append(QByteArray(3 << 20, 'x'));
        da.putPackagePart(rels.first().target, bookType, book);
        const int copies = ClipboardHistory::kMostItems;
        int prefix = 0;
        for (int i = 0; i < copies; ++i) {
            QTextCursor c(da.story());
            c.setPosition(0);
            c.insertText(QStringLiteral("%1 ").arg(i));
            prefix += QStringLiteral("%1 ").arg(i).size();
            copyTheChart(a.w, 0, prefix + 6);
            QTRY_COMPARE(h->items().size(), i + 1);
        }
        QVERIFY(h->totalBytes() <= ClipboardHistory::kMostTotalBytes);
        qint64 held = 0;
        int whole = 0;
        for (const ClipboardHistory::Item &it : h->items()) {
            held += it.bytes;
            whole += it.ownBytes > 0 ? 1 : 0;
        }
        QCOMPARE(held, h->totalBytes());
        QVERIFY(whole > 0 && whole < copies);
        qInfo().noquote() << "HISTORY copies" << h->items().size() << "total" << h->totalBytes() << "keeping bytes" << whole;
        QCOMPARE(h->items().first().ownBytes > 3 << 20, true);
        const ClipboardHistory::Item oldest = h->items().last();
        QCOMPARE(oldest.ownBytes, qint64(0));
        QVERIFY(h->putOnClipboard(oldest.id));
        QStringList told;
        QObject::connect(b.w.view(), &PageView::notice, [&](const QString &text) { told << text; });
        caretAtEnd(b.w);
        b.w.view()->paste();
        QCOMPARE(heldKinds(*b.w.document()), QStringList());
        QCOMPARE(told.size(), 1);
        QVERIFY2(told[0].contains(QLatin1String("clipboard history")), qPrintable(told.join(QLatin1Char('|'))));
    }

    // An object of another program (a range of a workbook) copied in one window comes into another window's document with its package.
    void anObjectCopiedInOneWindowArrivesInAnother()
    {
        QTemporaryDir dir;
        const QString book = saved(dir, QStringLiteral("book.xlsx"), objects::rangePackage(gridOf({"Name", "Total", "North", "12"}, 2)));
        Win a, b;
        QVERIFY(a.w.insertObjectFrom(objects::Source::Range, book, QStringLiteral("A1:B2")));
        const QStringList had = heldKinds(*a.w.document());
        QCOMPARE(had.size(), 1);
        QVERIFY(had[0].startsWith(QLatin1String("object:")));
        const QStringList now = copyAcrossWindows(QStringLiteral("object"), a.w, b.w);
        qInfo().noquote() << "INVENTORY object source" << had.join(QLatin1Char(' ')) << "second" << now.join(QLatin1Char(' '));
        QCOMPARE(now, had);
        // (saved from the second window and opened again: the package is there)
        const QString second = dir.filePath(QStringLiteral("b.docx"));
        QVERIFY(b.w.saveTo(second, true));
        WriteWindow again;
        QVERIFY(again.openFile(second));
        QCOMPARE(heldKinds(*again.document()), had);
        QApplication::clipboard()->clear();
    }

    void aRangeFromAFileIsPutInWithItsPicture()
    {
        QTemporaryDir dir;
        const QString book = saved(dir, QStringLiteral("book.xlsx"), objects::rangePackage(gridOf({"Name", "Total", "North", "12", "South", "30"}, 2)));
        Win win;
        QVERIFY(win.w.insertObjectFrom(objects::Source::Range, book, QStringLiteral("A1:B3")));
        QCOMPARE(win.objectsNow().size(), 1);
        const auto object = objectAt(*win.w.document(), win.objectsNow().first());
        QVERIFY(object);
        QVERIFY(object->isOurs);
        QCOMPARE(object->kind(), ole::Kind::Sheet);
        QCOMPARE(objects::kindWords(*object), QStringLiteral("Spreadsheet range"));
        QVERIFY(QImage::fromData(object->previewPng, "PNG").width() > 0);
        // (A range that is not one is said, and nothing is put in.)
        QVERIFY(!win.w.insertObjectFrom(objects::Source::Range, book, QStringLiteral("not a range")));
        QVERIFY(win.w.statusBar()->currentMessage().contains(QStringLiteral("range")));
        QCOMPARE(win.objectsNow().size(), 1);
    }

    void theObjectSurvivesSaveAndReopen()
    {
        QTemporaryDir dir;
        const QString book = saved(dir, QStringLiteral("book.xlsx"), withChart(objects::rangePackage(gridOf({"a", "1", "b", "2"}, 2))));
        Win win;
        QVERIFY(win.w.insertObjectFrom(objects::Source::Chart, book, QString()));
        const auto before = objectAt(*win.w.document(), win.objectsNow().first());
        QVERIFY(before);
        QCOMPARE(objects::kindWords(*before), QStringLiteral("Chart"));
        const QByteArray file = win.w.document()->toDocx();
        QVERIFY(!file.isEmpty());
        auto again = openDocx(file);
        QVERIFY(again);
        Win other;
        other.w.setDocument(std::move(again), QString());
        QCOMPARE(other.objectsNow(), win.objectsNow());
        const auto after = objectAt(*other.w.document(), other.objectsNow().first());
        QVERIFY(after);
        QVERIFY(after->isOurs);
        QCOMPARE(after->partBytes, before->partBytes);
        QCOMPARE(after->previewPng, before->previewPng);
    }

    void openingInTheOwnProgramAndASaveIsOneStep()
    {
        QTemporaryDir dir, temp;
        const QString book = saved(dir, QStringLiteral("book.xlsx"), objects::rangePackage(gridOf({"Name", "Total", "North", "12"}, 2)));
        Win win;
        EmbeddedEdit *ed = win.w.objectEditor();
        ed->setTempRoot(temp.path());
        ed->setPollInterval(600000);
        QStringList opened;
        ed->setOpener([&](const QString &path, ole::Kind) {
            opened << path;
            return true;
        });
        QVERIFY(win.w.insertObjectFrom(objects::Source::Range, book, QStringLiteral("A1:B2")));
        win.w.view()->refresh();
        const int at = win.objectsNow().first();
        const auto old = objectAt(*win.w.document(), at);
        QVERIFY(old);
        // (a double click edits a worksheet in place now; the program that made the object is the command the Objects list's Open runs)
        QVERIFY(win.w.editObjectAt(at));
        QTRY_COMPARE(opened.size(), 1);
        // The other program saves: new bytes, and the picture is drawn again.
        QSignalSpy saves(ed, &EmbeddedEdit::objectSaved);
        const QByteArray changed = objects::rangePackage(gridOf({"Name", "Total", "North", "99", "West", "5"}, 2));
        {
            QFile f(opened.first());
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write(changed);
        }
        QTRY_VERIFY((ed->pollNow(), saves.count() >= 1));
        const auto now = objectAt(*win.w.document(), win.objectsNow().first());
        QVERIFY(now);
        QCOMPARE(now->partBytes, changed);
        QVERIFY(now->previewPng != old->previewPng);
        // One step undoes it.
        win.w.view()->undo();
        const auto undone = objectAt(*win.w.document(), win.objectsNow().first());
        QVERIFY(undone);
        QCOMPARE(undone->partBytes, old->partBytes);
        QCOMPARE(undone->previewPng, old->previewPng);
    }

    void aPastedCopyIsItsOwnObjectAndItsEditGoesToIt()
    {
        QTemporaryDir dir, temp;
        const QString book = saved(dir, QStringLiteral("book.xlsx"), objects::rangePackage(gridOf({"Name", "Total", "North", "12"}, 2)));
        Win win;
        EmbeddedEdit *ed = win.w.objectEditor();
        ed->setTempRoot(temp.path());
        ed->setPollInterval(600000);
        QStringList opened;
        ed->setOpener([&](const QString &path, ole::Kind) {
            opened << path;
            return true;
        });
        QVERIFY(win.w.insertObjectFrom(objects::Source::Range, book, QStringLiteral("A1:B2")));
        const int firstAt = win.objectsNow().first();
        const auto old = objectAt(*win.w.document(), firstAt);
        QVERIFY(old);
        QTextCursor pick(win.w.document()->story());
        pick.setPosition(firstAt);
        pick.setPosition(firstAt + 1, QTextCursor::KeepAnchor);
        win.w.view()->setCursor(pick);
        win.w.view()->copy();
        QTextCursor c(win.w.document()->story());
        c.setPosition(win.w.document()->story()->characterCount() - 1);
        win.w.view()->setCursor(c);
        win.w.view()->paste();
        const QVector<int> now = win.objectsNow();
        QCOMPARE(now.size(), 2);
        const auto a = objectAt(*win.w.document(), now[0]);
        const auto b = objectAt(*win.w.document(), now[1]);
        QVERIFY(a && b);
        QCOMPARE(a->origin, b->origin);   // (a copy starts with the package of the one it was copied from)
        QVERIFY(win.w.editObjectAt(now[1]));
        QVERIFY(objectAt(*win.w.document(), now[1])->origin != objectAt(*win.w.document(), now[0])->origin);   // (the one edited has a package of its own)
        QSignalSpy saves(ed, &EmbeddedEdit::objectSaved);
        const QByteArray changed = objects::rangePackage(gridOf({"Name", "Total", "North", "99", "West", "5"}, 2));
        {
            QFile f(opened.first());
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write(changed);
        }
        QTRY_VERIFY((ed->pollNow(), saves.count() >= 1));
        QCOMPARE(objectAt(*win.w.document(), now[1])->partBytes, changed);
        QCOMPARE(objectAt(*win.w.document(), now[0])->partBytes, old->partBytes);
    }

    void aMissingProgramIsSaidInTheStatusBar()
    {
        QTemporaryDir dir, temp;
        const QString book = saved(dir, QStringLiteral("book.xlsx"), objects::rangePackage(gridOf({"a", "1"}, 2)));
        Win win;
        win.w.objectEditor()->setTempRoot(temp.path());
        win.w.objectEditor()->setOpener([](const QString &, ole::Kind) { return false; });
        QVERIFY(win.w.insertObjectFrom(objects::Source::Range, book, QString()));
        QVERIFY(!win.w.editObjectAt(win.objectsNow().first()));
        QVERIFY(win.w.statusBar()->currentMessage().contains(QStringLiteral("can't be opened")));
        QCOMPARE(win.w.objectEditor()->openCount(), 0);
    }

    void pasteSpecialAsObjectPutsAnObjectIn()
    {
        const auto object = objects::rangeObject(gridOf({"x", "1", "y", "2"}, 2));
        QVERIFY(object);
        Win win;
        auto *mime = new QMimeData;
        mime->setText(QStringLiteral("plain words"));
        QApplication::clipboard()->setMimeData(objects::withObject(mime, [object] { return object; }));
        QTRY_VERIFY(win.w.act(QStringLiteral("edit.pasteObject"))->isEnabled());
        // Plain paste stays as it was: the words.
        win.w.act(QStringLiteral("edit.paste"))->trigger();
        QVERIFY(win.w.document()->story()->toPlainText().contains(QStringLiteral("plain words")));
        QCOMPARE(win.objectsNow().size(), 0);
        win.w.act(QStringLiteral("edit.pasteObject"))->trigger();
        QCOMPARE(win.objectsNow().size(), 1);
        const auto put = objectAt(*win.w.document(), win.objectsNow().first());
        QVERIFY(put && put->isOurs);
        QCOMPARE(put->partBytes, object->partBytes);
    }

    void copyingInWriteOffersNoObject()
    {
        Win win;
        QTextCursor c(win.w.document()->story());
        c.setPosition(0);
        c.setPosition(5, QTextCursor::KeepAnchor);
        win.w.view()->setCursor(c);
        QApplication::clipboard()->clear();
        win.w.view()->copy();
        QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("Hello"));
        // (A page of the document is put in as an object from Insert > Object, with a choice of file and page, not offered on every copy.)
        QVERIFY(!objects::hasObject(QApplication::clipboard()->mimeData()));
    }

    void aPageOfADocumentIsPutInFromTheInsertMenu()
    {
        QTemporaryDir dir;
        const QString page = saved(dir, QStringLiteral("page.docx"), docxOf({QStringLiteral("First page words")}));
        Win win;
        objects::Source asked = objects::Source::Range;
        win.w.setObjectSourceAsker([&](objects::Source source, bool, objects::SourceChoice *choice) {
            asked = source;
            choice->path = page;
            choice->detail = QStringLiteral("1");
            return true;
        });
        QVERIFY(win.w.act(QStringLiteral("insert.object.page"))->isEnabled());
        win.w.act(QStringLiteral("insert.object.page"))->trigger();
        QCOMPARE(asked, objects::Source::Page);
        QCOMPARE(win.objectsNow().size(), 1);
        const auto put = objectAt(*win.w.document(), win.objectsNow().first());
        QVERIFY(put);
        QCOMPARE(objects::kindWords(*put), QStringLiteral("Document page"));
    }

    void theListShowsWordsAndConvertLeavesAPictureWithNoPart()
    {
        QTemporaryDir dir;
        const QString book = saved(dir, QStringLiteral("book.xlsx"), objects::rangePackage(gridOf({"a", "1", "b", "2"}, 2)));
        const QString chart = saved(dir, QStringLiteral("chart.xlsx"), withChart(objects::rangePackage(gridOf({"a", "1"}, 2))));
        Win win;
        QVERIFY(win.w.insertObjectFrom(objects::Source::Range, book, QString()));
        QVERIFY(win.w.insertObjectFrom(objects::Source::Chart, chart, QString()));
        QCOMPARE(win.objectsNow().size(), 2);
        QVERIFY(partsNamed(win.w.document()->toDocx(), QStringLiteral("embeddings")) >= 2);
        withDialog([&] { win.w.showObjects(); }, QStringLiteral("objectListDialog"), [&](QDialog *d) {
            auto *list = qobject_cast<objects::ObjectListDialog *>(d);
            QVERIFY(list);
            shotOf(d, QStringLiteral("write-objects-list"));
            QCOMPARE(list->rowCount(), 2);
            QSet<QString> kinds{list->textAt(0, 1), list->textAt(1, 1)};
            QCOMPARE(kinds, (QSet<QString>{QStringLiteral("Spreadsheet range"), QStringLiteral("Chart")}));
            for (int i = 0; i < 2; ++i) {
                QVERIFY(!list->textAt(i, 2).isEmpty());
                QVERIFY(!list->textAt(i, 1).contains(QStringLiteral(".")));   // (no program ID)
            }
            list->select(0);
            d->findChild<QPushButton *>(QStringLiteral("objectConvert"))->click();
            QCOMPARE(list->rowCount(), 1);
        });
        QCOMPARE(win.objectsNow().size(), 1);
        const QByteArray file = win.w.document()->toDocx();
        QCOMPARE(partsNamed(file, QStringLiteral("embeddings")), 1);
        // One picture is where the object was (the other object is still an object).
        int pictures = 0;
        for (int i = 0; i < win.w.document()->story()->characterCount(); ++i)
            if (isPictureAt(win.w.document()->story(), i) && !objectAt(*win.w.document(), i)) ++pictures;
        QCOMPARE(pictures, 1);
        // (Delete takes the other one out, with its part.)
        withDialog([&] { win.w.showObjects(); }, QStringLiteral("objectListDialog"), [&](QDialog *d) {
            d->findChild<QPushButton *>(QStringLiteral("objectDelete"))->click();
            QCOMPARE(qobject_cast<objects::ObjectListDialog *>(d)->rowCount(), 0);
        });
        QCOMPARE(partsNamed(win.w.document()->toDocx(), QStringLiteral("embeddings")), 0);
    }

    // ---- a worksheet is edited in place in the text (a double click)

    // A window with one worksheet object in its text, drawn; where it is in the window.
    int windowWithSheet(Win &win, const QTemporaryDir &dir, QRectF *rect)
    {
        const QString book = saved(dir, QStringLiteral("book.xlsx"), objects::rangePackage(gridOf({"Name", "Total", "North", "12"}, 2)));
        if (!win.w.insertObjectFrom(objects::Source::Range, book, QStringLiteral("A1:B2"))) return -1;
        win.w.view()->refresh();
        const int at = win.objectsNow().first();
        if (!win.w.view()->objectRect(at, rect)) return -1;
        return at;
    }

    void doubleClick(Win &win, const QRectF &r)
    {
        QTest::mouseDClick(win.w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, r.center().toPoint());
        if (QGuiApplication::mouseButtons() & Qt::LeftButton) QTest::mouseRelease(win.w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, r.center().toPoint());
    }

    // ---- the window's ribbon while a worksheet is edited in place (Dec 5): the worksheet's tabs in place of its own, and its own back when the visit ends

    PageSheetEdit *beginVisit(Win &win, const QRectF &r)
    {
        doubleClick(win, r);
        return win.w.sheetEdit();
    }

    void theWorksheetsTabsShowWhileTheVisitIsOpen()
    {
        QTemporaryDir dir;
        Win win;
        QRectF r;
        QVERIFY(windowWithSheet(win, dir, &r) >= 0);
        PageSheetEdit *visit = beginVisit(win, r);
        sheetvisittabs::checkSwap(win.w.ribbon(), visit);
        sheetvisittabs::checkCommandsWork(win.w.ribbon(), visit);
        sheetvisittabs::checkKeys(visit);
    }

    void everyEndOfAVisitGivesTheTabsBackAsTheyWere()
    {
        QTemporaryDir dir;
        Win win;
        QRectF r;
        QVERIFY(windowWithSheet(win, dir, &r) >= 0);
        sheetvisittabs::checkEveryEndGivesTheTabsBack(
            win.w.ribbon(), [&]() -> PageSheetEdit * { return beginVisit(win, r); },
            [&] { QTest::mouseClick(win.w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(2, 2)); });
    }

    void theProgramsContextTabsWaitBehindTheWorksheetsTabs()
    {
        QTemporaryDir dir;
        Win win;
        QRectF r;
        QVERIFY(windowWithSheet(win, dir, &r) >= 0);
        sheetvisittabs::checkWhatTheProgramAsksForWaits(win.w.ribbon(), [&]() -> PageSheetEdit * { return beginVisit(win, r); });
    }

    void manyVisitsLeaveNothingBehind()
    {
        QTemporaryDir dir;
        Win win;
        QRectF r;
        QVERIFY(windowWithSheet(win, dir, &r) >= 0);
        sheetvisittabs::checkNothingLeaks(&win.w, win.w.ribbon(), [&]() -> PageSheetEdit * { return beginVisit(win, r); });
    }

    // ---- after the first review of the tabs (Dec 5)

    void noTextOfTheWorksheetsTabsIsNew()
    {
        QTemporaryDir dir;
        Win win;
        QRectF r;
        QVERIFY(windowWithSheet(win, dir, &r) >= 0);
        sheetvisittabs::checkNoNewTexts(QStringLiteral(JW_SOURCE_DIR "/translations/jeffoffice.ts"), win.w.ribbon(), [&]() -> PageSheetEdit * { return beginVisit(win, r); });
    }

    void everyShortcutOfTheWindowIsTheSheetsOrEndsTheVisitFirst()
    {
        QTemporaryDir dir;
        Win win;
        QRectF r;
        QVERIFY(windowWithSheet(win, dir, &r) >= 0);
        int toTheSheet = 0;
        QStringList ends, windows;
        sheetvisittabs::checkEveryWindowShortcut(
            &win.w, [&]() -> PageSheetEdit * { return beginVisit(win, r); },
            [&] { return QStringLiteral("%1;%2;%3").arg(win.w.isModified()).arg(qHash(win.w.document()->toDocx())).arg(win.objectsNow().size()); }, &toTheSheet, &ends, &windows);
        QVERIFY(toTheSheet > 30);
        QVERIFY2(ends.contains(QStringLiteral("F12")), "Save As (F12) ends the visit first");
    }

    void theClipboardButtonsOfTheWindowAreOffWhileTheVisitIsOpen()
    {
        QTemporaryDir dir;
        Win win;
        QRectF r;
        QVERIFY(windowWithSheet(win, dir, &r) >= 0);
        sheetvisittabs::checkClipboardButtonsAreOff(
            &win.w, win.w.ribbon(), [&]() -> PageSheetEdit * { return beginVisit(win, r); },
            [&] { return QStringLiteral("%1;%2;%3").arg(win.w.isModified()).arg(qHash(win.w.document()->toDocx())).arg(win.objectsNow().size()); });
    }

    void theWorksheetsTabsCutNothingShortAtTheNarrowestWindow()
    {
        QTemporaryDir dir;
        Win win;
        QRectF r;
        QVERIFY(windowWithSheet(win, dir, &r) >= 0);
        sheetvisittabs::checkNothingIsCutShortAtTheNarrowest(&win.w, win.w.ribbon(), [&]() -> PageSheetEdit * { return beginVisit(win, r); }, 320);
    }

    void tenFormatCommandsWorkThroughTheirButtonsOnAWorkbookThatKeepsFormats()
    {
        QTemporaryDir dir;
        Win win;
        QRectF r;
        const int at = windowWithSheet(win, dir, &r);
        QVERIFY(at >= 0);
        auto styled = objectAt(*win.w.document(), at);
        *styled = pagesheet::withStyles(*styled);
        QVERIFY(win.w.view()->replaceObject(at, *styled));
        win.w.view()->refresh();
        QVERIFY(win.w.view()->objectRect(at, &r));
        sheetvisittabs::checkFormatButtonsWork(win.w.ribbon(), beginVisit(win, r), [&] { return int(qHash(win.w.document()->toDocx())); });
    }

    void aFormatRefusalIsToldInTheStatusBar()
    {
        QTemporaryDir dir;
        Win win;
        QRectF r;
        QVERIFY(windowWithSheet(win, dir, &r) >= 0);
        sheetvisittabs::checkRefusalShowsInTheStatusBar(win.w.ribbon(), beginVisit(win, r), win.w.statusBar(), pagesheet::shotDir().isEmpty() ? QString() : QStringLiteral("write-refusal"));
    }

    void picturesOfTheWorksheetsTabs()
    {
        if (pagesheet::shotDir().isEmpty()) QSKIP("PAGESHEET_SHOT_DIR is not set");
        QTemporaryDir dir;
        Win win;
        QRectF r;
        QVERIFY(windowWithSheet(win, dir, &r) >= 0);
        PageSheetEdit *visit = beginVisit(win, r);
        QVERIFY(visit && visit->isOpen());
        QVERIFY(pagesheet::shoot(&win.w, QStringLiteral("write-tabs-wide")));
        const QSize wide = win.w.size();
        win.w.resize(320, wide.height());
        QCoreApplication::processEvents();
        QVERIFY(pagesheet::shoot(&win.w, QStringLiteral("write-tabs-min")));
        win.w.resize(wide);
        if (win.w.sheetEdit()) win.w.sheetEdit()->end();
    }

    void theCollapsedStateAChangeDuringAVisitIsKept()
    {
        QTemporaryDir dir;
        Win win;
        QRectF r;
        QVERIFY(windowWithSheet(win, dir, &r) >= 0);
        sheetvisittabs::checkCollapsedStateIsKept(win.w.ribbon(), [&]() -> PageSheetEdit * { return beginVisit(win, r); });
    }

    void aDoubleClickEditsTheWorksheetInPlaceAsOneStep()
    {
        QTemporaryDir dir;
        Win win;
        QRectF r;
        const int at = windowWithSheet(win, dir, &r);
        QVERIFY(at >= 0);
        const auto old = objectAt(*win.w.document(), at);
        QVERIFY(old);
        doubleClick(win, r);
        PageSheetEdit *visit = win.w.sheetEdit();
        QVERIFY(visit && visit->isOpen());
        QCOMPARE(visit->gridRect(), r.toRect());   // (the grid's cell area is the object's frame)
        pagesheet::work(visit);
        QCOMPARE(pagesheet::shown(visit->pane(), QStringLiteral("B2")), QStringLiteral("42"));
        const auto during = objectAt(*win.w.document(), at);
        QCOMPARE(during->partBytes, old->partBytes);   // (the document has nothing of it until the visit ends)
        pagesheet::leaveWithEsc(visit);
        QVERIFY(!visit->isOpen());
        const auto now = objectAt(*win.w.document(), at);
        QVERIFY(now && now->isOurs);
        QVERIFY(now->partBytes != old->partBytes);
        QVERIFY(now->previewPng != old->previewPng);
        QVERIFY(win.w.isModified());
        // one Undo takes back the bytes and the picture together
        win.w.view()->undo();
        const auto undone = objectAt(*win.w.document(), at);
        QVERIFY(undone);
        QCOMPARE(undone->partBytes, old->partBytes);
        QCOMPARE(undone->previewPng, old->previewPng);
        win.w.view()->redo();
        const auto again = objectAt(*win.w.document(), at);
        QVERIFY(again);
        QCOMPARE(again->partBytes, now->partBytes);
        QCOMPARE(again->previewPng, now->previewPng);
    }

    void aVisitWithNoChangeLeavesTheDocumentAlone()
    {
        QTemporaryDir dir;
        Win win;
        QRectF r;
        const int at = windowWithSheet(win, dir, &r);
        QVERIFY(at >= 0);
        const QByteArray before = win.w.document()->toDocx();
        const bool modified = win.w.isModified();
        doubleClick(win, r);
        QVERIFY(win.w.sheetEdit()->isOpen());
        pagesheet::work(win.w.sheetEdit());
        pagesheet::pressUndo(win.w.sheetEdit()->pane()->view());
        pagesheet::pressUndo(win.w.sheetEdit()->pane()->view());
        QVERIFY(!win.w.sheetEdit()->changed());
        win.w.sheetEdit()->end();
        QVERIFY(!win.w.sheetEdit()->isOpen());
        QCOMPARE(win.w.isModified(), modified);
        QCOMPARE(win.w.document()->toDocx(), before);
    }

    void aClickOutsideAndFocusLeavingEndTheVisitKeepingTheWork()
    {
        QTemporaryDir dir;
        Win win;
        QRectF r;
        const int at = windowWithSheet(win, dir, &r);
        QVERIFY(at >= 0);
        const auto old = objectAt(*win.w.document(), at);
        doubleClick(win, r);
        pagesheet::work(win.w.sheetEdit());
        QTest::mouseClick(win.w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(5, 5));
        QVERIFY(!win.w.sheetEdit()->isOpen());
        QVERIFY(sheetvisittabs::tabsAreBack(win.w.ribbon()));
        QVERIFY(objectAt(*win.w.document(), at)->partBytes != old->partBytes);
        win.w.view()->undo();
        doubleClick(win, r);
        QVERIFY(win.w.sheetEdit()->isOpen());
        pagesheet::work(win.w.sheetEdit());
        win.w.view()->setFocus(Qt::OtherFocusReason);
        QTRY_VERIFY(!win.w.sheetEdit()->isOpen());
        QVERIFY(objectAt(*win.w.document(), at)->partBytes != old->partBytes);
    }

    void theGridFollowsAZoomAndAScroll()
    {
        QTemporaryDir dir;
        Win win;
        QRectF r;
        const int at = windowWithSheet(win, dir, &r);
        QVERIFY(at >= 0);
        doubleClick(win, r);
        PageSheetEdit *visit = win.w.sheetEdit();
        QVERIFY(visit->isOpen());
        win.w.view()->setZoom(win.w.view()->zoom() * 1.5);
        QVERIFY(visit->isOpen());
        QRectF now;
        QVERIFY(win.w.view()->objectRect(at, &now));
        QTRY_COMPARE(visit->gridRect(), now.toRect());
        QVERIFY(!(now.toRect() == r.toRect()));
        visit->end();
    }

    void eachRefusalIsToldAndChangesNothing()
    {
        QTemporaryDir dir, temp;
        Win win;
        QRectF r;
        const int at = windowWithSheet(win, dir, &r);
        QVERIFY(at >= 0);
        const QByteArray before = win.w.document()->toDocx();
        // read-only
        win.w.view()->setReadOnly(true);
        win.w.statusBar()->clearMessage();
        QVERIFY(!win.w.activateObjectAt(at));
        QVERIFY(win.w.statusBar()->currentMessage().contains(QStringLiteral("read-only")));
        QVERIFY(!win.w.sheetEdit() || !win.w.sheetEdit()->isOpen());
        win.w.view()->setReadOnly(false);
        // a second visit while one is open
        doubleClick(win, r);
        QVERIFY(win.w.sheetEdit()->isOpen());
        win.w.statusBar()->clearMessage();
        QVERIFY(!win.w.activateObjectAt(at));
        QVERIFY(win.w.statusBar()->currentMessage().contains(QStringLiteral("already")));
        win.w.sheetEdit()->end();
        QCOMPARE(win.w.document()->toDocx(), before);
    }

    void aChartAndAnOtherProgramsObjectKeepTheOldWay()
    {
        QTemporaryDir dir, temp;
        Win win;
        EmbeddedEdit *ed = win.w.objectEditor();
        ed->setTempRoot(temp.path());
        ed->setPollInterval(600000);
        QStringList opened;
        ed->setOpener([&](const QString &path, ole::Kind) {
            opened << path;
            return true;
        });
        const QString chart = saved(dir, QStringLiteral("chart.xlsx"), withChart(objects::rangePackage(gridOf({"a", "1", "b", "2"}, 2))));
        QVERIFY(win.w.insertObjectFrom(objects::Source::Chart, chart, QString()));
        const int at = win.objectsNow().first();
        QVERIFY(win.w.activateObjectAt(at));
        QTRY_COMPARE(opened.size(), 1);
        QVERIFY(!win.w.sheetEdit() || !win.w.sheetEdit()->isOpen());
        ed->closeAll();
    }

    void theEditedWorksheetSurvivesSaveAndReopen()
    {
        QTemporaryDir dir;
        Win win;
        QRectF r;
        const int at = windowWithSheet(win, dir, &r);
        QVERIFY(at >= 0);
        doubleClick(win, r);
        pagesheet::work(win.w.sheetEdit());
        const QString file = dir.filePath(QStringLiteral("out.docx"));
        QVERIFY(win.w.saveTo(file));   // (a save in the middle of a visit ends it first, so the file has the work)
        QVERIFY(!win.w.sheetEdit()->isOpen());
        const auto edited = objectAt(*win.w.document(), at);
        Win other;
        QVERIFY(other.w.openFile(file));
        QCOMPARE(other.objectsNow().size(), 1);
        const auto reopened = objectAt(*other.w.document(), other.objectsNow().first());
        QVERIFY(reopened && reopened->isOurs);
        QCOMPARE(reopened->partBytes, edited->partBytes);
        QCOMPARE(reopened->previewPng, edited->previewPng);
    }

    // ---- Insert > Worksheet

    // The command puts a new blank worksheet in the text, with a picture, begins the visit, keeps the work through the app's own save and open (.docx), and goes through Undo and Redo.
    void insertWorksheetStartsAVisitAndTheWorkIsKept()
    {
        QTemporaryDir dir;
        Win win;
        QVERIFY(win.w.insertWorksheet(4, 3));
        QCOMPARE(win.objectsNow().size(), 1);
        const int at = win.objectsNow().first();
        const auto first = objectAt(*win.w.document(), at);
        QVERIFY(first && first->isOurs);
        QVERIFY(!QImage::fromData(first->previewPng).isNull());
        PageSheetEdit *visit = win.w.sheetEdit();
        QVERIFY2(visit && visit->isOpen(), qPrintable(QStringLiteral("selected=%1 at=%2 status=%3").arg(win.w.view()->selectedPicture()).arg(at).arg(win.w.statusBar()->currentMessage())));
        pagesheet::insertWork(visit);
        pagesheet::leaveWithEsc(visit);
        QVERIFY(!visit->isOpen());
        const auto edited = objectAt(*win.w.document(), at);
        QVERIFY(edited && edited->previewPng != first->previewPng);
        QVERIFY(pagesheet::allKept(pagesheet::inspect(edited->partBytes)));
        const QString file = dir.filePath(QStringLiteral("inserted.docx"));
        QVERIFY(win.w.saveTo(file));
        Win other;
        QVERIFY(other.w.openFile(file));
        QCOMPARE(other.objectsNow().size(), 1);
        const auto reopened = objectAt(*other.w.document(), other.objectsNow().first());
        QVERIFY(reopened && reopened->isOurs);
        QVERIFY(pagesheet::allKept(pagesheet::inspect(reopened->partBytes)));
        QCOMPARE(reopened->previewPng, edited->previewPng);
        // one Undo takes the work back, a second takes the worksheet out; Redo puts both back
        win.w.view()->undo();
        QCOMPARE(objectAt(*win.w.document(), at)->partBytes, first->partBytes);
        win.w.view()->undo();
        QCOMPARE(win.objectsNow().size(), 0);
        win.w.view()->redo();
        win.w.view()->redo();
        QCOMPARE(objectAt(*win.w.document(), at)->partBytes, edited->partBytes);
    }

    // The grid of the picker is used by the keyboard; a pick inserts that many columns and rows.
    void theWorksheetPickerWorksByKeyboard()
    {
        Win win;
        QVERIFY(win.w.act(QStringLiteral("insert.worksheet")));
        QMenu *menu = jp::makeWorksheetMenu(&win.w, {}, [&win](int columns, int rows) { win.w.insertWorksheet(columns, rows); });
        auto *grid = qobject_cast<jp::WorksheetGrid *>(menu->findChild<QWidgetAction *>()->defaultWidget());
        QVERIFY(grid);
        QTest::keyClick(grid, Qt::Key_Right);
        QTest::keyClick(grid, Qt::Key_Right);
        QTest::keyClick(grid, Qt::Key_Down);
        QTest::keyClick(grid, Qt::Key_Return);
        QCOMPARE(win.objectsNow().size(), 1);
        const auto object = objectAt(*win.w.document(), win.objectsNow().first());
        QVERIFY(object);
        QCOMPARE(object->widthEmu, qint64(2 * 48) * office::ole::kEmuPerPoint);
        QCOMPARE(object->heightEmu, qint64(2 * 15) * office::ole::kEmuPerPoint);
        win.w.endSheetEdit();
        delete menu;
    }

    // From Clipboard puts in what another app copied; Copy puts the object on the clipboard for the others.
    void aWorksheetTravelsThroughTheClipboard()
    {
        Win win;
        const auto made = objects::blankSheetObject(3, 3);
        QVERIFY(made);
        QApplication::clipboard()->setMimeData(objects::withObject(new QMimeData, [made] { return made; }));
        QVERIFY(win.w.act(QStringLiteral("insert.worksheet.clipboard"))->isEnabled());
        win.w.act(QStringLiteral("insert.worksheet.clipboard"))->trigger();
        QVERIFY(win.w.sheetEdit() && win.w.sheetEdit()->isOpen());
        pagesheet::insertWork(win.w.sheetEdit());
        pagesheet::leaveWithEsc(win.w.sheetEdit());
        QCOMPARE(win.objectsNow().size(), 1);
        const int at = win.objectsNow().first();
        QTextCursor c(win.w.document()->story());
        c.setPosition(at);
        c.setPosition(at + 1, QTextCursor::KeepAnchor);
        win.w.view()->setCursor(c);
        win.w.view()->copy();
        const auto copied = objects::objectOf(QApplication::clipboard()->mimeData());
        QVERIFY(copied && copied->kind() == office::ole::Kind::Sheet);
        QVERIFY(pagesheet::allKept(pagesheet::inspect(copied->partBytes)));
        QApplication::clipboard()->clear();
    }

    // The caps of a file refuse one more worksheet in words and change nothing.
    void aWorksheetOverTheFileCapsIsRefusedInWords()
    {
        Win win;
        office::ole::Limits tight = office::ole::limits();
        tight.objects = 1;
        office::ole::setLimits(tight);
        const auto restore = qScopeGuard([] { office::ole::resetLimits(); });
        QVERIFY(win.w.insertWorksheet(2, 2));
        win.w.endSheetEdit();
        QVERIFY(!win.w.insertWorksheet(2, 2));
        QCOMPARE(win.objectsNow().size(), 1);
        QVERIFY(!win.w.insertWorksheet(objects::kMostBlankColumns + 1, 2));
    }

    // A read-only document takes no worksheet from the picker or From Clipboard, and says so in the words every refused change uses.
    void aReadOnlyDocumentTakesNoWorksheetAndSaysSo()
    {
        Win win;
        const auto made = objects::blankSheetObject(2, 2);
        QApplication::clipboard()->setMimeData(objects::withObject(new QMimeData, [made] { return made; }));
        win.w.setReadOnly(true);
        win.w.refuseReadOnlyChange();
        const QString words = win.w.statusBar()->currentMessage();
        QVERIFY(!words.isEmpty());
        win.w.statusBar()->clearMessage();
        QVERIFY(!win.w.insertWorksheet(3, 3));
        QCOMPARE(win.w.statusBar()->currentMessage(), words);
        win.w.statusBar()->clearMessage();
        win.w.act(QStringLiteral("insert.worksheet.clipboard"))->trigger();
        QCOMPARE(win.w.statusBar()->currentMessage(), words);
        QCOMPARE(win.objectsNow().size(), 0);
        win.w.setReadOnly(false);
        QApplication::clipboard()->clear();
    }

    // A visit that changes one cell of an object whose entry names fewer cells than the workbook uses keeps the entry and the cells outside it, and the picture and the saved entry are those cells and no others.
    // fails when off: yes (the picture drawn from every cell in use: the violet cells show)
    void aVisitNeverChangesTheCellsAnObjectShows()
    {
        Win win;
        const auto made = pagesheet::objectWithCellsOutsideItsEntry();
        QVERIFY(made);
        QApplication::clipboard()->setMimeData(objects::withObject(new QMimeData, [made] { return made; }));
        win.w.act(QStringLiteral("insert.worksheet.clipboard"))->trigger();
        QVERIFY(win.w.sheetEdit() && win.w.sheetEdit()->isOpen());
        pagesheet::typeCell(win.w.sheetEdit()->pane(), QStringLiteral("A1"), QStringLiteral("5"));
        pagesheet::leaveWithEsc(win.w.sheetEdit());
        const QVector<int> now = win.objectsNow();
        QCOMPARE(now.size(), 1);
        const auto object = objectAt(*win.w.document(), now.first());
        QVERIFY(object);
        pagesheet::checkTheEntryHidesTheRest(object->partBytes, object->previewPng, object->widthEmu, object->heightEmu);
        QApplication::clipboard()->clear();
    }


    // A range copied in JeffCrunch (a wide column and a tall row) is put in by From Clipboard with a frame as large as its cells are drawn, not larger.
    // fails when off: yes (the frame measured in 48 by 15 points to a cell: 1.5 times too large each way)
    void aCopiedRangeHasAFrameExactlyItsSize()
    {
        Win win;
        const auto made = pagesheet::wideTallRangeObject();
        QVERIFY(made);
        QApplication::clipboard()->setMimeData(objects::withObject(new QMimeData, [made] { return made; }));
        win.w.act(QStringLiteral("insert.worksheet.clipboard"))->trigger();
        const QVector<int> now = win.objectsNow();
        QCOMPARE(now.size(), 1);
        const auto object = objectAt(*win.w.document(), now.first());
        QVERIFY(object);
        QVERIFY(pagesheet::frameIsExactly(object->partBytes, object->widthEmu, object->heightEmu, 3, 4));
        QCOMPARE(object->widthEmu, qint64(pagesheet::wideTallFrameEmu().width()));
        QCOMPARE(object->heightEmu, qint64(pagesheet::wideTallFrameEmu().height()));
        win.w.endSheetEdit();
        QApplication::clipboard()->clear();
    }

    // Blank Worksheet puts in 7 columns by 10 rows, a frame as large as those cells are drawn (48 by 15 points each: 64 by 20 dots at 96 to the inch).
    void aBlankWorksheetHasItsSize()
    {
        Win win;
        win.w.act(QStringLiteral("insert.worksheet"))->trigger();
        const QVector<int> now = win.objectsNow();
        QCOMPARE(now.size(), 1);
        const auto object = objectAt(*win.w.document(), now.first());
        QVERIFY(object);
        QCOMPARE(object->widthEmu, qint64(objects::kBlankWorksheetColumns * 48) * office::ole::kEmuPerPoint);
        QCOMPARE(object->heightEmu, qint64(objects::kBlankWorksheetRows * 15) * office::ole::kEmuPerPoint);
        QCOMPARE(objects::kBlankWorksheetColumns, 7);
        QCOMPARE(objects::kBlankWorksheetRows, 10);
        win.w.endSheetEdit();
    }

    // Pictures for the review (and the reference file): the Insert tab with the picker open, a worksheet just inserted, and the page after the work. Skipped unless the folders are given.
    void picturesOfInsertWorksheet()
    {
        if (pagesheet::shotDir().isEmpty()) QSKIP("PAGESHEET_SHOT_DIR is not set");
        Win win;
        win.w.ribbon()->showTab(win.w.ribbon()->tab(QStringLiteral("Insert")));
        QVERIFY(pagesheet::shoot(&win.w, QStringLiteral("write-insert-tab")));
        QMenu *menu = jp::makeWorksheetMenu(&win.w, {win.w.act(QStringLiteral("insert.worksheet")), win.w.act(QStringLiteral("insert.worksheet.clipboard")), win.w.act(QStringLiteral("insert.object.range"))}, [](int, int) {});
        auto *grid = qobject_cast<jp::WorksheetGrid *>(menu->findChild<QWidgetAction *>()->defaultWidget());
        QTest::keyClick(grid, Qt::Key_Right);
        for (int i = 0; i < 3; ++i) QTest::keyClick(grid, Qt::Key_Right);
        QTest::keyClick(grid, Qt::Key_Down);
        QTest::keyClick(grid, Qt::Key_Down);
        menu->show();
        QVERIFY(pagesheet::shoot(menu, QStringLiteral("write-insert-picker")));
        delete menu;
        win.w.act(QStringLiteral("insert.worksheet"))->trigger();   // (the Blank Worksheet command, as a person uses it)
        QVERIFY(win.w.sheetEdit()->isOpen());
        QVERIFY(pagesheet::shoot(&win.w, QStringLiteral("write-inserted-visit")));
        pagesheet::insertWork(win.w.sheetEdit());
        pagesheet::leaveWithEsc(win.w.sheetEdit());
        QVERIFY(pagesheet::shoot(&win.w, QStringLiteral("write-after-the-work")));
    }

    // The reference file: a document saved by the app with a worksheet inserted by the command (a number, a formula, a percent, and a bold cell) and a copied range put in by From Clipboard.
    void makeTheReferenceDocument()
    {
        const QString dir = qEnvironmentVariable("PAGESHEET_REF_DIR");
        if (dir.isEmpty()) QSKIP("PAGESHEET_REF_DIR is not set");
        Win win;
        QVERIFY(win.w.insertWorksheet(7, 10));
        pagesheet::insertWork(win.w.sheetEdit());
        pagesheet::leaveWithEsc(win.w.sheetEdit());
        // (and a range copied in JeffCrunch, with a wide column and a tall row, put in by From Clipboard)
        const auto copied = pagesheet::wideTallRangeObject();
        QVERIFY(copied);
        QApplication::clipboard()->setMimeData(objects::withObject(new QMimeData, [copied] { return copied; }));
        win.w.act(QStringLiteral("insert.worksheet.clipboard"))->trigger();
        QVERIFY(win.w.sheetEdit() && win.w.sheetEdit()->isOpen());
        pagesheet::leaveWithEsc(win.w.sheetEdit());
        QApplication::clipboard()->clear();
        QVERIFY(win.w.saveTo(QDir(dir).filePath(QStringLiteral("inserted.docx"))));
    }

    void picturesOfAVisit()
    {
        if (pagesheet::shotDir().isEmpty()) QSKIP("PAGESHEET_SHOT_DIR is not set");
        QTemporaryDir dir;
        Win win;
        QRectF r;
        const int at = windowWithSheet(win, dir, &r);
        QVERIFY(at >= 0);
        doubleClick(win, r);
        pagesheet::work(win.w.sheetEdit());
        QVERIFY(pagesheet::shoot(&win.w, QStringLiteral("write-visit")));
        win.w.sheetEdit()->end();
    }

    // ---- after the review (Dec 4)

    // Enter with the object selected (the way a person selects it with the keyboard: Shift+Right over it) edits it, as a double click does.
    void enterWithTheObjectSelectedEditsIt()
    {
        QTemporaryDir dir;
        Win win;
        QRectF r;
        const int at = windowWithSheet(win, dir, &r);
        QVERIFY(at >= 0);
        QTextCursor c(win.w.document()->story());
        c.setPosition(at);
        win.w.view()->setCursor(c);
        win.w.view()->setFocus();
        QTest::keyClick(win.w.view(), Qt::Key_Right, Qt::ShiftModifier);
        QCOMPARE(win.w.view()->cursor().selectionStart(), at);
        QCOMPARE(win.w.view()->cursor().selectionEnd(), at + 1);
        QTest::keyClick(win.w.view(), Qt::Key_Return);
        QVERIFY(win.w.sheetEdit() && win.w.sheetEdit()->isOpen());
        win.w.sheetEdit()->end();
        // (Enter with nothing selected is still a paragraph)
        QTextCursor d(win.w.document()->story());
        d.setPosition(0);
        win.w.view()->setCursor(d);
        const int paragraphs = win.w.document()->story()->blockCount();
        QTest::keyClick(win.w.view(), Qt::Key_Return);
        QCOMPARE(win.w.document()->story()->blockCount(), paragraphs + 1);
    }

    void closingTheWindowWithAVisitOpenAsksAboutTheWork()
    {
        QTemporaryDir dir;
        Win win;
        QRectF r;
        const int at = windowWithSheet(win, dir, &r);
        QVERIFY(at >= 0);
        const auto old = objectAt(*win.w.document(), at);
        const bool modified = win.w.isModified();
        doubleClick(win, r);
        pagesheet::work(win.w.sheetEdit());
        QCOMPARE(win.w.isModified(), modified);
        pagesheet::BoxAnswerer answer(QMessageBox::Cancel);
        QVERIFY(!win.w.close());
        QCOMPARE(answer.answered(), 1);
        QVERIFY(!win.w.sheetEdit()->isOpen());
        QVERIFY(sheetvisittabs::tabsAreBack(win.w.ribbon()));
        QVERIFY(win.w.isModified());
        QVERIFY(objectAt(*win.w.document(), at)->partBytes != old->partBytes);
    }

    // Saving, a text or web export, and the File screen (Print, its preview, the exports) end a visit first and keep the work.
    void everyOutputEndsAVisitFirst()
    {
        QTemporaryDir dir, out;
        Win win;
        QRectF r;
        const int at = windowWithSheet(win, dir, &r);
        QVERIFY(at >= 0);
        auto visitAndDo = [&](const QString &what, const std::function<void()> &output) {
            win.w.view()->refresh();
            QRectF now;
            QVERIFY2(win.w.view()->objectRect(at, &now), qPrintable(what));
            doubleClick(win, now);
            QVERIFY2(win.w.sheetEdit() && win.w.sheetEdit()->isOpen(), qPrintable(what));
            const auto before = objectAt(*win.w.document(), at)->partBytes;
            pagesheet::work(win.w.sheetEdit());
            output();
            QVERIFY2(!win.w.sheetEdit()->isOpen(), qPrintable(what));
            QVERIFY(sheetvisittabs::tabsAreBack(win.w.ribbon()));
            QVERIFY2(objectAt(*win.w.document(), at)->partBytes != before, qPrintable(what));
            win.w.view()->undo();
        };
        visitAndDo(QStringLiteral("text"), [&] { QVERIFY(win.w.exportText(out.filePath(QStringLiteral("a.txt")), write::TextEncoding::Utf8, write::LineEnds::Unix)); });
        visitAndDo(QStringLiteral("web"), [&] { QVERIFY(win.w.exportWeb(out.filePath(QStringLiteral("a.html")), true)); });
        visitAndDo(QStringLiteral("print screen"), [&] { win.w.showFileScreen(QStringLiteral("print")); });
        visitAndDo(QStringLiteral("save"), [&] { QVERIFY(win.w.saveTo(out.filePath(QStringLiteral("a.docx")))); });
    }

    void aKeepThatTheDocumentCannotHoldLeavesTheVisitOpen()
    {
        QTemporaryDir dir;
        Win win;
        QRectF r;
        const int at = windowWithSheet(win, dir, &r);
        QVERIFY(at >= 0);
        const auto old = objectAt(*win.w.document(), at);
        doubleClick(win, r);
        PageSheetEdit *visit = win.w.sheetEdit();
        QString big;
        for (int i = 0; i < 3000; ++i) big += QString::number(i * 7919) + QLatin1Char(' ');
        QVERIFY(visit->pane()->session()->type(0, 0, 3, big).ok);
        QStringList asked;
        visit->setFailureAsker([&](const QString &why, bool must) {
            asked << why + (must ? QStringLiteral("|must") : QStringLiteral("|ask"));
            return false;
        });
        ole::Limits tight = ole::limits();
        tight.objectBytes = old->partBytes.size();
        ole::setLimits(tight);
        const auto reset = qScopeGuard([] { ole::resetLimits(); });
        visit->end();
        QCOMPARE(asked.size(), 1);
        QVERIFY(visit->isOpen());
        QVERIFY(sheetvisittabs::swapped(win.w.ribbon()));   // (a keep that failed leaves the visit open, and the worksheet's tabs are still the ribbon's)
        QCOMPARE(objectAt(*win.w.document(), at)->partBytes, old->partBytes);
        win.w.endSheetEdit();
        QCOMPARE(asked.size(), 2);
        QVERIFY(asked.last().endsWith(QStringLiteral("|must")));
        QVERIFY(!visit->isOpen());
        QVERIFY(sheetvisittabs::tabsAreBack(win.w.ribbon()));   // (after Discard, the window's own)
        QCOMPARE(objectAt(*win.w.document(), at)->partBytes, old->partBytes);
    }

    void theGridShowsResultsOfFormulas()
    {
        QTemporaryDir dir;
        Win win;
        QRectF r;
        const int at = windowWithSheet(win, dir, &r);
        QVERIFY(at >= 0);
        auto formulas = objectAt(*win.w.document(), at);
        *formulas = pagesheet::withFormulas(*formulas);
        QVERIFY(win.w.view()->replaceObject(at, *formulas));
        win.w.view()->refresh();
        QVERIFY(win.w.view()->objectRect(at, &r));
        doubleClick(win, r);
        PageSheetEdit *visit = win.w.sheetEdit();
        QVERIFY(visit && visit->isOpen());
        QCOMPARE(pagesheet::shown(visit->pane(), QStringLiteral("D2")), QStringLiteral("24"));
        QCOMPARE(pagesheet::shown(visit->pane(), QStringLiteral("D3")), QStringLiteral("21"));
        visit->end();
    }

    // The object is drawn in the same place after a visit as before it (its frame does not move or change size).
    void theObjectStaysWhereItWasAfterAVisit()
    {
        QTemporaryDir dir;
        Win win;
        QRectF before;
        const int at = windowWithSheet(win, dir, &before);
        QVERIFY(at >= 0);
        doubleClick(win, before);
        QVERIFY(win.w.sheetEdit()->isOpen());
        pagesheet::work(win.w.sheetEdit());
        win.w.sheetEdit()->end();
        win.w.view()->refresh();
        QRectF after;
        QVERIFY(win.w.view()->objectRect(at, &after));
        QVERIFY2(qAbs(after.top() - before.top()) < 0.5 && qAbs(after.left() - before.left()) < 0.5 && qAbs(after.height() - before.height()) < 0.5 && qAbs(after.width() - before.width()) < 0.5,
                 qPrintable(QStringLiteral("before %1,%2 %3x%4 after %5,%6 %7x%8").arg(before.left()).arg(before.top()).arg(before.width()).arg(before.height()).arg(after.left()).arg(after.top()).arg(after.width()).arg(after.height())));
    }

    void screenshotsAfterTheReview()
    {
        if (pagesheet::shotDir().isEmpty()) QSKIP("PAGESHEET_SHOT_DIR is not set");
        QTemporaryDir dir;
        Win win;
        QRectF r;
        const int at = windowWithSheet(win, dir, &r);
        QVERIFY(at >= 0);
        auto formulas = objectAt(*win.w.document(), at);
        *formulas = pagesheet::withFormulas(*formulas);
        QVERIFY(win.w.view()->replaceObject(at, *formulas));
        const double base = win.w.view()->zoom();
        for (const double factor : {1.0, 2.0}) {
            win.w.view()->setZoom(base * factor);
            win.w.view()->refresh();
            QVERIFY(win.w.view()->objectRect(at, &r));
            QVERIFY(win.w.activateObjectAt(at));
            PageSheetEdit *visit = win.w.sheetEdit();
            QVERIFY(visit && visit->isOpen());
            pagesheet::selectCell(visit->pane(), QStringLiteral("D3"));
            QVERIFY(pagesheet::shoot(&win.w, QStringLiteral("write-after-%1").arg(int(factor * 100))));
            visit->end();
        }
    }

    void screenshotsOfTheInsertMenuAndTheList()
    {
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        applyUiTheme(1);
        QTemporaryDir files;
        const QString book = saved(files, QStringLiteral("book.xlsx"), objects::rangePackage(gridOf({"Name", "Total", "North", "12", "South", "30"}, 2)));
        Win win;
        QVERIFY(win.w.insertObjectFrom(objects::Source::Range, book, QString()));
        QMenu menu;
        menu.addAction(win.w.act(QStringLiteral("insert.object.range")));
        menu.addAction(win.w.act(QStringLiteral("insert.object.chart")));
        menu.addAction(win.w.act(QStringLiteral("insert.object.page")));
        menu.show();
        QVERIFY(menu.grab().save(dir + QStringLiteral("/write-insert-object-menu.png")));
        win.w.view()->refresh();
        QVERIFY(win.w.grab().save(dir + QStringLiteral("/write-window-with-object.png")));
    }
};

QTEST_MAIN(ObjectWindowTests)
#include "tst_write_objects.moc"
