// Tests of JeffWrite's Mailings tab: the recipient lists a merge reads (core/mergesource.h), the merge fields and rules (core/mergeops.h), the merge itself, envelopes and labels, and
// the merge settings kept in a .docx. Every file is built here in code.

#include "../isolatesettings.h"
#include "../withdialog.h"
#include "app/mailpreview.h"
#include "app/infopage.h"
#include "app/mergefiles.h"
#include "app/pagepaint.h"
#include "app/pageoutput.h"
#include "app/filescreen.h"
#include "app/pageview.h"
#include "app/settings.h"
#include "app/theme.h"
#include "app/writeinfo.h"
#include "app/writewindow.h"
#include "app/ribbon.h"
#include "core/appinfo.h"
#include "core/barcode.h"
#include "core/barcodeitem.h"
#include "core/editops.h"
#include "core/fonts.h"
#include "core/labelops.h"
#include "core/fieldops.h"
#include "core/mergeextras.h"
#include "core/mergeops.h"
#include "core/mergesource.h"
#include "core/pictureops.h"
#include "core/refops.h"
#include "core/writedoc.h"
#include "office/package.h"
#include "app/mergedialogs.h"
#include "io/zip.h"
#include "render/pdfpage.h"
#include "sheet/cellref.h"
#include "wml/wml.h"

#include <QCheckBox>
#include <QComboBox>
#include <QInputDialog>
#include <QDialog>
#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPointer>
#include <QRadioButton>
#include <QTableWidget>
#include <QTimer>
#include <QDir>
#include <QElapsedTimer>
#include <QDockWidget>
#include <QFile>
#include <QMenu>
#include <QRegularExpression>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QTest>

using namespace jp;
using namespace jp::write;

namespace {

QString writeFile(const QTemporaryDir &dir, const QString &name, const QByteArray &bytes)
{
    const QString path = dir.filePath(name);
    QFile f(path);
    if (f.open(QIODevice::WriteOnly)) f.write(bytes);
    return path;
}

const char kNs[] = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"";
const QString kRel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");

QByteArray run(const QByteArray &text) { return "<w:r><w:t xml:space=\"preserve\">" + text + "</w:t></w:r>"; }
QByteArray para(const QByteArray &content, const QByteArray &props = QByteArray()) { return "<w:p>" + (props.isEmpty() ? QByteArray() : "<w:pPr>" + props + "</w:pPr>") + content + "</w:p>"; }
QByteArray field(const QByteArray &code, const QByteArray &result)
{
    return "<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> " + code + " </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r>" + run(result) +
           "<w:r><w:fldChar w:fldCharType=\"end\"/></w:r>";
}

// A document of these paragraphs; `settings` is the settings part (none if empty) and `source` the target of its data source relationship.
QByteArray makeDocx(const QByteArray &body, const QByteArray &settings = QByteArray(), const QString &source = QString(), const QByteArray &exclusions = QByteArray())
{
    office::PackageWriter w;
    w.addPart(QStringLiteral("/word/document.xml"), QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n<w:document ") + kNs + "><w:body>" + body + "</w:body></w:document>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), kRel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    w.addPart(QStringLiteral("/word/styles.xml"), QByteArray("<?xml version=\"1.0\"?><w:styles ") + kNs + "><w:style w:type=\"paragraph\" w:default=\"1\" w:styleId=\"Normal\"><w:name w:val=\"Normal\"/></w:style></w:styles>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"));
    w.addRelationship(QStringLiteral("/word/document.xml"), kRel + QStringLiteral("styles"), QStringLiteral("/word/styles.xml"));
    if (!settings.isEmpty()) {
        w.addPart(QStringLiteral("/word/settings.xml"), settings, QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.settings+xml"));
        w.addRelationship(QStringLiteral("/word/document.xml"), kRel + QStringLiteral("settings"), QStringLiteral("/word/settings.xml"));
        if (!source.isEmpty()) w.addRelationshipWithId(QStringLiteral("/word/settings.xml"), QStringLiteral("rId1"), kRel + QStringLiteral("mailMergeSource"), source, true);
    }
    if (!exclusions.isEmpty()) {
        w.addPart(QStringLiteral("/word/mergeexclusions.json"), exclusions, QStringLiteral("application/json"));
        w.addRelationship(QStringLiteral("/word/document.xml"), QString(mail::kExclusionsRel), QStringLiteral("/word/mergeexclusions.json"));
    }
    return w.finish();
}

// The quit event the program is sent as it quits. Taken by the test before the program acts on it (it would end the test program), and counted; installed first, so that what a run watches for sees it first.
struct QuitTaker : QObject {
    int seen = 0;
    QuitTaker() { qApp->installEventFilter(this); }
    ~QuitTaker() override { qApp->removeEventFilter(this); }
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (o != qApp || e->type() != QEvent::Quit) return false;
        ++seen;
        return true;
    }
};
void sendQuit()
{
    QEvent quit(QEvent::Quit);
    QCoreApplication::sendEvent(qApp, &quit);
}

// A letter file with the list linked, the people in it, Bo left out by the key (the address), and the window that has opened it.
struct LetterWindow {
    QTemporaryDir dir;
    QString list, letter;
    MergeExclusions exclusions;
    std::unique_ptr<WriteWindow> window;
};

// Answers the boxes a command shows (a question with Yes, a message with OK); a dialog of another kind is closed and its name kept. The boxes the test itself answers, and the one that shows the files
// being made, are left alone.
struct Answerer {
    QStringList said, strays;
    QTimer timer;
    Answerer()
    {
        QObject::connect(&timer, &QTimer::timeout, [this] {
            QWidget *top = QApplication::activeModalWidget();
            if (!top || top->objectName() == QLatin1String("mergeFilesBox") || top->objectName() == QLatin1String("mergeFilesDialog") || top->objectName() == QLatin1String("mergeRecipientsDialog")) return;
            if (auto *box = qobject_cast<QMessageBox *>(top)) {
                said << box->text();
                if (QAbstractButton *yes = box->button(QMessageBox::Yes)) yes->click();
                else box->accept();
            } else if (auto *dialog = qobject_cast<QDialog *>(top)) {
                strays << dialog->objectName();
                dialog->reject();
            }
        });
        timer.start(20);
    }
};

QByteArray partOf(const QByteArray &zip, const QString &name)
{
    office::Package p;
    p.read(zip);
    return p.part(name);
}

bool documentHas(const QByteArray &zip, const QByteArray &what) { return partOf(zip, QStringLiteral("/word/document.xml")).contains(what); }

std::unique_ptr<WriteDoc> open(const QByteArray &zip)
{
    QString err;
    auto doc = WriteDoc::fromDocx(zip, &err);
    if (!doc) qWarning("open: %s", qPrintable(err));
    return doc;
}

MergeSource people()
{
    MergeSource m;
    m.fields = {"Title", "First Name", "Last Name", "Company", "Address Line 1", "City", "State", "ZIP Code", "Country"};
    auto add = [&](QStringList row) {
        m.rows << row;
        m.include << true;
    };
    add({"Dr.", "Mara", "Fenwick", "", "12 Harbor Way", "London", "", "N1 9GU", "United Kingdom"});
    add({"", "Nora", "Pell", "Birchline", "1 Quarry Ct", "Arlington", "VA", "22201", "United States"});
    add({"", "", "", "", "", "", "", "", ""});
    return m;
}

// A field whose code holds a field: `before`, the inner field's code, `after` (as IF "{ MERGEFIELD State }" = "VA" is stored).
QByteArray nestedField(const QByteArray &before, const QByteArray &innerCode, const QByteArray &after)
{
    return "<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> " + before + "</w:instrText></w:r>" + field(innerCode, "x") + "<w:r><w:instrText xml:space=\"preserve\">" + after +
           " </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r><w:r><w:fldChar w:fldCharType=\"end\"/></w:r>";
}

// A spreadsheet file with this sheet XML (the rows of the sheet's sheetData) and nothing else.
QByteArray makeXlsx(const QByteArray &rows)
{
    const QByteArray ns = "xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"";
    office::PackageWriter w;
    w.addPart(QStringLiteral("/xl/workbook.xml"), "<?xml version=\"1.0\"?><workbook " + ns + "><sheets><sheet name=\"Sheet1\" sheetId=\"1\" r:id=\"rId1\"/></sheets></workbook>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"));
    w.addRelationship(QStringLiteral("/"), kRel + QStringLiteral("officeDocument"), QStringLiteral("/xl/workbook.xml"));
    w.addPart(QStringLiteral("/xl/worksheets/sheet1.xml"), "<?xml version=\"1.0\"?><worksheet " + ns + "><sheetData>" + rows + "</sheetData></worksheet>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"));
    w.addRelationship(QStringLiteral("/xl/workbook.xml"), kRel + QStringLiteral("worksheet"), QStringLiteral("/xl/worksheets/sheet1.xml"));
    return w.finish();
}


// ---- workbooks with more than a first sheet (what a merge may pick of one)
QByteArray inl(const QByteArray &ref, const QByteArray &text) { return "<c r=\"" + ref + "\" t=\"inlineStr\"><is><t>" + text + "</t></is></c>"; }
QByteArray num(const QByteArray &ref, int n) { return "<c r=\"" + ref + "\"><v>" + QByteArray::number(n) + "</v></c>"; }
QByteArray rowOf(int n, const QByteArray &cells) { return "<row r=\"" + QByteArray::number(n) + "\">" + cells + "</row>"; }

// Sheet1: a title in A1, and in B3:D6 a list (Name, City, Qty; Ann, Bo, and Cy), with an empty text far off at Z60 and at F4. "Other" holds a second list. Names: List (B3:D6), and the hostile
// ones. Table: Contacts (B3:D5: the header, Ann, and Bo). `mergeCells` and `extraRows` go into Sheet1.
QByteArray makeBook(const QByteArray &mergeCells = QByteArray(), const QByteArray &extraRows = QByteArray())
{
    const QByteArray ns = "xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"";
    office::PackageWriter w;
    w.addPart(QStringLiteral("/xl/workbook.xml"),
              "<?xml version=\"1.0\"?><workbook " + ns + "><sheets><sheet name=\"Sheet1\" sheetId=\"1\" r:id=\"rId1\"/><sheet name=\"Other\" sheetId=\"2\" r:id=\"rId2\"/></sheets><definedNames>"
              "<definedName name=\"List\">Sheet1!$B$3:$D$6</definedName>"
              "<definedName name=\"Elsewhere\">[1]Sheet1!$A$1:$B$2</definedName>"
              "<definedName name=\"NoSheet\">Nowhere!$A$1:$B$2</definedName>"
              "<definedName name=\"Huge\">Sheet1!$A$1:$XFD$1048576</definedName>"
              "<definedName name=\"Beyond\">Sheet1!$A$1:$A$2000000</definedName>"
              "<definedName name=\"Calc\">Sheet1!$B$3+1</definedName>"
              "<definedName name=\"Several\">(Sheet1!$B$3:$B$4,Sheet1!$D$3:$D$4)</definedName>"
              "<definedName name=\"WholeColumn\">Sheet1!$B:$B</definedName></definedNames></workbook>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"));
    w.addRelationship(QStringLiteral("/"), kRel + QStringLiteral("officeDocument"), QStringLiteral("/xl/workbook.xml"));
    const QByteArray rows = rowOf(1, inl("A1", "Junk")) + rowOf(3, inl("B3", "Name") + inl("C3", "City") + inl("D3", "Qty")) +
                            rowOf(4, inl("B4", "Ann") + inl("C4", "Oslo") + num("D4", 5) + inl("F4", "")) + rowOf(5, inl("B5", "Bo") + inl("C5", "Rome") + num("D5", 12)) +
                            rowOf(6, inl("B6", "Cy") + inl("C6", "Lima") + num("D6", 7)) + extraRows + rowOf(60, inl("Z60", ""));
    w.addPart(QStringLiteral("/xl/worksheets/sheet1.xml"),
              "<?xml version=\"1.0\"?><worksheet " + ns + "><sheetData>" + rows + "</sheetData>" + mergeCells + "<tableParts count=\"1\"><tablePart r:id=\"rId1\"/></tableParts></worksheet>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"));
    w.addRelationship(QStringLiteral("/xl/workbook.xml"), kRel + QStringLiteral("worksheet"), QStringLiteral("/xl/worksheets/sheet1.xml"));
    w.addPart(QStringLiteral("/xl/worksheets/sheet2.xml"), "<?xml version=\"1.0\"?><worksheet " + ns + "><sheetData>" + rowOf(1, inl("A1", "Name")) + rowOf(2, inl("A2", "Zed")) + "</sheetData></worksheet>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"));
    w.addRelationship(QStringLiteral("/xl/workbook.xml"), kRel + QStringLiteral("worksheet"), QStringLiteral("/xl/worksheets/sheet2.xml"));
    w.addPart(QStringLiteral("/xl/tables/table1.xml"),
              "<?xml version=\"1.0\"?><table " + ns + " id=\"1\" name=\"Contacts\" displayName=\"Contacts\" ref=\"B3:D5\"><tableColumns count=\"3\"><tableColumn id=\"1\" name=\"Name\"/>"
              "<tableColumn id=\"2\" name=\"City\"/><tableColumn id=\"3\" name=\"Qty\"/></tableColumns></table>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.table+xml"));
    w.addRelationshipWithId(QStringLiteral("/xl/worksheets/sheet1.xml"), QStringLiteral("rId1"), kRel + QStringLiteral("table"), QStringLiteral("/xl/tables/table1.xml"), false);
    return w.finish();
}

// The same list as an .ods: a title in A1, the list in B3:D6 (Name, City, Qty; Ann, Bo, Cy), and the name List.
QByteArray makeOds()
{
    auto text = [](const QByteArray &t) { return "<table:table-cell office:value-type=\"string\"><text:p>" + t + "</text:p></table:table-cell>"; };
    auto number = [](int n) { return "<table:table-cell office:value-type=\"float\" office:value=\"" + QByteArray::number(n) + "\"><text:p>" + QByteArray::number(n) + "</text:p></table:table-cell>"; };
    const QByteArray none = "<table:table-cell/>";
    auto line = [&](const QByteArray &a, const QByteArray &b, const QByteArray &c) { return "<table:table-row>" + none + a + b + c + "</table:table-row>"; };
    const QByteArray content =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?><office:document-content xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" xmlns:table=\"urn:oasis:names:tc:opendocument:xmlns:table:1.0\" "
        "xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" office:version=\"1.2\"><office:body><office:spreadsheet><table:table table:name=\"Sheet1\">"
        "<table:table-row>" + text("Junk") + "</table:table-row><table:table-row>" + none + "</table:table-row>" +
        line(text("Name"), text("City"), text("Qty")) + line(text("Ann"), text("Oslo"), number(5)) + line(text("Bo"), text("Rome"), number(12)) + line(text("Cy"), text("Lima"), number(7)) +
        "</table:table><table:named-expressions><table:named-range table:name=\"List\" table:base-cell-address=\"$Sheet1.$B$3\" table:cell-range-address=\"$Sheet1.$B$3:.$D$6\"/></table:named-expressions>"
        "</office:spreadsheet></office:body></office:document-content>";
    jp::ZipWriter z;
    z.add(QStringLiteral("mimetype"), QByteArray("application/vnd.oasis.opendocument.spreadsheet"));
    z.add(QStringLiteral("content.xml"), content);
    z.add(QStringLiteral("META-INF/manifest.xml"), QByteArray("<?xml version=\"1.0\"?><manifest:manifest xmlns:manifest=\"urn:oasis:names:tc:opendocument:xmlns:manifest:1.0\" manifest:version=\"1.2\">"
                                                           "<manifest:file-entry manifest:full-path=\"/\" manifest:media-type=\"application/vnd.oasis.opendocument.spreadsheet\"/>"
                                                           "<manifest:file-entry manifest:full-path=\"content.xml\" manifest:media-type=\"text/xml\"/></manifest:manifest>"));
    return z.finish();
}

SheetPick pickOf(const QString &sheet, const QString &range, const QString &name = QString(), bool headers = true)
{
    SheetPick p;
    p.sheet = sheet;
    p.range = range;
    p.name = name;
    p.firstRowHeaders = headers;
    return p;
}

// The data of every barcode picture of the text, in order.
QStringList barcodeDataOf(WriteDoc &doc)
{
    QStringList out;
    for (int i = 0; i + 1 < doc.story()->characterCount(); ++i)
        if (isPictureAt(doc.story(), i)) {
            const QJsonObject b = pictureAt(doc, doc.story(), i).barcode;
            if (!b.isEmpty()) out << b.value(QLatin1String("data")).toString();
        }
    return out;
}

// A document with "Code: " and a barcode of the column Name, as the field a template holds.
QByteArray barcodeLetter(const QByteArray &typeAndSwitches)
{
    return makeDocx(para(run("Code: ") + "<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> DISPLAYBARCODE \"</w:instrText></w:r>" + field("MERGEFIELD Name", "x") +
                         "<w:r><w:instrText xml:space=\"preserve\">\" " + typeAndSwitches + " </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r>" + run("sample") +
                         "<w:r><w:fldChar w:fldCharType=\"end\"/></w:r>"));
}

MergeSource threePeople()
{
    MergeSource m;
    m.fields = {"Name", "Email"};
    for (const QStringList &r : {QStringList{"Ann", "ann@example.com"}, QStringList{"Bo", "bo@example.com"}, QStringList{"Cy", "cy@example.com"}}) {
        m.rows << r;
        m.include << true;
    }
    return m;
}

bool isShade(const QImage &image, int x, int y)
{
    if (x >= image.width()) return false;
    const QColor c = image.pixelColor(x, y);
    return c.red() == 227 && c.green() == 227 && c.blue() == 227;
}

QString textOf(WriteDoc &doc)
{
    QString t = doc.story()->toPlainText();
    t.replace(QChar::LineSeparator, QLatin1Char('/')).replace(QChar::ParagraphSeparator, QLatin1Char('|')).replace(QLatin1Char('\n'), QLatin1Char('|'));
    return t;
}

} // namespace

struct ObserverGuard {
    ~ObserverGuard() { write::setPaintObserver(nullptr); }
};

namespace {

// How many 6-pixel squares of two pictures of the same size have ink (a dark, opaque pixel) in one and not the other, and how many the first has ink in.
int squaresDiffering(const QImage &a, const QImage &b, int *inkedOfA)
{
    const int across = a.width() / 6 + 1;
    QVector<char> inA(across * (a.height() / 6 + 1), 0), inB = inA;
    auto ink = [](const QImage &img, int x, int y) { const QRgb c = img.pixel(x, y); return qAlpha(c) > 128 && qGray(c) < 128; };
    for (int y = 0; y < a.height() && y < b.height(); ++y)
        for (int x = 0; x < a.width() && x < b.width(); ++x) {
            if (ink(a, x, y)) inA[y / 6 * across + x / 6] = 1;
            if (ink(b, x, y)) inB[y / 6 * across + x / 6] = 1;
        }
    int inked = 0, differ = 0;
    for (int i = 0; i < inA.size(); ++i) {
        inked += inA[i];
        differ += inA[i] != inB[i];
    }
    if (inkedOfA) *inkedOfA = inked;
    return differ;
}

} // namespace

class MailTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void initTestCase()
    {
        Q_INIT_RESOURCE(resources);
        Q_INIT_RESOURCE(write);
        setAppInfo(writeAppInfo());
        jp::initCore();
    }
    void cleanupTestCase() { QVERIFY(jptest::settingsStayInTheRunsFolder()); }

    void aCsvListHasColumnsRowsAndQuotedCells()
    {
        QTemporaryDir dir;
        const QString path = writeFile(dir, "list.csv", "First Name,Last Name,Notes\r\nAda,Fenwick,\"likes \"\"maths\"\", and poems\"\r\nGrace,Pell\r\n");
        MergeSource m;
        QString error;
        QVERIFY2(loadMergeSource(path, &m, &error), qPrintable(error));
        QCOMPARE(m.fields, (QStringList{"First Name", "Last Name", "Notes"}));
        QCOMPARE(m.rows.size(), 2);
        QCOMPARE(m.value(0, "Notes"), QStringLiteral("likes \"maths\", and poems"));
        QCOMPARE(m.value(1, "Notes"), QString());   // (a short row is padded)
        QCOMPARE(m.includedRows(), (QVector<int>{0, 1}));
    }

    void aTabSeparatedListIsRecognized()
    {
        QTemporaryDir dir;
        const QString path = writeFile(dir, "list.txt", "Name\tCity\nAda\tLondon\n");
        MergeSource m;
        QVERIFY(loadMergeSource(path, &m, nullptr));
        QCOMPARE(m.fields, (QStringList{"Name", "City"}));
        QCOMPARE(m.value(0, "City"), QStringLiteral("London"));
    }

    void anOpenDocumentSpreadsheetIsReadWithItsNumberFormats()
    {
        QTemporaryDir dir;
        const QByteArray fods =
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
            "<office:document xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" xmlns:table=\"urn:oasis:names:tc:opendocument:xmlns:table:1.0\" "
            "xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" xmlns:style=\"urn:oasis:names:tc:opendocument:xmlns:style:1.0\" "
            "xmlns:number=\"urn:oasis:names:tc:opendocument:xmlns:datastyle:1.0\" xmlns:fo=\"urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0\" "
            "office:version=\"1.2\" office:mimetype=\"application/vnd.oasis.opendocument.spreadsheet\">"
            "<office:automatic-styles><number:number-style style:name=\"N5\"><number:number number:decimal-places=\"0\" number:min-integer-digits=\"5\"/></number:number-style>"
            "<style:style style:name=\"zip\" style:family=\"table-cell\" style:data-style-name=\"N5\"/></office:automatic-styles>"
            "<office:body><office:spreadsheet><table:table table:name=\"Sheet1\">"
            "<table:table-row><table:table-cell office:value-type=\"string\"><text:p>Name</text:p></table:table-cell><table:table-cell office:value-type=\"string\"><text:p>ZIP Code</text:p></table:table-cell></table:table-row>"
            "<table:table-row><table:table-cell office:value-type=\"string\"><text:p>Mara</text:p></table:table-cell><table:table-cell table:style-name=\"zip\" office:value-type=\"float\" office:value=\"2134\"><text:p>02134</text:p></table:table-cell></table:table-row>"
            "</table:table></office:spreadsheet></office:body></office:document>";
        const QString path = writeFile(dir, "list.fods", fods);
        MergeSource m;
        QString error;
        QVERIFY2(loadMergeSource(path, &m, &error), qPrintable(error));
        QCOMPARE(m.fields, (QStringList{"Name", "ZIP Code"}));
        QCOMPARE(m.value(0, "ZIP Code"), QStringLiteral("02134"));
    }

    void anAddressBlockLeavesOutEmptyLinesAndTheCommasRoundThem()
    {
        const MergeSource m = people();
        const QHash<QString, QString> none;
        QCOMPARE(mail::addressBlockText(m, 0, none, QString()), QStringLiteral("Dr. Mara Fenwick\u2028" "12 Harbor Way\u2028" "London N1 9GU\u2028" "United Kingdom"));
        QCOMPARE(mail::addressBlockText(m, 1, none, QString()), QStringLiteral("Nora Pell\u2028" "Birchline\u2028" "1 Quarry Ct\u2028" "Arlington, VA 22201\u2028" "United States"));
        // A country that is the home one is not written.
        QCOMPARE(mail::addressBlockText(m, 1, none, QString(), QStringLiteral("united states")), QStringLiteral("Nora Pell\u2028" "Birchline\u2028" "1 Quarry Ct\u2028" "Arlington, VA 22201"));
        QCOMPARE(mail::addressBlockText(m, 2, none, QString()), QString());
        // Match Fields: a column the usual names don't find.
        MergeSource odd;
        odd.fields = {"Who", "Street"};
        odd.rows << QStringList{"Mara Fenwick", "1 Way"};
        odd.include << true;
        QHash<QString, QString> map;
        map.insert(QStringLiteral("First"), QStringLiteral("Who"));
        QCOMPARE(mail::addressBlockText(odd, 0, map, QString()), QStringLiteral("Mara Fenwick\u2028" "1 Way"));
    }

    void aGreetingLineFallsBackWhereTheRecordHasNoName()
    {
        const MergeSource m = people();
        const QHash<QString, QString> none;
        const QString fallback = QStringLiteral("Dear Sir or Madam,");
        QCOMPARE(mail::greetingText(m, 0, none, QStringLiteral("Dear {Title} {Last},"), fallback), QStringLiteral("Dear Dr. Fenwick,"));
        QCOMPARE(mail::greetingText(m, 1, none, QStringLiteral("Dear {Title} {Last},"), fallback), QStringLiteral("Dear Nora Pell,"));   // (no title: the default format uses the first name)
        QCOMPARE(mail::greetingText(m, 1, none, QStringLiteral("To {Title} {Last}:"), fallback), QStringLiteral("To Pell:"));   // (a format that was chosen is kept)
        QCOMPARE(mail::greetingText(m, 1, none, QStringLiteral("Hello {First}!"), fallback), QStringLiteral("Hello Nora!"));
        QCOMPARE(mail::greetingText(m, 2, none, QStringLiteral("Dear {Title} {Last},"), fallback), fallback);
    }

    void aMergeFieldTakesTextBeforeAndAfterOnlyWhereThereIsAValue()
    {
        const MergeSource m = people();
        const QHash<QString, QString> none;
        const QVector<int> rows{0, 1, 2};
        mail::Evaluator ev(m, none, rows);
        auto answer = [&](const QString &code) { return ev.answer(fields::parseCode(code)).value_or(QStringLiteral("none")); };
        QCOMPARE(answer(QStringLiteral("MERGEFIELD First_Name")), QStringLiteral("Mara"));
        QCOMPARE(answer(QStringLiteral("MERGEFIELD \"First Name\" \\* Upper")), QStringLiteral("MARA"));
        QCOMPARE(answer(QStringLiteral("MERGEFIELD Title \\b \"<\" \\f \"> \"")), QStringLiteral("<Dr.> "));
        QCOMPARE(answer(QStringLiteral("MERGEFIELD Nothing")), QString());
        ev.position = 2;
        QCOMPARE(answer(QStringLiteral("MERGEFIELD Title \\b \"<\" \\f \"> \"")), QString());
        QCOMPARE(answer(QStringLiteral("MERGEREC")), QStringLiteral("3"));
    }

    void aMergeMakesACopyOfTheTextForEachRecord()
    {
        const QByteArray zip = makeDocx(para(run("Dear ") + field("MERGEFIELD First_Name", "\xC2\xAB" "First Name\xC2\xBB") + run(",")) + para(run("Hello again")));
        auto doc = open(zip);
        QVERIFY(doc);
        MergeSource m = people();
        m.include[1] = false;   // (excluded)
        mail::MergeOptions options;
        QString error;
        const QString before = textOf(*doc);
        auto merged = mail::mergeToDocument(*doc, m, {}, options, &error);
        QVERIFY2(merged, qPrintable(error));
        QCOMPARE(textOf(*merged), QStringLiteral("Dear Mara,|Hello again|Dear ,|Hello again"));
        // Each record after the first begins a page; the original is as it was.
        int breaks = 0;
        for (QTextBlock b = merged->story()->begin(); b.isValid(); b = b.next()) breaks += (b.blockFormat().pageBreakPolicy() & QTextFormat::PageBreak_AlwaysBefore) != 0;
        QCOMPARE(breaks, 1);
        QCOMPARE(textOf(*doc), before);
        // The merged document saves and opens again with the same text.
        auto again = open(merged->toDocx());
        QVERIFY(again);
        QCOMPARE(textOf(*again), textOf(*merged));
    }

    // A barcode whose value is a merge field: each record's picture holds its own value, so the three codes differ.
    void aMergeMakesABarcodeForEachRecord()
    {
        auto doc = open(barcodeLetter("CODE128 \\s 100 \\t"));
        QVERIFY(doc);
        mail::MergeOptions options;
        QString error;
        auto merged = mail::mergeToDocument(*doc, threePeople(), {}, options, &error);
        QVERIFY2(merged, qPrintable(error));
        QCOMPARE(barcodeDataOf(*merged), (QStringList{"Ann", "Bo", "Cy"}));
        QCOMPARE(textOf(*merged).count(QStringLiteral("Code: ")), 3);
        QVERIFY(!textOf(*merged).contains(QStringLiteral("sample")));
        const QJsonObject a{{"type", 4}, {"data", "Ann"}}, b{{"type", 4}, {"data", "Bo"}};
        QVERIFY(barcodeLayout(a).bars != barcodeLayout(b).bars);
        // Saved and opened again, the merged document still holds the three barcodes.
        auto again = open(merged->toDocx());
        QVERIFY(again);
        QCOMPARE(barcodeDataOf(*again), (QStringList{"Ann", "Bo", "Cy"}));
        // The text of an email merge has the value in place of the picture.
        const QStringList texts = mail::mergeToTexts(*doc, threePeople(), {}, options, &error);
        QCOMPARE(texts, (QStringList{"Code: Ann", "Code: Bo", "Code: Cy"}));
    }

    // A value the code can't hold gets a clear message in the text, not a bad code; the other records are unharmed.
    void aValueTheCodeCannotHoldShowsAMessage()
    {
        auto doc = open(barcodeLetter("CODE128"));
        QVERIFY(doc);
        MergeSource m;
        m.fields = {"Name"};
        for (const char *v : {"A1", "Z\xC3\xA9", "B2"}) {
            m.rows << QStringList{QString::fromUtf8(v)};
            m.include << true;
        }
        mail::MergeOptions options;
        auto merged = mail::mergeToDocument(*doc, m, {}, options);
        QVERIFY(merged);
        QCOMPARE(barcodeDataOf(*merged), (QStringList{"A1", "B2"}));
        QVERIFY2(textOf(*merged).contains(QStringLiteral("Code 128 holds")), qPrintable(textOf(*merged)));
        // An empty value makes no barcode and no message.
        m.rows[0] = QStringList{QString()};
        auto empty = mail::mergeToDocument(*doc, m, {}, options);
        QVERIFY(empty);
        QCOMPARE(barcodeDataOf(*empty), (QStringList{"B2"}));
    }

    // Insert Barcode on a merge field: the field is saved in the file as a field, and merges to a code for each record.
    void aBarcodeFieldIsSavedAndMerges()
    {
        auto doc = open(makeDocx(para(run("Code: "))));
        QVERIFY(doc);
        QTextCursor c(doc->story());
        c.movePosition(QTextCursor::EndOfBlock);
        const QJsonObject settings{{"type", int(barcode::Type::Qr)}, {"data", "x"}, {"qrLevel", 2}};
        QVERIFY(mail::insertBarcodeField(*doc, c, QStringLiteral("Name"), settings));
        const QByteArray saved = doc->toDocx();
        QVERIFY(documentHas(saved, "DISPLAYBARCODE"));
        QVERIFY(documentHas(saved, "MERGEFIELD Name"));
        auto reopened = open(saved);
        QVERIFY(reopened);
        mail::MergeOptions options;
        auto merged = mail::mergeToDocument(*reopened, threePeople(), {}, options);
        QVERIFY(merged);
        QCOMPARE(barcodeDataOf(*merged), (QStringList{"Ann", "Bo", "Cy"}));
        QVERIFY(merged->story()->toPlainText().contains(QStringLiteral("Code: ")));
        // (QR, at the level asked for.)
        for (int i = 0; i + 1 < merged->story()->characterCount(); ++i)
            if (isPictureAt(merged->story(), i)) {
                const QJsonObject b = pictureAt(*merged, merged->story(), i).barcode;
                QCOMPARE(b.value(QLatin1String("type")).toInt(), int(barcode::Type::Qr));
                QCOMPARE(b.value(QLatin1String("qrLevel")).toInt(), 2);
            }
    }

    // The barcode fields of the text are listed with the value their result shows (a sample where it shows none the code can hold), and one is changed to another type or look as one step that undoes;
    // a field as it is made (one character) and as a file has it (marks, with the merge field inside) are both changed; saved, opened, and saved again, it is the same.
    void aBarcodeFieldIsListedChangedAndKept()
    {
        auto doc = open(makeDocx(para(run("Code: "))));
        QVERIFY(doc);
        QTextCursor c(doc->story());
        c.movePosition(QTextCursor::EndOfBlock);
        QVERIFY(mail::insertBarcodeField(*doc, c, QStringLiteral("Name"), QJsonObject{{"type", int(barcode::Type::Qr)}, {"data", "x"}, {"qrLevel", 2}}));
        QVector<mail::BarcodeField> list = mail::barcodeFields(*doc);
        QCOMPARE(list.size(), 1);
        QCOMPARE(list[0].column, QStringLiteral("Name"));
        QCOMPARE(list[0].settings.value(QLatin1String("type")).toInt(), int(barcode::Type::Qr));
        QCOMPARE(list[0].settings.value(QLatin1String("qrLevel")).toInt(), 2);
        QVERIFY(list[0].sample);   // (the field shows its name, not a value)
        QVERIFY(barcodeLayout(list[0].settings).error.isEmpty());
        QVERIFY(list[0].from >= 0 && list[0].to > list[0].from);
        QVERIFY(mail::barcodeFieldAt(*doc, list[0].begin).has_value());
        QVERIFY(!mail::barcodeFieldAt(*doc, 0).has_value());
        // Another type and look.
        const QJsonObject code39{{"type", int(barcode::Type::Code39)}, {"data", "x"}, {"magnification", 150}, {"text", true}};
        QVERIFY(mail::changeBarcodeField(*doc, list[0].begin, code39));
        list = mail::barcodeFields(*doc);
        QCOMPARE(list.size(), 1);
        QCOMPARE(list[0].column, QStringLiteral("Name"));
        QCOMPARE(list[0].settings.value(QLatin1String("type")).toInt(), int(barcode::Type::Code39));
        QCOMPARE(list[0].settings.value(QLatin1String("magnification")).toInt(), 150);
        QVERIFY(list[0].settings.value(QLatin1String("text")).toBool());
        QVERIFY(!mail::changeBarcodeField(*doc, list[0].begin, QJsonObject()));
        QVERIFY(!mail::changeBarcodeField(*doc, 0, code39));
        // One step: Undo brings the QR code back.
        doc->undo();
        list = mail::barcodeFields(*doc);
        QCOMPARE(list.size(), 1);
        QCOMPARE(list[0].settings.value(QLatin1String("type")).toInt(), int(barcode::Type::Qr));
        doc->redo();
        QCOMPARE(mail::barcodeFields(*doc).value(0).settings.value(QLatin1String("type")).toInt(), int(barcode::Type::Code39));
        // Saved, opened, and saved again: the same field, and the same bytes from then on.
        const QByteArray first = doc->toDocx();
        QVERIFY(documentHas(first, "CODE39"));
        auto reopened = open(first);
        QVERIFY(reopened);
        list = mail::barcodeFields(*reopened);
        QCOMPARE(list.size(), 1);
        QCOMPARE(list[0].column, QStringLiteral("Name"));
        QCOMPARE(list[0].settings.value(QLatin1String("type")).toInt(), int(barcode::Type::Code39));
        QCOMPARE(list[0].settings.value(QLatin1String("magnification")).toInt(), 150);
        const QByteArray second = reopened->toDocx();
        auto again = open(second);
        QVERIFY(again);
        QCOMPARE(again->toDocx(), second);
        QCOMPARE(mail::barcodeFields(*again).value(0).settings, list[0].settings);
        // The field as a file has it (marks, with the merge field in its code) is changed too.
        QVERIFY(mail::changeBarcodeField(*reopened, list[0].begin, QJsonObject{{"type", int(barcode::Type::Code128)}, {"data", "x"}}));
        const QVector<mail::BarcodeField> now = mail::barcodeFields(*reopened);
        QCOMPARE(now.size(), 1);
        QCOMPARE(now[0].column, QStringLiteral("Name"));
        QCOMPARE(now[0].settings.value(QLatin1String("type")).toInt(), int(barcode::Type::Code128));
        QVERIFY(documentHas(reopened->toDocx(), "CODE128"));
        QVERIFY(documentHas(reopened->toDocx(), "MERGEFIELD Name"));
    }

    // What a barcode field shows is its result, drawn as a code when the code can hold it; where it can't (or the result is the field's name), a sample of the type stands in.
    void aBarcodeFieldShowsItsResultOrASample()
    {
        auto doc = open(barcodeLetter("CODE128 \\s 100 \\t"));   // (its result is "sample")
        QVERIFY(doc);
        QVector<mail::BarcodeField> list = mail::barcodeFields(*doc);
        QCOMPARE(list.size(), 1);
        QVERIFY(!list[0].sample);
        QCOMPARE(list[0].settings.value(QLatin1String("data")).toString(), QStringLiteral("sample"));
        auto ean = open(barcodeLetter("EAN13 \\s 100"));   // ("sample" is no EAN-13)
        QVERIFY(ean);
        list = mail::barcodeFields(*ean);
        QCOMPARE(list.size(), 1);
        QVERIFY(list[0].sample);
        QVERIFY(barcodeLayout(list[0].settings).error.isEmpty());
        QCOMPARE(list[0].settings.value(QLatin1String("type")).toInt(), int(barcode::Type::Ean13));
    }

    // The editor draws the bars where the field is (not its name), and a double click, or Edit Barcode in the right-click menu, opens the barcode dialog to change it.
    void theEditorDrawsABarcodeFieldAndEditsItAgain()
    {
        auto doc = open(barcodeLetter("CODE128 \\s 100"));
        QVERIFY(doc);
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(std::move(doc), QString());
        const int begin = mail::barcodeFields(*w.document()).value(0).begin;
        QVERIFY(begin >= 0);
        QRect box;
        QTRY_VERIFY(w.view()->barcodeFieldRect(begin, &box));
        QVERIFY(box.width() > 20 && box.height() > 5);
        QCOMPARE(w.view()->barcodeFieldAtPoint(box.center()), begin);
        QCOMPARE(w.view()->barcodeFieldAtPoint(QPoint(2, 2)), -1);
        // Bars: the same pattern of dark and light at two heights of the box (the bars run its height; lettering would not repeat), changing across it many times. The box is in the window's
        // units; the picture of it is in device pixels.
        auto bars = [&](int *changes, int *matching, int *total) {
            const QImage image = w.view()->viewport()->grab().toImage();
            const double r = image.devicePixelRatio() > 0 ? w.view()->viewport()->devicePixelRatioF() : 1.0;
            const QRect b(QPointF(box.left() * r, box.top() * r).toPoint(), QSizeF(box.width() * r, box.height() * r).toSize());
            const int y1 = b.top() + b.height() / 4, y2 = b.top() + b.height() * 3 / 4;
            *changes = *matching = *total = 0;
            int last = -1;
            for (int x = b.left() + 2; x < b.right() - 2; ++x) {
                const bool d1 = qGray(image.pixel(x, y1)) < 128, d2 = qGray(image.pixel(x, y2)) < 128;
                ++*total;
                *matching += d1 == d2;
                if (last >= 0 && int(d1) != last) ++*changes;
                last = d1;
            }
        };
        int changes = 0, matching = 0, total = 0;
        QTRY_VERIFY((bars(&changes, &matching, &total), total > 10 && changes >= 10 && matching * 100 >= total * 95));
        // A double click opens the barcode dialog on it: the type there is changed and the field has it.
        auto changeType = [&](barcode::Type type) {
            return [type](QDialog *d) {
                auto *types = d->findChild<QComboBox *>();
                QVERIFY(types);
                types->setCurrentIndex(int(type));
            };
        };
        withDialog([&] { QTest::mouseDClick(w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, box.center()); }, QStringLiteral("barcodeDialog"), changeType(barcode::Type::Code39));
        QCOMPARE(mail::barcodeFields(*w.document()).value(0).settings.value(QLatin1String("type")).toInt(), int(barcode::Type::Code39));
        QVERIFY(documentHas(w.document()->toDocx(), "CODE39"));
        // Cancelling changes nothing.
        QTRY_VERIFY(w.view()->barcodeFieldRect(mail::barcodeFields(*w.document()).value(0).begin, &box));
        withDialog([&] { QTest::mouseDClick(w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, box.center()); }, QStringLiteral("barcodeDialog"), changeType(barcode::Type::Qr), false);
        QCOMPARE(mail::barcodeFields(*w.document()).value(0).settings.value(QLatin1String("type")).toInt(), int(barcode::Type::Code39));
        // The right-click menu on the field has Edit Barcode.
        QTextCursor in(w.document()->story());
        in.setPosition(mail::barcodeFields(*w.document()).value(0).from);
        w.view()->setCursor(in);
        w.refreshNow();
        QMenu menu;
        w.fillContextMenu(menu);
        QAction *edit = nullptr;
        for (QAction *a : menu.actions())
            if (a->objectName() == QLatin1String("ctx.editBarcode")) edit = a;
        QVERIFY(edit);
        QCOMPARE(edit->text(), QStringLiteral("Edit Barcode\u2026"));
        withDialog([&] { edit->trigger(); }, QStringLiteral("barcodeDialog"), changeType(barcode::Type::Qr));
        QCOMPARE(mail::barcodeFields(*w.document()).value(0).settings.value(QLatin1String("type")).toInt(), int(barcode::Type::Qr));
    }

    // A value of megabytes is not hashed or encoded: it is shown as the sample, for every type.
    void aHugeBarcodeFieldValueIsNotEncoded()
    {
        const QByteArray huge(3 * 1024 * 1024, 'A');
        for (const char *type : {"CODE128", "QR", "EAN13", "CODE39"}) {
            auto doc = open(makeDocx(para(run("x") + "<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> DISPLAYBARCODE \"</w:instrText></w:r>" +
                                            field("MERGEFIELD Name", "x") + "<w:r><w:instrText xml:space=\"preserve\">\" " + type + " \\s 100 </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r>" +
                                            run(huge) + "<w:r><w:fldChar w:fldCharType=\"end\"/></w:r>")));
            QVERIFY(doc);
            const QVector<mail::BarcodeField> list = mail::barcodeFields(*doc);   // (counted, not timed: a value that was encoded would not be the sample, and its data would hold the value)
            QCOMPARE(list.size(), 1);
            QVERIFY(list[0].sample);
            QVERIFY(list[0].settings.value(QLatin1String("data")).toString().size() < 100);
        }
    }

    // Other switches and words of the field stay when its type and look are changed; a field with no merge field in it is listed but is not editable.
    void changingABarcodeFieldKeepsWhatTheDialogDoesNotOwn()
    {
        auto doc = open(barcodeLetter("CODE128 \\s 100 \\b 5 \\d"));
        QVERIFY(doc);
        QVector<mail::BarcodeField> list = mail::barcodeFields(*doc);
        QCOMPARE(list.size(), 1);
        QVERIFY(list[0].editable);
        QVERIFY(mail::changeBarcodeField(*doc, list[0].begin, QJsonObject{{"type", int(barcode::Type::Qr)}, {"data", "x"}}));
        const QString code = fieldCodeAt(*doc, mail::barcodeFields(*doc).value(0).begin);
        QVERIFY2(code.contains(QStringLiteral("\\b 5 \\d")), qPrintable(code));
        QVERIFY(code.contains(QStringLiteral("QR")));
        QVERIFY(!code.contains(QStringLiteral("CODE128")));
        auto fixed = open(makeDocx(para(field("DISPLAYBARCODE \"12345\" CODE128", "12345"))));
        QVERIFY(fixed);
        list = mail::barcodeFields(*fixed);
        QCOMPARE(list.size(), 1);
        QVERIFY(!list[0].editable);
        QVERIFY(!mail::changeBarcodeField(*fixed, list[0].begin, QJsonObject{{"type", int(barcode::Type::Qr)}, {"data", "x"}}));
    }

    // A field kept as one w:fldSimple element is listed, changed, saved, and opened again.
    void aSimpleBarcodeFieldIsChangedAndKept()
    {
        auto doc = open(makeDocx(para(run("Code: ") + "<w:fldSimple w:instr=\" DISPLAYBARCODE &quot;MERGEFIELD Name&quot; CODE128 \\s 100 \"><w:r><w:t>sample</w:t></w:r></w:fldSimple>")));
        QVERIFY(doc);
        QVector<mail::BarcodeField> list = mail::barcodeFields(*doc);
        QCOMPARE(list.size(), 1);
        QVERIFY(list[0].editable);
        QCOMPARE(list[0].column, QStringLiteral("Name"));
        QVERIFY(mail::changeBarcodeField(*doc, list[0].begin, QJsonObject{{"type", int(barcode::Type::Qr)}, {"data", "x"}}));
        list = mail::barcodeFields(*doc);
        QCOMPARE(list.size(), 1);
        QCOMPARE(list[0].settings.value(QLatin1String("type")).toInt(), int(barcode::Type::Qr));
        QVERIFY(doc->story()->toPlainText().contains(QStringLiteral("Code: ")));
        const QByteArray first = doc->toDocx();
        auto reopened = open(first);
        QVERIFY(reopened);
        list = mail::barcodeFields(*reopened);
        QCOMPARE(list.size(), 1);
        QCOMPARE(list[0].column, QStringLiteral("Name"));
        QCOMPARE(list[0].settings.value(QLatin1String("type")).toInt(), int(barcode::Type::Qr));
        const QByteArray second = reopened->toDocx();
        QCOMPARE(open(second)->toDocx(), second);
    }

    // The fields are found again only when an edit touches one; the bars of a field are made once however often the page is drawn; and only the fields of the page being drawn are measured.
    void barcodeFieldsAreNotFoundOrEncodedAgainForEveryEdit()
    {
        QByteArray body;
        for (int i = 0; i < 40; ++i) {
            QByteArray line = run("Row " + QByteArray::number(i) + " ");
            for (int k = 0; k < 6; ++k) line += field("DISPLAYBARCODE \"MERGEFIELD Name\" CODE128 \\s 100", "v" + QByteArray::number(i * 10 + k)) + run(" ");
            body += para(line);
        }
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1000, 900);
        w.show();
        w.setDocument(std::move(doc), QString());
        QRect first;
        QTRY_VERIFY(w.view()->barcodeFieldRect(mail::barcodeFields(*w.document()).value(0).begin, &first));
        auto paint = [&] { w.view()->viewport()->update(); return w.view()->viewport()->grab().toImage(); };
        paint();
        paint();
        const int scans = PageView::barcodeScansForTest(), encodes = barcodeEncodes();
        // The page is drawn again: nothing is encoded again, though more fields are drawn than the encoder's own cache holds.
        paint();
        QCOMPARE(barcodeEncodes(), encodes);
        QCOMPARE(PageView::barcodeScansForTest(), scans);
        // Typing in a line that has no field: no new search for the fields, none encoded again, and the fields after it are where they are.
        QTextCursor c(w.document()->story());
        c.setPosition(2);
        c.insertText(QStringLiteral("xyz"));
        QRect box;
        paint();
        QCOMPARE(PageView::barcodeScansForTest(), scans);
        QCOMPARE(barcodeEncodes(), encodes);
        const QVector<mail::BarcodeField> now = mail::barcodeFields(*w.document());
        QVERIFY(w.view()->barcodeFieldRect(now.value(5).begin, &box));
        // Typing in a field's result finds them again.
        QTextCursor in(w.document()->story());
        in.setPosition(now[0].from);
        in.insertText(QStringLiteral("9"));
        paint();
        QVERIFY(PageView::barcodeScansForTest() > scans);
        // Only the fields of the page drawn are measured (the pages have 40 lines of six: far fewer than all of them are on the first).
        const int boxes = PageView::barcodeBoxesForTest();
        paint();
        QVERIFY2(PageView::barcodeBoxesForTest() - boxes <= 240, qPrintable(QString::number(PageView::barcodeBoxesForTest() - boxes)));
    }

    // A barcode field as the program puts it in (one character) is drawn as bars too.
    void aBarcodeFieldJustPutInIsDrawn()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        QTextCursor c = w.view()->cursor();
        QVERIFY(mail::insertBarcodeField(*w.document(), c, QStringLiteral("Name"), QJsonObject{{"type", int(barcode::Type::Qr)}, {"data", "x"}}));
        w.refreshNow();
        QRect box;
        QTRY_VERIFY(w.view()->barcodeFieldRect(mail::barcodeFields(*w.document()).value(0).begin, &box));
        QVERIFY(box.width() > 5 && box.height() > 5);
        const QImage image = w.view()->viewport()->grab().toImage();
        int dark = 0;
        for (int y = box.top() + 1; y < box.bottom(); ++y)
            for (int x = box.left() + 1; x < box.right(); ++x) dark += qGray(image.pixel(x, y)) < 60;
        QVERIFY(dark > 20);
    }

    // A merge makes at most so many barcodes (the limit set here is smaller than the real one, kMostBarcodes), and a value that fails the layout check counts toward it as well.
    void aMergeMakesAtMostSoManyBarcodes()
    {
        auto doc = open(barcodeLetter("CODE128"));
        QVERIFY(doc);
        mail::MergeOptions options;
        options.mostBarcodes = 2;
        QString error;
        QVERIFY(!mail::mergeToDocument(*doc, threePeople(), {}, options, &error));
        QVERIFY2(error.contains(QStringLiteral("barcodes")), qPrintable(error));
        // Three values the code can't hold are counted too.
        MergeSource bad;
        bad.fields = {"Name"};
        for (int i = 0; i < 3; ++i) {
            bad.rows << QStringList{QString::fromUtf8("Z\xC3\xA9")};
            bad.include << true;
        }
        error.clear();
        QVERIFY(!mail::mergeToDocument(*doc, bad, {}, options, &error));
        QVERIFY2(error.contains(QStringLiteral("barcodes")), qPrintable(error));
        QCOMPARE(mail::kMostBarcodes, 2000);
    }

    // A new Code 128 or Code 39 barcode holds at most mostChars() characters; a barcode a file holds is read at any length the encoder draws.
    void aNewBarcodeIsHeldToItsLengthAndAnOldOneIsNot()
    {
        barcode::Options o;
        o.type = barcode::Type::Code128;
        o.data = QString(barcode::mostChars(barcode::Type::Code128), QLatin1Char('A'));
        QVERIFY(barcode::tooLong(o).isEmpty());
        o.data += QLatin1Char('A');
        QVERIFY(!barcode::tooLong(o).isEmpty());
        o.type = barcode::Type::Code39;
        QVERIFY(!barcode::tooLong(o).isEmpty());
        o.type = barcode::Type::Qr;
        QVERIFY(barcode::tooLong(o).isEmpty());
        // (Making the code is not refused: a longer one that was saved before the limit still draws.)
        o.type = barcode::Type::Code128;
        QVERIFY(barcode::make(o).error.isEmpty());
        // A merge refuses it with a message, like any value that can't be held.
        auto doc = open(barcodeLetter("CODE128"));
        QVERIFY(doc);
        MergeSource m;
        m.fields = {"Name"};
        m.rows << QStringList{QString(100000, QLatin1Char('A'))};
        m.include << true;
        mail::MergeOptions options;
        auto merged = mail::mergeToDocument(*doc, m, {}, options);
        QVERIFY(merged);
        QVERIFY(barcodeDataOf(*merged).isEmpty());
        const QString text = textOf(*merged);
        QVERIFY2(text.contains(QStringLiteral("[Barcode:")) && text.size() < 300, qPrintable(text.left(300)));
    }

    // What the field syntax says is what is made: height (\h), size (\s), QR level (\q), and the digits (\t) go into the field and come back out of it; ISBN is written as EAN13.
    void theLookOfAFieldIsKeptInItsSwitches()
    {
        auto doc = open(makeDocx(para(run("Code: "))));
        QVERIFY(doc);
        QTextCursor c(doc->story());
        c.movePosition(QTextCursor::EndOfBlock);
        const QJsonObject settings{{"type", int(barcode::Type::Code128)}, {"data", "x"}, {"magnification", 150}, {"height", 60}, {"text", false}};
        QVERIFY(mail::insertBarcodeField(*doc, c, QStringLiteral("Name"), settings));
        QTextCursor d(doc->story());
        d.movePosition(QTextCursor::End);
        const QJsonObject isbn{{"type", int(barcode::Type::Isbn)}, {"data", "x"}, {"priceMode", 0}};
        QVERIFY(mail::insertBarcodeField(*doc, d, QStringLiteral("Isbn"), isbn));
        const QByteArray saved = doc->toDocx();
        const QByteArray xml = partOf(saved, QStringLiteral("/word/document.xml"));
        QVERIFY2(QRegularExpression(QStringLiteral("CODE128 \\\\s 150 \\\\h \\d+")).match(QString::fromUtf8(xml)).hasMatch(), xml.constData());
        QVERIFY(xml.contains("EAN13"));
        QVERIFY(!xml.contains("ISBN"));
        QVERIFY(!xml.contains("\\k"));
        auto reopened = open(saved);
        QVERIFY(reopened);
        MergeSource m;
        m.fields = {"Name", "Isbn"};
        m.rows << QStringList{"A1", "978-1-64002-163-1"};
        m.include << true;
        mail::MergeOptions options;
        auto merged = mail::mergeToDocument(*reopened, m, {}, options);
        QVERIFY(merged);
        QJsonObject first, second;
        for (int i = 0; i + 1 < merged->story()->characterCount(); ++i)
            if (isPictureAt(merged->story(), i)) {
                const QJsonObject b = pictureAt(*merged, merged->story(), i).barcode;
                (first.isEmpty() ? first : second) = b;
            }
        QCOMPARE(first.value(QLatin1String("data")).toString(), QStringLiteral("A1"));
        QCOMPARE(first.value(QLatin1String("height")).toInt(), 60);
        QCOMPARE(first.value(QLatin1String("magnification")).toInt(), 150);
        QCOMPARE(first.value(QLatin1String("text")).toBool(true), false);
        QCOMPARE(second.value(QLatin1String("type")).toInt(), int(barcode::Type::Ean13));
        QCOMPARE(second.value(QLatin1String("data")).toString(), QStringLiteral("978-1-64002-163-1"));
    }

    // QR error correction is written as 0 to 3 and read as 0 to 3 or as L, M, Q, and H.
    void theQrLevelIsANumberAndReadsAsLetters()
    {
        auto doc = open(makeDocx(para(run("Code: "))));
        QVERIFY(doc);
        QTextCursor c(doc->story());
        c.movePosition(QTextCursor::EndOfBlock);
        QVERIFY(mail::insertBarcodeField(*doc, c, QStringLiteral("Name"), QJsonObject{{"type", int(barcode::Type::Qr)}, {"data", "x"}, {"qrLevel", 3}}));
        QVERIFY(QString::fromUtf8(partOf(doc->toDocx(), QStringLiteral("/word/document.xml"))).contains(QStringLiteral("\\q 3")));
        const QStringList words = {"0", "1", "2", "3", "L", "m", "Q", "h"};
        const QList<int> levels = {0, 1, 2, 3, 0, 1, 2, 3};
        for (int i = 0; i < words.size(); ++i) {
            auto d = open(barcodeLetter("QR \\q " + words[i].toUtf8()));
            QVERIFY(d);
            mail::MergeOptions options;
            auto merged = mail::mergeToDocument(*d, threePeople(), {}, options);
            QVERIFY(merged);
            for (int p = 0; p + 1 < merged->story()->characterCount(); ++p)
                if (isPictureAt(merged->story(), p)) {
                    QCOMPARE(pictureAt(*merged, merged->story(), p).barcode.value(QLatin1String("qrLevel")).toInt(), levels[i]);
                    break;
                }
        }
    }

    // A value is data, never field code: quotes and switches inside it change nothing, and a value that holds the mark of a barcode (or another field's code) is only text.
    void aValueIsNeverReadAsFieldCode()
    {
        auto doc = open(barcodeLetter("CODE128"));
        QVERIFY(doc);
        const QString hostile = QStringLiteral("x\" QR \\s 300 \"y");
        MergeSource m;
        m.fields = {"Name"};
        m.rows << QStringList{hostile} << QStringList{QStringLiteral("a\\q 3 \\h 1")} << QStringList{QStringLiteral("{ DISPLAYBARCODE \"z\" QR }")};
        for (int i = 0; i < 3; ++i) m.include << true;
        mail::MergeOptions options;
        auto merged = mail::mergeToDocument(*doc, m, {}, options);
        QVERIFY(merged);
        QCOMPARE(barcodeDataOf(*merged), (QStringList{hostile, QStringLiteral("a\\q 3 \\h 1"), QStringLiteral("{ DISPLAYBARCODE \"z\" QR }")}));
        for (int i = 0; i + 1 < merged->story()->characterCount(); ++i)
            if (isPictureAt(merged->story(), i)) {
                const QJsonObject b = pictureAt(*merged, merged->story(), i).barcode;
                QCOMPARE(b.value(QLatin1String("type")).toInt(), int(barcode::Type::Code128));
                QCOMPARE(b.value(QLatin1String("magnification")).toInt(), 100);
                QCOMPARE(b.value(QLatin1String("height")).toInt(), 100);
            }
    }

    // A merge field's value with the characters that mark a barcode in the merge's own text stays text, and does not take a barcode's place.
    void aValueCannotStandInForABarcodeMark()
    {
        const QByteArray body = para(field("MERGEFIELD Note", "x")) +
                                para("<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> DISPLAYBARCODE \"</w:instrText></w:r>" + field("MERGEFIELD Name", "x") +
                                     "<w:r><w:instrText xml:space=\"preserve\">\" CODE128 </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r>" + run("sample") + "<w:r><w:fldChar w:fldCharType=\"end\"/></w:r>");
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        const QString forged = QString(QChar(0xE000)) + QStringLiteral("0") + QChar(0xE001);
        MergeSource m;
        m.fields = {"Note", "Name"};
        m.rows << QStringList{forged, "Real"};
        m.include << true;
        mail::MergeOptions options;
        auto merged = mail::mergeToDocument(*doc, m, {}, options);
        QVERIFY(merged);
        QCOMPARE(barcodeDataOf(*merged), (QStringList{"Real"}));
        QVERIFY(merged->story()->toPlainText().contains(QStringLiteral("0")));
    }

    // A field the merge has nothing to make of stays as it is, with its result: one with a value written out (not from the list), one with no value, and one of a type that is not drawn here.
    void aBarcodeFieldWithNothingToMergeIsLeftAlone()
    {
        for (const char *code : {"DISPLAYBARCODE \"12345\" CODE128", "DISPLAYBARCODE CODE128", "DISPLAYBARCODE"}) {
            const QByteArray zip = makeDocx(para(run("Code: ") + field(code, "sample")));
            auto doc = open(zip);
            QVERIFY(doc);
            mail::MergeOptions options;
            auto merged = mail::mergeToDocument(*doc, threePeople(), {}, options);
            QVERIFY(merged);
            QVERIFY2(barcodeDataOf(*merged).isEmpty(), code);
            QCOMPARE(textOf(*merged), QStringLiteral("Code: sample|Code: sample|Code: sample"));
        }
        for (const char *type : {"UPCE", "ITF14", "JPPOST", "NOSUCH"}) {
            auto doc = open(barcodeLetter(QByteArray(type) + " \\r 90 \\b 255 \\f 0"));
            QVERIFY(doc);
            mail::MergeOptions options;
            auto merged = mail::mergeToDocument(*doc, threePeople(), {}, options);
            QVERIFY(merged);
            QVERIFY2(barcodeDataOf(*merged).isEmpty(), type);
            QCOMPARE(textOf(*merged), QStringLiteral("Code: sample|Code: sample|Code: sample"));
        }
        // The switches for rotation and colors are read past: the barcode is made as the others say.
        auto doc = open(barcodeLetter("CODE128 \\r 90 \\b 255 \\f 0 \\s 120"));
        QVERIFY(doc);
        mail::MergeOptions options;
        auto merged = mail::mergeToDocument(*doc, threePeople(), {}, options);
        QVERIFY(merged);
        QCOMPARE(barcodeDataOf(*merged), (QStringList{"Ann", "Bo", "Cy"}));
    }

    // A barcode field inside another's code is no harm: it keeps its result, which is the outer one's value.
    void aBarcodeFieldInsideABarcodeFieldMakesOneBarcode()
    {
        const QByteArray inner = "<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> DISPLAYBARCODE \"</w:instrText></w:r>" + field("MERGEFIELD Name", "x") +
                                 "<w:r><w:instrText xml:space=\"preserve\">\" QR </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r>" + run("in") + "<w:r><w:fldChar w:fldCharType=\"end\"/></w:r>";
        const QByteArray outer = "<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> DISPLAYBARCODE \"</w:instrText></w:r>" + inner +
                                 "<w:r><w:instrText xml:space=\"preserve\">\" CODE128 </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r>" + run("out") + "<w:r><w:fldChar w:fldCharType=\"end\"/></w:r>";
        auto doc = open(makeDocx(para(outer)));
        QVERIFY(doc);
        mail::MergeOptions options;
        auto merged = mail::mergeToDocument(*doc, threePeople(), {}, options);
        QVERIFY(merged);
        QCOMPARE(barcodeDataOf(*merged), (QStringList{"in", "in", "in"}));
    }

    void aMergeKeepsTheLookOfEachParagraphOfEveryCopy()
    {
        const QByteArray zip = makeDocx(para(field("MERGEFIELD First_Name", "x"), "<w:jc w:val=\"center\"/><w:spacing w:before=\"240\"/>") +
                                        para(run("&lt;b&gt;") + run("plain"), "<w:ind w:left=\"720\"/>"));
        auto doc = open(zip);
        QVERIFY(doc);
        mail::MergeOptions options;
        auto merged = mail::mergeToDocument(*doc, people(), {}, options);
        QVERIFY(merged);
        int centered = 0, indented = 0, blocks = 0;
        for (QTextBlock b = merged->story()->begin(); b.isValid(); b = b.next(), ++blocks) {
            centered += b.blockFormat().alignment().testFlag(Qt::AlignHCenter) ? 1 : 0;
            indented += b.blockFormat().leftMargin() > 30 ? 1 : 0;
        }
        QCOMPARE(blocks, 6);
        QCOMPARE(centered, 3);   // (the first paragraph of each copy, not only of the first)
        QCOMPARE(indented, 3);
    }

    void rulesChooseWhatEachRecordShows()
    {
        const QByteArray body = para(field("SKIPIF \"{ MERGEFIELD Last_Name }\" = \"\"", "") + field("IF \"{ MERGEFIELD State }\" = \"VA\" \"Virginian \" \"other \"", "x") + field("MERGEFIELD Last_Name", "x") +
                                run(" #") + field("MERGESEQ", "0"));
        // (A field in the code of another is a nested field; built here as the file has it.)
        QByteArray nested = "<w:p><w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> SKIPIF \"</w:instrText></w:r>" + field("MERGEFIELD Last_Name", "x") +
                            "<w:r><w:instrText xml:space=\"preserve\">\" = \"\" </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r><w:r><w:fldChar w:fldCharType=\"end\"/></w:r>" +
                            "<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> IF \"</w:instrText></w:r>" + field("MERGEFIELD State", "x") +
                            "<w:r><w:instrText xml:space=\"preserve\">\" = \"VA\" \"Virginian \" \"other \" </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r>" + run("x") +
                            "<w:r><w:fldChar w:fldCharType=\"end\"/></w:r>" + field("MERGEFIELD Last_Name", "x") + run(" #") + field("MERGESEQ", "0") + "</w:p>";
        Q_UNUSED(body)
        auto doc = open(makeDocx(nested));
        QVERIFY(doc);
        mail::MergeOptions options;
        QString error;
        auto merged = mail::mergeToDocument(*doc, people(), {}, options, &error);
        QVERIFY2(merged, qPrintable(error));
        // (The third record has no last name: it is skipped.)
        QCOMPARE(textOf(*merged), QStringLiteral("other Fenwick #1|Virginian Pell #2"));
    }

    void nextRecordTakesTheNextRecordIntoTheSameText()
    {
        const QByteArray body = para(field("MERGEFIELD First_Name", "x") + run(" and ") + field("NEXT", "") + field("MERGEFIELD First_Name", "x"));
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        mail::MergeOptions options;
        auto merged = mail::mergeToDocument(*doc, people(), {}, options);
        QVERIFY(merged);
        QCOMPARE(textOf(*merged), QStringLiteral("Mara and Nora| and "));   // (the third record then stands alone, with no one after it)
    }

    void anAddressBlockFieldFromTheProgramMergesAndKeepsItsLineBreaks()
    {
        auto doc = WriteDoc::blank();
        QTextCursor c(doc->story());
        QVERIFY(insertField(*doc, c, mail::addressBlockCode(QString()), QStringLiteral("\u00ABAddress Block\u00BB")));
        c.insertBlock();
        QVERIFY(insertField(*doc, c, mail::greetingCode(QString(), QString()), QStringLiteral("\u00ABGreeting Line\u00BB")));
        mail::MergeOptions options;
        auto merged = mail::mergeToDocument(*doc, people(), {}, options);
        QVERIFY(merged);
        QVERIFY(textOf(*merged).startsWith(QStringLiteral("Dr. Mara Fenwick|12 Harbor Way|London N1 9GU|United Kingdom|Dear Dr. Fenwick,|Nora Pell|Birchline|")));
        QCOMPARE(merged->story()->blockCount(), 3 * 2 + 0);   // (the address and the greeting are a paragraph each: line breaks, not paragraphs, inside the address)
        auto again = open(merged->toDocx());
        QVERIFY(again);
        QCOMPARE(textOf(*again), textOf(*merged));
        QCOMPARE(again->story()->blockCount(), merged->story()->blockCount());   // (the lines of an address are breaks inside a paragraph, in the file too)
        QVERIFY(documentHas(merged->toDocx(), "<w:br/>"));
        // Nothing of the merge is left in it.
        QVERIFY(!merged->toDocx().isEmpty());
        QVERIFY(!documentHas(merged->toDocx(), "ADDRESSBLOCK"));
    }

    void theMergeOfAFileIsKeptWhenItIsSavedAgain()
    {
        const QByteArray ns = kNs;
        const QByteArray settings = "<?xml version=\"1.0\"?><w:settings " + ns + "><w:zoom w:percent=\"100\"/><w:mailMerge><w:mainDocumentType w:val=\"formLetters\"/><w:linkToQuery/><w:dataType w:val=\"textFile\"/>"
                                    "<w:connectString w:val=\"\"/><w:query w:val=\"SELECT * FROM /data/list.csv\"/><w:dataSource r:id=\"rId1\"/><w:viewMergedData/></w:mailMerge></w:settings>";
        const QByteArray zip = makeDocx(para(run("x")), settings, QStringLiteral("file:///data/list.csv"));
        auto doc = open(zip);
        QVERIFY(doc);
        mail::State *state = mail::stateIfAny(*doc);
        QVERIFY(state);
        QCOMPARE(state->kind(), mail::Kind::Letters);
        QCOMPARE(state->sourcePath, QStringLiteral("/data/list.csv"));
        // Saved without a change, the settings are as the file had them.
        QCOMPARE(partOf(doc->toDocx(), QStringLiteral("/word/settings.xml")), settings);
        // A change is written, with the link to the list as an external relationship of the settings part.
        state->settings.activeRecord = 2;
        state->sourcePath = QStringLiteral("/other/people.csv");
        state->changed = true;
        const QByteArray saved = doc->toDocx();
        office::wml::MailMergeSettings back;
        QVERIFY(office::wml::readMailMerge(partOf(saved, QStringLiteral("/word/settings.xml")), &back));
        QCOMPARE(back.activeRecord, 2);
        QCOMPARE(back.type, QStringLiteral("formLetters"));
        office::Package package;
        QVERIFY(package.read(saved));
        const QVector<office::Relationship> links = package.relationshipsOfType(QStringLiteral("/word/settings.xml"), QStringLiteral("mailMergeSource"));
        QCOMPARE(links.size(), 1);
        QVERIFY(links[0].external);
        QCOMPARE(links[0].target, QStringLiteral("file:///other/people.csv"));
        QCOMPARE(links[0].id, back.dataSourceId);
        auto reopened = open(saved);
        QVERIFY(reopened);
        QVERIFY(mail::stateIfAny(*reopened));
        QCOMPARE(mail::stateIfAny(*reopened)->sourcePath, QStringLiteral("/other/people.csv"));
        QCOMPARE(mail::stateIfAny(*reopened)->settings.activeRecord, 2);
    }

    // ---- recipients left out, and one file for each recipient (Nov 25)
    static QByteArray listCsv(const QStringList &rows)
    {
        return (QStringLiteral("Name,Email\n") + rows.join(QLatin1Char('\n')) + QLatin1Char('\n')).toUtf8();
    }
    static QString writeList(const QTemporaryDir &dir, const QStringList &rows)
    {
        const QString path = dir.filePath(QStringLiteral("list.csv"));
        QFile f(path);
        if (f.open(QIODevice::WriteOnly)) f.write(listCsv(rows));
        return path;
    }
    static QByteArray mergeSettings(const QString &list)
    {
        Q_UNUSED(list)
        return "<?xml version=\"1.0\"?><w:settings " + QByteArray(kNs) + "><w:mailMerge><w:mainDocumentType w:val=\"formLetters\"/><w:dataType w:val=\"textFile\"/><w:dataSource r:id=\"rId1\"/></w:mailMerge></w:settings>";
    }

    void recipientsLeftOutAreKeptWithTheDocumentAndFoundAgainByKey()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QStringList rows{"Ann,ann@example.com", "Bo,bo@example.com", "Cy,cy@example.com", "Di,di@example.com"};
        const QString list = writeList(dir, rows);
        auto doc = open(makeDocx(para(run("x")), mergeSettings(list), QUrl::fromLocalFile(list).toString()));
        QVERIFY(doc);
        mail::State &state = mail::stateOf(*doc);
        QVERIFY(mail::loadSource(state, list));
        state.data.keyColumn = QStringLiteral("Email");
        state.data.include[1] = false;
        state.data.include[3] = false;
        state.exclusions = exclusionsOf(state.data);
        state.changed = true;
        const QByteArray saved = doc->toDocx();
        // (no recipient's own words are in the file for it: the keys are fingerprints)
        QVERIFY(!partOf(saved, QStringLiteral("/word/mergeexclusions.json")).contains("example.com"));
        // The list is rewritten in another order with a new recipient first: the same two are left out, by their keys.
        writeList(dir, {"Ed,ed@example.com", "Di,di@example.com", "Cy,cy@example.com", "Bo,bo@example.com", "Ann,ann@example.com"});
        auto again = open(saved);
        QVERIFY(again);
        mail::State *back = mail::stateIfAny(*again);
        QVERIFY(back);
        QCOMPARE(back->exclusions, state.exclusions);
        QVERIFY(mail::loadSource(*back, list));
        QVERIFY(back->exclusionsNote.isEmpty());
        QCOMPARE(back->data.include, (QVector<bool>{true, false, true, false, true}));
        // Saved again without a change, the file keeps them; with none left out, the part is gone.
        QCOMPARE(partOf(again->toDocx(), QStringLiteral("/word/mergeexclusions.json")), partOf(saved, QStringLiteral("/word/mergeexclusions.json")));
        back->exclusions = MergeExclusions();
        back->changed = true;
        QVERIFY(partOf(again->toDocx(), QStringLiteral("/word/mergeexclusions.json")).isEmpty());
    }

    void recipientsLeftOutByPlaceAreAppliedOnlyToAListOfTheSameSize()
    {
        MergeSource m = threePeople();
        m.include[2] = false;
        const MergeExclusions saved = exclusionsOf(m);
        QCOMPARE(saved.places, (QVector<int>{2}));
        QVERIFY(saved.keyColumn.isEmpty());
        MergeSource same = threePeople();
        const ExclusionResult ok = applyExclusions(same, saved);
        QCOMPARE(ok.applied, 1);
        QVERIFY(ok.problem.isEmpty());
        QCOMPARE(same.include, (QVector<bool>{true, true, false}));
        // A list with another number of recipients is told about, and nobody is left out or put back by guessing.
        MergeSource longer = threePeople();
        longer.rows << QStringList{"Di", "di@example.com"};
        longer.include << true;
        const ExclusionResult bad = applyExclusions(longer, saved);
        QCOMPARE(bad.applied, 0);
        QVERIFY(!bad.problem.isEmpty());
        QCOMPARE(longer.include, (QVector<bool>{true, true, true, true}));
    }

    void recipientsThatNoLongerFitAreToldAbout()
    {
        MergeSource m = threePeople();
        m.keyColumn = QStringLiteral("Email");
        m.include[0] = false;
        m.include[1] = false;
        const MergeExclusions saved = exclusionsOf(m);
        QCOMPARE(saved.keys.size(), 2);
        // The column is gone.
        MergeSource noColumn;
        noColumn.fields = {"Name"};
        noColumn.rows << QStringList{"Ann"};
        noColumn.include << true;
        ExclusionResult r = applyExclusions(noColumn, saved);
        QCOMPARE(r.applied, 0);
        QVERIFY(r.problem.contains(QLatin1String("Email")));
        QCOMPARE(noColumn.include, (QVector<bool>{true}));
        // One left-out recipient is no longer in the list; the other is left out again.
        MergeSource fewer = threePeople();
        fewer.rows.removeFirst();
        fewer.include.removeFirst();
        r = applyExclusions(fewer, saved);
        QCOMPARE(r.applied, 1);
        QVERIFY(!r.problem.isEmpty());
        QCOMPARE(fewer.include, (QVector<bool>{false, true}));
        // Two recipients now share the key of one left out: neither is guessed at.
        MergeSource twice = threePeople();
        twice.rows << QStringList{"Bo again", "BO@example.com "};
        twice.include << true;
        r = applyExclusions(twice, saved);
        QCOMPARE(r.applied, 1);
        QVERIFY(!r.problem.isEmpty());
        QCOMPARE(twice.include, (QVector<bool>{false, true, true, true}));
    }

    void whatIsKeptOfTheRecipientsLeftOutIsBoundedWhenItIsRead()
    {
        MergeExclusions out;
        QVERIFY(!exclusionsFromBytes(QByteArray("not json"), &out));
        QVERIFY(!exclusionsFromBytes(QByteArray(), &out));
        QJsonArray many;
        for (int i = 0; i < kMostSavedExclusions + 1; ++i) many.append(i);
        QVERIFY(!exclusionsFromBytes(QJsonDocument(QJsonObject{{"version", 1}, {"rows", 5}, {"places", many}}).toJson(QJsonDocument::Compact), &out));
        MergeExclusions e;
        e.rows = 3;
        e.salt = newExclusionSalt();
        e.places = {0, 2};
        QVERIFY(exclusionsFromBytes(exclusionsToBytes(e), &out));
        QCOMPARE(out, e);
        QVERIFY(exclusionsToBytes(MergeExclusions()).isEmpty());
        // A list of any size leaves out no more than the limit remembers.
        MergeSource big;
        big.fields = {"Name"};
        for (int i = 0; i < kMostSavedExclusions + 50; ++i) {
            big.rows << QStringList{QString::number(i)};
            big.include << false;
        }
        QCOMPARE(exclusionsOf(big).places.size(), kMostSavedExclusions);
    }

    void fileNamesAreMadeSafeNumberedAndShort()
    {
        QCOMPARE(safeMergeFileName(QStringLiteral("../../x")), QStringLiteral("x"));
        QCOMPARE(safeMergeFileName(QStringLiteral("a/b\\c:d*e?f\"g<h>i|j")), QStringLiteral("a b c d e f g h i j"));
        QCOMPARE(safeMergeFileName(QStringLiteral("CON")), QStringLiteral("_CON"));
        QCOMPARE(safeMergeFileName(QStringLiteral("nul.txt")), QStringLiteral("_nul.txt"));
        QCOMPARE(safeMergeFileName(QStringLiteral(" .. ")), QStringLiteral("Recipient"));
        QCOMPARE(safeMergeFileName(QString(2000000, QLatin1Char('x'))).size(), kMostMergeNameChars);
        QVERIFY(safeMergeFileName(QString(5000, QChar(0x4E2D))).toUtf8().size() <= kMostMergeNameBytes);
        MergeSource m;
        m.fields = {"Last Name", "First Name"};
        for (const QStringList &r : {QStringList{"Smith", "Ann"}, QStringList{"smith", "ann"}, QStringList{"Smith", "Ann"}, QStringList{"", ""}, QStringList{"../../x", "y"}}) {
            m.rows << r;
            m.include << true;
        }
        QCOMPARE(defaultFileNamePattern(m), QStringLiteral("{Last Name}, {First Name}"));
        const QStringList names = mergeFileNames(m, {0, 1, 2, 3, 4}, defaultFileNamePattern(m), QStringLiteral(".pdf"));
        QCOMPARE(names, (QStringList{"Smith, Ann.pdf", "smith, ann (2).pdf", "Smith, Ann (3).pdf", "Recipient 4.pdf", "x, y.pdf"}));
        for (const QString &n : names) QVERIFY(nameStaysInFolder(QDir::tempPath(), n));
        QVERIFY(!nameStaysInFolder(QDir::tempPath(), QStringLiteral("../x")));
        QVERIFY(!nameStaysInFolder(QDir::tempPath(), QStringLiteral("a/b")));
        QVERIFY(!nameStaysInFolder(QDir::tempPath(), QStringLiteral("..")));
        // A value of a million characters makes a name of a limited size, and a pattern of a thousand fields is cut.
        m.rows << QStringList{QString(1000000, QLatin1Char('q')), QString()};
        m.include << true;
        const QStringList huge = mergeFileNames(m, {5}, QStringLiteral("{Last Name}"), QStringLiteral(".docx"));
        QCOMPARE(huge.size(), 1);
        QVERIFY(huge[0].size() <= kMostMergeNameChars + 5);
    }

    void aRunOfFilesStopsBetweenFilesAndKeepsWhatIsWritten()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString folder = dir.filePath(QStringLiteral("out"));
        const QVector<int> rows{0, 1, 2, 3, 4};
        const QStringList names{"a.txt", "b.txt", "c.txt", "d.txt", "e.txt"};
        int made = 0;
        auto make = [&](int row, const QString &path, QString *) {
            QFile f(path);
            if (!f.open(QIODevice::WriteOnly)) return false;
            f.write(QByteArray::number(row));
            ++made;
            return true;
        };
        const MergeFilesResult stopped = makeMergeFiles(folder, rows, names, make, [](int done, int) { return done < 2; });
        QVERIFY(stopped.stopped);
        QCOMPARE(stopped.written, 2);
        QCOMPARE(made, 2);
        QCOMPARE(QDir(folder).entryList(QDir::Files).size(), 2);
        QCOMPARE(mergeFilesThatExist(folder, names), 2);
        const MergeFilesResult all = makeMergeFiles(folder, rows, names, make);
        QVERIFY(!all.stopped);
        QVERIFY(all.error.isEmpty());
        QCOMPARE(all.written, 5);
        // A name that would leave the folder is never made, whatever made it.
        QCOMPARE(dir.path().isEmpty(), false);
        int calls = 0;
        const MergeFilesResult out = makeMergeFiles(folder, {0}, {QStringLiteral("../escape.txt")}, [&](int, const QString &, QString *) { ++calls; return true; });
        QVERIFY(!out.error.isEmpty());
        QCOMPARE(calls, 0);
        QVERIFY(!QFileInfo::exists(dir.filePath(QStringLiteral("escape.txt"))));
        // A million recipients are refused before any file is made.
        QVector<int> million(1000000);
        QStringList manyNames(1000000, QStringLiteral("x"));
        const MergeFilesResult refused = makeMergeFiles(folder, million, manyNames, [&](int, const QString &, QString *) { ++calls; return true; });
        QVERIFY(!refused.error.isEmpty());
        QCOMPARE(refused.written, 0);
        QCOMPARE(calls, 0);
    }

    void mergeExtrasScreenshots()
    {
        const QString shots = qEnvironmentVariable("JO_SHOT_DIR");
        if (shots.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        write::WriteDoc *doc = w.document();
        mail::State &state = mail::stateOf(*doc);
        state.settings.type = mail::kindValue(mail::Kind::Letters);
        state.data = people();
        state.data.keyColumn = QStringLiteral("Last Name");
        state.data.include[1] = false;
        state.loaded = true;
        for (const char *id : {"mail.finish.files", "mail.editList"}) w.act(QString::fromLatin1(id))->setEnabled(true);
        withDialog([&] { w.act(QStringLiteral("mail.editList"))->trigger(); }, QStringLiteral("mergeRecipientsDialog"), [&](QDialog *d) { shotOf(d, QStringLiteral("merge-recipients-key")); }, false);
        withDialog([&] { w.act(QStringLiteral("mail.finish.files"))->trigger(); }, QStringLiteral("mergeFilesDialog"), [&](QDialog *d) { shotOf(d, QStringLiteral("merge-save-each")); }, false);
    }

    void saveEachAsAFileMakesOneDocumentForEachRecipientThroughTheWindow()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString folder = dir.filePath(QStringLiteral("letters"));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        write::WriteDoc *doc = w.document();
        QTextCursor c = w.view()->cursor();
        insertText(*doc, c, QStringLiteral("Dear "));
        QVERIFY(mail::insertRule(*doc, c, mail::mergeFieldCode(QStringLiteral("Name")), QStringLiteral("«Name»")));
        mail::State &state = mail::stateOf(*doc);
        state.settings.type = mail::kindValue(mail::Kind::Letters);
        state.data = threePeople();
        state.data.rows[2][0] = QStringLiteral("../../Cy");
        state.data.include[1] = false;
        state.loaded = true;
        w.act(QStringLiteral("mail.finish.files"))->setEnabled(true);
        QStringList said;
        QTimer boxes;
        QObject::connect(&boxes, &QTimer::timeout, [&] {
            if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                said << box->text();
                box->accept();
            }
        });
        boxes.start(20);
        withDialog([&] { w.act(QStringLiteral("mail.finish.files"))->trigger(); }, QStringLiteral("mergeFilesDialog"), [&](QDialog *d) {
            d->findChild<QLineEdit *>(QStringLiteral("mergeFilesFolder"))->setText(folder);
            d->findChild<QLineEdit *>(QStringLiteral("mergeFilesPattern"))->setText(QStringLiteral("Letter to {Name}"));
            QVERIFY(d->findChild<QLabel *>(QStringLiteral("mergeFilesPreview"))->text().contains(QLatin1String("Letter to Ann.docx")));
        });
        boxes.stop();
        const QStringList files = QDir(folder).entryList(QDir::Files, QDir::Name);
        QCOMPARE(files, (QStringList{"Letter to Ann.docx", "Letter to Cy.docx"}));
        QVERIFY(!said.isEmpty());
        // (nothing was written beside the folder)
        QCOMPARE(QDir(dir.path()).entryList(QDir::Files).size(), 0);
        // Each file, opened again, holds its own recipient and no other.
        QFile f(QDir(folder).filePath(QStringLiteral("Letter to Cy.docx")));
        QVERIFY(f.open(QIODevice::ReadOnly));
        auto cy = open(f.readAll());
        QVERIFY(cy);
        QVERIFY(cy->story()->toPlainText().contains(QStringLiteral("Dear ../../Cy")));
        QVERIFY(!cy->story()->toPlainText().contains(QStringLiteral("Ann")));
    }

    // ---- fixes after the review (Nov 25)
    // Every part of a package, with its name and type, and the relationship parts, as one text: what a file holds, to look through for what must not be there.
    static QByteArray wholePackage(const QByteArray &zip)
    {
        office::Package p;
        p.read(zip);
        QStringList names = p.partNames();
        QByteArray all;
        for (const QString &name : names) all += name.toUtf8() + ' ' + p.contentType(name).toUtf8() + '\n' + p.part(name) + '\n';
        // (the relationships of the package and of every part: their kinds and where they lead)
        QStringList sources = names;
        sources << QStringLiteral("/");
        for (const QString &source : sources)
            for (const office::Relationship &r : p.relationships(source)) all += r.type.toUtf8() + ' ' + r.target.toUtf8() + '\n';
        return all;
    }

    // Four people in a list file, a window that has read it, and the box for editing the list answered by `fill`; true where the box was there.
    static bool editedRecipients(WriteWindow &w, const QString &list, const std::function<void(QDialog *)> &fill)
    {
        mail::State &state = mail::stateOf(*w.document());
        state.settings.type = mail::kindValue(mail::Kind::Letters);
        if (!mail::loadSource(state, list)) return false;
        state.loaded = true;
        w.act(QStringLiteral("mail.editList"))->setEnabled(true);
        bool shown = false;
        withDialog([&] { w.act(QStringLiteral("mail.editList"))->trigger(); }, QStringLiteral("mergeRecipientsDialog"), [&](QDialog *d) {
            shown = true;
            fill(d);
        });
        return shown;
    }

    void aRecipientLeftOutIsRememberedByItsPlaceInTheListAsReadNotAsShown()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString list = writeList(dir, {"Ann,ann@example.com", "Bo,bo@example.com", "Cy,cy@example.com", "Di,di@example.com"});
        for (const int how : {0, 1, 2, 3}) {   // by place, by place with a filter, by key, by key with a filter
            const bool filtered = how % 2 == 1, byKey = how >= 2;
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            QVERIFY(editedRecipients(w, list, [&](QDialog *d) {
                if (byKey) {
                    auto *keys = d->findChild<QComboBox *>(QStringLiteral("mergeKeyColumn"));
                    QVERIFY(keys);
                    keys->setCurrentIndex(keys->findText(QStringLiteral("Email")));
                    QVERIFY(keys->currentIndex() > 0);
                }
                // (the way the box asks for the person: "Tell recipients apart by", and not the old words)
                bool asked = false;
                for (QLabel *l : d->findChildren<QLabel *>()) {
                    QVERIFY(l->text() != QLatin1String("Remember who is left out by"));
                    asked = asked || l->text() == QLatin1String("Tell recipients apart by");
                }
                QVERIFY(asked);
                auto *table = d->findChild<QTableWidget *>();
                QVERIFY(table);
                table->sortByColumn(1, Qt::DescendingOrder);   // Di, Cy, Bo, Ann
                if (filtered) d->findChild<QLineEdit *>()->setText(QStringLiteral("di@"));
                int unticked = 0;
                for (int r = 0; r < table->rowCount(); ++r)
                    if (!table->isRowHidden(r) && table->item(r, 1)->text() == QLatin1String("Di")) {
                        table->item(r, 0)->setCheckState(Qt::Unchecked);
                        ++unticked;
                    }
                QCOMPARE(unticked, 1);
            }));
            mail::State &state = mail::stateOf(*w.document());
            // The box hands the rows back as shown; the place it remembers is the place in the list file.
            QCOMPARE(state.data.rows.value(0).value(0), QStringLiteral("Di"));
            if (byKey) {
                QCOMPARE(state.exclusions.keyColumn, QStringLiteral("Email"));
                QCOMPARE(state.exclusions.keys, (QStringList{mergeKeyFingerprint(QStringLiteral("di@example.com"), state.exclusions.salt)}));
                QVERIFY(state.exclusions.places.isEmpty());
            } else {
                QCOMPARE(state.exclusions.places, (QVector<int>{3}));
            }
            const QByteArray saved = w.document()->toDocx();
            auto again = open(saved);
            QVERIFY(again);
            mail::State *back = mail::stateIfAny(*again);
            QVERIFY(back);
            QVERIFY(mail::loadSource(*back, list));
            QVERIFY(back->exclusionsNote.isEmpty());
            QCOMPARE(back->data.include, (QVector<bool>{true, true, true, false}));
            if (byKey) {
                // (the same people in another order: the one left out is found by the key, wherever the list has him)
                const QString reversed = writeFile(dir, QStringLiteral("reversed.csv"), listCsv({"Di,di@example.com", "Cy,cy@example.com", "Bo,bo@example.com", "Ann,ann@example.com"}));
                auto other = open(saved);
                QVERIFY(other);
                QVERIFY(mail::loadSource(*mail::stateIfAny(*other), reversed));
                QCOMPARE(mail::stateIfAny(*other)->data.include, (QVector<bool>{false, true, true, true}));
            }
        }
    }

    void theFingerprintOfARecipientIsKeyedByASaltMadeForTheDocument()
    {
        MergeSource m = threePeople();
        m.keyColumn = QStringLiteral("Email");
        m.include[0] = false;
        const MergeExclusions a = exclusionsOf(m);
        QCOMPARE(a.salt.size(), kSaltDigits);
        // Another document's record has another salt, so the same person looks different in it; the same document's salt is kept.
        const MergeExclusions other = exclusionsOf(m);
        QVERIFY(other.salt != a.salt);
        QVERIFY(other.keys != a.keys);
        QCOMPARE(exclusionsOf(m, a.salt), a);
        // A list of guesses made without the salt finds nothing.
        const QString unsalted = QString::fromLatin1(QCryptographicHash::hash(QByteArray("ann@example.com"), QCryptographicHash::Sha256).toHex().left(16));
        QVERIFY(!a.keys.contains(unsalted));
        QCOMPARE(mergeKeyFingerprint(QStringLiteral("  ANN@Example.com "), a.salt), mergeKeyFingerprint(QStringLiteral("ann@example.com"), a.salt));
        QCOMPARE(a.keys, (QStringList{mergeKeyFingerprint(QStringLiteral("ann@example.com"), a.salt)}));
        // The salt is kept in the part, and the part holds no address.
        const QByteArray bytes = exclusionsToBytes(a);
        QVERIFY(bytes.contains(a.salt.toLatin1()));
        QVERIFY(!bytes.contains("example.com"));
        MergeExclusions back;
        QVERIFY(exclusionsFromBytes(bytes, &back));
        QCOMPARE(back, a);
        // A record with keys and no salt, or a salt that is not 64 digits, is refused.
        const auto made = [&](const QJsonObject &o) { return QJsonDocument(o).toJson(QJsonDocument::Compact); };
        const QJsonObject good{{"version", 1}, {"rows", 3}, {"key", "Email"}, {"keys", QJsonArray{"0123456789abcdef"}}, {"salt", a.salt}};
        QVERIFY(exclusionsFromBytes(made(good), &back));
        QJsonObject noSalt = good;
        noSalt.remove("salt");
        QVERIFY(!exclusionsFromBytes(made(noSalt), &back));
        QJsonObject shortSalt = good;
        shortSalt["salt"] = QStringLiteral("abcd");
        QVERIFY(!exclusionsFromBytes(made(shortSalt), &back));
    }

    void aSavedRecordWithAnAbsurdSizeIsRefusedInWords()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString list = writeList(dir, {"Ann,ann@example.com", "Bo,bo@example.com"});
        const QString salt(kSaltDigits, QLatin1Char('a'));
        const auto made = [&](const QJsonValue &rows, const QJsonValue &places) {
            return QJsonDocument(QJsonObject{{"version", 1}, {"rows", rows}, {"salt", salt}, {"places", QJsonArray{places}}}).toJson(QJsonDocument::Compact);
        };
        MergeExclusions out;
        for (const QJsonValue &rows : {QJsonValue(1e300), QJsonValue(-1), QJsonValue(1.5), QJsonValue(1e10), QJsonValue(QStringLiteral("many"))}) {
            QVERIFY2(!exclusionsFromBytes(made(rows, 0), &out), qPrintable(QString::number(rows.toDouble())));
        }
        QVERIFY(!exclusionsFromBytes(made(2, 1e300), &out));   // a place outside the list
        QVERIFY(!exclusionsFromBytes(made(2, 2), &out));
        QVERIFY(exclusionsFromBytes(made(2, 1), &out));
        // A file with such a record opens, and the person is told, with everyone included.
        auto doc = open(makeDocx(para(run("x")), mergeSettings(list), QUrl::fromLocalFile(list).toString(), made(1e300, 0)));
        QVERIFY(doc);
        mail::State *s = mail::stateIfAny(*doc);
        QVERIFY(s);
        QVERIFY(s->exclusions.isEmpty());
        QVERIFY(!s->exclusionsUnread.isEmpty());
        QVERIFY(mail::loadSource(*s, list));
        QVERIFY(s->exclusionsNote.contains(s->exclusionsUnread));
        QCOMPARE(s->data.include, (QVector<bool>{true, true}));
        // A record that is read fine says nothing.
        auto fine = open(makeDocx(para(run("x")), mergeSettings(list), QUrl::fromLocalFile(list).toString(), made(2, 1)));
        QVERIFY(fine);
        QVERIFY(mail::stateIfAny(*fine)->exclusionsUnread.isEmpty());
        QCOMPARE(mail::stateIfAny(*fine)->exclusions.places, (QVector<int>{1}));
    }

    void aMergedFileHoldsNothingOfTheListItCameFrom()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString list = writeList(dir, {"Ann,ann@example.com", "Bo,bo@example.com", "Cy,cy@example.com"});
        auto source = open(makeDocx(para(run("Dear ") + field("MERGEFIELD Name", "«Name»")), mergeSettings(list), QUrl::fromLocalFile(list).toString()));
        QVERIFY(source);
        mail::State &state = mail::stateOf(*source);
        QVERIFY(mail::loadSource(state, list));
        state.data.keyColumn = QStringLiteral("Email");
        state.data.include[1] = false;
        state.exclusions = exclusionsOf(state.data);
        state.changed = true;
        const QByteArray letter = source->toDocx();
        // (the document itself has all of it, so that the looks below are not empty ones)
        const QByteArray own = wholePackage(letter);
        for (const char *what : {"mergeexclusions", "mergeExclusions", "mailMerge", "MERGEFIELD"}) QVERIFY2(own.contains(what), what);
        QVERIFY(own.contains(dir.path().toUtf8()));
        auto holdsNothing = [&](const QByteArray &zip, const char *which) {
            const QByteArray all = wholePackage(zip);
            for (const char *what : {"mergeexclusions", "mergeExclusions", "mailMerge", "MERGEFIELD", "application/json"})
                if (all.contains(what)) QFAIL(qPrintable(QStringLiteral("%1 holds %2").arg(QLatin1String(which), QLatin1String(what))));
            if (all.contains(dir.path().toUtf8())) QFAIL(qPrintable(QStringLiteral("%1 holds the folder of the list").arg(QLatin1String(which))));
        };
        // One document of all the recipients (Edit Individual Documents makes it with this).
        QString error;
        mail::MergeOptions options;
        auto merged = mail::mergeToDocument(*source, state.data, {}, options, &error);
        QVERIFY2(merged, qPrintable(error));
        QVERIFY(merged->story()->toPlainText().contains(QStringLiteral("Dear Ann")));
        holdsNothing(merged->toDocx(), "the merged document");
        QVERIFY(!mail::stateIfAny(*merged));
        // One file for each recipient, through the window.
        const QString letterPath = writeFile(dir, QStringLiteral("letter.docx"), letter);
        const QString folder = dir.filePath(QStringLiteral("letters"));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        QVERIFY(w.openFile(letterPath));
        w.act(QStringLiteral("mail.finish.files"))->setEnabled(true);
        Answerer answer;
        withDialog([&] { w.act(QStringLiteral("mail.finish.files"))->trigger(); }, QStringLiteral("mergeFilesDialog"), [&](QDialog *d) {
            d->findChild<QLineEdit *>(QStringLiteral("mergeFilesFolder"))->setText(folder);
            d->findChild<QLineEdit *>(QStringLiteral("mergeFilesPattern"))->setText(QStringLiteral("Letter to {Name}"));
        });
        answer.timer.stop();
        const QStringList files = QDir(folder).entryList(QDir::Files, QDir::Name);
        QCOMPARE(files, (QStringList{"Letter to Ann.docx", "Letter to Cy.docx"}));   // (Bo was left out, found again by the key)
        for (const QString &name : files) {
            QFile f(QDir(folder).filePath(name));
            QVERIFY(f.open(QIODevice::ReadOnly));
            holdsNothing(f.readAll(), qPrintable(name));
        }
    }

    void aLinkInTheFolderIsReplacedByAFileAndWhatItLedToIsNotTouched()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString folder = dir.filePath(QStringLiteral("out"));
        QVERIFY(QDir().mkpath(folder));
        const QString outside = writeFile(dir, QStringLiteral("outside.txt"), "KEEP");
        const QString nowhere = dir.filePath(QStringLiteral("nowhere.txt"));
        const QString good = folder + QStringLiteral("/a.docx"), dangling = folder + QStringLiteral("/b.docx");
        if (!QFile::link(outside, good) || !QFile::link(nowhere, dangling) || !QFileInfo(good).isSymLink() || !QFileInfo(dangling).isSymLink()) QSKIP("this system can't make symbolic links");
        auto read = [](const QString &path) {
            QFile f(path);
            return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("<missing>");
        };
        // Both links count as files that are already there, whether they lead anywhere or not.
        QCOMPARE(mergeFilesThatExist(folder, {"a.docx", "b.docx", "c.docx"}), 2);
        QString why;
        QVERIFY2(writeMergeFile(good, "NEW-A", &why), qPrintable(why));
        QVERIFY2(writeMergeFile(dangling, "NEW-B", &why), qPrintable(why));
        QVERIFY2(writeMergeFile(folder + QStringLiteral("/c.docx"), "NEW-C", &why), qPrintable(why));
        QCOMPARE(read(outside), QByteArray("KEEP"));
        QVERIFY(!QFileInfo::exists(nowhere));
        QVERIFY(!QFileInfo(good).isSymLink());
        QVERIFY(!QFileInfo(dangling).isSymLink());
        QCOMPARE(read(good), QByteArray("NEW-A"));
        QCOMPARE(read(dangling), QByteArray("NEW-B"));
        QCOMPARE(read(folder + QStringLiteral("/c.docx")), QByteArray("NEW-C"));
    }

    // (A letter file with the list linked, the people in it, Bo left out by the key (the address), and the window that has opened it.)
    static void makeLetterWindow(LetterWindow &l, const QByteArray &body = para(run("Dear ") + field("MERGEFIELD Name", "«Name»")))
    {
        QVERIFY(l.dir.isValid());
        l.list = writeList(l.dir, {"Ann,ann@example.com", "Bo,bo@example.com", "Cy,cy@example.com"});
        auto source = open(makeDocx(body, mergeSettings(l.list), QUrl::fromLocalFile(l.list).toString()));
        QVERIFY(source);
        mail::State &state = mail::stateOf(*source);
        QVERIFY(mail::loadSource(state, l.list));
        state.data.keyColumn = QStringLiteral("Email");
        state.data.include[1] = false;
        state.exclusions = exclusionsOf(state.data);
        state.changed = true;
        l.exclusions = state.exclusions;
        l.letter = writeFile(l.dir, QStringLiteral("letter.docx"), source->toDocx());
        l.window = std::make_unique<WriteWindow>();
        l.window->setNotifier([](const QString &, const QString &) {});
        QVERIFY(l.window->openFile(l.letter));
        l.window->act(QStringLiteral("mail.finish.files"))->setEnabled(true);
        l.window->act(QStringLiteral("mail.finish.edit"))->setEnabled(true);
    }

    void aPdfForEachRecipientHoldsNothingOfTheListOrOfWhoWasLeftOut()
    {
        LetterWindow l;
        makeLetterWindow(l);
        QVERIFY(!l.exclusions.keys.isEmpty());
        const QString folder = l.dir.filePath(QStringLiteral("letters"));
        Answerer answer;
        withDialog([&] { l.window->act(QStringLiteral("mail.finish.files"))->trigger(); }, QStringLiteral("mergeFilesDialog"), [&](QDialog *d) {
            d->findChild<QLineEdit *>(QStringLiteral("mergeFilesFolder"))->setText(folder);
            d->findChild<QLineEdit *>(QStringLiteral("mergeFilesPattern"))->setText(QStringLiteral("Letter to {Name}"));
            auto *kind = d->findChild<QComboBox *>(QStringLiteral("mergeFilesKind"));
            kind->setCurrentIndex(kind->findText(QStringLiteral("PDF (.pdf)")));
            QCOMPARE(kind->currentIndex(), 1);
        });
        answer.timer.stop();
        QCOMPARE(QDir(folder).entryList(QDir::Files, QDir::Name), (QStringList{"Letter to Ann.pdf", "Letter to Cy.pdf"}));
        // (the list's folder and file name, the one left out, how the left-out are kept, and the document's own link and settings: none may be in a file's bytes or in its metadata)
        QByteArrayList never{l.dir.path().toUtf8(), "list.csv", "bo@example.com", "Bo,", l.exclusions.salt.toUtf8(), "mergeexclusions", "mailMerge", "MERGEFIELD"};
        for (const QString &key : l.exclusions.keys) never << key.toUtf8();
        for (const QString &name : QDir(folder).entryList(QDir::Files)) {
            QFile f(QDir(folder).filePath(name));
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QByteArray pdf = f.readAll();
            QVERIFY(pdf.startsWith("%PDF"));
            // (the look is a real one: a needle put into a copy is found)
            QVERIFY((pdf + "list.csv").contains("list.csv"));
            for (const QByteArray &what : never) QVERIFY2(!pdf.contains(what), qPrintable(name + QStringLiteral(" holds ") + QString::fromUtf8(what)));
        }
        QVERIFY(answer.strays.isEmpty());
    }

    void saveEachAsFilesWhereAFileNameIsAFolderOrALinkToOneTouchesNothingOutsideAndSaysSo()
    {
        LetterWindow l;
        makeLetterWindow(l);
        const QString folder = l.dir.filePath(QStringLiteral("letters")), elsewhere = l.dir.filePath(QStringLiteral("elsewhere"));
        QVERIFY(QDir().mkpath(folder));
        QVERIFY(QDir().mkpath(elsewhere + QStringLiteral("/inner")));
        writeFile(l.dir, QStringLiteral("elsewhere/inner/keep.txt"), "KEEP");
        const QString toFolder = folder + QStringLiteral("/Letter to Ann.docx"), realFolder = folder + QStringLiteral("/Letter to Cy.docx");
        if (!QFile::link(elsewhere, toFolder) || !QFileInfo(toFolder).isSymLink()) QSKIP("this system can't make symbolic links");
        QVERIFY(QDir().mkpath(realFolder));
        writeFile(l.dir, QStringLiteral("letters/Letter to Cy.docx/held.txt"), "HELD");
        Answerer answer;
        withDialog([&] { l.window->act(QStringLiteral("mail.finish.files"))->trigger(); }, QStringLiteral("mergeFilesDialog"), [&](QDialog *d) {
            d->findChild<QLineEdit *>(QStringLiteral("mergeFilesFolder"))->setText(folder);
            d->findChild<QLineEdit *>(QStringLiteral("mergeFilesPattern"))->setText(QStringLiteral("Letter to {Name}"));
        });
        answer.timer.stop();
        // The link is taken away and a file made in its place; what it led to is as it was. The real folder is left whole, and the person is told in words which name could not be used.
        QVERIFY(!QFileInfo(toFolder).isSymLink());
        QVERIFY(QFileInfo(toFolder).isFile());
        QCOMPARE(QDir(elsewhere).entryList(QDir::AllEntries | QDir::NoDotAndDotDot, QDir::Name), (QStringList{"inner"}));
        QCOMPARE(QDir(elsewhere + QStringLiteral("/inner")).entryList(QDir::AllEntries | QDir::NoDotAndDotDot, QDir::Name), (QStringList{"keep.txt"}));
        QVERIFY(QFileInfo(realFolder).isDir());
        QCOMPARE(QDir(realFolder).entryList(QDir::AllEntries | QDir::NoDotAndDotDot, QDir::Name), (QStringList{"held.txt"}));
        QCOMPARE(QDir(l.dir.path()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot, QDir::Name), (QStringList{"elsewhere", "letter.docx", "letters", "list.csv"}));
        bool told = false;
        for (const QString &said : answer.said) told = told || (said.contains(QLatin1String("Letter to Cy.docx")) && said.contains(QLatin1String("can't be saved")));
        QVERIFY2(told, qPrintable(answer.said.join(QLatin1String(" | "))));
        QVERIFY(answer.strays.isEmpty());
    }

    void savingTwiceKeepsTheSaltAndTheKeysAndASavedCopyKeepsThemAndStillLeavesThemOut()
    {
        LetterWindow l;
        makeLetterWindow(l);
        const QString once = l.dir.filePath(QStringLiteral("once.docx")), twice = l.dir.filePath(QStringLiteral("twice.docx")), copy = l.dir.filePath(QStringLiteral("copy.docx"));
        const QString part = QStringLiteral("/word/mergeexclusions.json");
        auto read = [&](const QString &path) {
            QFile f(path);
            return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        };
        QVERIFY(l.window->saveTo(once));
        QVERIFY(l.window->saveTo(twice));
        const QByteArray first = partOf(read(once), part), second = partOf(read(twice), part);
        QVERIFY(!first.isEmpty());
        QCOMPARE(second, first);   // (the same bytes, so the same salt and the same keys)
        MergeExclusions a, b;
        QVERIFY(exclusionsFromBytes(first, &a));
        QVERIFY(exclusionsFromBytes(second, &b));
        QCOMPARE(a.salt, l.exclusions.salt);
        QCOMPARE(b, a);
        // Save a Copy: the copy has the salt and the keys of the original, and its exclusions still apply when its list is read.
        QVERIFY(l.window->saveTo(copy, true));
        MergeExclusions c;
        QVERIFY(exclusionsFromBytes(partOf(read(copy), part), &c));
        QCOMPARE(c, a);
        auto reopened = open(read(copy));
        QVERIFY(reopened);
        QVERIFY(mail::loadSource(mail::stateOf(*reopened), l.list));
        QCOMPARE(mail::stateOf(*reopened).data.include, (QVector<bool>{true, false, true}));
        // A document that was opened from a file and saved again keeps them too (the file it made, opened and saved once more).
        auto again = open(read(twice));
        QVERIFY(again);
        QCOMPARE(partOf(again->toDocx(), part), first);
    }

    // The question of an ASK or FILLIN field is a nested loop: while it is up the window can be closed or the document replaced, and the merge stops there without touching either.
    // `how`: 0 the window is deleted, 1 the document is replaced by another. `files`: one file for each recipient, else the merged document.
    void runAMergeThatAsksWhileTheWindowOrTheDocumentGoes(int how, bool files)
    {
        LetterWindow l;
        makeLetterWindow(l, para(run("Dear ") + field("MERGEFIELD Name", "«Name»") + field("FILLIN \"Who is asking?\" \\d \"me\"", "x")));
        WriteWindow *raw = l.window.release();   // (the test deletes it, or the end of the test does)
        QPointer<WriteWindow> guard(raw);
        QStringList said;
        raw->setNotifier([&](const QString &, const QString &text) { said << text; });
        const QString folder = l.dir.filePath(QStringLiteral("letters"));
        int asked = 0, boxes = 0;
        QTimer timer;
        QObject::connect(&timer, &QTimer::timeout, [&] {
            QWidget *top = QApplication::activeModalWidget();
            if (auto *question = qobject_cast<QInputDialog *>(top)) {
                if (asked) return;
                ++asked;
                if (how == 0) {
                    delete raw;
                } else {
                    raw->setDocument(WriteDoc::blank(), QString());
                    question->accept();   // (answered after the document went)
                }
            } else if (auto *box = qobject_cast<QMessageBox *>(top)) {
                ++boxes;
                said << box->text();
                box->accept();
            }
        });
        timer.start(0);
        if (files) {
            withDialog([&] { raw->act(QStringLiteral("mail.finish.files"))->trigger(); }, QStringLiteral("mergeFilesDialog"), [&](QDialog *d) {
                d->findChild<QLineEdit *>(QStringLiteral("mergeFilesFolder"))->setText(folder);
                d->findChild<QLineEdit *>(QStringLiteral("mergeFilesPattern"))->setText(QStringLiteral("Letter to {Name}"));
            });
        } else {
            raw->act(QStringLiteral("mail.finish.edit"))->trigger();
        }
        timer.stop();
        QCOMPARE(asked, 1);   // (the question was up once, and no other was asked)
        QCOMPARE(guard.isNull(), how == 0);
        // Nothing was made: the first file's question was the one that was up.
        QVERIFY(!QDir(folder).exists() || QDir(folder).entryList(QDir::Files).isEmpty());
        if (how == 0) {
            QVERIFY(said.isEmpty());   // (nobody is left to be told)
        } else {
            QVERIFY(said.join(QLatin1Char(' ')).contains(QLatin1String("The document is gone.")));
            delete raw;
        }
    }

    void aQuestionAskedInTheRunOfFilesStopsInWordsWhenTheDocumentOrWindowGoes()
    {
        runAMergeThatAsksWhileTheWindowOrTheDocumentGoes(0, true);
        runAMergeThatAsksWhileTheWindowOrTheDocumentGoes(1, true);
    }

    void aQuestionAskedInTheMergedDocumentStopsInWordsWhenTheDocumentOrWindowGoes()
    {
        runAMergeThatAsksWhileTheWindowOrTheDocumentGoes(0, false);
        runAMergeThatAsksWhileTheWindowOrTheDocumentGoes(1, false);
    }

    void saveEachCountsLinksInItsQuestionAndReplacesThemInsideTheFolder()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString folder = dir.filePath(QStringLiteral("letters"));
        QVERIFY(QDir().mkpath(folder));
        const QString outside = writeFile(dir, QStringLiteral("outside.txt"), "KEEP");
        const QString nowhere = dir.filePath(QStringLiteral("nowhere.txt"));
        const QString toOutside = folder + QStringLiteral("/Letter to Ann.docx"), toNowhere = folder + QStringLiteral("/Letter to Cy.docx");
        if (!QFile::link(outside, toOutside) || !QFile::link(nowhere, toNowhere) || !QFileInfo(toOutside).isSymLink()) QSKIP("this system can't make symbolic links");
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        write::WriteDoc *doc = w.document();
        QTextCursor c = w.view()->cursor();
        insertText(*doc, c, QStringLiteral("Dear "));
        QVERIFY(mail::insertRule(*doc, c, mail::mergeFieldCode(QStringLiteral("Name")), QStringLiteral("«Name»")));
        mail::State &state = mail::stateOf(*doc);
        state.settings.type = mail::kindValue(mail::Kind::Letters);
        state.data = threePeople();
        state.data.include[1] = false;
        state.loaded = true;
        w.act(QStringLiteral("mail.finish.files"))->setEnabled(true);
        Answerer answer;
        withDialog([&] { w.act(QStringLiteral("mail.finish.files"))->trigger(); }, QStringLiteral("mergeFilesDialog"), [&](QDialog *d) {
            d->findChild<QLineEdit *>(QStringLiteral("mergeFilesFolder"))->setText(folder);
            d->findChild<QLineEdit *>(QStringLiteral("mergeFilesPattern"))->setText(QStringLiteral("Letter to {Name}"));
        });
        answer.timer.stop();
        QVERIFY(!answer.said.isEmpty());
        QVERIFY2(answer.said.first().contains(QLatin1String("2 file")), qPrintable(answer.said.first()));   // (both links are in the question)
        QFile f(outside);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), QByteArray("KEEP"));
        QVERIFY(!QFileInfo::exists(nowhere));
        for (const QString &path : {toOutside, toNowhere}) {
            QVERIFY(!QFileInfo(path).isSymLink());
            QFile made(path);
            QVERIFY(made.open(QIODevice::ReadOnly));
            QVERIFY(open(made.readAll()));
        }
    }

    void inspectDocumentFindsAndRemovesTheRecipientsLeftOut()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        mail::State &state = mail::stateOf(*w.document());
        state.settings.type = mail::kindValue(mail::Kind::Letters);
        state.data = threePeople();
        state.data.keyColumn = QStringLiteral("Email");
        state.data.include[0] = false;
        state.data.include[1] = false;
        state.exclusions = exclusionsOf(state.data);
        state.changed = true;
        state.loaded = true;
        QVERIFY(!partOf(w.document()->toDocx(), QStringLiteral("/word/mergeexclusions.json")).isEmpty());
        auto row = [&] {
            for (const InspectItem &item : w.inspectItems())
                if (item.title.contains(QLatin1String("left out"))) return item;
            return InspectItem();
        };
        InspectItem item = row();
        QVERIFY(item.count);
        QCOMPARE(item.count(), 2);
        QCOMPARE(item.remove(), 2);
        QCOMPARE(row().count(), 0);
        QVERIFY(w.document()->isModified());
        const QByteArray saved = w.document()->toDocx();
        QVERIFY(partOf(saved, QStringLiteral("/word/mergeexclusions.json")).isEmpty());
        QVERIFY(!wholePackage(saved).contains("mergeexclusions"));
        auto again = open(saved);
        QVERIFY(again);
        QVERIFY(mail::stateIfAny(*again)->exclusions.isEmpty());
        // By place, the count is the places.
        state.data.keyColumn.clear();
        state.data.include = {false, true, false};
        state.exclusions = exclusionsOf(state.data);
        QCOMPARE(row().count(), 2);
    }

    void aRunOfFilesStopsBeforeTheNextFileWhenItsWindowGoes()
    {
        for (const int how : {0, 1, 2}) {   // the window closed, the window destroyed, the program quitting
            QuitTaker quitTaker;
            QTemporaryDir dir;
            QVERIFY(dir.isValid());
            const QString folder = dir.filePath(QStringLiteral("out"));
            QPointer<QWidget> win = new QWidget;
            win->show();
            Answerer answer;
            int made = 0;
            const MergeFilesResult res = runMergeFiles(win, folder, {0, 1, 2, 3, 4}, {"a.txt", "b.txt", "c.txt", "d.txt", "e.txt"}, [&](int row, const QString &path, QString *why) {
                if (!writeMergeFile(path, QByteArray::number(row), why)) return false;
                if (++made == 2) {
                    if (how == 0) win->close();
                    else if (how == 1) delete win.data();
                    else sendQuit();
                }
                return true;
            });
            answer.timer.stop();
            QCOMPARE(made, 2);
            QCOMPARE(quitTaker.seen, how == 2 ? 1 : 0);
            QCOMPARE(res.written, 2);
            QVERIFY(res.stopped);
            QCOMPARE(QDir(folder).entryList(QDir::Files).size(), 2);
            QVERIFY2(answer.said.isEmpty(), qPrintable(answer.said.join(QLatin1Char('|'))));   // (a window that is gone is told nothing)
            QVERIFY(answer.strays.isEmpty());
            if (how == 1) QVERIFY(!win);
            else {
                QVERIFY(win);
                QVERIFY(!mergeFilesRunning(win));
                delete win.data();
            }
        }
    }

    void aSecondRunOrCommandIsRefusedWhileFilesAreBeingMade()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString folder = dir.filePath(QStringLiteral("out"));
        QWidget win;
        win.show();
        Answerer answer;
        bool running = false, commandRefused = false, runRefused = false;
        int nestedCalls = 0, nestedWritten = -1;
        const MergeFilesResult res = runMergeFiles(&win, folder, {0, 1, 2}, {"a.txt", "b.txt", "c.txt"}, [&](int row, const QString &path, QString *why) {
            if (row == 1) {
                running = mergeFilesRunning(&win);
                commandRefused = refuseWhileMergeFilesRun(&win);
                const MergeFilesResult nested = runMergeFiles(&win, folder, {0}, {"nested.txt"}, [&](int, const QString &, QString *) { ++nestedCalls; return true; });
                nestedWritten = nested.written;
                runRefused = !nested.error.isEmpty();
            }
            return writeMergeFile(path, "x", why);
        });
        answer.timer.stop();
        QVERIFY(running);
        QVERIFY(commandRefused);
        QVERIFY(runRefused);
        QCOMPARE(nestedCalls, 0);
        QCOMPARE(nestedWritten, 0);
        QCOMPARE(res.written, 3);
        QVERIFY(!mergeFilesRunning(&win));
        QVERIFY(!QFileInfo::exists(folder + QStringLiteral("/nested.txt")));
        int told = 0;
        for (const QString &said : answer.said) told += said.contains(QLatin1String("still being saved"));
        QCOMPARE(told, 2);
        QVERIFY(answer.strays.isEmpty());
    }

    void saveEachStopsBeforeTheNextFileWhenTheWindowOrTheDocumentGoesOrChanges()
    {
        for (const int how : {0, 1, 2, 3}) {   // the window closed, the document edited, the program quitting, commands tried
            QuitTaker quitTaker;
            QTemporaryDir dir;
            QVERIFY(dir.isValid());
            const QString folder = dir.filePath(QStringLiteral("letters"));
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            write::WriteDoc *doc = w.document();
            QTextCursor c = w.view()->cursor();
            insertText(*doc, c, QStringLiteral("Dear "));
            QVERIFY(mail::insertRule(*doc, c, mail::mergeFieldCode(QStringLiteral("Name")), QStringLiteral("«Name»")));
            mail::State &state = mail::stateOf(*doc);
            state.settings.type = mail::kindValue(mail::Kind::Letters);
            state.data = threePeople();
            state.loaded = true;
            w.act(QStringLiteral("mail.finish.files"))->setEnabled(true);
            w.act(QStringLiteral("mail.finish.edit"))->setEnabled(true);
            w.show();
            Answerer answer;
            w.afterMergeFileForTest = [&](int made) {
                if (made != 1) return;
                if (how == 0) {
                    doc->setModified(false);
                    w.close();
                } else if (how == 1) {
                    QTextCursor edit(doc->story());
                    insertText(*doc, edit, QStringLiteral("x"));
                } else if (how == 2) {
                    sendQuit();
                } else {
                    w.act(QStringLiteral("mail.finish.edit"))->trigger();
                    w.act(QStringLiteral("mail.finish.files"))->trigger();
                }
            };
            withDialog([&] { w.act(QStringLiteral("mail.finish.files"))->trigger(); }, QStringLiteral("mergeFilesDialog"), [&](QDialog *d) {
                d->findChild<QLineEdit *>(QStringLiteral("mergeFilesFolder"))->setText(folder);
                d->findChild<QLineEdit *>(QStringLiteral("mergeFilesPattern"))->setText(QStringLiteral("Letter to {Name}"));
            });
            answer.timer.stop();
            const int files = int(QDir(folder).entryList(QDir::Files).size());
            QCOMPARE(files, how == 3 ? 3 : 1);
            QCOMPARE(quitTaker.seen, how == 2 ? 1 : 0);
            QVERIFY(answer.strays.isEmpty());
            if (how == 3) {
                int told = 0;
                for (const QString &said : answer.said) told += said.contains(QLatin1String("still being saved"));
                QCOMPARE(told, 2);
            }
            // Every file that was made is a whole document of its own.
            for (const QString &name : QDir(folder).entryList(QDir::Files)) {
                QFile f(QDir(folder).filePath(name));
                QVERIFY(f.open(QIODevice::ReadOnly));
                QVERIFY(open(f.readAll()));
            }
            QVERIFY(!mergeFilesRunning(&w));
        }
    }

    void twoNamesThatDifferOnlyByHowALetterIsComposedAreTheSameName()
    {
        MergeSource m;
        m.fields = {"Name"};
        for (const QString &n : {QStringLiteral("José"), QStringLiteral("José"), QStringLiteral("JOSÉ")}) {
            m.rows << QStringList{n};
            m.include << true;
        }
        const QStringList names = mergeFileNames(m, {0, 1, 2}, QStringLiteral("{Name}"), QStringLiteral(".docx"));
        QCOMPARE(names.size(), 3);
        QSet<QString> seen;
        for (const QString &n : names) seen.insert(n.normalized(QString::NormalizationForm_C).toCaseFolded());
        QCOMPARE(seen.size(), 3);
        QVERIFY(names[1].contains(QLatin1String("(2)")));
        QVERIFY(names[2].contains(QLatin1String("(3)")));
    }

    void aDocumentWithNoMergeGetsOneOnlyWhenOneIsMade()
    {
        auto doc = WriteDoc::blank();
        QVERIFY(!mail::stateIfAny(*doc));
        QVERIFY(!partOf(doc->toDocx(), QStringLiteral("/word/settings.xml")).contains("mailMerge"));
        mail::State &state = mail::stateOf(*doc);
        state.settings.type = mail::kindValue(mail::Kind::Labels);
        state.changed = true;
        const QByteArray settings = partOf(doc->toDocx(), QStringLiteral("/word/settings.xml"));
        office::wml::MailMergeSettings back;
        QVERIFY(office::wml::readMailMerge(settings, &back));
        QCOMPARE(back.type, QStringLiteral("mailingLabels"));
    }

    void aSheetOfLabelsIsATableWithACellForEachLabel()
    {
        const QVector<mail::LabelSheet> sheets = mail::labelSheets();
        QVERIFY(sheets.size() >= 8);
        // The names say the count and the size, and nothing else.
        for (const mail::LabelSheet &s : sheets) QVERIFY2(QRegularExpression(QStringLiteral("^\\d+ per sheet, [0-9 /.]+ x [0-9 /.]+ (in|mm)(, A4)?$")).match(s.name).hasMatch(), qPrintable(s.name));
        QCOMPARE(sheets.first().perPage(), 30);
        QVERIFY(sheets.first().name.contains(QStringLiteral("1 x 2 5/8 in")));
        auto doc = mail::labelDocument(sheets.first(), [](int i) { return mail::tightParagraph(mail::textRuns(QStringLiteral("Label %1").arg(i + 1))); });
        QVERIFY(doc);
        const QByteArray saved = doc->toDocx();
        const QByteArray xml = partOf(saved, QStringLiteral("/word/document.xml"));
        QCOMPARE(xml.count("<w:tbl>"), 1);
        QCOMPARE(xml.count("<w:tr>") + xml.count("<w:tr "), 10);
        QCOMPARE(xml.count("<w:tc>"), 10 * (3 + 2));   // (a label's cell, and a narrow one between labels)
        QVERIFY(xml.contains("w:w=\"12240\"") && xml.contains("w:h=\"15840\""));
        QVERIFY(textOf(*doc).contains(QStringLiteral("Label 1|")) && textOf(*doc).contains(QStringLiteral("Label 30")));
        // Each sheet of the list is one page, even one that fills the paper.
        for (const mail::LabelSheet &sheet : sheets) {
            auto page = mail::labelDocument(sheet, [](int) { return mail::tightParagraph(mail::textRuns(QStringLiteral("x"))); });
            QVERIFY2(page, qPrintable(sheet.name));
            QVERIFY2(page->pager().pageCount() == 1, qPrintable(sheet.name));
        }
        auto again = open(saved);
        QVERIFY(again);
        QCOMPARE(textOf(*again), textOf(*doc));
    }

    void aLabelMergeFillsEachLabelWithTheNextRecordAndStartsAnotherPage()
    {
        mail::LabelSheet small = mail::labelSheets().first();
        small.columns = 2;
        small.rows = 2;
        auto doc = mail::labelDocument(small, [](int i) {
            QByteArray runs = mail::fieldRuns(mail::mergeFieldCode(QStringLiteral("First Name")), QStringLiteral("\u00ABFirst Name\u00BB"));
            if (i > 0) runs = mail::fieldRuns(QStringLiteral("NEXT"), QString()) + runs;
            return mail::tightParagraph(runs);
        });
        QVERIFY(doc);
        MergeSource m = people();
        m.fields = {"First Name"};
        m.rows = {{"A"}, {"B"}, {"C"}, {"D"}, {"E"}};
        m.include = QVector<bool>(5, true);
        mail::MergeOptions options;
        QString error;
        auto merged = mail::mergeToDocument(*doc, m, {}, options, &error);
        QVERIFY2(merged, qPrintable(error));
        const QString text = textOf(*merged);
        // The first page holds A to D; the second begins with E, and its other labels are empty.
        QVERIFY2(text.indexOf(QLatin1Char('A')) < text.indexOf(QLatin1Char('B')) && text.indexOf(QLatin1Char('B')) < text.indexOf(QLatin1Char('C')) && text.indexOf(QLatin1Char('D')) < text.indexOf(QLatin1Char('E')),
                 qPrintable(text));
        QCOMPARE(merged->pager().pageCount(), 2);   // (a second page with E; no page for the paragraph that follows a table)
        auto again = open(merged->toDocx());
        QVERIFY(again);
        QCOMPARE(again->pager().pageCount(), merged->pager().pageCount());
    }

    void anEnvelopeAddedToADocumentIsItsFirstPageWithItsOwnSize()
    {
        auto doc = open(makeDocx(para(run("Dear Nora,")) + para(run("Thank you."))));
        QVERIFY(doc);
        QCOMPARE(doc->sectionCount(), 1);
        auto env = mail::envelopeDocument(mail::envelopeSizes().first(), QStringLiteral("Mara"), mail::textRuns(QStringLiteral("Nora Pell")));
        QVERIFY(env);
        QVERIFY(mail::addAsFirstSection(*doc, *env));
        QCOMPARE(doc->sectionCount(), 2);
        QCOMPARE(doc->sectionProps(0).pageW, 13680);
        QCOMPARE(doc->sectionProps(0).orient, QStringLiteral("landscape"));
        QCOMPARE(doc->sectionProps(1).pageW, 12240);   // (the letter is as it was)
        QVERIFY(textOf(*doc).contains(QStringLiteral("Nora Pell")) && textOf(*doc).contains(QStringLiteral("Dear Nora,|Thank you.")));
        QVERIFY(textOf(*doc).indexOf(QStringLiteral("Nora Pell")) < textOf(*doc).indexOf(QStringLiteral("Dear Nora")));
        QCOMPARE(doc->pager().pageCount(), 2);
        // One step takes it away.
        doc->undo();
        QCOMPARE(doc->sectionCount(), 1);
        QCOMPARE(textOf(*doc), QStringLiteral("Dear Nora,|Thank you."));
        // It saves and opens again.
        doc->redo();
        auto again = open(doc->toDocx());
        QVERIFY(again);
        QCOMPARE(again->sectionCount(), 2);
        QCOMPARE(again->sectionProps(0).pageW, 13680);
    }

    void anEnvelopeIsAPageOfTheEnvelopesSize()
    {
        const QVector<mail::EnvelopeSize> sizes = mail::envelopeSizes();
        QVERIFY(sizes.size() >= 8);
        auto doc = mail::envelopeDocument(sizes.first(), QStringLiteral("Mara\n1 Way"), mail::textRuns(QStringLiteral("Nora Pell\n1 Quarry Ct")));
        QVERIFY(doc);
        const QByteArray xml = partOf(doc->toDocx(), QStringLiteral("/word/document.xml"));
        QVERIFY(xml.contains("w:w=\"13680\"") && xml.contains("w:h=\"5940\""));   // (9 1/2 by 4 1/8 inches)
        QVERIFY(xml.contains("w:orient=\"landscape\""));
        QVERIFY(textOf(*doc).contains(QStringLiteral("Nora Pell")) && textOf(*doc).contains(QStringLiteral("Mara")));
        QCOMPARE(doc->pager().pageCount(), 1);
        // For a merge its delivery address is an address block.
        auto template_ = mail::envelopeDocument(sizes.first(), QString(), mail::fieldRuns(mail::addressBlockCode(QString()), QStringLiteral("\u00ABAddress Block\u00BB")));
        QVERIFY(template_);
        mail::MergeOptions options;
        auto merged = mail::mergeToDocument(*template_, people(), {}, options);
        QVERIFY(merged);
        QVERIFY(textOf(*merged).contains(QStringLiteral("Arlington, VA 22201")));
        QCOMPARE(merged->pager().pageCount(), 3);   // (three recipients: a page each)
    }

    // ---- the way an envelope is fed

    void aFeedHasANameAndATurnAndAPlaceOnTheSheet()
    {
        using F = mail::EnvelopeFeed;
        int seen = 0;
        for (F::Edge edge : {F::Edge::Long, F::Edge::Short})
            for (F::Place place : {F::Place::Left, F::Place::Center, F::Place::Right})
                for (F::Face face : {F::Face::Up, F::Face::Down})
                    for (bool clockwise : {true, false}) {
                        F f;
                        f.edge = edge;
                        f.place = place;
                        f.face = face;
                        f.clockwise = clockwise;
                        const QString name = mail::feedBookmarkName(f);
                        QVERIFY2(bookmarkNameProblem(name.mid(1)).isEmpty() && name.size() <= kMostBookmarkNameLength, qPrintable(name));
                        const auto back = mail::feedFromBookmarkName(name);
                        QVERIFY(back.has_value());
                        QVERIFY2(*back == f, qPrintable(name));
                        ++seen;
                    }
        QCOMPARE(seen, 24);
        QVERIFY(!mail::feedFromBookmarkName(QStringLiteral("_EnvFeed_Long_Middle_Up_Cw")).has_value());
        QVERIFY(!mail::feedFromBookmarkName(QStringLiteral("Chapter_One")).has_value());
        // How far the page is turned.
        F f;
        QCOMPARE(mail::feedTurn(f), 0);
        f.face = F::Face::Down;
        QCOMPARE(mail::feedTurn(f), 180);
        f.edge = F::Edge::Short;
        QCOMPARE(mail::feedTurn(f), 270);   // (clockwise 90, and 180 more face down)
        f.clockwise = false;
        QCOMPARE(mail::feedTurn(f), 90);
        f.face = F::Face::Up;
        QCOMPARE(mail::feedTurn(f), 270);
        f.clockwise = true;
        QCOMPARE(mail::feedTurn(f), 90);
        // Where the corners of a page of 600 by 300 points go on the sheet.
        const QSizeF page(600, 300);
        QCOMPARE(mail::turnedPageSheet(page, 0), page);
        QCOMPARE(mail::turnedPageSheet(page, 180), page);
        QCOMPARE(mail::turnedPageSheet(page, 90), QSizeF(300, 600));
        QCOMPARE(mail::turnedPageSheet(page, 270), QSizeF(300, 600));
        QCOMPARE(mail::pageOnSheet(page, 0).map(QPointF(0, 0)), QPointF(0, 0));
        QCOMPARE(mail::pageOnSheet(page, 90).map(QPointF(0, 0)), QPointF(300, 0));     // (the top left goes to the top right)
        QCOMPARE(mail::pageOnSheet(page, 90).map(QPointF(600, 300)), QPointF(0, 600));
        QCOMPARE(mail::pageOnSheet(page, 180).map(QPointF(0, 0)), QPointF(600, 300));
        QCOMPARE(mail::pageOnSheet(page, 270).map(QPointF(0, 0)), QPointF(0, 600));    // (the top left goes to the bottom left)
        QCOMPARE(mail::pageOnSheet(page, 270).map(QPointF(600, 300)), QPointF(300, 0));
    }

    void anEnvelopeKeepsItsFeedAddedAndSavedInEveryFormatThatCanHoldIt()
    {
        using F = mail::EnvelopeFeed;
        F feed;
        feed.edge = F::Edge::Short;
        feed.place = F::Place::Right;
        feed.face = F::Face::Down;
        feed.clockwise = false;
        auto doc = open(makeDocx(para(run("Dear Nora,")) + para(run("Thank you."))));
        QVERIFY(doc);
        QVERIFY(!mail::envelopeFeedOf(*doc).has_value());
        QVERIFY(!doc->toDocx().contains("_EnvFeed"));   // (a document with no envelope is saved as it was)
        auto env = mail::envelopeDocument(mail::envelopeSizes().first(), QStringLiteral("Mara"), mail::textRuns(QStringLiteral("Nora Pell")), feed);
        QVERIFY(env);
        QVERIFY(mail::addAsFirstSection(*doc, *env));
        auto check = [&](WriteDoc &d, const char *what) {
            const auto found = mail::envelopeFeedOf(d);
            QVERIFY2(found.has_value(), what);
            QVERIFY2(found->feed == feed, what);
            QCOMPARE(found->section, 0);
        };
        check(*doc, "added");
        // One step takes it away with the envelope.
        doc->undo();
        QVERIFY(!mail::envelopeFeedOf(*doc).has_value());
        doc->redo();
        check(*doc, "added again");
        auto docx = open(doc->toDocx());
        QVERIFY(docx);
        check(*docx, "docx");
        QString error;
        auto odt = WriteDoc::fromOdt(doc->toOdt(), &error);
        QVERIFY2(odt, qPrintable(error));
        check(*odt, "odt");
        // (RTF has no hidden bookmark to keep it in: the page is saved as it is laid, and the person is told)
        QStringList notes;
        auto rtf = WriteDoc::fromRtf(doc->toRtf(&error, &notes), &error);
        QVERIFY2(rtf, qPrintable(error));
        QVERIFY(!mail::envelopeFeedOf(*rtf).has_value());
        QVERIFY2(notes.join(QLatin1Char('|')).contains(QStringLiteral("envelope goes into the printer")), qPrintable(notes.join(QLatin1Char('|'))));
        QCOMPARE(rtf->sectionProps(0).pageW, 13680);
        // The letter after it is as it was.
        QCOMPARE(docx->sectionCount(), 2);
        QCOMPARE(docx->sectionProps(1).pageW, 12240);
    }

    // The Print screen shows a fed envelope as it will come out: the sheet's sides exchanged, the page turned; the links of the printed file are over the turned words; and the screen says when the turn is left out.
    void thePrintScreenShowsTheEnvelopeAsItComesOut()
    {
        using F = mail::EnvelopeFeed;
        F fed;
        fed.edge = F::Edge::Short;   // (clockwise: 90 degrees)
        auto make = [&](const std::optional<F> &feed) {
            auto doc = open(makeDocx(para(run("Dear Nora,"))));
            auto env = mail::envelopeDocument(mail::envelopeSizes().first(), QStringLiteral("Mara"), field("HYPERLINK \"https://example.org/\"", "Nora Pell"), feed);
            if (!doc || !env || !mail::addAsFirstSection(*doc, *env)) return std::unique_ptr<WriteDoc>();
            return doc;
        };
        WriteWindow upright;
        upright.setNotifier([](const QString &, const QString &) {});
        upright.setDocument(make(std::nullopt), QString());
        upright.view()->paginateAll();
        WriteWindow turnedWindow;
        turnedWindow.setNotifier([](const QString &, const QString &) {});
        turnedWindow.setDocument(make(fed), QString());
        turnedWindow.view()->paginateAll();
        const WriteOutputOptions o;
        // The sheet: the page's sides exchanged; the letter after it is as it was.
        const QSizeF page = upright.outputPageSize(o, 0);
        QVERIFY(page.width() > page.height());
        const QSizeF sheet = turnedWindow.outputPageSize(o, 0);
        QVERIFY(std::abs(sheet.width() - page.height()) < 0.5 && std::abs(sheet.height() - page.width()) < 0.5);
        QCOMPARE(turnedWindow.outputPageSize(o, 1), upright.outputPageSize(o, 1));
        // The picture: the upright page's picture turned a quarter turn clockwise.
        const QImage plain = upright.outputPageImage(o, 0, 684);
        const QImage shown = turnedWindow.outputPageImage(o, 0, 297);
        QVERIFY(!plain.isNull() && !shown.isNull());
        const QImage want = plain.transformed(QTransform().rotate(90)).scaled(shown.size());
        int inked = 0;
        const int differ = squaresDiffering(shown, want, &inked);
        QVERIFY2(inked > 20 && differ * 10 < inked, qPrintable(QStringLiteral("%1 of %2 squares differ").arg(differ).arg(inked)));
        // The links of the printed file: where the unturned page puts the address's link, turned with the page.
        QVector<int> pages{0};
        write::SheetLayout plainLayout, layout;
        const QVector<PdfLink> before = write::sheetLinks(*upright.document(), pages, plainLayout);
        QCOMPARE(before.size(), 1);
        QVector<int> sections{0, 1};
        const QHash<int, int> turns = mail::envelopeTurns(*turnedWindow.document(), sections);
        QCOMPARE(turns.value(0), 90);
        layout.turnOf = [turns](const flow::MaterializedPage &p) { return turns.value(p.section, 0); };
        const QVector<PdfLink> after = write::sheetLinks(*turnedWindow.document(), pages, layout);
        QCOMPARE(after.size(), 1);
        // (page 0 of the unturned sheet is 684 by 297: a point from the bottom left (x, y) is x across and 297 - y down the page; a quarter turn clockwise puts it 297 - down, across, on a sheet 297 by 684)
        const QRectF u = before[0].rect;
        const QRectF want90(QPointF(u.top(), 684 - u.right()), QPointF(u.bottom(), 684 - u.left()));
        QVERIFY2(std::abs(after[0].rect.left() - want90.left()) < 1.5 && std::abs(after[0].rect.right() - want90.right()) < 1.5 && std::abs(after[0].rect.top() - want90.top()) < 1.5 && std::abs(after[0].rect.bottom() - want90.bottom()) < 1.5,
                 qPrintable(QStringLiteral("link %1,%2 %3x%4 want %5,%6 %7x%8").arg(after[0].rect.x()).arg(after[0].rect.y()).arg(after[0].rect.width()).arg(after[0].rect.height()).arg(want90.x()).arg(want90.y()).arg(want90.width()).arg(want90.height())));
        // The screen says when the turn is left out (pages share a sheet), and only then.
        turnedWindow.showFileScreen(QStringLiteral("print"));
        FileScreen *screen = turnedWindow.findChild<FileScreen *>();
        QVERIFY(screen);
        auto *note = screen->findChild<QLabel *>(QStringLiteral("printEnvelopeNote"));
        auto *perSheet = screen->findChild<QComboBox *>(QStringLiteral("printPerSheet"));
        QVERIFY(note && perSheet);
        QVERIFY(!note->isVisibleTo(screen));
        perSheet->setCurrentIndex(perSheet->findData(2));
        QTRY_VERIFY(note->isVisibleTo(screen));
        perSheet->setCurrentIndex(perSheet->findData(1));
        QTRY_VERIFY(!note->isVisibleTo(screen));
    }

    // Each envelope is turned by the feed mark of its own section; a mark anywhere else turns nothing.
    void eachEnvelopeIsTurnedByItsOwnMark()
    {
        using F = mail::EnvelopeFeed;
        QTemporaryDir dir;
        // The sheets a document prints on, and the turn each of its pages was given (the page's own turn on its sheet).
        auto print = [&](std::unique_ptr<WriteDoc> doc, int pages, QList<QTransform> *placed, QList<QSizeF> *pageSizes, QList<QSizeF> *sheets) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.setDocument(std::move(doc), QString());
            w.view()->paginateAll();
            QCOMPARE(w.view()->pageCount(), pages);
            const ObserverGuard guard;
            write::setPaintObserver([&](const flow::MaterializedPage &page, const write::PageDrawing &d) {
                *placed << d.onSheet;
                *pageSizes << page.size;
            });
            const QString path = dir.filePath(QStringLiteral("two%1.pdf").arg(pages));
            w.setSavePathChooser([&](const QString &, const QString &) { return path; });
            WriteOutputOptions o;
            o.toFile = true;
            QVERIFY(w.printOutput(o));
            write::setPaintObserver(nullptr);
            QFile f(path);
            QVERIFY(f.open(QIODevice::ReadOnly));
            const jp::PdfDocument pdf(f.readAll());
            QVERIFY(pdf.isValid());
            for (int i = 0; i < pdf.pageCount(); ++i) *sheets << pdf.pageSize(i);
        };
        {
            // Two envelopes fed differently, then a letter: the first sideways (short edge, clockwise), the second upside down (long edge, face down).
            F sideways;
            sideways.edge = F::Edge::Short;
            F upsideDown;
            upsideDown.face = F::Face::Down;
            auto doc = open(makeDocx(para(run("Dear Nora,"))));
            QVERIFY(doc);
            auto second = mail::envelopeDocument(mail::envelopeSizes().first(), QStringLiteral("Mara"), mail::textRuns(QStringLiteral("Nora Pell")), upsideDown);
            auto first = mail::envelopeDocument(mail::envelopeSizes().first(), QStringLiteral("Mara"), mail::textRuns(QStringLiteral("Ivo Quist")), sideways);
            QVERIFY(second && first && mail::addAsFirstSection(*doc, *second) && mail::addAsFirstSection(*doc, *first));
            QList<QTransform> placed;
            QList<QSizeF> sizes, sheets;
            print(std::move(doc), 3, &placed, &sizes, &sheets);
            QCOMPARE(placed.size(), 3);
            QCOMPARE(sheets.size(), 3);
            QVERIFY(placed[0] == mail::pageOnSheet(sizes[0], 90));
            QVERIFY(placed[1] == mail::pageOnSheet(sizes[1], 180));
            QVERIFY(placed[2].isIdentity());
            QVERIFY(sheets[0].height() > sheets[0].width());   // (sideways: the sheet's sides are exchanged)
            QVERIFY(sheets[1].width() > sheets[1].height());
            QVERIFY(sheets[2].height() > sheets[2].width());   // (the letter)
        }
        {
            // A mark pasted into an ordinary landscape page turns nothing; nor does one in a page of an envelope's size that is not the box's (a second page makes it so too).
            const QByteArray mark = "<w:p><w:bookmarkStart w:id=\"7\" w:name=\"_EnvFeed_Short_Center_Up_Cw\"/><w:bookmarkEnd w:id=\"7\"/><w:r><w:t>Landscape</w:t></w:r></w:p>";
            const QByteArray sect = "<w:sectPr><w:pgSz w:w=\"15840\" w:h=\"12240\" w:orient=\"landscape\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/></w:sectPr>";
            auto doc = open(makeDocx(mark + sect));
            QVERIFY(doc);
            QVERIFY(mail::envelopeFeedOf(*doc).has_value());   // (the mark is there)
            QList<QTransform> placed;
            QList<QSizeF> sizes, sheets;
            print(std::move(doc), 1, &placed, &sizes, &sheets);
            QCOMPARE(placed.size(), 1);
            QVERIFY2(sizes[0].width() > sizes[0].height(), qPrintable(QStringLiteral("%1x%2").arg(sizes[0].width()).arg(sizes[0].height())));
            QVERIFY(placed[0].isIdentity());
            QVERIFY(sheets[0].width() > sheets[0].height());
        }
    }

    // The printed page of an envelope: the sheet is the page's size, or its sides exchanged, and the address lands on the side the picture shows.
    void aPrintedEnvelopeIsTurnedForTheWayItIsFed()
    {
        using F = mail::EnvelopeFeed;
        struct Case {
            F::Edge edge;
            F::Face face;
            bool clockwise;
            int turn;
        };
        const Case cases[] = {
            {F::Edge::Long, F::Face::Up, true, 0},
            {F::Edge::Long, F::Face::Down, true, 180},
            {F::Edge::Short, F::Face::Up, true, 90},
            {F::Edge::Short, F::Face::Up, false, 270},
            {F::Edge::Short, F::Face::Down, true, 270},
            {F::Edge::Short, F::Face::Down, false, 90},
        };
        QTemporaryDir dir;
        auto boxes = [](const QString &path) {
            QFile f(path);
            f.open(QIODevice::ReadOnly);
            QList<QSizeF> sizes;
            static const QRegularExpression box(QStringLiteral("/MediaBox\\s*\\[\\s*0\\s+0\\s+([0-9.]+)\\s+([0-9.]+)\\s*\\]"));
            auto it = box.globalMatch(QString::fromLatin1(f.readAll()));
            while (it.hasNext()) {
                const auto m = it.next();
                sizes << QSizeF(m.captured(1).toDouble(), m.captured(2).toDouble());
            }
            return sizes;
        };
        int jobs = 0;
        QImage unturned;
        for (const Case &k : cases) {
            F feed;
            feed.edge = k.edge;
            feed.face = k.face;
            feed.clockwise = k.clockwise;
            auto doc = open(makeDocx(para(run("Dear Nora,"))));
            QVERIFY(doc);
            auto env = mail::envelopeDocument(mail::envelopeSizes().first(), QStringLiteral("Mara"), mail::textRuns(QStringLiteral("Nora Pell")), feed);
            QVERIFY(env && mail::addAsFirstSection(*doc, *env));
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.setDocument(std::move(doc), QString());
            w.view()->paginateAll();
            QCOMPARE(w.view()->pageCount(), 2);
            QVector<QTransform> placed;
            QVector<QSizeF> pageSizes;
            QRectF address;
            const ObserverGuard guard;
            write::setPaintObserver([&](const flow::MaterializedPage &page, const write::PageDrawing &d) {
                placed << d.onSheet;
                pageSizes << page.size;
            });
            const QString path = dir.filePath(QStringLiteral("job%1.pdf").arg(++jobs));
            w.setSavePathChooser([&](const QString &, const QString &) { return path; });
            WriteOutputOptions o;
            o.toFile = true;
            QVERIFY(w.printOutput(o));
            write::setPaintObserver(nullptr);
            const QString what = QStringLiteral("turn %1").arg(k.turn);
            QCOMPARE(mail::feedTurn(feed), k.turn);
            QCOMPARE(placed.size(), 2);
            // The envelope's page: its sheet is as the turn says; the letter after it is as it was.
            const QList<QSizeF> sheets = boxes(path);
            QCOMPARE(sheets.size(), 2);
            const QSizeF page = pageSizes[0];
            QVERIFY2(page.width() > page.height(), qPrintable(what));
            const QSizeF want = mail::turnedPageSheet(page, k.turn);
            QVERIFY2(std::abs(sheets[0].width() - want.width()) < 2 && std::abs(sheets[0].height() - want.height()) < 2, qPrintable(what + QStringLiteral(": %1x%2").arg(sheets[0].width()).arg(sheets[0].height())));
            QVERIFY2(sheets[1].height() > sheets[1].width(), qPrintable(what));   // (the letter is upright)
            QVERIFY2(placed[1].isIdentity(), qPrintable(what));
            // The address is the page's last line; where it is on the sheet.
            const auto lines = w.document()->pager().lines(0);
            QVERIFY(!lines.isEmpty());
            address = placed[0].mapRect(lines.last().rect);
            // The sheet's left edge is the page's left (turned 0), bottom (90), right (180), or top (270) edge; its top edge is the page's top, left, bottom, or right one.
            const QRectF line = lines.last().rect;
            const QPointF at = line.center();
            auto away = [&](char edge) { return edge == 'l' ? at.x() : edge == 'r' ? page.width() - at.x() : edge == 't' ? at.y() : page.height() - at.y(); };
            const char *leftEdge = k.turn == 0 ? "l" : k.turn == 90 ? "b" : k.turn == 180 ? "r" : "t";
            const char *topEdge = k.turn == 0 ? "t" : k.turn == 90 ? "l" : k.turn == 180 ? "b" : "r";
            const QPointF onSheet = address.center();
            QVERIFY2(std::abs(onSheet.x() - away(*leftEdge)) < 0.5 && std::abs(onSheet.y() - away(*topEdge)) < 0.5, qPrintable(what + QStringLiteral(": %1,%2").arg(onSheet.x()).arg(onSheet.y())));
            QVERIFY2(QRectF(QPointF(0, 0), want).contains(address), qPrintable(what));
            // What is PAINTED: the sheet's picture is the unturned page's picture (the first case) turned by as many degrees clockwise, ink for ink.
            QFile written(path);
            QVERIFY(written.open(QIODevice::ReadOnly));
            const jp::PdfDocument pdf(written.readAll());
            QVERIFY(pdf.isValid());
            const QImage sheetImage = pdf.render(0, (sheets[0] * 2).toSize());
            QVERIFY2(!sheetImage.isNull(), qPrintable(what));
            if (k.turn == 0) unturned = sheetImage;
            QVERIFY(!unturned.isNull());
            const QImage want90s = unturned.transformed(QTransform().rotate(k.turn));
            QCOMPARE(want90s.size(), sheetImage.size());
            // (glyphs turned are not the same pixels, so the pictures are compared in squares of 6 pixels: has ink or not)
            int inked = 0;
            const int differ = squaresDiffering(sheetImage, want90s, &inked);
            QVERIFY2(inked > 20, qPrintable(what + QStringLiteral(": only %1 inked squares").arg(inked)));
            QVERIFY2(differ * 10 < inked, qPrintable(what + QStringLiteral(": %1 of %2 inked squares are not where the turned page has them").arg(differ).arg(inked)));
        }
        // An envelope with no feed, and one fed long edge first face up, are printed as they are laid.
        for (int which = 0; which < 2; ++which) {
            auto env = which == 0 ? mail::envelopeDocument(mail::envelopeSizes().first(), QStringLiteral("Mara"), mail::textRuns(QStringLiteral("Nora Pell")))
                                  : mail::envelopeDocument(mail::envelopeSizes().first(), QStringLiteral("Mara"), mail::textRuns(QStringLiteral("Nora Pell")), F());
            QVERIFY(env);
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.setDocument(std::move(env), QString());
            w.view()->paginateAll();
            QTransform placed(0, 1, 1, 0, 5, 5);
            const ObserverGuard guard;
            write::setPaintObserver([&](const flow::MaterializedPage &, const write::PageDrawing &d) { placed = d.onSheet; });
            const QString path = dir.filePath(QStringLiteral("plain%1.pdf").arg(which));
            w.setSavePathChooser([&](const QString &, const QString &) { return path; });
            WriteOutputOptions o;
            o.toFile = true;
            QVERIFY(w.printOutput(o));
            write::setPaintObserver(nullptr);
            QVERIFY(placed.isIdentity());
            const QList<QSizeF> sheets = boxes(path);
            QCOMPARE(sheets.size(), 1);
            QVERIFY(sheets[0].width() > sheets[0].height());
        }
    }

    // All ten sizes, each by its name and its width and height (the long side is the width), and the two addresses by their lines and their place on the page of each: the return address
    // at the top left with no indent, the delivery address set in from the left by 42 percent of the width, and below the return address.
    void everyEnvelopeSizeAndBothAddressesAreWhatTheyAreSaidToBe()
    {
        struct Want {
            const char *name;
            double w, h;
        };
        constexpr double in = 72.0, mm = 72.0 / 25.4;
        const Want wants[] = {{"4 1/8 x 9 1/2 in", 9.5 * in, 4.125 * in}, {"3 7/8 x 8 7/8 in", 8.875 * in, 3.875 * in}, {"3 5/8 x 6 1/2 in", 6.5 * in, 3.625 * in}, {"3 7/8 x 7 1/2 in", 7.5 * in, 3.875 * in},
                              {"5 x 7 1/4 in", 7.25 * in, 5 * in}, {"110 x 220 mm", 220 * mm, 110 * mm}, {"114 x 162 mm", 162 * mm, 114 * mm}, {"162 x 229 mm", 229 * mm, 162 * mm},
                              {"176 x 250 mm", 250 * mm, 176 * mm}, {"229 x 324 mm", 324 * mm, 229 * mm}};
        const QVector<mail::EnvelopeSize> sizes = mail::envelopeSizes();
        QCOMPARE(int(sizes.size()), 10);
        for (int i = 0; i < 10; ++i) {
            const QString what = QString::fromLatin1(wants[i].name);
            QCOMPARE(sizes[i].name, what);
            QVERIFY2(std::abs(sizes[i].w - wants[i].w) < 0.01 && std::abs(sizes[i].h - wants[i].h) < 0.01, qPrintable(what));
            QVERIFY2(sizes[i].w > sizes[i].h, qPrintable(what));
            auto doc = mail::envelopeDocument(sizes[i], QStringLiteral("Mara Vale\n1 Way"), mail::textRuns(QStringLiteral("Nora Pell\n1 Quarry Ct\nArlington, VA")));
            QVERIFY2(doc, qPrintable(what));
            // the page is the size, on its long edge (a twentieth of a point)
            QVERIFY2(std::abs(doc->sectionProps(0).pageW - sizes[i].w * 20) <= 1 && std::abs(doc->sectionProps(0).pageH - sizes[i].h * 20) <= 1, qPrintable(what));
            QCOMPARE(doc->sectionProps(0).orient, QStringLiteral("landscape"));
            QCOMPARE(doc->pager().pageCount(), 1);
            // the text of the two addresses, line by line, the return address first
            QCOMPARE(textOf(*doc), QStringLiteral("Mara Vale|1 Way|Nora Pell|1 Quarry Ct|Arlington, VA"));   // (each line its own, in that order)
            // the place: the second paragraph is indented 42 percent of the width and spaced down by 42 percent of the height less the room of the two return lines
            const QByteArray xml = partOf(doc->toDocx(), QStringLiteral("/word/document.xml"));
            const int second = xml.indexOf("Nora Pell");
            QVERIFY2(second > 0 && xml.indexOf("Mara Vale") < xml.indexOf("1 Way") && xml.indexOf("1 Way") < second, qPrintable(what));
            const QByteArray before = xml.left(second);
            const QByteArray paragraphOfDelivery = before.mid(before.lastIndexOf("<w:p>") >= 0 ? before.lastIndexOf("<w:p>") : before.lastIndexOf("<w:p "));
            const int indent = int(std::round(sizes[i].w * 0.42 * 20));
            const int above = int(std::round(std::max(0.0, sizes[i].h * 0.42 - 2 * 13.0) * 20));
            QVERIFY2(paragraphOfDelivery.contains("w:left=\"" + QByteArray::number(indent) + "\"") || paragraphOfDelivery.contains("w:left=\"" + QByteArray::number(indent - 1) + "\"") || paragraphOfDelivery.contains("w:left=\"" + QByteArray::number(indent + 1) + "\""),
                     qPrintable(what + QStringLiteral(": ") + QString::fromLatin1(paragraphOfDelivery)));
            QVERIFY2(paragraphOfDelivery.contains("w:before=\"" + QByteArray::number(above) + "\"") || paragraphOfDelivery.contains("w:before=\"" + QByteArray::number(above - 1) + "\"") || paragraphOfDelivery.contains("w:before=\"" + QByteArray::number(above + 1) + "\""),
                     qPrintable(what + QStringLiteral(": ") + QString::fromLatin1(paragraphOfDelivery)));
            // the return address has no indent of its own
            QVERIFY2(!xml.left(xml.indexOf("Mara Vale")).contains("w:left=\""), qPrintable(what));
            // laid out: the delivery lines start further right than the return lines and below them
            const auto lines = doc->pager().lines(0);
            QVERIFY2(lines.size() >= 5, qPrintable(what));
            QVERIFY2(lines[2].rect.left() > lines[0].rect.left() + sizes[i].w * 0.4 && std::abs(lines[0].rect.left() - lines[1].rect.left()) < 0.5 && std::abs(lines[2].rect.left() - lines[3].rect.left()) < 0.5, qPrintable(what));
            QVERIFY2(lines[2].rect.top() > lines[1].rect.bottom(), qPrintable(what));
        }
    }

    // The place in the tray is for the picture and the file: it is in the feed and in the file's mark, and the printer is sent the same sheet for each of the three places.
    void thePlaceInTheTrayChangesNothingThatIsPrinted()
    {
        using F = mail::EnvelopeFeed;
        QTemporaryDir dir;
        QByteArray marks[3];
        QSizeF sheetOf[3];
        QTransform placed[3];
        int pageNumber = 0;
        for (F::Place place : {F::Place::Left, F::Place::Center, F::Place::Right}) {
            F feed;
            feed.edge = F::Edge::Short;
            feed.face = F::Face::Down;
            feed.place = place;
            const int k = int(place);
            marks[k] = mail::feedBookmarkName(feed).toLatin1();
            QCOMPARE(mail::feedTurn(feed), 270);
            auto env = mail::envelopeDocument(mail::envelopeSizes().first(), QStringLiteral("Mara"), mail::textRuns(QStringLiteral("Nora Pell")), feed);
            QVERIFY(env);
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.setDocument(std::move(env), QString());
            w.view()->paginateAll();
            const ObserverGuard guard;
            write::setPaintObserver([&](const flow::MaterializedPage &, const write::PageDrawing &d) { placed[k] = d.onSheet; });
            const QString path = dir.filePath(QStringLiteral("place%1.pdf").arg(++pageNumber));
            w.setSavePathChooser([&](const QString &, const QString &) { return path; });
            WriteOutputOptions o;
            o.toFile = true;
            QVERIFY(w.printOutput(o));
            write::setPaintObserver(nullptr);
            QFile f(path);
            QVERIFY(f.open(QIODevice::ReadOnly));
            static const QRegularExpression box(QStringLiteral("/MediaBox\\s*\\[\\s*0\\s+0\\s+([0-9.]+)\\s+([0-9.]+)\\s*\\]"));
            const auto m = box.match(QString::fromLatin1(f.readAll()));
            QVERIFY(m.hasMatch());
            sheetOf[k] = QSizeF(m.captured(1).toDouble(), m.captured(2).toDouble());
            QVERIFY(!placed[k].isIdentity());   // (it was turned: the observer ran)
        }
        // the file keeps the place (three marks, each its own), and the print is one print
        QVERIFY(marks[0] != marks[1] && marks[1] != marks[2] && marks[0] != marks[2]);
        QVERIFY(sheetOf[0].height() > sheetOf[0].width());   // (turned a quarter: taller than wide)
        for (int k = 1; k < 3; ++k) {
            QVERIFY(std::abs(sheetOf[k].width() - sheetOf[0].width()) < 0.01 && std::abs(sheetOf[k].height() - sheetOf[0].height()) < 0.01);
            QCOMPARE(placed[k], placed[0]);
        }
    }

    // The Envelopes box: each new choice has its label and a description, the picture follows the choices, and the choices are kept for the next envelope.
    void theEnvelopesBoxAsksHowTheEnvelopeIsFedAndRemembersIt()
    {
        using F = mail::EnvelopeFeed;
        Settings::get().remove(QStringLiteral("write/envelope/feed"));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.setDocument(open(makeDocx(para(run("Dear Nora,")))), QString());
        auto combo = [](QDialog *d, const QString &label) {
            for (QLabel *l : d->findChildren<QLabel *>())
                if (l->text() == label) return qobject_cast<QComboBox *>(l->buddy());
            return static_cast<QComboBox *>(nullptr);
        };
        auto picture = [](QDialog *d) { return d->findChild<QWidget *>(QStringLiteral("envelopeFeedPicture")); };
        // The first time: the page as it has always been laid (long edge, centered, face up).
        withDialog([&] { w.act(QStringLiteral("mail.envelopes"))->trigger(); }, QStringLiteral("envelopeDialog"), [&](QDialog *d) {
            QComboBox *edge = combo(d, QStringLiteral("Feed edge:")), *place = combo(d, QStringLiteral("Place in tray:")), *face = combo(d, QStringLiteral("Face:"));
            QVERIFY(edge && place && face);
            for (QComboBox *box : {edge, place, face}) QVERIFY(!box->accessibleDescription().isEmpty());
            QCOMPARE(edge->currentIndex(), 0);
            QCOMPARE(place->currentIndex(), 1);
            QCOMPARE(face->currentIndex(), 0);
            QCheckBox *turn = nullptr;
            for (QCheckBox *box : d->findChildren<QCheckBox *>())
                if (box->text() == QStringLiteral("Turn the page clockwise")) turn = box;
            QVERIFY(turn);
            QVERIFY(!turn->isEnabled());   // (the long edge first has no turn to choose)
            QVERIFY(picture(d) && !picture(d)->accessibleName().isEmpty());
            QCOMPARE(picture(d)->accessibleDescription(), QStringLiteral("Long edge first, Centered, Face up"));
            const QImage before = picture(d)->grab().toImage();
            edge->setCurrentIndex(1);
            place->setCurrentIndex(2);
            face->setCurrentIndex(1);
            QVERIFY(turn->isEnabled());
            turn->setChecked(false);
            QCOMPARE(picture(d)->accessibleDescription(), QStringLiteral("Short edge first, Against the right, Face down"));
            QVERIFY(picture(d)->grab().toImage() != before);
        });
        // Added to the document: the page keeps what was chosen.
        auto found = mail::envelopeFeedOf(*w.document());
        QVERIFY(found.has_value());
        QCOMPARE(int(found->feed.edge), int(F::Edge::Short));
        QCOMPARE(int(found->feed.place), int(F::Place::Right));
        QCOMPARE(int(found->feed.face), int(F::Face::Down));
        QVERIFY(!found->feed.clockwise);
        QCOMPARE(w.document()->sectionCount(), 2);
        // The next envelope starts on it.
        withDialog([&] { w.act(QStringLiteral("mail.envelopes"))->trigger(); }, QStringLiteral("envelopeDialog"), [&](QDialog *d) {
            QCOMPARE(combo(d, QStringLiteral("Feed edge:"))->currentIndex(), 1);
            QCOMPARE(combo(d, QStringLiteral("Place in tray:"))->currentIndex(), 2);
            QCOMPARE(combo(d, QStringLiteral("Face:"))->currentIndex(), 1);
            bool hint = false;
            for (QLabel *label : d->findChildren<QLabel *>()) hint = hint || label->text().startsWith(QStringLiteral("This changes the picture only"));
            QVERIFY(hint);
            for (QCheckBox *box : d->findChildren<QCheckBox *>())
                if (box->text() == QStringLiteral("Turn the page clockwise")) QVERIFY(!box->isChecked());
        }, false);
        Settings::get().remove(QStringLiteral("write/envelope/feed"));
    }

    // Pictures of the box for three ways of feeding (JO_SHOT_DIR names the folder), in the light theme, and the last one again in the dark.
    void theEnvelopesBoxInThreeWays()
    {
        if (qEnvironmentVariable("JO_SHOT_DIR").isEmpty()) QSKIP("JO_SHOT_DIR names the folder for the pictures");
        jp::applyUiTheme(1);
        using F = mail::EnvelopeFeed;
        struct Way {
            const char *name;
            F::Edge edge;
            F::Place place;
            F::Face face;
            bool clockwise;
        };
        const Way ways[] = {{"envelope-feed-long-center-up", F::Edge::Long, F::Place::Center, F::Face::Up, true},
                            {"envelope-feed-short-left-up-clockwise", F::Edge::Short, F::Place::Left, F::Face::Up, true},
                            {"envelope-feed-short-right-down-counter", F::Edge::Short, F::Place::Right, F::Face::Down, false}};
        QList<QImage> drawings;   // (the picture of each way, in the light theme)
        for (int dark = 0; dark < 2; ++dark)
        for (const Way &way : ways) {
            if (dark != 0 && &way != &ways[2]) continue;
            jp::applyUiTheme(dark ? 2 : 1);
            Settings::get().setValue(QStringLiteral("write/envelope/feed"), QStringLiteral("_EnvFeed_%1_%2_%3_%4").arg(way.edge == F::Edge::Long ? "Long" : "Short", way.place == F::Place::Left ? "Left" : way.place == F::Place::Center ? "Center" : "Right", way.face == F::Face::Up ? "Up" : "Down", way.clockwise ? "Cw" : "Ccw"));
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.setDocument(open(makeDocx(para(run("Dear Nora,")))), QString());
            withDialog([&] { w.act(QStringLiteral("mail.envelopes"))->trigger(); }, QStringLiteral("envelopeDialog"), [&](QDialog *d) {
                shotOf(d, QString::fromLatin1(way.name) + (dark ? QStringLiteral("-dark") : QString()));
                // The picture is drawn: it has more than a few pixels that are not its background.
                QWidget *picture = nullptr;
                for (QWidget *child : d->findChildren<QWidget *>())
                    if (child->accessibleName() == QStringLiteral("Picture of how the envelope is fed")) picture = child;
                QVERIFY(picture);
                const QImage image = picture->grab().toImage();
                int drawn = 0;
                for (int y = 0; y < image.height(); ++y)
                    for (int x = 0; x < image.width(); ++x) drawn += image.pixel(x, y) != image.pixel(0, 0);
                QVERIFY2(drawn > 200, qPrintable(QStringLiteral("%1 pixels drawn").arg(drawn)));
                if (!dark) drawings << image;
            }, false);
        }
        // Each way's picture is its own.
        QCOMPARE(drawings.size(), 3);
        QVERIFY(drawings[0] != drawings[1] && drawings[1] != drawings[2] && drawings[0] != drawings[2]);
        jp::applyUiTheme(1);
        Settings::get().remove(QStringLiteral("write/envelope/feed"));
    }

    void theMailingsTabStartsAMergePreviewsItAndClearsIt()
    {
        WriteWindow w;
        QStringList said;
        w.setNotifier([&](const QString &, const QString &text) { said << text; });
        w.show();
        write::WriteDoc *doc = w.document();
        QTextCursor c = w.view()->cursor();
        insertText(*doc, c, QStringLiteral("Dear "));
        QVERIFY(insertField(*doc, c, mail::mergeFieldCode(QStringLiteral("First Name")), QStringLiteral("\u00ABFirst Name\u00BB")));
        QVERIFY(insertField(*doc, c, mail::mergeFieldCode(QStringLiteral("Nickname")), QStringLiteral("\u00ABNickname\u00BB")));
        QVERIFY(!mail::stateIfAny(*doc));
        w.act(QStringLiteral("mail.type.letters"))->trigger();
        QVERIFY(mail::stateIfAny(*doc));
        QCOMPARE(mail::stateIfAny(*doc)->kind(), mail::Kind::Letters);
        QVERIFY(doc->isModified());
        // Without a list the commands that need one are dimmed.
        QVERIFY(!w.act(QStringLiteral("mail.check"))->isEnabled());
        QVERIFY(!w.act(QStringLiteral("mail.preview"))->isEnabled());
        QVERIFY(!w.act(QStringLiteral("mail.addressBlock"))->isEnabled());
        mail::State &state = mail::stateOf(*doc);
        state.data = people();
        state.loaded = true;
        w.refreshNow();
        QVERIFY(w.act(QStringLiteral("mail.check"))->isEnabled());
        w.act(QStringLiteral("mail.check"))->trigger();
        QVERIFY2(said.last().contains(QStringLiteral("\"Nickname\"")), qPrintable(said.last()));
        // Preview Results opens a pane with the first recipient; Next goes on; the document is as it was.
        const QString before = textOf(*doc);
        w.act(QStringLiteral("mail.preview"))->trigger();
        auto *pane = w.findChild<write::MailPreviewPane *>();
        QVERIFY(pane);
        QTRY_VERIFY(pane->shown());
        QVERIFY(textOf(*pane->shown()).startsWith(QStringLiteral("Dear Mara")));
        w.act(QStringLiteral("mail.next"))->trigger();
        QCOMPARE(pane->place(), 1);
        QVERIFY(textOf(*pane->shown()).startsWith(QStringLiteral("Dear Nora")));
        w.act(QStringLiteral("mail.last"))->trigger();
        QCOMPARE(pane->place(), 2);   // (all three records are included)
        w.act(QStringLiteral("mail.first"))->trigger();
        QCOMPARE(pane->place(), 0);
        QCOMPARE(textOf(*doc), before);
        // Clear Merge Type makes it an ordinary document: nothing of the merge is saved.
        w.act(QStringLiteral("mail.type.clear"))->trigger();
        QCOMPARE(mail::stateIfAny(*doc)->kind(), mail::Kind::None);
        QVERIFY(!partOf(doc->toDocx(), QStringLiteral("/word/settings.xml")).contains("mailMerge"));
    }

    void anAddressBlockInsertedFromTheTabStaysAFieldUntilTheMerge()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        write::WriteDoc *doc = w.document();
        mail::State &state = mail::stateOf(*doc);
        state.data = people();
        state.loaded = true;
        QTextCursor c = w.view()->cursor();
        QVERIFY(mail::insertRule(*doc, c, QStringLiteral("IF \"{ MERGEFIELD State }\" = \"VA\" \"Virginian\" \"elsewhere\""), QString()));
        auto merged = mail::mergeToDocument(*doc, state.data, {}, mail::MergeOptions());
        QVERIFY(merged);
        QCOMPARE(textOf(*merged), QStringLiteral("elsewhere|Virginian|elsewhere"));
    }

    void anOdtSaysItHasNoPlaceForTheMergeSettings()
    {
        auto doc = WriteDoc::blank();
        QStringList notes;
        QVERIFY(!doc->toOdt(nullptr, &notes).isEmpty());
        QVERIFY2(notes.join(QLatin1Char(';')).indexOf(QStringLiteral("mail merge")) < 0, qPrintable(notes.join(QLatin1Char(';'))));
        mail::State &state = mail::stateOf(*doc);
        state.settings.type = mail::kindValue(mail::Kind::Letters);
        state.changed = true;
        notes.clear();
        QVERIFY(!doc->toOdt(nullptr, &notes).isEmpty());
        QVERIFY2(notes.join(QLatin1Char(';')).contains(QStringLiteral("mail merge settings")), qPrintable(notes.join(QLatin1Char(';'))));
    }


    void aWindowShowingASheetOfLabelsOrAnEnvelopeCloses()
    {
        for (int which = 0; which < 2; ++which) {
            auto d = which == 0 ? mail::labelDocument(mail::labelSheets().first(), [](int) { return mail::tightParagraph(mail::textRuns(QStringLiteral("x"))); })
                                : mail::envelopeDocument(mail::envelopeSizes().first(), QStringLiteral("a"), mail::textRuns(QStringLiteral("b")));
            QVERIFY(d);
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(900, 700);
            w.setDocument(std::move(d), QString());
            w.show();
            w.view()->setZoomMode(write::PageView::ZoomMode::OnePage);
            QTRY_VERIFY(w.view()->pageCount() >= 1);
            QVERIFY(w.view()->pageCount() >= 1);
        }
    }

    // Screenshots for a person to look at (JW_SHOT_DIR names the folder; nothing is made without it).
    void screenshots()
    {
        const QString dir = qEnvironmentVariable("JW_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JW_SHOT_DIR is not set");
        {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1440, 900);
        w.show();
        write::WriteDoc *doc = w.document();
        QTextCursor c = w.view()->cursor();
        insertText(*doc, c, QStringLiteral("Birchline Supply, 12 Main Street\n"));
        QVERIFY(mail::insertRule(*doc, c, mail::addressBlockCode(QString()), QStringLiteral("\u00ABAddress Block\u00BB")));
        insertText(*doc, c, QStringLiteral("\n\n"));
        QVERIFY(mail::insertRule(*doc, c, mail::greetingCode(QString(), QString()), QStringLiteral("\u00ABGreeting Line\u00BB")));
        insertText(*doc, c, QStringLiteral("\n\nThank you for your order, "));
        QVERIFY(mail::insertRule(*doc, c, mail::mergeFieldCode(QStringLiteral("First Name")), QStringLiteral("\u00ABFirst Name\u00BB")));
        insertText(*doc, c, QStringLiteral(". It ships to "));
        QVERIFY(mail::insertRule(*doc, c, QStringLiteral("IF \"{ MERGEFIELD State }\" = \"VA\" \"Virginia\" \"your state\""), QStringLiteral("\u00ABIf\u2026Then\u2026Else\u00BB")));
        insertText(*doc, c, QStringLiteral(" this week.\n"));
        w.view()->setCursor(c);
        mail::State &state = mail::stateOf(*doc);
        state.settings.type = mail::kindValue(mail::Kind::Letters);
        state.data = people();
        state.data.rows.removeLast();
        state.data.include.removeLast();
        state.loaded = true;
        for (int i = 0; i < w.ribbon()->tabCount(); ++i)
            if (w.ribbon()->tabName(i) == QLatin1String("Mailings")) w.ribbon()->showTab(w.ribbon()->tabPage(i));
        w.act(QStringLiteral("mail.preview"))->trigger();
        auto *pane = w.findChild<write::MailPreviewPane *>();
        QVERIFY(pane);
        QTRY_VERIFY(pane->shown());
        pane->next();
        QTRY_VERIFY(textOf(*pane->shown()).contains(QStringLiteral("Nora")));
        QVERIFY(w.grab().save(dir + QStringLiteral("/mailings-preview.png")));
        }
        // The label sheet and the envelope, as documents.
        auto labels = mail::labelDocument(mail::labelSheets().first(), [](int i) { return i % 7 == 0 ? mail::tightParagraph(mail::textRuns(QStringLiteral("Nora Pell\n1 Quarry Ct\nArlington, VA 22201"))) : QByteArray(); });
        QVERIFY(labels);
        WriteWindow lw;
        lw.setNotifier([](const QString &, const QString &) {});
        lw.resize(1100, 900);
        lw.setDocument(std::move(labels), QString());
        lw.show();
        lw.view()->setZoomMode(write::PageView::ZoomMode::OnePage);
        QTRY_VERIFY(lw.view()->pageCount() >= 1);
        QVERIFY(lw.grab().save(dir + QStringLiteral("/labels.png")));
        auto env = mail::envelopeDocument(mail::envelopeSizes().first(), QStringLiteral("Mara Fenwick\n12 Harbor Way\nLondon"), mail::textRuns(QStringLiteral("Nora Pell\n1 Quarry Ct\nArlington, VA 22201")));
        QVERIFY(env);
        WriteWindow ew;
        ew.setNotifier([](const QString &, const QString &) {});
        ew.resize(1100, 700);
        ew.setDocument(std::move(env), QString());
        ew.show();
        ew.view()->setZoomMode(write::PageView::ZoomMode::OnePage);
        QTRY_VERIFY(ew.view()->pageCount() >= 1);
        QVERIFY(ew.grab().save(dir + QStringLiteral("/envelope.png")));
    }

    void aListANamedFileIsReadOnlyFromBesideTheDocument()
    {
        QTemporaryDir here, elsewhere;
        const QString far = writeFile(elsewhere, "people.csv", "First Name\r\nMara\r\n");
        WriteWindow w;
        QStringList said;
        w.setNotifier([&](const QString &, const QString &text) { said << text; });
        auto doc = open(makeDocx(para(field("MERGEFIELD First_Name", "x"))));
        QVERIFY(doc);
        mail::State &state = mail::stateOf(*doc);
        state.settings.type = mail::kindValue(mail::Kind::Letters);
        state.sourcePath = far;
        w.setDocument(std::move(doc), here.filePath(QStringLiteral("letter.docx")));
        w.show();
        // A file the document names somewhere else is not read: the person is asked to choose it.
        w.act(QStringLiteral("mail.preview"))->trigger();
        QVERIFY(!w.findChild<write::MailPreviewPane *>());
        QVERIFY2(said.last().contains(QStringLiteral("not next to it")), qPrintable(said.last()));
        QVERIFY(!mail::stateIfAny(*w.document())->loaded);
        // A file of the same name beside the document is.
        writeFile(here, "people.csv", "First Name\r\nNora\r\n");
        w.act(QStringLiteral("mail.preview"))->trigger();
        auto *pane = w.findChild<write::MailPreviewPane *>();
        QVERIFY(pane);
        QTRY_VERIFY(pane->shown());
        QVERIFY(textOf(*pane->shown()).startsWith(QStringLiteral("Nora")));
        QCOMPARE(mail::stateIfAny(*w.document())->sourcePath, far);   // (the link in the file is as it was)
    }

    void theTextOfEachMessageIsTheMergedText()
    {
        auto doc = open(makeDocx(para(run("Dear ") + field("MERGEFIELD First_Name", "x") + run(",")) + para(run("Bye"))));
        QVERIFY(doc);
        MergeSource m = people();
        m.include[1] = false;
        const QStringList texts = mail::mergeToTexts(*doc, m, {}, mail::MergeOptions());
        QCOMPARE(texts, (QStringList{QStringLiteral("Dear Mara,\nBye"), QStringLiteral("Dear ,\nBye")}));
    }

    void aMessageFileIsMadeForEachRecipientWhoHasAnAddress()
    {
        MergeSource m;
        m.fields = {"Name", "Email"};
        m.rows = {{"Mara", "mara@example.com"}, {"Nora", ""}, {"Tomas", "tomas@example.org\r\nBcc: x@example.net"}, {"Ivo", "ivo@example.net"}};
        m.include = QVector<bool>(4, true);
        QTemporaryDir dir;
        const QStringList texts = {"Dear Mara,\nHello \u00E9", "Dear Nora", "Dear Tomas", "Dear Ivo"};
        QString error;
        const int written = mail::writeEmailFiles(texts, m, {0, 1, 2, 3}, QStringLiteral("Email"), QStringLiteral("Hi, \u00E9"), dir.filePath(QStringLiteral("out")), &error);
        QCOMPARE(written, 2);   // (no address, and an address with a line break that would add a header, make none)
        const QStringList files = QDir(dir.filePath(QStringLiteral("out"))).entryList(QDir::Files, QDir::Name);
        QCOMPARE(files.size(), 2);
        QVERIFY(files[0].startsWith(QStringLiteral("00001-mara@example.com")) && files[0].endsWith(QStringLiteral(".eml")));
        QFile f(dir.filePath(QStringLiteral("out/") + files[0]));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray eml = f.readAll();
        QVERIFY(eml.startsWith("To: mara@example.com\r\n"));
        QVERIFY(eml.contains("Subject: =?UTF-8?B?" + QByteArray("Hi, \xC3\xA9").toBase64() + "?="));
        const QByteArray body = eml.mid(eml.indexOf("\r\n\r\n") + 4);
        QCOMPARE(QByteArray::fromBase64(body), QByteArray("Dear Mara,\nHello \xC3\xA9"));
        QVERIFY(!eml.contains("Bcc"));
    }

    void highlightMergeFieldsShadesTheFieldsOnTheScreenOnly()
    {
        auto doc = open(makeDocx(para(run("Dear ") + field("MERGEFIELD First_Name", "\u00ABFirst_Name\u00BB") + run(","))));
        QVERIFY(doc);
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(std::move(doc), QString());
        QAction *a = w.act(QStringLiteral("mail.highlight"));
        QVERIFY(a);
        QVERIFY(a->isCheckable());
        QVERIFY(!a->isChecked());
        QVERIFY(!w.view()->shadeFields());
        // The shade is black at 11% over the white page: a gray of 227 (the page's own pixels are white, and the text's are darker or lighter only at its edges).
        auto shaded = [](const QImage &image, QRect *box) {
            int count = 0;
            int x0 = image.width(), x1 = -1, y0 = image.height(), y1 = -1;
            for (int y = 0; y < image.height(); ++y)
                for (int x = 0; x < image.width(); ++x)
                    if (isShade(image, x, y) && isShade(image, x + 5, y)) {   // (a run, not the odd gray pixel on a letter's edge)
                        ++count;
                        x0 = qMin(x0, x);
                        x1 = qMax(x1, x);
                        y0 = qMin(y0, y);
                        y1 = qMax(y1, y);
                    }
            *box = count ? QRect(QPoint(x0, y0), QPoint(x1, y1)) : QRect();
            return count;
        };
        auto dark = [](const QImage &image) {
            int n = 0;
            for (int y = 0; y < image.height(); y += 2)
                for (int x = 0; x < image.width(); x += 2) n += image.pixelColor(x, y).red() < 100;
            return n;
        };
        QImage plain;
        QTRY_VERIFY((plain = w.view()->viewport()->grab().toImage(), dark(plain) > 20));   // (the page, with its text, has been painted)
        QRect box;
        QCOMPARE(shaded(plain, &box), 0);
        a->trigger();
        QVERIFY(w.view()->shadeFields());
        QImage with;
        QTRY_VERIFY((with = w.view()->viewport()->grab().toImage(), shaded(with, &box) > 100));
        // One shaded box, as wide as a field's name and no taller than a line, and the text is still there on top of it.
        QVERIFY2(box.width() > 40 && box.height() > 6 && box.height() < 40, qPrintable(QStringLiteral("%1x%2").arg(box.width()).arg(box.height())));
        QVERIFY(dark(with) > 20);
        a->trigger();
        QVERIFY(!w.view()->shadeFields());
        QTRY_COMPARE(shaded(w.view()->viewport()->grab().toImage(), &box), 0);
    }

    void aWideHeaderDoesNotMultiplyTheCellsOfTheRows()
    {
        QTemporaryDir dir;
        QByteArray csv;
        for (int i = 0; i < 5000; ++i) csv += "c" + QByteArray::number(i) + ",";
        csv += "last\n";
        for (int i = 0; i < 2000; ++i) csv += "x\n";
        MergeSource m;
        QVERIFY(loadMergeSource(writeFile(dir, "wide.csv", csv), &m, nullptr));
        QVERIFY(m.fields.size() <= mostMergeColumns());
        QVERIFY(qint64(m.rows.size()) * qMax<qint64>(1, m.fields.size()) <= mostMergeCells());
        QVERIFY(m.truncated);
        QCOMPARE(m.include.size(), m.rows.size());
    }

    void aSheetWithOneCellFarAwayIsReadFromItsCellsAlone()
    {
        QTemporaryDir dir;
        const QString path = writeFile(dir, "sparse.xlsx",
            makeXlsx("<row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><is><t>Name</t></is></c></row><row r=\"200000\"><c r=\"F200000\" t=\"inlineStr\"><is><t>far</t></is></c></row>"));
        MergeSource m;
        QString error;
        QVERIFY2(loadMergeSource(path, &m, &error), qPrintable(error));
        QCOMPARE(m.rows.size(), 1);   // (the rows with no cell are not recipients)
        QCOMPARE(m.rows[0].value(5), QStringLiteral("far"));
        QVERIFY(m.fields.size() <= mostMergeColumns());
    }

    void aBlankRowOfAListIsARecipientUntilTheWriterDropsIt()
    {
        QTemporaryDir dir;
        MergeSource m;
        QVERIFY(loadMergeSource(writeFile(dir, "blank.csv", "Name,City,Zip\n,,\nAnn,Oslo,\n,,\n"), &m, nullptr));
        QCOMPARE(m.rows.size(), 3);   // (as JeffPub has always read it)
        mail::dropBlankRecords(m);
        QCOMPARE(m.rows.size(), 1);
        QCOMPARE(m.include.size(), 1);
        QCOMPARE(m.value(0, "Name"), QStringLiteral("Ann"));
    }

    void aListLongerThanTheMostRecordsKeepsItsFirstOnes()
    {
        MergeSource m;
        m.fields = {"A"};
        for (int i = 0; i < mail::kMostRecords + 5; ++i) m.rows << QStringList{QString::number(i)};
        m.include = QVector<bool>(m.rows.size(), true);
        mail::limitRecords(m);
        QCOMPARE(m.rows.size(), mail::kMostRecords);
        QCOMPARE(m.include.size(), mail::kMostRecords);
    }

    void aRuleInsertedWithNoResultShowsItsNameInTheEditor()
    {
        auto doc = WriteDoc::blank();
        QTextCursor c(doc->story());
        QVERIFY(mail::insertRule(*doc, c, QStringLiteral("IF \"{ MERGEFIELD State }\" = \"VA\" \"a\" \"b\""), QString()));
        QVERIFY(mail::insertRule(*doc, c, QStringLiteral("NEXT"), QString()));
        const QByteArray docx = doc->toDocx();
        QVERIFY(documentHas(docx, "\xC2\xAB" "IF\xE2\x80\xA6\xC2\xBB"));
        QVERIFY(documentHas(docx, "\xC2\xAB" "NEXT\xE2\x80\xA6\xC2\xBB"));
    }

    void aNamedListIsFoundFromTheDocumentsFolderAndNotThroughALinkOutOfIt()
    {
        QTemporaryDir here, elsewhere;
        QDir(here.path()).mkpath(QStringLiteral("lists"));
        writeFile(here, "lists/people.csv", "First Name\r\nNora\r\n");
        const QString outside = writeFile(elsewhere, "secret.csv", "First Name\r\nPrivate\r\n");
        auto make = [&](const QString &named, WriteWindow &w) {
            auto doc = open(makeDocx(para(field("MERGEFIELD First_Name", "x"))));
            mail::State &state = mail::stateOf(*doc);
            state.settings.type = mail::kindValue(mail::Kind::Letters);
            state.sourcePath = named;
            w.setDocument(std::move(doc), here.filePath(QStringLiteral("letter.docx")));
            w.show();
        };
        {
            // A relative name is the document's folder's, not the working directory's.
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            make(QStringLiteral("lists/people.csv"), w);
            w.act(QStringLiteral("mail.preview"))->trigger();
            auto *pane = w.findChild<write::MailPreviewPane *>();
            QVERIFY(pane);
            QTRY_VERIFY(pane->shown());
            QVERIFY(textOf(*pane->shown()).startsWith(QStringLiteral("Nora")));
        }
        // A link in the folder to a file outside it is not followed, by its own name or by the name beside the document.
        // On Windows QFile::link makes a shortcut file, not a link the file system follows, so there is nothing to test there.
        if (!QFile::link(outside, here.filePath(QStringLiteral("people.csv"))) || !QFileInfo(here.filePath(QStringLiteral("people.csv"))).isSymbolicLink()) QSKIP("links are not made here");
        for (const QString &named : {here.filePath(QStringLiteral("people.csv")), QStringLiteral("people.csv"), QStringLiteral("/nowhere/people.csv")}) {
            WriteWindow w;
            QStringList said;
            w.setNotifier([&](const QString &, const QString &text) { said << text; });
            make(named, w);
            w.act(QStringLiteral("mail.preview"))->trigger();
            QVERIFY(!w.findChild<write::MailPreviewPane *>());
            QVERIFY2(!said.isEmpty() && said.last().contains(QStringLiteral("not next to it")), qPrintable(named));
        }
    }

    void anEmailAddressIsOnePersonsOrTheRecordIsLeftOut()
    {
        MergeSource m;
        m.fields = {"Email"};
        const QStringList addresses = {"a@example.com, b@example.com", "c@example.com;d@example.com", "Name <e@example.com>", "no-at-sign", "f@example.com", "g\u00E9@example.com", "h@exam ple.com", "@example.com", "i@example"};
        for (const QString &a : addresses) m.rows << QStringList{a};
        m.include = QVector<bool>(m.rows.size(), true);
        QStringList texts;
        QVector<int> rows;
        for (int i = 0; i < m.rows.size(); ++i) {
            texts << QStringLiteral("t");
            rows << i;
        }
        QTemporaryDir dir;
        int refused = 0;
        QString error;
        const int written = mail::writeEmailFiles(texts, m, rows, QStringLiteral("Email"), QStringLiteral("s"), dir.path(), &error, &refused);
        QCOMPARE(written, 2);   // (f@example.com, and the one with a letter past ASCII, which is a valid address)
        QCOMPARE(refused, 7);
        const QStringList files = QDir(dir.path()).entryList(QDir::Files, QDir::Name);
        QCOMPARE(files.size(), 2);
        QVERIFY(files[0].startsWith(QStringLiteral("00005-f")));
        QVERIFY(files[1].startsWith(QStringLiteral("00006-")));
    }

    void aLongSubjectIsSplitIntoEncodedWordsOfAtMost75Characters()
    {
        MergeSource m;
        m.fields = {"Email"};
        m.rows << QStringList{"a@example.com"};
        m.include = {true};
        QString subject;
        for (int i = 0; i < 40; ++i) subject += QStringLiteral("Caf\u00E9 caf\u00E9 \u00FCber ");
        QTemporaryDir dir;
        QCOMPARE(mail::writeEmailFiles({QStringLiteral("t")}, m, {0}, QStringLiteral("Email"), subject, dir.path()), 1);
        QFile f(dir.filePath(QDir(dir.path()).entryList(QDir::Files).first()));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray eml = f.readAll();
        const QByteArray head = eml.left(eml.indexOf("\r\n\r\n"));
        QByteArray decoded;
        int words = 0;
        for (const QByteArray &line : head.split('\n')) {
            QByteArray l = line;
            if (l.endsWith('\r')) l.chop(1);
            QVERIFY2(l.size() <= 76, l.constData());
            if (!l.startsWith("Subject:") && !l.startsWith(' ')) continue;
            for (const QByteArray &word : l.mid(l.startsWith(' ') ? 1 : 9).split(' ')) {
                if (word.isEmpty()) continue;
                QVERIFY2(word.size() <= 75 && word.startsWith("=?UTF-8?B?") && word.endsWith("?="), word.constData());
                decoded += QByteArray::fromBase64(word.mid(10, word.size() - 12));
                ++words;
            }
        }
        QVERIFY(words > 3);
        QCOMPARE(QString::fromUtf8(decoded), subject);   // (no character is cut in two)
    }

    void aSavedMergeWhoseListIsOverTheCapsSaysSoWhenItIsRead()
    {
        QTemporaryDir here;
        QByteArray csv = "A\n";
        for (int i = 0; i < mail::kMostRecords + 5; ++i) csv += "x\n";
        writeFile(here, "people.csv", csv);
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        auto doc = open(makeDocx(para(field("MERGEFIELD A", "x"))));
        QVERIFY(doc);
        mail::State &state = mail::stateOf(*doc);
        state.settings.type = mail::kindValue(mail::Kind::Letters);
        state.sourcePath = QStringLiteral("people.csv");
        w.setDocument(std::move(doc), here.filePath(QStringLiteral("letter.docx")));
        w.show();
        w.act(QStringLiteral("mail.preview"))->trigger();
        QTRY_VERIFY(mail::stateIfAny(*w.document())->loaded);
        QCOMPARE(mail::stateIfAny(*w.document())->data.rows.size(), mail::kMostRecords);
        QVERIFY2(w.statusBar()->currentMessage().contains(QStringLiteral("too big")), qPrintable(w.statusBar()->currentMessage()));
    }

    void aSpreadsheetThatIsCutShortIsNotReadAsAShorterList()
    {
        QTemporaryDir dir;
        const QByteArray whole = makeXlsx("<row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><is><t>Name</t></is></c></row><row r=\"2\"><c r=\"A2\" t=\"inlineStr\"><is><t>Ann</t></is></c></row>");
        MergeSource ok;
        QVERIFY(loadMergeSource(writeFile(dir, "whole.xlsx", whole), &ok, nullptr));
        QCOMPARE(ok.rows.size(), 1);
        // The file cut off part way (the end of a zip is its directory: what is left has none).
        MergeSource cut;
        QString error;
        QVERIFY(!loadMergeSource(writeFile(dir, "cut.xlsx", whole.left(whole.size() / 2)), &cut, &error));
        QVERIFY(!error.isEmpty());
        // A sheet part that is not whole XML, in a package that is: an error, not a list of what was read.
        office::PackageWriter w;
        const QByteArray ns = "xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"";
        w.addPart(QStringLiteral("/xl/workbook.xml"), "<?xml version=\"1.0\"?><workbook " + ns + "><sheets><sheet name=\"Sheet1\" sheetId=\"1\" r:id=\"rId1\"/></sheets></workbook>",
                  QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"));
        w.addRelationship(QStringLiteral("/"), kRel + QStringLiteral("officeDocument"), QStringLiteral("/xl/workbook.xml"));
        w.addPart(QStringLiteral("/xl/worksheets/sheet1.xml"), "<?xml version=\"1.0\"?><worksheet " + ns + "><sheetData><row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><is><t>Name</t></is></c></row><row r=\"2\"><c r=\"A2\" t=\"inl",
                  QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"));
        w.addRelationship(QStringLiteral("/xl/workbook.xml"), kRel + QStringLiteral("worksheet"), QStringLiteral("/xl/worksheets/sheet1.xml"));
        MergeSource half;
        error.clear();
        QVERIFY(!loadMergeSource(writeFile(dir, "half.xlsx", w.finish()), &half, &error));
        QVERIFY(!error.isEmpty());
        // A package with no workbook part is read for its first sheet alone; a sheet cut short there is an error too.
        office::PackageWriter bare;
        bare.addPart(QStringLiteral("/xl/worksheets/sheet1.xml"), "<?xml version=\"1.0\"?><worksheet " + ns + "><sheetData><row r=\"1\"><c r=\"A1\" t=\"inlineStr\"><is><t>Name</t></is></c></row><row r=\"2\"><c r=\"A2\" t=\"inlineStr\"><is><t>Ann</t></is></c></row><row r=\"3\"><c r=\"A3\" t=\"inl",
                     QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"));
        MergeSource bareHalf;
        error.clear();
        QVERIFY(!loadMergeSource(writeFile(dir, "barehalf.xlsx", bare.finish()), &bareHalf, &error));
        QVERIFY(!error.isEmpty());
    }

    void aMessageIsAddressedToTheRecipientItWasMadeFrom()
    {
        // The first record is skipped: the texts are Bo's and Cy's, and the files go to Bo and Cy.
        auto doc = open(makeDocx(para(nestedField("SKIPIF \"", "MERGEFIELD Name", "\" = \"Ann\"") + run("Hi ") + field("MERGEFIELD Name", "x"))));
        QVERIFY(doc);
        const MergeSource m = threePeople();
        QStringList texts;
        QVector<int> rows;
        {
            QString error;
            texts = mail::mergeToTexts(*doc, m, {}, mail::MergeOptions(), &error, &rows);
        }
        QCOMPARE(texts, (QStringList{QStringLiteral("Hi Bo"), QStringLiteral("Hi Cy")}));
        QCOMPARE(rows, (QVector<int>{1, 2}));
        QTemporaryDir dir;
        QCOMPARE(mail::writeEmailFiles(texts, m, rows, QStringLiteral("Email"), QStringLiteral("s"), dir.path()), 2);
        const QStringList files = QDir(dir.path()).entryList(QDir::Files, QDir::Name);
        QCOMPARE(files.size(), 2);
        QVERIFY(files[0].contains(QStringLiteral("bo@example.com")));
        QFile f(dir.filePath(files[0]));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray eml = f.readAll();
        QVERIFY(eml.startsWith("To: bo@example.com\r\n"));
        QCOMPARE(QByteArray::fromBase64(eml.mid(eml.indexOf("\r\n\r\n") + 4)), QByteArray("Hi Bo"));
    }

    void aMessageThatTakesTheNextRecordIsAddressedToTheFirstOfThem()
    {
        auto doc = open(makeDocx(para(field("MERGEFIELD Name", "x") + run(" and ") + field("NEXT", "") + field("MERGEFIELD Name", "x"))));
        QVERIFY(doc);
        QVector<int> rows;
        const QStringList texts = mail::mergeToTexts(*doc, threePeople(), {}, mail::MergeOptions(), nullptr, &rows);
        QCOMPARE(texts, (QStringList{QStringLiteral("Ann and Bo"), QStringLiteral("Cy and ")}));
        QCOMPARE(rows, (QVector<int>{0, 2}));
    }

    void aMergeStopsAtTheMostPagesItMakes()
    {
        auto doc = open(makeDocx(para(field("MERGEFIELD Name", "x"))));
        QVERIFY(doc);
        mail::MergeOptions o;
        o.mostPages = 2;
        QString error;
        QVERIFY(!mail::mergeToDocument(*doc, threePeople(), {}, o, &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(mail::mergeToDocument(*doc, threePeople(), {}, mail::MergeOptions(), &error));
        QVERIFY(mail::mergeToTexts(*doc, threePeople(), {}, o, &error).isEmpty());
        QVERIFY(!error.isEmpty());
    }

    void theQuestionsOfAMergeAreFewAndACancelStopsIt()
    {
        QByteArray body;
        for (int i = 0; i < 30; ++i) body += para(field("FILLIN \"question " + QByteArray::number(i) + "\" \\d \"dflt\"", "x"));
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        int asked = 0;
        mail::MergeOptions o;
        o.ask = [&](const QString &, const QString &def) {
            ++asked;
            return def;
        };
        QString error;
        auto merged = mail::mergeToDocument(*doc, threePeople(), {}, o, &error);
        QVERIFY(merged);
        QCOMPARE(asked, mail::kMostPrompts);
        QVERIFY(textOf(*merged).contains(QStringLiteral("dflt")));   // (the ones past the limit use their defaults)
        // A cancel on a prompt stops the merge.
        asked = 0;
        bool cancelled = false;
        mail::MergeOptions c;
        c.cancelled = &cancelled;
        c.ask = [&](const QString &, const QString &def) {
            ++asked;
            cancelled = true;
            return def;
        };
        QVERIFY(!mail::mergeToDocument(*doc, threePeople(), {}, c, &error));
        QCOMPARE(asked, 1);
    }

    void highlightMergeFieldsShadesMergeFieldsAndNotOtherFields()
    {
        auto doc = open(makeDocx(para(run("Dear ") + field("MERGEFIELD First_Name", "\u00ABFirst_Name\u00BB") + run(" then ") + field("PAGE", "88888888") + run(" and ") +
                                      field("IF \"a\" = \"a\" \"b\" \"c\"", "\u00ABIf\u00BB") + run(" and ") + field("REF nothing", "99999999"))));
        QVERIFY(doc);
        QTextCursor c(doc->story());
        c.movePosition(QTextCursor::End);
        c.insertBlock();
        QVERIFY(mail::insertRule(*doc, c, QStringLiteral("NEXT"), QStringLiteral("\u00ABNext Record\u00BB")));   // (a field put in by the program: one character)
        c.insertText(QStringLiteral("  "));
        QVERIFY(insertField(*doc, c, QStringLiteral("PAGE"), QStringLiteral("77777777")));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(std::move(doc), QString());
        w.act(QStringLiteral("mail.highlight"))->trigger();
        // The shaded stretches of each line: the merge field and the rule of the first line, the rule of the second, and none for PAGE or REF.
        auto stretches = [&](const QImage &image, int y) {
            int n = 0, last = -100;
            for (int x = 100; x < 700; ++x)   // (inside the page's text area)
                if (isShade(image, x, y) && isShade(image, x + 5, y)) {
                    if (x - last > 25) ++n;
                    last = x;
                }
            return n;
        };
        QImage image;
        QTRY_VERIFY((image = w.view()->viewport()->grab().toImage(), stretches(image, 130) > 0));
        // (The shade of the two lines, a line's height apart, runs from the top of the first to the bottom of the second.)
        int top = image.height(), bottom = 0;
        for (int y = 0; y < image.height(); ++y)
            if (stretches(image, y)) {
                top = qMin(top, y);
                bottom = qMax(bottom, y);
            }
        const int firstLine = stretches(image, top + 4), secondLine = stretches(image, bottom - 10);   // (in the middle of the line, clear of the letters' tails)
        QCOMPARE(firstLine, 2);   // (the merge field and the IF rule, not PAGE or REF between and after them)
        QCOMPARE(secondLine, 1);   // (the rule the program put in, not the page number after it)
    }

    void theMatchedFieldsAreKeptInTheDataSourcesFieldMap()
    {
        const QByteArray ns = kNs;
        const QByteArray settings = "<?xml version=\"1.0\"?><w:settings " + ns + "><w:mailMerge><w:mainDocumentType w:val=\"formLetters\"/><w:dataType w:val=\"textFile\"/><w:connectString w:val=\"\"/>"
                                    "<w:dataSource r:id=\"rId1\"/><w:odso><w:udl w:val=\"x\"/><w:fieldMapData><w:type w:val=\"dbColumn\"/><w:name w:val=\"Efternavn\"/><w:mappedName w:val=\"Last Name\"/>"
                                    "<w:column w:val=\"1\"/><w:lid w:val=\"en-US\"/></w:fieldMapData></w:odso></w:mailMerge></w:settings>";
        auto doc = open(makeDocx(para(run("x")), settings, QStringLiteral("file:///data/list.csv")));
        QVERIFY(doc);
        mail::State *state = mail::stateIfAny(*doc);
        QVERIFY(state);
        QCOMPARE(state->fieldMap.value(QStringLiteral("Last")), QStringLiteral("Efternavn"));
        // Saved as it is, nothing changes; matching another field adds to the map and keeps the rest of the element.
        QCOMPARE(partOf(doc->toDocx(), QStringLiteral("/word/settings.xml")), settings);
        state->data.fields = {"Fornavn", "Efternavn"};
        state->fieldMap.insert(QStringLiteral("First"), QStringLiteral("Fornavn"));
        state->changed = true;
        auto again = open(doc->toDocx());
        QVERIFY(again);
        mail::State *back = mail::stateIfAny(*again);
        QVERIFY(back);
        QCOMPARE(back->fieldMap.value(QStringLiteral("First")), QStringLiteral("Fornavn"));
        QCOMPARE(back->fieldMap.value(QStringLiteral("Last")), QStringLiteral("Efternavn"));
        QVERIFY(back->settings.odso.contains("<w:udl w:val=\"x\"/>"));
    }
    // ---- a part of a workbook as the list (issue 231)
    static void listIs(const MergeSource &m, const QStringList &fields, const QVector<QStringList> &rows)
    {
        QCOMPARE(m.fields, fields);
        QCOMPARE(m.rows, rows);
    }

    void aRangeOfAnXlsxIsReadAsRecordsWithItsFirstRowAsTheHeaders()
    {
        QTemporaryDir dir;
        const QString path = writeFile(dir, "book.xlsx", makeBook());
        MergeSource m;
        QString error;
        const SheetPick typed = pickOf(QStringLiteral("Sheet1"), QStringLiteral("B3:D6"));
        QVERIFY2(loadMergeSource(path, &m, &error, kMostMergeFileBytes, &typed), qPrintable(error));
        listIs(m, {"Name", "City", "Qty"}, {{"Ann", "Oslo", "5"}, {"Bo", "Rome", "12"}, {"Cy", "Lima", "7"}});
        QCOMPARE(m.pick, typed);
        QVERIFY(!m.truncated);
        // The corners in the other order, with dollar signs and small letters, are the same block (and kept the same way).
        MergeSource same;
        const SheetPick loose = pickOf(QStringLiteral("Sheet1"), QStringLiteral(" $d$6:$b$3 "));
        QVERIFY2(loadMergeSource(path, &same, &error, kMostMergeFileBytes, &loose), qPrintable(error));
        QCOMPARE(same.rows, m.rows);
        QCOMPARE(same.pick.range, QStringLiteral("B3:D6"));
        // A smaller block: the header is its first row.
        MergeSource part;
        const SheetPick two = pickOf(QStringLiteral("Sheet1"), QStringLiteral("C4:D5"));
        QVERIFY2(loadMergeSource(path, &part, &error, kMostMergeFileBytes, &two), qPrintable(error));
        listIs(part, {"Oslo", "5"}, {{"Rome", "12"}});
        // Another sheet whole; and no pick at all is the first sheet whole, as before (the header is its first row: the title).
        MergeSource other, first;
        const SheetPick otherSheet = pickOf(QStringLiteral("Other"), QString());
        QVERIFY2(loadMergeSource(path, &other, &error, kMostMergeFileBytes, &otherSheet), qPrintable(error));
        listIs(other, {"Name"}, {{"Zed"}});
        QVERIFY2(loadMergeSource(path, &first, &error), qPrintable(error));
        QCOMPARE(first.fields, QStringList{"Junk"});
        QVERIFY(first.pick.isDefault());
    }

    void aRangeOfAnOdsAndANamedRangeAreRead()
    {
        QTemporaryDir dir;
        const QString ods = writeFile(dir, "book.ods", makeOds());
        const QString xlsx = writeFile(dir, "book.xlsx", makeBook());
        QString error;
        for (const QString &path : {ods, xlsx}) {
            MergeSource byRange, byName;
            const SheetPick range = pickOf(QStringLiteral("Sheet1"), QStringLiteral("B3:D6")), name = pickOf(QString(), QString(), QStringLiteral("list"));
            QVERIFY2(loadMergeSource(path, &byRange, &error, kMostMergeFileBytes, &range), qPrintable(path + ": " + error));
            listIs(byRange, {"Name", "City", "Qty"}, {{"Ann", "Oslo", "5"}, {"Bo", "Rome", "12"}, {"Cy", "Lima", "7"}});
            QVERIFY2(loadMergeSource(path, &byName, &error, kMostMergeFileBytes, &name), qPrintable(path + ": " + error));   // (a name is found whatever the case)
            QCOMPARE(byName.rows, byRange.rows);
            QCOMPARE(byName.fields, byRange.fields);
        }
        WorkbookParts parts;
        QVERIFY2(listWorkbookParts(xlsx, &parts, &error), qPrintable(error));
        QCOMPARE(parts.sheets, (QStringList{"Sheet1", "Other"}));
        QVERIFY(parts.names.contains(QStringLiteral("List")));
        QVERIFY(!parts.names.contains(QStringLiteral("Elsewhere")));   // (not a block of one sheet of this workbook: not offered)
        QVERIFY(!parts.names.contains(QStringLiteral("Several")));
        QVERIFY(!parts.names.contains(QStringLiteral("Beyond")));
        QCOMPARE(parts.tables, QStringList{"Contacts"});
        WorkbookParts odsParts;
        QVERIFY2(listWorkbookParts(ods, &odsParts, &error), qPrintable(error));
        QVERIFY(odsParts.names.contains(QStringLiteral("List")));
    }

    void aTableOfAWorkbookIsReadWithItsColumnNames()
    {
        QTemporaryDir dir;
        const QString path = writeFile(dir, "book.xlsx", makeBook());
        MergeSource m;
        QString error;
        const SheetPick table = pickOf(QString(), QString(), QStringLiteral("Contacts"));
        QVERIFY2(loadMergeSource(path, &m, &error, kMostMergeFileBytes, &table), qPrintable(error));
        listIs(m, {"Name", "City", "Qty"}, {{"Ann", "Oslo", "5"}, {"Bo", "Rome", "12"}});   // (the table is the header, Ann, and Bo: not Cy, who is below it)
    }

    void withTheFirstRowNotTheHeadersTheColumnsAreCalledByPlace()
    {
        QTemporaryDir dir;
        const QString path = writeFile(dir, "book.xlsx", makeBook());
        MergeSource m;
        QString error;
        const SheetPick off = pickOf(QStringLiteral("Sheet1"), QStringLiteral("B3:D6"), QString(), false);
        QVERIFY2(loadMergeSource(path, &m, &error, kMostMergeFileBytes, &off), qPrintable(error));
        listIs(m, {"Column1", "Column2", "Column3"}, {{"Name", "City", "Qty"}, {"Ann", "Oslo", "5"}, {"Bo", "Rome", "12"}, {"Cy", "Lima", "7"}});
        QVERIFY(!m.pick.firstRowHeaders);
    }

    void emptyRowsAndColumnsAtTheEndOfARangeAreLeftOff()
    {
        QTemporaryDir dir;
        const QString path = writeFile(dir, "book.xlsx", makeBook());
        QString error;
        // (the sheet holds an empty text at F4 and at Z60: past the list, and a block that takes them in is still the list)
        for (const bool headers : {true, false}) {
            MergeSource m;
            const SheetPick wide = pickOf(QStringLiteral("Sheet1"), QStringLiteral("B3:Z80"), QString(), headers);
            QVERIFY2(loadMergeSource(path, &m, &error, kMostMergeFileBytes, &wide), qPrintable(error));
            QCOMPARE(m.rows.size(), headers ? 3 : 4);
            QCOMPARE(m.fields.size(), 3);
            for (const QStringList &r : m.rows) QCOMPARE(r.size(), 3);
        }
    }

    void aMergedCellGivesItsValueToItsFirstCellOnly()
    {
        QTemporaryDir dir;
        // Cy's row has "Lima" in C6 and a stale "ghost" in D6, with C6:D6 merged: D6 is the merge's, and holds nothing.
        const QByteArray merged = "<mergeCells count=\"1\"><mergeCell ref=\"C6:D6\"/></mergeCells>";
        const QString path = writeFile(dir, "book.xlsx", makeBook(merged));
        MergeSource m;
        QString error;
        const SheetPick range = pickOf(QStringLiteral("Sheet1"), QStringLiteral("B3:D6"));
        QVERIFY2(loadMergeSource(path, &m, &error, kMostMergeFileBytes, &range), qPrintable(error));
        QCOMPARE(m.value(2, "City"), QStringLiteral("Lima"));
        QCOMPARE(m.value(2, "Qty"), QString());
    }

    void theFirstSheetWholeIsReadAsAlwaysWithNoMergeBlankingAndNoTrimming()
    {
        QTemporaryDir dir;
        // C6:D6 is merged with a value in D6 (not the first cell), and the sheet holds empty texts at F4 and Z60 (a row of nothing at the end): what the program read before a pick existed.
        const QString path = writeFile(dir, "book.xlsx", makeBook("<mergeCells count=\"1\"><mergeCell ref=\"C6:D6\"/></mergeCells>"));
        const QVector<QStringList> expected = {{"Junk"}, {QString(), "Name", "City", "Qty"}, {QString(), "Ann", "Oslo", "5"}, {QString(), "Bo", "Rome", "12"}, {QString(), "Cy", "Lima", "7"}, {}};
        QVector<QStringList> before, withDefault;
        QString error;
        bool cutBefore = false, cutDefault = false;
        QVERIFY2(readSpreadsheetRows(path, &before, &error, &cutBefore), qPrintable(error));
        const SheetPick none;
        QVERIFY2(readSpreadsheetRows(path, &withDefault, &error, &cutDefault, &none), qPrintable(error));
        QCOMPARE(before, expected);
        QCOMPARE(withDefault, before);
        QCOMPARE(cutDefault, cutBefore);
        // The same through the whole load: no pick, the default pick, and the first sheet by its name left out.
        MergeSource a, b;
        QVERIFY2(loadMergeSource(path, &a, &error), qPrintable(error));
        QVERIFY2(loadMergeSource(path, &b, &error, kMostMergeFileBytes, &none), qPrintable(error));
        QCOMPARE(a.fields, b.fields);
        QCOMPARE(a.rows, b.rows);
        QCOMPARE(a.rows.size(), 5);   // (the rows after the first, which holds the names: "Junk")
        QCOMPARE(a.value(3, "Qty"), QString());
        // Only a pick empties what a merged block covers.
        QVector<QStringList> picked;
        const SheetPick sheet = pickOf(QStringLiteral("Sheet1"), QString());
        QVERIFY2(readSpreadsheetRows(path, &picked, &error, nullptr, &sheet), qPrintable(error));
        QCOMPARE(picked.size(), 5);
        QCOMPARE(picked.value(4), (QStringList{QString(), "Cy", "Lima"}));
    }

    void theWorkOfEmptyingMergedCellsIsCountedAndBounded()
    {
        QTemporaryDir dir;
        QString error;
        const SheetPick sheet = pickOf(QStringLiteral("Sheet1"), QString());
        // One merge over one row of two cells: the row and the two cells are what was looked at.
        {
            const QString small = writeFile(dir, "small.xlsx", makeBook("<mergeCells count=\"1\"><mergeCell ref=\"C6:D6\"/></mergeCells>"));
            QVector<QStringList> rows;
            qint64 steps = -1;
            QVERIFY2(readSpreadsheetRows(small, &rows, &error, nullptr, &sheet, &steps), qPrintable(error));
            QCOMPARE(steps, qint64(3));
        }
        // 250 merges side by side down 20000 rows would be 5,000,000 looks, one for each row of each merge: the work stops at kMostMergeBlankSteps, and the list says it was cut.
        QByteArray rows, merges = "<mergeCells count=\"250\">";
        for (int r = 100; r < 20100; ++r) rows += rowOf(r, num("A" + QByteArray::number(r), r));
        for (int i = 0; i < 250; ++i)
            merges += "<mergeCell ref=\"" + QByteArray::fromStdString(jp::office::sheet::columnName(quint32(2 + 2 * i)).toStdString()) + "100:" +
                      QByteArray::fromStdString(jp::office::sheet::columnName(quint32(3 + 2 * i)).toStdString()) + "20099\"/>";
        merges += "</mergeCells>";
        const QString big = writeFile(dir, "big.xlsx", makeBook(merges, rows));
        QVector<QStringList> out;
        qint64 steps = -1;
        bool cut = false;
        QVERIFY2(readSpreadsheetRows(big, &out, &error, &cut, &sheet, &steps), qPrintable(error));
        QVERIFY(cut);
        QVERIFY2(steps > kMostMergeBlankSteps && steps <= kMostMergeBlankSteps + 2, qPrintable(QString::number(steps)));
    }

    void aRangeThatIsNotThereOrNotARangeIsRefusedInWords()
    {
        QTemporaryDir dir;
        const QString path = writeFile(dir, "book.xlsx", makeBook());
        QString error;
        auto refused = [&](const SheetPick &p) {
            MergeSource m;
            error.clear();
            const bool ok = loadMergeSource(path, &m, &error, kMostMergeFileBytes, &p);
            return !ok && !error.isEmpty();
        };
        // Nonsense, a corner missing, a column alone, and a place past the grid: the words say what to type.
        for (const char *typed : {"hello", "A1:", ":B2", "A1:B2:C3", "A0:B2", "A1:XFE5", "A1:A1048577", "A1,B2", "'A1:B2", "A1:B2 extra", "Sheet1!A1:B2"}) {
            QVERIFY2(refused(pickOf(QStringLiteral("Sheet1"), QString::fromLatin1(typed))), typed);
            QCOMPARE(error, QStringLiteral("Type a range like A1:F200."));
        }
        for (const char *typed : {"A:A", "$B:$D", "b:c"}) {
            QVERIFY2(refused(pickOf(QStringLiteral("Sheet1"), QString::fromLatin1(typed))), typed);
            QCOMPARE(error, QStringLiteral("Whole columns can't be used. Type a range like A1:F200."));
            QCOMPARE(rangeProblem(QString::fromLatin1(typed)), error);
        }
        for (const char *typed : {"1:1", "$2:$40"}) {
            QVERIFY2(refused(pickOf(QStringLiteral("Sheet1"), QString::fromLatin1(typed))), typed);
            QCOMPARE(error, QStringLiteral("Whole rows can't be used. Type a range like A1:F200."));
        }
        QVERIFY(!refused(pickOf(QStringLiteral("Sheet1"), QString::fromLatin1("A1:B2"))));
        // A sheet or a name that is not in the workbook, a name that is not one block of one sheet (another workbook, a sheet that is not there, a formula, several blocks, a whole column, a place past
        // the grid), and a block with nothing in it: each is refused and says which.
        QVERIFY(refused(pickOf(QStringLiteral("Gone"), QStringLiteral("A1:B2"))));
        QVERIFY2(error.contains(QStringLiteral("Gone")), qPrintable(error));
        QVERIFY(refused(pickOf(QString(), QString(), QStringLiteral("Missing"))));
        QVERIFY2(error.contains(QStringLiteral("Missing")), qPrintable(error));
        for (const char *name : {"Elsewhere", "NoSheet", "Calc", "Several", "WholeColumn", "Beyond"}) {
            QVERIFY2(refused(pickOf(QString(), QString(), QString::fromLatin1(name))), name);
            QVERIFY2(error.contains(QString::fromLatin1(name)), qPrintable(error));
            QVERIFY2(error.endsWith(QStringLiteral(" Choose another name or type a range.")), qPrintable(error));
        }
        QVERIFY(refused(pickOf(QStringLiteral("Sheet1"), QStringLiteral("H10:J12"))));
        QVERIFY2(error.contains(QStringLiteral("H10:J12")), qPrintable(error));
        // (a typed range of text nobody typed: a long one is refused before it is looked at)
        QVERIFY(refused(pickOf(QStringLiteral("Sheet1"), QStringLiteral("A1:B2") + QString(100000, QLatin1Char('9')))));
    }

    void aRangeAsBigAsTheGridIsReadInTheCellsTheSheetHolds()
    {
        QTemporaryDir dir;
        // Cells far to the right (past the most columns of a list) and far down: a name for the whole grid reads the cells there are, bounded, and says it left some out.
        const QString far = QString::fromLatin1(jp::office::sheet::columnName(1499).toLatin1());
        const QString path = writeFile(dir, "book.xlsx", makeBook(QByteArray(), rowOf(200, inl(far.toLatin1() + "200", "far"))));
        QString error;
        MergeSource huge;
        const SheetPick name = pickOf(QString(), QString(), QStringLiteral("Huge"));
        QElapsedTimer t;
        t.start();
        QVERIFY2(loadMergeSource(path, &huge, &error, kMostMergeFileBytes, &name), qPrintable(error));
        QVERIFY(huge.truncated);
        QVERIFY(huge.fields.size() <= kMostMergeColumns);
        QVERIFY(t.elapsed() < 20000);
        // The same as a typed range.
        MergeSource typed;
        const SheetPick all = pickOf(QStringLiteral("Sheet1"), QStringLiteral("A1:XFD1048576"));
        QVERIFY2(loadMergeSource(path, &typed, &error, kMostMergeFileBytes, &all), qPrintable(error));
        QVERIFY(typed.truncated);
        // A block that stops before the far cell is not cut.
        MergeSource near;
        const SheetPick list = pickOf(QStringLiteral("Sheet1"), QStringLiteral("B3:D6"));
        QVERIFY2(loadMergeSource(path, &near, &error, kMostMergeFileBytes, &list), qPrintable(error));
        QVERIFY(!near.truncated);
    }

    void aBlockWiderThanTheMostColumnsIsCutAtThemAndOnlyTheCellsKeptAreCounted()
    {
        QTemporaryDir dir;
        // Row 10 is the header with a cell in column A, one in column 1000, and another far to the right (column 1500); rows 11 and 12 hold one value each. The block A10 to the corner of the grid is a
        // million rows by 16,384 columns: what is kept is the first 1000 columns of the rows the sheet holds.
        const QByteArray far = QByteArray::fromStdString(jp::office::sheet::columnName(1499).toStdString());
        const QByteArray last = QByteArray::fromStdString(jp::office::sheet::columnName(kMostMergeColumns - 1).toStdString());
        const QByteArray rows = rowOf(10, inl("A10", "h1") + inl(last + "10", "h1000") + inl(far + "10", "farHeader")) + rowOf(11, inl("A11", "v1")) + rowOf(12, inl("A12", "v2"));
        const QString path = writeFile(dir, "wide.xlsx", makeBook(QByteArray(), rows));
        QString error;
        MergeSource m;
        const SheetPick block = pickOf(QStringLiteral("Sheet1"), QStringLiteral("A10:XFD1048576"));
        QVERIFY2(loadMergeSource(path, &m, &error, kMostMergeFileBytes, &block), qPrintable(error));
        QVERIFY(m.truncated);
        QCOMPARE(m.fields.size(), kMostMergeColumns);
        QCOMPARE(m.fields.last(), QStringLiteral("h1000"));
        QVERIFY(!m.fields.contains(QStringLiteral("farHeader")));
        QCOMPARE(m.rows.size(), 2);
        qint64 kept = 0;
        for (const QStringList &r : std::as_const(m.rows)) {
            QCOMPARE(r.size(), kMostMergeColumns);
            kept += r.size();
        }
        // (two rows of 1000: nothing like the 16 billion cells of the block)
        QCOMPARE(kept, qint64(2) * kMostMergeColumns);
        QCOMPARE(m.value(0, "h1"), QStringLiteral("v1"));
        // (the reader itself stops at the columns: the far cell is never looked at, so no row it hands over is wider)
        QVector<QStringList> raw;
        bool cut = false;
        QVERIFY2(readSpreadsheetRows(path, &raw, &error, &cut, &block), qPrintable(error));
        QVERIFY(cut);
        QCOMPARE(raw.size(), 3);
        for (const QStringList &r : std::as_const(raw)) QVERIFY(r.size() <= kMostMergeColumns);
        // The whole block through its name is the same cut.
        MergeSource named;
        const SheetPick huge = pickOf(QString(), QString(), QStringLiteral("Huge"));
        QVERIFY2(loadMergeSource(path, &named, &error, kMostMergeFileBytes, &huge), qPrintable(error));
        QVERIFY(named.fields.size() <= kMostMergeColumns);
        QVERIFY(qint64(named.fields.size()) * named.rows.size() <= kMostMergeCells);
    }

    void aTypedRangeLongerThanAnyRangeIsRefusedAtOnce()
    {
        QTemporaryDir dir;
        const QString path = writeFile(dir, "book.xlsx", makeBook());
        // The longest block of cells there is, $XFD$1048576:$XFD$1048576, is 25 characters: a text of more than 40 is refused before it is looked at (the cell parser's own bounds refuse it too,
        // so no text turns the cap on alone), by the typed text and by the reader alike.
        QCOMPARE(normalizedRangeText(QStringLiteral(" $XFD$1048576:$A$1 ")), QStringLiteral("A1:XFD1048576"));
        const QString padded = QStringLiteral("B3:D6") + QString(200, QLatin1Char(' ')) + QStringLiteral("B3:D6");
        QVERIFY(normalizedRangeText(padded).isEmpty());
        QVector<QStringList> rows;
        QString error;
        const SheetPick pick = pickOf(QStringLiteral("Sheet1"), padded);
        QVERIFY(!readSpreadsheetRows(path, &rows, &error, nullptr, &pick));
        QCOMPARE(error, QStringLiteral("Type a range like A1:F200."));
        MergeSource m;
        QVERIFY(!loadMergeSource(path, &m, &error, kMostMergeFileBytes, &pick));
    }

    void thePickIsKeptAsTheQueryOfASpreadsheetAndReadBack()
    {
        for (const SheetPick &p : {pickOf(QStringLiteral("Sheet1"), QStringLiteral("A1:F200")), pickOf(QStringLiteral("My `odd` sheet"), QString()), pickOf(QString(), QString(), QStringLiteral("List"))}) {
            SheetPick back;
            QVERIFY2(SheetPick::fromQueryText(QStringLiteral("SELECT * FROM ") + p.queryText(), &back), qPrintable(p.queryText()));
            QCOMPARE(back, p);
        }
        QCOMPARE(pickOf(QStringLiteral("Sheet1"), QStringLiteral("A1:F200")).queryText(), QStringLiteral("`Sheet1$A1:F200`"));
        QCOMPARE(pickOf(QStringLiteral("Sheet1"), QString()).queryText(), QStringLiteral("`Sheet1$`"));
        QVERIFY(SheetPick().queryText().isEmpty());
        // What a file may say that is not a pick: a path, text with a lone backtick, a range that is not one.
        SheetPick none;
        for (const char *text : {"SELECT * FROM C:\\data\\list.xlsx", "`", "``", "`a`b`", "`Sheet1$A1:`", "`Sheet1$two words`", ""}) QVERIFY2(!SheetPick::fromQueryText(QString::fromLatin1(text), &none), text);
    }

    void thePickIsSavedWithTheLetterAndFoundAgainWhenItIsOpened()
    {
        QTemporaryDir dir;
        const QString book = writeFile(dir, "book.xlsx", makeBook());
        auto doc = open(makeDocx(para(field("MERGEFIELD Name", "x"))));
        QVERIFY(doc);
        mail::State &state = mail::stateOf(*doc);
        state.settings.type = mail::kindValue(mail::Kind::Letters);
        state.sourcePath = book;
        state.pick = pickOf(QStringLiteral("Sheet1"), QStringLiteral("B3:D6"), QString(), false);
        state.changed = true;
        const QByteArray saved = doc->toDocx();
        const QByteArray settings = partOf(saved, QStringLiteral("/word/settings.xml"));
        QVERIFY2(settings.contains("`Sheet1$B3:D6`"), settings.constData());   // (the query: where a spreadsheet's range is kept)
        QVERIFY(settings.contains("HDR=NO"));
        QVERIFY(settings.contains("w:val=\"spreadsheet\""));
        auto again = open(saved);
        QVERIFY(again);
        mail::State *back = mail::stateIfAny(*again);
        QVERIFY(back);
        QCOMPARE(back->pick, state.pick);
        QVERIFY(mail::loadSource(*back, back->sourcePath));
        listIs(back->data, {"Column1", "Column2", "Column3"}, {{"Name", "City", "Qty"}, {"Ann", "Oslo", "5"}, {"Bo", "Rome", "12"}, {"Cy", "Lima", "7"}});
        // A letter whose pick is the default is written as it always was (a text file's words), and the pick of a name is kept too.
        mail::State &plain = mail::stateOf(*again);
        plain.pick = SheetPick();
        plain.changed = true;
        QVERIFY(partOf(again->toDocx(), QStringLiteral("/word/settings.xml")).contains("w:val=\"textFile\""));
        plain.pick = pickOf(QString(), QString(), QStringLiteral("List"));
        auto named = open(again->toDocx());
        QVERIFY(named);
        QCOMPARE(mail::stateIfAny(*named)->pick, plain.pick);
    }

    void aQueryThisDoesNotReadIsKeptAsItWasUntilAnotherListOrPickIsChosen()
    {
        QTemporaryDir dir;
        const QString book = writeFile(dir, "book.xlsx", makeBook());
        const QString theirs = QStringLiteral("SELECT * FROM `Sheet1$` WHERE `Name` <> 'x' ORDER BY `Name`");
        auto doc = open(makeDocx(para(field("MERGEFIELD Name", "x"))));
        QVERIFY(doc);
        mail::State &state = mail::stateOf(*doc);
        state.settings.type = mail::kindValue(mail::Kind::Letters);
        state.settings.dataType = QStringLiteral("spreadsheet");
        state.settings.query = theirs;
        state.settings.connectString = QStringLiteral("Provider=Other;IMEX=1");
        state.sourcePath = book;
        state.foreignQuery = theirs;
        state.foreignConnect = state.settings.connectString;
        state.foreignPath = book;
        state.changed = true;
        QByteArray saved = doc->toDocx();
        QByteArray settings = partOf(saved, QStringLiteral("/word/settings.xml"));
        QVERIFY2(settings.contains("ORDER BY"), settings.constData());
        // Opened and saved again, with something else changed: the query and the connection are as the other program wrote them.
        auto again = open(saved);
        QVERIFY(again);
        mail::State *back = mail::stateIfAny(*again);
        QVERIFY(back);
        QCOMPARE(back->foreignQuery, theirs);
        back->changed = true;
        settings = partOf(again->toDocx(), QStringLiteral("/word/settings.xml"));
        QVERIFY2(settings.contains("WHERE") && settings.contains("ORDER BY") && settings.contains("IMEX=1") && settings.contains("w:val=\"spreadsheet\""), settings.constData());
        // A new pick: this program's own query.
        back->pick = pickOf(QStringLiteral("Sheet1"), QStringLiteral("B3:D6"));
        settings = partOf(again->toDocx(), QStringLiteral("/word/settings.xml"));
        QVERIFY2(!settings.contains("ORDER BY") && !settings.contains("IMEX=1") && settings.contains("`Sheet1$B3:D6`"), settings.constData());
        // A query of the plain form this writes is not kept: it is written as it was.
        auto plain = open(makeDocx(para(field("MERGEFIELD Name", "x"))));
        mail::State &ps = mail::stateOf(*plain);
        ps.settings.type = mail::kindValue(mail::Kind::Letters);
        ps.sourcePath = book;
        ps.changed = true;
        auto plainBack = open(plain->toDocx());
        QVERIFY(plainBack);
        QVERIFY(mail::stateIfAny(*plainBack)->foreignQuery.isEmpty());
    }

    void aSheetNamedWithoutBackquotesIsReadBackAsThatSheet()
    {
        for (const char *text : {"SELECT * FROM Other$", "SELECT * FROM [Other$]", "[Other$]", "Other$", "SELECT * FROM `Other$`"}) {
            SheetPick pick;
            QVERIFY2(SheetPick::fromQueryText(QString::fromLatin1(text), &pick), text);
            QCOMPARE(pick, pickOf(QStringLiteral("Other"), QString()));
        }
        SheetPick ranged;
        QVERIFY(SheetPick::fromQueryText(QStringLiteral("SELECT * FROM [My Sheet$b3:d6]"), &ranged));
        QCOMPARE(ranged, pickOf(QStringLiteral("My Sheet"), QStringLiteral("B3:D6")));
        // Paths are not sheets.
        SheetPick none;
        for (const char *text : {"SELECT * FROM C:\\data$\\list.xlsx", "SELECT * FROM /data/list$.xlsx", "SELECT * FROM [C:\\list.xlsx]", "SELECT * FROM list.xlsx"}) QVERIFY2(!SheetPick::fromQueryText(QString::fromLatin1(text), &none), text);
        // Through the letter: the sheet is the one read, not the first.
        QTemporaryDir dir;
        const QString book = writeFile(dir, "book.xlsx", makeBook());
        auto doc = open(makeDocx(para(field("MERGEFIELD Name", "x"))));
        mail::State &state = mail::stateOf(*doc);
        state.settings.type = mail::kindValue(mail::Kind::Letters);
        state.sourcePath = book;
        state.settings.query = QStringLiteral("SELECT * FROM [Other$]");
        state.settings.dataType = QStringLiteral("spreadsheet");
        state.foreignQuery = state.settings.query;   // (written as it is: the way another program's letter has it)
        state.foreignPath = book;
        state.changed = true;
        auto again = open(doc->toDocx());
        QVERIFY(again);
        mail::State *back = mail::stateIfAny(*again);
        QVERIFY(back);
        QCOMPARE(back->pick.sheet, QStringLiteral("Other"));
        QVERIFY(mail::loadSource(*back, back->sourcePath));
        QCOMPARE(back->data.rows, (QVector<QStringList>{{"Zed"}}));
    }

    void aRangeThatIsGoneWhenTheLetterIsOpenedSaysSoAndNamesIt()
    {
        QTemporaryDir dir;
        const QString book = writeFile(dir, "book.xlsx", makeBook());
        auto doc = open(makeDocx(para(field("MERGEFIELD Name", "x"))));
        QVERIFY(doc);
        mail::State &state = mail::stateOf(*doc);
        state.settings.type = mail::kindValue(mail::Kind::Letters);
        state.sourcePath = book;
        state.pick = pickOf(QString(), QString(), QStringLiteral("Deleted Name"));
        state.changed = true;
        auto again = open(doc->toDocx());
        QVERIFY(again);
        WriteWindow w;
        QStringList said;
        w.setNotifier([&](const QString &, const QString &text) { said << text; });
        w.setDocument(std::move(again), dir.filePath(QStringLiteral("letter.docx")));
        w.show();
        w.act(QStringLiteral("mail.preview"))->setEnabled(true);
        w.act(QStringLiteral("mail.preview"))->trigger();
        QTRY_VERIFY(!said.isEmpty());
        QVERIFY2(said.join('\n').contains(QStringLiteral("Deleted Name")), qPrintable(said.join('\n')));
        QVERIFY(!mail::stateIfAny(*w.document())->loaded);
        // The sheet gone is the same: a range on a sheet that was renamed.
        said.clear();
        mail::State &s2 = mail::stateOf(*w.document());
        s2.pick = pickOf(QStringLiteral("Renamed"), QStringLiteral("B3:D6"));
        w.act(QStringLiteral("mail.preview"))->trigger();
        QTRY_VERIFY(!said.isEmpty());
        QVERIFY2(said.join('\n').contains(QStringLiteral("Renamed")), qPrintable(said.join('\n')));
        // And with the range back it is read.
        said.clear();
        s2.pick = pickOf(QStringLiteral("Sheet1"), QStringLiteral("B3:D6"));
        w.act(QStringLiteral("mail.preview"))->trigger();
        QTRY_VERIFY(mail::stateIfAny(*w.document())->loaded);
        QCOMPARE(mail::stateIfAny(*w.document())->data.rows.size(), 3);
        QVERIFY(said.isEmpty());
    }

    void aRecipientListOfARangeCanBeFilteredSortedAndItsAddressesChecked()
    {
        QTemporaryDir dir;
        // A list of addresses in a block: the list box works on the records, whatever file they were read from.
        const QByteArray rows = rowOf(3, inl("B3", "Name") + inl("C3", "Address Line 1") + inl("D3", "ZIP Code")) + rowOf(4, inl("B4", "Ann") + inl("C4", "1 Oak St") + inl("D4", "22201")) +
                                rowOf(5, inl("B5", "Bo") + inl("C5", "") + inl("D5", "22202")) + rowOf(6, inl("B6", "Cy") + inl("C6", "3 Elm St") + inl("D6", "22203"));
        QByteArray book = makeXlsx(rows);
        const QString path = writeFile(dir, "book.xlsx", book);
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        mail::State &state = mail::stateOf(*w.document());
        state.settings.type = mail::kindValue(mail::Kind::Letters);
        state.pick = pickOf(QString(), QStringLiteral("B3:D6"));
        // (a workbook with only Sheet1: the first sheet is the one a range with no sheet named is on)
        QVERIFY(mail::loadSource(state, path));
        QCOMPARE(state.data.rows.size(), 3);
        state.loaded = true;
        w.act(QStringLiteral("mail.editList"))->setEnabled(true);
        Answerer answer;
        bool shown = false;
        withDialog([&] { w.act(QStringLiteral("mail.editList"))->trigger(); }, QStringLiteral("mergeRecipientsDialog"), [&](QDialog *d) {
            shown = true;
            auto *table = d->findChild<QTableWidget *>();
            QVERIFY(table);
            QCOMPARE(table->rowCount(), 3);
            table->sortByColumn(1, Qt::DescendingOrder);
            QCOMPARE(table->item(0, 1)->text(), QStringLiteral("Cy"));
            d->findChild<QLineEdit *>()->setText(QStringLiteral("elm"));
            int visible = 0;
            for (int r = 0; r < table->rowCount(); ++r) visible += !table->isRowHidden(r);
            QCOMPARE(visible, 1);
            d->findChild<QLineEdit *>()->setText(QString());
            for (QPushButton *b : d->findChildren<QPushButton *>())
                if (b->text() == QLatin1String("Validate Addresses")) b->click();
            // (Bo has no address: the entry is marked)
            bool marked = false;
            for (int r = 0; r < table->rowCount(); ++r)
                if (table->item(r, 1)->text() == QLatin1String("Bo")) marked = table->item(r, 1)->background().style() != Qt::NoBrush;
            QVERIFY(marked);
        });
        QVERIFY(shown);
    }

    void theSameNameOnTwoSheetsIsListedWithItsSheetAndEachReadsItsOwnCells()
    {
        QTemporaryDir dir;
        const QByteArray ns = "xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"";
        office::PackageWriter w;
        w.addPart(QStringLiteral("/xl/workbook.xml"),
                  "<?xml version=\"1.0\"?><workbook " + ns + "><sheets><sheet name=\"Sheet1\" sheetId=\"1\" r:id=\"rId1\"/><sheet name=\"Sheet2\" sheetId=\"2\" r:id=\"rId2\"/></sheets><definedNames>"
                  "<definedName name=\"Total\" localSheetId=\"0\">Sheet1!$A$1:$A$2</definedName><definedName name=\"Total\" localSheetId=\"1\">Sheet2!$A$1:$A$2</definedName>"
                  "<definedName name=\"Wide\">Sheet2!$A$1:$A$2</definedName></definedNames></workbook>",
                  QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"));
        w.addRelationship(QStringLiteral("/"), kRel + QStringLiteral("officeDocument"), QStringLiteral("/xl/workbook.xml"));
        for (int i = 1; i <= 2; ++i) {
            w.addPart(QStringLiteral("/xl/worksheets/sheet%1.xml").arg(i),
                      "<?xml version=\"1.0\"?><worksheet " + ns + "><sheetData>" + rowOf(1, inl("A1", "H")) + rowOf(2, inl("A2", i == 1 ? "first" : "second")) + "</sheetData></worksheet>",
                      QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"));
            w.addRelationship(QStringLiteral("/xl/workbook.xml"), kRel + QStringLiteral("worksheet"), QStringLiteral("/xl/worksheets/sheet%1.xml").arg(i));
        }
        const QString path = writeFile(dir, "twice.xlsx", w.finish());
        WorkbookParts parts;
        QString error;
        QVERIFY2(listWorkbookParts(path, &parts, &error), qPrintable(error));
        QCOMPARE(parts.names, (QStringList{"Total (Sheet1)", "Total (Sheet2)", "Wide"}));
        QCOMPARE(parts.nameSheets, (QStringList{"Sheet1", "Sheet2", QString()}));
        // Each reads its own cells.
        for (const char *sheetName : {"Sheet1", "Sheet2"}) {
            MergeSource m;
            const SheetPick pick = pickOf(QString::fromLatin1(sheetName), QString(), QStringLiteral("Total"));
            QVERIFY2(loadMergeSource(path, &m, &error, kMostMergeFileBytes, &pick), qPrintable(error));
            QCOMPARE(m.rows, (QVector<QStringList>{{QString::fromLatin1(sheetName) == QLatin1String("Sheet1") ? "first" : "second"}}));
        }
        // The workbook-wide name stays plain.
        MergeSource wide;
        const SheetPick plain = pickOf(QString(), QString(), QStringLiteral("Wide"));
        QVERIFY2(loadMergeSource(path, &wide, &error, kMostMergeFileBytes, &plain), qPrintable(error));
        QCOMPARE(wide.rows, (QVector<QStringList>{{"second"}}));
        QCOMPARE(plain.queryText(), QStringLiteral("`Wide`"));
        // The query of the letter keeps the sheet beside the name, in the form a range has, and reads back.
        const SheetPick second = pickOf(QStringLiteral("Sheet2"), QString(), QStringLiteral("Total"));
        QCOMPARE(second.queryText(), QStringLiteral("`Sheet2$Total`"));
        SheetPick back;
        QVERIFY(SheetPick::fromQueryText(QStringLiteral("SELECT * FROM ") + second.queryText(), &back));
        QCOMPARE(back, second);
        // The box lists each with its sheet, starts on the stored one, and keeps the sheet of the one chosen.
        QWidget parent;
        SheetPick stored = second;
        withDialog([&] { chooseWorkbookSource(&parent, path, &stored); }, QStringLiteral("workbookSourceDialog"), [&](QDialog *d) {
            auto *names = d->findChild<QComboBox *>(QStringLiteral("workbookNames"));
            QCOMPARE(names->itemText(1), QStringLiteral("Total (Sheet2)"));
            QVERIFY(d->findChild<QRadioButton *>(QStringLiteral("workbookNamed"))->isChecked());
            QCOMPARE(names->currentIndex(), 1);
            names->setCurrentIndex(0);
        });
        QCOMPARE(stored, pickOf(QStringLiteral("Sheet1"), QString(), QStringLiteral("Total")));
    }

    void aStoredNameIsFoundByTheWholeNameNotAPartOfOne()
    {
        QTemporaryDir dir;
        // Two tables: Q10, listed first, and Q1.
        auto twoTables = [&](const QByteArray &first, const QByteArray &second, const char *file) {
        const QByteArray ns = "xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"";
        office::PackageWriter w;
        w.addPart(QStringLiteral("/xl/workbook.xml"), "<?xml version=\"1.0\"?><workbook " + ns + "><sheets><sheet name=\"Sheet1\" sheetId=\"1\" r:id=\"rId1\"/></sheets></workbook>",
                  QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"));
        w.addRelationship(QStringLiteral("/"), kRel + QStringLiteral("officeDocument"), QStringLiteral("/xl/workbook.xml"));
        w.addPart(QStringLiteral("/xl/worksheets/sheet1.xml"),
                  "<?xml version=\"1.0\"?><worksheet " + ns + "><sheetData>" + rowOf(1, inl("A1", "H") + inl("C1", "H")) + rowOf(2, inl("A2", "a") + inl("C2", "c")) + "</sheetData><tableParts count=\"2\"><tablePart r:id=\"rId1\"/><tablePart r:id=\"rId2\"/></tableParts></worksheet>",
                  QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"));
        w.addRelationship(QStringLiteral("/xl/workbook.xml"), kRel + QStringLiteral("worksheet"), QStringLiteral("/xl/worksheets/sheet1.xml"));
        for (int i = 0; i < 2; ++i) {
            const QByteArray nm = i == 0 ? first : second;
            w.addPart(QStringLiteral("/xl/tables/table%1.xml").arg(i + 1),
                      "<?xml version=\"1.0\"?><table " + ns + " id=\"" + QByteArray::number(i + 1) + "\" name=\"" + nm + "\" displayName=\"" + nm + "\" ref=\"" + (i == 0 ? "A1:A2" : "C1:C2") + "\"><tableColumns count=\"1\"><tableColumn id=\"1\" name=\"H\"/></tableColumns></table>",
                      QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.table+xml"));
            w.addRelationshipWithId(QStringLiteral("/xl/worksheets/sheet1.xml"), QStringLiteral("rId%1").arg(i + 1), kRel + QStringLiteral("table"), QStringLiteral("/xl/tables/table%1.xml").arg(i + 1), false);
        }
        return writeFile(dir, file, w.finish());
        };
        const QString path = twoTables("Q10", "Q1", "two.xlsx");
        QWidget parent;
        auto start = [&](const QString &stored, const std::function<void(QDialog *)> &check) {
            SheetPick pick = pickOf(QString(), QString(), stored);
            withDialog([&] { chooseWorkbookSource(&parent, path, &pick); }, QStringLiteral("workbookSourceDialog"), check, false);
        };
        WorkbookParts parts;
        QString why;
        QVERIFY(listWorkbookParts(path, &parts, &why));
        QCOMPARE(parts.tables.value(0), QStringLiteral("Q10"));
        start(QStringLiteral("Q1"), [&](QDialog *d) {
            QVERIFY(d->findChild<QRadioButton *>(QStringLiteral("workbookTable"))->isChecked());
            QCOMPARE(d->findChild<QComboBox *>(QStringLiteral("workbookTables"))->currentText(), QStringLiteral("Q1"));
            QVERIFY(!d->findChild<QLabel *>(QStringLiteral("workbookNotFound"))->isVisible());
        });
        start(QStringLiteral("q1"), [&](QDialog *d) { QCOMPARE(d->findChild<QComboBox *>(QStringLiteral("workbookTables"))->currentText(), QStringLiteral("Q1")); });
        // Not in the list: nothing is chosen, and the box says which name was not found.
        start(QStringLiteral("Q"), [&](QDialog *d) {
            QVERIFY(d->findChild<QRadioButton *>(QStringLiteral("workbookWhole"))->isChecked());
            auto *lost = d->findChild<QLabel *>(QStringLiteral("workbookNotFound"));
            QVERIFY(lost->isVisible());
            QCOMPARE(lost->text(), QStringLiteral("Q was chosen before, and is not in this workbook. Choose what to read again."));
        });
    }

    void aWorkbookThatCannotBeReadStopsTheStepWithTheReadersWords()
    {
        QTemporaryDir dir;
        const QString path = writeFile(dir, "broken.xlsx", QByteArray("this is not a workbook at all"));
        QString reader;
        QVector<QStringList> rows;
        QVERIFY(!readSpreadsheetRows(path, &rows, &reader));
        QVERIFY(!reader.isEmpty());
        QWidget parent;
        QString said;
        bool dialogShown = false;
        QTimer poll;
        QObject::connect(&poll, &QTimer::timeout, [&] {
            QWidget *top = QApplication::activeModalWidget();
            if (auto *box = qobject_cast<QMessageBox *>(top)) {
                said = box->text();
                box->accept();
            } else if (top) {
                dialogShown = top->objectName() == QLatin1String("workbookSourceDialog");
                top->close();
            }
        });
        poll.start(20);
        SheetPick pick;
        const bool went = chooseWorkbookSource(&parent, path, &pick);
        poll.stop();
        QVERIFY(!went);
        QVERIFY(!dialogShown);
        QCOMPARE(said, reader);
    }

    void theStepThatChoosesWhatToReadOfAWorkbookShowsTheParts()
    {
        QTemporaryDir dir;
        const QString path = writeFile(dir, "book.xlsx", makeBook());
        QWidget parent;
        auto choose = [&](SheetPick start, const std::function<void(QDialog *)> &fill, SheetPick *chosen, bool accept = true) {
            *chosen = start;
            bool result = false;
            withDialog([&] { result = chooseWorkbookSource(&parent, path, chosen); }, QStringLiteral("workbookSourceDialog"), fill, accept);
            return result;
        };
        SheetPick got;
        // As it opens: the first sheet whole, first row has headers; the sheets, names, and tables of the workbook are in the boxes.
        QVERIFY(choose(SheetPick(), [&](QDialog *d) {
            QCOMPARE(d->findChild<QComboBox *>(QStringLiteral("workbookSheet"))->count(), 2);
            QCOMPARE(d->findChild<QComboBox *>(QStringLiteral("workbookTables"))->itemText(0), QStringLiteral("Contacts"));
            QVERIFY(d->findChild<QComboBox *>(QStringLiteral("workbookNames"))->findText(QStringLiteral("List")) >= 0);
            QVERIFY(d->findChild<QRadioButton *>(QStringLiteral("workbookWhole"))->isChecked());
            QVERIFY(d->findChild<QCheckBox *>(QStringLiteral("workbookHeaders"))->isChecked());
            QCOMPARE(d->findChild<QCheckBox *>(QStringLiteral("workbookHeaders"))->text(), QStringLiteral("First row has column headers"));
        }, &got));
        QVERIFY(got.isDefault());
        // A typed range, with the headers off.
        QVERIFY(choose(SheetPick(), [&](QDialog *d) {
            d->findChild<QRadioButton *>(QStringLiteral("workbookCells"))->setChecked(true);
            d->findChild<QLineEdit *>(QStringLiteral("workbookRange"))->setText(QStringLiteral("d6:b3"));
            d->findChild<QCheckBox *>(QStringLiteral("workbookHeaders"))->setChecked(false);
        }, &got));
        QCOMPARE(got, pickOf(QStringLiteral("Sheet1"), QStringLiteral("B3:D6"), QString(), false));
        // The second sheet whole; a named range; a table.
        QVERIFY(choose(SheetPick(), [&](QDialog *d) { d->findChild<QComboBox *>(QStringLiteral("workbookSheet"))->setCurrentIndex(1); }, &got));
        QCOMPARE(got, pickOf(QStringLiteral("Other"), QString()));
        QVERIFY(choose(SheetPick(), [&](QDialog *d) { d->findChild<QRadioButton *>(QStringLiteral("workbookNamed"))->setChecked(true); d->findChild<QComboBox *>(QStringLiteral("workbookNames"))->setCurrentText(QStringLiteral("List")); }, &got));
        QCOMPARE(got, pickOf(QString(), QString(), QStringLiteral("List")));
        QVERIFY(choose(SheetPick(), [&](QDialog *d) { d->findChild<QRadioButton *>(QStringLiteral("workbookTable"))->setChecked(true); }, &got));
        QCOMPARE(got, pickOf(QString(), QString(), QStringLiteral("Contacts")));
        // It starts with what was chosen before, and Cancel keeps nothing.
        QVERIFY(choose(pickOf(QStringLiteral("Sheet1"), QStringLiteral("C4:D5")), [&](QDialog *d) {
            QVERIFY(d->findChild<QRadioButton *>(QStringLiteral("workbookCells"))->isChecked());
            QCOMPARE(d->findChild<QLineEdit *>(QStringLiteral("workbookRange"))->text(), QStringLiteral("C4:D5"));
        }, &got));
        SheetPick untouched = pickOf(QStringLiteral("Sheet1"), QStringLiteral("C4:D5"));
        QVERIFY(!choose(untouched, [&](QDialog *) {}, &got, false));
        // A range that is not one is not taken (the box says what to type when OK is pressed; accepted from outside, it is refused).
        QVERIFY(!choose(SheetPick(), [&](QDialog *d) {
            d->findChild<QRadioButton *>(QStringLiteral("workbookCells"))->setChecked(true);
            d->findChild<QLineEdit *>(QStringLiteral("workbookRange"))->setText(QStringLiteral("nonsense"));
        }, &got));
    }

};

QTEST_MAIN(MailTests)
#include "tst_write_mail.moc"
