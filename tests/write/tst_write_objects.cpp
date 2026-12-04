// Tests of JeffWrite's objects of other apps (Insert > Object, Paste Special as an object, double-click to edit, the list). Every file is made here in code; no other program is started
// (the edit's opener is a stand-in that notes the path).
#include "../isolatesettings.h"
#include "../withdialog.h"
#include "app/objects.h"
#include "app/objectsdialog.h"
#include "app/pageview.h"
#include "app/theme.h"
#include "app/writeinfo.h"
#include "app/writewindow.h"
#include "core/appinfo.h"
#include "core/chartobject.h"
#include "core/fonts.h"
#include "core/equationops.h"
#include "core/pictureops.h"
#include "core/tableops.h"
#include "io/zip.h"
#include "office/chart.h"
#include "office/chart_write.h"
#include "office/package.h"
#include "office/theme.h"

#include <QApplication>
#include <QClipboard>
#include <QCryptographicHash>
#include <QMenu>
#include <QMimeData>
#include <QPushButton>
#include <QSignalSpy>
#include <QStatusBar>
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
        QVERIFY2(told[0].contains(QLatin1String("not pasted")), qPrintable(told.join(QLatin1Char('|'))));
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

    void doubleClickStartsTheEditAndASaveIsOneStep()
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
        QRectF r;
        QTRY_VERIFY(win.w.view()->objectRect(at, &r));
        QCOMPARE(win.w.view()->objectAtPoint(r.center().toPoint()), at);
        QTest::mouseDClick(win.w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, r.center().toPoint());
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
