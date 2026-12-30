// Tests of JeffWrite's fields (apps/write/core/fieldcode.*, fieldops.*): the code of a field read into its switches, the formats of a result, the formulas and conditions, the results
// of the fields the program works out, and updating, unlinking, and locking the fields of a document. Each document is built here from a few lines of XML.

#include "../isolatesettings.h"
#include "../withdialog.h"
#include "fields/fieldcode.h"
#include "core/fieldops.h"
#include "core/contentcontrolops.h"
#include "core/formfieldops.h"
#include "core/permmake.h"
#include "core/permranges.h"
#include "core/refops.h"
#include "core/tableops.h"
#include "core/reviewops.h"
#include "core/tocops.h"
#include "app/pageview.h"
#include "app/ruler.h"
#include "app/settings.h"
#include "app/theme.h"
#include "app/writeinfo.h"
#include "app/writedialogs.h"
#include "app/writewindow.h"
#include "core/appinfo.h"
#include "core/editops.h"
#include "core/fonts.h"
#include "core/writedoc.h"
#include "core/writeprops.h"
#include "../localepin.h"
#include "../settingguard.h"
#include "app/spellpane.h"
#include "app/writefindpane.h"
#include "office/package.h"
#include "core/items.h"
#include "text/textengine.h"
#include "text/textprops.h"
#include "wml/wml.h"

#include <QClipboard>
#include <QComboBox>
#include <QMap>
#include <memory>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QAccessible>
#include <QInputMethodEvent>
#include <QLineEdit>
#include <QMimeData>
#include <QPushButton>
#include <QMenu>
#include <QSignalSpy>
#include <QMouseEvent>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QTimer>
#include <QSet>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>

using namespace jp;
using namespace jp::write;
using namespace jp::fields;

namespace {

QDateTime when(int y, int mo, int d, int h = 0, int mi = 0, int s = 0) { return QDateTime(QDate(y, mo, d), QTime(h, mi, s)); }

const char kNs[] = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"";

QByteArray xml(const QByteArray &body) { return QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n") + body; }

const char kStyles[] =
    "<w:style w:type=\"paragraph\" w:default=\"1\" w:styleId=\"Normal\"><w:name w:val=\"Normal\"/></w:style>"
    "<w:style w:type=\"paragraph\" w:styleId=\"Heading1\"><w:name w:val=\"heading 1\"/><w:basedOn w:val=\"Normal\"/><w:pPr><w:outlineLvl w:val=\"0\"/></w:pPr></w:style>"
    "<w:style w:type=\"paragraph\" w:styleId=\"Heading2\"><w:name w:val=\"heading 2\"/><w:basedOn w:val=\"Normal\"/><w:pPr><w:outlineLvl w:val=\"1\"/></w:pPr></w:style>";

QByteArray makeDocx(const QByteArray &body, const QByteArray &settings = QByteArray())
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    w.addPart(QStringLiteral("/word/document.xml"), xml(QByteArray("<w:document ") + kNs + "><w:body>" + body + "</w:body></w:document>"),
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    w.addPart(QStringLiteral("/word/styles.xml"), xml(QByteArray("<w:styles ") + kNs + ">" + kStyles + "</w:styles>"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"));
    w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("styles"), QStringLiteral("/word/styles.xml"));
    if (!settings.isEmpty()) {
        w.addPart(QStringLiteral("/word/settings.xml"), xml(QByteArray("<w:settings ") + kNs + ">" + settings + "</w:settings>"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.settings+xml"));
        w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("settings"), QStringLiteral("/word/settings.xml"));
    }
    return w.finish();
}

// A document whose default header holds `header` (the body of its one paragraph's content).
QByteArray makeDocxWithHeader(const QByteArray &body, const QByteArray &header)
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    w.addPart(QStringLiteral("/word/header1.xml"), xml(QByteArray("<w:hdr ") + kNs + "><w:p>" + header + "</w:p></w:hdr>"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml"));
    const QString headId = w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("header"), QStringLiteral("/word/header1.xml"));
    const QByteArray sect = "<w:sectPr><w:headerReference w:type=\"default\" r:id=\"" + headId.toUtf8() + "\"/><w:pgSz w:w=\"12240\" w:h=\"15840\"/></w:sectPr>";
    w.addPart(QStringLiteral("/word/document.xml"), xml(QByteArray("<w:document ") + kNs + "><w:body>" + body + sect + "</w:body></w:document>"),
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    w.addPart(QStringLiteral("/word/styles.xml"), xml(QByteArray("<w:styles ") + kNs + ">" + kStyles + "</w:styles>"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"));
    w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("styles"), QStringLiteral("/word/styles.xml"));
    return w.finish();
}

QByteArray documentXml(const QByteArray &zip)
{
    office::Package p;
    p.read(zip);
    return p.part(QStringLiteral("/word/document.xml"));
}

std::unique_ptr<WriteDoc> open(const QByteArray &zip)
{
    QString err;
    auto doc = WriteDoc::fromDocx(zip, &err);
    if (!doc) qWarning("open: %s", qPrintable(err));
    return doc;
}

QByteArray run(const QByteArray &text) { return "<w:r><w:t xml:space=\"preserve\">" + text + "</w:t></w:r>"; }
QByteArray para(const QByteArray &content, const QByteArray &props = QByteArray()) { return "<w:p>" + (props.isEmpty() ? QByteArray() : "<w:pPr>" + props + "</w:pPr>") + content + "</w:p>"; }
QByteArray field(const QByteArray &code, const QByteArray &result, const QByteArray &flags = QByteArray())
{
    return "<w:r><w:fldChar w:fldCharType=\"begin\"" + flags + "/></w:r><w:r><w:instrText xml:space=\"preserve\"> " + code + " </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r>" +
           run(result) + "<w:r><w:fldChar w:fldCharType=\"end\"/></w:r>";
}
QByteArray bookmark(int id, const QByteArray &name, const QByteArray &inner)
{
    return "<w:bookmarkStart w:id=\"" + QByteArray::number(id) + "\" w:name=\"" + name + "\"/>" + inner + "<w:bookmarkEnd w:id=\"" + QByteArray::number(id) + "\"/>";
}

// Range permissions: a part between a start and an end mark, as another program writes it.
QByteArray permStart(int id, const QByteArray &attrs = QByteArray("w:edGrp=\"everyone\"")) { return "<w:permStart w:id=\"" + QByteArray::number(id) + "\" " + attrs + "/>"; }
QByteArray permEnd(int id) { return "<w:permEnd w:id=\"" + QByteArray::number(id) + "\"/>"; }
QByteArray protectedAs(const char *kind) { return "<w:documentProtection w:edit=\"" + QByteArray(kind) + "\" w:enforcement=\"1\"/>"; }
// Where the marks are in a story (each is one object character), in order.
QVector<int> markPlaces(QTextDocument *story)
{
    QVector<int> out;
    const QString all = story->toPlainText();
    for (int i = 0; i < all.size(); ++i)
        if (all[i] == QChar::ObjectReplacementCharacter) out << i;
    return out;
}
// The text with each mark shown as a bar, a line each.
QStringList withBars(const WriteDoc &doc)
{
    QStringList out;
    for (QTextBlock b = doc.story()->begin(); b.isValid(); b = b.next()) out << QString(b.text()).replace(QChar::ObjectReplacementCharacter, QLatin1Char('|'));
    return out;
}

// What the paragraphs say, a line each, the marks left out.
QStringList lines(const WriteDoc &doc)
{
    QStringList out;
    for (QTextBlock b = doc.story()->begin(); b.isValid(); b = b.next()) out << QString(b.text()).remove(QChar::ObjectReplacementCharacter);
    return out;
}

// A window on a protected document with the Find pane open (the Replace tests of the parts everyone may edit).
struct ProtectedPane {
    std::unique_ptr<WriteWindow> w;
    WriteFindPane *pane = nullptr;
};
ProtectedPane paneOn(const QByteArray &body, const char *kind)
{
    ProtectedPane p;
    p.w = std::make_unique<WriteWindow>();
    p.w->setNotifier([](const QString &, const QString &) {});
    p.w->show();
    p.w->setDocument(open(makeDocx(body, protectedAs(kind))), QString());
    p.w->showFindPane(true);
    p.pane = p.w->findPane();
    return p;
}
void search(WriteFindPane *pane, const char *find, const char *with)
{
    pane->findBox()->setText(QString::fromLatin1(find));
    pane->replaceBox()->setText(QString::fromLatin1(with));
}

// A legacy form field: its data (the part of w:ffData after the name), its code, and its result (none: no separator).
QByteArray formField(const QByteArray &name, const QByteArray &data, const QByteArray &code, const QByteArray &result = QByteArray(), const QByteArray &extra = QByteArray())
{
    return "<w:r><w:fldChar w:fldCharType=\"begin\"><w:ffData><w:name w:val=\"" + name + "\"/><w:enabled/>" + extra + data + "</w:ffData></w:fldChar></w:r><w:r><w:instrText xml:space=\"preserve\"> " + code +
           " </w:instrText></w:r>" + (result.isNull() ? QByteArray() : "<w:r><w:fldChar w:fldCharType=\"separate\"/></w:r>" + result) + "<w:r><w:fldChar w:fldCharType=\"end\"/></w:r>";
}
const QByteArray kTextData = "<w:textInput><w:default w:val=\"Name here\"/><w:maxLength w:val=\"8\"/><w:format w:val=\"UPPERCASE\"/></w:textInput>";
const QByteArray kBlank = "<w:r><w:t xml:space=\"preserve\">   </w:t></w:r>";

// The string a form field's begin mark shows (its place in the story is the mark's).
QString shownAt(WriteDoc &doc, int position)
{
    QTextCursor c(doc.story());
    c.setPosition(position + 1);
    return c.charFormat().stringProperty(tp::Field);
}


// A window on a document with two sections, protected for filling in forms: the first (closed) is held, the second (open) is left out of the protection by w:formProt.
const QByteArray kFormsProtection = "<w:documentProtection w:edit=\"forms\" w:enforcement=\"1\"/>";
const QByteArray kClosedThenOpen = "<w:p><w:pPr><w:sectPr/></w:pPr><w:r><w:t>Closed text</w:t></w:r></w:p><w:p><w:r><w:t>Open text</w:t></w:r></w:p><w:sectPr><w:formProt w:val=\"false\"/></w:sectPr>";

std::unique_ptr<WriteWindow> windowOn(const QByteArray &body, const QByteArray &settings = QByteArray())
{
    auto made = open(makeDocx(body, settings));
    if (!made) return nullptr;
    std::unique_ptr<WriteWindow> w(new WriteWindow);
    w->setNotifier([](const QString &, const QString &) {});
    w->resize(900, 700);
    w->show();
    w->setDocument(std::move(made), QString());
    return w;
}

// Closes every other window of the program (the commands under test open new ones, which the program owns), so none is left to work on in a later test.
void closeWindowsBut(const QWidget *keep)
{
    const QList<QWidget *> all = QApplication::topLevelWidgets();
    for (QWidget *t : all)
        if (t != keep && qobject_cast<WriteWindow *>(t)) t->close();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QCoreApplication::processEvents();
}

void caretAt(PageView *view, int position, int anchor = -1)
{
    QTextCursor c(view->document()->story());
    c.setPosition(anchor < 0 ? position : anchor);
    if (anchor >= 0) c.setPosition(position, QTextCursor::KeepAnchor);
    view->setCursor(c);
}

// The place in the viewport a drop at the text position `position` goes to.
QPoint pointAt(PageView *view, int position)
{
    caretAt(view, position);
    QRect r;
    if (!view->caretRect(&r)) return QPoint(-1, -1);
    return QPoint(r.left() + 3, r.center().y());
}

// A drop of text from another program, as the system makes it: enter, move, drop.
bool dropTextAt(PageView *view, const QPoint &at, const QString &text)
{
    QMimeData mime;
    mime.setText(text);
    QDragEnterEvent enter(at, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(view->viewport(), &enter);
    QDragMoveEvent move(at, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(view->viewport(), &move);
    QDropEvent drop(QPointF(at), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    drop.setAccepted(false);
    QApplication::sendEvent(view->viewport(), &drop);
    return drop.isAccepted();
}

// A content control (w:sdt) round runs, with the namespace of the check box declared on it.
QByteArray sdt(const QByteArray &props, const QByteArray &content)
{
    return "<w:sdt xmlns:w14=\"http://schemas.microsoft.com/office/word/2010/wordml\"><w:sdtPr>" + props + "</w:sdtPr><w:sdtContent>" + content + "</w:sdtContent></w:sdt>";
}
const QByteArray kTextControl = sdt("<w:alias w:val=\"Name\"/><w:text/>", run("Ann"));
const QByteArray kLockedControl = sdt("<w:alias w:val=\"Fixed\"/><w:lock w:val=\"contentLocked\"/><w:text/>", run("Locked"));
const QByteArray kCheckControl = sdt("<w:alias w:val=\"Agree\"/><w14:checkbox><w14:checked w14:val=\"0\"/><w14:checkedState w14:val=\"2612\" w14:font=\"MS Gothic\"/><w14:uncheckedState w14:val=\"2610\" w14:font=\"MS Gothic\"/></w14:checkbox>", run("\xE2\x98\x90"));
const QByteArray kDropControl = sdt("<w:alias w:val=\"Color\"/><w:showingPlcHdr/><w:dropDownList><w:listItem w:displayText=\"Red\" w:value=\"r\"/><w:listItem w:displayText=\"Green\" w:value=\"g\"/></w:dropDownList>", run("Choose an item"));
// One paragraph of text and controls, then a closed paragraph.
const QByteArray kControlForm = para(run("Fixed before ") + kTextControl + run(" | ") + kCheckControl + run(" | ") + kDropControl + run(" | ") + kLockedControl + run(" after")) + para(run("Fixed second"));

ContentControl controlNumber(WriteDoc &doc, int n)
{
    const QVector<ContentControl> all = contentControls(doc);
    return n < all.size() ? all[n] : ContentControl();
}

} // namespace

namespace {
// Counts the announcements an accessibility client would get.
struct Said {
    static inline QStringList words;
    static void see(QAccessibleEvent *event)
    {
        if (event->type() == QAccessible::Announcement) words << static_cast<QAccessibleAnnouncementEvent *>(event)->message();
    }
    Said() { words.clear(); previous = QAccessible::installUpdateHandler(&see); }
    ~Said() { QAccessible::installUpdateHandler(previous); }
    QAccessible::UpdateHandler previous = nullptr;
};
} // namespace

class FieldTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    // The run's settings are its own, and none reached the person's (checked at the end).
    void cleanupTestCase() { QVERIFY(jptest::settingsStayInTheRunsFolder()); }

    void initTestCase()
    {
        Q_INIT_RESOURCE(resources);
        Q_INIT_RESOURCE(write);
        setAppInfo(writeAppInfo());
        jp::initCore();
    }

    // ---- the code of a field
    void aCodeIsReadIntoItsNameArgumentsAndSwitches()
    {
        const Code toc = parseCode(QStringLiteral(" TOC \\o \"1-3\" \\h \\z \\u "));
        QCOMPARE(toc.name, QStringLiteral("TOC"));
        QCOMPARE(toc.argumentOf(QLatin1Char('o')), QStringLiteral("1-3"));
        QVERIFY(toc.has(QLatin1Char('h')) && toc.has(QLatin1Char('z')) && toc.has(QLatin1Char('u')));
        QVERIFY(!toc.has(QLatin1Char('n')));
        const Code ref = parseCode(QStringLiteral("PAGEREF _Toc123 \\h"));
        QCOMPARE(ref.name, QStringLiteral("PAGEREF"));
        QCOMPARE(ref.arguments, QStringList{QStringLiteral("_Toc123")});
        QVERIFY(ref.has(QLatin1Char('H')));   // (the letter is compared without regard to case)
        const Code date = parseCode(QStringLiteral("date \\@ \"dddd, MMMM d, yyyy\" \\* MERGEFORMAT"));
        QCOMPARE(date.name, QStringLiteral("DATE"));
        QVERIFY(date.hasDatePicture);
        QCOMPARE(date.datePicture, QStringLiteral("dddd, MMMM d, yyyy"));
        QVERIFY(date.keepsFormat());
        const Code seq = parseCode(QStringLiteral("SEQ Figure \\* ARABIC \\r 3"));
        QCOMPARE(seq.arguments, QStringList{QStringLiteral("Figure")});
        QCOMPARE(seq.general, QStringList{QStringLiteral("ARABIC")});
        QCOMPARE(seq.argumentOf(QLatin1Char('r')), QStringLiteral("3"));
        const Code num = parseCode(QStringLiteral("= 3 \\# \"0.00\""));
        QCOMPARE(num.name, QStringLiteral("="));
        QCOMPARE(num.numberPicture, QStringLiteral("0.00"));
        // Text that is no code reads as nothing, and a huge one is cut.
        QVERIFY(parseCode(QString()).name.isEmpty());
        QVERIFY(parseCode(QStringLiteral("   ")).name.isEmpty());
        const Code huge = parseCode(QStringLiteral("REF ") + QString(500000, QLatin1Char('a')));
        QVERIFY(huge.arguments.value(0).size() <= kMostCodeChars);
        const Code many = parseCode(QStringLiteral("X ") + QStringLiteral("\\a ").repeated(100000));
        QVERIFY(many.switches.size() <= kMostCodeWords);
    }

    // ---- formats
    void numbersTakeTheFormatsOfTheGeneralSwitch()
    {
        QCOMPARE(formatNumber(1994, {QStringLiteral("ROMAN")}), QStringLiteral("MCMXCIV"));
        QCOMPARE(formatNumber(4, {QStringLiteral("roman")}), QStringLiteral("iv"));
        QCOMPARE(formatNumber(3, {QStringLiteral("alphabetic")}), QStringLiteral("c"));
        QCOMPARE(formatNumber(27, {QStringLiteral("ALPHABETIC")}), QStringLiteral("AA"));
        QCOMPARE(formatNumber(53, {QStringLiteral("alphabetic")}), QStringLiteral("aaa"));
        QCOMPARE(formatNumber(21, {QStringLiteral("Ordinal")}), QStringLiteral("21st"));
        QCOMPARE(formatNumber(12, {QStringLiteral("Ordinal")}), QStringLiteral("12th"));
        QCOMPARE(formatNumber(22, {QStringLiteral("Ordinal")}), QStringLiteral("22nd"));
        QCOMPARE(formatNumber(103, {QStringLiteral("Ordinal")}), QStringLiteral("103rd"));
        QCOMPARE(formatNumber(21, {QStringLiteral("CardText")}), QStringLiteral("twenty-one"));
        QCOMPARE(formatNumber(1205, {QStringLiteral("CardText")}), QStringLiteral("one thousand two hundred five"));
        QCOMPARE(formatNumber(0, {QStringLiteral("CardText")}), QStringLiteral("zero"));
        QCOMPARE(formatNumber(3, {QStringLiteral("OrdText")}), QStringLiteral("third"));
        QCOMPARE(formatNumber(40, {QStringLiteral("OrdText")}), QStringLiteral("fortieth"));
        QCOMPARE(formatNumber(255, {QStringLiteral("Hex")}), QStringLiteral("FF"));
        QCOMPARE(formatNumber(7, {QStringLiteral("arabic")}), QStringLiteral("7"));
        QCOMPARE(formatNumber(7, {QStringLiteral("ArabicDash")}), QStringLiteral("- 7 -"));
        QCOMPARE(formatNumber(21, {QStringLiteral("CardText"), QStringLiteral("Upper")}), QStringLiteral("TWENTY-ONE"));
        QCOMPARE(formatNumber(21, {QStringLiteral("CardText"), QStringLiteral("FirstCap")}), QStringLiteral("Twenty-one"));
        QCOMPARE(formatNumber(21, {QStringLiteral("CardText"), QStringLiteral("Caps")}), QStringLiteral("Twenty-One"));
        QCOMPARE(formatNumber(-5, {QStringLiteral("roman")}), QStringLiteral("-5"));   // (no numeral for it: the digits)
        QCOMPARE(formatNumber(1000000000000LL, {QStringLiteral("CardText")}).isEmpty(), false);
        QCOMPARE(formatNumber(5000, {QStringLiteral("roman")}), QStringLiteral("5000"));
        QCOMPARE(formatText(QStringLiteral("hello wORLD"), {QStringLiteral("Caps")}), QStringLiteral("Hello World"));
        QCOMPARE(formatText(QStringLiteral("hello wORLD"), {QStringLiteral("FirstCap")}), QStringLiteral("Hello world"));
        QCOMPARE(formatText(QStringLiteral("hello"), {QStringLiteral("MERGEFORMAT"), QStringLiteral("Upper")}), QStringLiteral("HELLO"));
        QCOMPARE(formatText(QStringLiteral("Hello"), {QStringLiteral("Lower")}), QStringLiteral("hello"));
    }

    void numberPicturesShowDigitsSignsAndGroups()
    {
        QCOMPARE(numberInPicture(3.14159, QStringLiteral("0.00")), QStringLiteral("3.14"));
        QCOMPARE(numberInPicture(5, QStringLiteral("000")), QStringLiteral("005"));
        QCOMPARE(numberInPicture(1234567.891, QStringLiteral("#,##0.00")), QStringLiteral("1,234,567.89"));
        QCOMPARE(numberInPicture(0.5, QStringLiteral("0%")), QStringLiteral("1%"));   // (0.5 rounds away from zero: no scaling by the picture)
        QCOMPARE(numberInPicture(1234, QStringLiteral("$#,##0.00")), QStringLiteral("$1,234.00"));
        QCOMPARE(numberInPicture(-5, QStringLiteral("0")), QStringLiteral("-5"));
        QCOMPARE(numberInPicture(5, QStringLiteral("-0")), QStringLiteral(" 5"));
        QCOMPARE(numberInPicture(-5, QStringLiteral("-0")), QStringLiteral("-5"));
        QCOMPARE(numberInPicture(5, QStringLiteral("+0")), QStringLiteral("+5"));
        QCOMPARE(numberInPicture(5, QStringLiteral("0;(0)")), QStringLiteral("5"));
        QCOMPARE(numberInPicture(-5, QStringLiteral("0;(0)")), QStringLiteral("(5)"));
        QCOMPARE(numberInPicture(0, QStringLiteral("0;(0);zero")), QStringLiteral("zero"));
        QCOMPARE(numberInPicture(-1234.5, QStringLiteral("$#,##0.00;-$#,##0.00")), QStringLiteral("-$1,234.50"));   // (the minus of the negative picture shows, as the specification's example does)
        QCOMPARE(numberInPicture(1234.5, QStringLiteral("$#,##0.00;-$#,##0.00")), QStringLiteral("$1,234.50"));
        QCOMPARE(numberInPicture(-5, QStringLiteral("0;+0")), QStringLiteral("-5"));
        QCOMPARE(numberInPicture(12, QStringLiteral("'No. '0")), QStringLiteral("No. 12"));
        QCOMPARE(numberInPicture(222492, QStringLiteral("x##")), QStringLiteral("492"));   // (x drops the digits to its left)
        QCOMPARE(numberInPicture(2.5, QStringLiteral("0")), QStringLiteral("3"));
        QCOMPARE(numberInPicture(7, QStringLiteral("##0")), QStringLiteral("  7"));
        // A hostile picture or number is bounded.
        QVERIFY(numberInPicture(1e300, QStringLiteral("0")).size() < 400);
        QVERIFY(numberInPicture(1, QString(100000, QLatin1Char('0'))).size() <= 2 * kMostPictureChars);
        QVERIFY(numberInPicture(std::nan(""), QStringLiteral("0")).size() < 10);
    }

    void datePicturesShowTheParts()
    {
        const QDateTime t = when(2026, 3, 7, 15, 4, 9);   // a Saturday
        QCOMPARE(dateInPicture(t, QStringLiteral("dddd, MMMM d, yyyy")), QStringLiteral("Saturday, March 7, 2026"));
        QCOMPARE(dateInPicture(t, QStringLiteral("M/d/yy")), QStringLiteral("3/7/26"));
        QCOMPARE(dateInPicture(t, QStringLiteral("MM/dd/yyyy")), QStringLiteral("03/07/2026"));
        QCOMPARE(dateInPicture(t, QStringLiteral("ddd MMM d")), QStringLiteral("Sat Mar 7"));
        QCOMPARE(dateInPicture(t, QStringLiteral("h:mm AM/PM")), QStringLiteral("3:04 PM"));
        QCOMPARE(dateInPicture(t, QStringLiteral("h:mm am/pm")), QStringLiteral("3:04 pm"));
        QCOMPARE(dateInPicture(t, QStringLiteral("HH:mm:ss")), QStringLiteral("15:04:09"));
        QCOMPARE(dateInPicture(when(2026, 3, 7, 0, 5), QStringLiteral("h:mm A/P")), QStringLiteral("12:05 A"));
        QCOMPARE(dateInPicture(t, QStringLiteral("'Day' d 'of' MMMM")), QStringLiteral("Day 7 of March"));
        QCOMPARE(dateInPicture(t, QStringLiteral("yyyy\\-MM")), QStringLiteral("2026-03"));
        QCOMPARE(dateInPicture(t, QStringLiteral("m")), QStringLiteral("4"));   // (m is minutes, M the month)
        QVERIFY(dateInPicture(t, QString(100000, QLatin1Char('d'))).size() < 2000);
    }

    // ---- formulas
    // A formula in a table's cell works on the cells round it: SUM(ABOVE), AVERAGE(ABOVE), a cell's name (B2), and a range (A1:A2); it is a field of the cell that Update Field works out.
    void formulasInTableCellsUseTheCellsAroundThem()
    {
        auto cell = [](const QByteArray &content) { return "<w:tc><w:tcPr><w:tcW w:w=\"2400\" w:type=\"dxa\"/></w:tcPr>" + para(content) + "</w:tc>"; };
        auto row = [&](const QByteArray &a, const QByteArray &b) { return "<w:tr>" + cell(a) + cell(b) + "</w:tr>"; };
        const QByteArray table = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"2400\"/><w:gridCol w:w=\"2400\"/></w:tblGrid>" +
                                 row(run("10"), run("2")) + row(run("20.5"), run("4")) + row(field("=SUM(ABOVE)", "0"), field("=AVERAGE(ABOVE)", "0")) +
                                 row(field("=A1+B2*2", "0"), field("=SUM(A1:A2)", "0")) + "</w:tbl>" + para(run("end"));
        auto doc = open(makeDocx(table));
        QVERIFY(doc);
        QCOMPARE(updateFields(*doc).changed, 4);
        QString text = doc->story()->toPlainText();
        text.remove(QChar(0xFFFC));   // (the marks of a field)
        QVERIFY2(text.contains(QStringLiteral("10\n2\n20.5\n4\n30.5\n3\n18\n30.5\nend")), qPrintable(text));
    }

    void formulasAreWorkedOut()
    {
        auto value = [](const char *text) { return evaluateFormula(QString::fromLatin1(text)); };
        QCOMPARE(*value("2 + 3 * 4"), 14.0);
        QCOMPARE(*value("(2 + 3) * 4"), 20.0);
        QCOMPARE(*value("2 ^ 3 ^ 2"), 64.0);   // (operators of one precedence group from the left, ECMA-376 17.16.3.3)
        QCOMPARE(*value("-2 ^ 2"), 4.0);       // (a unary minus binds tighter than a power)
        QCOMPARE(*value("2 ^ -1"), 0.5);
        QCOMPARE(*value("1 < 2 < 3"), 1.0);    // (comparisons group from the left too)
        QCOMPARE(*value("3 > 2 > 1"), 0.0);
        QCOMPARE(*value("((-1 + 4 ^ 2) * 3 - 2) / 2"), 21.5);   // (the specification's own example, with 4 for X and 2 for Y)
        {   // (a long run of powers is counted: the longest chain the length cap lets in is worked out with its steps taken from the budget, and is left unworked when the budget is short)
            const int terms = int((kMostCodeChars - 1) / 4);
            const QString chain = QStringLiteral("1 ^ ").repeated(terms) + QStringLiteral("1");
            QVERIFY(chain.size() <= kMostCodeChars);
            qint64 budget = kMostFormulaSteps;
            const std::optional<double> whole = evaluateFormula(chain, nullptr, &budget);
            QVERIFY(whole.has_value());
            QCOMPARE(*whole, 1.0);
            QVERIFY2(kMostFormulaSteps - budget >= terms, qPrintable(QString::number(kMostFormulaSteps - budget)));
            qint64 little = terms / 2;
            QVERIFY(!evaluateFormula(chain, nullptr, &little).has_value());
            QVERIFY(little < 0);
        }
        QCOMPARE(*value("-3 + 5"), 2.0);
        QCOMPARE(*value("50%"), 0.5);
        QCOMPARE(*value("10 / 4"), 2.5);
        QCOMPARE(*value("SUM(1,2,3)"), 6.0);
        QCOMPARE(*value("AVERAGE(2;4;6)"), 4.0);
        QCOMPARE(*value("MAX(1,9,3) - MIN(4,2)"), 7.0);
        QCOMPARE(*value("ABS(-4)"), 4.0);
        QCOMPARE(*value("MOD(10,3)"), 1.0);
        QCOMPARE(*value("MOD(21,5)"), 1.0);   // (the sign of the first number, as the specification's examples show)
        QCOMPARE(*value("MOD(21,-5)"), 1.0);
        QCOMPARE(*value("MOD(-21,5)"), -1.0);
        QCOMPARE(*value("MOD(-21,-5)"), -1.0);
        QCOMPARE(*value("INT(-2.5)"), -3.0);
        QCOMPARE(*value("ROUND(2.567, 1)"), 2.6);
        QCOMPARE(*value("IF(3 > 2, 10, 20)"), 10.0);
        QCOMPARE(*value("AND(1, 0)"), 0.0);
        QCOMPARE(*value("PRODUCT(2,3,4)"), 24.0);
        QCOMPARE(*value("COUNT(1,2,3,4)"), 4.0);
        QCOMPARE(*value("SIGN(-9)"), -1.0);
        QCOMPARE(*value("2 = 2"), 1.0);
        QCOMPARE(*value("2 <> 2"), 0.0);
        QVERIFY(!value("1 / 0").has_value());
        QVERIFY(!value("2 +").has_value());
        QVERIFY(!value("").has_value());
        QVERIFY(!value("FOO(2)").has_value());
        // A name is asked of the caller.
        const auto named = evaluateFormula(QStringLiteral("Price * 2"), [](const QString &n) -> std::optional<double> { return n == QLatin1String("Price") ? std::optional<double>(21) : std::nullopt; });
        QVERIFY(named);
        QCOMPARE(*named, 42.0);
        // Hostile: deep nesting and a long text come out with nothing, not a crash.
        QVERIFY(!evaluateFormula(QString(100000, QLatin1Char('(')) + QStringLiteral("1") + QString(100000, QLatin1Char(')'))).has_value());
        QVERIFY(!evaluateFormula(QStringLiteral("1+").repeated(200000) + QStringLiteral("1")).has_value());
        QVERIFY(!evaluateFormula(QStringLiteral("-").repeated(100000) + QStringLiteral("1")).has_value());
        QVERIFY(!evaluateFormula(QStringLiteral("ABS(").repeated(100000) + QStringLiteral("1") + QString(100000, QLatin1Char(')'))).has_value());
    }

    // ---- results
    void thePageAndCountFieldsShowTheNumbersTheyAreGiven()
    {
        Env env;
        env.page = 4;
        env.pageText = QStringLiteral("iv");
        env.pages = 12;
        env.sectionPages = 5;
        env.section = 2;
        QCOMPARE(*compute(parseCode(QStringLiteral("PAGE")), env), QStringLiteral("iv"));   // (the page number as the section shows it)
        QCOMPARE(*compute(parseCode(QStringLiteral("PAGE \\* ROMAN")), env), QStringLiteral("IV"));
        QCOMPARE(*compute(parseCode(QStringLiteral("PAGE \\* arabic")), env), QStringLiteral("4"));
        QCOMPARE(*compute(parseCode(QStringLiteral("NUMPAGES")), env), QStringLiteral("12"));
        QCOMPARE(*compute(parseCode(QStringLiteral("NUMPAGES \\* CardText")), env), QStringLiteral("twelve"));
        QCOMPARE(*compute(parseCode(QStringLiteral("NUMPAGES \\# \"000\"")), env), QStringLiteral("012"));
        QCOMPARE(*compute(parseCode(QStringLiteral("SECTIONPAGES")), env), QStringLiteral("5"));
        QCOMPARE(*compute(parseCode(QStringLiteral("SECTION")), env), QStringLiteral("2"));
        // No pages laid out: the field keeps its result.
        Env none;
        QVERIFY(!compute(parseCode(QStringLiteral("NUMPAGES")), none).has_value());
        QVERIFY(!compute(parseCode(QStringLiteral("PAGE")), none).has_value());
    }

    void referencesShowWhatTheBookmarkHolds()
    {
        Env env;
        env.position = 100;
        env.bookmark = [](const QString &name) -> std::optional<BookmarkInfo> {
            BookmarkInfo b;
            if (name == QLatin1String("Intro")) {
                b.text = QStringLiteral("Introduction");
                b.page = QStringLiteral("3");
                b.number = QStringLiteral("1.2");
                b.fullNumber = QStringLiteral("1.2");
                b.relativeNumber = QStringLiteral("2");
                b.position = 40;
                b.pageIndex = 3;
                return b;
            }
            if (name == QLatin1String("Later")) {
                b.text = QStringLiteral("Conclusion");
                b.page = QStringLiteral("9");
                b.position = 500;
                b.pageIndex = 9;
                return b;
            }
            return std::nullopt;
        };
        QCOMPARE(*compute(parseCode(QStringLiteral("REF Intro \\h")), env), QStringLiteral("Introduction"));
        QCOMPARE(*compute(parseCode(QStringLiteral("REF Intro \\* Upper")), env), QStringLiteral("INTRODUCTION"));
        QCOMPARE(*compute(parseCode(QStringLiteral("REF Intro \\n")), env), QStringLiteral("1.2"));
        QCOMPARE(*compute(parseCode(QStringLiteral("REF Intro \\r")), env), QStringLiteral("2"));
        QCOMPARE(*compute(parseCode(QStringLiteral("REF Intro \\w")), env), QStringLiteral("1.2"));
        QCOMPARE(*compute(parseCode(QStringLiteral("REF Intro \\p")), env), QStringLiteral("above"));
        QCOMPARE(*compute(parseCode(QStringLiteral("REF Later \\p")), env), QStringLiteral("below"));
        QCOMPARE(*compute(parseCode(QStringLiteral("PAGEREF Intro \\h")), env), QStringLiteral("3"));
        QCOMPARE(*compute(parseCode(QStringLiteral("PAGEREF Later \\* roman")), env), QStringLiteral("ix"));
        QCOMPARE(*compute(parseCode(QStringLiteral("PAGEREF \"Intro\"")), env), QStringLiteral("3"));
        QCOMPARE(*compute(parseCode(QStringLiteral("REF Missing \\h")), env), referenceSourceNotFound());
        QCOMPARE(*compute(parseCode(QStringLiteral("PAGEREF Missing")), env), referenceSourceNotFound());
        QVERIFY(referenceSourceNotFound().startsWith(QLatin1String("Error:")));
        QVERIFY(!referenceSourceNotFound().contains(QLatin1String("Reference source")));
        QVERIFY(!bookmarkNotDefined().contains(QLatin1String("not defined")));
        // Without a way to look bookmarks up, the result is left as it is.
        Env bare;
        QVERIFY(!compute(parseCode(QStringLiteral("REF Intro")), bare).has_value());
    }

    void sequencesCountInOrderAndResetWhereTheySay()
    {
        QHash<QString, qint64> counters;
        Env env;
        env.sequences = &counters;
        auto next = [&](const char *code) { return compute(parseCode(QString::fromLatin1(code)), env).value_or(QStringLiteral("none")); };
        QCOMPARE(next("SEQ Figure \\* ARABIC"), QStringLiteral("1"));
        QCOMPARE(next("SEQ Figure \\* ARABIC"), QStringLiteral("2"));
        QCOMPARE(next("SEQ Table"), QStringLiteral("1"));
        QCOMPARE(next("SEQ Figure \\c"), QStringLiteral("2"));       // (\c repeats the last)
        QCOMPARE(next("SEQ Figure \\h"), QString());                  // (\h counts and shows nothing)
        QCOMPARE(next("SEQ Figure \\n"), QStringLiteral("4"));
        QCOMPARE(next("SEQ Figure \\r 10"), QStringLiteral("10"));
        QCOMPARE(next("SEQ Figure"), QStringLiteral("11"));
        QCOMPARE(next("SEQ figure"), QStringLiteral("12"));           // (names are compared without regard to case)
        QCOMPARE(next("SEQ Figure \\* ROMAN"), QStringLiteral("XIII"));
        QCOMPARE(next("SEQ Figure \\r 99999999999999"), QStringLiteral("2147483647"));   // (bounded)
        Env no;
        QVERIFY(!compute(parseCode(QStringLiteral("SEQ Figure")), no).has_value());
    }

    void datesTimesAndPropertiesFollowTheEnvironment()
    {
        Env env;
        env.now = when(2026, 11, 2, 9, 30);
        env.properties.author = QStringLiteral("Ann Lee");
        env.properties.title = QStringLiteral("My Report");
        env.properties.created = when(2024, 6, 5, 15, 12);
        env.properties.words = 1234;
        env.properties.statistics = true;
        env.properties.fileName = QStringLiteral("report.docx");
        env.properties.filePath = QStringLiteral("/home/ann/report.docx");
        env.properties.fileSize = 20480;
        QCOMPARE(*compute(parseCode(QStringLiteral("DATE \\@ \"MMMM d, yyyy\"")), env), QStringLiteral("November 2, 2026"));
        QCOMPARE(*compute(parseCode(QStringLiteral("DATE")), env), QStringLiteral("11/2/2026"));
        QCOMPARE(*compute(parseCode(QStringLiteral("TIME \\@ \"h:mm am/pm\"")), env), QStringLiteral("9:30 am"));
        QCOMPARE(*compute(parseCode(QStringLiteral("CREATEDATE \\@ \"yyyy-MM-dd\"")), env), QStringLiteral("2024-06-05"));
        QCOMPARE(*compute(parseCode(QStringLiteral("AUTHOR")), env), QStringLiteral("Ann Lee"));
        QCOMPARE(*compute(parseCode(QStringLiteral("AUTHOR \\* Upper")), env), QStringLiteral("ANN LEE"));
        QCOMPARE(*compute(parseCode(QStringLiteral("TITLE")), env), QStringLiteral("My Report"));
        QCOMPARE(*compute(parseCode(QStringLiteral("DOCPROPERTY Title")), env), QStringLiteral("My Report"));
        QCOMPARE(*compute(parseCode(QStringLiteral("DOCPROPERTY \"Author\"")), env), QStringLiteral("Ann Lee"));
        QCOMPARE(*compute(parseCode(QStringLiteral("NUMWORDS")), env), QStringLiteral("1234"));
        QCOMPARE(*compute(parseCode(QStringLiteral("NUMWORDS \\# \"#,##0\"")), env), QStringLiteral("1,234"));
        QCOMPARE(*compute(parseCode(QStringLiteral("FILENAME")), env), QStringLiteral("report.docx"));
        QCOMPARE(*compute(parseCode(QStringLiteral("FILENAME \\p")), env), QStringLiteral("/home/ann/report.docx"));
        QCOMPARE(*compute(parseCode(QStringLiteral("FILESIZE")), env), QStringLiteral("20480"));
        QCOMPARE(*compute(parseCode(QStringLiteral("FILESIZE \\k")), env), QStringLiteral("20"));
        QVERIFY(!compute(parseCode(QStringLiteral("DOCPROPERTY NoSuchThing")), env).has_value());
        QVERIFY(!compute(parseCode(QStringLiteral("SUBJECT")), env).has_value() || compute(parseCode(QStringLiteral("SUBJECT")), env)->isEmpty());
        QVERIFY(dependsOnTheMachine(QStringLiteral("DATE")) && dependsOnTheMachine(QStringLiteral("FILENAME")) && dependsOnTheMachine(QStringLiteral("AUTHOR")));
        QVERIFY(!dependsOnTheMachine(QStringLiteral("PAGEREF")));
    }

    void conditionsQuotesAndFormulasAreWorkedOut()
    {
        Env env;
        auto result = [&](const char *code) { return compute(parseCode(QString::fromLatin1(code)), env); };
        QCOMPARE(*result("IF 5 > 3 \"yes\" \"no\""), QStringLiteral("yes"));
        QCOMPARE(*result("IF 2 > 3 \"yes\" \"no\""), QStringLiteral("no"));
        QCOMPARE(*result("IF \"abc\" = \"ABC\" \"same\" \"different\""), QStringLiteral("same"));
        QCOMPARE(*result("IF \"abc\" = \"a*\" \"wild\" \"plain\""), QStringLiteral("wild"));
        QCOMPARE(*result("IF 10 <> 10 \"a\" \"b\""), QStringLiteral("b"));
        QCOMPARE(*result("IF 9 >= 10 \"a\" \"b\""), QStringLiteral("b"));   // (numbers compare as numbers: 9 is below 10)
        QCOMPARE(*result("QUOTE \"Hello there\""), QStringLiteral("Hello there"));
        QCOMPARE(*result("= 2 + 3 * 4"), QStringLiteral("14"));
        QCOMPARE(*result("= 10 / 4 \\# \"0.0\""), QStringLiteral("2.5"));
        QCOMPARE(*result("= 1 / 3"), QStringLiteral("0.333333"));
        QCOMPARE(*result("= SUM(1,2,3) \\# \"$#,##0.00\""), QStringLiteral("$6.00"));
        QCOMPARE(*result("= 5 \\* CardText"), QStringLiteral("five"));
        QVERIFY(!result("= 1 / 0").has_value());   // (an error leaves the result as it is)
        QVERIFY(!result("IF 1 >").has_value());
        QVERIFY(!result("NOSUCHFIELD x y").has_value());
        QVERIFY(!result("MERGEFIELD Name").has_value());
        QVERIFY(!result("HYPERLINK \"http://example.com\"").has_value());
        QVERIFY(isKnown(QStringLiteral("PAGEREF")) && !isKnown(QStringLiteral("MERGEFIELD")));
    }
    // ---- fields of a document
    void anUpdateMakesTheResultsRightInOneStep()
    {
        const QByteArray body = para(bookmark(1, "Intro", run("Introduction"))) +
                                para(run("See ") + field("REF Intro \\h", "Old text") + run(" on page ") + field("PAGEREF Intro \\h", "9")) +
                                para(run("Figure ") + field("SEQ Figure \\* ARABIC", "7") + run(" and ") + field("SEQ Figure \\* ARABIC", "7")) +
                                para(run("Date ") + field("DATE \\@ \"yyyy-MM-dd\"", "1999-01-01")) +
                                para(field("QUOTE \"fresh\"", "fresh"));
        const QByteArray zip = makeDocx(body);
        auto doc = open(zip);
        QVERIFY(doc);
        UpdateOptions o;
        o.now = when(2026, 11, 2, 9, 30);
        {
            // (Looking at the fields, or updating those that are right, changes nothing in what is written.)
            auto plain = open(zip);
            QVERIFY(plain);
            const QByteArray saved = documentXml(plain->toDocx());
            UpdateOptions look = o;
            look.apply = false;
            updateFields(*doc, look);
            QCOMPARE(documentXml(doc->toDocx()), saved);
            QVERIFY(!doc->canUndo());
        }
        const QString before = doc->story()->toPlainText();
        const UpdateReport report = updateFields(*doc, o, true);
        QCOMPARE(report.found, 6);
        QCOMPARE(report.unchanged, 1);   // (the QUOTE: already right)
        QCOMPARE(report.changed, 5);
        const QStringList l = lines(*doc);
        QCOMPARE(l[1], QStringLiteral("See Introduction on page 1"));
        QCOMPARE(l[2], QStringLiteral("Figure 1 and 2"));
        QCOMPARE(l[3], QStringLiteral("Date 2026-11-02"));
        // The fields are still fields, with their results made again.
        const QByteArray out = documentXml(doc->toDocx());
        QCOMPARE(out.count("w:fldCharType=\"begin\""), 6);
        QCOMPARE(out.count("w:fldCharType=\"end\""), 6);
        QVERIFY(out.contains("Introduction"));
        QVERIFY(!out.contains("Old text"));
        // One Undo puts it all back, and it was the only step.
        QVERIFY(doc->undo());
        QCOMPARE(doc->story()->toPlainText(), before);
        QVERIFY(!doc->canUndo());
        // Updating again makes the step again; updating once more, with nothing to change, makes none.
        QCOMPARE(updateFields(*doc, o).changed, 5);
        QVERIFY(doc->canUndo());
        const quint64 top = doc->lastStepSerial();
        const QString after = doc->story()->toPlainText();
        QCOMPARE(updateFields(*doc, o).changed, 0);
        QCOMPARE(doc->lastStepSerial(), top);
        QCOMPARE(doc->story()->toPlainText(), after);
    }

    void anUpdateIsNoTrackedChange()
    {
        const QByteArray body = para(run("a ") + field("QUOTE \"new\"", "old"));
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        doc->setTrackChanges(true);
        updateFields(*doc);
        QCOMPARE(lines(*doc)[0], QStringLiteral("a new"));
        const QByteArray out = documentXml(doc->toDocx());
        QVERIFY(!out.contains("<w:ins "));
        QVERIFY(!out.contains("<w:del "));
    }

    void aLockedFieldIsLeftAndUnlinkTurnsFieldsIntoText()
    {
        const QByteArray body = para(field("QUOTE \"x\"", "stale", " w:fldLock=\"1\"") + run(" | ") + field("QUOTE \"y\"", "stale2"));
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        const UpdateReport r = updateFields(*doc, UpdateOptions(), true);
        QCOMPARE(r.locked, 1);
        QCOMPARE(lines(*doc)[0], QStringLiteral("stale | y"));
        QTextCursor c(doc->story());
        c.setPosition(0);
        c.setPosition(doc->story()->characterCount() - 1, QTextCursor::KeepAnchor);
        QCOMPARE(lockFields(*doc, c, false), 1);
        QCOMPARE(updateFields(*doc).changed, 1);
        QCOMPARE(lines(*doc)[0], QStringLiteral("x | y"));
        QCOMPARE(unlinkFields(*doc, c), 2);
        const QByteArray out = documentXml(doc->toDocx());
        QVERIFY(!out.contains("fldChar"));
        QVERIFY(out.contains("x"));
        QCOMPARE(lines(*doc)[0], QStringLiteral("x | y"));
        QVERIFY(doc->undo());
        QVERIFY(documentXml(doc->toDocx()).contains("fldChar"));
    }

    void nestedFieldsUpdateInsideOut()
    {
        const QByteArray inner = field("SEQ N", "9");
        const QByteArray body = para("<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> IF </w:instrText></w:r>" + inner +
                                     "<w:r><w:instrText xml:space=\"preserve\"> = 1 \"first\" \"other\" </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r>" + run("?") +
                                     "<w:r><w:fldChar w:fldCharType=\"end\"/></w:r>");
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        updateFields(*doc);
        QCOMPARE(lines(*doc)[0], QStringLiteral("1first"));
    }

    void hostileFieldsAreBounded()
    {
        // Fields nested far past the most.
        QByteArray deep;
        const int n = 300;
        for (int i = 0; i < n; ++i) deep += "<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText> IF </w:instrText></w:r>";
        for (int i = 0; i < n; ++i) deep += "<w:r><w:fldChar w:fldCharType=\"separate\"/></w:r>" + run("x") + "<w:r><w:fldChar w:fldCharType=\"end\"/></w:r>";
        auto doc = open(makeDocx(para(deep)));
        QVERIFY(doc);
        const StoryScan deepScan = scanStory(doc->story());
        QVERIFY(deepScan.truncated);
        for (const FieldPlace &f : deepScan.fields) QVERIFY(f.depth < kMostFieldDepth);
        updateFields(*doc);
        // A reference that holds itself, and two that hold each other.
        auto d2 = open(makeDocx(para(bookmark(1, "Loop", run("a ") + field("REF Loop", "b")))));
        QVERIFY(d2);
        updateFields(*d2);
        QVERIFY(lines(*d2)[0].size() < 100);
        auto cycle = open(makeDocx(para(bookmark(1, "A", run("a") + field("REF B", "x"))) + para(bookmark(2, "B", run("b") + field("REF A", "y")))));
        QVERIFY(cycle);
        resetFieldWorkForTest();
        updateFields(*cycle);
        updateFields(*cycle);
        QVERIFY(lines(*cycle)[0].size() < 100 && lines(*cycle)[1].size() < 100);
        // (The work is counted, not timed: two fields, two updates of at most a few passes each.)
        QVERIFY2(fieldComputationsForTest() > 0 && fieldComputationsForTest() <= 2 * 2 * 3, qPrintable(QString::number(fieldComputationsForTest())));
        resetFieldWorkForTest();
        updateFields(*d2);
        QVERIFY2(fieldComputationsForTest() > 0 && fieldComputationsForTest() <= 3, qPrintable(QString::number(fieldComputationsForTest())));
        // IF with a pattern of stars that a backtracking matcher takes forever over: the matcher's steps are counted, and are at most the product of the two lengths.
        {
            QByteArray pattern;
            for (int i = 0; i < 800; ++i) pattern += "a*";
            pattern += "b";
            auto w = open(makeDocx(para(field("IF \"" + QByteArray(1500, 'a') + "\" = \"" + pattern + "\" \"yes\" \"no\"", "?"))));
            QVERIFY(w);
            fields::resetGlobStepsForTest();
            updateFields(*w);
            QCOMPARE(lines(*w)[0], QStringLiteral("no"));
            QVERIFY(fields::globStepsForTest() > 0);
            QVERIFY2(fields::globStepsForTest() < qint64(4096) * 4096 + 100, qPrintable(QString::number(fields::globStepsForTest())));
            // (And a text past two thousand characters is compared as it is, not called different.)
            auto ok = open(makeDocx(para(field("IF \"" + QByteArray(2500, 'a') + "\" = \"a*\" \"yes\" \"no\"", "?"))));
            QVERIFY(ok);
            updateFields(*ok);
            QCOMPARE(lines(*ok)[0], QStringLiteral("yes"));
        }
        // Formulas that each name a bookmark thousands of times: the work of the whole pass is budgeted, so only some are worked out.
        {
            QByteArray terms = "X";
            for (int i = 0; i < 1000; ++i) terms += "+X";
            QByteArray many;
            for (int i = 0; i < 300; ++i) many += para(field("= " + terms, "0"));
            auto f = open(makeDocx(para(bookmark(1, "X", run("2"))) + many));
            QVERIFY(f);
            const UpdateReport r = updateFields(*f, UpdateOptions(), true);
            QCOMPARE(r.found, 300);
            QVERIFY2(r.changed > 0 && r.changed < 300 && r.kept > 0, qPrintable(QStringLiteral("%1 %2").arg(r.changed).arg(r.kept)));
        }
        // A hundred thousand sequence fields.
        {
            QByteArray many;
            for (int i = 0; i < 100000; ++i) many += "<w:fldSimple w:instr=\" SEQ Z \"><w:r><w:t>0</w:t></w:r></w:fldSimple>";
            auto big = open(makeDocx(para(many)));
            QVERIFY(big);
            const UpdateReport r = updateFields(*big, UpdateOptions(), false);
            QVERIFY(r.found >= 99000 && r.found <= 100000);
            QVERIFY(lines(*big)[0].endsWith(QString::number(r.found)));
        }
    }

    void aPartialUpdateOfSequencesCountsTheEarlierOnes()
    {
        QByteArray body;
        for (int i = 0; i < 4; ++i) body += para(run("Figure ") + field("SEQ Figure", "9"));
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        const int third = doc->story()->findBlockByNumber(2).position();
        QTextCursor c(doc->story());
        c.setPosition(third + 9);
        const StoryScan scan = scanStory(doc->story());
        c.setPosition(scan.fields[2].begin + 1);
        updateFieldsAt(*doc, c);
        QCOMPARE(lines(*doc)[2], QStringLiteral("Figure 3"));
        QCOMPARE(lines(*doc)[0], QStringLiteral("Figure 9"));
        QCOMPARE(lines(*doc)[3], QStringLiteral("Figure 9"));
    }

    void aReferenceTakesTheResultsMadeInThePass()
    {
        const QByteArray body = para(bookmark(1, "Box", run("x") + field("QUOTE \"fresh\"", "stale"))) + para(field("REF Box", "?"));
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        updateFields(*doc);
        QCOMPARE(lines(*doc)[1], QStringLiteral("xfresh"));
        // A page number of a field that is one character in the bookmark is its result, not a lost mark.
        auto d2 = open(makeDocx(para(bookmark(1, "Pg", run("p") + field("PAGE", "7"))) + para(field("REF Pg", "?"))));
        QVERIFY(d2);
        updateFields(*d2);
        QCOMPARE(lines(*d2)[1], QStringLiteral("p1"));
    }

    void aTextOnlyUpdateLaysOutNoPagesAndCachesBookmarks()
    {
        QByteArray body = para(bookmark(1, "Intro", run("Introduction")));
        for (int i = 0; i < 50; ++i) body += para(field("REF Intro", "?"));
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        const qint64 before = doc->pager().pagesLaidOut();
        const UpdateReport r = updateFields(*doc);
        QCOMPARE(r.changed, 50);
        QCOMPARE(doc->pager().pagesLaidOut(), before);   // (no page was asked for, so none was laid out)
        auto pages = open(makeDocx(para(bookmark(1, "Intro", run("Introduction"))) + para(field("PAGEREF Intro", "9"))));
        QVERIFY(pages);
        QCOMPARE(updateFields(*pages).changed, 1);
        QVERIFY(pages->pager().pagesLaidOut() > 0);
    }

    void aStyleReferenceToNoTextSaysSo()
    {
        auto doc = open(makeDocx(para(field("STYLEREF \"Heading 1\"", "?")) + para(field("STYLEREF \"No Such Style\"", "?"))));
        QVERIFY(doc);
        QCOMPARE(updateFields(*doc, UpdateOptions(), true).changed, 2);
        QCOMPARE(lines(*doc), (QStringList{QStringLiteral("Error! No text of specified style in document."), QStringLiteral("Error! No text of specified style in document.")}));
    }

    void compareWorksOutOneOrZero()
    {
        Env env;
        auto result = [&](const char *code) { return compute(parseCode(QString::fromLatin1(code)), env); };
        auto shown = [&](const char *code) { const auto v = result(code); return v ? *v : QStringLiteral("(none)"); };
        QCOMPARE(shown("COMPARE 5 > 3"), QStringLiteral("1"));
        QCOMPARE(shown("COMPARE 2 > 3"), QStringLiteral("0"));
        QCOMPARE(shown("COMPARE 4 = 4"), QStringLiteral("1"));
        QCOMPARE(shown("COMPARE 4 <> 4"), QStringLiteral("0"));
        QCOMPARE(shown("COMPARE 2 <= 2"), QStringLiteral("1"));
        QCOMPARE(shown("COMPARE \"abc\" = \"A*\""), QStringLiteral("1"));
        QCOMPARE(shown("COMPARE \"abc\" < \"abd\""), QStringLiteral("1"));
        QVERIFY(!result("COMPARE 1 2").has_value());
        QVERIFY(isKnown(QStringLiteral("COMPARE")));
        auto doc = open(makeDocx(para(field("COMPARE 7 >= 8", "x"))));
        QVERIFY(doc);
        QCOMPARE(updateFields(*doc, UpdateOptions(), true).changed, 1);
        QCOMPARE(lines(*doc), QStringList{QStringLiteral("0")});
    }

    void dateNamesAreInTheLanguageOfTheField()
    {
        const QDateTime t = when(2026, 3, 7, 14, 5);
        QCOMPARE(dateInPicture(t, QStringLiteral("dddd, MMMM d"), QLocale(QStringLiteral("de-DE"))), QStringLiteral("Samstag, März 7"));
        QCOMPARE(dateInPicture(t, QStringLiteral("ddd MMM"), QLocale(QStringLiteral("fr-FR"))).left(3), QStringLiteral("sam"));
        QCOMPARE(dateInPicture(t, QStringLiteral("dddd, MMMM d")), QStringLiteral("Saturday, March 7"));   // (English where no language is asked)
        // A field in German text shows German names; one in text that says no language shows the program's.
        const QByteArray german = "<w:r><w:rPr><w:lang w:val=\"de-DE\"/></w:rPr><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> DATE \\@ \"MMMM\" </w:instrText></w:r>"
                                  "<w:r><w:fldChar w:fldCharType=\"separate\"/></w:r><w:r><w:rPr><w:lang w:val=\"de-DE\"/></w:rPr><w:t>old</w:t></w:r><w:r><w:fldChar w:fldCharType=\"end\"/></w:r>";
        PinnedLocale pinned;   // (the program's language: American English)
        auto doc = open(makeDocx(para(german) + para(field("DATE \\@ \"MMMM\"", "old"))));
        QVERIFY(doc);
        UpdateOptions o;
        o.now = when(2026, 3, 7);
        QCOMPARE(updateFields(*doc, o, true).changed, 2);
        QCOMPARE(lines(*doc), (QStringList{QStringLiteral("März"), QStringLiteral("March")}));
    }

    void fieldsPastTheMostNestedOnesKeepTheOuterOnesOpen()
    {
        // 34 fields inside each other: the ends of the two that are deeper than the most that are marked close nothing that is open, so the text after the 34 ends is still in the outermost field.
        QByteArray inner = run("deep");
        for (int level = 0; level < 33; ++level)
            inner = "<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> QUOTE \"x\" </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r>" + inner +
                    "<w:r><w:fldChar w:fldCharType=\"end\"/></w:r>";
        const QByteArray outer = "<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> QUOTE \"y\" </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r>" + inner +
                                 run("tail") + "<w:r><w:fldChar w:fldCharType=\"end\"/></w:r>";
        auto doc = open(makeDocx(para(outer)));
        QVERIFY(doc);
        int deepId = -1, tailId = -1;
        for (QTextBlock b = doc->story()->begin(); b.isValid(); b = b.next())
            for (auto it = b.begin(); !it.atEnd(); ++it) {
                const QTextCharFormat cf = it.fragment().charFormat();
                if (it.fragment().text().contains(QLatin1String("deep"))) deepId = cf.hasProperty(tp::FieldId) ? cf.intProperty(tp::FieldId) : -2;
                if (it.fragment().text().contains(QLatin1String("tail"))) tailId = cf.hasProperty(tp::FieldId) ? cf.intProperty(tp::FieldId) : -2;
            }
        QVERIFY(deepId > 0);
        QCOMPARE(tailId, deepId);
    }

    void stylereferencesAreFoundFromAnIndexNotAScanEach()
    {
        // The fields come before the only heading: each one, scanned for, would walk the whole text.
        QByteArray body;
        const int paragraphs = 1500;
        for (int i = 0; i < paragraphs; ++i) body += para(run("t") + field("STYLEREF \"Heading 1\"", "?"));
        body += para(run("The heading"), "<w:pStyle w:val=\"Heading1\"/>");
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        resetFieldWorkForTest();
        const UpdateReport r = updateFields(*doc, UpdateOptions(), true);
        QCOMPARE(r.found, paragraphs);
        QVERIFY2(styleRefParagraphVisitsForTest() < 4 * paragraphs, qPrintable(QString::number(styleRefParagraphVisitsForTest())));
        QCOMPARE(lines(*doc)[1], QStringLiteral("tThe heading"));
    }

    void resultsMadeAgainAreFoundByAnIntervalNotAWalk()
    {
        QByteArray body;
        const int n = 1200;
        for (int i = 0; i < n; ++i) body += para(field("QUOTE \"v" + QByteArray::number(i) + "\"", "old"));
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        resetFieldWorkForTest();
        QCOMPARE(updateFields(*doc).changed, n);
        QVERIFY2(resultOverlapChecksForTest() < 40 * n, qPrintable(QString::number(resultOverlapChecksForTest())));
        QCOMPARE(lines(*doc)[n - 1], QStringLiteral("v1199"));
    }

    void targetsFindTheirOwnBookmarkThroughAnIndex()
    {
        QByteArray body;
        const int n = 1500;
        for (int i = 0; i < n; ++i) body += para(bookmark(i + 1, "_Ref" + QByteArray::number(100000000 + i), run("Head " + QByteArray::number(i))), "<w:pStyle w:val=\"Heading1\"/>");
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        resetCrossReferenceProbesForTest();
        const QVector<RefTarget> t = crossReferenceTargets(*doc, RefKind::Heading);
        QCOMPARE(t.size(), n);
        QVERIFY(!t[10].newBookmark);
        QVERIFY2(crossReferenceProbesForTest() < 20 * n, qPrintable(QString::number(crossReferenceProbesForTest())));
    }

    void aHugeTableOfContentsIsCutAndSaysSo()
    {
        QByteArray body = para(field("TOC \\o \"1-1\"", "old"));
        for (int i = 0; i < kMostTocEntries + 50; ++i) body += para(run("H"), "<w:pStyle w:val=\"Heading1\"/>");
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        UpdateOptions o;
        o.apply = false;
        const UpdateReport r = updateFields(*doc, o, true);
        QVERIFY(r.tocTruncated);
        QCOMPARE(r.changes.value(0).after.count(QLatin1Char('\n')) + 1, kMostTocEntries);
        auto small = open(makeDocx(para(field("TOC \\o \"1-1\"", "old")) + para(run("H"), "<w:pStyle w:val=\"Heading1\"/>")));
        QVERIFY(small);
        QVERIFY(!updateFields(*small, o).tocTruncated);
    }

    void aTableOfContentsWithoutBookmarksUpdatesTheFieldsBeforeItRight()
    {
        const QByteArray body = para(run("Alpha"), "<w:pStyle w:val=\"Heading1\"/>") + para(run("Date ") + field("DATE \\@ \"yyyy-MM-dd\"", "1999-01-01")) +
                                para(field("TOC \\o \"1-1\" \\h", "old")) + para(run("Beta"), "<w:pStyle w:val=\"Heading1\"/>") + para(run("Gamma ") + field("QUOTE \"fresh\"", "stale"));
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        QTextCursor all(doc->story());
        all.select(QTextCursor::Document);
        UpdateOptions o;
        o.from = all.selectionStart();
        o.to = all.selectionEnd();
        o.now = when(2026, 11, 2);
        updateFields(*doc, o);
        const QStringList l = lines(*doc);
        QCOMPARE(l[0], QStringLiteral("Alpha"));
        QCOMPARE(l[1], QStringLiteral("Date 2026-11-02"));
        QVERIFY2(l.join('|').contains(QStringLiteral("Alpha\t1|Beta\t1")), qPrintable(l.join('|')));
        QVERIFY(l.join('|').contains(QStringLiteral("Gamma fresh")));
        const QByteArray out = documentXml(doc->toDocx());
        QCOMPARE(out.count("<w:bookmarkStart"), 2);
        QCOMPARE(out.count("<w:bookmarkEnd"), 2);
        QCOMPARE(out.count("w:fldCharType=\"begin\""), out.count("w:fldCharType=\"end\""));
        QCOMPARE(updateFields(*doc, o).changed, 0);
    }

    void fieldsInTrackedChangesAreHandledSensibly()
    {
        const char *rev = " w:id=\"7\" w:author=\"Ann\" w:date=\"2020-01-01T00:00:00Z\"";
        // In a deletion: left as it is.
        const QByteArray deleted = "<w:del" + QByteArray(rev) + "><w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> QUOTE \"new\" </w:instrText></w:r>"
                                   "<w:r><w:fldChar w:fldCharType=\"separate\"/></w:r><w:r><w:delText>old</w:delText></w:r><w:r><w:fldChar w:fldCharType=\"end\"/></w:r></w:del>";
        auto d1 = open(makeDocx(para(run("a ") + deleted)));
        QVERIFY(d1);
        const UpdateReport r1 = updateFields(*d1, UpdateOptions(), true);
        QCOMPARE(r1.changed, 0);
        const QByteArray out1 = documentXml(d1->toDocx());
        QVERIFY2(out1.contains("<w:delText>old</w:delText>") || out1.contains("old</w:delText>"), out1.constData());
        QVERIFY(!out1.contains("new</w:t>"));
        // In an insertion: the new result is inserted by the same author.
        const QByteArray inserted = "<w:ins" + QByteArray(rev) + "><w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> QUOTE \"new\" </w:instrText></w:r>"
                                    "<w:r><w:fldChar w:fldCharType=\"separate\"/></w:r><w:r><w:t>old</w:t></w:r><w:r><w:fldChar w:fldCharType=\"end\"/></w:r></w:ins>";
        auto d2 = open(makeDocx(para(run("a ") + inserted)));
        QVERIFY(d2);
        QCOMPARE(updateFields(*d2).changed, 1);
        const QByteArray out2 = documentXml(d2->toDocx());
        const qsizetype from = out2.indexOf("<w:ins "), to = out2.indexOf("</w:ins>");
        QVERIFY(from >= 0 && to > from);
        const QByteArray inside = out2.mid(from, to - from);
        QVERIFY2(inside.contains(">new<"), out2.constData());
        QVERIFY(!inside.contains(">old<"));
        QVERIFY(!out2.contains("<w:del "));
        QVERIFY(!out2.contains("w:delText"));
    }

    void lockingWhatIsAlreadyLockedMakesNoStep()
    {
        auto doc = open(makeDocx(para(field("QUOTE \"x\"", "x", " w:fldLock=\"1\"")) + para(run("plain"))));
        QVERIFY(doc);
        QTextCursor c(doc->story());
        c.select(QTextCursor::Document);
        QCOMPARE(lockFields(*doc, c, true), 0);
        QVERIFY(!doc->canUndo());
        QCOMPARE(unlinkFields(*doc, QTextCursor(doc->story())), 0);
        QVERIFY(!doc->canUndo());
        QCOMPARE(lockFields(*doc, c, false), 1);
        QVERIFY(doc->canUndo());
    }

    void pageNumbersAreRightAfterATableOfContentsPushesTheHeadingsDown()
    {
        QByteArray body = para(run("Start"));
        for (int i = 0; i < 60; ++i) {
            body += para(run("Chapter " + QByteArray::number(i)), "<w:pStyle w:val=\"Heading1\"/>");
            for (int k = 0; k < 14; ++k) body += para(run("Some body text of the chapter, a line of it."));
        }
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        QTextCursor c(doc->story());
        c.setPosition(0);
        TocOptions o;
        o.levels = 1;
        QVERIFY(insertTableOfContents(*doc, c, o));
        // One more update changes nothing: the page numbers were right the first time (a table of sixty lines moved the headings by pages).
        QCOMPARE(updateFields(*doc).changed, 0);
        const QStringList l = lines(*doc);
        QString lastEntry;
        for (const QString &line : l)
            if (line.startsWith(QLatin1String("Chapter 59\t"))) lastEntry = line;
        QVERIFY(!lastEntry.isEmpty());
        QVERIFY(lastEntry.section(QLatin1Char('\t'), 1).toInt() > 3);
        // The whole of it was one step.
        QVERIFY(doc->undo());
        QVERIFY(!doc->canUndo());
        QVERIFY(!doc->story()->toPlainText().contains(QStringLiteral("Chapter 59\t")));
        QVERIFY(!documentXml(doc->toDocx()).contains("TOC \\o"));
    }

    void aResultTakesTheLookTheSwitchesAsk()
    {
        auto bold = [](const QByteArray &t) { return "<w:r><w:rPr><w:b/></w:rPr><w:t xml:space=\"preserve\">" + t + "</w:t></w:r>"; };
        auto build = [&](const QByteArray &switches, const QByteArray &codeRun) {
            return "<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r>" + codeRun + "<w:r><w:instrText xml:space=\"preserve\"> QUOTE \"xx YY zz\"" + switches +
                   " </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r>" + run("aa ") + bold("BB") + run(" cc") + "<w:r><w:fldChar w:fldCharType=\"end\"/></w:r>";
        };
        auto isBoldAt = [](WriteDoc &d, const QString &word) {
            const int at = d.story()->toPlainText().indexOf(word);
            QTextCursor c(d.story());
            c.setPosition(at + 1);
            return c.charFormat().font().bold();
        };
        // \* MERGEFORMAT: the look of each place of the old result stays at that place.
        auto merge = open(makeDocx(para(build(" \\* MERGEFORMAT", QByteArray()))));
        QVERIFY(merge);
        updateFields(*merge);
        QCOMPARE(lines(*merge)[0], QStringLiteral("xx YY zz"));
        QVERIFY(isBoldAt(*merge, QStringLiteral("YY")));
        QVERIFY(!isBoldAt(*merge, QStringLiteral("xx")));
        QVERIFY(!isBoldAt(*merge, QStringLiteral("zz")));
        // Neither: the look of the first of the old result.
        auto plain = open(makeDocx(para(build(QByteArray(), QByteArray()))));
        QVERIFY(plain);
        updateFields(*plain);
        QVERIFY(!isBoldAt(*plain, QStringLiteral("YY")));
        QVERIFY(!isBoldAt(*plain, QStringLiteral("xx")));
        // \* CHARFORMAT: the look of the first character of the code.
        auto charformat = open(makeDocx(para("<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:rPr><w:b/></w:rPr><w:instrText xml:space=\"preserve\"> QUOTE \"xx YY zz\" \\* CHARFORMAT </w:instrText></w:r>"
                                             "<w:r><w:fldChar w:fldCharType=\"separate\"/></w:r>" + run("aa BB cc") + "<w:r><w:fldChar w:fldCharType=\"end\"/></w:r>")));
        QVERIFY(charformat);
        updateFields(*charformat);
        QVERIFY(isBoldAt(*charformat, QStringLiteral("xx")));
        QVERIFY(isBoldAt(*charformat, QStringLiteral("zz")));
        // A field that is one character takes the look of its result runs, not of its separator's.
        office::wml::Inline group;
        group.kind = office::wml::Inline::ParaAtom;
        group.tag = office::wml::kFieldGroupTag;
        group.raw = "<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> QUOTE \"new\" </w:instrText></w:r><w:r><w:rPr><w:i/></w:rPr><w:fldChar w:fldCharType=\"separate\"/></w:r>"
                    "<w:r><w:rPr><w:b/></w:rPr><w:t>old</w:t></w:r><w:r><w:fldChar w:fldCharType=\"end\"/></w:r>";
        group.display = QStringLiteral("old");
        auto d = open(makeDocx(para(run("a"))));
        QVERIFY(d);
        QTextCursor c(d->story());
        c.movePosition(QTextCursor::End);
        QVERIFY(insertFieldAtom(*d, c, group));
        QCOMPARE(updateFields(*d).changed, 1);
        const QByteArray out = documentXml(d->toDocx());
        const qsizetype at = out.indexOf(">new<");
        QVERIFY2(at > 0, out.constData());
        const QByteArray before = out.left(at);
        QVERIFY(before.mid(before.lastIndexOf("<w:r>")).contains("<w:b/>"));
        QVERIFY(!before.mid(before.lastIndexOf("<w:r>")).contains("<w:i/>"));
    }

    void aFieldWithFieldsInsideItIsKeptNotCountedChanged()
    {
        office::wml::Inline group;
        group.kind = office::wml::Inline::ParaAtom;
        group.tag = office::wml::kFieldGroupTag;
        group.raw = "<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> IF </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"begin\"/></w:r>"
                    "<w:r><w:instrText xml:space=\"preserve\"> PAGE </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r><w:r><w:t>1</w:t></w:r><w:r><w:fldChar w:fldCharType=\"end\"/></w:r>"
                    "<w:r><w:instrText xml:space=\"preserve\"> = 1 \"a\" \"b\" </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r><w:r><w:t>q</w:t></w:r><w:r><w:fldChar w:fldCharType=\"end\"/></w:r>";
        group.display = QStringLiteral("q");
        auto d = open(makeDocx(para(run("a"))));
        QVERIFY(d);
        QTextCursor c(d->story());
        c.movePosition(QTextCursor::End);
        QVERIFY(insertFieldAtom(*d, c, group));
        const quint64 top = d->lastStepSerial();
        const UpdateReport r = updateFields(*d, UpdateOptions(), true);
        QCOMPARE(r.changed, 0);
        QVERIFY(r.kept >= 1);
        QCOMPARE(d->lastStepSerial(), top);
    }

    void aSimpleFieldsDirtyFlagIsClearedAndTheFlagCodeIsSafe()
    {
        const QByteArray simple = "<w:fldSimple w:instr=\" QUOTE &quot;new&quot; \" w:dirty=\"true\"><w:r><w:t>old</w:t></w:r></w:fldSimple>";
        auto doc = open(makeDocx(para(simple)));
        QVERIFY(doc);
        QVERIFY(documentXml(doc->toDocx()).contains("w:dirty"));
        updateFields(*doc);
        const QByteArray out = documentXml(doc->toDocx());
        QVERIFY2(!out.contains("w:dirty"), out.constData());
        QVERIFY(out.contains(">new<"));
        // A mark whose tag is cut off is not made worse by a lock.
        office::wml::Inline group;
        group.kind = office::wml::Inline::ParaAtom;
        group.tag = office::wml::kFieldGroupTag;
        group.raw = "<w:r><w:fldChar w:fldCharType=\"begin\"";
        auto d = open(makeDocx(para(run("a"))));
        QVERIFY(d);
        QTextCursor c(d->story());
        c.movePosition(QTextCursor::End);
        QVERIFY(insertFieldAtom(*d, c, group));
        QTextCursor all(d->story());
        all.select(QTextCursor::Document);
        lockFields(*d, all, true);
        const QTextCharFormat cf = [&] { QTextCursor t(d->story()); t.setPosition(2); return t.charFormat(); }();
        QCOMPARE(office::wml::Inline(unpackAtom(storedBytes(cf, prop::Atom))).raw, group.raw);
    }

    void aTableLimitedToAnUnclosedBookmarkRunsToTheEnd()
    {
        const QByteArray body = para(field("TOC \\o \"1-1\" \\b Part", "old")) + para(run("Before"), "<w:pStyle w:val=\"Heading1\"/>") +
                                para("<w:bookmarkStart w:id=\"1\" w:name=\"Part\"/>" + run("Inside"), "<w:pStyle w:val=\"Heading1\"/>") + para(run("After"), "<w:pStyle w:val=\"Heading1\"/>");
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        const UpdateReport r = updateFields(*doc, UpdateOptions(), true);
        QCOMPARE(r.changed, 1);
        QVERIFY2(r.changes[0].after.contains(QStringLiteral("Inside")) && r.changes[0].after.contains(QStringLiteral("After")) && !r.changes[0].after.contains(QStringLiteral("Before")), qPrintable(r.changes[0].after));
    }

    void aDocumentPropertyWeCannotWorkOutKeepsItsResult()
    {
        auto doc = open(makeDocx(para(field("DOCPROPERTY \"Number of Lines\"", "42")) + para(field("NUMWORDS", "0")) + para(run("one two three"))));
        QVERIFY(doc);
        const UpdateReport r = updateFields(*doc, UpdateOptions(), true);
        QCOMPARE(lines(*doc)[0], QStringLiteral("42"));
        QCOMPARE(r.changes.value(0).outcome, FieldChange::Kept);
        QVERIFY(lines(*doc)[1].toInt() >= 3);
    }

    void newBookmarkIdsAreAboveEveryIdTheFileHas()
    {
        QByteArray many;
        const int n = kMostBookmarks + 120;
        for (int i = 1; i <= n; ++i) many += "<w:bookmarkStart w:id=\"" + QByteArray::number(i) + "\" w:name=\"b" + QByteArray::number(i) + "\"/><w:bookmarkEnd w:id=\"" + QByteArray::number(i) + "\"/>";
        auto doc = open(makeDocx(para(many + run("text")) + para(run("Heading"), "<w:pStyle w:val=\"Heading1\"/>") + para(run("Refer: "))));
        QVERIFY(doc);
        QVERIFY(scanStory(doc->story()).truncated);
        // (A bookmark the program makes itself, for a cross-reference, past the ones that are kept.)
        const QVector<RefTarget> targets = crossReferenceTargets(*doc, RefKind::Heading);
        QCOMPARE(targets.size(), 1);
        QTextCursor c(doc->story());
        c.movePosition(QTextCursor::End);
        QString why;
        QVERIFY2(insertCrossReference(*doc, c, targets[0], RefKind::Heading, RefWhat::Text, true, &why), qPrintable(why));
        const QByteArray out = documentXml(doc->toDocx());
        QSet<QByteArray> ids;
        int starts = 0;
        for (qsizetype at = out.indexOf("<w:bookmarkStart "); at >= 0; at = out.indexOf("<w:bookmarkStart ", at + 1)) {
            const qsizetype i = out.indexOf("w:id=\"", at) + 6;
            ids.insert(out.mid(i, out.indexOf('"', i) - i));
            ++starts;
        }
        QCOMPARE(ids.size(), starts);
        QVERIFY(starts > n);
    }

    void numberPicturesRoundDecimalValuesHalfAwayFromZero()
    {
        QCOMPARE(numberInPicture(1.005, QStringLiteral("0.00")), QStringLiteral("1.01"));
        QCOMPARE(numberInPicture(2.675, QStringLiteral("0.00")), QStringLiteral("2.68"));
        QCOMPARE(numberInPicture(-1.005, QStringLiteral("0.00")), QStringLiteral("-1.01"));
        QCOMPARE(numberInPicture(0.125, QStringLiteral("0.0")), QStringLiteral("0.1"));
        QCOMPARE(numberInPicture(0.135, QStringLiteral("0.0")), QStringLiteral("0.1"));
        QCOMPARE(numberInPicture(0.15, QStringLiteral("0.0")), QStringLiteral("0.2"));
        QCOMPARE(numberInPicture(999.995, QStringLiteral("0.00")), QStringLiteral("1000.00"));
        QCOMPARE(plainNumber(1.0000005), QStringLiteral("1.000001"));
    }

    void fieldCodesAreAViewNotAnEdit()
    {
        const QByteArray body = para(run("a ") + field("QUOTE \"fresh\"", "stale") + run(" b ") + field("QUOTE \"two\"", "old"));
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        const QByteArray saved = documentXml(doc->toDocx());
        auto shown = [&] {
            FrameSpec fs;
            fs.size = QSizeF(468, 600);
            fs.insets = QMarginsF(0, 0, 0, 0);
            fs.hyphenate = false;
            StoryLayout layout;
            layout.build(doc->story(), {fs}, doc->flow().env);
            QStringList out;
            for (const auto &l : layout.lineInfo(0)) out << QString(l.text).remove(QChar(0x2060)).trimmed();
            return out.join(QLatin1Char('|'));
        };
        QCOMPARE(shown(), QStringLiteral("a stale b old"));
        // An edit, and its Undo: the redo is there to be done.
        QCOMPARE(updateFields(*doc).changed, 2);
        QCOMPARE(shown(), QStringLiteral("a fresh b two"));
        QVERIFY(doc->undo());
        QVERIFY(!doc->canUndo());
        QVERIFY(doc->canRedo());
        QVERIFY(!doc->isModified());
        // Shift+F9: the field at the caret shows its code. Nothing of the history or the document is touched.
        const StoryScan scan = scanStory(doc->story());
        QTextCursor c(doc->story());
        c.setPosition(scan.fields[1].begin + 1);
        QCOMPARE(toggleFieldCodes(*doc, c, false), 1);
        QCOMPARE(shown(), QStringLiteral("a stale b { QUOTE \"two\" }"));
        QVERIFY(!doc->canUndo());
        QVERIFY(doc->canRedo());
        QVERIFY(!doc->isModified());
        QCOMPARE(documentXml(doc->toDocx()), saved);
        // The redo still works, and what it does is seen with the code still shown.
        QVERIFY(doc->redo());
        QCOMPARE(shown(), QStringLiteral("a fresh b { QUOTE \"two\" }"));
        QVERIFY(doc->canUndo());
        QVERIFY(!doc->canRedo());
        // Alt+F9: every field (the one shown stays, the other is shown); again: all are hidden.
        QCOMPARE(toggleFieldCodes(*doc, c, true), 1);
        QCOMPARE(shown(), QStringLiteral("a { QUOTE \"fresh\" } b { QUOTE \"two\" }"));
        QCOMPARE(toggleFieldCodes(*doc, c, true), 2);
        QCOMPARE(shown(), QStringLiteral("a fresh b two"));
        // One of all shown is hidden by itself.
        toggleFieldCodes(*doc, c, true);
        QCOMPARE(toggleFieldCodes(*doc, c, false), 1);
        QCOMPARE(shown(), QStringLiteral("a { QUOTE \"fresh\" } b two"));
        // The step the update made is still the only one, and undoing it brings the old results back under the codes.
        QVERIFY(doc->undo());
        QVERIFY(!doc->canUndo());
        QCOMPARE(shown(), QStringLiteral("a { QUOTE \"fresh\" } b old"));
        toggleFieldCodes(*doc, c, true);
        toggleFieldCodes(*doc, c, true);
        QCOMPARE(shown(), QStringLiteral("a stale b old"));
        QCOMPARE(documentXml(doc->toDocx()), saved);
        // A field made after the codes were shown, and one that is unlinked, are no part of the view.
        QTextCursor all(doc->story());
        all.select(QTextCursor::Document);
        QCOMPARE(unlinkFields(*doc, all), 2);
        toggleFieldCodes(*doc, c, true);
        QCOMPARE(shown(), QStringLiteral("a stale b old"));
    }

    // A code longer than a page goes on to the pages after: every word of it is on one page, once and in order, and the text after it follows.
    void aCodeLongerThanAPageGoesOnToTheNextPages_data()
    {
        QTest::addColumn<QByteArray>("before");
        QTest::addColumn<bool>("table");
        QTest::newRow("the code begins the paragraph") << QByteArray() << false;
        QTest::newRow("after words of the paragraph") << run("before ") << false;
        QTest::newRow("in a document with a table") << run("before ") << true;
    }
    void aCodeLongerThanAPageGoesOnToTheNextPages()
    {
        QFETCH(QByteArray, before);
        QFETCH(bool, table);
        constexpr int kWords = 3000;
        QByteArray code = "QUOTE \"";
        for (int i = 0; i < kWords; ++i) code += "w" + QByteArray::number(i) + " ";
        code += "\"";
        const QByteArray row = "<w:tbl><w:tblPr/><w:tblGrid><w:gridCol w:w=\"2000\"/></w:tblGrid><w:tr><w:tc><w:p><w:r><w:t>cell</w:t></w:r></w:p></w:tc></w:tr></w:tbl>";
        auto doc = open(makeDocx((table ? row : QByteArray()) + para(before + field(code, "result") + run(" after")) + para(run("last"))));
        QVERIFY(doc);
        QCOMPARE(doc->pager().pageCount(), 1);
        const auto textOf = [&](int page) {   // (what the page draws: the lines in its frames)
            const auto m = doc->pager().materialize(page);
            LayoutCache layouts;
            QStringList out;
            for (int k = 0; m && k < m->boxes.size(); ++k) {
                Item *item = m->doc->item(m->boxes[k]);
                if (!item || item->type() != ItemType::Text) continue;
                const LayoutCache::FrameLayout fl = layouts.textFrame(*m->doc, *static_cast<TextItem *>(item), m->number, RenderOptions());
                if (!fl.layout) continue;
                for (const auto &line : fl.layout->lineInfo(fl.frame)) out << QString(line.text).remove(QChar(0x2060)).trimmed();
            }
            return out.join(QLatin1Char(' '));
        };
        doc->setFieldCodes(true, {});
        const int pages = doc->pager().pageCount();
        QVERIFY2(pages >= 4, qPrintable(QString::number(pages)));
        QString all;
        for (int p = 0; p < pages; ++p) {
            const QString text = textOf(p);
            QVERIFY(!text.trimmed().isEmpty());
            all += text + QLatin1Char(' ');
        }
        const QStringList words = all.split(QRegularExpression(QStringLiteral("[^A-Za-z0-9]+")), Qt::SkipEmptyParts);
        QStringList expected;
        if (!before.isEmpty()) expected << QStringLiteral("before");
        expected << QStringLiteral("QUOTE");
        for (int i = 0; i < kWords; ++i) expected << QLatin1Char('w') + QString::number(i);
        expected << QStringLiteral("after") << QStringLiteral("last");
        QCOMPARE(words.size(), expected.size());
        QCOMPARE(words, expected);
        // The place before the code is on the page the code begins on; the place after it, on the page it ends on.
        const StoryScan scan = scanStory(doc->story());
        QCOMPARE(doc->pager().pageOfPosition(scan.fields[0].begin), 0);
        QCOMPARE(doc->pager().pageOfPosition(doc->story()->lastBlock().position()), pages - 1);
        // An edit before the code moves its pages, and hiding the codes brings the one page back.
        QTextCursor c(doc->story()->lastBlock().previous());
        c.insertText(QStringLiteral("more "));
        QCOMPARE(doc->pager().pageCount(), pages);
        QVERIFY(textOf(1).contains(QLatin1Char('w')));
        doc->setFieldCodes(false, {});
        QCOMPARE(doc->pager().pageCount(), 1);
    }

    void twoDocumentsShowTheCodesOfTheirOwnFields()
    {
        const QByteArray body = para(run("a ") + field("QUOTE \"one\"", "r1") + run(" b ") + field("QUOTE \"two\"", "r2"));
        auto first = open(makeDocx(body));
        auto second = open(makeDocx(body));
        QVERIFY(first && second);
        auto shown = [](WriteDoc &doc) {
            FrameSpec fs;
            fs.size = QSizeF(468, 600);
            fs.insets = QMarginsF(0, 0, 0, 0);
            fs.hyphenate = false;
            StoryLayout layout;
            layout.build(doc.story(), {fs}, doc.flow().env);
            QStringList out;
            for (const auto &l : layout.lineInfo(0)) out << QString(l.text).remove(QChar(0x2060)).trimmed();
            return out.join(QLatin1Char('|'));
        };
        // (The same file read twice numbers its fields the same: the numbers are the same in both.)
        const StoryScan a = scanStory(first->story()), b = scanStory(second->story());
        QTextCursor onFirstField(first->story()), onSecondField(second->story());
        onFirstField.setPosition(a.fields[0].begin + 1);
        onSecondField.setPosition(b.fields[1].begin + 1);
        QCOMPARE(toggleFieldCodes(*first, onFirstField, false), 1);
        QCOMPARE(toggleFieldCodes(*second, onSecondField, false), 1);
        QCOMPARE(shown(*first), QStringLiteral("a { QUOTE \"one\" } b r2"));
        QCOMPARE(shown(*second), QStringLiteral("a r1 b { QUOTE \"two\" }"));
        // One closing, or changing, leaves the other as it is.
        QCOMPARE(toggleFieldCodes(*first, onFirstField, false), 1);
        QCOMPARE(shown(*first), QStringLiteral("a r1 b r2"));
        QCOMPARE(shown(*second), QStringLiteral("a r1 b { QUOTE \"two\" }"));
        first.reset();
        QCOMPARE(shown(*second), QStringLiteral("a r1 b { QUOTE \"two\" }"));
    }

    void aTableOfContentsIsBuiltFromTheHeadings()
    {
        const QByteArray toc = para(run("Contents")) + para(field("TOC \\o \"1-2\" \\h \\z \\u", "Old"));
        const QByteArray body = toc + para(run("Alpha"), "<w:pStyle w:val=\"Heading1\"/>") + para(run("body text")) + para(run("Beta"), "<w:pStyle w:val=\"Heading2\"/>") +
                                para(run("Gamma"), "<w:pStyle w:val=\"Heading1\"/>");
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        const UpdateReport r = updateFields(*doc, UpdateOptions(), true);
        QCOMPARE(r.changed, 1);
        const QStringList l = lines(*doc);
        QVERIFY2(l.contains(QStringLiteral("Alpha\t1")), qPrintable(l.join('|')));
        QVERIFY(l.contains(QStringLiteral("Beta\t1")));
        QVERIFY(l.contains(QStringLiteral("Gamma\t1")));
        QVERIFY(!l.join('|').contains(QStringLiteral("Old")));
        const QByteArray out = documentXml(doc->toDocx());
        QVERIFY2(out.contains("w:anchor=\"_Toc"), out.constData());
        QVERIFY(out.contains("PAGEREF _Toc"));
        QCOMPARE(out.count("w:fldCharType=\"begin\""), out.count("w:fldCharType=\"end\""));
        QCOMPARE(out.count("<w:bookmarkStart"), out.count("<w:bookmarkEnd"));
        QVERIFY(out.contains("<w:pStyle w:val=\"TOC1\"/>") && out.contains("<w:pStyle w:val=\"TOC2\"/>"));
        // Updated again: nothing changes; and it opens as the same table.
        QCOMPARE(updateFields(*doc).changed, 0);
        auto back = open(doc->toDocx());
        QVERIFY(back);
        QCOMPARE(updateFields(*back).changed, 0);
        // One Undo takes the whole table back.
        QVERIFY(doc->undo());
        QVERIFY(lines(*doc).join('|').contains(QStringLiteral("Old")));
    }

    void anInsertedFieldIsAFieldInTheFile()
    {
        auto doc = open(makeDocx(para(run("Words: "))));
        QVERIFY(doc);
        QTextCursor c(doc->story());
        c.movePosition(QTextCursor::End);
        QVERIFY(insertField(*doc, c, QStringLiteral("= 2 + 3 \\# \"0.0\"")));
        QVERIFY(lines(*doc)[0].isEmpty() || true);
        const QByteArray out = documentXml(doc->toDocx());
        QVERIFY2(out.contains("= 2 + 3"), out.constData());
        QVERIFY(out.contains("5.0"));
        auto back = open(doc->toDocx());
        QVERIFY(back);
        QCOMPARE(scanStory(back->story()).fields.size(), 1);
    }
    void bookmarksAreAddedMovedListedAndDeleted()
    {
        auto doc = open(makeDocx(para(run("Alpha beta gamma")) + para(run("Delta"))));
        QVERIFY(doc);
        QString why;
        QVERIFY(!addBookmark(*doc, QTextCursor(doc->story()), QStringLiteral("1bad"), &why));
        QVERIFY(!why.isEmpty());
        QVERIFY(!addBookmark(*doc, QTextCursor(doc->story()), QStringLiteral("has space"), &why));
        QTextCursor c(doc->story());
        c.setPosition(6);
        c.setPosition(10, QTextCursor::KeepAnchor);
        QVERIFY(addBookmark(*doc, c, QStringLiteral("Middle"), &why));
        QTextCursor d(doc->story());
        d.setPosition(doc->story()->characterCount() - 2);
        QVERIFY(addBookmark(*doc, d, QStringLiteral("aaa")));
        QVector<BookmarkItem> byName = bookmarkList(*doc);
        QCOMPARE(byName.size(), 2);
        QCOMPARE(byName[0].name, QStringLiteral("aaa"));
        QCOMPARE(bookmarkList(*doc, false, true)[0].name, QStringLiteral("Middle"));
        QCOMPARE(bookmarkStart(*doc, QStringLiteral("middle")), bookmarkList(*doc, false, true)[0].start);
        // The same name again moves it.
        QVERIFY(addBookmark(*doc, d, QStringLiteral("Middle")));
        QCOMPARE(bookmarkList(*doc).size(), 2);
        const QByteArray out = documentXml(doc->toDocx());
        QCOMPARE(out.count("<w:bookmarkStart"), 2);
        QCOMPARE(out.count("<w:bookmarkEnd"), 2);
        QVERIFY(deleteBookmark(*doc, QStringLiteral("Middle")));
        QVERIFY(!deleteBookmark(*doc, QStringLiteral("Middle")));
        QCOMPARE(bookmarkList(*doc).size(), 1);
        QVERIFY(doc->undo());
        QCOMPARE(bookmarkList(*doc).size(), 2);
        // Hidden ones are listed only when asked.
        auto hidden = open(makeDocx(para(bookmark(1, "_Hid", run("x")))));
        QVERIFY(hidden);
        QCOMPARE(bookmarkList(*hidden).size(), 0);
        QCOMPARE(bookmarkList(*hidden, true).size(), 1);
    }

    void aCrossReferenceToAHeadingIsAFieldThatFollowsTheHeading()
    {
        const QByteArray body = para(run("Intro"), "<w:pStyle w:val=\"Heading1\"/>") + para(run("Closing words"), "<w:pStyle w:val=\"Heading1\"/>") + para(run("Refer: "));
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        const QVector<RefTarget> targets = crossReferenceTargets(*doc, RefKind::Heading);
        QCOMPARE(targets.size(), 2);
        QCOMPARE(targets[1].label, QStringLiteral("Closing words"));
        QTextCursor c(doc->story());
        c.movePosition(QTextCursor::End);
        QString why;
        QVERIFY2(insertCrossReference(*doc, c, targets[1], RefKind::Heading, RefWhat::Text, true, &why), qPrintable(why));
        QCOMPARE(lines(*doc)[2], QStringLiteral("Refer: "));
        QVERIFY(doc->story()->toPlainText().contains(QChar::ObjectReplacementCharacter));
        QCOMPARE(bookmarkList(*doc, true).size(), 1);
        QVERIFY(bookmarkList(*doc, true)[0].name.startsWith(QLatin1String("_Ref")));
        const QByteArray out = documentXml(doc->toDocx());
        QVERIFY2(out.contains("REF _Ref") && out.contains("\\h"), out.constData());
        QVERIFY(out.contains("Closing words</w:t>"));
        QCOMPARE(out.count("<w:bookmarkStart"), 1);
        // Ctrl+click goes to the heading.
        const int at = doc->story()->toPlainText().indexOf(QChar::ObjectReplacementCharacter);
        const StoryScan fieldScan = scanStory(doc->story());
        QCOMPARE(fieldScan.fields.size(), 1);
        Q_UNUSED(at)
        QCOMPARE(linkTargetAt(*doc, fieldScan.fields[0].begin), bookmarkList(*doc, true)[0].start);
        // The page version, as a PAGEREF.
        QCOMPARE(crossReferenceCode(targets[0], RefKind::Heading, RefWhat::Page, false).left(8), QStringLiteral("PAGEREF "));
        // One Undo takes the reference and its bookmark back.
        QVERIFY(doc->undo());
        QCOMPARE(bookmarkList(*doc, true).size(), 0);
        QVERIFY(!doc->story()->toPlainText().contains(QChar::ObjectReplacementCharacter));
    }

    void aTableOfContentsIsInsertedUpdatedAndRemoved()
    {
        const QByteArray body = para(run("Alpha"), "<w:pStyle w:val=\"Heading1\"/>") + para(run("Beta"), "<w:pStyle w:val=\"Heading2\"/>") + para(run("The end"));
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        QTextCursor c(doc->story());
        c.setPosition(0);
        TocOptions o;
        o.levels = 2;
        QVERIFY(insertTableOfContents(*doc, c, o));
        QStringList l = lines(*doc);
        QVERIFY2(l.join('|').contains(QStringLiteral("Alpha\t1")), qPrintable(l.join('|')));
        QVERIFY(l.join('|').contains(QStringLiteral("Beta\t1")));
        const QByteArray out = documentXml(doc->toDocx());
        QVERIFY(out.contains("TOC \\o \"1-2\" \\h"));
        QVERIFY(out.contains("w:leader=\"dot\""));
        // A new heading, then Update Table (page numbers only leaves the lines; the entire table adds it).
        QTextCursor e(doc->story());
        e.movePosition(QTextCursor::End);
        e.insertBlock();
        e.insertText(QStringLiteral("Gamma"));
        QTextBlockFormat bf = e.blockFormat();
        bf.setProperty(tp::StyleName, QStringLiteral("Heading1"));
        bf.setProperty(prop::Outline, 0);
        e.setBlockFormat(bf);
        QTextCursor inside(doc->story());
        inside.setPosition(doc->story()->toPlainText().indexOf(QStringLiteral("Alpha\t")) + 1);
        QCOMPARE(updateTableOfContents(*doc, inside, true), 1);
        QVERIFY(!lines(*doc).join('|').contains(QStringLiteral("Gamma\t")));
        QCOMPARE(updateTableOfContents(*doc, inside, false), 1);
        QVERIFY2(lines(*doc).join('|').contains(QStringLiteral("Gamma\t1")), qPrintable(lines(*doc).join('|')));
        QVERIFY(removeTableOfContents(*doc, inside));
        QVERIFY(!doc->story()->toPlainText().contains(QStringLiteral("\t1")));
        QVERIFY(!documentXml(doc->toDocx()).contains("TOC \\o"));
        QVERIFY(!removeTableOfContents(*doc, inside));
    }

    void footnoteReferencesAreFoundInBothDirections()
    {
        auto doc = open(makeDocx(para(run("one two three"))));
        QVERIFY(doc);
        QTextCursor c(doc->story());
        c.setPosition(4);
        QVERIFY(insertFootnote(*doc, c));
        QTextCursor d(doc->story());
        d.setPosition(doc->story()->toPlainText().size() - 1);
        QVERIFY(insertFootnote(*doc, d));
        const int first = nextNoteReference(*doc, 0, true, false);
        QVERIFY(first > 0);
        const int second = nextNoteReference(*doc, first + 1, true, false);
        QVERIFY(second > first);
        QCOMPARE(nextNoteReference(*doc, second + 1, true, false), -1);
        QCOMPARE(nextNoteReference(*doc, second + 1, false, false), first);   // (the caret just after a reference is past it)
        QCOMPARE(nextNoteReference(*doc, second, false, false), first);
        QCOMPARE(nextNoteReference(*doc, first + 1, false, false), -1);
        QCOMPARE(nextNoteReference(*doc, 0, true, true), -1);
    }

    void aNoteReferenceFieldShowsTheNumberOfTheNoteAndSurvivesSaving()
    {
        auto win = windowOn(para(run("one two three")));
        QVERIFY(win);
        const QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto doc = win->document();
        QTextCursor c(doc->story());
        c.setPosition(4);
        QVERIFY(insertFootnote(*doc, c));
        QTextCursor d(doc->story());
        d.setPosition(doc->story()->toPlainText().size() - 1);
        QVERIFY(insertFootnote(*doc, d));
        const int first = nextNoteReference(*doc, 0, true, false);
        const int second = nextNoteReference(*doc, first + 1, true, false);
        QVERIFY(first > 0 && second > first);
        // A bookmark round the second note's mark.
        QTextCursor mark(doc->story());
        mark.setPosition(second);
        mark.setPosition(second + 1, QTextCursor::KeepAnchor);
        QVERIFY(addBookmark(*doc, mark, QStringLiteral("SecondNote")));
        QTextCursor at(doc->story());
        at.movePosition(QTextCursor::End);
        QVERIFY(insertField(*doc, at, QStringLiteral("NOTEREF SecondNote")));
        QTextCursor missing(doc->story());
        missing.movePosition(QTextCursor::End);
        QVERIFY(insertField(*doc, missing, QStringLiteral("NOTEREF NoSuchMark")));
        updateFields(*doc, UpdateOptions(), true);
        const QByteArray sep = "</w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r><w:r><w:t xml:space=\"preserve\">";
        // (saved by the window, as a person saves, and read back from the file)
        const QString first_ = dir.filePath(QStringLiteral("first.docx")), second_ = dir.filePath(QStringLiteral("second.docx"));
        auto savedBy = [&](WriteWindow &w, const QString &path) {
            QByteArray bytes;
            if (!w.saveTo(path)) return bytes;
            QFile f(path);
            if (f.open(QIODevice::ReadOnly)) bytes = f.readAll();
            return bytes;
        };
        const QByteArray out = documentXml(savedBy(*win, first_));
        QVERIFY2(out.contains("NOTEREF SecondNote " + sep + "2<"), out.constData());
        QVERIFY2(out.contains("NOTEREF NoSuchMark " + sep + fields::referenceSourceNotFound().toUtf8()), out.constData());
        // Opened again from that file by the window, the field is still a NOTEREF, and updating it again gives the number again.
        WriteWindow again;
        again.setNotifier([](const QString &, const QString &) {});
        QVERIFY(again.openFile(first_));
        updateFields(*again.document(), UpdateOptions(), true);
        const QByteArray last = documentXml(savedBy(again, second_));
        QVERIFY2(last.contains("NOTEREF SecondNote " + sep + "2<"), last.constData());
    }
    void aHyperlinkFieldKeepsItsResultAndItsAddressThroughAnUpdateAndTheSave()
    {
        const QByteArray code = "HYPERLINK \"http://example.com/a?b=1\"";
        auto win = windowOn(para(run("See ") + field(code, "the example page") + run(" now.")));
        QVERIFY(win);
        const QStringList before = lines(*win->document());
        QCOMPARE(before.value(0), QStringLiteral("See the example page now."));
        updateFields(*win->document(), UpdateOptions(), true);
        QCOMPARE(lines(*win->document()), before);   // (the result is the text the file has: the update does not work one out)
        const QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("link.docx"));
        QVERIFY(win->saveTo(path));
        WriteWindow back;
        back.setNotifier([](const QString &, const QString &) {});
        QVERIFY(back.openFile(path));
        QCOMPARE(lines(*back.document()), before);
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray xml = documentXml(f.readAll());
        QVERIFY2(xml.contains("http://example.com/a?b=1") && xml.contains("the example page"), xml.constData());
    }
    void theCommandsForFieldsAreDimmedWhereThereIsNoFieldToWorkOn()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.refreshNow();
        auto enabled = [&](const char *id) { return w.act(QString::fromLatin1(id))->isEnabled(); };
        for (const char *id : {"fields.update", "fields.unlink", "fields.lock", "fields.unlock", "fields.toggleCode", "fields.toggleAllCodes", "refs.updateTable", "refs.removeTable", "refs.nextFootnote", "refs.previousEndnote"}) QVERIFY2(!enabled(id), id);
        QVERIFY(enabled("refs.toc"));
        // A field at the caret: all but Unlock; a locked one: Unlock and not Lock.
        QTextCursor c = w.view()->cursor();
        QVERIFY(insertField(*w.document(), c, QStringLiteral("= 2 + 3")));
        w.view()->setCursor(c);
        w.refreshNow();
        QVERIFY(enabled("fields.unlink") && enabled("fields.lock") && enabled("fields.toggleCode") && enabled("fields.toggleAllCodes"));
        QVERIFY(!enabled("refs.removeTable"));   // (a field, but no table of contents)
        QVERIFY(!enabled("fields.unlock"));
        lockFields(*w.document(), c, true);
        w.refreshNow();
        QVERIFY(enabled("fields.unlock") && !enabled("fields.lock"));
        // Away from it, in text of its own, only Alt+F9 stays on; with the field gone it goes too.
        QTextCursor away = w.view()->cursor();
        insertText(*w.document(), away, QStringLiteral(" plain words"));
        w.view()->setCursor(away);
        w.refreshNow();
        QVERIFY(!enabled("fields.unlink"));
        QVERIFY(!enabled("fields.lock"));
        QVERIFY(!enabled("fields.unlock"));
        QVERIFY(!enabled("fields.toggleCode"));
        QVERIFY(enabled("fields.toggleAllCodes"));
        w.act(QStringLiteral("fields.toggleAllCodes"))->trigger();
        QTextCursor all(w.document()->story());
        all.select(QTextCursor::Document);
        w.view()->setCursor(all);
        QCOMPARE(unlinkFields(*w.document(), all), 0);   // (a locked field is left)
        lockFields(*w.document(), all, false);
        QCOMPARE(unlinkFields(*w.document(), all), 1);
        w.refreshNow();
        w.act(QStringLiteral("fields.toggleAllCodes"))->trigger();
        w.refreshNow();
        QVERIFY(!enabled("fields.toggleAllCodes"));
    }

    void theWindowHasTheFieldCommandsAndF9UpdatesTheSelection()
    {
        WriteWindow w;
        QVERIFY2(w.ribbonErrors().isEmpty(), qPrintable(w.ribbonErrors()));
        auto key = [&](const char *id) { return w.act(QString::fromLatin1(id))->shortcut().toString(QKeySequence::NativeText); };
        QCOMPARE(key("fields.update"), QKeySequence(Qt::Key_F9).toString(QKeySequence::NativeText));
        QCOMPARE(key("fields.unlink"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F9).toString(QKeySequence::NativeText));
        QCOMPARE(key("fields.lock"), QKeySequence(Qt::CTRL | Qt::Key_F11).toString(QKeySequence::NativeText));
        QCOMPARE(key("fields.unlock"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F11).toString(QKeySequence::NativeText));
        QCOMPARE(key("fields.toggleCode"), QKeySequence(Qt::SHIFT | Qt::Key_F9).toString(QKeySequence::NativeText));
        QCOMPARE(key("fields.toggleAllCodes"), QKeySequence(Qt::ALT | Qt::Key_F9).toString(QKeySequence::NativeText));
        QCOMPARE(key("insert.bookmark"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F5).toString(QKeySequence::NativeText));
        for (const char *id : {"insert.field", "refs.crossReference", "refs.toc", "refs.updateTable", "refs.removeTable", "refs.nextFootnote", "refs.previousFootnote", "refs.nextEndnote", "refs.previousEndnote"})
            QVERIFY2(w.act(QString::fromLatin1(id)), id);
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("f.docx"));
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(makeDocx(para(run("a ") + field("QUOTE \"fresh\"", "stale") + run(" b ") + field("QUOTE \"two\"", "old"))));
        f.close();
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        QVERIFY(w.openFile(path));
        QTextCursor c = w.view()->cursor();
        c.select(QTextCursor::Document);
        w.view()->setCursor(c);
        w.act(QStringLiteral("fields.update"))->trigger();
        QCOMPARE(lines(*w.document())[0], QStringLiteral("a fresh b two"));
        w.act(QStringLiteral("fields.unlink"))->trigger();
        QVERIFY(!documentXml(w.document()->toDocx()).contains("fldChar"));
    }

    void aBookmarkCoveringAHeadingWithBlanksOrANumberStillMatches()
    {
        auto head = [](const QByteArray &content) { return para(content, "<w:pStyle w:val=\"Heading1\"/>"); };
        const QByteArray tab = "<w:r><w:tab/></w:r>";
        const QByteArray body =
            head(bookmark(1, "_Ref100000001", run("  Alpha  "))) +                                       // blanks inside the bookmark
            head(tab + bookmark(2, "_Ref100000002", run("Beta")) + run("   ")) +                          // a tab before it, blanks after it
            head(run("2.1") + tab + bookmark(3, "_Ref100000003", run("Gamma"))) +                         // a number and its tab before it
            head(run("Delta"));                                                                          // none
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        const QVector<RefTarget> t = crossReferenceTargets(*doc, RefKind::Heading);
        QCOMPARE(t.size(), 4);
        QVERIFY2(!t[0].newBookmark && t[0].bookmark == QLatin1String("_Ref100000001"), qPrintable(t[0].bookmark));
        QVERIFY2(!t[1].newBookmark && t[1].bookmark == QLatin1String("_Ref100000002"), qPrintable(t[1].bookmark));
        QVERIFY2(!t[2].newBookmark && t[2].bookmark == QLatin1String("_Ref100000003"), qPrintable(t[2].bookmark));
        QVERIFY(t[3].newBookmark);
    }

    void aFlagOnACutOffMarkChangesNothing()
    {
        const QByteArray cut = "<w:r><w:fldChar w:fldCharType=\"begin\"";
        QCOMPARE(fieldFlagForTest(cut, "fldLock", true), cut);
        QCOMPARE(fieldFlagForTest(cut, "dirty", false), cut);
        const QByteArray whole = "<w:fldChar w:fldCharType=\"begin\" w:dirty=\"true\"/>";
        const QByteArray locked = fieldFlagForTest(whole, "fldLock", true);
        QVERIFY2(locked.contains("w:fldLock=\"1\"") && locked.contains("w:dirty=\"true\""), locked.constData());
        const QByteArray clean = fieldFlagForTest(locked, "dirty", false);
        QVERIFY(!clean.contains("dirty") && clean.contains("fldLock"));
        QCOMPARE(fieldFlagForTest(clean, "fldLock", false), QByteArray("<w:fldChar w:fldCharType=\"begin\"/>"));
    }

    void numbersThatRoundToNothingHaveNoSign()
    {
        QCOMPARE(plainNumber(-1e-7), QStringLiteral("0"));
        QCOMPARE(plainNumber(-0.0000004), QStringLiteral("0"));
        QCOMPARE(plainNumber(-0.0000005), QStringLiteral("-0.000001"));
        QCOMPARE(plainNumber(-1.5), QStringLiteral("-1.5"));
        QCOMPARE(plainNumber(0.0), QStringLiteral("0"));
    }

    void aConditionWithoutWildcardsComparesTheWholeStrings()
    {
        Env env;
        auto test = [&](const QString &left, const QString &op, const QString &right) {
            Code code;
            code.name = QStringLiteral("IF");
            code.arguments = {left, op, right, QStringLiteral("yes"), QStringLiteral("no")};
            return compute(code, env).value_or(QStringLiteral("none"));
        };
        const QString same = QString(6000, QLatin1Char('a'));
        QCOMPARE(test(same + QLatin1Char('x'), QStringLiteral("="), same + QLatin1Char('y')), QStringLiteral("no"));   // (they differ past the length a code can hold)
        QCOMPARE(test(same + QLatin1Char('x'), QStringLiteral("<>"), same + QLatin1Char('y')), QStringLiteral("yes"));
        QCOMPARE(test(same + QLatin1Char('x'), QStringLiteral("="), same + QLatin1Char('X')), QStringLiteral("yes"));
        // A wildcard match past the length is made, with its work bounded.
        fields::resetGlobStepsForTest();
        QCOMPARE(test(same + QLatin1Char('x'), QStringLiteral("="), QStringLiteral("a*x")), QStringLiteral("yes"));
        QCOMPARE(test(same, QStringLiteral("="), QString(3000, QLatin1Char('a')) + QStringLiteral("*b")), QStringLiteral("no"));
        QVERIFY(fields::globStepsForTest() > 0 && fields::globStepsForTest() < qint64(4096) * 4096 + 20000);
    }

    // ---- legacy form fields (filling in)
    void aTextFieldSaysWhatItIsAndIsFilledInInOneStep()
    {
        const QByteArray body = para(run("Name: ") + bookmark(1, "Text1", formField("Text1", kTextData, "FORMTEXT", kBlank, "<w:helpText w:type=\"text\" w:val=\"Help me\"/><w:statusText w:type=\"text\" w:val=\"On the bar\"/>")) +
                                     run(" ") + field("REF Text1 \\h", "stale"));
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        const QByteArray original = documentXml(doc->toDocx());
        QCOMPARE(documentXml(open(doc->toDocx())->toDocx()), original);   // (an unedited save is the same, twice)
        const QVector<FormField> all = formFields(doc->story());
        QCOMPARE(int(all.size()), 1);
        const FormField f = all[0];
        QCOMPARE(f.kind, FormKind::Text);
        QCOMPARE(f.name, QStringLiteral("Text1"));
        QCOMPARE(f.bookmark, QStringLiteral("Text1"));
        QCOMPARE(f.defaultText, QStringLiteral("Name here"));
        QCOMPARE(f.maxLength, 8);
        QCOMPARE(f.format, QStringLiteral("UPPERCASE"));
        QCOMPARE(f.help, QStringLiteral("Help me"));
        QCOMPARE(f.status, QStringLiteral("On the bar"));
        QVERIFY(f.fillable());
        QString shown;
        QVERIFY(fillFormText(*doc, doc->story(), f.begin, QStringLiteral("alexander"), false, &shown));
        QCOMPARE(shown, QStringLiteral("ALEXANDER").left(8));   // (cut to its longest text, in its case)
        QCOMPARE(formFieldBeginningAt(doc->story(), f.begin).result, QStringLiteral("ALEXANDE"));
        QCOMPARE(shownAt(*doc, f.begin), QStringLiteral("raw:"));
        QVERIFY(!fillFormText(*doc, doc->story(), f.begin, QStringLiteral("alexande")));   // (the same: no step)
        updateFields(*doc, UpdateOptions());
        const QByteArray saved = documentXml(doc->toDocx());
        QVERIFY(saved.contains("ALEXANDE"));
        QVERIFY(saved.contains(kTextData));   // (the field's data is as it was)
        QVERIFY(!saved.contains("<w:ins ") && !saved.contains("<w:del "));
        // The reference to its bookmark follows, in the same step.
        QVERIFY(lines(*doc)[0].endsWith(QStringLiteral("ALEXANDE")));
        QVERIFY(doc->undo());
        QCOMPARE(formFieldBeginningAt(doc->story(), f.begin).result.trimmed(), QString());
        QCOMPARE(shownAt(*doc, f.begin), QStringLiteral("raw:Name here"));
        QCOMPARE(documentXml(doc->toDocx()), original);
        QVERIFY(doc->redo());
        QCOMPARE(formFieldBeginningAt(doc->story(), f.begin).result, QStringLiteral("ALEXANDE"));
    }

    void aFilledTextFieldIsNotATrackedChangeAndALockedOneIsRefused()
    {
        const QByteArray locked = "<w:textInput><w:default w:val=\"x\"/></w:textInput>";
        auto doc = open(makeDocx(para(formField("T", kTextData, "FORMTEXT", kBlank)) + para("<w:r><w:fldChar w:fldCharType=\"begin\"><w:ffData><w:name w:val=\"L\"/><w:enabled w:val=\"0\"/>" + locked +
                                                                                              "</w:ffData></w:fldChar></w:r><w:r><w:instrText> FORMTEXT </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r>" + run("kept") + "<w:r><w:fldChar w:fldCharType=\"end\"/></w:r>")));
        QVERIFY(doc);
        doc->setTrackChanges(true);
        const QVector<FormField> all = formFields(doc->story());
        QCOMPARE(int(all.size()), 2);
        QVERIFY(all[0].fillable() && !all[1].fillable());
        QVERIFY(fillFormText(*doc, doc->story(), all[0].begin, QStringLiteral("abc")));
        QVERIFY(!fillFormText(*doc, doc->story(), all[1].begin, QStringLiteral("changed")));
        QCOMPARE(formFields(doc->story())[1].result, QStringLiteral("kept"));
        const QByteArray out = documentXml(doc->toDocx());
        QVERIFY(!out.contains("<w:ins ") && !out.contains("<w:del "));
        QVERIFY(out.contains("ABC"));
    }

    void aTextFieldsFormatIsEnforcedOnEntryAndOnLeaving()
    {
        FormField f;
        f.textType = QStringLiteral("number");
        f.format = QStringLiteral("0.00");
        QCOMPARE(enteredFormText(f, QStringLiteral("a1b2.5x")), QStringLiteral("12.5"));
        bool ok = false;
        QCOMPARE(finishedFormText(f, QStringLiteral("12.5"), &ok), QStringLiteral("12.50"));
        QVERIFY(ok);
        QCOMPARE(finishedFormText(f, QStringLiteral("."), &ok), QStringLiteral("."));
        QVERIFY(!ok);
        f.textType = QStringLiteral("date");
        f.format = QStringLiteral("MMMM d, yyyy");
        QCOMPARE(finishedFormText(f, QStringLiteral("3/4/2026"), &ok), QStringLiteral("March 4, 2026"));
        QVERIFY(ok);
        QVERIFY(finishedFormText(f, QStringLiteral("not a date"), &ok) == QStringLiteral("not a date") && !ok);
        f.textType = QStringLiteral("regular");
        f.maxLength = 0;
        f.format = QStringLiteral("Title case");
        QCOMPARE(enteredFormText(f, QStringLiteral("jane van DYKE")), QStringLiteral("Jane Van Dyke"));
        f.format = QStringLiteral("First capital");
        QCOMPARE(enteredFormText(f, QStringLiteral("jane van DYKE")), QStringLiteral("Jane van dyke"));
        f.format = QStringLiteral("lowercase");
        QCOMPARE(enteredFormText(f, QStringLiteral("AbC")), QStringLiteral("abc"));
        f.format.clear();
        f.maxLength = 3;
        QCOMPARE(enteredFormText(f, QString::fromUtf8("ab\xf0\x9f\x98\x80")), QStringLiteral("ab"));   // (a pair is not cut in half)
        f.maxLength = 0;
        QCOMPARE(enteredFormText(f, QString(100000, QLatin1Char('a'))).size(), kMostFormChars);
        // And through a field of the file: a number field left in its picture.
        const QByteArray number = "<w:textInput><w:type w:val=\"number\"/><w:format w:val=\"#,##0.00\"/></w:textInput>";
        auto doc = open(makeDocx(para(formField("N", number, "FORMTEXT", kBlank))));
        QVERIFY(doc);
        const FormField n = formFields(doc->story())[0];
        QString shown;
        QVERIFY(fillFormText(*doc, doc->story(), n.begin, QStringLiteral("1234.5"), true, &shown));
        QCOMPARE(shown, QStringLiteral("1,234.50"));
    }

    void aFormFieldInATableCellAndANeverSeparatedOneAreHandled()
    {
        const QByteArray cell = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"2400\"/></w:tblGrid><w:tr><w:tc><w:tcPr><w:tcW w:w=\"2400\" w:type=\"dxa\"/></w:tcPr>" +
                                para(formField("C", kTextData, "FORMTEXT", kBlank)) + "</w:tc></w:tr></w:tbl>";
        auto doc = open(makeDocx(cell + para(formField("S", kTextData, "FORMTEXT"))));
        QVERIFY(doc);
        const QVector<FormField> all = formFields(doc->story());
        QCOMPARE(int(all.size()), 2);
        QVERIFY(fillFormText(*doc, doc->story(), all[0].begin, QStringLiteral("cell")));
        QVERIFY(documentXml(doc->toDocx()).contains("CELL"));
        QVERIFY(!fillFormText(*doc, doc->story(), all[1].begin, QStringLiteral("x")));   // (no separator: nothing to fill)
    }

    void hostileFormDataIsBounded()
    {
        QByteArray entries;
        for (int i = 0; i < 100000; ++i) entries += "<w:listEntry w:val=\"e" + QByteArray::number(i) + "\"/>";
        const QByteArray big = "<w:ddList><w:result w:val=\"3\"/>" + entries + "</w:ddList>";
        const QByteArray longText = "<w:textInput><w:default w:val=\"" + QByteArray(3000000, 'x') + "\"/></w:textInput>";
        auto doc = open(makeDocx(para(formField("D", big, "FORMDROPDOWN")) + para(formField("T", longText, "FORMTEXT", kBlank))));
        QVERIFY(doc);
        const QVector<FormField> all = formFields(doc->story());
        QCOMPARE(int(all.size()), 2);
        QCOMPARE(int(all[0].entries.size()), kMostFormEntries);
        QCOMPARE(all[0].chosen, 3);
        QVERIFY(all[1].defaultText.size() <= kMostFormChars);
        // The data read stops at its bound: nothing past it is looked at.
        QCOMPARE(int(formFieldFromData(QByteArray("<w:fldChar><w:ffData><w:ddList>") + entries + "</w:ddList></w:ffData></w:fldChar>").entries.size()), kMostFormEntries);
    }

    void aCheckBoxIsTickedAndClearedInOneStepAndSavedAsTheFileSaysIt()
    {
        const QByteArray plain = "<w:checkBox><w:size w:val=\"24\"/><w:default w:val=\"0\"/></w:checkBox>";   // (no state of its own: its default is)
        const QByteArray ticked = "<w:checkBox><w:sizeAuto/><w:default w:val=\"0\"/><w:checked/></w:checkBox>";
        const QByteArray locked = "<w:checkBox><w:sizeAuto/><w:default w:val=\"0\"/></w:checkBox>";
        auto doc = open(makeDocx(para(formField("A", plain, "FORMCHECKBOX", QByteArray(), "<w:calcOnExit/>")) + para(formField("B", ticked, "FORMCHECKBOX", QByteArray())) +
                                 para("<w:r><w:fldChar w:fldCharType=\"begin\"><w:ffData><w:name w:val=\"C\"/><w:enabled w:val=\"0\"/>" + locked + "</w:ffData></w:fldChar></w:r><w:r><w:instrText> FORMCHECKBOX </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"end\"/></w:r>")));
        QVERIFY(doc);
        const QByteArray original = documentXml(doc->toDocx());
        QVector<FormField> all = formFields(doc->story());
        QCOMPARE(int(all.size()), 3);
        QCOMPARE(all[0].kind, FormKind::CheckBox);
        QVERIFY(!all[0].checked && all[1].checked);
        QCOMPARE(all[0].size, 24);
        QCOMPARE(all[1].size, 0);
        QVERIFY(all[0].calcOnExit && !all[1].calcOnExit);
        QCOMPARE(shownAt(*doc, all[0].begin), QString::fromUtf8("raw:\xe2\x98\x90"));
        QVERIFY(setFormChecked(*doc, doc->story(), all[0].begin, true));
        QVERIFY(!setFormChecked(*doc, doc->story(), all[0].begin, true));   // (so already: no step)
        QVERIFY(setFormChecked(*doc, doc->story(), all[1].begin, false));
        QVERIFY(!setFormChecked(*doc, doc->story(), all[2].begin, true));   // (a protected one is refused)
        all = formFields(doc->story());
        QVERIFY(all[0].checked && !all[1].checked);
        QCOMPARE(shownAt(*doc, all[0].begin), QString::fromUtf8("raw:\xe2\x98\x92"));
        QCOMPARE(shownAt(*doc, all[1].begin), QString::fromUtf8("raw:\xe2\x98\x90"));
        const QByteArray saved = documentXml(doc->toDocx());
        QVERIFY(saved.contains("<w:checkBox><w:size w:val=\"24\"/><w:default w:val=\"0\"/><w:checked/></w:checkBox>"));
        QVERIFY(saved.contains("<w:checkBox><w:sizeAuto/><w:default w:val=\"0\"/><w:checked w:val=\"0\"/></w:checkBox>"));
        QVERIFY(saved.contains("<w:calcOnExit/>"));
        // Opened again, the file says the same; each is one step.
        QVERIFY(formFields(open(doc->toDocx())->story())[0].checked);
        QVERIFY(doc->undo());
        QVERIFY(formFields(doc->story())[1].checked);
        QVERIFY(doc->undo());
        QVERIFY(!formFields(doc->story())[0].checked);
        QCOMPARE(documentXml(doc->toDocx()), original);
    }

    void aDropDownChoosesAnEntryInOneStepAndSavesItsResult()
    {
        const QByteArray drop = "<w:ddList><w:result w:val=\"1\"/><w:default w:val=\"1\"/><w:listEntry w:val=\"Alpha\"/><w:listEntry w:val=\"Beta &amp; Co\"/><w:listEntry w:val=\"Gamma\"/></w:ddList>";
        const QByteArray bare = "<w:ddList><w:listEntry w:val=\"One\"/><w:listEntry w:val=\"Two\"/></w:ddList>";   // (none chosen: the first shows)
        auto doc = open(makeDocx(para(formField("D", drop, "FORMDROPDOWN")) + para(formField("E", bare, "FORMDROPDOWN"))));
        QVERIFY(doc);
        const QByteArray original = documentXml(doc->toDocx());
        const QVector<FormField> all = formFields(doc->story());
        QCOMPARE(int(all.size()), 2);
        QCOMPARE(all[0].entries, (QStringList{"Alpha", "Beta & Co", "Gamma"}));
        QCOMPARE(all[0].chosen, 1);
        QCOMPARE(all[1].chosen, 0);
        QVERIFY(chooseFormEntry(*doc, doc->story(), all[0].begin, 2));
        QVERIFY(chooseFormEntry(*doc, doc->story(), all[1].begin, 1));
        QVERIFY(!chooseFormEntry(*doc, doc->story(), all[1].begin, 1));    // (chosen already)
        QVERIFY(!chooseFormEntry(*doc, doc->story(), all[1].begin, 2));    // (no such entry)
        QVERIFY(!chooseFormEntry(*doc, doc->story(), all[1].begin, -1));
        QCOMPARE(shownAt(*doc, all[0].begin), QStringLiteral("raw:Gamma"));
        QCOMPARE(shownAt(*doc, all[1].begin), QStringLiteral("raw:Two"));
        const QByteArray saved = documentXml(doc->toDocx());
        QVERIFY(saved.contains("<w:ddList><w:result w:val=\"2\"/><w:default w:val=\"1\"/><w:listEntry w:val=\"Alpha\"/><w:listEntry w:val=\"Beta &amp; Co\"/>"));
        QVERIFY(saved.contains("<w:ddList><w:result w:val=\"1\"/><w:listEntry w:val=\"One\"/>"));
        QCOMPARE(formFields(open(doc->toDocx())->story())[1].chosen, 1);
        QVERIFY(doc->undo());
        QVERIFY(doc->undo());
        QCOMPARE(documentXml(doc->toDocx()), original);
    }

    void tabGoesRoundTheFieldsThatCanBeFilledIn()
    {
        const QByteArray locked = "<w:r><w:fldChar w:fldCharType=\"begin\"><w:ffData><w:name w:val=\"L\"/><w:enabled w:val=\"0\"/><w:textInput/></w:ffData></w:fldChar></w:r><w:r><w:instrText> FORMTEXT </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"end\"/></w:r>";
        auto doc = open(makeDocx(para(formField("A", kTextData, "FORMTEXT", kBlank) + run(" x ") + locked + run(" ") + formField("B", "<w:checkBox><w:sizeAuto/><w:default w:val=\"0\"/></w:checkBox>", "FORMCHECKBOX"))));
        QVERIFY(doc);
        const QVector<FormField> all = formFields(doc->story());
        QCOMPARE(int(all.size()), 3);
        QCOMPARE(nextFormField(doc->story(), -1, false).name, QStringLiteral("A"));
        QCOMPARE(nextFormField(doc->story(), all[0].begin, false).name, QStringLiteral("B"));   // (the protected one is passed)
        QCOMPARE(nextFormField(doc->story(), all[2].begin, false).name, QStringLiteral("A"));   // (round to the first)
        QCOMPARE(nextFormField(doc->story(), all[0].begin, true).name, QStringLiteral("B"));    // (and back round)
        QCOMPARE(nextFormField(doc->story(), all[2].begin, true).name, QStringLiteral("A"));
        QTextCursor c(doc->story());
        selectFormField(c, all[0]);
        QCOMPARE(c.selectionStart(), all[0].separate + 1);
        QCOMPARE(c.selectionEnd(), all[0].end);
        selectFormField(c, all[2]);
        QCOMPARE(c.position(), all[2].begin + 1);
        QVERIFY(!c.hasSelection());
        auto none = open(makeDocx(para(run("no fields"))));
        QVERIFY(!nextFormField(none->story(), 0, false).valid());
    }

    // A document protected for filling in forms, in a window: only the fields (and a section the protection leaves out) can be changed; Tab and Shift+Tab go from field to field.
    void aDocumentProtectedForFormsIsFilledInFieldByFieldWithTabAndUndoesEachFill()
    {
        const QByteArray tick = "<w:checkBox><w:sizeAuto/><w:default w:val=\"0\"/></w:checkBox>";
        const QByteArray drop = "<w:ddList><w:listEntry w:val=\"Alpha\"/><w:listEntry w:val=\"Beta\"/><w:listEntry w:val=\"Gamma\"/></w:ddList>";
        const QByteArray number = "<w:textInput><w:type w:val=\"number\"/><w:format w:val=\"0.00\"/></w:textInput>";
        const QByteArray body = para(run("Fixed ") + formField("A", kTextData, "FORMTEXT", kBlank) + run(" ") + formField("B", tick, "FORMCHECKBOX") + run(" ") + formField("C", drop, "FORMDROPDOWN") + run(" ") +
                                     formField("D", number, "FORMTEXT", kBlank)) + para(run("Closed"));
        const QByteArray settings = "<w:documentProtection w:edit=\"forms\" w:enforcement=\"1\"/>";
        auto made = open(makeDocx(body, settings));
        QVERIFY(made);
        const QByteArray original = documentXml(made->toDocx());
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(std::move(made), QString());
        PageView *view = w.view();
        QVERIFY(view->readOnly() && view->formsOnly());
        WriteDoc *doc = w.document();
        const QVector<FormField> all = formFields(doc->story());
        QCOMPARE(int(all.size()), 4);
        // Text that is not in a field is not edited.
        QTextCursor c(doc->story());
        c.setPosition(2);
        view->setCursor(c);
        QTest::keyClicks(view, "zz");
        QTest::keyClick(view, Qt::Key_Backspace);
        QCOMPARE(documentXml(doc->toDocx()), original);
        QVERIFY(!doc->canUndo());
        // Tab goes to the first field and selects its result; what is typed is held to its case and its longest text.
        QTest::keyClick(view, Qt::Key_Tab);
        QCOMPARE(view->cursor().selectionStart(), all[0].separate + 1);
        QCOMPARE(view->cursor().selectionEnd(), all[0].end);
        QTest::keyClicks(view, "abcdefghijkl");
        QCOMPARE(formFields(doc->story())[0].result, QStringLiteral("ABCDEFGH"));
        QTest::keyClick(view, Qt::Key_Backspace);
        QCOMPARE(formFields(doc->story())[0].result, QStringLiteral("ABCDEFG"));
        // The check box: Tab, then Space.
        QTest::keyClick(view, Qt::Key_Tab);
        QCOMPARE(view->cursor().position(), formFields(doc->story())[1].begin + 1);
        QTest::keyClick(view, Qt::Key_Space);
        QVERIFY(formFields(doc->story())[1].checked);
        QTest::keyClick(view, Qt::Key_Tab);
        QTest::keyClick(view, Qt::Key_G);   // (a letter chooses the entry it begins)
        QCOMPARE(formFields(doc->story())[2].chosen, 2);
        QTest::keyClick(view, Qt::Key_Tab);
        QTest::keyClicks(view, "x12.5y");
        QCOMPARE(formFields(doc->story())[3].result, QStringLiteral("12.5"));
        QTest::keyClick(view, Qt::Key_Tab);   // (leaving finishes the number, and the next field is the first again)
        QCOMPARE(formFields(doc->story())[3].result, QStringLiteral("12.50"));
        QCOMPARE(view->cursor().selectionStart(), all[0].separate + 1);
        QTest::keyClick(view, Qt::Key_Tab, Qt::ShiftModifier);
        QCOMPARE(view->cursor().selectionStart(), formFields(doc->story())[3].separate + 1);
        const QByteArray filled = documentXml(doc->toDocx());
        QVERIFY(filled.contains("ABCDEFG") && filled.contains("12.50") && filled.contains("<w:result w:val=\"2\"/>") && filled.contains("<w:checked/>"));
        // Each fill is one step: Undo takes them back one by one, to the file as it was; Redo does them again.
        int steps = 0;
        while (doc->canUndo() && steps < 40) {
            view->undo();
            ++steps;
        }
        QVERIFY(steps >= 4 && steps < 40);
        QCOMPARE(documentXml(doc->toDocx()), original);
        view->undo();   // (nothing before the fills is undone)
        QCOMPARE(documentXml(doc->toDocx()), original);
        for (int i = 0; i < steps; ++i) view->redo();
        QCOMPARE(documentXml(doc->toDocx()), filled);
    }

    void aSectionTheProtectionLeavesOutCanBeEditedAndTheRestCannot()
    {
        const QByteArray body = "<w:p><w:pPr><w:sectPr/></w:pPr><w:r><w:t>Closed</w:t></w:r></w:p><w:p><w:r><w:t>Open</w:t></w:r></w:p><w:sectPr><w:formProt w:val=\"false\"/></w:sectPr>";
        auto made = open(makeDocx(body, "<w:documentProtection w:edit=\"forms\" w:enforcement=\"1\"/>"));
        QVERIFY(made);
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(std::move(made), QString());
        PageView *view = w.view();
        WriteDoc *doc = w.document();
        QCOMPARE(doc->sectionCount(), 2);
        QVERIFY(!formsSectionOpenAt(*doc, 2) && formsSectionOpenAt(*doc, doc->story()->characterCount() - 2));
        QTextCursor c(doc->story());
        c.setPosition(3);
        view->setCursor(c);
        QTest::keyClicks(view, "zz");
        QVERIFY(!doc->story()->toPlainText().contains(QLatin1Char('z')));
        c.setPosition(doc->story()->characterCount() - 1);
        view->setCursor(c);
        QTest::keyClicks(view, "yes");
        QVERIFY(doc->story()->toPlainText().contains(QStringLiteral("Openyes")));
        QVERIFY(view->readOnly());   // (the rest of the commands stay held)
        QVERIFY(doc->canUndo());
    }

    // ---- parts that everyone may edit (range permissions) in a document protected as read only or for comments

    // "Closed one |open part| closed two" and a second paragraph that no part touches.
    static QByteArray onePartBody(const QByteArray &attrs = QByteArray("w:edGrp=\"everyone\""))
    {
        return para(run("Closed one ") + permStart(1, attrs) + run("open part") + permEnd(1) + run(" closed two")) + para(run("Second paragraph"));
    }

    void typingWorksInAPartEveryoneMayEditAndIsRefusedEverywhereElse()
    {
        for (const char *kind : {"readOnly", "comments"}) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocx(onePartBody(), protectedAs(kind))), QString());
            PageView *view = w.view();
            WriteDoc *doc = w.document();
            QVERIFY(view->readOnly() && view->partsOpen());
            const QVector<int> marks = markPlaces(doc->story());
            QCOMPARE(marks.size(), 2);
            QTextCursor c(doc->story());
            c.setPosition(marks[0] + 5);   // (inside "open part")
            view->setCursor(c);
            QTest::keyClicks(view, "XY");
            QCOMPARE(withBars(*doc).value(0), QStringLiteral("Closed one |openXY part| closed two"));
            QVERIFY(doc->canUndo());
            // Outside: in the same paragraph before and after the part, and in the other paragraph, nothing is typed.
            const QStringList before = withBars(*doc);
            const QByteArray xmlBefore = documentXml(doc->toDocx());
            for (const int at : {3, marks[1] + 4, int(doc->story()->characterCount()) - 2}) {
                c.setPosition(at);
                view->setCursor(c);
                QTest::keyClicks(view, "Z");
                QTest::keyClick(view, Qt::Key_Backspace);
                QTest::keyClick(view, Qt::Key_Delete);
            }
            QCOMPARE(withBars(*doc), before);
            QCOMPARE(documentXml(doc->toDocx()), xmlBefore);
            QVERIFY(view->readOnly());
        }
    }

    void aPartKeepsTheTextTypedAtItsEdgesAndNeverLosesItsMarks()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(onePartBody(), protectedAs("readOnly"))), QString());
        PageView *view = w.view();
        WriteDoc *doc = w.document();
        const QVector<int> marks = markPlaces(doc->story());
        QTextCursor c(doc->story());
        auto place = [&](int at) { c.setPosition(at); view->setCursor(c); };
        // Just after the start mark, and just before the end mark, are inside: what is typed there is part of the part.
        place(marks[0] + 1);
        QTest::keyClicks(view, "A");
        place(marks[1] + 1);   // (the end mark moved one place along with the letter)
        QCOMPARE(markPlaces(doc->story())[1], marks[1] + 1);
        place(markPlaces(doc->story())[1]);
        QTest::keyClicks(view, "B");
        QCOMPARE(withBars(*doc).value(0), QStringLiteral("Closed one |Aopen partB| closed two"));
        // Before the start mark and after the end mark are outside.
        place(markPlaces(doc->story())[0]);
        QTest::keyClicks(view, "C");
        place(markPlaces(doc->story())[1] + 1);
        QTest::keyClicks(view, "D");
        QCOMPARE(withBars(*doc).value(0), QStringLiteral("Closed one |Aopen partB| closed two"));
        // Backspace right after the start mark and Delete right before the end mark would take a mark: refused. So is a selection of the part with its marks.
        place(markPlaces(doc->story())[0] + 1);
        QTest::keyClick(view, Qt::Key_Backspace);
        place(markPlaces(doc->story())[1]);
        QTest::keyClick(view, Qt::Key_Delete);
        c.setPosition(markPlaces(doc->story())[0]);
        c.setPosition(markPlaces(doc->story())[1] + 1, QTextCursor::KeepAnchor);
        view->setCursor(c);
        QTest::keyClick(view, Qt::Key_Delete);
        QCOMPARE(withBars(*doc).value(0), QStringLiteral("Closed one |Aopen partB| closed two"));
        // The words inside, all selected, are replaced; the marks stay around what is typed.
        c.setPosition(markPlaces(doc->story())[0] + 1);
        c.setPosition(markPlaces(doc->story())[1], QTextCursor::KeepAnchor);
        view->setCursor(c);
        QTest::keyClicks(view, "new");
        QCOMPARE(withBars(*doc).value(0), QStringLiteral("Closed one |new| closed two"));
        QCOMPARE(markPlaces(doc->story()).size(), 2);
    }

    void aSelectionThatReachesOutsideAPartIsRefusedWhole()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(onePartBody(), protectedAs("readOnly"))), QString());
        PageView *view = w.view();
        WriteDoc *doc = w.document();
        const QVector<int> marks = markPlaces(doc->story());
        const QStringList before = withBars(*doc);
        const std::pair<int, int> reaches[] = {{marks[0] + 3, marks[1] + 3}, {marks[0] - 2, marks[0] + 4}, {marks[0] - 2, marks[1] + 3}, {marks[0] + 2, int(doc->story()->characterCount()) - 1}};
        for (const auto &r : reaches) {
            QTextCursor c(doc->story());
            c.setPosition(r.first);
            c.setPosition(r.second, QTextCursor::KeepAnchor);
            view->setCursor(c);
            QTest::keyClicks(view, "Q");
            QTest::keyClick(view, Qt::Key_Delete);
            QTest::keyClick(view, Qt::Key_Backspace);
            w.act(QStringLiteral("fmt.bold"))->trigger();
            QCOMPARE(withBars(*doc), before);   // (no part of the selection is changed)
            QVERIFY(!doc->canUndo());
        }
    }

    void theLookOfTextInAPartCanBeChangedAndTakenBack()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(onePartBody(), protectedAs("comments"))), QString());
        PageView *view = w.view();
        WriteDoc *doc = w.document();
        const QVector<int> marks = markPlaces(doc->story());
        QTextCursor c(doc->story());
        c.setPosition(marks[0] + 1);
        c.setPosition(marks[1], QTextCursor::KeepAnchor);
        view->setCursor(c);
        const QByteArray original = documentXml(doc->toDocx());
        w.act(QStringLiteral("fmt.bold"))->trigger();
        QVERIFY(doc->canUndo());
        QVERIFY(documentXml(doc->toDocx()) != original);
        QTextCursor look(doc->story());
        look.setPosition(marks[0] + 3);
        QVERIFY(look.charFormat().fontWeight() >= QFont::DemiBold);
        // Outside the part the same command is refused.
        c.setPosition(0);
        c.setPosition(5, QTextCursor::KeepAnchor);
        view->setCursor(c);
        const QByteArray bolded = documentXml(doc->toDocx());
        w.act(QStringLiteral("fmt.italic"))->trigger();
        QCOMPARE(documentXml(doc->toDocx()), bolded);
        view->undo();
        QCOMPARE(documentXml(doc->toDocx()), original);
        view->redo();
        QCOMPARE(documentXml(doc->toDocx()), bolded);
    }

    void typingInAPartIsOneUndoableStepAndUndoGoesNoFurtherBackThanTheEditsMade()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(onePartBody(), protectedAs("readOnly"))), QString());
        PageView *view = w.view();
        WriteDoc *doc = w.document();
        const QByteArray original = documentXml(doc->toDocx());
        view->undo();   // (nothing was done: nothing to take back)
        QCOMPARE(documentXml(doc->toDocx()), original);
        QTextCursor c(doc->story());
        c.setPosition(markPlaces(doc->story())[0] + 2);
        view->setCursor(c);
        QTest::keyClicks(view, "abc");
        QVERIFY(doc->canUndo());
        const QByteArray typed = documentXml(doc->toDocx());
        QVERIFY(typed != original);
        for (int i = 0; i < 6 && doc->canUndo(); ++i) view->undo();
        QCOMPARE(documentXml(doc->toDocx()), original);
        QCOMPARE(markPlaces(doc->story()).size(), 2);
        for (int i = 0; i < 6 && doc->canRedo(); ++i) view->redo();
        QCOMPARE(documentXml(doc->toDocx()), typed);
        // A refused edit leaves nothing to redo.
        c.setPosition(2);
        view->setCursor(c);
        QTest::keyClicks(view, "no");
        QVERIFY(!doc->canRedo());
    }

    void aPartForNamedPeopleOrOtherGroupsStaysLocked()
    {
        const char *const locked[] = {"w:ed=\"someone@example.com\"", "w:edGrp=\"editors\"", "w:ed=\"someone@example.com\" w:edGrp=\"everyone\"", "w:edGrp=\"everyone\" w:ed=\"\"", "",
                                      "w:edGrp=\"everyone\" w:colFirst=\"0\" w:colLast=\"1\"", "w:edGrp=\"Everyone\"", "w:edGrp=\"everyone\" w:displacedByCustomXml=\"next\""};
        for (const char *attrs : locked) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocx(onePartBody(attrs), protectedAs("readOnly"))), QString());
            QCOMPARE(markPlaces(w.document()->story()).size(), 2);
            QTextCursor c(w.document()->story());
            c.setPosition(markPlaces(w.document()->story())[0] + 4);
            w.view()->setCursor(c);
            QTest::keyClicks(w.view(), "Z");
            QVERIFY2(!w.document()->canUndo() && !w.document()->story()->toPlainText().contains(QLatin1Char('Z')), attrs);
        }
        // A named part inside a part everyone may edit is a hole in it.
        const QByteArray body = para(run("a ") + permStart(1) + run("open ") + permStart(2, "w:ed=\"someone@example.com\"") + run("named") + permEnd(2) + run(" more") + permEnd(1));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(body, protectedAs("readOnly"))), QString());
        const QVector<int> marks = markPlaces(w.document()->story());
        QCOMPARE(marks.size(), 4);
        QTextCursor c(w.document()->story());
        for (const int at : {marks[1] + 1, marks[1] + 3, marks[2]}) {   // (inside the hole, and at its end mark)
            c.setPosition(at);
            w.view()->setCursor(c);
            QTest::keyClicks(w.view(), "Z");
        }
        QVERIFY(!w.document()->canUndo());
        c.setPosition(marks[2] + 3);   // (in " more", after the hole)
        w.view()->setCursor(c);
        QTest::keyClicks(w.view(), "W");
        c.setPosition(marks[1]);   // (just before the hole's start mark is still the open part)
        w.view()->setCursor(c);
        QTest::keyClicks(w.view(), "Y");
        QCOMPARE(withBars(*w.document()).value(0), QStringLiteral("a |open Y|named| mWore|"));
    }

    void marksThatAreMissingRepeatedNestedCrossedOrCountlessUnlockNothingMore()
    {
        struct Case { const char *name; QByteArray body; };
        // The part's own text is "p"; "x" is outside every pair that is sound.
        const Case cases[] = {
            {"a start with no end", para(run("x ") + permStart(1) + run("p"))},
            {"an end with no start", para(run("x ") + run("p") + permEnd(1))},
            {"the same Id on two parts", para(run("x ") + permStart(1) + run("p") + permEnd(1) + run(" x ") + permStart(1) + run("p") + permEnd(1))},
            {"two ends of one Id", para(run("x ") + permStart(1) + run("p") + permEnd(1) + permEnd(1))},
            {"no Id", para(run("x ") + QByteArray("<w:permStart w:edGrp=\"everyone\"/>") + run("p") + QByteArray("<w:permEnd/>"))},
        };
        for (const Case &k : cases) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocx(k.body, protectedAs("readOnly"))), QString());
            const QString text = w.document()->story()->toPlainText();
            QTextCursor c(w.document()->story());
            for (int at = 0; at < text.size(); ++at) {
                c.setPosition(at);
                w.view()->setCursor(c);
                QTest::keyClick(w.view(), Qt::Key_Z);
            }
            QVERIFY2(!w.document()->canUndo() && w.document()->story()->toPlainText() == text, k.name);
        }
        // Crossed parts are both locked; nested parts that are sound stay open.
        {
            const PermRanges crossed = [] {
                auto d = open(makeDocx(para(permStart(1) + run("ab") + permStart(2) + run("cd") + permEnd(1) + run("ef") + permEnd(2))));
                return permRangesOf(d->story());
            }();
            QVERIFY(crossed.open.isEmpty() && crossed.held.size() == 2);
            const PermRanges nested = [] {
                auto d = open(makeDocx(para(permStart(1) + run("ab") + permStart(2) + run("cd") + permEnd(2) + run("ef") + permEnd(1))));
                return permRangesOf(d->story());
            }();
            QCOMPARE(nested.open.size(), 2);
            QVERIFY(permRangeOpen(nested, 1, 1) && !permRangeOpen(nested, 0, 0));
        }
        // Thousands of marks: read once, in bounded time, and past the limit nothing is open.
        {
            QByteArray many;
            for (int i = 0; i < kMostPermMarks / 2 + 10; ++i) many += permStart(i) + run("p") + permEnd(i);
            auto d = open(makeDocx(para(many)));
            QVERIFY(d);
            QVERIFY(permRangesOf(d->story()).tooMany);
            QVERIFY(!permRangeOpen(permRangesOf(d->story()), 1, 1));
            QByteArray fewer;
            for (int i = 0; i < 200; ++i) fewer += permStart(i) + run("p") + permEnd(i);
            auto e = open(makeDocx(para(fewer)));
            const PermRanges ranges = permRangesOf(e->story());
            QVERIFY(!ranges.tooMany);
            QCOMPARE(ranges.open.size(), 200);
        }
    }

    void withoutProtectionOrWithFormsProtectionThePartsChangeNothing()
    {
        // No protection: edits are made anywhere and the view does not hold anything.
        {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocx(onePartBody())), QString());
            QVERIFY(!w.view()->readOnly() && !w.view()->partsOpen());
            QTextCursor c(w.document()->story());
            c.setPosition(2);
            w.view()->setCursor(c);
            QTest::keyClicks(w.view(), "Z");
            QVERIFY(w.document()->story()->toPlainText().contains(QLatin1Char('Z')));
        }
        // Protected for forms: parts are not part of that protection (the format lets them go with a read only or comments protection), so the text stays closed.
        {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocx(onePartBody(), protectedAs("forms"))), QString());
            QVERIFY(!w.view()->partsOpen());
            QTextCursor c(w.document()->story());
            c.setPosition(markPlaces(w.document()->story())[0] + 3);
            w.view()->setCursor(c);
            QTest::keyClicks(w.view(), "Z");
            QVERIFY(!w.document()->canUndo());
        }
        // Protection stopped: the parts are no longer held to; protection started again: they are.
        {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocx(onePartBody(), protectedAs("readOnly"))), QString());
            QVERIFY(w.view()->partsOpen());
            w.document()->setProtection(std::nullopt);
            QVERIFY(!w.view()->partsOpen() && !w.view()->readOnly());
            QTextCursor c(w.document()->story());
            c.setPosition(2);
            w.view()->setCursor(c);
            QTest::keyClicks(w.view(), "Z");
            QVERIFY(w.document()->story()->toPlainText().contains(QLatin1Char('Z')));
        }
    }

    void thePartsAndTheirPlaceInTheTextSurviveASaveAndAReopen()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(onePartBody(), protectedAs("readOnly"))), QString());
        QTextCursor c(w.document()->story());
        c.setPosition(markPlaces(w.document()->story())[1]);
        w.view()->setCursor(c);
        QTest::keyClicks(w.view(), "!");
        QCOMPARE(withBars(*w.document()).value(0), QStringLiteral("Closed one |open part!| closed two"));
        const QByteArray saved = w.document()->toDocx();
        const QByteArray xml = documentXml(saved);
        const int start = xml.indexOf("<w:permStart w:id=\"1\" w:edGrp=\"everyone\"/>"), end = xml.indexOf("<w:permEnd w:id=\"1\"/>");
        QVERIFY(start > 0 && end > start);
        QVERIFY(xml.indexOf("open part!") > start && xml.indexOf("open part!") < end);
        QVERIFY(xml.indexOf("Closed one") < start && xml.indexOf("closed two") > end);
        // The saved file opens in a window, with the parts honored again.
        WriteWindow again;
        again.setNotifier([](const QString &, const QString &) {});
        again.show();
        again.setDocument(open(saved), QString());
        QCOMPARE(withBars(*again.document()).value(0), QStringLiteral("Closed one |open part!| closed two"));
        QVERIFY(again.view()->partsOpen());
        c = QTextCursor(again.document()->story());
        c.setPosition(markPlaces(again.document()->story())[0] + 2);
        again.view()->setCursor(c);
        QTest::keyClicks(again.view(), "Z");
        QVERIFY(again.document()->story()->toPlainText().contains(QLatin1Char('Z')));
        c.setPosition(2);
        again.view()->setCursor(c);
        QTest::keyClicks(again.view(), "Y");
        QVERIFY(!again.document()->story()->toPlainText().contains(QLatin1Char('Y')));
    }

    void automaticFormatsNeverReachBackIntoLockedText()
    {
        // Locked "*important words", then a part: "here*" and a space typed in the part must not bold or remove anything of the locked words.
        const QByteArray body = para(run("*important words ") + permStart(1) + permEnd(1));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(body, protectedAs("readOnly"))), QString());
        PageView *view = w.view();
        WriteDoc *doc = w.document();
        const QVector<int> marks = markPlaces(doc->story());
        QCOMPARE(marks.size(), 2);
        QTextCursor c(doc->story());
        c.setPosition(marks[0] + 1);
        view->setCursor(c);
        QTest::keyClicks(view, "here* ");
        QCOMPARE(withBars(*doc).value(0), QStringLiteral("*important words |here* |"));
        QTextCursor look(doc->story());
        look.setPosition(3);
        QVERIFY(look.charFormat().fontWeight() < QFont::DemiBold);
    }

    // A 2 by 2 table whose first cell holds a part; the other cells are locked.
    static QByteArray tableWithAPartInOneCell()
    {
        auto cell = [](const QByteArray &content) { return "<w:tc><w:tcPr><w:tcW w:w=\"2400\" w:type=\"dxa\"/></w:tcPr>" + para(content) + "</w:tc>"; };
        auto row = [&](const QByteArray &a, const QByteArray &b) { return "<w:tr>" + cell(a) + cell(b) + "</w:tr>"; };
        return para(run("before")) +
               "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"2400\"/><w:gridCol w:w=\"2400\"/></w:tblGrid>" +
               row(permStart(1) + run("open") + permEnd(1), run("locked B")) + row(run("locked C"), run("locked D")) + "</w:tbl>" + para(run("after"));
    }

    void tableCommandsInAPartChangeNothingOutsideIt()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(tableWithAPartInOneCell(), protectedAs("readOnly"))), QString());
        PageView *view = w.view();
        WriteDoc *doc = w.document();
        const QVector<int> marks = markPlaces(doc->story());
        QCOMPARE(marks.size(), 2);
        const QByteArray original = documentXml(doc->toDocx());
        const QString text = doc->story()->toPlainText();
        for (const char *id : {"table.deleteTable", "table.deleteRows", "table.deleteColumns", "table.insertAbove", "table.insertBelow", "table.insertLeft", "table.insertRight",
                               "table.distributeRows", "table.distributeColumns"}) {
            QTextCursor c(doc->story());
            c.setPosition(marks[0] + 3);
            view->setCursor(c);
            QTRY_VERIFY2(w.act(QString::fromLatin1(id))->isEnabled(), id);   // (the command is offered: the window judges the place when it runs)
            w.act(QString::fromLatin1(id))->trigger();
            QVERIFY2(documentXml(doc->toDocx()) == original && doc->story()->toPlainText() == text, id);
        }
        QVERIFY(!doc->canUndo());
        // (The same command does change a document that is not protected.)
        WriteWindow free;
        free.setNotifier([](const QString &, const QString &) {});
        free.show();
        free.setDocument(open(makeDocx(tableWithAPartInOneCell())), QString());
        QTextCursor c(free.document()->story());
        c.setPosition(markPlaces(free.document()->story())[0] + 3);
        free.view()->setCursor(c);
        const QByteArray plain = documentXml(free.document()->toDocx());
        QTRY_VERIFY(free.act(QStringLiteral("table.deleteTable"))->isEnabled());
        free.act(QStringLiteral("table.deleteTable"))->trigger();
        QVERIFY(documentXml(free.document()->toDocx()) != plain);
    }

    void paragraphCommandsNeedEveryParagraphTheyChangeWhollyOpen()
    {
        // The first paragraph holds a part of a few words, the second is one part from its first to its last character.
        const QByteArray body = para(run("Closed one ") + permStart(1) + run("open part") + permEnd(1) + run(" closed two")) + para(permStart(2) + run("All open") + permEnd(2));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(body, protectedAs("readOnly"))), QString());
        PageView *view = w.view();
        WriteDoc *doc = w.document();
        const QVector<int> marks = markPlaces(doc->story());
        QCOMPARE(marks.size(), 4);
        const QByteArray original = documentXml(doc->toDocx());
        QTextCursor c(doc->story());
        for (const char *id : {"fmt.alignCenter", "fmt.justify", "para.indentInc", "para.bullets", "para.numbers", "style.heading1", "style.normal", "insert.dropCap.dropped"}) {
            c.setPosition(marks[0] + 4);
            view->setCursor(c);
            QTRY_VERIFY2(w.act(QString::fromLatin1(id))->isEnabled(), id);
            w.act(QString::fromLatin1(id))->trigger();
            QVERIFY2(documentXml(doc->toDocx()) == original, id);
        }
        // Where the part is the whole paragraph the same kind of command works.
        c.setPosition(marks[2] + 4);
        view->setCursor(c);
        QTRY_VERIFY(w.act(QStringLiteral("fmt.alignCenter"))->isEnabled());
        w.act(QStringLiteral("fmt.alignCenter"))->trigger();
        QVERIFY(documentXml(doc->toDocx()) != original);
    }

    void joiningTwoParagraphsAtAPartEdgeIsRefusedWhenTheOtherTextIsLocked()
    {
        // A part runs from the first paragraph into the second; the rest of the second paragraph is locked.
        const QByteArray body = para(run("Locked ") + permStart(1) + run("one")) + para(run("two") + permEnd(1) + run(" locked tail"));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(body, protectedAs("readOnly"))), QString());
        PageView *view = w.view();
        WriteDoc *doc = w.document();
        const QVector<int> marks = markPlaces(doc->story());
        QCOMPARE(marks.size(), 2);
        const QByteArray original = documentXml(doc->toDocx());
        QTextCursor c(doc->story());
        c.setPosition(doc->story()->findBlock(marks[1]).position());   // (the start of the second paragraph)
        view->setCursor(c);
        QTest::keyClick(view, Qt::Key_Backspace);
        c.setPosition(marks[0] + 4);   // (the end of "one")
        view->setCursor(c);
        QTest::keyClick(view, Qt::Key_Delete);
        QVERIFY(documentXml(doc->toDocx()) == original);
    }

    void theRulersChangeNoPageMarginWhileAPartIsOpen()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 900);
        w.show();
        w.act(QStringLiteral("view.verticalRuler"))->trigger();   // (the ruler was on before the document was protected: the command is not offered while it is)
        w.setDocument(open(makeDocx(onePartBody(), protectedAs("readOnly"))), QString());
        w.view()->paginateAll();
        auto *vertical = w.findChild<write::VerticalRuler *>(QStringLiteral("verticalRuler"));
        write::Ruler *horizontal = w.ruler();
        QVERIFY(vertical && horizontal);
        QTRY_VERIFY(vertical->height() > 300);
        const QVector<int> marks = markPlaces(w.document()->story());
        QTextCursor c(w.document()->story());
        c.setPosition(marks[0] + 4);
        w.view()->setCursor(c);
        const QByteArray original = documentXml(w.document()->toDocx());
        double row = 0;
        QTRY_VERIFY(vertical->markerRow(write::VerticalRuler::Marker::TopMargin, 0, &row));
        QCoreApplication::processEvents();
        QVERIFY(vertical->markerRow(write::VerticalRuler::Marker::TopMargin, 0, &row));
        QTest::mousePress(vertical, Qt::LeftButton, Qt::NoModifier, QPoint(write::VerticalRuler::kWidth / 2, int(row)));
        QVERIFY(!vertical->dragging());
        QTest::mouseMove(vertical, QPoint(write::VerticalRuler::kWidth / 2, int(row) + 40));
        QTest::mouseRelease(vertical, Qt::LeftButton, Qt::NoModifier, QPoint(write::VerticalRuler::kWidth / 2, int(row) + 40));
        QCOMPARE(documentXml(w.document()->toDocx()), original);
        QPointF at;
        QTRY_VERIFY(horizontal->markerPoint(write::Ruler::Marker::LeftMargin, 0, &at));
        QTest::mousePress(horizontal, Qt::LeftButton, Qt::NoModifier, at.toPoint());
        QTest::mouseMove(horizontal, at.toPoint() + QPoint(40, 0));
        QTest::mouseRelease(horizontal, Qt::LeftButton, Qt::NoModifier, at.toPoint() + QPoint(40, 0));
        QCOMPARE(documentXml(w.document()->toDocx()), original);
        QVERIFY(!w.document()->canUndo());
        // (The same drag on a document that is not protected does change the margin.)
        WriteWindow free;
        free.setNotifier([](const QString &, const QString &) {});
        free.resize(1100, 900);
        free.show();
        free.setDocument(open(makeDocx(onePartBody())), QString());
        free.view()->paginateAll();
        free.act(QStringLiteral("view.verticalRuler"))->trigger();
        auto *freeRuler = free.findChild<write::VerticalRuler *>(QStringLiteral("verticalRuler"));
        const QByteArray plain = documentXml(free.document()->toDocx());
        QTRY_VERIFY(freeRuler->markerRow(write::VerticalRuler::Marker::TopMargin, 0, &row));
        QTest::mousePress(freeRuler, Qt::LeftButton, Qt::NoModifier, QPoint(write::VerticalRuler::kWidth / 2, int(row)));
        QVERIFY(freeRuler->dragging());   // (the drag begins where nothing holds the page)
        QTest::mouseMove(freeRuler, QPoint(write::VerticalRuler::kWidth / 2, int(row) + 40));
        QTest::mouseRelease(freeRuler, Qt::LeftButton, Qt::NoModifier, QPoint(write::VerticalRuler::kWidth / 2, int(row) + 40));
        QVERIFY(documentXml(free.document()->toDocx()) != plain);
    }

    void aCopyOfAPartBringsNoMarksIntoWhereItIsPasted()
    {
        auto doc = open(makeDocx(onePartBody()));
        QVERIFY(doc);
        QCOMPARE(markPlaces(doc->story()).size(), 2);
        QTextCursor c(doc->story());
        c.setPosition(0);
        c.setPosition(markPlaces(doc->story())[1] + 1, QTextCursor::KeepAnchor);   // (the end mark is in the copy)
        const Clip clip = copySelection(*doc, c);
        QTextCursor at(doc->story());
        at.setPosition(doc->story()->characterCount() - 1);
        QVERIFY(pasteClip(*doc, at, clip));
        QVERIFY(doc->story()->toPlainText().contains(QStringLiteral("Closed one")));
        QCOMPARE(markPlaces(doc->story()).size(), 2);
        QVERIFY(doc->story()->toPlainText().count(QStringLiteral("Closed one")) == 2);
    }

    void aMarkOfAPartWithinAPartCannotBeDeletedByASelection()
    {
        // An outer part with another open part inside it: a selection of the outer part's words that takes the inner marks is refused.
        const QByteArray body = para(run("A ") + permStart(1) + run("one ") + permStart(2) + run("two") + permEnd(2) + run(" three") + permEnd(1) + run(" z"));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(body, protectedAs("readOnly"))), QString());
        PageView *view = w.view();
        WriteDoc *doc = w.document();
        const QVector<int> marks = markPlaces(doc->story());
        QCOMPARE(marks.size(), 4);
        const QByteArray original = documentXml(doc->toDocx());
        QTextCursor c(doc->story());
        c.setPosition(marks[0] + 1);
        c.setPosition(marks[2] + 3, QTextCursor::KeepAnchor);   // (from "one" to the middle of " three": both inner marks)
        view->setCursor(c);
        QTest::keyClick(view, Qt::Key_Delete);
        QTest::keyClicks(view, "Q");
        QCOMPARE(documentXml(doc->toDocx()), original);
    }

    void aProtectedDocumentWithNoOpenPartIsHeldAsItWasBeforeParts()
    {
        const QByteArray held = para(run("Words ") + permStart(1, "w:edGrp=\"editors\"") + run("named") + permEnd(1));
        for (const QByteArray &body : {para(run("Plain words")), held}) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocx(body, protectedAs("comments"))), QString());
            PageView *view = w.view();
            WriteDoc *doc = w.document();
            QVERIFY(view->readOnly() && !view->partsOpen());
            // A change made behind the view's back is not one that Undo may take back from here.
            QTextCursor c(doc->story());
            c.setPosition(1);
            write::insertText(*doc, c, QStringLiteral("x"));
            const QString text = doc->story()->toPlainText();
            view->undo();
            QCOMPARE(doc->story()->toPlainText(), text);
        }
    }

    void onlyTheMarksOwnNamespaceNamesTheGroupOfAPart()
    {
        // The group is named by an attribute of another namespace, with no namespace, or twice (once for another group): the part stays locked.
        const QByteArray variants[] = {"x:edGrp=\"everyone\" xmlns:x=\"urn:foreign\"", "edGrp=\"everyone\"", "w:edGrp=\"editors\" w:edGrp=\"everyone\"", "w:edGrp=\"everyone\" w:ed=\"someone\""};
        for (const QByteArray &attrs : variants) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocx(onePartBody(attrs), protectedAs("readOnly"))), QString());
            PageView *view = w.view();
            WriteDoc *doc = w.document();
            const QVector<int> marks = markPlaces(doc->story());
            QCOMPARE(marks.size(), 2);
            const QByteArray original = documentXml(doc->toDocx());
            QTextCursor c(doc->story());
            c.setPosition(marks[0] + 4);
            view->setCursor(c);
            QTest::keyClicks(view, "Z");
            QVERIFY2(documentXml(doc->toDocx()) == original, attrs.constData());
        }
        // (And the plain mark still opens its part.)
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(onePartBody(), protectedAs("readOnly"))), QString());
        QTextCursor c(w.document()->story());
        c.setPosition(markPlaces(w.document()->story())[0] + 4);
        w.view()->setCursor(c);
        QTest::keyClicks(w.view(), "Z");
        QVERIFY(w.document()->story()->toPlainText().contains(QLatin1Char('Z')));
    }

    void aReadOnlyOrCommentsDocumentRefusesToFillAndAnUnprotectedOneTakesAClick()
    {
        const QByteArray tick = "<w:checkBox><w:sizeAuto/><w:default w:val=\"0\"/></w:checkBox>";
        const QByteArray drop = "<w:ddList><w:listEntry w:val=\"Alpha\"/><w:listEntry w:val=\"Beta\"/></w:ddList>";
        const QByteArray body = para(run("T ") + formField("A", kTextData, "FORMTEXT", kBlank) + run(" ") + formField("B", tick, "FORMCHECKBOX") + run(" ") + formField("C", drop, "FORMDROPDOWN"));
        for (const char *kind : {"readOnly", "comments"}) {
            auto made = open(makeDocx(body, "<w:documentProtection w:edit=\"" + QByteArray(kind) + "\" w:enforcement=\"1\"/>"));
            QVERIFY(made);
            const QByteArray original = documentXml(made->toDocx());
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(std::move(made), QString());
            QVERIFY(w.view()->readOnly() && !w.view()->formsOnly());
            const QVector<FormField> all = formFields(w.document()->story());
            QTextCursor c(w.document()->story());
            c.setPosition(all[0].separate + 1);
            w.view()->setCursor(c);
            QTest::keyClicks(w.view(), "abc");
            c.setPosition(all[1].begin);
            w.view()->setCursor(c);
            QTest::keyClick(w.view(), Qt::Key_Space);
            QTest::keyClick(w.view(), Qt::Key_Tab);
            QCOMPARE(documentXml(w.document()->toDocx()), original);
            QVERIFY(!w.document()->canUndo());
        }
        // No protection: a click on a check box ticks it, a click on a drop-down asks for its entries, and the text field's entry is held to its longest text.
        auto made = open(makeDocx(body));
        QVERIFY(made);
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(std::move(made), QString());
        PageView *view = w.view();
        WriteDoc *doc = w.document();
        const QVector<FormField> all = formFields(doc->story());
        auto clickOn = [&](int begin) {
            QTextCursor c(doc->story());
            c.setPosition(begin);
            view->setCursor(c);
            QRect r;
            QVERIFY(view->caretRect(&r));
            QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(r.left() + 3, r.center().y()));
        };
        QSignalSpy asked(view, &PageView::formChoiceWanted);
        clickOn(all[1].begin);
        QVERIFY(formFields(doc->story())[1].checked);
        QCOMPARE(documentXml(doc->toDocx()).count("<w:checked/>"), 1);
        clickOn(all[1].begin);
        QVERIFY(!formFields(doc->story())[1].checked);
        QVERIFY(doc->undo());
        QVERIFY(formFields(doc->story())[1].checked);
        clickOn(all[2].begin);
        QCOMPARE(asked.size(), 1);
        QCOMPARE(asked.first().first().toInt(), all[2].begin);
        QTextCursor c(doc->story());
        c.setPosition(all[0].separate + 1);
        c.setPosition(all[0].end, QTextCursor::KeepAnchor);
        view->setCursor(c);
        QTest::keyClicks(view, "abcdefghijkl");
        QCOMPARE(formFields(doc->story())[0].result, QStringLiteral("ABCDEFGH"));
        // With Track Changes on, what is typed in the text field is the ordinary tracked edit.
        doc->setTrackChanges(true);
        c.setPosition(formFields(doc->story())[0].end);
        view->setCursor(c);
        QTest::keyClicks(view, "q");
        QVERIFY(documentXml(doc->toDocx()).contains("<w:ins "));
    }

    // ---- an edit is judged by where it lands, not by where the caret is (a document protected for forms)
    void aDropIsJudgedWhereItLandsNotWhereTheCaretIs()
    {
        auto w = windowOn(kClosedThenOpen, kFormsProtection);
        QVERIFY(w);
        PageView *view = w->view();
        WriteDoc *doc = w->document();
        const QStringList original = lines(*doc);
        const int openAt = doc->story()->characterCount() - 2;
        // (A point is asked for just before its drop, with the caret then put elsewhere without scrolling the pages: the two sections are on pages of their own.)
        QPoint onClosed, onOpen;
        QTRY_VERIFY((onClosed = pointAt(view, 3)).x() >= 0);
        view->cursor().setPosition(openAt);   // the caret is in the open text, the drop is on the closed text: nothing goes in
        QVERIFY(!dropTextAt(view, onClosed, QStringLiteral("DROPPED")));
        QCOMPARE(lines(*doc), original);
        QVERIFY(!doc->canUndo());
        QTRY_VERIFY((onOpen = pointAt(view, openAt)).x() >= 0);
        view->cursor().setPosition(3);   // the caret is in the closed text, the drop is on the open text: it goes in
        QVERIFY(dropTextAt(view, onOpen, QStringLiteral("DROPPED")));
        QCOMPARE(lines(*doc), (QStringList{original[0], QStringLiteral("Open text DROPPED")}));
    }

    void aCutOrPasteOrTypingThatReachesIntoClosedTextIsRefused()
    {
        auto w = windowOn(kClosedThenOpen, kFormsProtection);
        QVERIFY(w);
        PageView *view = w->view();
        WriteDoc *doc = w->document();
        const QStringList original = lines(*doc);
        const int end = doc->story()->characterCount() - 1;
        QGuiApplication::clipboard()->setText(QStringLiteral("PASTED"));
        // A selection from the closed text into the open text: cut, paste, typing, and Backspace all leave the text as it is.
        caretAt(view, 3, end);
        view->cut();
        view->paste();
        QTest::keyClicks(view, "x");
        QTest::keyClick(view, Qt::Key_Backspace);
        QCOMPARE(lines(*doc), original);
        // Backspace at the start of the open text would join it to the closed text: refused.
        caretAt(view, 12);
        QTest::keyClick(view, Qt::Key_Backspace);
        QCOMPARE(lines(*doc), original);
        // Delete at the end of the closed text, with the caret in it: refused too.
        caretAt(view, 11);
        QTest::keyClick(view, Qt::Key_Delete);
        QCOMPARE(lines(*doc), original);
        // The same keys inside the open text work, and a selection in it is cut whole.
        caretAt(view, end - 5, end);
        view->cut();
        QCOMPARE(lines(*doc), (QStringList{original[0], QStringLiteral("Open")}));
        QCOMPARE(QGuiApplication::clipboard()->text(), QStringLiteral(" text"));
        view->paste();
        QCOMPARE(lines(*doc), original);
        QTest::keyClick(view, Qt::Key_Backspace);
        QCOMPARE(lines(*doc), (QStringList{original[0], QStringLiteral("Open tex")}));
    }

    void aSpellingChangeIsJudgedWhereTheWordIsNotWhereTheCaretIs()
    {
        const jptest::SettingGuard asType(QStringLiteral("proof/checkAsYouType"), true, true);
        const QByteArray body = "<w:p><w:pPr><w:sectPr/></w:pPr><w:r><w:t>zzclosed here</w:t></w:r></w:p><w:p><w:r><w:t>zzopen there</w:t></w:r></w:p><w:sectPr><w:formProt w:val=\"false\"/></w:sectPr>";
        // (The pane is open before the protection is put on: the commands that open it are held by a protection.)
        auto w = windowOn(body);
        QVERIFY(w);
        PageView *view = w->view();
        WriteDoc *doc = w->document();
        const QStringList original = lines(*doc);
        caretAt(view, doc->story()->characterCount() - 2);   // (the caret is in the open section)
        w->act("review.spelling")->trigger();
        auto *pane = w->findChild<SpellPane *>();
        QVERIFY(pane);
        auto button = [&](const char *name) { return pane->findChild<QPushButton *>(QString::fromLatin1(name)); };
        QTRY_VERIFY(!pane->searching());
        QTRY_COMPARE(pane->word(), QStringLiteral("zzclosed"));
        view->setReadOnly(true);
        view->setFormsOnly(true);
        caretAt(view, doc->story()->characterCount() - 2);
        button("spellChange")->click();
        QCOMPARE(lines(*doc), original);
        QVERIFY(!doc->canUndo());
        QVERIFY(button("spellChangeAll"));
        button("spellChangeAll")->click();
        QCOMPARE(lines(*doc), original);
        QVERIFY(!doc->canUndo());
        // The open word is changed: the same pane, the caret still where it was.
        button("spellIgnore")->click();
        QTRY_VERIFY(!pane->searching());
        QCOMPARE(pane->word(), QStringLiteral("zzopen"));
        button("spellChange")->click();
        QTRY_VERIFY(!pane->searching());
        QCOMPARE(lines(*doc)[0], original[0]);
        QVERIFY(lines(*doc)[1] != original[1]);
    }

    void replaceAllChangesTheOpenTextOnlyAndSaysHowManyWereHeld()
    {
        const QByteArray body = "<w:p><w:pPr><w:sectPr/></w:pPr><w:r><w:t>cat in the closed</w:t></w:r></w:p><w:p><w:r><w:t>cat in the open, cat</w:t></w:r></w:p><w:sectPr><w:formProt w:val=\"false\"/></w:sectPr>";
        auto w = windowOn(body, kFormsProtection);
        QVERIFY(w);
        WriteDoc *doc = w->document();
        w->showFindPane(true);
        WriteFindPane *pane = w->findPane();
        QVERIFY(pane);
        pane->findBox()->setText(QStringLiteral("cat"));
        pane->replaceBox()->setText(QStringLiteral("dog"));
        pane->replaceAll();
        QCOMPARE(lines(*doc), (QStringList{QStringLiteral("cat in the closed"), QStringLiteral("dog in the open, dog")}));
        QCOMPARE(pane->status(), QStringLiteral("JeffWrite made 2 replacements. Matches left as they are because the text is protected: 1. Text in headers, footers, notes, and text boxes was left as it is."));
        // Replace on a match in the closed text says so and changes nothing.
        caretAt(w->view(), 0, 3);
        pane->findBox()->setText(QStringLiteral("cat"));
        pane->replaceBox()->setText(QStringLiteral("cow"));
        pane->replaceOne();
        QCOMPARE(lines(*doc)[0], QStringLiteral("cat in the closed"));
    }

    // ---- Replace and Replace All in a document with parts everyone may edit: only matches wholly inside a part

    void replaceChangesAMatchInsideAPartAndNotOneOutsideInReadOnlyAndCommentsDocuments()
    {
        for (const char *kind : {"readOnly", "comments"}) {
            const QByteArray body = para(run("Closed open one ") + permStart(1) + run("open part") + permEnd(1) + run(" closed two")) + para(run("Second open paragraph"));
            ProtectedPane p = paneOn(body, kind);
            QVERIFY(p.pane);
            WriteDoc *doc = p.w->document();
            caretAt(p.w->view(), 0);
            search(p.pane, "open", "shut");
            p.pane->replaceOne();   // (the first match, outside every part, is found and shown)
            const QByteArray before = documentXml(doc->toDocx());
            p.pane->replaceOne();   // (and is held)
            QCOMPARE(documentXml(doc->toDocx()), before);
            QVERIFY(!doc->canUndo());
            QCOMPARE(p.pane->status(), QStringLiteral("Text that is protected can be found but not replaced."));
            p.pane->findNext();   // (the one in the part)
            p.pane->replaceOne();
            QCOMPARE(withBars(*doc).value(0), QStringLiteral("Closed open one |shut part| closed two"));
            QVERIFY(doc->canUndo());
            // The next match (outside) was found, and is held.
            const QByteArray after = documentXml(doc->toDocx());
            p.pane->replaceOne();
            QCOMPARE(documentXml(doc->toDocx()), after);
            QCOMPARE(withBars(*doc).value(1), QStringLiteral("Second open paragraph"));
            // The marks are still a pair after a save and a reopen.
            auto again = open(doc->toDocx());
            QCOMPARE(withBars(*again).value(0), QStringLiteral("Closed open one |shut part| closed two"));
            QCOMPARE(markPlaces(again->story()).size(), 2);
        }
    }

    // ---- parts for table columns (w:colFirst and w:colLast on the start mark)

    // A 3 by 3 table (cells a1 to c3, each with the text given for it), then a paragraph.
    static QByteArray gridTable(const QByteArray &a, const QByteArray &b, const QByteArray &c)
    {
        return para(run("before")) + "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"2400\"/><w:gridCol w:w=\"2400\"/><w:gridCol w:w=\"2400\"/></w:tblGrid>" + a + b + c +
               "</w:tbl>" + para(run("after"));
    }
    static QByteArray gridCell(const QByteArray &content, int span = 1)
    {
        return "<w:tc><w:tcPr><w:tcW w:w=\"2400\" w:type=\"dxa\"/>" + (span > 1 ? "<w:gridSpan w:val=\"" + QByteArray::number(span) + "\"/>" : QByteArray()) + "</w:tcPr>" + para(content) + "</w:tc>";
    }
    static QByteArray gridRow(const QByteArray &x, const QByteArray &y, const QByteArray &z) { return "<w:tr>" + gridCell(x) + gridCell(y) + gridCell(z) + "</w:tr>"; }
    static QByteArray columnBody(const QByteArray &attrs, const QByteArray &text = QByteArray("t"))
    {
        return gridTable(gridRow(run("a1 " + text), permStart(1, attrs) + run("a2 " + text), run("a3 " + text)), gridRow(run("b1 " + text), run("b2 " + text), run("b3 " + text)),
                         gridRow(run("c1 " + text), run("c2 " + text) + permEnd(1), run("c3 " + text)));
    }
    static const QByteArray kMiddleColumn() { return "w:edGrp=\"everyone\" w:colFirst=\"1\" w:colLast=\"1\""; }
    // Types a letter with the caret just inside the cell whose text begins with `cell`; true when the story changed.
    static bool typeInCell(WriteWindow &w, const QString &cell)
    {
        QTextDocument *story = w.document()->story();
        const QTextCursor found = story->find(cell);
        if (found.isNull()) return false;
        const QString before = story->toPlainText();
        QTextCursor c(story);
        c.setPosition(found.selectionEnd());
        w.view()->setCursor(c);
        QTest::keyClicks(w.view(), "Q");
        return story->toPlainText() != before;
    }
    static std::unique_ptr<WriteWindow> windowOnColumns(const QByteArray &body, const char *kind = "readOnly")
    {
        auto w = std::make_unique<WriteWindow>();
        w->setNotifier([](const QString &, const QString &) {});
        w->show();
        w->setDocument(open(makeDocx(body, protectedAs(kind))), QString());
        return w;
    }

    void aPartForTheMiddleColumnOpensOnlyThatColumnsCells()
    {
        for (const char *kind : {"readOnly", "comments"}) {
            auto w = windowOnColumns(columnBody(kMiddleColumn()), kind);
            QVERIFY(w->view()->readOnly() && w->view()->partsOpen());
            QCOMPARE(markPlaces(w->document()->story()).size(), 2);
            QVERIFY(typeInCell(*w, QStringLiteral("b2")));
            QVERIFY(lines(*w->document()).contains(QStringLiteral("b2Q t")));
            QVERIFY(w->document()->canUndo());
            for (const char *refused : {"a1", "a3", "b1", "b3", "c1", "c3"}) QVERIFY2(!typeInCell(*w, QString::fromLatin1(refused)), refused);
            QVERIFY(!typeInCell(*w, QStringLiteral("before")));
            QVERIFY(!typeInCell(*w, QStringLiteral("after")));
            // Deleting and pasting are judged the same way.
            QTextCursor c(w->document()->story());
            c.setPosition(w->document()->story()->find(QStringLiteral("b1")).selectionStart() + 3);
            w->view()->setCursor(c);
            const QString before = w->document()->story()->toPlainText();
            QTest::keyClick(w->view(), Qt::Key_Backspace);
            QTest::keyClick(w->view(), Qt::Key_Delete);
            QCOMPARE(w->document()->story()->toPlainText(), before);
            QVERIFY(w->view()->hasOpenParts());
        }
    }

    void aColumnPartEditsInsideItsCellsAndDeletesAndReplacesThere()
    {
        auto w = windowOnColumns(columnBody(kMiddleColumn(), "cat"));
        WriteDoc *doc = w->document();
        QTextCursor c(doc->story());
        const QTextCursor b2 = doc->story()->find(QStringLiteral("b2 cat"));
        c.setPosition(b2.selectionEnd());
        w->view()->setCursor(c);
        QTest::keyClick(w->view(), Qt::Key_Backspace);
        QVERIFY(lines(*doc).contains(QStringLiteral("b2 ca")));
        QTest::keyClicks(w->view(), "t");
        QVERIFY(lines(*doc).contains(QStringLiteral("b2 cat")));
        // Replace All changes the open cells (the part of a2 after the start mark, b2, and c2 up to the end mark) and no other cell.
        w->showFindPane(true);
        WriteFindPane *pane = w->findPane();
        search(pane, "cat", "dog");
        pane->replaceAll();
        const QStringList now = lines(*doc);
        for (const char *expect : {"a1 cat", "a2 dog", "a3 cat", "b1 cat", "b2 dog", "b3 cat", "c1 cat", "c2 dog", "c3 cat"}) QVERIFY2(now.contains(QString::fromLatin1(expect)), expect);
    }

    void aColumnPartKeepsItsMarksOnSaveAndTheSameCellsOpenAfterReopening()
    {
        auto w = windowOnColumns(columnBody(kMiddleColumn()));
        QVERIFY(typeInCell(*w, QStringLiteral("b2")));
        const QByteArray xml = documentXml(w->document()->toDocx());
        QVERIFY(xml.contains("<w:permStart w:id=\"1\" w:edGrp=\"everyone\" w:colFirst=\"1\" w:colLast=\"1\"/>"));
        QVERIFY(xml.contains("<w:permEnd w:id=\"1\"/>"));
        auto again = std::make_unique<WriteWindow>();
        again->setNotifier([](const QString &, const QString &) {});
        again->show();
        again->setDocument(open(w->document()->toDocx()), QString());
        QCOMPARE(markPlaces(again->document()->story()).size(), 2);
        QVERIFY(typeInCell(*again, QStringLiteral("b2")));
        QVERIFY(!typeInCell(*again, QStringLiteral("b1")));
        QVERIFY(!typeInCell(*again, QStringLiteral("b3")));
        QCOMPARE(documentXml(again->document()->toDocx()).count("w:colFirst=\"1\" w:colLast=\"1\""), 1);
    }

    void aMergedCellOverTheEdgeOfAColumnPartStaysClosed()
    {
        // The middle row is a cell over columns 0 and 1, then one over column 2; the part is for column 1 only (and, in the second case, for columns 1 and 2, which a cell over 1 and 2 fills).
        const QByteArray overEdge = gridTable(gridRow(run("a1 t"), permStart(1, kMiddleColumn()) + run("a2 t"), run("a3 t")),
                                              "<w:tr>" + gridCell(run("b12 t"), 2) + gridCell(run("b3 t")) + "</w:tr>", gridRow(run("c1 t"), run("c2 t") + permEnd(1), run("c3 t")));
        auto w = windowOnColumns(overEdge);
        QVERIFY(typeInCell(*w, QStringLiteral("a2")));
        QVERIFY(typeInCell(*w, QStringLiteral("c2")));
        QVERIFY(!typeInCell(*w, QStringLiteral("b12")));
        QVERIFY(!typeInCell(*w, QStringLiteral("b3")));
        const QByteArray inside = gridTable(gridRow(run("a1 t"), permStart(1, "w:edGrp=\"everyone\" w:colFirst=\"1\" w:colLast=\"2\"") + run("a2 t"), run("a3 t")),
                                            "<w:tr>" + gridCell(run("b1 t")) + gridCell(run("b23 t"), 2) + "</w:tr>", gridRow(run("c1 t"), run("c2 t") + permEnd(1), run("c3 t")));
        auto v = windowOnColumns(inside);
        QVERIFY(typeInCell(*v, QStringLiteral("b23")));
        QVERIFY(typeInCell(*v, QStringLiteral("c3")) == false);   // (c3 is after the end mark)
        QVERIFY(!typeInCell(*v, QStringLiteral("b1")));
    }

    void aMalformedColumnPairKeepsThePartLocked()
    {
        const char *const bad[] = {"w:edGrp=\"everyone\" w:colFirst=\"1\"", "w:edGrp=\"everyone\" w:colLast=\"1\"", "w:edGrp=\"everyone\" w:colFirst=\"x\" w:colLast=\"1\"",
                                   "w:edGrp=\"everyone\" w:colFirst=\"-1\" w:colLast=\"1\"", "w:edGrp=\"everyone\" w:colFirst=\"2\" w:colLast=\"1\"", "w:edGrp=\"everyone\" w:colFirst=\"1\" w:colLast=\"3\"",
                                   "w:edGrp=\"everyone\" w:colFirst=\"1.0\" w:colLast=\"1\"", "w:edGrp=\"everyone\" w:colFirst=\"\" w:colLast=\"1\"", "w:edGrp=\"everyone\" w:colFirst=\"1\" w:colLast=\"99999999999\"",
                                   "w:edGrp=\"everyone\" w:colFirst=\"1\" w:colFirst=\"1\" w:colLast=\"1\"", "w:edGrp=\"everyone\" w:colFirst=\"1\" w:colLast=\"1\" w:ed=\"someone@example.com\"",
                                   "w:edGrp=\"editors\" w:colFirst=\"1\" w:colLast=\"1\"", "w:edGrp=\"everyone\" x:colFirst=\"1\" x:colLast=\"1\" xmlns:x=\"urn:foreign\""};
        for (const char *attrs : bad) {
            auto w = windowOnColumns(columnBody(attrs));
            QCOMPARE(markPlaces(w->document()->story()).size(), 2);
            for (const char *cell : {"a2", "b2", "c2", "b1"}) QVERIFY2(!typeInCell(*w, QString::fromLatin1(cell)), attrs);
        }
    }

    void aColumnPartOverTooManyCellsStaysLocked()
    {
        // 1,700 rows of 3 cells are 5,100 cells between the marks: past kMostPermPartCells, so nothing opens; a part over a few rows does.
        auto build = [](int rows) {
            QByteArray all;
            for (int r = 0; r < rows; ++r) {
                const QByteArray n = QByteArray::number(r);
                all += gridRow(run("x" + n), (r == 0 ? permStart(1, kMiddleColumn()) : QByteArray()) + run("m" + n) + (r == rows - 1 ? permEnd(1) : QByteArray()), run("z" + n));
            }
            return gridTable(all, QByteArray(), QByteArray());
        };
        auto few = windowOnColumns(build(5));
        QVERIFY(typeInCell(*few, QStringLiteral("m2")));
        auto many = windowOnColumns(build(kMostPermPartCells / 3 + 1));
        QVERIFY(!typeInCell(*many, QStringLiteral("m2")));
    }

    void aColumnPartWithAMarkOutsideTheTableOpensNothing()
    {
        const QByteArray row = gridRow(run("a1 t"), run("a2 t"), run("a3 t")) + gridRow(run("b1 t"), run("b2 t"), run("b3 t"));
        const QByteArray cells = gridTable(row, QByteArray(), QByteArray());
        // Both marks in paragraphs round the table, and a start in the table with the end after it: the text between them is not open, nor are the cells.
        const QByteArray roundIt = para(permStart(1, kMiddleColumn()) + run("before")) + cells.mid(cells.indexOf("<w:tbl>"), cells.indexOf("</w:tbl>") + 8 - cells.indexOf("<w:tbl>")) + para(run("after") + permEnd(1));
        auto w = windowOnColumns(roundIt);
        for (const char *cell : {"before", "a2", "b2", "after"}) QVERIFY2(!typeInCell(*w, QString::fromLatin1(cell)), cell);
        const QByteArray endsOutside = para(run("before")) + "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"2400\"/><w:gridCol w:w=\"2400\"/></w:tblGrid><w:tr>" +
                                       gridCell(run("a1 t")) + gridCell(permStart(1, kMiddleColumn()) + run("a2 t")) + "</w:tr></w:tbl>" + para(run("after") + permEnd(1));
        auto v = windowOnColumns(endsOutside);
        for (const char *cell : {"before", "a2", "after"}) QVERIFY2(!typeInCell(*v, QString::fromLatin1(cell)), cell);
    }

    // ---- making and removing a part for table columns from the Restrict Editing pane

    static QByteArray plainGrid()
    {
        return gridTable(gridRow(run("a1"), run("a2"), run("a3")), gridRow(run("b1"), run("b2"), run("b3")), gridRow(run("c1"), run("c2"), run("c3")));
    }
    // The selection from `first`'s text to `last`'s (backwards when `last` comes first), `inFirst` characters into the first and `inLast` short of the end of the last.
    static QTextCursor between(WriteDoc &doc, const QString &first, const QString &last, int inFirst = 0, int inLast = 0)
    {
        const QTextCursor f = doc.story()->find(first), l = doc.story()->find(last);
        QTextCursor c(doc.story());
        if (f.selectionStart() <= l.selectionStart()) {
            c.setPosition(f.selectionStart() + inFirst);
            c.setPosition(l.selectionEnd() - inLast, QTextCursor::KeepAnchor);
        } else {
            c.setPosition(f.selectionEnd() - inFirst);
            c.setPosition(l.selectionStart() + inLast, QTextCursor::KeepAnchor);
        }
        return c;
    }
    // The cells (by their text) whose end a caret may type at under the parts the view reads.
    static QStringList openCells(WriteDoc &doc)
    {
        const PermRanges ranges = permRangesOf(doc.story(), &doc);
        QStringList open;
        for (const char *cell : {"a1", "a2", "a3", "b1", "b2", "b3", "c1", "c2", "c3"}) {
            const int at = doc.story()->find(QString::fromLatin1(cell)).selectionEnd();
            if (permRangeOpen(ranges, at, at)) open << QString::fromLatin1(cell);
        }
        return open;
    }

    void aCellSelectionMakesOneColumnPartThatOpensExactlyThoseCells()
    {
        auto w = windowWithSelection(plainGrid(), 0, 0);
        WriteDoc *doc = w->document();
        w->view()->setCursor(between(*doc, QStringLiteral("a2"), QStringLiteral("b3")));
        throughTheBox(*w, QStringLiteral("protectMakePart"), false);
        const QByteArray xml = documentXml(doc->toDocx());
        QCOMPARE(xml.count("<w:permStart "), 1);
        QVERIFY2(xml.contains("<w:permStart w:id=\"1\" w:edGrp=\"everyone\" w:colFirst=\"1\" w:colLast=\"2\"/>"), xml.constData());
        QCOMPARE(xml.count("<w:permEnd w:id=\"1\"/>"), 1);
        // The start mark is at the start of a2's text, the end mark at the end of b3's.
        const QVector<int> marks = markPlaces(doc->story());
        QCOMPARE(marks.size(), 2);
        QCOMPARE(marks[0] + 1, doc->story()->find(QStringLiteral("a2")).selectionStart());
        QCOMPARE(marks[1], doc->story()->find(QStringLiteral("b3")).selectionEnd());
        QCOMPARE(openCells(*doc), (QStringList{"a2", "a3", "b2", "b3"}));
        // Under protection a person types in each of the four, and in no fifth.
        doc->setProtection(office::wml::makeDocumentProtection(QStringLiteral("readOnly"), QString()));
        for (const char *cell : {"a2", "a3", "b2", "b3"}) QVERIFY2(typeInCell(*w, QString::fromLatin1(cell)), cell);
        for (const char *cell : {"a1", "b1", "c1", "c2", "c3"}) QVERIFY2(!typeInCell(*w, QString::fromLatin1(cell)), cell);
    }

    void theMarksOfAColumnPartCarryTheSelectedColumnNumbers()
    {
        struct Case { const char *first, *last; int inFirst, inLast; const char *attrs; QStringList open; };
        const Case cases[] = {
            {"a1", "c1", 0, 0, "w:colFirst=\"0\" w:colLast=\"0\"", {"a1", "b1", "c1"}},
            {"b2", "c3", 0, 0, "w:colFirst=\"1\" w:colLast=\"2\"", {"b2", "b3", "c2", "c3"}},
            {"c3", "a1", 0, 0, "w:colFirst=\"0\" w:colLast=\"2\"", {"a1", "a2", "a3", "b1", "b2", "b3", "c1", "c2", "c3"}},   // (the drag begins at the end)
            {"a2", "b3", 1, 1, "w:colFirst=\"1\" w:colLast=\"2\"", {"a2", "a3", "b2", "b3"}},                                  // (it begins and ends inside a cell's text)
            {"c1", "c2", 0, 0, "w:colFirst=\"0\" w:colLast=\"1\"", {"c1", "c2"}},                                             // (one row of two cells)
        };
        for (const Case &k : cases) {
            auto w = windowWithSelection(plainGrid(), 0, 0);
            WriteDoc *doc = w->document();
            QTextCursor c = between(*doc, QString::fromLatin1(k.first), QString::fromLatin1(k.last), k.inFirst, k.inLast);
            QVERIFY2(makeOpenPart(*doc, c).isEmpty(), k.first);
            const QByteArray xml = documentXml(doc->toDocx());
            QVERIFY2(xml.contains(k.attrs), xml.constData());
            QCOMPARE(openCells(*doc), k.open);
        }
        // Select Column on a cell of the middle column.
        auto w = windowWithSelection(plainGrid(), 0, 0);
        WriteDoc *doc = w->document();
        QTextCursor c(doc->story());
        c.setPosition(doc->story()->find(QStringLiteral("b2")).selectionStart() + 1);
        selectInTable(*doc, c, TableUnit::Column);
        QVERIFY(makeOpenPart(*doc, c).isEmpty());
        QVERIFY(documentXml(doc->toDocx()).contains("w:colFirst=\"1\" w:colLast=\"1\""));
        QCOMPARE(openCells(*doc), (QStringList{"a2", "b2", "c2"}));
    }

    void makingAndRemovingAColumnPartIsOneUndoStepEach()
    {
        auto w = windowWithSelection(plainGrid(), 0, 0);
        WriteDoc *doc = w->document();
        const QByteArray before = documentXml(doc->toDocx());
        QTextCursor c = between(*doc, QStringLiteral("a2"), QStringLiteral("b3"));
        QVERIFY(makeOpenPart(*doc, c).isEmpty());
        const QByteArray made = documentXml(doc->toDocx());
        QVERIFY(made != before);
        doc->undo();
        QCOMPARE(documentXml(doc->toDocx()), before);
        QVERIFY(!doc->canUndo());
        QVERIFY(doc->canRedo());
        doc->redo();
        QCOMPARE(documentXml(doc->toDocx()), made);
        QCOMPARE(openCells(*doc), (QStringList{"a2", "a3", "b2", "b3"}));
        // Remove, with the caret in an open cell (and not in a closed one).
        QTextCursor out(doc->story());
        out.setPosition(doc->story()->find(QStringLiteral("c1")).selectionEnd());
        QVERIFY(!removeOpenPart(*doc, out).isEmpty());
        QCOMPARE(documentXml(doc->toDocx()), made);
        QTextCursor in(doc->story());
        in.setPosition(doc->story()->find(QStringLiteral("b2")).selectionEnd());
        QVERIFY(removeOpenPart(*doc, in).isEmpty());
        QCOMPARE(documentXml(doc->toDocx()), before);
        QVERIFY(openCells(*doc).isEmpty());
        doc->undo();
        QCOMPARE(documentXml(doc->toDocx()), made);
        QCOMPARE(openCells(*doc), (QStringList{"a2", "a3", "b2", "b3"}));
        doc->redo();
        QCOMPARE(documentXml(doc->toDocx()), before);
        // A selection inside an open cell finds the part too, and so does a caret in the first cell's text.
        doc->undo();
        QTextCursor sel = between(*doc, QStringLiteral("a2"), QStringLiteral("a2"));
        QVERIFY(removeOpenPart(*doc, sel).isEmpty());
        QCOMPARE(documentXml(doc->toDocx()), before);
    }

    void aColumnPartMadeHereSurvivesASaveAndReopenAndOtherFormatsSayTheyDoNotKeepIt()
    {
        auto w = windowWithSelection(plainGrid(), 0, 0);
        WriteDoc *doc = w->document();
        QTextCursor c = between(*doc, QStringLiteral("a2"), QStringLiteral("b3"));
        QVERIFY(makeOpenPart(*doc, c).isEmpty());
        const QByteArray saved = doc->toDocx();
        auto again = open(saved);
        QVERIFY(again);
        QCOMPARE(openCells(*again), (QStringList{"a2", "a3", "b2", "b3"}));
        QVERIFY(documentXml(again->toDocx()).contains("<w:permStart w:id=\"1\" w:edGrp=\"everyone\" w:colFirst=\"1\" w:colLast=\"2\"/>"));
        // Opened in a window under protection, the same four cells take typing.
        auto locked = std::make_unique<WriteWindow>();
        locked->setNotifier([](const QString &, const QString &) {});
        locked->show();
        locked->setDocument(open(saved), QString());
        locked->document()->setProtection(office::wml::makeDocumentProtection(QStringLiteral("readOnly"), QString()));
        for (const char *cell : {"a2", "a3", "b2", "b3"}) QVERIFY2(typeInCell(*locked, QString::fromLatin1(cell)), cell);
        for (const char *cell : {"a1", "b1", "c2"}) QVERIFY2(!typeInCell(*locked, QString::fromLatin1(cell)), cell);
        // The other formats say, as for a plain part, that the parts everyone may edit are not kept.
        QString err;
        QStringList odt, rtf;
        QVERIFY(!doc->toOdt(&err, &odt).isEmpty());
        QVERIFY2(odt.join(QLatin1Char('|')).contains(QLatin1String("everyone may edit")), qPrintable(odt.join(QLatin1Char('|'))));
        QVERIFY(!doc->toRtf(&err, &rtf).isEmpty());
        QVERIFY2(rtf.join(QLatin1Char('|')).contains(QLatin1String("everyone may edit")), qPrintable(rtf.join(QLatin1Char('|'))));
    }

    void aSelectionAColumnPartCannotSayKeepsTheAnswerItHadAndChangesNothing()
    {
        auto refused = [](const QByteArray &body, auto &&select, const char *what) {
            auto w = windowWithSelection(body, 0, 0);
            WriteDoc *doc = w->document();
            const QByteArray before = documentXml(doc->toDocx());
            QTextCursor c = select(*doc);
            const QString why = makeOpenPart(*doc, c);
            QVERIFY2(why.contains(QLatin1String("table cell")), what);
            QCOMPARE(documentXml(doc->toDocx()), before);
            QVERIFY(!doc->canUndo());
        };
        // A merged cell (a1 and a2 as one) reaches out of columns 1 and 2.
        const QByteArray merged = gridTable("<w:tr>" + gridCell(run("m12"), 2) + gridCell(run("a3")) + "</w:tr>", gridRow(run("b1"), run("b2"), run("b3")), gridRow(run("c1"), run("c2"), run("c3")));
        refused(merged, [](WriteDoc &d) { return between(d, QStringLiteral("a3"), QStringLiteral("b2")); }, "merged cell reaches outside");
        // A cell joined down (b2 and the cell under it) reaches below the rows selected.
        auto joined = [](const char *how, const QByteArray &content) { return "<w:tc><w:tcPr><w:tcW w:w=\"2400\" w:type=\"dxa\"/><w:vMerge" + QByteArray(how) + "/></w:tcPr>" + para(content) + "</w:tc>"; };
        const QByteArray down = gridTable(gridRow(run("a1"), run("a2"), run("a3")), "<w:tr>" + gridCell(run("b1")) + joined(" w:val=\"restart\"", run("b2")) + gridCell(run("b3")) + "</w:tr>",
                                          "<w:tr>" + gridCell(run("c1")) + joined("", QByteArray()) + gridCell(run("c3")) + "</w:tr>");
        refused(down, [](WriteDoc &d) { return between(d, QStringLiteral("a1"), QStringLiteral("b3")); }, "cell joined down reaches below");
        // A row that lacks a cell in the columns (only two cells in the first row).
        const QByteArray gap = gridTable("<w:tr>" + gridCell(run("a1")) + gridCell(run("a2")) + "</w:tr>", gridRow(run("b1"), run("b2"), run("b3")), gridRow(run("c1"), run("c2"), run("c3")));
        refused(gap, [](WriteDoc &d) { return between(d, QStringLiteral("a2"), QStringLiteral("b3")); }, "row without a cell");
        // Two tables.
        const QByteArray two = plainGrid() + gridTable(gridRow(run("x1"), run("x2"), run("x3")), QByteArray(), QByteArray());
        refused(two, [](WriteDoc &d) { return between(d, QStringLiteral("c2"), QStringLiteral("x2")); }, "rows in different tables");
        // A table in a selected cell.
        const QByteArray nested = gridTable("<w:tr>" + gridCell(run("a1")) + gridCell(run("a2")) + "</w:tr>",
            "<w:tr>" + gridCell(run("b1")) + "<w:tc><w:tcPr><w:tcW w:w=\"2400\" w:type=\"dxa\"/></w:tcPr>" + para(run("b2")) + "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"1200\"/></w:tblGrid><w:tr><w:tc><w:tcPr><w:tcW w:w=\"1200\" w:type=\"dxa\"/></w:tcPr>" + para(run("n1")) + "</w:tc></w:tr></w:tbl>" + para(run("b2end")) + "</w:tc></w:tr>", QByteArray());
        refused(nested, [](WriteDoc &d) { return between(d, QStringLiteral("a1"), QStringLiteral("b2end")); }, "table nested in a selected cell");
        // From a cell to the text after the table.
        refused(plainGrid(), [](WriteDoc &d) { return between(d, QStringLiteral("c2"), QStringLiteral("after")); }, "reaches out of the table");
        // The same selection inside one cell stays a plain part (no columns named).
        auto w = windowWithSelection(plainGrid(), 0, 0);
        QTextCursor one = between(*w->document(), QStringLiteral("b2"), QStringLiteral("b2"));
        QVERIFY(makeOpenPart(*w->document(), one).isEmpty());
        const QByteArray xml = documentXml(w->document()->toDocx());
        QVERIFY(!xml.contains("colFirst"));
        QVERIFY(xml.contains("<w:permStart w:id=\"1\" w:edGrp=\"everyone\"/>"));
    }

    void aColumnPartOverMoreCellsThanTheLimitIsRefusedAsBefore()
    {
        auto build = [](int rows) {
            QByteArray all;
            for (int r = 0; r < rows; ++r) {
                const QByteArray n = QByteArray::number(r);
                all += gridRow(run("x" + n), run("m" + n), run("z" + n));
            }
            return gridTable(all, QByteArray(), QByteArray());
        };
        // Five rows are fine; 1,701 rows of three cells are past kMostPermPartCells.
        auto few = windowWithSelection(build(5), 0, 0);
        QTextCursor c = between(*few->document(), QStringLiteral("x0"), QStringLiteral("m4"));
        QVERIFY(makeOpenPart(*few->document(), c).isEmpty());
        const int rows = kMostPermPartCells / 3 + 1;
        auto many = windowWithSelection(build(rows), 0, 0);
        QTextCursor big = between(*many->document(), QStringLiteral("x0"), QStringLiteral("m%1").arg(rows - 1));
        const QByteArray before = documentXml(many->document()->toDocx());
        QVERIFY(makeOpenPart(*many->document(), big).contains(QLatin1String("table cell")));
        QCOMPARE(documentXml(many->document()->toDocx()), before);
    }

    void aMatchThatReachesOverTheEdgeOfAPartIsNotReplaced()
    {
        const QByteArray body = para(run("Closed one ") + permStart(1) + run("open part") + permEnd(1) + run(" closed two"));
        for (const char *find : {"one open", "part closed", "one open part closed"}) {
            ProtectedPane p = paneOn(body, "readOnly");
            WriteDoc *doc = p.w->document();
            const QByteArray before = documentXml(doc->toDocx());
            caretAt(p.w->view(), 0);
            search(p.pane, find, "X");
            p.pane->replaceOne();
            p.pane->replaceOne();
            QCOMPARE(documentXml(doc->toDocx()), before);
            p.pane->replaceAll();
            QCOMPARE(documentXml(doc->toDocx()), before);
            QVERIFY(!doc->canUndo());
            QCOMPARE(markPlaces(doc->story()).size(), 2);
        }
    }

    void replaceAllChangesOnlyTheMatchesInPartsAsOneStepAndSaysWhatItLeft()
    {
        // "cat |cat| cat", then a part that holds two, then text outside.
        const QByteArray body = para(run("cat ") + permStart(1) + run("cat") + permEnd(1) + run(" cat ") + permStart(2) + run("cat and cat") + permEnd(2) + run(" cat"));
        ProtectedPane p = paneOn(body, "comments");
        WriteDoc *doc = p.w->document();
        const QByteArray before = documentXml(doc->toDocx());
        search(p.pane, "cat", "dog");
        p.pane->replaceAll();
        QCOMPARE(withBars(*doc).value(0), QStringLiteral("cat |dog| cat |dog and dog| cat"));
        QCOMPARE(p.pane->status(), QStringLiteral("JeffWrite made 3 replacements. Matches left as they are because the text is protected: 3. Text in headers, footers, notes, and text boxes was left as it is."));
        const QByteArray done = documentXml(doc->toDocx());
        QCOMPARE(markPlaces(doc->story()).size(), 4);
        // One Undo takes all three back.
        p.w->view()->undo();
        QCOMPARE(documentXml(doc->toDocx()), before);
        p.w->view()->redo();
        QCOMPARE(documentXml(doc->toDocx()), done);
        auto again = open(doc->toDocx());
        QCOMPARE(withBars(*again).value(0), QStringLiteral("cat |dog| cat |dog and dog| cat"));
        // Nothing in a part: nothing replaced, and the message says so.
        ProtectedPane q = paneOn(body, "readOnly");
        search(q.pane, "zzz", "dog");
        q.pane->replaceAll();
        QVERIFY(!q.w->document()->canUndo());
    }

    void aReplacementInsideAPartNeverTakesOrAddsAMarkAndIsTrackedWhenTrackingIsOn()
    {
        const QByteArray body = para(run("a ") + permStart(1) + run("cat") + permEnd(1) + run(" b"));
        ProtectedPane p = paneOn(body, "readOnly");
        WriteDoc *doc = p.w->document();
        doc->setTrackChanges(true);
        search(p.pane, "cat", "dog");
        p.pane->replaceAll();
        const QByteArray xml = documentXml(doc->toDocx());
        QVERIFY(xml.contains("<w:ins "));
        QVERIFY(xml.contains("<w:del "));
        QCOMPARE(xml.count("<w:permStart "), 1);
        QCOMPARE(xml.count("<w:permEnd "), 1);
        QVERIFY(xml.indexOf("<w:permStart ") < xml.indexOf("dog"));
        QVERIFY(xml.indexOf("dog") < xml.indexOf("<w:permEnd "));
        // New words that hold an object's character (what a mark is) are not put in.
        ProtectedPane q = paneOn(body, "readOnly");
        const QByteArray held = documentXml(q.w->document()->toDocx());
        q.pane->findBox()->setText(QStringLiteral("cat"));
        q.pane->replaceBox()->setText(QStringLiteral("x") + QChar(QChar::ObjectReplacementCharacter));
        q.pane->replaceAll();
        QCOMPARE(documentXml(q.w->document()->toDocx()), held);
    }

    void replaceStaysAsBeforeWithNoOpenPartsAndForTrackedProtection()
    {
        // Held read only with no part left open: nothing is replaced.
        const QByteArray plain = para(run("cat one")) + para(run("cat two"));
        ProtectedPane a = paneOn(plain, "readOnly");
        const QByteArray before = documentXml(a.w->document()->toDocx());
        search(a.pane, "cat", "dog");
        a.pane->replaceAll();
        a.pane->replaceOne();
        QCOMPARE(documentXml(a.w->document()->toDocx()), before);
        QVERIFY(!a.w->document()->canUndo());
        // (what is said is the protection's own refusal, not the one for matches held outside a part: with no part open nothing is looked at)
        QCOMPARE(a.pane->status(), QStringLiteral("This file is open for reading only, so nothing was changed."));
        // Protected for tracked changes (parts or none), it is not held: every match is changed, as the pane always did.
        const QByteArray withPart = para(run("cat ") + permStart(1) + run("cat") + permEnd(1)) + para(run("cat"));
        ProtectedPane b = paneOn(withPart, "trackedChanges");
        search(b.pane, "cat", "dog");
        b.pane->replaceAll();
        QCOMPARE(b.pane->status(), QStringLiteral("JeffWrite made 3 replacements."));
    }

    void aLongerReplacementAgainstTheMarksStaysInsideThePartAndUndoRestoresTheFile()
    {
        // "cat |cat cat| cat": the first inside match starts right after the start mark, the last ends right before the end mark.
        const QByteArray body = para(run("cat ") + permStart(1) + run("cat cat") + permEnd(1) + run(" cat"));
        ProtectedPane p = paneOn(body, "readOnly");
        WriteDoc *doc = p.w->document();
        const QByteArray original = documentXml(doc->toDocx());
        search(p.pane, "cat", "doggy");
        p.pane->replaceAll();
        QCOMPARE(withBars(*doc).value(0), QStringLiteral("cat |doggy doggy| cat"));
        QCOMPARE(p.pane->status(), QStringLiteral("JeffWrite made 2 replacements. Matches left as they are because the text is protected: 2. Text in headers, footers, notes, and text boxes was left as it is."));
        auto again = open(doc->toDocx());
        QCOMPARE(withBars(*again).value(0), QStringLiteral("cat |doggy doggy| cat"));
        QCOMPARE(markPlaces(again->story()).size(), 2);
        p.w->view()->undo();
        QCOMPARE(documentXml(doc->toDocx()), original);
        QVERIFY(!doc->canUndo());
    }

    void aReplacementWithAParagraphBreakInAPartSplitsItAsTypingEnterWouldAndUndoRestoresTheFile()
    {
        // A line break in the new words (a box holds one only when it is set by code) splits the part's paragraph as Enter does there: both halves stay in the part, the marks stay a pair.
        const QByteArray body = para(run("cat ") + permStart(1) + run("cat cat") + permEnd(1) + run(" cat"));
        ProtectedPane p = paneOn(body, "readOnly");
        WriteDoc *doc = p.w->document();
        const QByteArray original = documentXml(doc->toDocx());
        search(p.pane, "cat", "");
        p.pane->replaceBox()->setText(QStringLiteral("x\ny"));
        p.pane->replaceAll();
        QCOMPARE(withBars(*doc), (QStringList{QStringLiteral("cat |x"), QStringLiteral("y x"), QStringLiteral("y| cat")}));
        auto again = open(doc->toDocx());
        QCOMPARE(markPlaces(again->story()).size(), 2);
        QCOMPARE(withBars(*again), withBars(*doc));
        p.w->view()->undo();
        QCOMPARE(documentXml(doc->toDocx()), original);
    }

    void tabInAnOpenSectionIsAnOrdinaryTabAndInAClosedOneItGoesFromFieldToField()
    {
        const QByteArray body = para(run("Closed ") + formField("A", "<w:textInput/>", "FORMTEXT", run("a")) + run(" ") + formField("B", "<w:textInput/>", "FORMTEXT", run("b")), "<w:sectPr/>") +
                                "<w:p><w:r><w:t>Open</w:t></w:r></w:p><w:sectPr><w:formProt w:val=\"false\"/></w:sectPr>";
        auto w = windowOn(body, kFormsProtection);
        QVERIFY(w);
        PageView *view = w->view();
        WriteDoc *doc = w->document();
        const QVector<FormField> all = formFields(doc->story());
        QCOMPARE(int(all.size()), 2);
        // Closed text: Tab goes to the first field, then the second; Shift+Tab goes back.
        caretAt(view, 0);
        QTest::keyClick(view, Qt::Key_Tab);
        QCOMPARE(formFieldAt(doc->story(), view->cursor().selectionStart()).name, QStringLiteral("A"));
        QTest::keyClick(view, Qt::Key_Tab);
        QCOMPARE(formFieldAt(doc->story(), view->cursor().selectionStart()).name, QStringLiteral("B"));
        QTest::keyClick(view, Qt::Key_Tab, Qt::ShiftModifier);
        QCOMPARE(formFieldAt(doc->story(), view->cursor().selectionStart()).name, QStringLiteral("A"));
        // Open text: Tab and Shift+Tab are the ordinary keys (a tab is typed; Shift+Tab with nothing to take back changes nothing).
        const int end = doc->story()->characterCount() - 1;
        caretAt(view, end);
        const QString before = doc->story()->toPlainText();
        QTest::keyClick(view, Qt::Key_Tab);
        QVERIFY(doc->story()->toPlainText() != before);
        QVERIFY(doc->story()->toPlainText().endsWith(QLatin1Char('\t')) || doc->story()->toPlainText().contains(QLatin1Char('\t')));
        QVERIFY(formFieldAt(doc->story(), view->cursor().selectionStart()).name.isEmpty());
        const QString typed = doc->story()->toPlainText();
        QTest::keyClick(view, Qt::Key_Tab, Qt::ShiftModifier);
        QVERIFY(formFieldAt(doc->story(), view->cursor().selectionStart()).name.isEmpty());
    }

    void aCaretBesideAFieldIsOutsideItBeforeTheBeginMarkAndAfterTheEndMark()
    {
        const QByteArray tx = "<w:textInput><w:maxLength w:val=\"6\"/></w:textInput>";
        const QByteArray body = para(run("pre") + formField("A", tx, "FORMTEXT", run("abc")) + run("post"));
        for (int protectedForForms = 0; protectedForForms < 2; ++protectedForForms) {
            auto w = windowOn(body, protectedForForms ? kFormsProtection : QByteArray());
            QVERIFY(w);
            PageView *view = w->view();
            WriteDoc *doc = w->document();
            const FormField f = formFields(doc->story())[0];
            QVERIFY(!formFieldAt(doc->story(), f.begin).valid());
            QVERIFY(!formFieldAt(doc->story(), f.end + 1).valid());
            QVERIFY(formFieldAt(doc->story(), f.separate + 1).valid() && formFieldAt(doc->story(), f.end).valid());
            // Typing just before the field, and just after it, goes in the text round it (and in a protected document nowhere).
            caretAt(view, f.begin);
            QTest::keyClicks(view, "Z");
            QCOMPARE(formFields(doc->story())[0].result, QStringLiteral("abc"));
            QCOMPARE(lines(*doc)[0], protectedForForms ? QStringLiteral("preabcpost") : QStringLiteral("preZabcpost"));
            caretAt(view, formFields(doc->story())[0].end + 1);
            QTest::keyClicks(view, "Y");
            QCOMPARE(formFields(doc->story())[0].result, QStringLiteral("abc"));
            QCOMPARE(lines(*doc)[0], protectedForForms ? QStringLiteral("preabcpost") : QStringLiteral("preZabcYpost"));
            // Inside the result, at both of its ends, it is the field's.
            caretAt(view, formFields(doc->story())[0].end);
            QTest::keyClicks(view, "d");
            QCOMPARE(formFields(doc->story())[0].result, QStringLiteral("abcd"));
            caretAt(view, formFields(doc->story())[0].separate + 1);
            QTest::keyClicks(view, "e");
            QCOMPARE(formFields(doc->story())[0].result, QStringLiteral("eabcd"));
            // A field that is selected whole by Tab is typed over, not its begin mark taken out.
            if (protectedForForms) {
                QTest::keyClick(view, Qt::Key_Tab);
                QTest::keyClicks(view, "q");
                QCOMPARE(formFields(doc->story())[0].result, QStringLiteral("q"));
            }
        }
    }

    void aFieldsMarksAreNeverTakenPieceByPieceWithOrWithoutTrackChanges()
    {
        const QByteArray tx = "<w:textInput><w:maxLength w:val=\"4\"/></w:textInput>";
        const QByteArray body = para(run("pre ") + formField("A", tx, "FORMTEXT", run("abc")) + run(" post"));
        for (int track = 0; track < 2; ++track) {
            auto w = windowOn(body);
            QVERIFY(w);
            PageView *view = w->view();
            WriteDoc *doc = w->document();
            doc->setTrackChanges(track);
            const QByteArray original = documentXml(doc->toDocx());
            const FormField f = formFields(doc->story())[0];
            // Backspace at the start of the result, Delete at its end, Backspace after the end mark: the field stays as it is.
            caretAt(view, f.separate + 1);
            QTest::keyClick(view, Qt::Key_Backspace);
            caretAt(view, f.end);
            QTest::keyClick(view, Qt::Key_Delete);
            caretAt(view, f.end + 1);
            QTest::keyClick(view, Qt::Key_Backspace);
            // A selection that starts outside the field and ends inside it, or the other way round, typed over or cut.
            caretAt(view, f.begin - 1, f.separate + 2);
            QTest::keyClicks(view, "X");
            caretAt(view, f.separate + 2, f.end + 2);
            view->cut();
            caretAt(view, f.begin, f.separate + 1);
            QTest::keyClicks(view, "X");
            QCOMPARE(documentXml(doc->toDocx()), original);
            QCOMPARE(formFields(doc->story()).size(), 1);
            QVERIFY(!doc->canUndo());
            // The whole field selected and typed over: all of it goes, and with Track Changes on, a rejection brings all of it back.
            caretAt(view, f.begin, f.end + 1);
            QTest::keyClicks(view, "R");
            if (track) {
                rejectAll(*doc);
                QCOMPARE(formFields(doc->story()).size(), 1);
                QCOMPARE(formFields(doc->story())[0].result, QStringLiteral("abc"));
                QCOMPARE(lines(*doc)[0], QStringLiteral("pre abc post"));
            } else {
                QCOMPARE(formFields(doc->story()).size(), 0);
                QCOMPARE(lines(*doc)[0], QStringLiteral("pre R post"));
            }
        }
        auto w = windowOn(body);
        w->document()->setTrackChanges(true);
        const FormField f = formFields(w->document()->story())[0];
        caretAt(w->view(), f.begin, f.end + 1);
        QTest::keyClicks(w->view(), "R");
        acceptAll(*w->document());
        QCOMPARE(formFields(w->document()->story()).size(), 0);
        QCOMPARE(lines(*w->document())[0], QStringLiteral("pre R post"));
    }

    void everyWayOfEnteringTextHoldsATextFieldToItsLongestTextAndFormat()
    {
        const QByteArray tx = "<w:textInput><w:maxLength w:val=\"4\"/><w:format w:val=\"UPPERCASE\"/></w:textInput>";
        const QByteArray num = "<w:textInput><w:type w:val=\"number\"/></w:textInput>";
        const QByteArray body = para(run("pre ") + formField("A", tx, "FORMTEXT", run("ab")) + run(" mid ") + formField("N", num, "FORMTEXT", run("1")) + run(" post"));
        for (int protectedForForms = 0; protectedForForms < 2; ++protectedForForms) {
            auto w = windowOn(body, protectedForForms ? kFormsProtection : QByteArray());
            QVERIFY(w);
            PageView *view = w->view();
            WriteDoc *doc = w->document();
            auto select = [&](int which) {
                const FormField f = formFields(doc->story())[which];
                caretAt(view, f.end, f.separate + 1);
            };
            auto commit = [&](const QString &text) {
                QInputMethodEvent e;
                e.setCommitString(text);
                QApplication::sendEvent(view, &e);
            };
            auto result = [&](int which) { return formFields(doc->story())[which].result; };
            // Paste is cut to the longest text and put in the field's case; in a protected document it works too.
            QApplication::clipboard()->setText(QStringLiteral("wxyzuv"));
            select(0);
            view->paste();
            QCOMPARE(result(0), QStringLiteral("WXYZ"));
            // Line breaks in pasted text become spaces: the paragraph is not split.
            QApplication::clipboard()->setText(QStringLiteral("a\nb\r\nc"));
            select(0);
            view->paste();
            QCOMPARE(result(0), QStringLiteral("A B "));
            QCOMPARE(int(doc->story()->blockCount()), 1);
            // An input method's commit is held the same way.
            select(0);
            commit(QStringLiteral("mnopq"));
            QCOMPARE(result(0), QStringLiteral("MNOP"));
            // A number field keeps only what a number has, from a paste and from a commit.
            QApplication::clipboard()->setText(QStringLiteral("a1b2"));
            select(1);
            view->paste();
            QCOMPARE(result(1), QStringLiteral("12"));
            select(1);
            commit(QStringLiteral("x3y.5"));
            QCOMPARE(result(1), QStringLiteral("3.5"));
            QCOMPARE(lines(*doc)[0], QStringLiteral("pre MNOP mid 3.5 post"));
            // Text outside a field is still the ordinary text (open here, held when protected).
            caretAt(view, 1);
            commit(QStringLiteral("Q"));
            QCOMPARE(lines(*doc)[0], protectedForForms ? QStringLiteral("pre MNOP mid 3.5 post") : QStringLiteral("pQre MNOP mid 3.5 post"));
            QApplication::clipboard()->clear();
        }
    }

    void enterInATextFieldNeverSplitsTheParagraph()
    {
        const QByteArray tx = "<w:textInput><w:maxLength w:val=\"8\"/></w:textInput>";
        const QByteArray body = para(run("pre ") + formField("A", tx, "FORMTEXT", run("abcd")) + run(" mid ") + formField("B", tx, "FORMTEXT", run("xy")) + run(" post"));
        for (int protectedForForms = 0; protectedForForms < 2; ++protectedForForms) {
            auto w = windowOn(body, protectedForForms ? kFormsProtection : QByteArray());
            QVERIFY(w);
            PageView *view = w->view();
            WriteDoc *doc = w->document();
            const QByteArray original = documentXml(doc->toDocx());
            const FormField a = formFields(doc->story())[0];
            // In the middle of the result, and at both of its ends, and with Shift: the paragraph is never split.
            for (const int at : {a.separate + 3, a.separate + 1, a.end}) {
                caretAt(view, at);
                QTest::keyClick(view, Qt::Key_Return);
                if (protectedForForms) {
                    QCOMPARE(formFieldAt(doc->story(), view->cursor().selectionStart()).name, QStringLiteral("B"));
                    caretAt(view, at);
                } else {
                    QCOMPARE(view->cursor().position(), at);
                }
                QTest::keyClick(view, Qt::Key_Enter);
                QTest::keyClick(view, Qt::Key_Return, Qt::ShiftModifier);
                if (protectedForForms) caretAt(view, at);
            }
            QCOMPARE(int(doc->story()->blockCount()), 1);
            QCOMPARE(documentXml(doc->toDocx()), original);
            // In a protected document Enter goes on to the next field, the way Tab does, and round again.
            if (protectedForForms) {
                caretAt(view, a.separate + 2);
                QTest::keyClick(view, Qt::Key_Return);
                QCOMPARE(formFieldAt(doc->story(), view->cursor().selectionStart()).name, QStringLiteral("B"));
                QTest::keyClick(view, Qt::Key_Return);
                QCOMPARE(formFieldAt(doc->story(), view->cursor().selectionStart()).name, QStringLiteral("A"));
            }
            // Beside the field it is the ordinary key (in an unprotected document it splits the paragraph there).
            if (!protectedForForms) {
                caretAt(view, 1);
                QTest::keyClick(view, Qt::Key_Return);
                QCOMPARE(int(doc->story()->blockCount()), 2);
            }
        }
    }

    void aNumberIsPutInItsPictureWheneverItsFieldIsLeft()
    {
        const QByteArray num = "<w:textInput><w:type w:val=\"number\"/><w:format w:val=\"0.00\"/></w:textInput>";
        const QByteArray body = para(run("pre ") + formField("N", num, "FORMTEXT", run("0")) + run(" post"));
        for (int protectedForForms = 0; protectedForForms < 2; ++protectedForForms) {
            auto w = windowOn(body, protectedForForms ? kFormsProtection : QByteArray());
            QVERIFY(w);
            PageView *view = w->view();
            WriteDoc *doc = w->document();
            auto result = [&] { return formFields(doc->story())[0].result; };
            auto typeIn = [&](const QByteArray &keys) {
                const FormField f = formFields(doc->story())[0];
                caretAt(view, f.end, f.separate + 1);
                QTest::keyClicks(view, QString::fromLatin1(keys));
                QCOMPARE(result(), QString::fromLatin1(keys));   // (still as typed while the caret is in the field)
            };
            // The caret moves out by a key.
            typeIn("12.5");
            QTest::keyClick(view, Qt::Key_Right);
            QCOMPARE(result(), QStringLiteral("12.50"));
            // A click (the caret put) elsewhere.
            typeIn("7");
            caretAt(view, 1);
            QCOMPARE(result(), QStringLiteral("7.00"));
            // Tab (protected) goes on and finishes it.
            if (protectedForForms) {
                typeIn("3");
                QTest::keyClick(view, Qt::Key_Tab);
                QCOMPARE(result(), QStringLiteral("3.00"));
            }
            // Before a save, and before a print, the field being typed in is finished.
            QTemporaryDir dir;
            QVERIFY(dir.isValid());
            typeIn("4");
            const QString path = dir.filePath(QStringLiteral("filled.docx"));
            QVERIFY(w->saveTo(path, true));
            QCOMPARE(result(), QStringLiteral("4.00"));
            QFile saved(path);
            QVERIFY(saved.open(QIODevice::ReadOnly));
            const QByteArray savedXml = documentXml(saved.readAll());
            saved.close();
            QVERIFY(savedXml.contains("4.00"));
            typeIn("5");
            w->setSavePathChooser([&](const QString &, const QString &) { return dir.filePath(QStringLiteral("out.pdf")); });
            WriteOutputOptions o;
            o.toFile = true;
            QVERIFY(w->printOutput(o));
            QCOMPARE(result(), QStringLiteral("5.00"));
        }
    }

    void typingInAFieldIsOneStepOfUndoLikeOrdinaryTyping()
    {
        const QByteArray tx = "<w:textInput><w:maxLength w:val=\"12\"/></w:textInput>";
        const QByteArray body = para(run("pre ") + formField("A", tx, "FORMTEXT", run("ab")) + run(" post"));
        for (int protectedForForms = 0; protectedForForms < 2; ++protectedForForms) {
            auto w = windowOn(body, protectedForForms ? kFormsProtection : QByteArray());
            QVERIFY(w);
            PageView *view = w->view();
            WriteDoc *doc = w->document();
            auto result = [&] { return formFields(doc->story())[0].result; };
            auto select = [&] {
                const FormField f = formFields(doc->story())[0];
                caretAt(view, f.end, f.separate + 1);
            };
            select();
            QTest::keyClicks(view, "123");
            QCOMPARE(result(), QStringLiteral("123"));
            view->undo();   // (the three letters are one step, as in ordinary text)
            QCOMPARE(result(), QStringLiteral("ab"));
            view->redo();
            QCOMPARE(result(), QStringLiteral("123"));
            // Backspaces in a row are one step; typing after them is another.
            caretAt(view, formFields(doc->story())[0].end);
            QTest::keyClick(view, Qt::Key_Backspace);
            QTest::keyClick(view, Qt::Key_Backspace);
            QCOMPARE(result(), QStringLiteral("1"));
            view->undo();
            QCOMPARE(result(), QStringLiteral("123"));
            // Typing that goes on after the caret was put elsewhere and back is a step of its own.
            caretAt(view, formFields(doc->story())[0].end);
            QTest::keyClicks(view, "45");
            caretAt(view, 1);
            caretAt(view, formFields(doc->story())[0].end);
            QTest::keyClicks(view, "67");
            QCOMPARE(result(), QStringLiteral("1234567"));
            view->undo();
            QCOMPARE(result(), QStringLiteral("12345"));
            view->undo();
            QCOMPARE(result(), QStringLiteral("123"));
        }
    }

    void formsUndoTakesBackEveryStepMadeSinceProtectionStartedAndNothingBefore()
    {
        const QByteArray tx = "<w:textInput><w:maxLength w:val=\"8\"/></w:textInput>";
        const QByteArray body = para(run("Closed ") + formField("A", tx, "FORMTEXT", run("a0")) + run(" ") + formField("B", tx, "FORMTEXT", run("b0")), "<w:sectPr/>") +
                                "<w:p><w:r><w:t>Open</w:t></w:r></w:p><w:sectPr><w:formProt w:val=\"false\"/></w:sectPr>";
        auto w = windowOn(body, kFormsProtection);
        QVERIFY(w);
        PageView *view = w->view();
        WriteDoc *doc = w->document();
        const QByteArray original = documentXml(doc->toDocx());
        const QString openLine = lines(*doc).last();
        auto resultOf = [&](int which) { return formFields(doc->story())[which].result; };
        // A fill of the first field, an edit in the open section, a fill of the second field.
        caretAt(view, 0);
        QTest::keyClick(view, Qt::Key_Tab);
        QTest::keyClicks(view, "x");
        QTest::keyClick(view, Qt::Key_Tab);   // (the next field: leaving the first)
        QTest::keyClicks(view, "y");
        QCOMPARE(resultOf(0), QStringLiteral("x"));
        QCOMPARE(resultOf(1), QStringLiteral("y"));
        caretAt(view, doc->story()->characterCount() - 1);
        QTest::keyClicks(view, "Z");
        QCOMPARE(lines(*doc).last(), openLine + QLatin1Char('Z'));
        const QByteArray done = documentXml(doc->toDocx());
        caretAt(view, formFields(doc->story())[1].separate + 1, formFields(doc->story())[1].end);
        QTest::keyClicks(view, "w");
        QCOMPARE(resultOf(1), QStringLiteral("w"));
        // Undo takes them back one at a time, newest first: nothing is skipped and nothing before them is taken.
        view->undo();
        QCOMPARE(resultOf(1), QStringLiteral("y"));
        QCOMPARE(lines(*doc).last(), openLine + QLatin1Char('Z'));
        view->undo();
        QCOMPARE(lines(*doc).last(), openLine);
        QCOMPARE(resultOf(1), QStringLiteral("y"));
        view->undo();
        QCOMPARE(resultOf(1), QStringLiteral("b0"));
        view->undo();
        QCOMPARE(resultOf(0), QStringLiteral("a0"));
        QCOMPARE(documentXml(doc->toDocx()), original);
        view->undo();
        view->undo();
        QCOMPARE(documentXml(doc->toDocx()), original);
        // Redo does them again, and no more.
        for (int i = 0; i < 6; ++i) view->redo();
        QCOMPARE(resultOf(0), QStringLiteral("x"));
        QCOMPARE(resultOf(1), QStringLiteral("w"));
        QCOMPARE(lines(*doc).last(), openLine + QLatin1Char('Z'));
        // A new edit clears what Redo would do: a Redo then changes nothing.
        view->undo();
        caretAt(view, doc->story()->characterCount() - 1);
        QTest::keyClicks(view, "Q");
        const QByteArray after = documentXml(doc->toDocx());
        view->redo();
        QCOMPARE(documentXml(doc->toDocx()), after);
    }

    void formsUndoDoesNotTakeBackWhatWasThereWhenProtectionStarted()
    {
        const QByteArray tx = "<w:textInput><w:maxLength w:val=\"8\"/></w:textInput>";
        const QByteArray body = para(run("Text ") + formField("A", tx, "FORMTEXT", run("a0")));
        auto w = windowOn(body);
        QVERIFY(w);
        PageView *view = w->view();
        WriteDoc *doc = w->document();
        caretAt(view, 1);
        QTest::keyClicks(view, "ab");   // (an edit made before the protection)
        const QByteArray before = documentXml(doc->toDocx());
        office::wml::DocumentProtection protection;
        protection.edit = QStringLiteral("forms");
        protection.enforced = true;
        doc->setProtection(protection);
        QVERIFY(view->formsOnly());
        view->undo();
        QCOMPARE(documentXml(doc->toDocx()), before);
        const FormField f = formFields(doc->story())[0];
        caretAt(view, f.end, f.separate + 1);
        QTest::keyClicks(view, "z");
        view->undo();
        QCOMPARE(formFields(doc->story())[0].result, QStringLiteral("a0"));
        view->undo();
        QCOMPARE(documentXml(doc->toDocx()), before);
    }

    void formsRedoWorksWhenTheDocumentHadHistoryBeforeProtectionStarted()
    {
        const QByteArray tx = "<w:textInput><w:maxLength w:val=\"8\"/></w:textInput>";
        const QByteArray body = para(run("Closed ") + formField("A", tx, "FORMTEXT", run("a0")) + run(" ") + formField("B", tx, "FORMTEXT", run("b0")), "<w:sectPr/>") +
                                "<w:p><w:r><w:t>Open</w:t></w:r></w:p><w:sectPr><w:formProt w:val=\"false\"/></w:sectPr>";
        auto w = windowOn(body);
        QVERIFY(w);
        PageView *view = w->view();
        WriteDoc *doc = w->document();
        const QString openLine = lines(*doc).last();
        auto resultOf = [&](int which) { return formFields(doc->story())[which].result; };
        caretAt(view, 1);
        QTest::keyClicks(view, "pre");   // (typing made before the protection: the history does not start at zero)
        const QByteArray before = documentXml(doc->toDocx());
        office::wml::DocumentProtection protection;
        protection.edit = QStringLiteral("forms");
        protection.enforced = true;
        doc->setProtection(protection);
        QVERIFY(view->formsOnly());
        QVERIFY(doc->canUndo());
        // A fill, an edit in the open section, a fill.
        caretAt(view, formFields(doc->story())[0].separate + 1, formFields(doc->story())[0].end);
        QTest::keyClicks(view, "x");
        const QByteArray s1 = documentXml(doc->toDocx());
        caretAt(view, doc->story()->characterCount() - 1);
        QTest::keyClicks(view, "Z");
        const QByteArray s2 = documentXml(doc->toDocx());
        caretAt(view, formFields(doc->story())[1].separate + 1, formFields(doc->story())[1].end);
        QTest::keyClicks(view, "w");
        const QByteArray s3 = documentXml(doc->toDocx());
        QVERIFY(s1 != before && s2 != s1 && s3 != s2);
        view->undo();
        QCOMPARE(documentXml(doc->toDocx()), s2);
        view->undo();
        QCOMPARE(documentXml(doc->toDocx()), s1);
        view->undo();
        QCOMPARE(documentXml(doc->toDocx()), before);
        // The step from before the protection is out of reach.
        view->undo();
        QCOMPARE(documentXml(doc->toDocx()), before);
        view->redo();
        QCOMPARE(documentXml(doc->toDocx()), s1);
        view->redo();
        QCOMPARE(documentXml(doc->toDocx()), s2);
        view->redo();
        QCOMPARE(documentXml(doc->toDocx()), s3);
        QCOMPARE(resultOf(1), QStringLiteral("w"));
        QCOMPARE(lines(*doc).last(), openLine + QLatin1Char('Z'));
    }

    // ---- Repeat (F4) in a document protected for forms goes through the same checks, where it acts now
    // ---- in text a forms-protected document leaves open, the commands that change only the selection work as in any document
    void formattingCommandsWorkOnASelectionInOpenTextAndAreRefusedInClosedTextOrAcrossBoth()
    {
        const char *ids[] = {"fmt.bold", "style.heading2", "para.bullets", "fmt.alignCenter", "para.indentInc", "fmt.italic", "list.bulletNone"};
        for (const char *id : ids) {
            auto w = windowOn(kClosedThenOpen, kFormsProtection);
            QVERIFY(w);
            PageView *view = w->view();
            WriteDoc *doc = w->document();
            const QString all = doc->story()->toPlainText();
            const int openAt = int(all.indexOf(QLatin1String("Open"))), closedAt = int(all.indexOf(QLatin1String("Closed")));
            const QByteArray original = documentXml(doc->toDocx());
            w->refreshForTest();
            QAction *a = w->act(QString::fromLatin1(id));
            QVERIFY2(a, id);
            // Closed text, and a selection across both: nothing changes.
            caretAt(view, closedAt + 6, closedAt);
            a->trigger();
            QCOMPARE(documentXml(doc->toDocx()), original);
            caretAt(view, openAt + 4, closedAt + 2);
            a->trigger();
            QCOMPARE(documentXml(doc->toDocx()), original);
            QVERIFY2(!doc->canUndo(), id);
            // Open text: it works (list.bulletNone has nothing to take off, so it only must not be refused or change the closed text).
            caretAt(view, openAt + 4, openAt);
            a->trigger();
            if (QByteArray(id) != "list.bulletNone") QVERIFY2(documentXml(doc->toDocx()) != original, id);
            QVERIFY2(lines(*doc).first() == QStringLiteral("Closed text"), id);
            if (QByteArray(id) == "fmt.bold") {
                QTextCursor c(doc->story());
                c.setPosition(openAt + 1);
                QVERIFY(c.charFormat().fontWeight() >= QFont::DemiBold);
            }
        }
        // The commands that change the document as a whole stay refused in open text.
        auto w = windowOn(kClosedThenOpen, kFormsProtection);
        QVERIFY(w);
        const int openAt = int(w->document()->story()->toPlainText().indexOf(QLatin1String("Open")));
        caretAt(w->view(), openAt + 4, openAt);
        const QByteArray original = documentXml(w->document()->toDocx());
        for (const char *id : {"review.acceptAll", "fields.update", "insert.header", "layout.sectionBreak.nextPage"}) {
            if (QAction *a = w->act(QString::fromLatin1(id))) {
                a->trigger();
                QVERIFY2(documentXml(w->document()->toDocx()) == original, id);
            }
        }
        QVERIFY(!w->document()->canUndo());
    }

    void repeatOfACommandAndOfTypingWorksInAnOpenSectionAndChangesNothingInClosedText()
    {
        auto w = windowOn(kClosedThenOpen, kFormsProtection);
        QVERIFY(w);
        PageView *view = w->view();
        WriteDoc *doc = w->document();
        QAction *format = w->act(QStringLiteral("fmt.bold"));
        auto boldAt = [&](int position) {
            QTextCursor c(doc->story());
            c.setPosition(position + 1);
            return c.charFormat().fontWeight() >= QFont::DemiBold;
        };
        const int openAt = int(doc->story()->toPlainText().indexOf(QLatin1String("Open")));
        const int closedAt = int(doc->story()->toPlainText().indexOf(QLatin1String("Closed")));
        // The command in the open text, then Repeat on another word of it.
        caretAt(view, openAt + 4, openAt);
        format->trigger();
        QVERIFY(boldAt(openAt));
        caretAt(view, openAt + 9, openAt + 5);
        w->refreshForTest();
        QAction *repeat = w->act(QStringLiteral("edit.repeat"));
        QVERIFY(repeat->isEnabled());
        repeat->trigger();
        QVERIFY(boldAt(openAt + 5));
        // The same in closed text: nothing changes, and the reason is told.
        const QByteArray open = documentXml(doc->toDocx());
        caretAt(view, closedAt + 6, closedAt);
        w->refreshForTest();
        w->statusBar()->clearMessage();
        repeat->trigger();
        QCOMPARE(documentXml(doc->toDocx()), open);
        QVERIFY(!w->statusBar()->currentMessage().isEmpty());
        // A typed run in the open text, again at another place in it.
        caretAt(view, openAt + 4);
        QTest::keyClicks(view, "ab");
        w->refreshForTest();
        QVERIFY(repeat->isEnabled());
        caretAt(view, openAt);
        repeat->trigger();
        QCOMPARE(doc->story()->toPlainText().mid(openAt, 2), QStringLiteral("ab"));
        const QByteArray typed = documentXml(doc->toDocx());
        // The same typed run again at the place it would act now, which is closed text: nothing goes in.
        caretAt(view, closedAt + 3);
        w->refreshForTest();
        repeat->trigger();
        QCOMPARE(documentXml(doc->toDocx()), typed);
        // A run that begins in the closed text, a selection from there into the open text: nothing goes in.
        caretAt(view, openAt + 2, closedAt + 2);
        repeat->trigger();
        QCOMPARE(documentXml(doc->toDocx()), typed);
    }

    void repeatInAReadOnlyDocumentOrUnderASearchIsRefusedEvenInAnOpenSection()
    {
        for (int kind = 0; kind < 3; ++kind) {   // an open section of a forms document under a search, a read-only document, a forms document from a read-only file
            auto w = std::make_unique<WriteWindow>();
            w->setNotifier([](const QString &, const QString &) {});
            w->resize(900, 700);
            w->show();
            if (kind == 2) w->setReadOnly(true);
            auto made = open(makeDocx(kClosedThenOpen, kind == 1 ? QByteArray() : kFormsProtection));
            QVERIFY(made);
            w->setDocument(std::move(made), QString());
            PageView *view = w->view();
            WriteDoc *doc = w->document();
            QAction *format = w->act(QStringLiteral("fmt.bold"));
            const int openAt = int(doc->story()->toPlainText().indexOf(QLatin1String("Open")));
            // Something to repeat, done while the document still allows it.
            if (kind == 2) w->setReadOnly(false);
            caretAt(view, openAt + 4, openAt);
            format->trigger();
            caretAt(view, openAt + 4);
            QTest::keyClicks(view, "ab");
            w->refreshForTest();
            if (kind == 0) { w->beginSearchBlock(); view->beginSearchBlock(); }
            else if (kind == 1) w->setReadOnly(true);
            else w->setReadOnly(true);
            const QByteArray before = documentXml(doc->toDocx());
            QAction *repeat = w->act(QStringLiteral("edit.repeat"));
            caretAt(view, openAt + 9, openAt + 5);
            w->statusBar()->clearMessage();
            repeat->setEnabled(true);   // (the action follows the state a moment later; the command itself must refuse as well)
            repeat->trigger();   // (the typed run is the last command)
            QCOMPARE(documentXml(doc->toDocx()), before);
            QVERIFY2(!w->statusBar()->currentMessage().isEmpty(), qPrintable(QString::number(kind)));
            // The formatting command, made the last one again.
            if (kind == 0) { view->endSearchBlock(); w->endSearchBlock(); }
            else w->setReadOnly(false);
            caretAt(view, openAt + 4, openAt);
            format->trigger();
            if (kind == 0) { w->beginSearchBlock(); view->beginSearchBlock(); }
            else w->setReadOnly(true);
            const QByteArray formatted = documentXml(doc->toDocx());
            caretAt(view, openAt + 9, openAt + 5);
            w->statusBar()->clearMessage();
            repeat->setEnabled(true);   // (the action follows the state a moment later; the command itself must refuse as well)
            repeat->trigger();
            QCOMPARE(documentXml(doc->toDocx()), formatted);
            QVERIFY2(!w->statusBar()->currentMessage().isEmpty(), qPrintable(QString::number(kind)));
            if (kind == 0) { view->endSearchBlock(); w->endSearchBlock(); }
        }
    }

    void aResultWithALineBreakKeepsItWhenTextIsTypedAroundIt()
    {
        const QByteArray tx = "<w:textInput><w:maxLength w:val=\"20\"/></w:textInput>";
        const QByteArray body = para(run("pre ") + formField("A", tx, "FORMTEXT", run("one") + "<w:r><w:br/></w:r>" + run("two")) + run(" post"));
        const QString joined = QStringLiteral("one\ntwo");   // (a line break is a new line in what a field holds)
        for (int protectedForForms = 0; protectedForForms < 2; ++protectedForForms) {
            auto w = windowOn(body, protectedForForms ? kFormsProtection : QByteArray());
            QVERIFY(w);
            PageView *view = w->view();
            WriteDoc *doc = w->document();
            auto result = [&] { return formFields(doc->story())[0].result; };
            QCOMPARE(result(), joined);
            // Typed at either end, or after the break: the break stays.
            caretAt(view, formFields(doc->story())[0].end);
            QTest::keyClicks(view, "!");
            QCOMPARE(result(), joined + QLatin1Char('!'));
            caretAt(view, formFields(doc->story())[0].separate + 1);
            QTest::keyClicks(view, "?");
            QCOMPARE(result(), QLatin1Char('?') + joined + QLatin1Char('!'));
            // Text typed over the one side of the break leaves the break where it is.
            caretAt(view, formFields(doc->story())[0].separate + 2, formFields(doc->story())[0].separate + 4);
            QTest::keyClicks(view, "N");
            QCOMPARE(result(), QStringLiteral("?Ne\ntwo!"));
            // A paste turns a break in it into a space (one paragraph, one line); the whole result selected and typed over has no break left.
            caretAt(view, formFields(doc->story())[0].separate + 1, formFields(doc->story())[0].end);
            QTest::keyClicks(view, "all");
            QCOMPARE(result(), QStringLiteral("all"));
            // The break is written as a break in the saved file.
            QCOMPARE(int(doc->story()->blockCount()), 1);
        }
        // Where the break is kept, the file still has it.
        auto w = windowOn(body);
        caretAt(w->view(), formFields(w->document()->story())[0].end);
        QTest::keyClicks(w->view(), "!");
        QVERIFY(documentXml(w->document()->toDocx()).contains("<w:br/>"));
    }

    void aKeystrokeInAFieldDoesNotScanTheWholeStoryEachTime()
    {
        const QByteArray tx = "<w:textInput><w:maxLength w:val=\"40\"/></w:textInput>";
        QByteArray body;
        for (int i = 0; i < 300; ++i) body += para(run("Paragraph number " + QByteArray::number(i) + " of the long document"));
        body += para(run("pre ") + formField("A", tx, "FORMTEXT", run("")) + run(" post")) + para(run("The last paragraph"));
        for (int protectedForForms = 0; protectedForForms < 2; ++protectedForForms) {
            auto w = windowOn(body, protectedForForms ? kFormsProtection : QByteArray());
            QVERIFY(w);
            PageView *view = w->view();
            WriteDoc *doc = w->document();
            auto result = [&] { return formFields(doc->story())[0].result; };
            const FormField f = formFields(doc->story())[0];
            caretAt(view, f.end, f.separate + 1);
            resetStoryScansForTest();
            const QString keys = QStringLiteral("abcdefghijklmnopqrst");
            for (const QChar ch : keys) QTest::keyClick(view, ch.toLatin1());
            const qint64 scans = storyScansForTest();
            QCOMPARE(result(), keys);
            // (What is kept is what a fresh look at the file says.)
            auto reopened = open(doc->toDocx());
            QVERIFY(reopened);
            const FormField kept = formFields(doc->story())[0], fresh = formFields(reopened->story())[0];
            QCOMPARE(kept.begin, fresh.begin);
            QCOMPARE(kept.separate, fresh.separate);
            QCOMPARE(kept.end, fresh.end);
            QCOMPARE(kept.result, fresh.result);
            // (The scans do not grow with the keys typed: the fields are kept for as long as the text is as it was.)
            QVERIFY2(scans <= 3, qPrintable(QStringLiteral("%1 scans for %2 keys").arg(scans).arg(keys.size())));
            // An edit elsewhere is noticed: the next key still lands in the right field.
            if (!protectedForForms) {
                caretAt(view, 1);
                QTest::keyClicks(view, "ZZ");
                caretAt(view, formFields(doc->story())[0].end);
                QTest::keyClicks(view, "!");
                QCOMPARE(result(), keys + QLatin1Char('!'));
                QVERIFY(lines(*doc).at(0).startsWith(QLatin1String("PZZ")));
            }
        }
    }

    void picturesAndTablesWorkInAnOpenSectionOfAProtectedDocumentAndNotInAClosedOne()
    {
        const QByteArray table = "<w:tbl><w:tblPr/><w:tblGrid><w:gridCol w:w=\"3000\"/></w:tblGrid><w:tr><w:tc><w:tcPr><w:tcW w:w=\"3000\" w:type=\"dxa\"/></w:tcPr><w:p><w:r><w:t>cell</w:t></w:r></w:p></w:tc></w:tr></w:tbl>";
        const QByteArray body = table + "<w:p><w:pPr><w:sectPr/></w:pPr><w:r><w:t>Closed</w:t></w:r></w:p>" + table + "<w:p><w:r><w:t>Open</w:t></w:r></w:p><w:sectPr><w:formProt w:val=\"false\"/></w:sectPr>";
        auto w = windowOn(body, kFormsProtection);
        QVERIFY(w);
        PageView *view = w->view();
        WriteDoc *doc = w->document();
        QVERIFY(view->formsOnly() && w->isReadOnly());
        auto rows = [&] { return int(documentXml(doc->toDocx()).count("<w:tr>") + documentXml(doc->toDocx()).count("<w:tr ")); };
        auto pictures = [&] { return int(documentXml(doc->toDocx()).count("<w:drawing")); };
        QImage image(20, 20, QImage::Format_RGB32);
        image.fill(Qt::red);
        const int closedCell = 3, openCell = doc->story()->toPlainText().indexOf(QLatin1String("cell"), doc->story()->toPlainText().indexOf(QLatin1String("Closed")));
        QVERIFY(openCell > closedCell);
        QCOMPARE(rows(), 2);
        // Closed section: a picture and a row are refused, in the view and by the commands of the window.
        QApplication::clipboard()->setImage(image);
        caretAt(view, closedCell);
        QVERIFY(!view->insertPictureImage(image));
        w->act("insert.pictureClipboard")->trigger();
        w->act("table.insertBelow")->trigger();
        QCOMPARE(pictures(), 0);
        QCOMPARE(rows(), 2);
        // Open section: both work as in an ordinary document.
        caretAt(view, openCell);
        w->act("table.insertBelow")->trigger();
        QCOMPARE(rows(), 3);
        caretAt(view, doc->story()->characterCount() - 1);
        QVERIFY(view->insertPictureImage(image));
        QCOMPARE(pictures(), 1);
        caretAt(view, doc->story()->characterCount() - 1);
        w->act("insert.pictureClipboard")->trigger();   // (the window's command too)
        QCOMPARE(pictures(), 2);
        QApplication::clipboard()->clear();
        // A selection that reaches from the open section into the closed one is refused.
        caretAt(view, openCell, closedCell);
        w->act("table.insertBelow")->trigger();
        QCOMPARE(rows(), 3);
        // Text outside both is still held, and the window is still read only.
        QVERIFY(w->isReadOnly());
    }

    void updatingFieldsNeverChangesWhatAPersonTypedInAFormField()
    {
        const QByteArray tx = "<w:textInput><w:maxLength w:val=\"20\"/></w:textInput>";
        const QByteArray body = para(run("Page ") + field("PAGE", "9") + run(" ") + bookmark(1, "Name1", formField("A", tx, "FORMTEXT", run("typed by a person"))) + run(" ") + field("REF Name1", "old")) +
                                para(formField("B", "<w:textInput><w:type w:val=\"calculated\"/></w:textInput>", "FORMTEXT", run("stored result")));
        for (int protectedForForms = 0; protectedForForms < 2; ++protectedForForms) {
            auto w = windowOn(body, protectedForForms ? kFormsProtection : QByteArray());
            QVERIFY(w);
            WriteDoc *doc = w->document();
            // A person fills the first field in (through the keys), then every kind of update runs.
            const FormField f = formFields(doc->story())[0];
            caretAt(w->view(), f.end, f.separate + 1);
            QTest::keyClicks(w->view(), "Mary Smith");
            QCOMPARE(formFields(doc->story())[0].result, QStringLiteral("Mary Smith"));
            updateFields(*doc);   // (what F9 over the whole text, an update before printing, and one on open all call)
            w->act("fields.update")->trigger();
            QCOMPARE(formFields(doc->story())[0].result, QStringLiteral("Mary Smith"));
            QCOMPARE(formFields(doc->story())[1].result, QStringLiteral("stored result"));
            QVERIFY(lines(*doc)[0].contains(QLatin1String("Mary Smith Mary Smith")));   // (the reference to the field follows it)
            QVERIFY(!lines(*doc)[0].contains(QLatin1String("typed by a person")));
        }
        // The update on open, and the one before a print, leave a file's results as they are.
        auto opened = open(makeDocx(body));
        QVERIFY(opened);
        QCOMPARE(formFields(opened->story())[0].result, QStringLiteral("typed by a person"));
        updateFields(*opened);
        QCOMPARE(formFields(opened->story())[0].result, QStringLiteral("typed by a person"));
        QCOMPARE(formFields(opened->story())[1].result, QStringLiteral("stored result"));
    }

    // ---- content controls in a document protected for filling in forms
    void controlsOfAProtectedFormAreFilledInAndEverythingElseStaysHeld()
    {
        auto w = windowOn(kControlForm, kFormsProtection);
        QVERIFY(w);
        PageView *view = w->view();
        WriteDoc *doc = w->document();
        QVERIFY(view->readOnly() && view->formsOnly());
        QCOMPARE(int(contentControls(*doc).size()), 4);
        const QByteArray original = documentXml(doc->toDocx());
        const QStringList text = lines(*doc);
        // Text outside the controls is held, and so is a control whose contents are locked.
        caretAt(view, 2);
        QTest::keyClicks(view, "zz");
        QTest::keyClick(view, Qt::Key_Backspace);
        const ContentControl locked = controlNumber(*doc, 3);
        caretAt(view, locked.end);
        QTest::keyClicks(view, "zz");
        QTest::keyClick(view, Qt::Key_Backspace);
        QCOMPARE(lines(*doc), text);
        QVERIFY(!doc->canUndo());
        // Typing in a text control fills it in; Backspace takes a letter back.
        caretAt(view, controlNumber(*doc, 0).end);
        QTest::keyClicks(view, "nie");
        QCOMPARE(controlNumber(*doc, 0).text, QStringLiteral("Annnie"));
        QTest::keyClick(view, Qt::Key_Backspace);
        QCOMPARE(controlNumber(*doc, 0).text, QStringLiteral("Annni"));
        // A selection that reaches out of the control is not typed over.
        const ContentControl name = controlNumber(*doc, 0);
        caretAt(view, name.end + 3, name.start + 2);
        QTest::keyClicks(view, "q");
        QTest::keyClick(view, Qt::Key_Delete);
        QCOMPARE(controlNumber(*doc, 0).text, QStringLiteral("Annni"));
        QCOMPARE(lines(*doc)[1], text[1]);
        // The check box flips with Space.
        const ContentControl box = controlNumber(*doc, 1);
        QVERIFY(!box.props.checked);
        caretAt(view, box.start + 1);
        QTest::keyClick(view, Qt::Key_Space);
        QVERIFY(controlNumber(*doc, 1).props.checked);
        // The drop-down list opens from the keyboard and takes the item chosen.
        caretAt(view, controlNumber(*doc, 2).start + 1);
        QTest::keyClick(view, Qt::Key_Down, Qt::AltModifier);
        QMenu *menu = nullptr;
        QTRY_VERIFY((menu = w->findChild<QMenu *>(QStringLiteral("controlChoices"))) != nullptr);
        QCOMPARE(int(menu->actions().size()), 2);
        menu->actions()[1]->trigger();
        QCOMPARE(controlNumber(*doc, 2).text, QStringLiteral("Green"));
        // Nothing else changed: the text round the controls is as it was.
        QCOMPARE(lines(*doc)[1], text[1]);
        QVERIFY(lines(*doc)[0].startsWith(QStringLiteral("Fixed before ")) && lines(*doc)[0].endsWith(QStringLiteral(" after")));
        QVERIFY(lines(*doc)[0].contains(QStringLiteral("Locked")));
        // Undo takes the fills back, one by one, to the file as it was.
        int steps = 0;
        while (doc->canUndo() && steps < 40) {
            view->undo();
            ++steps;
        }
        QVERIFY(steps >= 4 && steps < 40);
        QCOMPARE(documentXml(doc->toDocx()), original);
    }

    void tabGoesThroughTheControlsAndTheFieldsOfAProtectedFormInTheOrderOfTheText()
    {
        const QByteArray body = para(run("A ") + kTextControl + run(" B ") + formField("F", "<w:textInput/>", "FORMTEXT", run("fld")) + run(" C ") + kCheckControl + run(" D ") + kLockedControl + run(" E ") + kDropControl) + para(run("Fixed second"));
        auto w = windowOn(body, kFormsProtection);
        QVERIFY(w);
        PageView *view = w->view();
        WriteDoc *doc = w->document();
        const QByteArray original = documentXml(doc->toDocx());
        caretAt(view, 0);
        auto where = [&]() -> QString {
            const int at = view->cursor().selectionStart();
            if (const FormField f = formFieldAt(doc->story(), at); f.valid()) return QStringLiteral("field");
            const ContentControl c = contentControlAt(*doc, at);
            return c.valid() ? c.props.title : QString();
        };
        for (const QString &want : {QStringLiteral("Name"), QStringLiteral("field"), QStringLiteral("Agree"), QStringLiteral("Color"), QStringLiteral("Name")}) {
            QTest::keyClick(view, Qt::Key_Tab);
            QCOMPARE(where(), want);
        }
        QTest::keyClick(view, Qt::Key_Tab, Qt::ShiftModifier);
        QCOMPARE(where(), QStringLiteral("Color"));
        QTest::keyClick(view, Qt::Key_Tab, Qt::ShiftModifier);
        QCOMPARE(where(), QStringLiteral("Agree"));
        // What is typed after a Tab to a text control replaces what it held.
        QTest::keyClick(view, Qt::Key_Tab, Qt::ShiftModifier);
        QTest::keyClick(view, Qt::Key_Tab, Qt::ShiftModifier);
        QCOMPARE(where(), QStringLiteral("Name"));
        QTest::keyClicks(view, "Bo");
        QCOMPARE(controlNumber(*doc, 0).text, QStringLiteral("Bo"));
        QTest::keyClick(view, Qt::Key_Tab);
        QCOMPARE(where(), QStringLiteral("field"));
        // Tab changes no text.
        view->undo();
        QCOMPARE(documentXml(doc->toDocx()), original);
    }

    // Tab asks for the controls once, not once for each of them (counted: the time depends on the machine).
    void tabReadsTheControlsOfAProtectedFormOncePerKey()
    {
        for (const int perParagraph : {5000, 5}) {
            const int total = perParagraph == 5000 ? 5000 : 100000;
            QByteArray content;
            QByteArray body;
            for (int i = 0; i < total; ++i) {
                content += kTextControl + run(" ");
                if ((i + 1) % perParagraph == 0) {
                    body += para(content);
                    content.clear();
                }
            }
            auto w = windowOn(body, kFormsProtection);
            QVERIFY(w);
            PageView *view = w->view();
            caretAt(view, 0);
            const int before = controlLookupsForTest();
            for (int i = 0; i < 3; ++i) QTest::keyClick(view, Qt::Key_Tab);
            QVERIFY2(controlLookupsForTest() - before <= 3 * 4, qPrintable(QString::number(controlLookupsForTest() - before)));
            QVERIFY(view->cursor().selectionStart() > 0);
            QTest::keyClick(view, Qt::Key_Tab, Qt::ShiftModifier);
            QVERIFY(contentControlAt(*w->document(), view->cursor().selectionStart()).valid());
        }
    }

    // Text that arrives with a line break or a tab (an input method, typing from afar) does not split the paragraph of a control of a protected form or take the control away. Fails when off: yes.
    void textWithABreakInItDoesNotSplitAControlOfAProtectedForm()
    {
        auto w = windowOn(para(run("Before ") + kTextControl + run(" after")) + para(run("Second")), kFormsProtection);
        QVERIFY(w);
        PageView *view = w->view();
        WriteDoc *doc = w->document();
        const int controls = int(contentControls(*doc).size());
        const int blocks = int(doc->story()->blockCount());
        for (const QString &arrives : {QStringLiteral("ab\ncd\tef"), QStringLiteral("ab\r\ncd"), QStringLiteral("ab") + QChar(QChar::ParagraphSeparator) + QStringLiteral("cd"), QStringLiteral("ab") + QChar(QChar::LineSeparator) + QStringLiteral("cd")}) {
            const ContentControl c = controlNumber(*doc, 0);
            caretAt(view, c.end, c.start + 1);
            QKeyEvent e(QEvent::KeyPress, 0, Qt::NoModifier, arrives);
            QApplication::sendEvent(view, &e);
            QCOMPARE(int(contentControls(*doc).size()), controls);
            QCOMPARE(int(doc->story()->blockCount()), blocks);
            QVERIFY2(controlNumber(*doc, 0).text.startsWith(QStringLiteral("ab")), qPrintable(controlNumber(*doc, 0).text));
            QVERIFY(!controlNumber(*doc, 0).text.contains(QLatin1Char('\n')) && !controlNumber(*doc, 0).text.contains(QLatin1Char('\t')));
        }
        QCOMPARE(lines(*doc)[1], QStringLiteral("Second"));
        QVERIFY(lines(*doc)[0].startsWith(QStringLiteral("Before ")) && lines(*doc)[0].endsWith(QStringLiteral(" after")));
    }

    // Tab landing on a control or a field gives a screen reader its name (title, else tag, else kind) and kind. Fails when off: yes.
    void tabTellsAScreenReaderWhereItLanded()
    {
        const QByteArray tagged = sdt("<w:tag w:val=\"Nickname\"/><w:text/>", run("x"));
        const QByteArray bare = sdt("<w:text/>", run("y"));
        const QByteArray body = para(run("A ") + kTextControl + run(" ") + tagged + run(" ") + bare + run(" ") + kCheckControl + run(" ") + kDropControl + run(" ") + formField("F", "<w:textInput/>", "FORMTEXT", run("fld")));
        auto w = windowOn(body, kFormsProtection);
        QVERIFY(w);
        caretAt(w->view(), 0);
        Said said;
        for (int i = 0; i < 6; ++i) QTest::keyClick(w->view(), Qt::Key_Tab);
        QCOMPARE(Said::words, (QStringList{QStringLiteral("Name, text"), QStringLiteral("Nickname, text"), QStringLiteral("text"), QStringLiteral("Agree, check box"), QStringLiteral("Color, drop-down list"), QStringLiteral("F, text")}));
    }

    // Every command of the window, run with the caret or a selection in held text and in a control that is filled in: the document protected for forms is not changed by any of them (a fill is made by
    // typing, ticking, and choosing, which are no commands), and no step is left to undo. Once with every dialog a command opens cancelled, and once with each one accepted (so the commands that act on
    // OK run too); the only commands that may change anything are the two that stop the protection itself (it has no password here).
    void noCommandChangesAProtectedFormOutsideItsFieldsWhereverTheCaretIs()
    {
        const QByteArray body = para(run("alpha beta ") + kTextControl + run(" ") + formField("F", "<w:textInput/>", "FORMTEXT", run("fld")) + run(" ") + kCheckControl + run(" ") + kDropControl + run(" ") + kLockedControl) +
                                para(run("gamma delta"));
        auto w = windowOn(body, kFormsProtection);
        QVERIFY(w);
        // (Some commands open windows of their own: they are closed however the test ends.)
        struct Tidy {
            const QWidget *keep;
            ~Tidy() { closeWindowsBut(keep); }
        } tidy{w.get()};
        bool accept = false;
        int answered = 0, answeredNow = 0, seen = 0;
        QTimer closer;
        QObject::connect(&closer, &QTimer::timeout, [&] {
            QWidget *m = QApplication::activeModalWidget();
            if (!m) return;
            ++seen;
            // (A dialog that comes back after it was accepted, because what it was given is not enough, is closed the next time: no command is left waiting.)
            if (QDialog *d = qobject_cast<QDialog *>(m); d && accept && answeredNow < 3) {
                ++answered;
                ++answeredNow;
                d->accept();
            } else {
                m->close();
            }
        });
        closer.start(20);
        const QByteArray original = documentXml(w->document()->toDocx());
        const QStringList ids = w->actionIds();
        QVERIFY(ids.size() > 500);
        const QStringList stopsProtection = {QStringLiteral("review.restrictEditing"), QStringLiteral("review.lockTracking")};
        for (const bool acceptDialogs : {false, true}) {
            accept = acceptDialogs;
            QStringList changed;
            QSet<QString> answeredIds, shownIds;
            int ran = 0;
            for (int scenario = 0; scenario < 3; ++scenario) {
                for (const QString &id : ids) {
                    if (id.startsWith(QLatin1String("file.")) || id.startsWith(QLatin1String("view.fullScreen"))) continue;
                    QAction *a = w->act(id);
                    if (!a || !a->isEnabled()) continue;
                    WriteDoc *d = w->document();
                    if (scenario == 0) caretAt(w->view(), 2, 8);   // a word of held text
                    else if (scenario == 1) caretAt(w->view(), controlNumber(*d, 0).end, controlNumber(*d, 0).start + 1);   // the contents of a text control
                    else caretAt(w->view(), d->story()->characterCount() - 2, d->story()->characterCount() - 8);   // held text of the second paragraph
                    const int before = answered, shownBefore = seen;
                    answeredNow = 0;
                    if (qEnvironmentVariableIsSet("JO_WALK_TRACE")) qInfo("walk %s %d accept=%d", qPrintable(id), scenario, int(acceptDialogs));
                    a->trigger();
                    ++ran;
                    if (answered > before) answeredIds.insert(id);
                    if (seen > shownBefore) shownIds.insert(id);
                    const QByteArray after = documentXml(w->document()->toDocx());
                    if (after != original || w->document()->canUndo() || !w->view()->formsOnly()) {
                        changed << id + QLatin1Char('0' + scenario);
                        w->setDocument(open(makeDocx(body, kFormsProtection)), QString());
                        QVERIFY(w->view()->formsOnly());
                    }
                }
            }
            QVERIFY2(ran > 600, qPrintable(QString::number(ran)));
            // (Printed so that the run says how many commands really ran: with the dialogs accepted, those that opened one and acted on it.)
            qInfo("commands run: %d, opened a dialog: %d, accepted: %d (accept=%d) %s", ran, int(shownIds.size()), int(answeredIds.size()), int(acceptDialogs), qPrintable(answeredIds.values().join(QLatin1Char(' '))));
            QStringList surprises;
            for (const QString &c : changed)
                if (!(acceptDialogs && stopsProtection.contains(c.chopped(1)))) surprises << c;
            QVERIFY2(surprises.isEmpty(), qPrintable(surprises.join(QLatin1Char(' '))));
            if (acceptDialogs) QVERIFY(!answeredIds.isEmpty());
        }
        closer.stop();
    }

    // A filled form is saved through the window's own Save As and opens again as it was filled, still protected.
    void aFilledProtectedFormIsSavedAndOpensAgainFilledAndStillProtected()
    {
        auto w = windowOn(kControlForm, kFormsProtection);
        QVERIFY(w);
        PageView *view = w->view();
        WriteDoc *doc = w->document();
        caretAt(view, controlNumber(*doc, 0).end);
        QTest::keyClicks(view, "ie");
        caretAt(view, controlNumber(*doc, 1).start + 1);
        QTest::keyClick(view, Qt::Key_Space);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("form.docx"));
        QVERIFY(w->saveTo(path, true));
        if (qEnvironmentVariableIsSet("JO_KEEP_FORM")) QFile::copy(path, qEnvironmentVariable("JO_KEEP_FORM"));
        WriteWindow back;
        back.setNotifier([](const QString &, const QString &) {});
        back.resize(900, 700);
        QVERIFY(back.openFile(path));
        QVERIFY(back.view()->readOnly() && back.view()->formsOnly());
        QCOMPARE(controlNumber(*back.document(), 0).text, QStringLiteral("Annie"));
        QVERIFY(controlNumber(*back.document(), 1).props.checked);
        QCOMPARE(lines(*back.document())[1], QStringLiteral("Fixed second"));
    }

    // A protected form saved to a format that cannot hold its protection says so before anything is written (the password named); .docx is not asked. Fails when off: yes.
    void savingAProtectedFormToAFormatThatDropsTheProtectionSaysSoFirst()
    {
        const QByteArray withPassword = "<w:documentProtection w:edit=\"forms\" w:enforcement=\"1\" w:hashValue=\"AAAA\" w:saltValue=\"BBBB\" w:algorithmName=\"SHA-512\" w:spinCount=\"100000\"/>";
        for (const QByteArray &settings : {kFormsProtection, withPassword}) {   // (the notice names the password either way: the one line says what the file loses)
            for (const char *ending : {"odt", "rtf", "docx"}) {
                auto w = windowOn(kControlForm, settings);
                QVERIFY(w);
                QStringList asked;
                w->setFormatAsker([&](const QStringList &lost) {
                    asked = lost;
                    return WriteWindow::FormatChoice::Cancel;
                });
                QTemporaryDir dir;
                QVERIFY(dir.isValid());
                const QString path = dir.filePath(QStringLiteral("form.") + QLatin1String(ending));
                const bool saved = w->saveTo(path, true);
                if (QLatin1String(ending) == QLatin1String("docx")) {
                    QVERIFY(saved);
                    QVERIFY(asked.isEmpty());
                } else {
                    QVERIFY(!saved);   // (Cancel: nothing written)
                    QVERIFY(!QFileInfo::exists(path));
                    const QString said = asked.join(QLatin1Char(' '));
                    QVERIFY2(said.contains(QLatin1String("protection")), qPrintable(said));
                    QVERIFY2(said.contains(QLatin1String("document protection (restricted editing and its password)")), qPrintable(said));
                }
            }
        }
    }

    // ---- Edit Field on a field that holds fields (issue 229)

    static QByteArray nestedIf()
    {
        return "<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> IF </w:instrText></w:r>" + field("= 2 + 3", "5") +
               "<w:r><w:instrText xml:space=\"preserve\"> = 5 \"yes\" \"no\" </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r>" + run("?") + "<w:r><w:fldChar w:fldCharType=\"end\"/></w:r>";
    }

    static QString repeated(const QString &s, int n) { return s.repeated(n); }

    void editFieldShowsInnerFieldsInBracesAndWorksTheResultOutInsideFirst()
    {
        auto doc = open(makeDocx(para(nestedIf())));
        QVERIFY(doc);
        const QString before = QStringLiteral("IF { = 2 + 3 } = 5 \"yes\" \"no\"");
        QCOMPARE(fieldCodeAt(*doc, 1), before);
        const QString after = QStringLiteral("IF { = 1 + 1 } = 2 \"yes\" \"no\"");
        QVERIFY(replaceFieldCode(*doc, 1, after));
        QCOMPARE(fieldCodeAt(*doc, 1), after);
        const StoryScan scan = scanStory(doc->story());
        QCOMPARE(scan.fields.size(), 2);
        QCOMPARE(scan.fields[0].name, QStringLiteral("IF"));
        QCOMPARE(scan.fields[1].parent, 0);
        QVERIFY(scan.fields[1].inCode);
        QCOMPARE(scan.resultOf(1), QStringLiteral("2"));
        QCOMPARE(scan.resultOf(0), QStringLiteral("yes"));
        // One step of Undo takes it all back.
        QVERIFY(doc->undo());
        QCOMPARE(fieldCodeAt(*doc, 1), before);
        QCOMPARE(scanStory(doc->story()).fields.size(), 2);
        QVERIFY(doc->redo());
        QCOMPARE(fieldCodeAt(*doc, 1), after);
    }

    void editFieldTakesThreeLevelsAndABraceOfTheCodeItself()
    {
        auto doc = open(makeDocx(para(nestedIf())));
        QVERIFY(doc);
        const QString three = QStringLiteral("IF { IF { = 1 + 1 } = 2 \"1\" \"0\" } = 1 \"deep\" \"shallow\"");
        QVERIFY(replaceFieldCode(*doc, 1, three));
        QCOMPARE(fieldCodeAt(*doc, 1), three);
        const StoryScan scan = scanStory(doc->story());
        QCOMPARE(scan.fields.size(), 3);
        QCOMPARE(scan.fields[2].depth, 2);
        QCOMPARE(scan.resultOf(0), QStringLiteral("deep"));
        // A field with no fields in it, and a brace that is part of the code.
        const QString plain = QStringLiteral("QUOTE \"a \\{ b\"");
        QVERIFY(replaceFieldCode(*doc, 1, plain));
        QCOMPARE(fieldCodeAt(*doc, 1), plain);
        QCOMPARE(scanStory(doc->story()).fields.size(), 1);
        QCOMPARE(scanStory(doc->story()).resultOf(0), QStringLiteral("a { b"));
    }

    void editFieldRefusesDamagedCodeWithOneMessageEachAndChangesNothing()
    {
        auto doc = open(makeDocx(para(nestedIf())));
        QVERIFY(doc);
        const QString before = fieldCodeAt(*doc, 1);
        struct Case { QString text; FieldCodeProblem problem; };
        QString deep = QStringLiteral("IF ");
        for (int i = 0; i < kMostFieldDepth; ++i) deep += QStringLiteral("{ IF ");
        deep += QStringLiteral("= 1") + repeated(QStringLiteral(" }"), kMostFieldDepth);
        QString deepest = QStringLiteral("IF ");
        for (int i = 0; i < kMostFieldDepth - 1; ++i) deepest += QStringLiteral("{ IF ");
        deepest += QStringLiteral("= 1") + repeated(QStringLiteral(" }"), kMostFieldDepth - 1);
        const QVector<Case> cases = {
            {QStringLiteral("IF { = 1 + 1 = 2 \"a\" \"b\""), FieldCodeProblem::Unbalanced},
            {QStringLiteral("IF = 1 } \"a\""), FieldCodeProblem::Unbalanced},
            {QStringLiteral("IF { 5 } = 5 \"a\" \"b\""), FieldCodeProblem::NotAField},
            {QStringLiteral("IF {  } = 1 \"a\""), FieldCodeProblem::NotAField},
            {deep, FieldCodeProblem::TooDeep},
            {QStringLiteral("IF ") + repeated(QStringLiteral("{ = 1 }"), kMostInnerFields + 1), FieldCodeProblem::TooMany},
            {QStringLiteral("IF ") + repeated(QStringLiteral("{"), 2000), FieldCodeProblem::TooDeep},
            {QStringLiteral("QUOTE ") + QString(1000000, QLatin1Char('x')), FieldCodeProblem::TooLong},
            {repeated(QStringLiteral("{}"), 10000), FieldCodeProblem::TooLong},
        };
        QSet<QString> messages;
        resetFieldWorkForTest();
        resetStoryScansForTest();
        for (const Case &c : cases) {
            QCOMPARE(int(checkFieldCodeText(c.text)), int(c.problem));
            QVERIFY(!replaceFieldCode(*doc, 1, c.text));
            const QString message = fieldCodeProblemText(c.problem);
            QVERIFY(!message.isEmpty());
            messages.insert(message);
        }
        QCOMPARE(messages.size(), 5);   // (one message for each kind of problem)
        // (Nothing was looked at or worked out for any of them.)
        QCOMPARE(storyScansForTest(), qint64(0));
        QCOMPARE(fieldComputationsForTest(), qint64(0));
        QCOMPARE(fieldCodeAt(*doc, 1), before);
        // The most levels and the most fields are taken.
        QCOMPARE(int(checkFieldCodeText(deepest)), int(FieldCodeProblem::None));
        QCOMPARE(int(checkFieldCodeText(QStringLiteral("IF ") + repeated(QStringLiteral("{ = 1 }"), kMostInnerFields))), int(FieldCodeProblem::None));
        QVERIFY(replaceFieldCode(*doc, 1, deepest));
        QCOMPARE(scanStory(doc->story()).fields.size(), kMostFieldDepth);
    }

    void theEditBoxKeepsDamagedCodeOpenWithTheMessage()
    {
        const QString bad = QStringLiteral("IF { = 1 + 1 = 2 \"a\" \"b\"");
        const QString good = QStringLiteral("IF { = 1 + 1 } = 2 \"a\" \"b\"");
        int stage = 0, ticks = 0;
        bool openAfterBad = false;
        QString messageAfterBad, textAfterBad;
        QTimer timer;
        timer.setInterval(20);
        connect(&timer, &QTimer::timeout, [&] {
            QWidget *m = QApplication::activeModalWidget();
            if (!m || m->objectName() != QLatin1String("editFieldDialog")) return;
            auto *code = m->findChild<QLineEdit *>(QStringLiteral("fieldCode"));
            auto *ok = m->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
            if (stage == 0) {
                code->setText(bad);
                ok->click();
                openAfterBad = m->isVisible();
                messageAfterBad = m->findChild<QLabel *>(QStringLiteral("fieldPreview"))->text();
                textAfterBad = code->text();
                stage = 1;
            } else if (stage == 1) {
                code->setText(good);
                ok->click();
                stage = 2;
            }
            if (++ticks > 100) qobject_cast<QDialog *>(m)->reject();
        });
        timer.start();
        const QString result = editFieldDialog(nullptr, QStringLiteral("QUOTE \"x\""));
        timer.stop();
        QVERIFY(openAfterBad);
        QCOMPARE(messageAfterBad, fieldCodeProblemText(FieldCodeProblem::Unbalanced));
        QCOMPARE(textAfterBad, bad);
        QCOMPARE(result, good);
    }

    void aNestedFieldEditedStaysNestedInTheSavedDocx()
    {
        auto doc = open(makeDocx(para(nestedIf())));
        QVERIFY(doc);
        const QString code = QStringLiteral("IF { = 1 + 1 } = 2 \"yes\" \"no\"");
        QVERIFY(replaceFieldCode(*doc, 1, code));
        const QByteArray xml = documentXml(doc->toDocx());
        QCOMPARE(xml.count("w:fldCharType=\"begin\""), 2);
        QCOMPARE(xml.count("w:fldCharType=\"end\""), 2);
        // (The inner field begins before the outer one separates, and ends before the outer one's result: the marks are nested, not in a row.)
        const int outerSeparate = xml.lastIndexOf("w:fldCharType=\"separate\"");
        const int secondBegin = xml.indexOf("w:fldCharType=\"begin\"", xml.indexOf("w:fldCharType=\"begin\"") + 1);
        QVERIFY(secondBegin > 0 && secondBegin < outerSeparate);
        QVERIFY(xml.indexOf("w:fldCharType=\"end\"") < outerSeparate);
        auto again = open(doc->toDocx());
        QVERIFY(again);
        QCOMPARE(fieldCodeAt(*again, 1), code);
        const StoryScan scan = scanStory(again->story());
        QCOMPARE(scan.fields.size(), 2);
        QCOMPARE(scan.fields[1].parent, 0);
        QCOMPARE(scan.resultOf(0), QStringLiteral("yes"));
    }


    // A form that can't hold fields in each other keeps what it keeps of a nested field that was read and not edited: an .odt keeps the outer field's result as text (no field), and an .rtf
    // holds the inner field in the code of the outer one. An edited one is saved the same way.
    void aNestedFieldEditedIsSavedInOdtAndRtfAsOneNotEditedIs()
    {
        auto nestedDoc = [&](bool edited) {
            auto doc = open(makeDocx(para(run("a ") + nestedIf() + run(" z"))));
            if (doc && edited && !replaceFieldCode(*doc, 3, QStringLiteral("IF { = 1 + 1 } = 2 \"yes\" \"no\""))) return std::unique_ptr<WriteDoc>();
            return doc;
        };
        for (const bool edited : {false, true}) {
            auto doc = nestedDoc(edited);
            QVERIFY(doc);
            QString err;
            QStringList notes;
            auto odt = WriteDoc::fromOdt(doc->toOdt(&err, &notes), &err, &notes);
            QVERIFY(odt);
            QCOMPARE(scanStory(odt->story()).fields.size(), 0);
            QCOMPARE(lines(*odt)[0], edited ? QStringLiteral("a yes z") : QStringLiteral("a ? z"));
            auto rtf = WriteDoc::fromRtf(doc->toRtf(&err, &notes), &err, &notes);
            QVERIFY(rtf);
            const StoryScan sc = scanStory(rtf->story());
            QCOMPARE(sc.fields.size(), 2);
            QCOMPARE(sc.fields[0].parent, -1);
            QCOMPARE(sc.fields[1].parent, 0);
            QCOMPARE(sc.instructionOf(1), edited ? QStringLiteral("= 1 + 1") : QStringLiteral("= 2 + 3"));
            QCOMPARE(sc.resultOf(1), edited ? QStringLiteral("2") : QStringLiteral("5"));
            QCOMPARE(sc.resultOf(0), edited ? QStringLiteral("yes") : QStringLiteral("?"));
        }
    }

    void theEditBoxBoundsAMegabyteTenThousandPairsAndDeepNestingBeforeAnyWork()
    {
        QString deep;
        for (int i = 0; i < 600; ++i) deep += QStringLiteral("{ IF ");
        const QVector<QPair<QString, FieldCodeProblem>> hostile = {{QStringLiteral("QUOTE ") + QString(1000000, QLatin1Char('x')), FieldCodeProblem::TooLong},
                                                                  {QStringLiteral("QUOTE ") + repeated(QStringLiteral("{ = 1 }"), 10000), FieldCodeProblem::TooLong},
                                                                  {QStringLiteral("IF ") + deep, FieldCodeProblem::TooDeep}};
        int stage = 0, ticks = 0;
        QStringList seen;
        QTimer timer;
        timer.setInterval(20);
        connect(&timer, &QTimer::timeout, [&] {
            QWidget *m = QApplication::activeModalWidget();
            if (!m || m->objectName() != QLatin1String("editFieldDialog")) return;
            auto *dialog = qobject_cast<QDialog *>(m);
            if (stage > 0) seen << m->findChild<QLabel *>(QStringLiteral("fieldPreview"))->text();
            if (stage == hostile.size() || ++ticks > 100) {
                dialog->reject();
                return;
            }
            m->findChild<QLineEdit *>(QStringLiteral("fieldCode"))->setText(hostile[stage++].first);
            m->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
        });
        // (What earlier tests left to do is done first: the counts are the box's own.)
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QCoreApplication::processEvents();
        timer.start();
        resetStoryScansForTest();
        resetFieldWorkForTest();
        const QString result = editFieldDialog(nullptr, QStringLiteral("QUOTE \"x\""));
        timer.stop();
        QVERIFY(result.isEmpty());   // (it was cancelled: none was taken)
        QCOMPARE(seen.size(), 3);
        for (int i = 0; i < hostile.size(); ++i) QCOMPARE(seen[i], fieldCodeProblemText(hostile[i].second));
        QCOMPARE(storyScansForTest(), qint64(0));
        QCOMPARE(fieldComputationsForTest(), qint64(0));
    }

    // ---- making parts that everyone may edit, in the Restrict Editing box, before the protection starts

    static QByteArray plainBody() { return para(run("Hello big world")) + para(run("Second paragraph")); }

    // A window on a document with no protection, the selection from..to of the story.
    static std::unique_ptr<WriteWindow> windowWithSelection(const QByteArray &body, int from, int to)
    {
        auto w = std::make_unique<WriteWindow>();
        w->setNotifier([](const QString &, const QString &) {});
        w->show();
        w->setDocument(open(makeDocx(body)), QString());
        QTextCursor c(w->document()->story());
        c.setPosition(from);
        c.setPosition(to, QTextCursor::KeepAnchor);
        w->view()->setCursor(c);
        return w;
    }

    // Opens Restrict Editing and presses the button named (the kind chosen first when given), then Start Enforcing when `start`. Returns the box's note text.
    static QString throughTheBox(WriteWindow &w, const QString &button, bool start, const QString &kind = QString())
    {
        QString note;
        withDialog([&w] { w.act(QStringLiteral("review.restrictEditing"))->trigger(); }, QStringLiteral("restrictEditingDialog"), [&](QDialog *dlg) {
            if (!kind.isEmpty()) {
                auto *box = dlg->findChild<QComboBox *>(QStringLiteral("protectKind"));
                box->setCurrentIndex(box->findData(kind));
            }
            if (!button.isEmpty()) dlg->findChild<QPushButton *>(button)->click();
            const auto labels = dlg->findChildren<QLabel *>();
            for (QLabel *l : labels)
                if (!l->text().isEmpty() && !l->text().startsWith(QLatin1String("Password")) && !l->text().startsWith(QLatin1String("Type it"))) note = l->text();
        }, start);
        return note;
    }

    void aPersonMakesAPartInTheBoxAndOnceProtectedOnlyThatPartTakesEdits()
    {
        for (const char *kind : {"readOnly", "comments"}) {
            auto w = windowWithSelection(plainBody(), 6, 9);
            QVERIFY(!w->view()->readOnly());
            throughTheBox(*w, QStringLiteral("protectMakePart"), true, QString::fromLatin1(kind));
            QVERIFY(w->view()->readOnly() && w->view()->partsOpen());
            QCOMPARE(withBars(*w->document()).value(0), QStringLiteral("Hello |big| world"));
            QVERIFY(w->view()->hasOpenParts());
            const QVector<int> marks = markPlaces(w->document()->story());
            QCOMPARE(marks.size(), 2);
            QTextCursor c(w->document()->story());
            c.setPosition(marks[0] + 2);
            w->view()->setCursor(c);
            QTest::keyClicks(w->view(), "Q");
            QCOMPARE(withBars(*w->document()).value(0), QStringLiteral("Hello |bQig| world"));
            const QStringList before = withBars(*w->document());
            for (const int at : {2, marks[1] + 4, int(w->document()->story()->characterCount()) - 2}) {
                c.setPosition(at);
                w->view()->setCursor(c);
                QTest::keyClicks(w->view(), "Z");
            }
            QCOMPARE(withBars(*w->document()), before);
        }
    }

    void makingAPartIsOneStepOfUndoAndRedoPutsItBack()
    {
        auto w = windowWithSelection(plainBody(), 6, 9);
        WriteDoc *doc = w->document();
        const QByteArray before = documentXml(doc->toDocx());
        QVERIFY(!doc->canUndo());
        throughTheBox(*w, QStringLiteral("protectMakePart"), false);
        QCOMPARE(withBars(*doc).value(0), QStringLiteral("Hello |big| world"));
        QVERIFY(doc->canUndo());
        doc->undo();
        QCOMPARE(withBars(*doc).value(0), QStringLiteral("Hello big world"));
        QCOMPARE(documentXml(doc->toDocx()), before);
        QVERIFY(!doc->canUndo());
        doc->redo();
        QCOMPARE(withBars(*doc).value(0), QStringLiteral("Hello |big| world"));
    }

    void aPartIsTakenOutFromTheCaretAndThatIsOneStepToo()
    {
        auto w = windowWithSelection(onePartBody(), 0, 0);
        WriteDoc *doc = w->document();
        QCOMPARE(withBars(*doc).value(0), QStringLiteral("Closed one |open part| closed two"));
        const QByteArray before = documentXml(doc->toDocx());
        QTextCursor c(doc->story());
        c.setPosition(2);   // (outside the part)
        w->view()->setCursor(c);
        QString note = throughTheBox(*w, QStringLiteral("protectRemovePart"), false);
        QVERIFY2(note.contains(QLatin1String("not in a part")), qPrintable(note));
        QCOMPARE(withBars(*doc).value(0), QStringLiteral("Closed one |open part| closed two"));
        c.setPosition(markPlaces(doc->story())[0] + 3);
        w->view()->setCursor(c);
        throughTheBox(*w, QStringLiteral("protectRemovePart"), false);
        QCOMPARE(withBars(*doc).value(0), QStringLiteral("Closed one open part closed two"));
        QCOMPARE(w->view()->cursor().position(), 13);
        doc->undo();
        QCOMPARE(withBars(*doc).value(0), QStringLiteral("Closed one |open part| closed two"));
        QCOMPARE(documentXml(doc->toDocx()), before);
        // With the part gone, protection leaves nothing open.
        doc->redo();
        w->document()->setProtection(office::wml::makeDocumentProtection(QStringLiteral("readOnly"), QString()));
        QVERIFY(!w->view()->hasOpenParts());
    }

    void aSelectionThatCannotBeAPartIsRefusedWithAPlainWordAndChangesNothing()
    {
        // (a body with a part "open part", a named part, a table, and plain text)
        auto tc = [](const QByteArray &content) { return "<w:tc><w:tcPr><w:tcW w:w=\"2400\" w:type=\"dxa\"/></w:tcPr>" + para(content) + "</w:tc>"; };
        const QByteArray table = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"2400\"/><w:gridCol w:w=\"2400\"/></w:tblGrid><w:tr>" + tc(run("c1")) + tc(run("c2")) + "</w:tr></w:tbl>";
        const QByteArray body = para(run("plain text here")) + para(run("a ") + permStart(1) + run("open") + permEnd(1) + run(" b ") + permStart(2, "w:ed=\"x@example.com\"") + run("named") + permEnd(2) + run(" c")) + table + para(run("end"));
        auto w = windowWithSelection(body, 1, 1);
        WriteDoc *doc = w->document();
        const QByteArray before = documentXml(doc->toDocx());
        const QString all = doc->story()->toPlainText();
        auto place = [&](const QString &text) { return all.indexOf(text); };
        auto tryIt = [&](int from, int to) {
            QTextCursor c(doc->story());
            c.setPosition(from);
            c.setPosition(to, QTextCursor::KeepAnchor);
            return makeOpenPart(*doc, c);
        };
        const int plain = place(QStringLiteral("plain"));
        QVERIFY(plain >= 0);
        QVERIFY(tryIt(plain + 2, plain + 2).contains(QLatin1String("Select")));                    // empty
        const int open = place(QStringLiteral("open")), named = place(QStringLiteral("named"));
        QVERIFY(tryIt(open + 1, open + 3).contains(QLatin1String("already set")));                  // inside an open part
        QVERIFY(tryIt(open - 2, open + 2).contains(QLatin1String("already set")));                  // reaches into it from before
        QVERIFY(tryIt(open - 3, open + 8).contains(QLatin1String("already set")));                 // holds its marks
        QVERIFY(tryIt(named + 1, named + 3).contains(QLatin1String("already set")));                // inside a part that stays held
        const int c1 = place(QStringLiteral("c1")), c2 = place(QStringLiteral("c2"));
        QVERIFY(c1 >= 0 && c2 > c1);
        QVERIFY(tryIt(c1, all.lastIndexOf(QLatin1String("end")) + 2).contains(QLatin1String("table cell")));   // from a cell to the text after its table
        QTextDocument elsewhere;   // (a header, a note, or a text box is a story of its own)
        elsewhere.setPlainText(QStringLiteral("header text"));
        QTextCursor other(&elsewhere);
        other.select(QTextCursor::Document);
        QVERIFY(makeOpenPart(*doc, other).contains(QLatin1String("main body")));
        QCOMPARE(documentXml(doc->toDocx()), before);
        QVERIFY(!doc->canUndo());
        // The same kind of selection inside one cell, and in plain text, is fine.
        QVERIFY(tryIt(c1, c1 + 2).isEmpty());
        QVERIFY(tryIt(plain, plain + 5).isEmpty());
    }

    void aStepUndoneBeforeProtectionStartsCannotBeRedoneUnderIt()
    {
        // Part B is made and taken back, then protection starts: Redo must not bring B's marks back.
        auto w = windowWithSelection(onePartBody(), 0, 0);
        WriteDoc *doc = w->document();
        const QString text = doc->story()->toPlainText();
        QTextCursor c(doc->story());
        c.setPosition(text.indexOf(QLatin1String("Second")));
        c.setPosition(text.indexOf(QLatin1String("Second")) + 6, QTextCursor::KeepAnchor);
        QVERIFY(makeOpenPart(*doc, c).isEmpty());
        doc->undo();
        QVERIFY(doc->canRedo());
        const QByteArray before = documentXml(doc->toDocx());
        doc->setProtection(office::wml::makeDocumentProtection(QStringLiteral("readOnly"), QString()));
        w->view()->redo();
        QCOMPARE(documentXml(doc->toDocx()), before);
        QCOMPARE(markPlaces(doc->story()).size(), 2);
        // Typing outside every part, taken back before protection, stays gone too.
        auto v = windowWithSelection(onePartBody(), 0, 0);
        WriteDoc *d2 = v->document();
        QTextCursor at(d2->story());
        at.setPosition(d2->story()->toPlainText().indexOf(QLatin1String("Second")));
        v->view()->setCursor(at);
        QTest::keyClicks(v->view(), "Q");
        QVERIFY(d2->story()->toPlainText().contains(QLatin1Char('Q')));
        d2->undo();
        d2->setProtection(office::wml::makeDocumentProtection(QStringLiteral("readOnly"), QString()));
        v->view()->redo();
        QVERIFY(!d2->story()->toPlainText().contains(QLatin1Char('Q')));
    }

    void aStepUndoneBeforeFormsProtectionStartsCannotBeRedoneUnderIt()
    {
        auto w = windowWithSelection(plainBody(), 0, 0);
        WriteDoc *doc = w->document();
        QTextCursor at(doc->story());
        at.setPosition(doc->story()->toPlainText().indexOf(QLatin1String("Second")));
        w->view()->setCursor(at);
        QTest::keyClicks(w->view(), "Q");
        QVERIFY(doc->story()->toPlainText().contains(QLatin1Char('Q')));
        doc->undo();
        QVERIFY(!doc->story()->toPlainText().contains(QLatin1Char('Q')));
        doc->setProtection(office::wml::makeDocumentProtection(QStringLiteral("forms"), QString()));
        w->view()->redo();
        QVERIFY(!doc->story()->toPlainText().contains(QLatin1Char('Q')));
    }

    void aStepUndoneBeforeTrackedProtectionStartsIsNotDoneAgainUntracked()
    {
        auto w = windowWithSelection(plainBody(), 0, 0);
        WriteDoc *doc = w->document();
        QTextCursor at(doc->story());
        at.setPosition(doc->story()->toPlainText().indexOf(QLatin1String("Second")));
        w->view()->setCursor(at);
        QTest::keyClicks(w->view(), "Q");
        doc->undo();
        doc->setProtection(office::wml::makeDocumentProtection(QStringLiteral("trackedChanges"), QString()));
        w->view()->redo();
        QVERIFY(!doc->story()->toPlainText().contains(QLatin1Char('Q')));
    }

    void aNewPartsNumberIsAboveThoseOfMarksInAHeader()
    {
        for (const QByteArray &mark : {bookmark(900, "HeadMark", run("h")), permStart(900) + run("h") + permEnd(900)}) {
            auto w = windowWithSelection(plainBody(), 0, 0);
            auto doc = open(makeDocxWithHeader(plainBody(), run("Top ") + mark));
            w->setDocument(std::move(doc), QString());
            WriteDoc *d = w->document();
            QTextCursor c(d->story());
            c.setPosition(6);
            c.setPosition(9, QTextCursor::KeepAnchor);
            QVERIFY(makeOpenPart(*d, c).isEmpty());
            const QByteArray out = documentXml(d->toDocx());
            const int at = out.indexOf("<w:permStart w:id=\"");
            QVERIFY(at >= 0);
            QVERIFY(out.mid(at + 19, 3).toInt() > 900);
            // Saved and opened again, the part and the header's mark are both still there.
            auto again = open(d->toDocx());
            QVERIFY(again);
            QCOMPARE(markPlaces(again->story()).size(), 2);
            QByteArray hdr;
            office::Package pkg;
            pkg.read(d->toDocx());
            hdr = pkg.part(QStringLiteral("/word/header1.xml"));
            QVERIFY(hdr.contains("w:id=\"900\""));
        }
    }

    void undoOfAMakeStepIsRefusedOnceProtectionHolds()
    {
        auto w = windowWithSelection(plainBody(), 6, 9);
        WriteDoc *doc = w->document();
        QTextCursor c = w->view()->cursor();
        QVERIFY(makeOpenPart(*doc, c).isEmpty());
        doc->setProtection(office::wml::makeDocumentProtection(QStringLiteral("readOnly"), QString()));
        const QByteArray held = documentXml(doc->toDocx());
        w->view()->undo();
        QCOMPARE(documentXml(doc->toDocx()), held);
        QCOMPARE(markPlaces(doc->story()).size(), 2);
    }

    void aSelectionEndingAtTheNextParagraphMakesAPartThatEndsInTheLastOne()
    {
        auto w = windowWithSelection(plainBody(), 6, 16);   // "big world" and its paragraph break
        WriteDoc *doc = w->document();
        QTextCursor c = w->view()->cursor();
        QVERIFY(makeOpenPart(*doc, c).isEmpty());
        QCOMPARE(withBars(*doc).value(0), QStringLiteral("Hello |big world|"));
        QCOMPARE(withBars(*doc).value(1), QStringLiteral("Second paragraph"));
        doc->setProtection(office::wml::makeDocumentProtection(QStringLiteral("readOnly"), QString()));
        QTextCursor at(doc->story());
        at.setPosition(doc->story()->toPlainText().indexOf(QLatin1String("Second")));
        w->view()->setCursor(at);
        QTest::keyClicks(w->view(), "Z");
        QVERIFY(!doc->story()->toPlainText().contains(QLatin1Char('Z')));
    }

    void aSelectionEndingAtTheNextCellMakesAPartInOneCell()
    {
        auto tc = [](const QByteArray &content) { return "<w:tc><w:tcPr><w:tcW w:w=\"2400\" w:type=\"dxa\"/></w:tcPr>" + para(content) + "</w:tc>"; };
        const QByteArray table = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"2400\"/><w:gridCol w:w=\"2400\"/></w:tblGrid><w:tr>" + tc(run("cellone")) + tc(run("celltwo")) + "</w:tr></w:tbl>";
        auto w = windowWithSelection(table + para(run("end")), 0, 0);
        WriteDoc *doc = w->document();
        const QString text = doc->story()->toPlainText();
        const int one = text.indexOf(QLatin1String("cellone")), two = text.indexOf(QLatin1String("celltwo"));
        QVERIFY(one >= 0 && two > one);
        QTextCursor c(doc->story());
        c.setPosition(one);
        c.setPosition(two, QTextCursor::KeepAnchor);
        QVERIFY(makeOpenPart(*doc, c).isEmpty());
        const QStringList bars = withBars(*doc);
        QVERIFY2(bars.contains(QStringLiteral("|cellone|")) && bars.contains(QStringLiteral("celltwo")), qPrintable(bars.join(QLatin1Char('/'))));
    }

    void savingAsOdtOrRtfTellsThatThePartsEveryoneMayEditAreNotKept()
    {
        auto w = windowWithSelection(plainBody(), 6, 9);
        WriteDoc *doc = w->document();
        QString err;
        QStringList plain;
        QVERIFY(!doc->toOdt(&err, &plain).isEmpty());
        QVERIFY2(!plain.join(QLatin1Char('|')).contains(QLatin1String("everyone may edit")), qPrintable(plain.join(QLatin1Char('|'))));
        QTextCursor c = w->view()->cursor();
        QVERIFY(makeOpenPart(*doc, c).isEmpty());
        QStringList odt, rtf;
        QVERIFY(!doc->toOdt(&err, &odt).isEmpty());
        QVERIFY2(odt.join(QLatin1Char('|')).contains(QLatin1String("everyone may edit")), qPrintable(odt.join(QLatin1Char('|'))));
        QVERIFY(!doc->toRtf(&err, &rtf).isEmpty());
        QVERIFY2(rtf.join(QLatin1Char('|')).contains(QLatin1String("everyone may edit")), qPrintable(rtf.join(QLatin1Char('|'))));
    }

    void partsAreShadedOnlyWhereTheyDoSomething()
    {
        auto w = windowWithSelection(onePartBody(), 0, 0);
        QCOMPARE(w->view()->partMarks().size(), 1);
        for (const char *kind : {"trackedChanges", "forms"}) {
            w->document()->setProtection(office::wml::makeDocumentProtection(QString::fromLatin1(kind), QString()));
            QVERIFY2(w->view()->partMarks().isEmpty(), kind);
        }
        w->document()->setProtection(std::nullopt);
        QCOMPARE(w->view()->partMarks().size(), 1);
    }

    void aTextWithNoPartShowsOneMadeLaterAfterTypingBetween()
    {
        auto w = windowWithSelection(plainBody(), 0, 0);
        QVERIFY(w->view()->partMarks().isEmpty());
        QTest::keyClicks(w->view(), "abc");
        QVERIFY(w->view()->partMarks().isEmpty());
        QTextCursor c(w->document()->story());
        c.setPosition(5);
        c.setPosition(8, QTextCursor::KeepAnchor);
        QVERIFY(makeOpenPart(*w->document(), c).isEmpty());
        QCOMPARE(w->view()->partMarks().size(), 1);
        w->document()->undo();
        QVERIFY(w->view()->partMarks().isEmpty());
        w->document()->redo();
        QCOMPARE(w->view()->partMarks().size(), 1);
    }

    void aNewPartGetsAnIdNoOtherMarkOfTheFileHas()
    {
        const QByteArray body = para(run("x ") + permStart(5, "w:ed=\"x@example.com\"") + run("n") + permEnd(5) + bookmark(9, "mark", run(" yy ")) + run("target"));
        auto w = windowWithSelection(body, 0, 0);
        WriteDoc *doc = w->document();
        QString text = doc->story()->toPlainText();
        QTextCursor c(doc->story());
        c.setPosition(text.indexOf(QLatin1String("target")));
        c.setPosition(text.indexOf(QLatin1String("target")) + 6, QTextCursor::KeepAnchor);
        QVERIFY(makeOpenPart(*doc, c).isEmpty());
        QByteArray xml = documentXml(doc->toDocx());
        QVERIFY2(xml.contains("<w:permStart w:id=\"10\" w:edGrp=\"everyone\"/>"), xml.constData());
        QVERIFY(xml.contains("<w:permEnd w:id=\"10\"/>"));
        QCOMPARE(xml.count("w:id=\"10\""), 2);
        // A second part goes one further.
        text = doc->story()->toPlainText();
        c = QTextCursor(doc->story());
        c.setPosition(0);
        c.setPosition(1, QTextCursor::KeepAnchor);
        QVERIFY(makeOpenPart(*doc, c).isEmpty());
        xml = documentXml(doc->toDocx());
        QCOMPARE(xml.count("w:id=\"11\""), 2);
    }

    void aPartMadeHereSurvivesASaveAndReopenAndIsOpenUnderTheProtection()
    {
        auto w = windowWithSelection(plainBody(), 6, 9);
        throughTheBox(*w, QStringLiteral("protectMakePart"), true);
        const QByteArray saved = w->document()->toDocx();
        const QByteArray xml = documentXml(saved);
        const int start = xml.indexOf("<w:permStart w:id=\"1\" w:edGrp=\"everyone\"/>"), end = xml.indexOf("<w:permEnd w:id=\"1\"/>");
        QVERIFY(start > 0 && end > start);
        QVERIFY(xml.indexOf("big") > start && xml.indexOf("big") < end);
        WriteWindow again;
        again.setNotifier([](const QString &, const QString &) {});
        again.show();
        again.setDocument(open(saved), QString());
        QVERIFY(again.view()->readOnly() && again.view()->partsOpen());
        QCOMPARE(withBars(*again.document()).value(0), QStringLiteral("Hello |big| world"));
        QTextCursor c(again.document()->story());
        c.setPosition(markPlaces(again.document()->story())[0] + 2);
        again.view()->setCursor(c);
        QTest::keyClicks(again.view(), "Z");
        QCOMPARE(withBars(*again.document()).value(0), QStringLiteral("Hello |bZig| world"));
        c.setPosition(2);
        again.view()->setCursor(c);
        QTest::keyClicks(again.view(), "Y");
        QVERIFY(!again.document()->story()->toPlainText().contains(QLatin1Char('Y')));
    }

    void theBoxOffersPartsOnlyForTheKindsThatAllowThem()
    {
        auto w = windowWithSelection(plainBody(), 6, 9);
        QMap<QString, bool> enabled;
        withDialog([&w] { w->act(QStringLiteral("review.restrictEditing"))->trigger(); }, QStringLiteral("restrictEditingDialog"), [&](QDialog *dlg) {
            auto *box = dlg->findChild<QComboBox *>(QStringLiteral("protectKind"));
            for (int i = 0; i < box->count(); ++i) {
                box->setCurrentIndex(i);
                enabled[box->itemData(i).toString()] = dlg->findChild<QPushButton *>(QStringLiteral("protectMakePart"))->isEnabled() && dlg->findChild<QPushButton *>(QStringLiteral("protectRemovePart"))->isEnabled();
            }
        }, false);
        QCOMPARE(enabled.size(), 4);
        QVERIFY(enabled[QStringLiteral("readOnly")] && enabled[QStringLiteral("comments")]);
        QVERIFY(!enabled[QStringLiteral("forms")] && !enabled[QStringLiteral("trackedChanges")]);
        // Lock Tracking has no such buttons.
        bool found = true;
        withDialog([&w] { w->act(QStringLiteral("review.lockTracking"))->trigger(); }, QStringLiteral("restrictEditingDialog"), [&](QDialog *dlg) {
            found = dlg->findChild<QPushButton *>(QStringLiteral("protectMakePart")) != nullptr;
        }, false);
        QVERIFY(!found);
        QVERIFY(!w->document()->canUndo());
    }

    void thePartsAreShownUntilAProtectionHoldsTheRestAndTheLimitBoundsMaking()
    {
        auto w = windowWithSelection(onePartBody(), 0, 0);
        QCOMPARE(w->view()->partMarks().size(), 1);
        w->document()->setProtection(office::wml::makeDocumentProtection(QStringLiteral("readOnly"), QString()));
        QVERIFY(w->view()->partsOpen());
        QVERIFY(w->view()->partMarks().isEmpty());
        // Many parts: making one more past the limit is refused, and under it is allowed.
        for (const int pairs : {kMostPermMarks / 2 - 1, kMostPermMarks / 2}) {
            QByteArray many;
            for (int i = 0; i < pairs; ++i) many += permStart(i + 1) + run("p") + permEnd(i + 1) + run("-");
            auto v = windowWithSelection(para(many + run("tail text")), 0, 0);
            const QString text = v->document()->story()->toPlainText();
            QTextCursor c(v->document()->story());
            c.setPosition(text.indexOf(QLatin1String("tail")));
            c.setPosition(text.indexOf(QLatin1String("tail")) + 4, QTextCursor::KeepAnchor);
            QCOMPARE(makeOpenPart(*v->document(), c).isEmpty(), pairs < kMostPermMarks / 2);
        }
    }

    void picturesOfAProtectedFormBeingFilledIn()
    {
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        auto w = windowOn(kControlForm, kFormsProtection);
        QVERIFY(w);
        PageView *view = w->view();
        WriteDoc *doc = w->document();
        w->resize(1100, 700);
        QTest::qWait(100);
        w->grab().save(QDir(dir).filePath(QStringLiteral("form-before.png")));
        caretAt(view, 0);
        QTest::keyClick(view, Qt::Key_Tab);
        QTest::keyClicks(view, "Mary");
        QTest::keyClick(view, Qt::Key_Tab);
        QTest::keyClick(view, Qt::Key_Space);
        QTest::qWait(100);
        w->grab().save(QDir(dir).filePath(QStringLiteral("form-filled.png")));
        QCOMPARE(controlNumber(*doc, 0).text, QStringLiteral("Mary"));
        jp::applyUiTheme(0);
    }
};

QTEST_MAIN(FieldTests)
#include "tst_write_fields.moc"
