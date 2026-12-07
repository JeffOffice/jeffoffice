// Tests of JeffCrunch's window saving a copy of the workbook as an .xls or .ods file: the file is written with what was edited in it, the person is told first what such a file cannot hold
// (and may give it up or save an .xlsx instead), the file the workbook came from is never written, and the workbook in the window is left as it was. Every file is built here, in a
// temporary folder.
#include "../sheet/odshelpers.h"
#include "app/crunchwindow.h"
#include "app/otherformats.h"
#include "app/recovery.h"
#include "io/zip.h"
#include "sheet/oldsave.h"
#include "grid/gridview.h"

#include <QBuffer>
#include <QFile>
#include <QImage>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace jp;

#ifdef Q_OS_UNIX
#include <unistd.h>
#endif

namespace {

// Waits for `done` in rounds of 20 ms of the event loop, a count of rounds and not a time: a round in which the main thread sits in a slow disk sync (a save does one) is still one round,
// where a 20-second timer ran out in the sync (Nov 23, a release candidate's Linux run beside other programs writing a lot). 5,000 rounds are at least 100 seconds.
template <class Done>
bool spin(Done done, int rounds = 5000)
{
    for (int i = 0; i < rounds && !done(); ++i) QTest::qWait(20);
    return done();
}

// A window with a workbook open from a folder of its own, a file dialog that answers what the test says, and what was said to the person.
struct Win {
    QTemporaryDir dir;
    CrunchWindow w;
    QStringList told, asked, filters;
    QString path, answer;
    QByteArray original;
    CrunchWindow::LossAnswer lossAnswer = CrunchWindow::LossAnswer::Continue;
    Win()
    {
        w.setNotifier([this](const QString &title, const QString &text) { told << title + QStringLiteral(": ") + text; });
        w.setSavePicker([this](const QString &start, const QString &filter) {
            asked << start;
            filters << filter;
            return answer;
        });
        w.setLossAsker([this](const QString &title, const QString &text) {
            told << title + QStringLiteral(": ") + text;
            return lossAnswer;
        });
        w.resize(1100, 640);
        w.show();
    }
    bool open(const QByteArray &bytes, const QString &name)
    {
        original = bytes;
        path = dir.filePath(name);
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly)) return false;
        f.write(bytes);
        f.close();
        QSignalSpy first(&w, &CrunchWindow::firstScreenShown), done(&w, &CrunchWindow::calculationFinished), loaded(&w, &CrunchWindow::loadFinished);
        if (!w.openFile(path)) return false;
        if (!spin([&] { return first.count() > 0 && loaded.count() > 0 && done.count() > 0; })) return false;
        w.activateWindow();
        return spin([&] { return w.isActiveWindow(); });
    }
    void enter(quint32 row, quint32 col, const QString &text)
    {
        w.view()->selectCell(row, col);
        QTest::keyClick(w.view(), text.at(0).toLatin1());
        if (text.size() > 1) QTest::keyClicks(w.cellEditor(), text.mid(1));
        QTest::keyClick(w.cellEditor(), Qt::Key_Return);
        spin([&] { return !w.isCalculating(); });
    }
    bool originalIsUntouched() const
    {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) && f.readAll() == original;
    }
};

// An .ods: A1 = 2, A2 = 3, A3 = SUM(A1:A2), B1 the text "hello"; a second sheet with 7 in A1.
QByteArray odsBook()
{
    const QString r1 = row(floatCell(2) + stringCell(QStringLiteral("hello")));
    const QString r2 = row(floatCell(3));
    const QString r3 = row(cell(QStringLiteral("table:formula=\"of:=SUM([.A1:.A2])\" office:value-type=\"float\" office:value=\"5\""), QStringLiteral("<text:p>5</text:p>")));
    return buildOds(contentXml(table(QStringLiteral("S"), columns(2) + r1 + r2 + r3) + table(QStringLiteral("Other"), row(floatCell(7)))));
}

// An .ods with a binary object and a folder object of another program in its shapes, each with a picture.
QByteArray odsWithObjects()
{
    const QString styles = QStringLiteral("<style:style style:name=\"co1\" style:family=\"table-column\"><style:table-column-properties style:column-width=\"1in\"/></style:style>"
                                          "<style:style style:name=\"ro1\" style:family=\"table-row\"><style:table-row-properties style:row-height=\"0.5in\"/></style:style>");
    const QString frames = QStringLiteral("<draw:frame draw:name=\"O1\" svg:width=\"1.5in\" svg:height=\"0.5in\" svg:x=\"1in\" svg:y=\"0.1in\"><draw:object-ole xlink:href=\"./Object 1\"/><draw:image xlink:href=\"ObjectReplacements/Object 1\"/></draw:frame>"
                                           "<draw:frame draw:name=\"O2\" svg:width=\"1.5in\" svg:height=\"0.5in\" svg:x=\"1in\" svg:y=\"0.8in\"><draw:object xlink:href=\"./Object 2\"/><draw:image xlink:href=\"ObjectReplacements/Object 2\"/></draw:frame>");
    const QString body = QStringLiteral("<table:table table:name=\"S\"><table:shapes>%1</table:shapes><table:table-column table:style-name=\"co1\" table:number-columns-repeated=\"10\"/>"
                                        "<table:table-row table:style-name=\"ro1\" table:number-rows-repeated=\"10\"><table:table-cell table:number-columns-repeated=\"10\"/></table:table-row></table:table>").arg(frames);
    QByteArray blob;
    for (int i = 0; i < 2000; ++i) blob.append(char((i * 31 + 7) & 0xFF));
    QImage img(4, 4, QImage::Format_ARGB32);
    img.fill(Qt::red);
    QByteArray png;
    QBuffer buf(&png);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "PNG");
    const QMap<QString, QByteArray> parts{{QStringLiteral("Object 1"), blob},
                                          {QStringLiteral("Object 2/content.xml"), "<?xml version=\"1.0\"?><office:document-content xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\"><office:body><office:drawing/></office:body></office:document-content>"},
                                          {QStringLiteral("ObjectReplacements/Object 1"), png},
                                          {QStringLiteral("ObjectReplacements/Object 2"), png}};
    QByteArray manifest = "<?xml version=\"1.0\"?><manifest:manifest xmlns:manifest=\"urn:oasis:names:tc:opendocument:xmlns:manifest:1.0\"><manifest:file-entry manifest:full-path=\"/\" manifest:media-type=\"application/vnd.oasis.opendocument.spreadsheet\"/>"
                          "<manifest:file-entry manifest:full-path=\"Object 1\" manifest:media-type=\"application/vnd.sun.star.oleobject\"/>"
                          "<manifest:file-entry manifest:full-path=\"Object 2/\" manifest:media-type=\"application/vnd.oasis.opendocument.graphics\"/>"
                          "<manifest:file-entry manifest:full-path=\"Object 2/content.xml\" manifest:media-type=\"text/xml\"/>"
                          "<manifest:file-entry manifest:full-path=\"ObjectReplacements/Object 1\" manifest:media-type=\"image/png\"/>"
                          "<manifest:file-entry manifest:full-path=\"ObjectReplacements/Object 2\" manifest:media-type=\"image/png\"/></manifest:manifest>";
    return buildOds(contentXml(body, styles), QString(), QByteArray(), parts, QStringLiteral("application/vnd.oasis.opendocument.spreadsheet"), manifest);
}

// Whether the .ods bytes still hold both objects, byte for byte.
bool holdsTheObjects(const QByteArray &ods)
{
    const QByteArray original = odsWithObjects();
    QMap<QString, QByteArray> was, now;
    if (!jp::readZip(original, was) || !jp::readZip(ods, now)) return false;
    for (const QString &name : {QStringLiteral("Object 1"), QStringLiteral("Object 2/content.xml")})
        if (now.value(name).isEmpty() || now.value(name) != was.value(name)) return false;
    return true;
}

// An .xlsx with a conditional format and a validation, which a copy in the older forms does not write.
QByteArray xlsxWithRules()
{
    return buildXlsx({worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>4</v></c></row>"),
                                QStringLiteral("<conditionalFormatting sqref=\"A1\"><cfRule type=\"cellIs\" dxfId=\"0\" priority=\"1\" operator=\"greaterThan\"><formula>0</formula></cfRule></conditionalFormatting>"
                                               "<dataValidations count=\"1\"><dataValidation type=\"whole\" sqref=\"A1\"><formula1>1</formula1></dataValidation></dataValidations>"))});
}

bool read(const QString &path, Workbook *wb, Sheet *sheet, int index = 0)
{
    QString why;
    return wb->openFile(path, &why) && wb->readSheet(index, sheet);
}

QString shownCell(const Workbook &wb, const Sheet &s, const QString &ref) { return show(s, wb.sharedStrings(), ref); }

} // namespace

class CrunchCopyTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    // Saving a workbook opened from an .ods under an .xls name writes an .xls with the edit in it; the .ods is not touched and the window keeps its changes.
    void aWorkbookIsSavedAsAnXlsCopy()
    {
        Win o;
        QVERIFY(o.open(odsBook(), QStringLiteral("book.ods")));
        o.enter(0, 0, QStringLiteral("9"));
        o.answer = o.dir.filePath(QStringLiteral("copy.xls"));
        QSignalSpy copied(&o.w, &CrunchWindow::copyExported);
        o.w.save();
        QVERIFY2(spin([&] { return copied.count() > 0; }), qPrintable(o.told.join(QLatin1Char('|'))));
        QCOMPARE(copied.first().at(1).toBool(), true);
        Workbook wb;
        Sheet s;
        QVERIFY(read(o.answer, &wb, &s));
        QVERIFY(wb.isBinary());
        QCOMPARE(shownCell(wb, s, QStringLiteral("A1")), QStringLiteral("n:9"));
        QCOMPARE(shownCell(wb, s, QStringLiteral("B1")), QStringLiteral("s:hello"));
        QCOMPARE(shownCell(wb, s, QStringLiteral("A3")), QStringLiteral("n:12"));   // (the formula was worked out again with the edit)
        QCOMPARE(wb.info().sheets.size(), 2);
        QVERIFY(o.originalIsUntouched());
        QVERIFY(o.w.isModified());
    }

    void aWorkbookIsSavedAsAnOdsCopy()
    {
        Win o;
        QVERIFY(o.open(odsBook(), QStringLiteral("book.ods")));
        o.enter(1, 0, QStringLiteral("8"));
        o.answer = o.dir.filePath(QStringLiteral("copy.ods"));
        QSignalSpy copied(&o.w, &CrunchWindow::copyExported);
        o.w.save();
        QVERIFY2(spin([&] { return copied.count() > 0; }), qPrintable(o.told.join(QLatin1Char('|'))));
        QCOMPARE(copied.first().at(1).toBool(), true);
        Workbook wb;
        Sheet s;
        QVERIFY(read(o.answer, &wb, &s));
        QCOMPARE(shownCell(wb, s, QStringLiteral("A2")), QStringLiteral("n:8"));
        QCOMPARE(shownCell(wb, s, QStringLiteral("A3")), QStringLiteral("n:10"));
        QVERIFY(o.originalIsUntouched());
    }

    // Every way the window writes an .ods keeps the embedded objects of other kinds the file held: Save (which asks for the name), Save As, and a copy.
    void anOdsSavedFromTheWindowKeepsItsObjects()
    {
        {
            Win o;
            QVERIFY(o.open(odsWithObjects(), QStringLiteral("book.ods")));
            o.answer = o.dir.filePath(QStringLiteral("viaSave.ods"));
            QSignalSpy copied(&o.w, &CrunchWindow::copyExported);
            o.w.save();
            QVERIFY2(spin([&] { return copied.count() > 0; }), qPrintable(o.told.join(QLatin1Char('|'))));
            QVERIFY(copied.first().at(1).toBool());
            QFile f(o.answer);
            QVERIFY(f.open(QIODevice::ReadOnly));
            QVERIFY2(holdsTheObjects(f.readAll()), "Save");
        }
        for (const bool asCopy : {false, true}) {
            Win o;
            QVERIFY(o.open(odsWithObjects(), QStringLiteral("book.ods")));
            const QString out = o.dir.filePath(asCopy ? QStringLiteral("copy.ods") : QStringLiteral("viaSaveAs.ods"));
            QSignalSpy copied(&o.w, &CrunchWindow::copyExported);
            o.w.saveAs(out, asCopy);
            QVERIFY2(spin([&] { return copied.count() > 0; }), qPrintable(o.told.join(QLatin1Char('|'))));
            QVERIFY(copied.first().at(1).toBool());
            QFile f(out);
            QVERIFY(f.open(QIODevice::ReadOnly));
            QVERIFY2(holdsTheObjects(f.readAll()), asCopy ? "Save As (copy)" : "Save As");
        }
    }

    // The copy of unsaved work kept for recovery holds the objects too, so work recovered after a crash and saved as an .ods has them.
    void theRecoveryCopyOfAnOdsKeepsItsObjects()
    {
        QTemporaryDir root;
        QVERIFY(root.isValid());
        recovery::setRoot(root.path());
        recovery::setCopySuffix(QStringLiteral(".xlsx"));
        {
            Win o;
            QVERIFY(o.open(odsWithObjects(), QStringLiteral("book.ods")));
            o.enter(0, 0, QStringLiteral("5"));
            QSignalSpy written(&o.w, &CrunchWindow::recoveryWritten);
            o.w.autoRecover();
            QVERIFY(spin([&] { return written.count() > 0; }));
            const QString copy = o.w.recoveryCopy();
            QVERIFY(QFileInfo::exists(copy));
            Workbook wb;
            QString why;
            QVERIFY2(wb.openFile(copy, &why), qPrintable(why));
            QByteArray ods;
            office::sheet::CopyReport report;
            QVERIFY2(office::sheet::saveOds(wb, &ods, &report, &why), qPrintable(why));
            QVERIFY2(holdsTheObjects(ods), "recovery copy");
        }
        recovery::setRoot(QString());
    }

    // Precision as displayed is kept in the copy: on it is written, and when a copy is opened and turned off it is not.
    void precisionAsDisplayedIsKeptInAnOdsCopy()
    {
        auto copyTo = [](Win &o, const QString &name) {
            o.answer = o.dir.filePath(name);
            QSignalSpy copied(&o.w, &CrunchWindow::copyExported);
            o.w.save();
            return (spin([&] { return copied.count() > 0; })) && copied.first().at(1).toBool();
        };
        QByteArray onBytes;
        {
            Win o;
            QVERIFY(o.open(odsBook(), QStringLiteral("book.ods")));
            QVERIFY(!o.w.session()->calcSettings().precisionAsShown);
            QVERIFY(o.w.session()->setPrecisionAsShown(true).ok);
            QVERIFY2(copyTo(o, QStringLiteral("on.ods")), qPrintable(o.told.join(QLatin1Char('|'))));
            Workbook wb;
            QVERIFY(wb.openFile(o.answer));
            QVERIFY(wb.info().precisionAsShown);
            QFile f(o.answer);
            QVERIFY(f.open(QIODevice::ReadOnly));
            onBytes = f.readAll();
        }
        Win o;
        QVERIFY(o.open(onBytes, QStringLiteral("again.ods")));
        QVERIFY(o.w.session()->calcSettings().precisionAsShown);
        QVERIFY(o.w.session()->setPrecisionAsShown(false).ok);
        QVERIFY2(copyTo(o, QStringLiteral("off.ods")), qPrintable(o.told.join(QLatin1Char('|'))));
        Workbook wb;
        QVERIFY(wb.openFile(o.answer));
        QVERIFY(!wb.info().precisionAsShown);
    }

    // The file the workbook came from is never written, whatever the kind chosen.
    void theFileTheWorkbookCameFromIsNotWritten()
    {
        Win o;
        QVERIFY(o.open(odsBook(), QStringLiteral("book.ods")));
        QSignalSpy copied(&o.w, &CrunchWindow::copyExported);
        QVERIFY(!o.w.saveAs(o.path));
        QVERIFY(o.told.last().contains(QLatin1String("not written to")));
        QCOMPARE(copied.count(), 0);
        QVERIFY(o.originalIsUntouched());
    }

    // A second name for the file the workbook came from (a hard link) is the same file: a copy under it would overwrite the open workbook, and is refused.
    void aHardLinkToTheFileTheWorkbookCameFromIsNotWritten()
    {
#ifdef Q_OS_UNIX
        Win o;
        QVERIFY(o.open(odsBook(), QStringLiteral("book.ods")));
        const QString link = o.dir.filePath(QStringLiteral("other-name.ods"));
        QVERIFY(::link(QFile::encodeName(o.path).constData(), QFile::encodeName(link).constData()) == 0);
        QSignalSpy copied(&o.w, &CrunchWindow::copyExported);
        QVERIFY(!o.w.saveAs(link));
        QVERIFY2(o.told.last().contains(QLatin1String("not written to")), qPrintable(o.told.join(QLatin1Char('|'))));
        QCOMPARE(copied.count(), 0);
        QVERIFY(o.originalIsUntouched());
#else
        QSKIP("hard links are made on Unix systems here");
#endif
    }

    // Check Compatibility says what an .xls file would lose, writes nothing, and leaves the workbook as it is.
    void checkCompatibilityListsWhatAnOldFileCannotHold()
    {
        {
            Win o;
            QVERIFY(o.open(xlsxWithRules(), QStringLiteral("rules.xlsx")));
            o.w.checkCompatibility();
            QVERIFY(spin([&] { return !o.told.isEmpty(); }));
            QVERIFY2(o.told.last().startsWith(QLatin1String("Check Compatibility")) && o.told.last().contains(QLatin1String("conditional formatting")), qPrintable(o.told.last()));
            QVERIFY(!o.w.isModified());
            QVERIFY(o.originalIsUntouched());
        }
        {
            Win o;
            QVERIFY(o.open(odsBook(), QStringLiteral("book.ods")));
            o.w.checkCompatibility();
            QVERIFY(spin([&] { return !o.told.isEmpty(); }));
            QVERIFY2(o.told.last().startsWith(QLatin1String("Check Compatibility")) && o.told.last().contains(QLatin1String("Nothing")), qPrintable(o.told.last()));
        }
    }

    // Check Compatibility names the newer functions the workbook calls (those the file format added after its first edition), for an .xls and an .ods file, once each and with how many formulas call
    // them; a function every edition has, and the name of one inside a text, is not named.
    void checkCompatibilityNamesTheNewerFunctions()
    {
        const QString cells = QStringLiteral("<row r=\"1\"><c r=\"A1\"><f>_xlfn.XLOOKUP(2,B1:B2,C1:C2)</f><v>3</v></c><c r=\"B1\"><v>2</v></c><c r=\"C1\"><v>3</v></c></row>"
                                             "<row r=\"2\"><c r=\"A2\"><f>_xlfn.XLOOKUP(2,B1:B2,C1:C2)+_xlfn.STDEV.S(B1:C1)</f><v>3</v></c><c r=\"B2\"><v>2</v></c><c r=\"C2\"><v>4</v></c></row>"
                                             "<row r=\"3\"><c r=\"A3\"><f>SUM(B1:B2)&amp;\"XLOOKUP(\"</f><v>4</v></c></row>");
        for (const int kind : {0, 1}) {
            Win o;
            QVERIFY(o.open(buildXlsx({worksheet(cells)}), QStringLiteral("newer.xlsx")));
            o.w.checkCompatibility(kind);
            QVERIFY(spin([&] { return !o.told.isEmpty(); }));
            const QString said = o.told.last();
            QVERIFY2(said.contains(QLatin1String("XLOOKUP")) && said.contains(QLatin1String("STDEV.S")), qPrintable(said));
            QVERIFY2(!said.contains(QLatin1String("SUM")), qPrintable(said));
            QVERIFY(!o.w.isModified());
        }
        {
            Win o;
            QVERIFY(o.open(buildXlsx({worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><f>SUM(B1:B2)&amp;\"XLOOKUP(\"</f><v>0</v></c></row>"))}), QStringLiteral("plain.xlsx")));
            o.w.checkCompatibility(1);
            QVERIFY(spin([&] { return !o.told.isEmpty(); }));
            QVERIFY2(!o.told.last().contains(QLatin1String("unctions")), qPrintable(o.told.last()));
        }
    }

    // Check Compatibility for an .ods file names the slicers and timelines a workbook has, which the file does not hold.
    void checkCompatibilityNamesSlicersForAnOdsFile()
    {
        QByteArray book = buildXlsx({worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>"))});
        ExtraPart slicer;
        slicer.name = QStringLiteral("xl/slicers/slicer1.xml");
        slicer.data = "<slicers xmlns=\"http://schemas.microsoft.com/office/spreadsheetml/2009/9/main\"/>";
        slicer.contentType = QStringLiteral("application/vnd.ms-excel.slicer+xml");
        slicer.sheet = 0;
        slicer.relId = QStringLiteral("rIdSl1");
        slicer.relType = QStringLiteral("slicer");
        slicer.relTarget = QStringLiteral("../slicers/slicer1.xml");
        book = withParts(book, {slicer});
        Win o;
        QVERIFY(o.open(book, QStringLiteral("slicer.xlsx")));
        o.w.checkCompatibility(1);
        QVERIFY(spin([&] { return !o.told.isEmpty(); }));
        QVERIFY2(o.told.last().contains(QLatin1String("slicers")), qPrintable(o.told.last()));
    }

    // What the file cannot hold is said before it is written; Cancel writes nothing, and "save as .xlsx" asks for that name instead.
    void thePersonIsToldWhatTheFileCannotHold()
    {
        {
            Win o;
            QVERIFY(o.open(xlsxWithRules(), QStringLiteral("rules.xlsx")));
            o.lossAnswer = CrunchWindow::LossAnswer::Cancel;
            const QString target = o.dir.filePath(QStringLiteral("copy.xls"));
            QSignalSpy copied(&o.w, &CrunchWindow::copyExported);
            QVERIFY(o.w.saveAs(target));
            QVERIFY(spin([&] { return copied.count() > 0; }));
            QCOMPARE(copied.first().at(1).toBool(), false);
            QVERIFY2(o.told.last().contains(QLatin1String("conditional formatting")) && o.told.last().contains(QLatin1String("data validation")), qPrintable(o.told.last()));
            QVERIFY(!QFile::exists(target));
        }
        {
            Win o;
            QVERIFY(o.open(xlsxWithRules(), QStringLiteral("rules.xlsx")));
            o.lossAnswer = CrunchWindow::LossAnswer::Continue;
            const QString target = o.dir.filePath(QStringLiteral("copy.ods"));
            QSignalSpy copied(&o.w, &CrunchWindow::copyExported);
            QVERIFY(o.w.saveAs(target));
            QVERIFY(spin([&] { return copied.count() > 0; }));
            QCOMPARE(copied.first().at(1).toBool(), true);
            QVERIFY(QFile::exists(target));
        }
        {
            Win o;
            QVERIFY(o.open(xlsxWithRules(), QStringLiteral("rules.xlsx")));
            o.lossAnswer = CrunchWindow::LossAnswer::SaveXlsx;
            QSignalSpy copied(&o.w, &CrunchWindow::copyExported), saved(&o.w, &CrunchWindow::saved);
            QVERIFY(o.w.saveAs(o.dir.filePath(QStringLiteral("copy.xls"))));
            QVERIFY(spin([&] { return copied.count() > 0; }));
            QCOMPARE(copied.first().at(1).toBool(), false);
            QVERIFY(spin([&] { return saved.count() > 0; }));
            // (written beside the name asked for, with no file box)
            QVERIFY(QFile::exists(o.dir.filePath(QStringLiteral("copy.xlsx"))));
            QVERIFY(o.asked.isEmpty());
            QVERIFY(!QFile::exists(o.dir.filePath(QStringLiteral("copy.xls"))));
        }
    }

    // A copy saved as an .ods through the window reads back with each number format spelled as the workbook had it ("YYYY-MM-DD", "#0", "#0.0#"), not in the spelling
    // the data style says it in ("yyyy-mm-dd", "0", "0.0#").
    void aCopyAsOdsKeepsTheSpellingOfNumberFormats()
    {
        const QByteArray styles = stylesXml(QStringLiteral("<numFmt numFmtId=\"164\" formatCode=\"YYYY-MM-DD\"/><numFmt numFmtId=\"165\" formatCode=\"#0\"/><numFmt numFmtId=\"166\" formatCode=\"#0.0#\"/>"),
                                            QStringLiteral("<xf numFmtId=\"0\"/><xf numFmtId=\"164\" applyNumberFormat=\"1\"/><xf numFmtId=\"165\" applyNumberFormat=\"1\"/><xf numFmtId=\"166\" applyNumberFormat=\"1\"/>"));
        const QByteArray book = buildXlsx({worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\" s=\"1\"><v>44000</v></c><c r=\"B1\" s=\"2\"><v>5</v></c><c r=\"C1\" s=\"3\"><v>7</v></c></row>"))},
                                          QByteArray(), QString(), QString(), styles);
        Win o;
        QVERIFY(o.open(book, QStringLiteral("spelling.xlsx")));
        const QString target = o.dir.filePath(QStringLiteral("copy.ods"));
        QSignalSpy copied(&o.w, &CrunchWindow::copyExported);
        QVERIFY(o.w.saveAs(target, true));
        QVERIFY(spin([&] { return copied.count() > 0; }));
        QVERIFY(copied.first().at(1).toBool());
        Workbook wb;
        Sheet s;
        QVERIFY(read(target, &wb, &s));
        const QStringList want{QStringLiteral("YYYY-MM-DD"), QStringLiteral("#0"), QStringLiteral("#0.0#")};
        for (int i = 0; i < 3; ++i) {
            const std::optional<Cell> c = at(s, QString(QLatin1Char(char('A' + i))) + QLatin1Char('1'));
            QVERIFY(c.has_value());
            QCOMPARE(wb.styles().formatCode(c->style, QLocale::c()), want[i]);
        }
        QVERIFY(o.originalIsUntouched());
    }

    // The named views of the workbook are said to be left out of a copy in an older kind of file.
    void customViewsAreSaidToBeLeftOutOfACopy()
    {
        Win o;
        QVERIFY(o.open(buildXlsx({worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>1</v></c></row>"))}, QByteArray(), QString(), QString(), QByteArray(), QStringList(), QString(), QByteArray(), QString(), QList<int>(),
                                 QStringLiteral("<customWorkbookViews><customWorkbookView name=\"Plain\" guid=\"{AAAAAAAA-0000-0000-0000-000000000001}\" windowWidth=\"16000\" windowHeight=\"9000\" activeSheetId=\"1\"/></customWorkbookViews>")),
                       QStringLiteral("views.xlsx")));
        o.lossAnswer = CrunchWindow::LossAnswer::Cancel;
        const QString target = o.dir.filePath(QStringLiteral("copy.ods"));
        QSignalSpy copied(&o.w, &CrunchWindow::copyExported);
        QVERIFY(o.w.saveAs(target));
        QVERIFY(spin([&] { return copied.count() > 0; }));
        QVERIFY2(o.told.last().contains(QLatin1String("custom views")), qPrintable(o.told.last()));
        QVERIFY(!QFile::exists(target));
    }

    // The kinds of file are in the Save As dialog.
    void theSaveDialogListsTheTwoKinds()
    {
        QVERIFY(crunch::isCopyName(QStringLiteral("/a/b.XLS")));
        QVERIFY(crunch::isCopyName(QStringLiteral("/a/b.ods")));
        QVERIFY(!crunch::isCopyName(QStringLiteral("/a/b.xlsx")));
        QVERIFY(!crunch::isCopyName(QStringLiteral("/a/xls")));
        QVERIFY(crunch::copyFilters().contains(QLatin1String("*.xls")) && crunch::copyFilters().contains(QLatin1String("*.ods")));
        QCOMPARE(crunch::withPickedEnding(QStringLiteral("/a/b"), crunch::xlsFilter()), QStringLiteral("/a/b.xls"));
        QCOMPARE(crunch::withPickedEnding(QStringLiteral("/a/b"), crunch::odsFilter()), QStringLiteral("/a/b.ods"));
        QCOMPARE(crunch::withPickedEnding(QStringLiteral("/a/b.v2"), crunch::odsFilter()), QStringLiteral("/a/b.v2"));
        QVERIFY(crunch::copyWarning(QStringLiteral("xls"), {}, {}).isEmpty());
        const QString text = crunch::copyWarning(QStringLiteral("xls"), {QStringLiteral("charts"), QStringLiteral("notes")}, {QStringLiteral("1 sheets cut")});
        QVERIFY2(text.contains(QLatin1String("charts, notes")) && text.contains(QLatin1String("1 sheets cut")) && text.contains(QLatin1String(".xls")), qPrintable(text));
        for (const QString &word : {QStringLiteral("Excel"), QStringLiteral("Microsoft"), QStringLiteral("Office")}) QVERIFY(!text.contains(word));
    }
};

JP_TEST_CLASS(CrunchCopyTests)
#include "tst_crunch_copy.moc"
