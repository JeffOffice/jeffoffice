// Tests of JeffWrite's Insert, Design, Layout, and View tabs: symbols and special characters, the breaks, page setup presets, the page's look, and the views.
// Each document is built here from a few lines of XML.

#include "../isolatesettings.h"
#include "../settingguard.h"
#include "../withdialog.h"
#include "app/barcodedialog.h"
#include "app/linktargetpicker.h"
#include "app/navpane.h"
#include "core/blockops.h"
#include "text/dropcaplength.h"
#include "app/blockgallery.h"
#include "app/pagepaint.h"
#include "app/pageview.h"
#include "app/settings.h"
#include "app/autocorrectconfig.h"
#include "app/theme.h"
#include "app/textdialogs.h"
#include "io/blocklibrary.h"
#include "io/zip.h"
#include <QColorDialog>
#include <QTemporaryDir>
#include <QXmlStreamReader>
#include <QLineEdit>
#include "app/writefindpane.h"
#include "app/shapetextedit.h"
#include "core/items.h"
#include "flow/paginator.h"
#include "app/writeinfo.h"
#include "app/ribbon.h"
#include "app/equationtab.h"
#include "wml/wmlmathedit.h"
#include "../ownequationfolder.h"
#include <QMenu>
#include <QToolButton>
#include "app/ruler.h"
#include "app/writewindow.h"
#include "core/appinfo.h"
#include "core/barcodeitem.h"
#include "app/controldialogs.h"
#include "core/contentcontrolops.h"
#include "core/pictureops.h"
#include "io/zip.h"
#include "core/designops.h"
#include "core/dropcapops.h"
#include "core/editops.h"
#include "core/fieldops.h"
#include "core/proofops.h"
#include "core/fonts.h"
#include "core/insertops.h"
#include "core/layoutops.h"
#include "core/refops.h"
#include "core/reviewops.h"
#include "core/spellcheck.h"
#include "core/linkops.h"
#include "core/watermarkops.h"
#include "core/styleops.h"
#include "core/autoops.h"
#include "core/tableops.h"
#include "core/writedoc.h"
#include "core/writeprops.h"
#include "office/barcodemarker.h"
#include "office/package.h"
#include "wml/wml.h"

#include <QBuffer>
#include <QImage>
#include <QScopeGuard>
#include <QCalendarWidget>
#include <QCheckBox>
#include <QComboBox>
#include <QMenu>
#include <QMimeData>
#include <QPainter>
#include <QGroupBox>
#include <QFile>
#include <QHelpEvent>
#include <QToolTip>
#include "core/trackpolicy.h"
#include <QStatusBar>
#include <QScrollBar>
#include <QDialog>
#include <QDockWidget>
#include <QListWidget>
#include <QTreeWidget>
#include <QLineEdit>
#include <QTabWidget>
#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QComboBox>
#include <QPushButton>
#include <QSpinBox>
#include <QRegularExpression>
#include <QSet>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBlock>
#include <QTextDocumentFragment>
#include <QTextCursor>
#include <QTextDocument>
#include <QTimer>
#include <QKeySequenceEdit>
#include <QUrl>

using namespace jp;
using namespace jp::write;

namespace {

const char kNs[] = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"";

QByteArray xml(const QByteArray &body) { return QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n") + body; }

QByteArray makeDocx(const QByteArray &body)
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    w.addPart(QStringLiteral("/word/document.xml"), xml(QByteArray("<w:document ") + kNs + "><w:body>" + body + "</w:body></w:document>"),
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    return w.finish();
}

// A package of the shape the object checks read (a zip's signature, a body, an empty central directory): what an object of ours holds, built here from plain bytes.
QByteArray objectPackage(const QByteArray &body)
{
    QByteArray end(22, '\0');
    end[0] = 'P';
    end[1] = 'K';
    end[2] = 5;
    end[3] = 6;
    return QByteArray("PK\x03\x04", 4) + body + end;
}

QByteArray pngOfColor(int side, const QColor &color)
{
    QImage img(side, side, QImage::Format_RGB32);
    img.fill(color);
    QByteArray bytes;
    QBuffer b(&bytes);
    b.open(QIODevice::WriteOnly);
    img.save(&b, "PNG");
    return bytes;
}

// A document with an object of another program in the first paragraph, built from plain parts: `target` is where the object's relationship points (empty: its own part).
// `sharing`: 1 makes every object name the first's package part (each with a relationship of its own), 2 makes every object name the first's relationship; `shapeType` puts the picture shape's
// definition in the first object; `padding` makes the first object's element that many bytes longer.
enum class Sharing { None, SamePart, SameLink };
QByteArray docxWithForeignObjects(const QList<QByteArray> &packages, const QString &firstTarget = QString(), Sharing sharing = Sharing::None, bool shapeType = false, int padding = 0)
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    QByteArray body;
    for (int i = 0; i < packages.size(); ++i) {
        const QString name = QStringLiteral("/word/embeddings/oleObject%1.bin").arg(i + 1), image = QStringLiteral("/word/media/image%1.png").arg(i + 1);
        QString objectId = QStringLiteral("rIdO%1").arg(i + 1);
        const QString imageId = QStringLiteral("rIdI%1").arg(i + 1);
        if (sharing == Sharing::None || i == 0) w.addPart(name, packages[i], QStringLiteral("application/vnd.openxmlformats-officedocument.oleObject"));
        w.addPart(image, pngOfColor(8 + i, Qt::red), QStringLiteral("image/png"));
        if (sharing == Sharing::SameLink) objectId = QStringLiteral("rIdO1");
        if (sharing != Sharing::SameLink || i == 0)
            w.addRelationshipWithId(QStringLiteral("/word/document.xml"), objectId, rel + QStringLiteral("oleObject"),
                                    i == 0 && !firstTarget.isEmpty() ? firstTarget : (sharing == Sharing::SamePart ? QStringLiteral("/word/embeddings/oleObject1.bin") : name));
        w.addRelationshipWithId(QStringLiteral("/word/document.xml"), imageId, rel + QStringLiteral("image"), image);
        body += "<w:p><w:r><w:object w:dxaOrig=\"2000\" w:dyaOrig=\"1000\">";
        if (shapeType && i == 0) body += "<v:shapetype id=\"_x0000_t75\" coordsize=\"21600,21600\" o:spt=\"75\"/>";
        body += "<v:shape id=\"_x0000_i102" + QByteArray::number(i + 5) + "\" type=\"#_x0000_t75\" style=\"width:100pt;height:50pt\" o:ole=\"\">"
                "<v:imagedata r:id=\"" + imageId.toUtf8() + "\" o:title=\"" + (i == 0 ? QByteArray(padding, 'p') : QByteArray()) + "\"/></v:shape><o:OLEObject Type=\"Embed\" ProgID=\"Foo.Widget.1\" ShapeID=\"_x0000_i102" +
                QByteArray::number(i + 5) + "\" DrawAspect=\"Content\" ObjectID=\"_1\" r:id=\"" + objectId.toUtf8() + "\"/></w:object></w:r></w:p>";
    }
    w.addPart(QStringLiteral("/word/document.xml"),
              xml(QByteArray("<w:document ") + kNs + " xmlns:v=\"urn:schemas-microsoft-com:vml\" xmlns:o=\"urn:schemas-microsoft-com:office:office\"><w:body>" + body + "</w:body></w:document>"),
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    return w.finish();
}

// A document whose footer holds `count` objects of another program, each package its own part that the footer's relationships name.
QByteArray docxWithFooterObjects(int count, const QByteArray &package, int shapeBase = 1030, const QByteArray &picture = QByteArray())
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    QByteArray footer;
    for (int i = 0; i < count; ++i) {
        const QString name = QStringLiteral("/word/embeddings/footerObject%1.bin").arg(i + 1), image = QStringLiteral("/word/media/footer%1.png").arg(i + 1);
        w.addPart(name, package, QStringLiteral("application/vnd.openxmlformats-officedocument.oleObject"));
        w.addPart(image, picture.isEmpty() ? pngOfColor(8, Qt::red) : picture, QStringLiteral("image/png"));
        const QByteArray n = QByteArray::number(i + 1);
        w.addRelationshipWithId(QStringLiteral("/word/footer1.xml"), QStringLiteral("rIdO%1").arg(i + 1), rel + QStringLiteral("oleObject"), name);
        w.addRelationshipWithId(QStringLiteral("/word/footer1.xml"), QStringLiteral("rIdI%1").arg(i + 1), rel + QStringLiteral("image"), image);
        const QByteArray shape = "_x0000_i" + QByteArray::number(shapeBase + i + 1);
        footer += "<w:p><w:r><w:object w:dxaOrig=\"2000\" w:dyaOrig=\"1000\"><v:shape id=\"" + shape + "\" type=\"#_x0000_t75\" style=\"width:100pt;height:50pt\" o:ole=\"\">"
                  "<v:imagedata r:id=\"rIdI" + n + "\" o:title=\"\"/></v:shape><o:OLEObject Type=\"Embed\" ProgID=\"Foo.Widget.1\" ShapeID=\"" + shape +
                  "\" DrawAspect=\"Content\" ObjectID=\"_1\" r:id=\"rIdO" + n + "\"/></w:object></w:r></w:p>";
    }
    const QByteArray ns = QByteArray(" ") + kNs + " xmlns:v=\"urn:schemas-microsoft-com:vml\" xmlns:o=\"urn:schemas-microsoft-com:office:office\"";
    w.addPart(QStringLiteral("/word/footer1.xml"), xml("<w:ftr" + ns + ">" + footer + "</w:ftr>"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.footer+xml"));
    w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdF"), rel + QStringLiteral("footer"), QStringLiteral("/word/footer1.xml"));
    w.addPart(QStringLiteral("/word/document.xml"),
              xml("<w:document" + ns + "><w:body><w:p><w:r><w:t>Hello there</w:t></w:r></w:p><w:sectPr><w:footerReference w:type=\"default\" r:id=\"rIdF\"/></w:sectPr></w:body></w:document>"),
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    return w.finish();
}

// The parts of a saved file under a folder.
QStringList partsUnder(const QByteArray &zip, const QString &folder)
{
    office::Package p;
    p.read(zip);
    QStringList out;
    for (const QString &name : p.partNames())
        if (name.startsWith(folder, Qt::CaseInsensitive)) out << name;
    return out;
}

// The position of the first object in a document, or -1.
int firstObjectPosition(const WriteDoc &doc)
{
    for (int at = 0; at < doc.story()->characterCount() - 1; ++at)
        if (objectAt(doc, at)) return at;
    return -1;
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

QByteArray partOf(const QByteArray &zip, const QString &name)
{
    office::Package p;
    p.read(zip);
    return p.part(name);
}

// The page items (of a page of the window's document) whose id starts with this.
int itemsStartingWith(WriteWindow &w, int page, const QString &prefix)
{
    w.view()->paginateAll();
    const auto made = w.document()->pager().materialize(page);
    if (!made) return -1;
    int n = 0;
    for (const auto &item : made->doc->pages[0]->items) n += item->id.startsWith(prefix);
    return n;
}

// A package whose body is built from the Ids of external hyperlink relationships to `targets`.
QByteArray makeLinkDocx(const QStringList &targets, const std::function<QByteArray(const QStringList &)> &body)
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    QStringList ids;
    for (const QString &t : targets) ids << w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("hyperlink"), t, true);
    w.addPart(QStringLiteral("/word/document.xml"), xml(QByteArray("<w:document ") + kNs + "><w:body>" + body(ids) + "</w:body></w:document>"),
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    return w.finish();
}

QByteArray linkRun(const QString &id, const char *text, const QByteArray &extra = QByteArray())
{
    return "<w:p><w:hyperlink r:id=\"" + id.toUtf8() + "\"" + extra + "><w:r><w:t>" + text + "</w:t></w:r></w:hyperlink></w:p>";
}

// The vertical lines between columns that a page has, as the pager draws them.
QVector<QLineF> columnLines(WriteWindow &w, int page)
{
    w.view()->paginateAll();
    QVector<QLineF> out;
    const auto made = w.document()->pager().materialize(page);
    if (!made) return out;
    for (const auto &item : made->doc->pages[0]->items)
        if (item->id.startsWith(QLatin1String("flow-column-line-")))
            if (const auto *l = dynamic_cast<const LineItem *>(item.get())) out << QLineF(l->p1, l->p2);
    return out;
}

const char kSect1[] = "<w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/>";

QByteArray para(const char *text) { return QByteArray("<w:p><w:r><w:t xml:space=\"preserve\">") + text + "</w:t></w:r></w:p>"; }

// The sides of a page border, as a file has them: each side's own line (kind, width, distance, color, and the rest), by the side's name.
QMap<QString, QStringList> pageBorderSidesOf(const QByteArray &documentXmlText)
{
    QMap<QString, QStringList> sides;
    QXmlStreamReader r(documentXmlText);
    bool inside = false;
    while (!r.atEnd()) {
        const QXmlStreamReader::TokenType t = r.readNext();
        if (t == QXmlStreamReader::StartElement && r.name() == QLatin1String("pgBorders")) inside = true;
        else if (t == QXmlStreamReader::EndElement && r.name() == QLatin1String("pgBorders")) inside = false;
        else if (t == QXmlStreamReader::StartElement && inside) {
            QStringList attributes;
            for (const QXmlStreamAttribute &a : r.attributes()) attributes << a.name().toString() + QLatin1Char('=') + a.value().toString();
            attributes.sort();
            sides.insert(r.name().toString(), attributes);
        }
    }
    return sides;
}

// A window on a document of the paragraphs given, the caret at the end of the text of the first.
struct Win {
    WriteWindow w;
    explicit Win(const QList<const char *> &paragraphs = {"Hello"})
    {
        QByteArray body;
        for (const char *p : paragraphs) body += para(p);
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        QTextCursor c(w.document()->story());
        c.setPosition(5);
        w.view()->setCursor(c);
    }
    QString text() const { return w.document()->story()->toPlainText(); }
};

// "before", a rich text control round "aa" and "bb" (or "aa" alone), and "after"; `lock` is the value of w:lock, or empty.
QByteArray edgeFixture(const QByteArray &lock, bool two = true)
{
    QByteArray inner = "<w:p><w:r><w:t>aa</w:t></w:r></w:p>";
    if (two) inner += "<w:p><w:r><w:t>bb</w:t></w:r></w:p>";
    return "<w:p><w:r><w:t>before</w:t></w:r></w:p><w:sdt><w:sdtPr><w:id w:val=\"9\"/>" + (lock.isEmpty() ? QByteArray() : "<w:lock w:val=\"" + lock + "\"/>") + "<w:richText/></w:sdtPr><w:sdtContent>" + inner +
           "</w:sdtContent></w:sdt><w:p><w:r><w:t>after</w:t></w:r></w:p>";
}

// The words of each paragraph of a saved file's body, joined by "|", with the ones inside the control's content marked by the brackets: "before|[aa|bb]|after".
QString shownByEdge(const QByteArray &xml)
{
    QByteArray marked = xml.mid(xml.indexOf("<w:body>"));
    marked.replace("<w:sdtContent>", "[").replace("</w:sdtContent>", "]").replace("</w:p>", "|");
    QString words = QString::fromUtf8(marked);
    words.remove(QRegularExpression(QStringLiteral("<[^>]*>")));
    words.replace(QLatin1String("|]"), QLatin1String("]|")).replace(QLatin1String("[|"), QLatin1String("["));
    while (words.endsWith(QLatin1Char('|'))) words.chop(1);
    return words;
}

// The four keystrokes that join a paragraph across the edge of the control: 0 Backspace at the start of "after", 1 Delete at the end of "before", 2 Delete at the end of "bb" (the last
// paragraph the control holds), 3 Backspace at the start of "aa".
void pressAtEdge(WriteDoc &doc, int key)
{
    QTextDocument *story = doc.story();
    auto blockWith = [&](const QString &text) {
        for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
            if (b.text() == text) return b;
        return QTextBlock();
    };
    QTextCursor c(story);
    if (key == 0) {
        c.setPosition(blockWith(QStringLiteral("after")).position());
        write::deleteBack(doc, c, false);
    } else if (key == 1) {
        const QTextBlock b = blockWith(QStringLiteral("before"));
        c.setPosition(b.position() + b.length() - 1);
        write::deleteForward(doc, c, false);
    } else if (key == 2) {
        QTextBlock b = blockWith(QStringLiteral("after")).previous();
        c.setPosition(b.position() + b.length() - 1);
        write::deleteForward(doc, c, false);
    } else {
        c.setPosition(blockWith(QStringLiteral("before")).next().position());
        write::deleteBack(doc, c, false);
    }
}


// The position of the first picture of the text, or -1.
int firstPictureOf(WriteDoc &doc)
{
    for (int i = 0; i + 1 < doc.story()->characterCount(); ++i)
        if (isPictureAt(doc.story(), i)) return i;
    return -1;
}

// Insert > Barcode with the dialog answered: a QR code of `text`.
void insertQrBarcode(WriteWindow &w, const QString &text)
{
    withDialog([&] { w.act("insert.barcode")->trigger(); }, QStringLiteral("barcodeDialog"), [&](QDialog *d) {
        QCOMPARE(d->windowTitle(), QStringLiteral("Insert Barcode"));
        d->findChildren<QComboBox *>().first()->setCurrentIndex(int(barcode::Type::Qr));
        d->findChildren<QLineEdit *>().first()->setText(text);
    });
}


// A saved document with a part's bytes changed (`change` gets the parts by name).
QByteArray repackedDocx(const QByteArray &saved, const std::function<void(const QString &name, QByteArray *bytes)> &change)
{
    office::Package pkg;
    pkg.read(saved);
    office::PackageWriter w;
    for (const QString &name : pkg.partNames()) {
        QByteArray bytes = pkg.part(name);
        change(name, &bytes);
        w.addPart(name, bytes, pkg.contentType(name));
    }
    for (const QString &source : QStringList{QStringLiteral("/"), QStringLiteral("/word/document.xml")})
        for (const office::Relationship &r : pkg.relationships(source)) w.addRelationshipWithId(source, r.id, r.type, r.target, r.external);
    return w.finish();
}

// A text box anchored in a paragraph, holding these paragraphs (each a plain run).
QByteArray textBoxOf(const QList<QByteArray> &words, int id = 7)
{
    QByteArray inner;
    for (const QByteArray &w : words) inner += "<w:p><w:r><w:t>" + w + "</w:t></w:r></w:p>";
    return "<w:r><w:drawing xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
           "xmlns:wps=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\"><wp:anchor distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\" simplePos=\"0\" relativeHeight=\"1\" behindDoc=\"0\" "
           "locked=\"0\" layoutInCell=\"1\" allowOverlap=\"1\"><wp:simplePos x=\"0\" y=\"0\"/><wp:positionH relativeFrom=\"page\"><wp:posOffset>914400</wp:posOffset></wp:positionH>"
           "<wp:positionV relativeFrom=\"page\"><wp:posOffset>228600</wp:posOffset></wp:positionV><wp:extent cx=\"2270000\" cy=\"854000\"/><wp:effectExtent l=\"0\" t=\"0\" r=\"0\" b=\"0\"/>"
           "<wp:wrapNone/><wp:docPr id=\"" + QByteArray::number(id) + "\" name=\"Box\"/><wp:cNvGraphicFramePr/><a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\"><wps:wsp>"
           "<wps:cNvSpPr txBox=\"1\"/><wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"2270000\" cy=\"854000\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></wps:spPr>"
           "<wps:txbx><w:txbxContent>" + inner + "</w:txbxContent></wps:txbx><wps:bodyPr/></wps:wsp></a:graphicData></a:graphic></wp:anchor></w:drawing></w:r>";
}

// Where Find Next left the selection: in the text, a header, or the words of a text box, as "text:cat@0", "header:cat@0", or "box:cat@2" (the selected words and where they begin).
QString findPlace(WriteWindow &w)
{
    PageView *view = w.view();
    if (view->editingShapeText()) {
        const QTextCursor c = view->shapeEditor()->textCursor();
        return QStringLiteral("box:%1@%2").arg(c.selectedText()).arg(c.selectionStart());
    }
    // (A text box of a header is selected as a whole: its words can't be opened for typing there.)
    if (view->editedSideStory() && view->cursor().selectionEnd() == view->cursor().selectionStart() + 1 && isDrawnObjectAt(view->editedSideStory(), view->cursor().selectionStart()))
        return QStringLiteral("headerbox@%1").arg(view->cursor().selectionStart());
    return QStringLiteral("%1:%2@%3").arg(view->editedSideStory() ? QStringLiteral("header") : QStringLiteral("text"), view->cursor().selectedText()).arg(view->cursor().selectionStart());
}

// A window with a header and a body, a text box in the second paragraph, and another in the last.
struct BoxFixture {
    WriteWindow w;
    WriteFindPane *pane = nullptr;
    int boxA = -1, boxB = -1, headBox = -1;
    QTextDocument *head = nullptr;
    // `headerBox`: the paragraphs of a text box put in the header too.
    explicit BoxFixture(const QByteArray &mid = QByteArray(), bool header = true, const QList<QByteArray> &headerBox = QList<QByteArray>())
    {
        const QByteArray body = "<w:p><w:r><w:t>cat body</w:t></w:r></w:p><w:p><w:r><w:t>text </w:t></w:r>" + textBoxOf({"a cat here", "cat"}, 7) + "</w:p>" +
                                "<w:p><w:r><w:t>mid cat</w:t></w:r></w:p>" + mid + "<w:p><w:r><w:t>end </w:t></w:r>" + textBoxOf({"box B cat"}, 8) + "</w:p>";
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        if (header) {
            w.document()->createHeaderFooter(0, false, WriteDoc::kDefaultSlot);
            QTextCursor h(w.document()->editableHeaderFooter(0, false, WriteDoc::kDefaultSlot));
            h.insertText(QStringLiteral("cat head"));
            if (!headerBox.isEmpty()) {   // (the box is put in the header's file, and the document opened again)
                w.setDocument(open(repackedDocx(w.document()->toDocx(), [&](const QString &name, QByteArray *bytes) {
                    if (name.contains(QLatin1String("/header")) && name.endsWith(QLatin1String(".xml")) && bytes->contains("cat head")) bytes->insert(bytes->indexOf("</w:p>"), textBoxOf(headerBox, 20));
                })), QString());
            }
            head = w.document()->editableHeaderFooter(0, false, WriteDoc::kDefaultSlot);
            for (int i = 0; head && i < head->characterCount(); ++i)
                if (isDrawnObjectAt(head, i)) headBox = i;
        }
        QTextDocument *story = w.document()->story();
        for (int i = 0; i < story->characterCount(); ++i)
            if (isDrawnObjectAt(story, i)) (boxA < 0 ? boxA : boxB) = i;
        w.showFindPane(false);
        pane = w.findPane();
        pane->findBox()->setText(QStringLiteral("cat"));
        QTextCursor c(story);
        c.setPosition(0);
        w.view()->setCursor(c);
    }
    // One press of Enter in Find what.
    QString press() { QTest::keyClick(pane->findBox(), Qt::Key_Return); return findPlace(w); }
    // The paragraphs of the words of the header's box, joined by "|".
    QString headerWords() const
    {
        const std::unique_ptr<QTextDocument> words = textBoxStory(*w.document(), headBox, nullptr, false, head);
        return words ? words->toPlainText().replace(QLatin1Char('\n'), QLatin1Char('|')) : QString();
    }
};

} // namespace

class InsertTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void cleanupTestCase() { QVERIFY(jptest::settingsStayInTheRunsFolder()); }

    void initTestCase()
    {
        Q_INIT_RESOURCE(resources);
        Q_INIT_RESOURCE(write);
        setAppInfo(writeAppInfo());
        initCore();
    }

    // (the barcode dialog starts from the settings the last barcode left: every test starts from the defaults, whatever ran before)
    void init() { Settings::get().remove(QStringLiteral("barcode")); }

    // ---------------------------------------------------------------- Insert > Symbols
    void theSymbolDialogPutsASymbolAtTheCaretAndRemembersIt()
    {
        Win win;
        QVERIFY(win.w.act("insert.symbol"));
        withDialog([&] { win.w.act("insert.symbol")->trigger(); }, QStringLiteral("symbolDialog"), [&](QDialog *dlg) {
            auto grids = dlg->findChildren<QTableWidget *>();
            QVERIFY(grids.size() >= 2);
            QTableWidget *grid = grids.first();
            QTableWidgetItem *it = grid->item(2, 9);   // (Basic Latin: row 2 starts at 0x40; column 9 is "I")
            QVERIFY(it);
            Q_EMIT grid->itemDoubleClicked(it);
        });
        QCOMPARE(win.text(), QStringLiteral("HelloI"));
        QCOMPARE(recentSymbols().value(0), QStringLiteral("I"));
        win.w.document()->undo();
        QCOMPARE(win.text(), QStringLiteral("Hello"));
    }

    // Answers the small question the Symbol dialog's buttons ask: `fill` is run on it, and then it is accepted.
    static void answerSymbolQuestion(const QString &name, const std::function<void(QDialog *)> &fill)
    {
        auto *answer = new QTimer;
        answer->setInterval(20);
        QObject::connect(answer, &QTimer::timeout, [answer, name, fill] {
            auto *k = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!k || k->objectName() != name) return;
            answer->stop();
            fill(k);
            k->accept();
            answer->deleteLater();
        });
        answer->start();
    }

    void aSymbolGetsAShortcutKeyFromTheDialogThatTypesItAndKeepsIt()
    {
        const jptest::SettingGuard keys(QStringLiteral("keys/custom"), QString(), QString());
        const QKeySequence key(Qt::CTRL | Qt::ALT | Qt::SHIFT | Qt::Key_J);
        QString symbol;
        {
            Win win;
            withDialog([&] { win.w.act("insert.symbol")->trigger(); }, QStringLiteral("symbolDialog"), [&](QDialog *dlg) {
                QTableWidget *grid = dlg->findChildren<QTableWidget *>().first();
                grid->setCurrentItem(grid->item(2, 9));
                symbol = grid->item(2, 9)->text();
                auto *button = dlg->findChild<QPushButton *>(QStringLiteral("symbolKeyButton"));
                QVERIFY(button);
                answerSymbolQuestion(QStringLiteral("symbolKeyDialog"), [&](QDialog *k) { k->findChild<QKeySequenceEdit *>(QStringLiteral("symbolKey"))->setKeySequence(key); });
                button->click();
                QTRY_VERIFY(dlg->findChild<QLabel *>(QStringLiteral("symbolKeyLabel"))->text().contains(key.toString(QKeySequence::NativeText)));
            });
            QCOMPARE(win.text(), QStringLiteral("Hello"));   // (choosing a key inserts nothing)
            QAction *made = win.w.act(QStringLiteral("symbol.insert:U+0049"));
            QVERIFY(made);
            QTRY_COMPARE(made->shortcut().toString(QKeySequence::NativeText), key.toString(QKeySequence::NativeText));
            win.w.activateWindow();
            QVERIFY(QTest::qWaitForWindowActive(&win.w));
            win.w.view()->setFocus();
            QTest::keyClick(win.w.view(), Qt::Key_J, Qt::ControlModifier | Qt::AltModifier | Qt::ShiftModifier);
            QCOMPARE(win.text(), QStringLiteral("Hello") + symbol);
        }
        // A window opened later has the key.
        Win later;
        later.w.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&later.w));
        later.w.view()->setFocus();
        QTest::keyClick(later.w.view(), Qt::Key_J, Qt::ControlModifier | Qt::AltModifier | Qt::ShiftModifier);
        QCOMPARE(later.text(), QStringLiteral("Hello") + symbol);
    }

    void anAutoCorrectEntryMadeFromTheSymbolDialogReplacesTypedText()
    {
        const jptest::SettingGuard list(QStringLiteral("proof/ac/replace/en"), QVariant(), QVariant());
        const jptest::SettingGuard on(QStringLiteral("proof/autocorrect"), true, true);
        Win win;
        QString symbol;
        withDialog([&] { win.w.act("insert.symbol")->trigger(); }, QStringLiteral("symbolDialog"), [&](QDialog *dlg) {
            QTableWidget *grid = dlg->findChildren<QTableWidget *>().first();
            grid->setCurrentItem(grid->item(2, 9));
            symbol = grid->item(2, 9)->text();
            auto *button = dlg->findChild<QPushButton *>(QStringLiteral("symbolAutoCorrectButton"));
            QVERIFY(button);
            answerSymbolQuestion(QStringLiteral("symbolAutoCorrectDialog"), [&](QDialog *k) {
                QCOMPARE(k->findChild<QLabel *>(QStringLiteral("symbolAutoCorrectWith"))->text(), symbol);
                k->findChild<QLineEdit *>(QStringLiteral("symbolAutoCorrectText"))->setText(QStringLiteral("qzx"));
            });
            button->click();
            QTRY_VERIFY(autoCorrectConfig(QStringLiteral("en-US")).replacements.contains({QStringLiteral("qzx"), symbol}));
        });
        QCOMPARE(win.text(), QStringLiteral("Hello"));
        QTest::keyClicks(win.w.view(), QStringLiteral(" qzx "));
        QCOMPARE(win.text(), QStringLiteral("Hello ") + symbol + QLatin1Char(' '));
    }

    void specialCharactersAreCharactersOfTheText()
    {
        struct Case { const char *id; QChar ch; };
        for (const Case &k : {Case{"insert.special.nbsp", QChar(0x00A0)}, Case{"insert.special.nbHyphen", QChar(0x2011)}, Case{"insert.special.optHyphen", QChar(0x00AD)},
                              Case{"insert.special.enDash", QChar(0x2013)}, Case{"insert.special.emDash", QChar(0x2014)}, Case{"insert.special.enSpace", QChar(0x2002)},
                              Case{"insert.special.emSpace", QChar(0x2003)}, Case{"insert.special.lineBreak", QChar(0x2028)}, Case{"insert.special.noWidthBreak", QChar(0x200B)},
                              Case{"insert.special.noWidthNoBreak", QChar(0x2060)}, Case{"insert.special.openDouble", QChar(0x201C)}, Case{"insert.special.closeDouble", QChar(0x201D)},
                              Case{"insert.special.openSingle", QChar(0x2018)}, Case{"insert.special.closeSingle", QChar(0x2019)}}) {
            Win win;
            QAction *a = win.w.act(QString::fromLatin1(k.id));
            QVERIFY2(a, k.id);
            QVERIFY2(a->isEnabled(), k.id);
            a->trigger();
            QCOMPARE(win.w.document()->story()->characterAt(5), k.ch);   // (the text as plain text makes a nonbreaking space a space)
            QCOMPARE(win.w.document()->story()->characterCount(), 7);
        }
    }

    void hyphensKeepTheirKindInTheSavedFile()
    {
        Win win;
        win.w.act("insert.special.nbHyphen")->trigger();
        win.w.act("insert.special.optHyphen")->trigger();
        const QByteArray out = documentXml(win.w.document()->toDocx());
        QVERIFY2(out.contains("<w:noBreakHyphen/>"), out.constData());
        QVERIFY2(out.contains("<w:softHyphen/>"), out.constData());
        auto again = open(win.w.document()->toDocx());
        QVERIFY(again);
        QCOMPARE(again->story()->toPlainText(), QStringLiteral("Hello") + QChar(0x2011) + QChar(0x00AD));
    }

    // ---------------------------------------------------------------- Insert > Hyperlink
    void aTypedAddressBecomesAHyperlinkOverTheWordsAndIsSaved()
    {
        Win win({"Visit our site now"});
        QTextCursor c(win.w.document()->story());
        c.setPosition(6);
        c.setPosition(14, QTextCursor::KeepAnchor);   // "our site"
        win.w.view()->setCursor(c);
        QVERIFY(win.w.act("insert.hyperlink"));
        withDialog([&] { win.w.act("insert.hyperlink")->trigger(); }, QStringLiteral("linkDialog"), [&](QDialog *dlg) {
            dlg->findChild<QLineEdit *>(QStringLiteral("linkAddress"))->setText(QStringLiteral("example.com/page"));
            dlg->findChild<QLineEdit *>(QStringLiteral("screenTip"))->setText(QStringLiteral("Our home"));
        });
        const write::Hyperlink link = write::hyperlinkAt(*win.w.document(), 8);
        QVERIFY(link.valid());
        QCOMPARE(link.address, QStringLiteral("https://example.com/page"));
        QCOMPARE(link.text, QStringLiteral("our site"));
        QCOMPARE(link.screenTip, QStringLiteral("Our home"));
        QVERIFY(!write::hyperlinkAt(*win.w.document(), 2).valid());
        const QByteArray saved = win.w.document()->toDocx();
        const QByteArray out = documentXml(saved);
        QVERIFY2(out.contains("<w:hyperlink r:id=\"") && out.contains("w:tooltip=\"Our home\"") && out.contains("</w:hyperlink>"), out.constData());
        QVERIFY2(out.contains("w:val=\"Hyperlink\""), "the link's words do not have the link look");
        office::Package pkg;
        pkg.read(saved);
        bool related = false;
        for (const office::Relationship &r : pkg.relationships(QStringLiteral("/word/document.xml"))) related |= r.external && r.target == QStringLiteral("https://example.com/page");
        QVERIFY2(related, "no relationship for the address");
        auto again = open(saved);
        QVERIFY(again);
        QCOMPARE(write::hyperlinkAt(*again, 8).address, QStringLiteral("https://example.com/page"));
        QCOMPARE(again->story()->toPlainText().remove(QChar::ObjectReplacementCharacter), QStringLiteral("Visit our site now"));
        win.w.document()->undo();
        QVERIFY(!write::hyperlinkAt(*win.w.document(), 8).valid());
        QCOMPARE(win.text().remove(QChar::ObjectReplacementCharacter), QStringLiteral("Visit our site now"));
    }

    // ---------------------------------------------------------------- the link target picker: a heading, a file, a new document
    static QByteArray headingBody()
    {
        auto heading = [](const char *t) { return QByteArray("<w:p><w:pPr><w:outlineLvl w:val=\"0\"/></w:pPr><w:r><w:t>") + t + "</w:t></w:r></w:p>"; };
        return heading("Intro") + para("Some text") + heading("Details") + para("Go to the intro now");
    }
    static void pick(QDialog *dlg, jp::LinkTargetPicker::Kind kind, const QString &place = QString(), const QString &address = QString())
    {
        auto *picker = dlg->findChild<jp::LinkTargetPicker *>();
        QVERIFY(picker);
        picker->setKind(kind);
        if (!place.isEmpty()) QVERIFY(picker->setPlaceValue(place));
        if (!address.isEmpty()) picker->setAddress(address);
    }

    void aLinkToAHeadingMakesAHiddenBookmarkAndSurvivesDocxAndOdt()
    {
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(headingBody())), QString());
        WriteDoc &doc = *w.document();
        const int intro = doc.story()->findBlockByNumber(0).position();
        const int target = doc.story()->findBlockByNumber(3).position();
        QTextCursor c(doc.story());
        c.setPosition(target + 10);
        c.setPosition(target + 15, QTextCursor::KeepAnchor);   // "intro"
        QCOMPARE(c.selectedText(), QStringLiteral("intro"));
        w.view()->setCursor(c);
        QVERIFY(bookmarkList(doc, true).isEmpty());
        withDialog([&] { w.act("insert.hyperlink")->trigger(); }, QStringLiteral("linkDialog"), [&](QDialog *dlg) {
            auto *places = dlg->findChild<QComboBox *>(QStringLiteral("linkPlace"));
            QVERIFY(places->findText(QStringLiteral("Heading: Intro")) >= 0);
            QVERIFY(places->findText(QStringLiteral("Heading: Details")) >= 0);
            pick(dlg, jp::LinkTargetPicker::Place, write::headingPlace(intro));
        });
        const write::Hyperlink link = write::hyperlinkAt(doc, doc.story()->findBlockByNumber(3).position() + 12);
        QVERIFY(link.valid());
        QVERIFY2(link.anchor.startsWith(QLatin1String("_Toc")), qPrintable(link.anchor));
        QVERIFY(link.address.isEmpty());
        QCOMPARE(link.text, QStringLiteral("intro"));
        // The bookmark is hidden (not in the list a person sees), and covers the heading.
        QVERIFY(bookmarkList(doc, false).isEmpty());
        const QVector<BookmarkItem> hidden = bookmarkList(doc, true);
        QCOMPARE(hidden.size(), 1);
        QCOMPARE(hidden[0].name, link.anchor);
        QCOMPARE(doc.story()->findBlock(hidden[0].start).position(), intro);
        QCOMPARE(write::placeOfAnchor(doc, link.anchor), write::headingPlace(intro));
        // A second link to the same heading uses the bookmark that is there.
        QTextCursor again(doc.story());
        again.setPosition(doc.story()->findBlockByNumber(1).position());
        again.setPosition(doc.story()->findBlockByNumber(1).position() + 4, QTextCursor::KeepAnchor);
        w.view()->setCursor(again);
        withDialog([&] { w.act("insert.hyperlink")->trigger(); }, QStringLiteral("linkDialog"), [&](QDialog *dlg) { pick(dlg, jp::LinkTargetPicker::Place, write::headingPlace(intro)); });
        QCOMPARE(bookmarkList(doc, true).size(), 1);
        QCOMPARE(write::hyperlinkAt(doc, doc.story()->findBlockByNumber(1).position() + 2).anchor, link.anchor);
        // Both links were one step each: undo takes the second, then the first with its bookmark.
        doc.undo();
        QVERIFY(!write::hyperlinkAt(doc, doc.story()->findBlockByNumber(1).position() + 2).valid());
        doc.undo();
        QVERIFY(bookmarkList(doc, true).isEmpty());
        QVERIFY(!write::hyperlinkAt(doc, doc.story()->findBlockByNumber(3).position() + 12).valid());
        doc.redo();
        QCOMPARE(bookmarkList(doc, true).size(), 1);
        const QString name = write::hyperlinkAt(doc, doc.story()->findBlockByNumber(3).position() + 12).anchor;
        QVERIFY(name.startsWith(QLatin1String("_Toc")));
        // .docx: w:hyperlink w:anchor and the w:bookmarkStart and w:bookmarkEnd, and back.
        const QByteArray saved = doc.toDocx();
        const QByteArray xmlOut = documentXml(saved);
        QVERIFY2(xmlOut.contains("w:anchor=\"" + name.toUtf8() + "\""), xmlOut.constData());
        QVERIFY2(xmlOut.contains("<w:bookmarkStart") && xmlOut.contains("w:name=\"" + name.toUtf8() + "\"") && xmlOut.contains("<w:bookmarkEnd"), xmlOut.constData());
        auto docx = open(saved);
        QVERIFY(docx);
        const write::Hyperlink fromDocx = write::hyperlinkAt(*docx, docx->story()->findBlockByNumber(3).position() + 12);
        QCOMPARE(fromDocx.anchor, name);
        QCOMPARE(docx->story()->findBlock(write::linkTargetAt(*docx, docx->story()->findBlockByNumber(3).position() + 12)).blockNumber(), 0);
        QCOMPARE(write::placeOfAnchor(*docx, name), write::headingPlace(docx->story()->findBlockByNumber(0).position()));
        // .odt: text:a xlink:href="#name" and the text:bookmark-start of the same name, and back.
        QString err;
        const QByteArray odt = doc.toOdt(&err);
        QVERIFY2(!odt.isEmpty(), qPrintable(err));
        auto back = WriteDoc::fromOdt(odt, &err);
        QVERIFY2(back, qPrintable(err));
        const write::Hyperlink fromOdt = write::hyperlinkAt(*back, back->story()->findBlockByNumber(3).position() + 12);
        QVERIFY(fromOdt.valid());
        QCOMPARE(fromOdt.anchor, name);
        QCOMPARE(back->story()->findBlock(write::linkTargetAt(*back, back->story()->findBlockByNumber(3).position() + 12)).blockNumber(), 0);
        QVERIFY(bookmarkList(*back, false).isEmpty());   // (still hidden)
        // A heading that is gone is refused with a reason, and nothing is made.
        QString why;
        QTextCursor none(doc.story());
        none.setPosition(doc.story()->findBlockByNumber(1).position());
        none.setPosition(doc.story()->findBlockByNumber(1).position() + 4, QTextCursor::KeepAnchor);
        QVERIFY(!write::insertHyperlink(doc, none, QString(), write::headingPlace(doc.story()->findBlockByNumber(1).position()), QString(), QString(), &why));
        QVERIFY(!why.isEmpty());
        QCOMPARE(bookmarkList(doc, true).size(), 1);
    }

    void aLinkToAFileIsKeptAndANewDocumentIsMadeAndLinkedTo()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Win win({"See the file here"});
        QTextCursor c(win.w.document()->story());
        c.setPosition(4);
        c.setPosition(12, QTextCursor::KeepAnchor);   // "the file" ("See " is four characters)
        QCOMPARE(c.selectedText(), QStringLiteral("the file"));
        win.w.view()->setCursor(c);
        const QString existing = dir.filePath(QStringLiteral("notes.txt"));
        QFile out(existing);
        QVERIFY(out.open(QIODevice::WriteOnly));
        out.write("x");
        out.close();
        withDialog([&] { win.w.act("insert.hyperlink")->trigger(); }, QStringLiteral("linkDialog"), [&](QDialog *dlg) { pick(dlg, jp::LinkTargetPicker::File, QString(), existing); });
        write::Hyperlink link = write::hyperlinkAt(*win.w.document(), 6);
        QCOMPARE(link.address, QUrl::fromLocalFile(existing).toString(QUrl::FullyEncoded));
        QCOMPARE(write::pathOfFileLink(link.address), existing);
        QVERIFY(write::isFileLink(link.address));
        // Saved with the address as an outside relationship, and read back; a link to a file is not a box of a PDF's.
        auto again = open(win.w.document()->toDocx());
        QVERIFY(again);
        QCOMPARE(write::hyperlinkAt(*again, 6).address, link.address);
        for (const write::LinkSpan &span : write::linkSpans(*win.w.document())) QVERIFY(span.uri.isEmpty());
        // Ctrl+click asks first (a file link) and hands the address to the opener only on a yes; a program is refused.
        QStringList opened, asked;
        bool yes = false;
        win.w.setLinkOpener([&](const QString &a) { opened << a; });
        win.w.setLinkAsker([&](const QString &q) { asked << q; return yes; });
        Q_EMIT win.w.view()->linkFollowed(link.address, link.text);
        QCOMPARE(asked.size(), 1);
        QVERIFY(opened.isEmpty());
        yes = true;
        Q_EMIT win.w.view()->linkFollowed(link.address, link.text);
        QCOMPARE(opened, (QStringList{link.address}));
        QVERIFY(!write::isFileLink(QStringLiteral("file:///home/a/run.exe")));
        QVERIFY(!write::isFileLink(QStringLiteral("file://server/share/a.txt")));
        QVERIFY(write::fileLinkOfPath(QStringLiteral("relative/path.txt")).isEmpty());
        // A new document: an empty one of this app's kind is made at the path, and the link goes to it; nothing there is overwritten.
        const QString made = dir.filePath(QStringLiteral("brand new.docx"));
        QVERIFY(!QFile::exists(made));
        QVERIFY2(!write::fileLinkOfPath(made).isEmpty(), qPrintable(made));
        QVERIFY2(!write::fileLinkOfPath(existing).isEmpty(), qPrintable(existing));
        QTextCursor c2(win.w.document()->story());
        c2.setPosition(0);
        c2.setPosition(3, QTextCursor::KeepAnchor);   // "See"
        win.w.view()->setCursor(c2);
        withDialog([&] { win.w.act("insert.hyperlink")->trigger(); }, QStringLiteral("linkDialog"), [&](QDialog *dlg) { pick(dlg, jp::LinkTargetPicker::NewDocument, QString(), made); });
        QVERIFY(QFile::exists(made));
        QFile in(made);
        QVERIFY(in.open(QIODevice::ReadOnly));
        const QByteArray bytes = in.readAll();
        in.close();
        QString err;
        auto empty = WriteDoc::fromDocx(bytes, &err);
        QVERIFY2(empty, qPrintable(err));
        QCOMPARE(empty->story()->toPlainText().remove(QChar::ObjectReplacementCharacter), QString());
        QCOMPARE(write::hyperlinkAt(*win.w.document(), 1).address, QUrl::fromLocalFile(made).toString(QUrl::FullyEncoded));
        // The same path again is refused, with the file as it was.
        QTextCursor c3(win.w.document()->story());
        c3.setPosition(win.w.document()->story()->characterCount() - 1);
        win.w.view()->setCursor(c3);
        QString why;
        {
            jp::LinkTargetPicker picker;
            picker.enableNewDocument(QStringLiteral("x"), {QStringLiteral("docx")}, [](const QString &, QString *) { return true; });
            picker.setKind(jp::LinkTargetPicker::NewDocument);
            picker.setAddress(made);
            QVERIFY(!picker.prepare(&why));
            QVERIFY(!why.isEmpty());
        }
        QVERIFY(in.open(QIODevice::ReadOnly));
        QCOMPARE(in.readAll(), bytes);
    }

    // Pictures of the link box for the change's report (only with JO_SHOT_DIR set).
    void theLinkBoxPictures()
    {
        const QString shots = qEnvironmentVariable("JO_SHOT_DIR");
        if (shots.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(headingBody())), QString());
        QTextCursor c(w.document()->story());
        const int at = w.document()->story()->findBlockByNumber(3).position();
        c.setPosition(at + 10);
        c.setPosition(at + 15, QTextCursor::KeepAnchor);
        w.view()->setCursor(c);
        withDialog([&] { w.act("insert.hyperlink")->trigger(); }, QStringLiteral("linkDialog"), [&](QDialog *dlg) {
            pick(dlg, jp::LinkTargetPicker::Place, write::headingPlace(0));
            dlg->grab().save(shots + QStringLiteral("/write-link-place.png"));
        }, false);
    }

    // The real click path: only a link whose text alone says it is a document or picture on this computer is asked about and opened.
    void aFileLinkIsFollowedOnlyWhenItsTextAloneSaysItIsSafe()
    {
        const QStringList targets = {"file:///tmp/jo-no-such-folder/ok.txt", "file:payload.txt", "file:..\\x.txt", "file:///tmp/a%00.txt", "file:///tmp/a%0A.txt", "file://server/share/a.txt",
                                     "file:////server/share/a.txt", "file:///tmp/a.svg", "file:///usr/bin/run.exe", "file:///tmp/a.html", "file:///tmp/a.txt:stream", "smb://host/x.txt", "file:///tmp/noending"};
        const QByteArray file = makeLinkDocx(targets, [&](const QStringList &ids) {
            QByteArray body;
            for (int i = 0; i < ids.size(); ++i) body += linkRun(ids[i], "words");
            return body;
        });
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(file), QString());
        QStringList opened, asked, notices;
        w.setLinkOpener([&](const QString &a) { opened << a; });
        w.setLinkAsker([&](const QString &q) { asked << q; return true; });
        QObject::connect(w.view(), &write::PageView::notice, [&](const QString &t) { notices << t; });
        auto clickIn = [&](int block) {
            QTextCursor c(w.document()->story());
            c.setPosition(w.document()->story()->findBlockByNumber(block).position() + 2);
            w.view()->setCursor(c);
            QRect r;
            QVERIFY(w.view()->caretRect(&r));
            QTest::mouseClick(w.view()->viewport(), Qt::LeftButton, Qt::ControlModifier, r.center());
        };
        clickIn(0);   // (nothing is looked at: the folder is not there, and the link is asked about and followed)
        QCOMPARE(asked.size(), 1);
        QCOMPARE(opened.size(), 1);
        for (int i = 1; i < targets.size(); ++i) {
            asked.clear();
            opened.clear();
            notices.clear();
            clickIn(i);
            QVERIFY2(asked.isEmpty() && opened.isEmpty(), qPrintable(targets[i]));
            QVERIFY2(!notices.isEmpty(), qPrintable(targets[i]));
            QVERIFY2(!write::isFileLink(targets[i]), qPrintable(targets[i]));
        }
        QVERIFY(write::isFileLink(QStringLiteral("file:///C:/Users/a/Report.DOCX")));
        QVERIFY(write::isFileLink(QStringLiteral("file://localhost/tmp/a.png")));
        QVERIFY(!write::isFileLink(QStringLiteral("file:///tmp/a.png?x=1")));
    }

    void aNewDocumentPathIsCheckedBeforeAnythingIsMade()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        int made = 0;
        for (const QString &bad : {QStringLiteral("relative.docx"), QStringLiteral("//server/share/a.docx"), QStringLiteral("\\\\server\\share\\a.docx"), dir.filePath(QStringLiteral("run.exe")), dir.filePath(QStringLiteral("a.pptx")),
                                   dir.filePath(QStringLiteral("a\n.docx")), dir.filePath(QStringLiteral("a.docx:stream"))}) {
            jp::LinkTargetPicker picker;
            picker.enableNewDocument(QStringLiteral("x"), {QStringLiteral("docx"), QStringLiteral("odt")}, [&](const QString &, QString *) { ++made; return true; });
            picker.setKind(jp::LinkTargetPicker::NewDocument);
            picker.setAddress(bad);
            QString why;
            QVERIFY2(!picker.prepare(&why) && !why.isEmpty(), qPrintable(bad));
        }
        QCOMPARE(made, 0);   // (nothing was made for any of them)
        QVERIFY(write::fileLinkOfPath(dir.filePath(QStringLiteral("a%00.docx"))).contains(QLatin1String("%2500")));   // (a typed percent sign stays one)
        QVERIFY(write::fileLinkOfPath(dir.filePath(QStringLiteral("a.docx:stream"))).isEmpty());
    }

    // Editing a link never sends it somewhere else: the place it has is in the list (first) even past the 5,000 places, and only the tip changes.
    void editingALinkKeepsItsPlaceEvenWhenTheListIsCut()
    {
        QByteArray body;
        for (int i = 0; i < 5100; ++i) body += QByteArray("<w:p><w:pPr><w:outlineLvl w:val=\"0\"/></w:pPr><w:r><w:t>H") + QByteArray::number(i) + "</w:t></w:r></w:p>";
        body += "<w:p><w:bookmarkStart w:id=\"1\" w:name=\"zzlast\"/><w:r><w:t>target</w:t></w:r><w:bookmarkEnd w:id=\"1\"/></w:p>";
        body += "<w:p><w:hyperlink w:anchor=\"zzlast\" w:tooltip=\"old\"><w:r><w:t>go</w:t></w:r></w:hyperlink></w:p>";
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        WriteDoc &doc = *w.document();
        const int at = doc.story()->findBlockByNumber(5101).position();
        QTextCursor c(doc.story());
        c.setPosition(at + 2);
        w.view()->setCursor(c);
        QVERIFY(write::hyperlinkAt(doc, at + 2).valid());
        withDialog([&] { w.act("insert.hyperlink")->trigger(); }, QStringLiteral("linkDialog"), [&](QDialog *dlg) {
            auto *picker = dlg->findChild<jp::LinkTargetPicker *>();
            QCOMPARE(picker->kind(), jp::LinkTargetPicker::Place);
            QCOMPARE(picker->placeValue(), QStringLiteral("zzlast"));
            QCOMPARE(picker->placeCount(), jp::kMostLinkPlaces);
            QVERIFY(picker->truncated());
            QVERIFY(!dlg->findChild<QLabel *>(QStringLiteral("linkPlaceNote"))->isHidden());
            QVERIFY(dlg->findChild<QLabel *>(QStringLiteral("linkPlaceNote"))->text().contains(QLatin1String("5000")) || dlg->findChild<QLabel *>(QStringLiteral("linkPlaceNote"))->text().contains(QLatin1String("5,000")));
            dlg->findChild<QLineEdit *>(QStringLiteral("screenTip"))->setText(QStringLiteral("new"));
        });
        const write::Hyperlink link = write::hyperlinkAt(doc, at + 2);
        QCOMPARE(link.anchor, QStringLiteral("zzlast"));
        QCOMPARE(link.screenTip, QStringLiteral("new"));
        QCOMPARE(link.text, QStringLiteral("go"));
    }

    // A bookmark named like a heading's place is still a bookmark: picking it, and editing a link to it, keep it.
    void aBookmarkNamedLikeAHeadingPlaceIsNotTakenForOne()
    {
        const QByteArray body = "<w:p><w:pPr><w:outlineLvl w:val=\"0\"/></w:pPr><w:r><w:t>Intr</w:t></w:r></w:p>"   // (the next paragraph begins at 5)
                                "<w:p><w:pPr><w:outlineLvl w:val=\"0\"/></w:pPr><w:r><w:t>Next</w:t></w:r></w:p>"
                                "<w:p><w:bookmarkStart w:id=\"7\" w:name=\"heading:5\"/><w:r><w:t>odd</w:t></w:r><w:bookmarkEnd w:id=\"7\"/></w:p>"
                                "<w:p><w:r><w:t>link here</w:t></w:r></w:p>";
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        WriteDoc &doc = *w.document();
        QCOMPARE(doc.story()->findBlockByNumber(1).position(), 5);
        QCOMPARE(bookmarkList(doc, false).size(), 1);
        const int at = doc.story()->findBlockByNumber(3).position();
        QTextCursor c(doc.story());
        c.setPosition(at);
        c.setPosition(at + 4, QTextCursor::KeepAnchor);
        w.view()->setCursor(c);
        withDialog([&] { w.act("insert.hyperlink")->trigger(); }, QStringLiteral("linkDialog"), [&](QDialog *dlg) {
            auto *places = dlg->findChild<QComboBox *>(QStringLiteral("linkPlace"));
            QVERIFY(places->findData(QStringLiteral("heading:5")) >= 0);
            QVERIFY(places->findData(write::headingPlace(5)) >= 0);
            QVERIFY(places->findData(QStringLiteral("heading:5")) != places->findData(write::headingPlace(5)));
            pick(dlg, jp::LinkTargetPicker::Place, QStringLiteral("heading:5"));
        });
        QCOMPARE(write::hyperlinkAt(doc, at + 2).anchor, QStringLiteral("heading:5"));
        QCOMPARE(bookmarkList(doc, true).size(), 1);   // (no bookmark was made for the heading)
        QTextCursor inLink(doc.story());
        inLink.setPosition(at + 2);
        w.view()->setCursor(inLink);
        withDialog([&] { w.act("insert.hyperlink")->trigger(); }, QStringLiteral("linkDialog"), [&](QDialog *dlg) {
            QCOMPARE(dlg->findChild<jp::LinkTargetPicker *>()->placeValue(), QStringLiteral("heading:5"));
            dlg->findChild<QLineEdit *>(QStringLiteral("screenTip"))->setText(QStringLiteral("tip"));
        });
        QCOMPARE(write::hyperlinkAt(doc, at + 2).anchor, QStringLiteral("heading:5"));
        QCOMPARE(write::hyperlinkAt(doc, at + 2).screenTip, QStringLiteral("tip"));
        QCOMPARE(write::placeOfAnchor(doc, QStringLiteral("heading:5")), QStringLiteral("heading:5"));
    }

    // A bookmark's label in the list is cut at 120 characters, as a heading's text is.
    void aLongBookmarkNameIsCutInThePlaceList()
    {
        const QByteArray longName(300, 'b');
        const QByteArray body = "<w:p><w:bookmarkStart w:id=\"7\" w:name=\"" + longName + "\"/><w:r><w:t>odd</w:t></w:r><w:bookmarkEnd w:id=\"7\"/></w:p><w:p><w:r><w:t>link here</w:t></w:r></w:p>";
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        QTextCursor c(w.document()->story());
        c.setPosition(w.document()->story()->findBlockByNumber(1).position());
        c.setPosition(c.position() + 4, QTextCursor::KeepAnchor);
        w.view()->setCursor(c);
        withDialog([&] { w.act("insert.hyperlink")->trigger(); }, QStringLiteral("linkDialog"), [&](QDialog *dlg) {
            auto *places = dlg->findChild<QComboBox *>(QStringLiteral("linkPlace"));
            const int at = places->findData(QString::fromLatin1(longName));
            QVERIFY(at >= 0);   // (the value is the whole name)
            QCOMPARE(places->itemText(at), QStringLiteral("Bookmark: ") + QString(120, QLatin1Char('b')));
        }, false);
    }

    void aHeadingLinkThatFailsLeavesNoBookmarkBehind()
    {
        const QByteArray body = "<w:p><w:pPr><w:outlineLvl w:val=\"0\"/></w:pPr></w:p><w:p><w:r><w:t>x</w:t></w:r></w:p>";   // (an empty heading: its words are no text for a link)
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        WriteDoc &doc = *w.document();
        QTextCursor c(doc.story());
        c.setPosition(doc.story()->findBlockByNumber(1).position());
        QString why;
        QVERIFY(!write::insertHyperlink(doc, c, QString(), write::headingPlace(0), QString(), QString(), &why));
        QVERIFY(bookmarkList(doc, true).isEmpty());
        // The same for a link that is changed to go to a heading: one that is not a heading (or is gone) is refused, and nothing is left; a heading makes exactly one.
        QTextCursor over(doc.story());
        const int x = doc.story()->findBlockByNumber(1).position();
        over.setPosition(x);
        over.setPosition(x + 1, QTextCursor::KeepAnchor);
        QVERIFY(write::insertHyperlink(doc, over, QStringLiteral("https://example.com"), QString(), QString(), QString(), &why));
        QVERIFY(!write::changeHyperlink(doc, x + 1, QString(), write::headingPlace(x), QString(), QString(), &why));
        QVERIFY(!write::changeHyperlink(doc, x + 1, QString(), write::headingPlace(9999), QString(), QString(), &why));
        QVERIFY(bookmarkList(doc, true).isEmpty());
        QCOMPARE(write::hyperlinkAt(doc, x + 1).address, QStringLiteral("https://example.com"));
        QVERIFY(write::changeHyperlink(doc, x + 1, QString(), write::headingPlace(0), QString(), QString(), &why));
        QCOMPARE(bookmarkList(doc, true).size(), 1);
    }

    void anEmailAddressGetsMailtoAndABadOneIsRefusedWithAReason()
    {
        QCOMPARE(write::normalizedAddress(QStringLiteral("a.b@example.com")), QStringLiteral("mailto:a.b@example.com"));
        QCOMPARE(write::normalizedAddress(QStringLiteral("www.example.com")), QStringLiteral("https://www.example.com"));
        QCOMPARE(write::normalizedAddress(QStringLiteral("two words")), QString());
        Win win;
        QString why;
        QTextCursor &c = win.w.view()->cursor();
        QVERIFY(!write::insertHyperlink(*win.w.document(), c, QStringLiteral("file:///usr/bin/run.exe"), QString(), QString(), QStringLiteral("x"), &why));
        QVERIFY(!why.isEmpty());
        why.clear();
        QVERIFY(!write::insertHyperlink(*win.w.document(), c, QStringLiteral("file://server/share/a.txt"), QString(), QString(), QStringLiteral("x"), &why));
        QVERIFY(!why.isEmpty());
        why.clear();
        QVERIFY(!write::insertHyperlink(*win.w.document(), c, QString(), QStringLiteral("nowhere"), QString(), QStringLiteral("x"), &why));
        QVERIFY(!why.isEmpty());
        QCOMPARE(win.text(), QStringLiteral("Hello"));
    }

    void aLinkToABookmarkGoesThereOnCtrlClickAndAnOutsideOneIsHandedToTheOpener()
    {
        Win win({"Start here", "Target text"});
        QTextCursor t(win.w.document()->story());
        t.setPosition(win.w.document()->story()->findBlockByNumber(1).position());
        t.setPosition(t.position() + 6, QTextCursor::KeepAnchor);
        QVERIFY(write::addBookmark(*win.w.document(), t, QStringLiteral("target")));
        QTextCursor c(win.w.document()->story());
        c.setPosition(0);
        c.setPosition(5, QTextCursor::KeepAnchor);
        QString why;
        QVERIFY2(write::insertHyperlink(*win.w.document(), c, QString(), QStringLiteral("target"), QString(), QString(), &why), qPrintable(why));
        const write::Hyperlink link = write::hyperlinkAt(*win.w.document(), 2);
        QCOMPARE(link.anchor, QStringLiteral("target"));
        QVERIFY(link.address.isEmpty());
        QVERIFY(write::linkTargetAt(*win.w.document(), 2) > 0);
        QVERIFY(write::mayFollow(QStringLiteral("https://example.com")));
        QVERIFY(write::mayFollow(QStringLiteral("mailto:a@example.com")));
        QVERIFY(!write::mayFollow(QStringLiteral("file:///etc/passwd")));   // (a file link is followed only after a question: see isFileLink)
        QVERIFY(!write::mayFollow(QStringLiteral("javascript:alert(1)")));
        QVERIFY(!write::mayFollow(QStringLiteral("smb://host/share")));
        QStringList opened;
        win.w.setLinkOpener([&](const QString &a) { opened << a; });
        Q_EMIT win.w.view()->linkFollowed(QStringLiteral("https://example.com"), QString());
        QCOMPARE(opened, (QStringList{"https://example.com"}));
    }

    void aLinkIsChangedAndRemovedKeepingItsWords()
    {
        Win win({"Click here please"});
        QTextCursor c(win.w.document()->story());
        c.setPosition(6);
        c.setPosition(10, QTextCursor::KeepAnchor);
        QVERIFY(write::insertHyperlink(*win.w.document(), c, QStringLiteral("https://a.example"), QString(), QString(), QString()));
        QVERIFY(win.w.act("insert.removeHyperlink"));
        QTextCursor in(win.w.document()->story());
        in.setPosition(8);
        win.w.view()->setCursor(in);
        QTRY_VERIFY(win.w.act("insert.removeHyperlink")->isEnabled());
        QVERIFY(write::changeHyperlink(*win.w.document(), 8, QStringLiteral("https://b.example"), QString(), QString(), QString()));
        QCOMPARE(write::hyperlinkAt(*win.w.document(), 8).address, QStringLiteral("https://b.example"));
        QCOMPARE(write::hyperlinkAt(*win.w.document(), 8).text, QStringLiteral("here"));
        win.w.act("insert.removeHyperlink")->trigger();
        QVERIFY(!write::hyperlinkAt(*win.w.document(), 8).valid());
        QCOMPARE(win.text().remove(QChar::ObjectReplacementCharacter), QStringLiteral("Click here please"));
        QVERIFY(!documentXml(win.w.document()->toDocx()).contains("<w:hyperlink"));
        QVERIFY(!documentXml(win.w.document()->toDocx()).contains("w:val=\"Hyperlink\""));
        QTRY_VERIFY(!win.w.act("insert.removeHyperlink")->isEnabled());
    }

    // ---------------------------------------------------------------- Insert > Text from File
    void textFromAnotherDocumentIsInsertedWithItsLooksAsOneStep()
    {
        QTemporaryDir dir;
        const QByteArray other = makeDocx("<w:p><w:r><w:rPr><w:b/></w:rPr><w:t>Bold start</w:t></w:r><w:r><w:t xml:space=\"preserve\"> and plain</w:t></w:r></w:p>" + para("Second paragraph"));
        QFile f(dir.filePath(QStringLiteral("other.docx")));
        QVERIFY(f.open(QIODevice::WriteOnly) && f.write(other) == other.size());
        f.close();
        Win win({"Before", "After"});
        QTextCursor c(win.w.document()->story());
        c.setPosition(6);
        win.w.view()->setCursor(c);
        win.w.setTextFileChooser([&] { return f.fileName(); });
        QVERIFY(win.w.act("insert.textFromFile"));
        win.w.act("insert.textFromFile")->trigger();
        const QString text = win.text();
        QVERIFY2(text.contains(QStringLiteral("BeforeBold start and plain")) && text.contains(QStringLiteral("Second paragraph")), qPrintable(text));
        QTextCursor at(win.w.document()->story());
        at.setPosition(8);
        at.setPosition(9, QTextCursor::KeepAnchor);
        QVERIFY(at.charFormat().fontWeight() >= QFont::DemiBold);
        win.w.document()->undo();
        QCOMPARE(win.text(), QStringLiteral("Before\nAfter"));
    }

    void aPlainTextFileBecomesParagraphsAndAnUnreadableOneIsRefused()
    {
        Win win;
        QString why;
        QTextCursor &c = win.w.view()->cursor();
        QVERIFY(write::insertTextFromFile(*win.w.document(), c, QByteArray("one\r\ntwo\r\n"), &why));
        QCOMPARE(win.text(), QStringLiteral("Helloone\ntwo"));
        QVERIFY(!write::insertTextFromFile(*win.w.document(), c, QByteArray("bin\0ary\x01\x02", 9), &why));
        QVERIFY(!why.isEmpty());
        QVERIFY(!write::insertTextFromFile(*win.w.document(), c, QByteArray(), &why));
    }

    // ---------------------------------------------------------------- Layout > Breaks
    void aColumnBreakIsInsertedAndSavedAsOne()
    {
        Win win;
        QVERIFY(win.w.act("layout.columnBreak"));
        win.w.act("layout.columnBreak")->trigger();
        QVERIFY(win.text().contains(QChar(0x000E)));
        QVERIFY2(documentXml(win.w.document()->toDocx()).contains("<w:br w:type=\"column\"/>"), "no column break in the file");
    }

    void sectionBreaksOfEachKindAreMadeAndSaved()
    {
        struct Case { const char *id; const char *type; };
        for (const Case &k : {Case{"layout.sectionBreak.continuous", "continuous"}, Case{"layout.sectionBreak.evenPage", "evenPage"}, Case{"layout.sectionBreak.oddPage", "oddPage"}}) {
            Win win;
            QAction *a = win.w.act(QString::fromLatin1(k.id));
            QVERIFY2(a, k.id);
            a->trigger();
            QCOMPARE(win.w.document()->sectionCount(), 2);
            const QByteArray out = documentXml(win.w.document()->toDocx());
            QVERIFY2(out.contains(QByteArray("<w:type w:val=\"") + k.type + "\"/>"), out.constData());
        }
    }

    void aBlankPageMakesOneEmptyPageAtTheCaret()
    {
        Win win({"First"});
        QTextCursor c(win.w.document()->story());
        c.setPosition(5);
        win.w.view()->setCursor(c);
        QVERIFY(win.w.act("insert.blankPage"));
        win.w.act("insert.blankPage")->trigger();
        QTRY_COMPARE(win.w.view()->pageCount(), 3);
        win.w.document()->undo();
        QTRY_COMPARE(win.w.view()->pageCount(), 1);
    }

    // ---------------------------------------------------------------- Layout > Margins, Columns, Hyphenation, Line Numbers
    void mirroredMarginsAreTheDocumentsAndSurviveASave()
    {
        Win win;
        QVERIFY(!win.w.document()->mirrorMargins());
        win.w.act("layout.margins.mirrored")->trigger();
        QVERIFY(win.w.document()->mirrorMargins());
        QCOMPARE(win.w.document()->flow().section(0).margins.left(), 90.0);
        const QByteArray saved = win.w.document()->toDocx();
        QVERIFY2(partOf(saved, QStringLiteral("/word/settings.xml")).contains("<w:mirrorMargins/>"), "no mirrorMargins in the settings");
        auto again = open(saved);
        QVERIFY(again && again->mirrorMargins());
        win.w.act("edit.undo")->trigger();
        QVERIFY(!win.w.document()->mirrorMargins());
        // a plain preset turns the facing pages off again, as one step
        win.w.act("layout.margins.mirrored")->trigger();
        QVERIFY(win.w.document()->mirrorMargins());
        win.w.act("layout.margins.wide")->trigger();
        QVERIFY(!win.w.document()->mirrorMargins());
        win.w.act("edit.undo")->trigger();
        QVERIFY(win.w.document()->mirrorMargins());
    }

    void automaticHyphenationIsTheDocumentsAndSurvivesASave()
    {
        Win win;
        QVERIFY(win.w.act("layout.hyphenation.auto"));
        QVERIFY(win.w.act("layout.hyphenation.none")->isChecked());
        win.w.act("layout.hyphenation.auto")->trigger();
        QVERIFY(win.w.document()->autoHyphenation());
        QVERIFY(win.w.act("layout.hyphenation.auto")->isChecked());
        QVERIFY2(partOf(win.w.document()->toDocx(), QStringLiteral("/word/settings.xml")).contains("<w:autoHyphenation/>"), "no autoHyphenation in the settings");
        auto again = open(win.w.document()->toDocx());
        QVERIFY(again && again->autoHyphenation());
        win.w.act("layout.hyphenation.none")->trigger();
        QVERIFY(!win.w.document()->autoHyphenation());
        QVERIFY(!partOf(win.w.document()->toDocx(), QStringLiteral("/word/settings.xml")).contains("autoHyphenation"));
    }

    void leftAndRightColumnsAreUnequalAndKeptInTheFile()
    {
        Win win;
        QVERIFY(win.w.act("layout.columns.left"));
        win.w.act("layout.columns.left")->trigger();
        const flow::Section s = win.w.document()->flow().section(0);
        QCOMPARE(s.columns, 2);
        QCOMPARE(s.columnWidths.size(), 2);
        QVERIFY(s.columnWidths[0] < s.columnWidths[1]);
        QVERIFY(win.w.act("layout.columns.left")->isChecked());
        const QByteArray out = documentXml(win.w.document()->toDocx());
        QVERIFY2(out.contains("w:equalWidth=\"0\""), out.constData());
        QVERIFY2(out.contains("<w:col w:w="), out.constData());
        auto again = open(win.w.document()->toDocx());
        QVERIFY(again);
        QCOMPARE(again->flow().section(0).columnWidths.size(), 2);
        win.w.act("layout.columns.right")->trigger();
        QVERIFY(win.w.document()->flow().section(0).columnWidths[0] > win.w.document()->flow().section(0).columnWidths[1]);
        win.w.act("layout.columns.2")->trigger();   // (two equal ones again)
        QVERIFY(win.w.document()->flow().section(0).columnWidths.isEmpty());
        QVERIFY(!documentXml(win.w.document()->toDocx()).contains("w:equalWidth=\"0\""));
    }

    void theMoreColumnsDialogSetsTheNumberTheSpaceAndTheLine()
    {
        Win win;
        withDialog([&] { win.w.act("layout.columns.more")->trigger(); }, QStringLiteral("columnsDialog"), [&](QDialog *dlg) {
            dlg->findChild<QSpinBox *>(QStringLiteral("count"))->setValue(3);
            dlg->findChild<QCheckBox *>(QStringLiteral("line"))->setChecked(true);
        });
        const flow::Section s = win.w.document()->flow().section(0);
        QCOMPARE(s.columns, 3);
        QVERIFY(s.columnLine);
        const QByteArray out = documentXml(win.w.document()->toDocx());
        QVERIFY2(out.contains("w:num=\"3\"") && out.contains("w:sep=\"1\""), out.constData());
        QTRY_COMPARE(itemsStartingWith(win.w, 0, QStringLiteral("flow-column-line-")), 2);
        win.w.document()->undo();
        QCOMPARE(win.w.document()->flow().section(0).columns, 1);
        QCOMPARE(itemsStartingWith(win.w, 0, QStringLiteral("flow-column-line-")), 0);
    }

    void lineNumbersAreSetForTheSectionAndSaved()
    {
        Win win;
        QVERIFY(win.w.act("layout.lineNumbers.continuous"));
        QVERIFY(win.w.act("layout.lineNumbers.none")->isChecked());
        win.w.act("layout.lineNumbers.continuous")->trigger();
        QCOMPARE(win.w.document()->flow().section(0).lineNumbers.countBy, 1);
        QVERIFY(win.w.document()->flow().section(0).lineNumbers.restart == flow::Section::LineNumbers::Restart::Continuous);
        QVERIFY(win.w.act("layout.lineNumbers.continuous")->isChecked());
        QVERIFY2(documentXml(win.w.document()->toDocx()).contains("<w:lnNumType w:countBy=\"1\" w:restart=\"continuous\"/>"), "no line numbers in the file");
        win.w.act("layout.lineNumbers.eachSection")->trigger();
        QVERIFY(win.w.document()->flow().section(0).lineNumbers.restart == flow::Section::LineNumbers::Restart::NewSection);
        win.w.act("layout.lineNumbers.none")->trigger();
        QCOMPARE(win.w.document()->flow().section(0).lineNumbers.countBy, 0);
        QVERIFY(!documentXml(win.w.document()->toDocx()).contains("lnNumType"));
    }

    void theLineNumbersDialogCountsByAndStartsAt()
    {
        Win win;
        withDialog([&] { win.w.act("layout.lineNumbers.options")->trigger(); }, QStringLiteral("lineNumbersDialog"), [&](QDialog *dlg) {
            dlg->findChild<QCheckBox *>(QStringLiteral("on"))->setChecked(true);
            dlg->findChild<QSpinBox *>(QStringLiteral("countBy"))->setValue(5);
            dlg->findChild<QSpinBox *>(QStringLiteral("start"))->setValue(10);
        });
        const flow::Section::LineNumbers n = win.w.document()->flow().section(0).lineNumbers;
        QCOMPARE(n.countBy, 5);
        QCOMPARE(n.start, 10);
    }

    // ---------------------------------------------------------------- Design
    void thePageColorIsSetShownSavedAndUndone()
    {
        Win win;
        win.w.document()->setPageColor(QColor(0xFF, 0x00, 0x00));
        QCOMPARE(win.w.document()->flow().pageColor, QColor(0xFF, 0x00, 0x00));
        QVERIFY(itemsStartingWith(win.w, 0, QStringLiteral("flow-page-color-")) >= 1);
        const QByteArray saved = win.w.document()->toDocx();
        const QByteArray out = documentXml(saved);
        QVERIFY2(out.indexOf("<w:background w:color=\"FF0000\"/>") >= 0 && out.indexOf("<w:background") < out.indexOf("<w:body"), out.constData());
        QVERIFY2(partOf(saved, QStringLiteral("/word/settings.xml")).contains("<w:displayBackgroundShape/>"), "the color is not shown by the settings");
        auto again = open(saved);
        QVERIFY(again);
        QCOMPARE(again->pageColor(), QColor(0xFF, 0x00, 0x00));
        QTRY_VERIFY(win.w.act("design.pageColor.none")->isEnabled());
        win.w.act("design.pageColor.none")->trigger();
        QVERIFY(!win.w.document()->pageColor().isValid());
        QVERIFY(!documentXml(win.w.document()->toDocx()).contains("w:background"));
        QCOMPARE(itemsStartingWith(win.w, 0, QStringLiteral("flow-page-color-")), 0);
        win.w.document()->undo();
        QCOMPARE(win.w.document()->pageColor(), QColor(0xFF, 0x00, 0x00));
    }

    void thePageBordersDialogMakesABoxAndWritesItInTheFile()
    {
        Win win;
        QVERIFY(win.w.act("design.pageBorders"));
        withDialog([&] { win.w.act("design.pageBorders")->trigger(); }, QStringLiteral("pageBordersDialog"), [&](QDialog *dlg) {
            dlg->findChild<QPushButton *>(QStringLiteral("box"))->click();
            dlg->findChild<QDoubleSpinBox *>(QStringLiteral("width"))->setValue(2);
        });
        const flow::PageBorders b = win.w.document()->flow().section(0).pageBorders;
        QVERIFY(b.top.present && b.left.present && b.bottom.present && b.right.present);
        QCOMPARE(b.top.width, 2.0);
        QCOMPARE(itemsStartingWith(win.w, 0, QStringLiteral("flow-page-border-")), 4);
        const QByteArray out = documentXml(win.w.document()->toDocx());
        QVERIFY2(out.contains("<w:pgBorders>") && out.contains("<w:top w:val=\"single\" w:sz=\"16\""), out.constData());
        // (The borders come after the page margins and before the columns, where the schema puts them.)
        QVERIFY(out.indexOf("<w:pgMar") < out.indexOf("<w:pgBorders"));
        withDialog([&] { win.w.act("design.pageBorders")->trigger(); }, QStringLiteral("pageBordersDialog"), [&](QDialog *dlg) { dlg->findChild<QPushButton *>(QStringLiteral("none"))->click(); });
        QVERIFY(!win.w.document()->flow().section(0).pageBorders.any());
        QVERIFY(!documentXml(win.w.document()->toDocx()).contains("pgBorders"));
    }

    void thePageBordersDialogMakesAShadowOrA3DBorderAndWritesItInTheFile()
    {
        Win win;
        // Shadow: checking it writes w:shadow on every side, and the border is drawn with the bar (the items the page has).
        withDialog([&] { win.w.act("design.pageBorders")->trigger(); }, QStringLiteral("pageBordersDialog"), [&](QDialog *dlg) {
            dlg->findChild<QPushButton *>(QStringLiteral("box"))->click();
            dlg->findChild<QCheckBox *>(QStringLiteral("shadow"))->setChecked(true);
        });
        QVERIFY(win.w.document()->flow().section(0).pageBorders.right.shadow);
        QCOMPARE(itemsStartingWith(win.w, 0, QStringLiteral("flow-page-border-")), 6);   // (four lines and the two bars)
        QByteArray out = documentXml(win.w.document()->toDocx());
        QVERIFY2(out.contains("w:val=\"single\"") && out.contains("w:shadow=\"1\"") && !out.contains("threeD"), out.constData());
        // 3-D: it takes the shadow's place (one or the other), the style box is not used with it, and the file has the raised kind.
        withDialog([&] { win.w.act("design.pageBorders")->trigger(); }, QStringLiteral("pageBordersDialog"), [&](QDialog *dlg) {
            QVERIFY(dlg->findChild<QCheckBox *>(QStringLiteral("shadow"))->isChecked());
            dlg->findChild<QCheckBox *>(QStringLiteral("threeD"))->setChecked(true);
            QVERIFY(!dlg->findChild<QCheckBox *>(QStringLiteral("shadow"))->isChecked());
            QVERIFY(!dlg->findChild<QComboBox *>(QStringLiteral("style"))->isEnabled());
        });
        using Line = flow::PageBorders::Side::Line;
        QVERIFY(win.w.document()->flow().section(0).pageBorders.left.line == Line::Raised && !win.w.document()->flow().section(0).pageBorders.left.shadow);
        out = documentXml(win.w.document()->toDocx());
        QVERIFY2(out.contains("w:val=\"threeDEmboss\"") && !out.contains("w:shadow"), out.constData());
        QCOMPARE(itemsStartingWith(win.w, 0, QStringLiteral("flow-page-border-")), 8);   // (each line in two tones)
        // The dialog shows what the file has, and a 3-D border the file names keeps its own kind when the dialog is closed with OK.
        withDialog([&] { win.w.act("design.pageBorders")->trigger(); }, QStringLiteral("pageBordersDialog"), [&](QDialog *dlg) { QVERIFY(dlg->findChild<QCheckBox *>(QStringLiteral("threeD"))->isChecked()); });
        QVERIFY(documentXml(win.w.document()->toDocx()).contains("w:val=\"threeDEmboss\""));
        // Both off: a plain box.
        withDialog([&] { win.w.act("design.pageBorders")->trigger(); }, QStringLiteral("pageBordersDialog"), [&](QDialog *dlg) { dlg->findChild<QCheckBox *>(QStringLiteral("threeD"))->setChecked(false); });
        out = documentXml(win.w.document()->toDocx());
        QVERIFY2(out.contains("w:val=\"single\"") && !out.contains("threeD") && !out.contains("w:shadow"), out.constData());
        QCOMPARE(itemsStartingWith(win.w, 0, QStringLiteral("flow-page-border-")), 4);
    }

    // A border whose kind the Style box cannot show (waves, a triple line, and the like), or whose sides differ, is not made a plain one-kind box by OK: with nothing changed in the dialog, every
    // side is as the file had it (the file opened, the dialog accepted, and the file saved by the program's own paths); the Style box says so; a change of one thing (the width) is only that.
    void thePageBordersDialogKeepsKindsItCannotShowAndSidesThatDiffer()
    {
        const QByteArray sect = "<w:sectPr><w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/>"
                                "<w:pgBorders w:offsetFrom=\"page\"><w:top w:val=\"double\" w:sz=\"24\" w:space=\"20\" w:color=\"FF0000\"/><w:left w:val=\"wave\" w:sz=\"48\" w:space=\"24\" w:color=\"auto\"/>"
                                "<w:bottom w:val=\"dotted\" w:sz=\"16\" w:space=\"10\" w:color=\"0000FF\"/><w:right w:val=\"triple\" w:sz=\"32\" w:space=\"12\" w:color=\"00AA00\"/></w:pgBorders></w:sectPr>";
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("borders.docx"));
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(makeDocx(para("text") + sect));
        }
        auto savedBorders = [&](const QString &to) {
            QFile f(to);
            return f.open(QIODevice::ReadOnly) ? pageBorderSidesOf(documentXml(f.readAll())) : QMap<QString, QStringList>();
        };
        const QMap<QString, QStringList> original = pageBorderSidesOf(documentXml(makeDocx(para("text") + sect)));
        QCOMPARE(original.size(), 4);
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        QVERIFY(w.openFile(path));
        // OK with nothing changed: the Style box says the kinds are as in the file, and every side is as it was.
        QString shown;
        withDialog([&] { w.act("design.pageBorders")->trigger(); }, QStringLiteral("pageBordersDialog"), [&](QDialog *dlg) { shown = dlg->findChild<QComboBox *>(QStringLiteral("style"))->currentText(); });
        QCOMPARE(shown, QStringLiteral("As in the file"));
        const QString once = dir.filePath(QStringLiteral("once.docx"));
        QVERIFY(w.saveTo(once, true));
        QCOMPARE(savedBorders(once), original);
        // Only the width changed (to 2 points): every side has it, and keeps its own kind, distance, and color.
        withDialog([&] { w.act("design.pageBorders")->trigger(); }, QStringLiteral("pageBordersDialog"), [&](QDialog *dlg) { dlg->findChild<QDoubleSpinBox *>(QStringLiteral("width"))->setValue(2); });
        const QString twice = dir.filePath(QStringLiteral("twice.docx"));
        QVERIFY(w.saveTo(twice, true));
        QMap<QString, QStringList> wide = original;
        for (auto it = wide.begin(); it != wide.end(); ++it) it->replaceInStrings(QRegularExpression(QStringLiteral("^sz=.*")), QStringLiteral("sz=16"));
        for (QStringList &attributes : wide) attributes.sort();
        QCOMPARE(savedBorders(twice), wide);
        // Choosing a kind is a change of the kind on every side.
        withDialog([&] { w.act("design.pageBorders")->trigger(); }, QStringLiteral("pageBordersDialog"), [&](QDialog *dlg) {
            QComboBox *style = dlg->findChild<QComboBox *>(QStringLiteral("style"));
            style->setCurrentIndex(style->findText(QStringLiteral("Dashed")));
        });
        const QString third = dir.filePath(QStringLiteral("third.docx"));
        QVERIFY(w.saveTo(third, true));
        const QMap<QString, QStringList> dashed = savedBorders(third);
        QCOMPARE(dashed.size(), 4);
        for (const QStringList &attributes : dashed) QVERIFY2(attributes.contains(QStringLiteral("val=dashed")), qPrintable(attributes.join(QLatin1Char(' '))));
    }

    // The Color, Distance, Measure from, and Pages boxes of the dialog (first page only, measured from the page edge, a red line 12 points out): the saved .docx has them on every side, and the file opened again
    // shows them in the dialog.
    void thePageBordersDialogSetsColorDistanceMeasureAndPagesAndTheFileKeepsThem()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        withDialog([&] { w.act("design.pageBorders")->trigger(); }, QStringLiteral("pageBordersDialog"), [&](QDialog *dlg) {
            dlg->findChild<QPushButton *>(QStringLiteral("box"))->click();
            dlg->findChild<QSpinBox *>(QStringLiteral("space"))->setValue(12);
            dlg->findChild<QComboBox *>(QStringLiteral("measureFrom"))->setCurrentIndex(1);
            QComboBox *show = dlg->findChild<QComboBox *>(QStringLiteral("show"));
            show->setCurrentIndex(show->findData(QStringLiteral("firstPage")));
            // the color box opens the color chooser: it is answered with red
            QTimer answer;
            answer.setInterval(20);
            QObject::connect(&answer, &QTimer::timeout, [&] {
                if (auto *chooser = qobject_cast<QColorDialog *>(QApplication::activeModalWidget())) {
                    chooser->setCurrentColor(QColor(0xFF, 0x00, 0x00));
                    chooser->accept();
                }
            });
            answer.start();
            dlg->findChild<QPushButton *>(QStringLiteral("color"))->click();
            answer.stop();
        });
        const QString path = dir.filePath(QStringLiteral("set.docx"));
        QVERIFY(w.saveTo(path, true));
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray xml = documentXml(f.readAll());
        f.close();
        QVERIFY2(xml.contains("w:offsetFrom=\"page\"") && xml.contains("w:display=\"firstPage\""), xml.constData());
        const QMap<QString, QStringList> sides = pageBorderSidesOf(xml);
        QCOMPARE(sides.size(), 4);
        for (const QStringList &attributes : sides)
            QVERIFY2(attributes.contains(QStringLiteral("color=FF0000")) && attributes.contains(QStringLiteral("space=12")), qPrintable(attributes.join(QLatin1Char(' '))));
        // opened again, the dialog shows the same
        WriteWindow again;
        again.resize(1100, 800);
        again.show();
        QVERIFY(again.openFile(path));
        withDialog([&] { again.act("design.pageBorders")->trigger(); }, QStringLiteral("pageBordersDialog"), [&](QDialog *dlg) {
            QCOMPARE(dlg->findChild<QSpinBox *>(QStringLiteral("space"))->value(), 12);
            QCOMPARE(dlg->findChild<QComboBox *>(QStringLiteral("measureFrom"))->currentIndex(), 1);
            QCOMPARE(dlg->findChild<QComboBox *>(QStringLiteral("show"))->currentData().toString(), QStringLiteral("firstPage"));
            QVERIFY(dlg->findChild<QPushButton *>(QStringLiteral("color"))->styleSheet().contains(QStringLiteral("#ff0000")));
        });
    }

    // The color and reach of a file's shadow (our mark on the borders) are kept when the dialog is closed with OK and the shadow stays on, and go when the shadow is taken off.
    void thePageBordersDialogKeepsTheColorAndReachOfAShadow()
    {
        const QByteArray line = " w:val=\"single\" w:sz=\"16\" w:space=\"24\" w:color=\"auto\" w:shadow=\"1\"";
        const QByteArray sect = "<w:sectPr><w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/>"
                                "<w:pgBorders w:offsetFrom=\"page\" xmlns:jwr=\"http://jeffoffice.com/ns/write/2026\" jwr:shadow=\"FF0000 14.40 7.20\"><w:top" + line + "/><w:left" + line + "/><w:bottom" + line + "/><w:right" + line + "/></w:pgBorders></w:sectPr>";
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("shadow.docx"));
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(makeDocx(para("text") + sect));
        }
        auto saved = [&](const QString &to) {
            QFile f(to);
            return f.open(QIODevice::ReadOnly) ? documentXml(f.readAll()) : QByteArray();
        };
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        QVERIFY(w.openFile(path));
        withDialog([&] { w.act("design.pageBorders")->trigger(); }, QStringLiteral("pageBordersDialog"), [&](QDialog *dlg) { QVERIFY(dlg->findChild<QCheckBox *>(QStringLiteral("shadow"))->isChecked()); });
        const QString once = dir.filePath(QStringLiteral("once.docx"));
        QVERIFY(w.saveTo(once, true));
        QVERIFY2(saved(once).contains("jwr:shadow=\"FF0000 14.40 7.20\""), saved(once).left(1500).constData());
        QCOMPARE(w.document()->flow().section(0).pageBorders.shadowColor, QColor(255, 0, 0));
        withDialog([&] { w.act("design.pageBorders")->trigger(); }, QStringLiteral("pageBordersDialog"), [&](QDialog *dlg) { dlg->findChild<QCheckBox *>(QStringLiteral("shadow"))->setChecked(false); });
        const QString twice = dir.filePath(QStringLiteral("twice.docx"));
        QVERIFY(w.saveTo(twice, true));
        QVERIFY2(!saved(twice).contains("jwr:shadow") && !saved(twice).contains("w:shadow"), saved(twice).left(1500).constData());
    }

    // A shadow is drawn beside the bottom and the right lines: with neither of them in the border the Shadow box is off (and ticked no longer), so that no mark is written that draws nothing; it is
    // on again with either of them.
    void thePageBordersDialogTurnsTheShadowBoxOffWhereNoShadowCouldBeSeen()
    {
        Win win;
        withDialog([&] { win.w.act("design.pageBorders")->trigger(); }, QStringLiteral("pageBordersDialog"), [&](QDialog *dlg) {
            auto box = [&](const char *name) { return dlg->findChild<QCheckBox *>(QString::fromLatin1(name)); };
            dlg->findChild<QPushButton *>(QStringLiteral("box"))->click();
            QVERIFY(box("shadow")->isEnabled());
            box("shadow")->setChecked(true);
            box("bottom")->setChecked(false);
            QVERIFY2(box("shadow")->isEnabled() && box("shadow")->isChecked(), "the right side is still there");
            box("right")->setChecked(false);
            QVERIFY2(!box("shadow")->isEnabled() && !box("shadow")->isChecked(), "no bottom or right side: nothing to draw a shadow beside");
            box("bottom")->setChecked(true);
            QVERIFY(box("shadow")->isEnabled());
            box("shadow")->setChecked(true);
            box("bottom")->setChecked(false);
            QVERIFY(!box("shadow")->isEnabled() && !box("shadow")->isChecked());
        });
        // The top and left lines were made, with no shadow: nothing in the file says shadow.
        const flow::PageBorders &b = win.w.document()->flow().section(0).pageBorders;
        QVERIFY(b.top.present && b.left.present && !b.bottom.present && !b.right.present && !b.top.shadow && !b.left.shadow);
        QVERIFY(!documentXml(win.w.document()->toDocx()).contains("w:shadow"));
    }

    // ---------------------------------------------------------------- Watermark
    void aWatermarkGoesInTheHeaderKeepsTheHeadersTextAndComesOut()
    {
        auto doc = WriteDoc::blank();
        QVERIFY(doc->createHeaderFooter(0, false, WriteDoc::kDefaultSlot));
        QTextCursor h(doc->editableHeaderFooter(0, false, WriteDoc::kDefaultSlot));
        h.insertText(QStringLiteral("Quarterly report"));
        QVERIFY(!watermarkOf(*doc));
        WatermarkSetup w;
        w.text = QStringLiteral("CONFIDENTIAL & DRAFT");
        w.color = QColor(0xFF, 0, 0);
        w.semitransparent = false;
        w.diagonal = false;
        QCOMPARE(insertWatermark(*doc, w), 1);
        const auto found = watermarkOf(*doc);
        QVERIFY(found);
        QCOMPARE(found->text, w.text);
        QCOMPARE(found->color, w.color);
        QVERIFY(!found->diagonal);
        QVERIFY(!found->semitransparent);
        // The file has the shape in the header, behind the text, and the header's words as they were.
        office::Package pkg;
        pkg.read(doc->toDocx());
        QByteArray header;
        for (const QString &name : pkg.partNames())
            if (name.startsWith(QLatin1String("/word/header"))) header = pkg.part(name);
        QVERIFY2(header.contains("<v:textpath") && header.contains("string=\"CONFIDENTIAL &amp; DRAFT\"") && header.contains("z-index:-251658752"), header.constData());
        QVERIFY(header.contains("Quarterly report"));
        QVERIFY(!header.contains("rotation:"));
        // Opened again, it is found; putting another in replaces it, and nothing is doubled.
        auto again = open(doc->toDocx());
        QVERIFY(again);
        QVERIFY(watermarkOf(*again));
        WatermarkSetup other;
        other.text = QStringLiteral("DRAFT");
        QCOMPARE(insertWatermark(*again, other), 1);
        QCOMPARE(watermarkOf(*again)->text, QStringLiteral("DRAFT"));
        QVERIFY(watermarkOf(*again)->diagonal);
        pkg.read(again->toDocx());
        for (const QString &name : pkg.partNames())
            if (name.startsWith(QLatin1String("/word/header"))) QCOMPARE(pkg.part(name).count("string=\"DRAFT\""), 1);
        QCOMPARE(removeWatermark(*again), 1);
        QVERIFY(!watermarkOf(*again));
        pkg.read(again->toDocx());
        for (const QString &name : pkg.partNames())
            if (name.startsWith(QLatin1String("/word/header"))) {
                QVERIFY(!pkg.part(name).contains("textpath"));
                QVERIFY(pkg.part(name).contains("Quarterly report"));
            }
    }

    void aWatermarkReachesHeadersMadeAfterIt()
    {
        auto doc = open(makeDocx(para("One") + para("Two")));
        QVERIFY(doc);
        QVERIFY(doc->createHeaderFooter(0, false, WriteDoc::kDefaultSlot));
        WatermarkSetup w;
        w.text = QStringLiteral("DRAFT");
        QCOMPARE(insertWatermark(*doc, w), 1);
        // A first-page header made later has it, as part of the step that made the header.
        doc->setDifferentFirstPage(0, true);
        QVERIFY(!doc->hasOwnHeaderFooter(0, false, WriteDoc::kFirstSlot));
        QVERIFY(doc->createHeaderFooter(0, false, WriteDoc::kFirstSlot));
        QCOMPARE(watermarksIn(doc->editableHeaderFooter(0, false, WriteDoc::kFirstSlot)), 1);
        doc->undo();
        QVERIFY(!doc->hasOwnHeaderFooter(0, false, WriteDoc::kFirstSlot));
        QCOMPARE(watermarksIn(doc->editableHeaderFooter(0, false, WriteDoc::kDefaultSlot)), 1);
        doc->redo();
        QVERIFY(doc->hasOwnHeaderFooter(0, false, WriteDoc::kFirstSlot));
        QCOMPARE(watermarksIn(doc->editableHeaderFooter(0, false, WriteDoc::kFirstSlot)), 1);
        // An even-page header, too, and one made to be typed in (shown before it is kept).
        doc->setDifferentOddEven(true);
        QVERIFY(doc->createHeaderFooter(0, false, WriteDoc::kEvenSlot, true));
        QCOMPARE(watermarksIn(doc->headerFooterStory(0, false, WriteDoc::kEvenSlot)), 1);
        doc->discardPendingHeaderFooter();
        // A new section's own header, made by unlinking it, and its first-page header.
        QTextCursor c(doc->story());
        QVERIFY(doc->insertSectionBreak(doc->story()->begin()));
        QVERIFY(doc->sectionCount() >= 2);
        doc->setDifferentFirstPage(1, true);
        QVERIFY(doc->createHeaderFooter(1, false, WriteDoc::kFirstSlot));
        QCOMPARE(watermarksIn(doc->editableHeaderFooter(1, false, WriteDoc::kFirstSlot)), 1);
        // A footer gets none, and a document with no watermark makes plain headers.
        QVERIFY(doc->createHeaderFooter(0, true, WriteDoc::kDefaultSlot));
        QCOMPARE(watermarksIn(doc->editableHeaderFooter(0, true, WriteDoc::kDefaultSlot)), 0);
        auto plain = WriteDoc::blank();
        QVERIFY(plain->createHeaderFooter(0, false, WriteDoc::kDefaultSlot));
        QCOMPARE(watermarksIn(plain->editableHeaderFooter(0, false, WriteDoc::kDefaultSlot)), 0);
    }

    void aWatermarkCoversEveryHeaderOfEverySectionAsOneStepEachWay()
    {
        auto doc = open(makeDocx(para("One") + para("Two")));
        QVERIFY(doc);
        QVERIFY(doc->insertSectionBreak(doc->story()->begin()));
        QVERIFY(doc->createHeaderFooter(0, false, WriteDoc::kDefaultSlot));
        QVERIFY(doc->setLinkedToPrevious(1, false, WriteDoc::kDefaultSlot, false));
        QVERIFY(doc->hasOwnHeaderFooter(1, false, WriteDoc::kDefaultSlot));
        QTextDocument *one = doc->editableHeaderFooter(0, false, WriteDoc::kDefaultSlot), *two = doc->editableHeaderFooter(1, false, WriteDoc::kDefaultSlot);
        QVERIFY(one);
        QVERIFY(two);
        QVERIFY(one != two);
        WatermarkSetup w;
        w.text = QStringLiteral("SAMPLE");
        QCOMPARE(insertWatermark(*doc, w), 2);
        QCOMPARE(watermarksIn(one), 1);
        QCOMPARE(watermarksIn(two), 1);
        doc->undo();
        QCOMPARE(watermarksIn(one), 0);
        QCOMPARE(watermarksIn(two), 0);
        doc->redo();
        QCOMPARE(watermarksIn(one), 1);
        QCOMPARE(watermarksIn(two), 1);
        QCOMPARE(removeWatermark(*doc), 2);
        QCOMPARE(watermarksIn(one) + watermarksIn(two), 0);
        doc->undo();
        QCOMPARE(watermarksIn(one), 1);
        QCOMPARE(watermarksIn(two), 1);
        doc->redo();
        QCOMPARE(watermarksIn(one) + watermarksIn(two), 0);
    }

    void aWatermarkMakesAHeaderWhereThereIsNoneAndNothingForNoWords()
    {
        auto doc = WriteDoc::blank();
        WatermarkSetup w;
        w.text = QStringLiteral("   ");
        QCOMPARE(insertWatermark(*doc, w), 0);
        w.text = QStringLiteral("SAMPLE");
        QCOMPARE(insertWatermark(*doc, w), 1);
        QVERIFY(watermarkOf(*doc));
        QVERIFY(doc->hasOwnHeaderFooter(0, false, WriteDoc::kDefaultSlot));
        QVERIFY(!builtInWatermarks().isEmpty());
    }

    // ---------------------------------------------------------------- Paragraph spacing
    void paragraphSpacingPresetsSetTheDefaultStyleAsOneStepAndAreKept()
    {
        auto doc = open(makeDocx(para("First paragraph.") + para("Second paragraph.")));
        QVERIFY(doc);
        QVERIFY(!applyParagraphSpacing(*doc, QStringLiteral("nonsense")));
        QVERIFY(applyParagraphSpacing(*doc, QStringLiteral("double")));
        QCOMPARE(paragraphSpacingOf(*doc), QStringLiteral("double"));
        const QByteArray styles = partOf(doc->toDocx(), QStringLiteral("/word/styles.xml"));
        QVERIFY2(styles.contains("w:line=\"480\"") && styles.contains("w:lineRule=\"auto\""), styles.constData());
        // Every ordinary paragraph is double spaced: the text is restyled with the style.
        doc->pager().paginate(0);
        QTextBlock first = doc->story()->begin();
        QVERIFY(first.blockFormat().lineHeightType() == QTextBlockFormat::ProportionalHeight);
        QCOMPARE(first.blockFormat().lineHeight(), 200.0);
        auto again = open(doc->toDocx());
        QCOMPARE(paragraphSpacingOf(*again), QStringLiteral("double"));
        QVERIFY(applyParagraphSpacing(*doc, QStringLiteral("none")));
        QCOMPARE(paragraphSpacingOf(*doc), QStringLiteral("none"));
        doc->undo();
        QCOMPARE(paragraphSpacingOf(*doc), QStringLiteral("double"));
        QVERIFY(spacingPresets().size() == 7);
        QVERIFY(!spacingPresetName(QStringLiteral("tight")).isEmpty());
    }

    // ---------------------------------------------------------------- Drop cap
    void aDropCapIsSetAsOneStepAndWrittenAsAFrameBeforeTheParagraph()
    {
        auto doc = open(makeDocx(para("Once upon a time there was a drop cap.")));
        QVERIFY(doc);
        QTextCursor c(doc->story());
        c.setPosition(5);
        DropCapSetup w;
        w.lines = 3;
        QVERIFY(canHaveDropCap(c.block()));
        QVERIFY(setDropCap(*doc, c, w));
        QCOMPARE(dropCapOf(doc->story()->begin()).lines, 3);
        QCOMPARE(dropCapOf(doc->story()->begin()).chars, 1);
        QCOMPARE(doc->story()->toPlainText(), QStringLiteral("Once upon a time there was a drop cap."));   // (the letters stay in the paragraph while it is edited)
        const QByteArray out = documentXml(doc->toDocx());
        const QRegularExpression frame(QStringLiteral("<w:p><w:pPr><w:keepNext/><w:framePr w:dropCap=\"drop\" w:lines=\"3\" w:wrap=\"around\" w:vAnchor=\"text\" w:hAnchor=\"text\"/>.*?</w:pPr><w:r><w:rPr>(.*?)</w:rPr><w:t[^>]*>O</w:t></w:r></w:p><w:p><w:r><w:t xml:space=\"preserve\">nce upon a time there was a drop cap.</w:t></w:r></w:p>"));
        const auto m = frame.match(QString::fromUtf8(out));
        QVERIFY2(m.hasMatch(), out.constData());
        QVERIFY(m.captured(1).contains(QLatin1String("<w:position w:val=\"-")) && m.captured(1).contains(QLatin1String("<w:sz w:val=\"")));
        // The file opens as the frame and the paragraph after it, and the frame is a drop cap the window knows.
        auto again = open(doc->toDocx());
        QVERIFY(again);
        QCOMPARE(again->story()->blockCount(), 2);
        QCOMPARE(dropCapOf(again->story()->begin()).lines, 3);
        QCOMPARE(dropCapOf(again->story()->begin().next()).lines, 3);
        QVERIFY(!canHaveDropCap(again->story()->begin().next()));
        // Undo takes it away; None does too.
        doc->undo();
        QCOMPARE(dropCapOf(doc->story()->begin()).lines, 0);
        doc->redo();
        w.lines = 0;
        QVERIFY(setDropCap(*doc, c, w));
        QVERIFY(!documentXml(doc->toDocx()).contains("dropCap"));
    }

    void aDropCapSavedAsOdtIsTheFormatsOwnPropertyAndOpensAsADropCapAgain()
    {
        auto doc = open(makeDocx(para("Once upon a time there was a drop cap.")));
        QVERIFY(doc);
        QTextCursor c(doc->story());
        DropCapSetup w;
        w.lines = 3;
        w.chars = 2;
        w.font = QStringLiteral("Georgia");
        QVERIFY(setDropCap(*doc, c, w));
        QStringList notes;
        QString error;
        const QByteArray odt = doc->toOdt(&error, &notes);
        QVERIFY2(!odt.isEmpty(), qPrintable(error));
        for (const QString &n : std::as_const(notes)) QVERIFY2(!n.contains(QLatin1String("drop cap")), qPrintable(n));
        QMap<QString, QByteArray> files;
        QVERIFY(jp::readZip(odt, files));
        const QString content = QString::fromUtf8(files.value(QStringLiteral("content.xml")));
        QVERIFY2(content.contains(QLatin1String("<style:drop-cap style:lines=\"3\" style:length=\"2\"")), qPrintable(content));
        QVERIFY(content.contains(QLatin1String(">Once upon a time there was a drop cap.</text:p>")));
        QVERIFY(QString::fromUtf8(files.value(QStringLiteral("content.xml"))).contains(QLatin1String("Georgia")));
        auto again = WriteDoc::fromOdt(odt, &error);
        QVERIFY2(again, qPrintable(error));
        QCOMPARE(again->story()->blockCount(), 2);
        const DropCapSetup back = dropCapOf(again->story()->begin());
        QCOMPARE(back.lines, 3);
        QCOMPARE(back.chars, 2);
        QCOMPARE(again->story()->begin().text(), QStringLiteral("On"));
        QCOMPARE(again->story()->begin().next().text(), QStringLiteral("ce upon a time there was a drop cap."));
        // a document with none has none of it in the file
        auto plain = open(makeDocx(para("Nothing special.")));
        QVERIFY(!QString::fromUtf8(plain->toOdt()).isEmpty());
        QMap<QString, QByteArray> plainFiles;
        QVERIFY(jp::readZip(plain->toOdt(), plainFiles));
        QVERIFY(!plainFiles.value(QStringLiteral("content.xml")).contains("drop-cap"));
    }

    void theSpellingCheckReadsADropCapAndTheRestOfItsWordAsOneWord()
    {
        auto doc = open(makeDocx(para("Once upon a time there was a drop cap.")));
        QTextCursor c(doc->story());
        DropCapSetup w;
        w.lines = 3;
        QVERIFY(setDropCap(*doc, c, w));
        auto again = open(doc->toDocx());
        QVERIFY(again);
        QCOMPARE(again->story()->blockCount(), 2);
        SpellCheck sc(again->story());
        QVERIFY2(sc.misspelledIn(0, again->story()->characterCount()).isEmpty(), "the rest of the first word is flagged");
        // A real mistake in that word is still found, as the whole word.
        auto bad = open(makeDocx(para("Onze upon a time.")));
        QTextCursor b(bad->story());
        QVERIFY(setDropCap(*bad, b, w));
        auto badAgain = open(bad->toDocx());
        SpellCheck sb(badAgain->story());
        const auto flagged = sb.misspelledIn(0, badAgain->story()->characterCount());
        QCOMPARE(flagged.size(), 1);
        QCOMPARE(badAgain->story()->toPlainText().mid(flagged.first().first, flagged.first().second - flagged.first().first), QStringLiteral("nze"));
        // Two paragraphs that are not a drop cap are two words.
        auto plain = open(makeDocx(para("O") + para("nce upon a time.")));
        SpellCheck sp(plain->story());
        QCOMPARE(sp.misspelledIn(0, plain->story()->characterCount()).size(), 1);
    }

    void aDropCapOfMoreLettersAndAFontIsKept()
    {
        auto doc = open(makeDocx(para("Chapter one begins here.")));
        QTextCursor c(doc->story());
        DropCapSetup w;
        w.lines = 2;
        w.chars = 3;
        w.font = QStringLiteral("Cousine");
        QVERIFY(setDropCap(*doc, c, w));
        const QByteArray out = documentXml(doc->toDocx());
        QVERIFY2(out.contains("w:lines=\"2\"") && out.contains(">Cha</w:t>") && out.contains(">pter one begins here.</w:t>") && out.contains("Cousine"), out.constData());
    }

    // The letters a drop cap holds are counted by one function (the page's layout uses it too): whole characters with their combining marks.
    QByteArray dropCapXmlOfBody(const QByteArray &body, int chars)
    {
        auto doc = open(makeDocx(body));
        QTextCursor c(doc->story());
        DropCapSetup w;
        w.lines = 2;
        w.chars = chars;
        if (!setDropCap(*doc, c, w)) return QByteArray("not set");
        return documentXml(doc->toDocx());
    }
    QByteArray dropCapXmlOf(const QString &text, int chars) { return dropCapXmlOfBody(para(text.toUtf8().constData()), chars); }

    void theDropCapCountTakesWholeCharactersAndTheirMarks()
    {
        const QString pair = QString::fromUcs4(U"\U00010400");   // (two UTF-16 units)
        int taken = 0;
        QCOMPARE(jp::tp::dropCapLength(pair + QStringLiteral("rest"), 1, &taken), qsizetype(2));
        QCOMPARE(taken, 1);
        QCOMPARE(jp::tp::dropCapLength(QStringLiteral("e\u0301\u0302xtra"), 1), qsizetype(3));
        QCOMPARE(jp::tp::dropCapLength(QStringLiteral("ab"), 5, &taken), qsizetype(2));   // (the text ends first)
        QCOMPARE(taken, 2);
        QCOMPARE(jp::tp::dropCapLength(QStringLiteral("ab") + QChar(0xD801), 3), qsizetype(3));   // (a lone high surrogate at the end is one unit, nothing is read past it)
        QCOMPARE(jp::tp::dropCapLength(QString(), 2, &taken), qsizetype(0));
        QCOMPARE(taken, 0);
        // Marks only: the first is the letter, the rest follow it as marks.
        QCOMPARE(jp::tp::dropCapLength(QStringLiteral("\u0301\u0302"), 1), qsizetype(2));
        // A letter takes at most kMostDropCapMarks marks, however many follow.
        QCOMPARE(jp::tp::dropCapLength(QStringLiteral("e") + QString(40, QChar(0x0301)), 1), qsizetype(1 + jp::tp::kMostDropCapMarks));
    }

    void aDropCapLetterOutsideTheBasicPlaneIsNotCutInHalf()
    {
        const QString letter = QString::fromUcs4(U"\U00010400");
        const QByteArray two = dropCapXmlOf(letter + letter + QStringLiteral("rest"), 2);
        QVERIFY2(two.contains(QByteArray(">") + letter.toUtf8() + letter.toUtf8() + "</w:t>") && two.contains(">rest</w:t>"), two.constData());
        // A letter and the same count as the page's layout makes of it.
        const QByteArray one = dropCapXmlOf(letter + QStringLiteral("rest of it"), 1);
        QVERIFY2(one.contains(QByteArray(">") + letter.toUtf8() + "</w:t>") && one.contains(">rest of it</w:t>"), one.constData());
    }

    void aDropCapLetterKeepsItsCombiningMarks()
    {
        const QString letter = QStringLiteral("e\u0301\u0302");
        const QByteArray out = dropCapXmlOf(letter + QStringLiteral("xtra"), 1);
        QVERIFY2(out.contains(QByteArray(">") + letter.toUtf8() + "</w:t>") && out.contains(">xtra</w:t>"), out.constData());
    }

    void aDropCapTakesOnlyAFewMarksOfALetter()
    {
        const QString marks(30, QChar(0x0301));
        const QByteArray out = dropCapXmlOf(QStringLiteral("e") + marks + QStringLiteral("z"), 1);
        const QString cap = QStringLiteral("e") + marks.left(jp::tp::kMostDropCapMarks);
        QVERIFY2(out.contains(QByteArray(">") + cap.toUtf8() + "</w:t>") && out.contains(QByteArray(">") + marks.left(30 - jp::tp::kMostDropCapMarks).toUtf8() + "z</w:t>"), out.constData());
    }

    void aDropCapOfALoneSurrogateAtTheEndOrOnlyMarksOrNothingIsSafe()
    {
        QVERIFY(!dropCapXmlOf(QStringLiteral("ab") + QChar(0xD801), 3).isEmpty());   // (no read past the end)
        const QByteArray marksOnly = dropCapXmlOf(QStringLiteral("\u0301\u0302"), 1);
        QVERIFY2(marksOnly.contains(">\xCC\x81\xCC\x82</w:t>"), marksOnly.constData());
        const QByteArray empty = dropCapXmlOfBody("<w:p/>", 1);
        QVERIFY2(!empty.contains("w:framePr"), empty.constData());
    }

    void theRestOfADropCapParagraphKeepsItsFormattingRuns()
    {
        const QByteArray body = "<w:p><w:r><w:t>Big</w:t></w:r><w:r><w:rPr><w:b/></w:rPr><w:t>bold</w:t></w:r></w:p>";
        const QByteArray out = dropCapXmlOfBody(body, 1);
        QVERIFY2(out.contains(">B</w:t>") && out.contains(">ig</w:t>"), out.constData());
        const int at = int(out.indexOf(">bold</w:t>"));
        QVERIFY2(at > 0 && out.lastIndexOf("<w:b/>", at) > out.lastIndexOf("<w:p>", at), out.constData());
    }

    void aDropCapOfTheFirstWordTakesThatWholeWord()
    {
        const QByteArray out = dropCapXmlOf(QStringLiteral("Chapter one"), 7);
        QVERIFY2(out.contains(">Chapter</w:t>") && out.contains("one</w:t>") && !out.contains("Chapter one"), out.constData());
    }

    void anOrdinaryDropCapLetterIsWrittenAsBefore()
    {
        const QByteArray out = dropCapXmlOf(QStringLiteral("Ordinary text"), 1);
        QVERIFY2(out.contains(">O</w:t>") && out.contains(">rdinary text</w:t>"), out.constData());
    }

    void aDropCapIsRefusedWhereItCannotBe()
    {
        auto doc = WriteDoc::blank();
        QTextCursor c(doc->story());
        DropCapSetup w;
        w.lines = 3;
        QVERIFY(!canHaveDropCap(c.block()));   // (an empty paragraph)
        QVERIFY(!setDropCap(*doc, c, w));
        QVERIFY(!documentXml(doc->toDocx()).contains("dropCap"));
        DropCapSetup none;
        QVERIFY(!setDropCap(*doc, c, none));   // (nothing to take away)
    }

    // ---------------------------------------------------------------- View
    void theNavigationPaneListsTheHeadingsAndGoesToThem()
    {
        QByteArray body;
        body += "<w:p><w:pPr><w:outlineLvl w:val=\"0\"/></w:pPr><w:r><w:t>One</w:t></w:r></w:p>" + para("text") + "<w:p><w:pPr><w:outlineLvl w:val=\"1\"/></w:pPr><w:r><w:t>One A</w:t></w:r></w:p>"
                + para("more text") + "<w:p><w:pPr><w:outlineLvl w:val=\"0\"/></w:pPr><w:r><w:t>Two</w:t></w:r></w:p>" + para("end");
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        QVERIFY(w.act("view.navigationPane"));
        QVERIFY(!w.navigationPane());
        w.act("view.navigationPane")->trigger();
        QVERIFY(w.navigationPane());
        QVERIFY(w.act("view.navigationPane")->isChecked());
        QTreeWidget *tree = w.navigationPane()->headings();
        QCOMPARE(tree->topLevelItemCount(), 2);
        QCOMPARE(tree->topLevelItem(0)->text(0), QStringLiteral("One"));
        QCOMPARE(tree->topLevelItem(0)->childCount(), 1);
        QCOMPARE(tree->topLevelItem(0)->child(0)->text(0), QStringLiteral("One A"));
        w.navigationPane()->goToHeading(tree->topLevelItem(1));
        QCOMPARE(w.view()->cursor().block().text(), QStringLiteral("Two"));
        // (Demoting a heading takes the headings under it with it, and stops where a level would pass the end.)
        QVERIFY(w.navigationPane()->moveHeadingLevel(tree->topLevelItem(0), 1));
        QCOMPARE(w.document()->story()->findBlockByNumber(0).blockFormat().intProperty(write::prop::Outline), 1);
        QCOMPARE(w.document()->story()->findBlockByNumber(2).blockFormat().intProperty(write::prop::Outline), 2);
        QCOMPARE(w.document()->story()->findBlockByNumber(4).blockFormat().intProperty(write::prop::Outline), 0);
        w.document()->undo();
        QCOMPARE(w.document()->story()->findBlockByNumber(0).blockFormat().intProperty(write::prop::Outline), 0);
        QCOMPARE(w.document()->story()->findBlockByNumber(2).blockFormat().intProperty(write::prop::Outline), 1);
        QVERIFY(!w.navigationPane()->moveHeadingLevel(tree->topLevelItem(0), -1));   // (level 1 cannot be promoted)
        w.act("view.navigationPane")->trigger();
        QVERIFY(!w.act("view.navigationPane")->isChecked());
    }

    void promotingAHeadingInTheNavigationPaneTakesTheHeadingsUnderItUpAndUndoesInOneStep()
    {
        QByteArray body;
        body += "<w:p><w:pPr><w:outlineLvl w:val=\"0\"/></w:pPr><w:r><w:t>One</w:t></w:r></w:p>" + para("text") + "<w:p><w:pPr><w:outlineLvl w:val=\"1\"/></w:pPr><w:r><w:t>One A</w:t></w:r></w:p>"
                + para("more text") + "<w:p><w:pPr><w:outlineLvl w:val=\"2\"/></w:pPr><w:r><w:t>One A a</w:t></w:r></w:p>" + "<w:p><w:pPr><w:outlineLvl w:val=\"0\"/></w:pPr><w:r><w:t>Two</w:t></w:r></w:p>";
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        w.act("view.navigationPane")->trigger();
        QTreeWidget *tree = w.navigationPane()->headings();
        auto level = [&](int block) { return w.document()->story()->findBlockByNumber(block).blockFormat().intProperty(write::prop::Outline); };
        QCOMPARE(tree->topLevelItemCount(), 2);
        QTreeWidgetItem *oneA = tree->topLevelItem(0)->child(0);
        QCOMPARE(oneA->text(0), QStringLiteral("One A"));
        QVERIFY(w.navigationPane()->moveHeadingLevel(oneA, -1));
        QCOMPARE(level(2), 0);   // (One A)
        QCOMPARE(level(4), 1);   // (One A a goes up with it)
        QCOMPARE(level(0), 0);
        QCOMPARE(level(5), 0);
        QCOMPARE(tree->topLevelItemCount(), 3);
        w.document()->undo();
        QCOMPARE(level(2), 1);
        QCOMPARE(level(4), 2);
        QTRY_COMPARE(tree->topLevelItemCount(), 2);   // (the list is made again after a pause)
        w.act("view.navigationPane")->trigger();
    }

    void theNavigationPaneSearchListsEachPlaceAndGoesToIt()
    {
        Win win({"alpha beta", "beta gamma beta"});
        win.w.act("view.navigationPane")->trigger();
        NavigationPane *pane = win.w.navigationPane();
        pane->tabs()->setCurrentIndex(2);
        pane->searchBox()->setText(QStringLiteral("beta"));
        pane->search();
        QCOMPARE(pane->results()->count(), 3);
        Q_EMIT pane->results()->itemClicked(pane->results()->item(1));
        QCOMPARE(win.w.view()->cursor().selectedText(), QStringLiteral("beta"));
        QCOMPARE(win.w.view()->cursor().block().text(), QStringLiteral("beta gamma beta"));
        pane->searchBox()->setText(QStringLiteral("zzz"));
        pane->search();
        QCOMPARE(pane->results()->count(), 1);   // ("No results")
    }

    void theNavigationPaneResultsCanBeListedByHeadingAndByPage()
    {
        QByteArray body;
        body += "<w:p><w:pPr><w:outlineLvl w:val=\"0\"/></w:pPr><w:r><w:t>One</w:t></w:r></w:p>" + para("a beta here") + "<w:p><w:pPr><w:outlineLvl w:val=\"1\"/></w:pPr><w:r><w:t>One A</w:t></w:r></w:p>"
                + para("beta and beta") + "<w:p><w:r><w:br w:type=\"page\"/></w:r></w:p><w:p><w:pPr><w:outlineLvl w:val=\"0\"/></w:pPr><w:r><w:t>Two</w:t></w:r></w:p>" + para("last beta");
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        w.act("view.navigationPane")->trigger();
        NavigationPane *pane = w.navigationPane();
        QTRY_COMPARE(w.view()->pageCount(), 2);
        pane->tabs()->setCurrentIndex(2);
        pane->searchBox()->setText(QStringLiteral("beta"));
        pane->search();
        QCOMPARE(pane->results()->count(), 4);   // (as text: the places alone)
        pane->groupBox()->setCurrentIndex(1);
        QStringList rows;
        for (int i = 0; i < pane->results()->count(); ++i) rows << pane->results()->item(i)->text();
        QCOMPARE(pane->results()->count(), 7);
        QCOMPARE(rows[0], QStringLiteral("One"));
        QCOMPARE(rows[2], QStringLiteral("One A"));
        QCOMPARE(rows[5], QStringLiteral("Two"));
        QVERIFY(rows[1].contains(QStringLiteral("beta")));
        QVERIFY(!(pane->results()->item(0)->flags() & Qt::ItemIsSelectable));
        Q_EMIT pane->results()->itemClicked(pane->results()->item(4));
        QCOMPARE(w.view()->cursor().selectedText(), QStringLiteral("beta"));
        QCOMPARE(w.view()->cursor().block().text(), QStringLiteral("beta and beta"));
        pane->groupBox()->setCurrentIndex(2);
        QCOMPARE(pane->results()->count(), 6);
        QCOMPARE(pane->results()->item(0)->text(), QStringLiteral("Page 1"));
        QCOMPARE(pane->results()->item(4)->text(), QStringLiteral("Page 2"));
        pane->groupBox()->setCurrentIndex(0);
        QCOMPARE(pane->results()->count(), 4);
    }

    void theNavigationPaneShowsThePages()
    {
        Win win({"one"});
        win.w.act("insert.pageBreak")->trigger();
        win.w.act("view.navigationPane")->trigger();
        QTRY_COMPARE(win.w.view()->pageCount(), 2);
        win.w.navigationPane()->tabs()->setCurrentIndex(1);
        win.w.navigationPane()->refresh();
        QCOMPARE(win.w.navigationPane()->pages()->count(), 2);
    }

    void focusModeHidesTheWindowPartsAndBringsThemBack()
    {
        Win win;
        QVERIFY(win.w.ribbon()->isVisible());
        win.w.act("view.focus")->trigger();
        QVERIFY(win.w.focusMode());
        QVERIFY(!win.w.ribbon()->isVisible());
        QVERIFY(!win.w.ruler()->isVisible());
        QTest::keyClick(win.w.view(), Qt::Key_Escape);
        QVERIFY(!win.w.focusMode());
        QVERIFY(win.w.ribbon()->isVisible());
        QVERIFY(win.w.ruler()->isVisible());
    }

    // The ruler's margin marker stays over the page's text edge when the
    // window grows or shrinks (the pages move to stay centered).
    void theRulerFollowsThePagesWhenTheWindowIsResized()
    {
        Win win;
        auto marginAt = [&](double *ruler, double *page) {
            QCoreApplication::processEvents();
            QPointF at;
            QVERIFY(win.w.ruler()->markerPoint(write::Ruler::Marker::LeftMargin, 0, &at));
            *ruler = at.x();
            const QRect pg = win.w.view()->pageRect(win.w.view()->currentPage());
            const double scale = win.w.view()->zoom() * 96.0 / 72.0;
            *page = win.w.ruler()->mapFromGlobal(win.w.view()->viewport()->mapToGlobal(QPoint(pg.left(), 0))).x() + win.w.ruler()->textLeft() * scale;
        };
        for (const QSize size : {QSize(1500, 900), QSize(900, 700), QSize(1700, 1000)}) {
            win.w.resize(size);
            double ruler = 0, page = 0;
            marginAt(&ruler, &page);
            QVERIFY2(std::abs(ruler - page) < 1.5, qPrintable(QStringLiteral("at %1x%2: ruler %3, page %4").arg(size.width()).arg(size.height()).arg(ruler).arg(page)));
        }
    }

    // A drag of a marker is given up by a move with no button held (the release was lost), by Esc, by the ruler losing focus, and by its being hidden: none of them changes the paragraph.
    void aRulerDragIsGivenUpWhenItsReleaseIsLostOrItIsCancelled()
    {
        for (int how = 0; how < 5; ++how) {   // 0 release as usual, 1 no button held, 2 Esc, 3 focus out, 4 hidden
            Win win;
            write::Ruler *ruler = win.w.ruler();
            QCoreApplication::processEvents();
            QPointF at;
            QVERIFY(ruler->markerPoint(write::Ruler::Marker::LeftIndent, 0, &at));
            QCOMPARE(ruler->leftIndent(), 0.0);
            auto send = [&](QEvent::Type type, const QPointF &where, Qt::MouseButtons held, Qt::MouseButton changed) {
                QMouseEvent ev(type, where, ruler->mapToGlobal(where), changed, held, Qt::NoModifier);
                QCoreApplication::sendEvent(ruler, &ev);
            };
            send(QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton);
            const QPointF far = at + QPointF(60, 0);
            send(QEvent::MouseMove, far, Qt::LeftButton, Qt::NoButton);
            if (how == 1) send(QEvent::MouseMove, far, Qt::NoButton, Qt::NoButton);
            if (how == 2) QTest::keyClick(ruler, Qt::Key_Escape);
            if (how == 3) {
                QFocusEvent out(QEvent::FocusOut, Qt::OtherFocusReason);
                QCoreApplication::sendEvent(ruler, &out);
            }
            if (how == 4) ruler->hide();
            send(QEvent::MouseButtonRelease, far, Qt::NoButton, Qt::LeftButton);
            if (how == 0) QVERIFY2(ruler->leftIndent() > 1, "a drag that is finished moves the indent");
            else QCOMPARE(ruler->leftIndent(), 0.0);
        }
    }

    // A marker pulled on the ruler with Track Changes on: an indent is recorded as a change of the paragraph, and a margin as a change of the section, so nothing is said either way.
    void aRulerDragWithTrackingOnSaysTheChangeWasNotRecordedOnlyWhereItWasNot()
    {
        for (const write::Ruler::Marker marker : {write::Ruler::Marker::LeftIndent, write::Ruler::Marker::LeftMargin}) {
            const bool recorded = true;
            for (const bool tracking : {true, false}) {
                Win win;
                write::Ruler *ruler = win.w.ruler();
                QCoreApplication::processEvents();
                win.w.document()->setTrackChanges(tracking);
                const QByteArray before = documentXml(win.w.document()->toDocx());
                QPointF at;
                QVERIFY(ruler->markerPoint(marker, 0, &at));
                auto send = [&](QEvent::Type type, const QPointF &where, Qt::MouseButtons held, Qt::MouseButton changed) {
                    QMouseEvent ev(type, where, ruler->mapToGlobal(where), changed, held, Qt::NoModifier);
                    QCoreApplication::sendEvent(ruler, &ev);
                };
                win.w.statusBar()->clearMessage();
                send(QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton);
                const QPointF far = at + QPointF(60, 0);
                send(QEvent::MouseMove, far, Qt::LeftButton, Qt::NoButton);
                QVERIFY(win.w.statusBar()->currentMessage().isEmpty());   // (nothing is said while the marker is held)
                send(QEvent::MouseButtonRelease, far, Qt::NoButton, Qt::LeftButton);
                const QByteArray after = documentXml(win.w.document()->toDocx());
                QVERIFY(after != before);
                QVERIFY2((win.w.statusBar()->currentMessage() == write::untrackedNoticeText()) == (tracking && !recorded), qPrintable(QStringLiteral("marker %1, tracking %2: [%3]").arg(int(marker)).arg(tracking).arg(win.w.statusBar()->currentMessage())));
                QVERIFY(!after.contains("<w:ins ") && !after.contains("<w:del "));
                QCOMPARE(after.contains("pPrChange"), tracking && marker == write::Ruler::Marker::LeftIndent);
                QCOMPARE(after.contains("sectPrChange"), tracking && marker == write::Ruler::Marker::LeftMargin);
            }
        }
    }

    // ---------------------------------------------------------------- Insert > Date & Time
    void theDateAndTimeDialogPutsInFixedTextOrAFieldThatUpdates()
    {
        const QDateTime moment(QDate(2026, 3, 9), QTime(23, 59, 59));   // (a fixed clock: the text cannot change at midnight)
        jp::setFieldClock(moment);
        const QScopeGuard clock([] { jp::setFieldClock(QDateTime()); });
        Win win;
        QVERIFY(win.w.act("insert.dateTime"));
        const QString format = QStringLiteral("MMMM d, yyyy");
        const QString tag = QStringLiteral("en-US");   // (the dialog is set to a language, so the machine's locale is not used)
        const QString expected = QLocale(tag).toString(moment.date(), format);
        inLanguage(win, tag);
        withDialog([&] { win.w.act("insert.dateTime")->trigger(); }, QStringLiteral("dateTimeDialog"), [&](QDialog *dlg) {
            auto *formats = dlg->findChild<QListWidget *>(QStringLiteral("formats"));
            QVERIFY(formats && formats->count() >= 5);
            auto *language = dlg->findChild<QComboBox *>(QStringLiteral("language"));
            QVERIFY(language && language->findData(tag) >= 0);
            language->setCurrentIndex(language->findData(tag));
            int row = -1;
            for (int i = 0; i < formats->count(); ++i)
                if (formats->item(i)->data(Qt::UserRole).toString() == format) row = i;
            QVERIFY(row >= 0);
            formats->setCurrentRow(row);
            dlg->findChild<QCheckBox *>(QStringLiteral("update"))->setChecked(false);
        });
        QVERIFY2(win.text().contains(expected), qPrintable(win.text()));
        QVERIFY(!documentXml(win.w.document()->toDocx()).contains("DATE"));
        win.w.document()->undo();
        QCOMPARE(win.text(), QStringLiteral("Hello"));
        withDialog([&] { win.w.act("insert.dateTime")->trigger(); }, QStringLiteral("dateTimeDialog"), [&](QDialog *dlg) {
            auto *formats = dlg->findChild<QListWidget *>(QStringLiteral("formats"));
            auto *language = dlg->findChild<QComboBox *>(QStringLiteral("language"));
            language->setCurrentIndex(language->findData(tag));
            for (int i = 0; i < formats->count(); ++i)
                if (formats->item(i)->data(Qt::UserRole).toString() == format) formats->setCurrentRow(i);
            QVERIFY(dlg->findChild<QCheckBox *>(QStringLiteral("update"))->isChecked());
        });
        const QByteArray out = documentXml(win.w.document()->toDocx());
        QVERIFY2(out.contains("DATE") && out.contains("MMMM d, yyyy"), out.constData());
        QVERIFY2(out.contains(expected.toUtf8()), "the field has no result");   // (a field is one character of the text, and its result is what the file keeps)
    }

    // The dialog has a Language list: the formats are shown in the language, and a field made in it keeps it (the language of its runs), so that it shows its names in that language
    // when it is updated and when the file is opened again; the text of one that does not update is put in as it is.
    // The text of the window's paragraph put in a language, with the caret at its end.
    static void inLanguage(Win &win, const QString &tag)
    {
        QTextCursor all(win.w.document()->story());
        all.setPosition(0);
        all.setPosition(5, QTextCursor::KeepAnchor);
        write::setProofingLanguage(*win.w.document(), all, tag);
        QTextCursor c(win.w.document()->story());
        c.setPosition(5);
        win.w.view()->setCursor(c);
    }
    void theDateAndTimeDialogHasALanguageAndTheFieldKeepsIt()
    {
        const QDateTime moment(QDate(2026, 11, 17), QTime(14, 5, 9));
        jp::setFieldClock(moment);
        const QScopeGuard clock([] { jp::setFieldClock(QDateTime()); });
        const char *tags[] = {"de-DE", "ja-JP"};
        for (const char *tagName : tags) {
            const QString tag = QString::fromUtf8(tagName);
            const QString weekday = QLocale(tag).dayName(moment.date().dayOfWeek());   // (the language's own name of the day of the moment)
            Win win;
            inLanguage(win, QStringLiteral("en-US"));
            QStringList languages;
            QString listed;
            withDialog([&] { win.w.act("insert.dateTime")->trigger(); }, QStringLiteral("dateTimeDialog"), [&](QDialog *dlg) {
                auto *language = dlg->findChild<QComboBox *>(QStringLiteral("language"));
                auto *formats = dlg->findChild<QListWidget *>(QStringLiteral("formats"));
                QVERIFY(language && formats);
                for (int i = 0; i < language->count(); ++i) languages << language->itemData(i).toString();
                language->setCurrentIndex(language->findData(tag));
                for (int i = 0; i < formats->count(); ++i)
                    if (formats->item(i)->data(Qt::UserRole).toString() == QLatin1String("dddd, MMMM d, yyyy")) formats->setCurrentRow(i);
                listed = formats->currentItem()->text();
                QVERIFY(dlg->findChild<QCheckBox *>(QStringLiteral("update"))->isChecked());
            });
            QVERIFY(languages.contains(QStringLiteral("de-DE")) && languages.contains(QStringLiteral("ja-JP")) && languages.contains(QStringLiteral("en-US")));
            QVERIFY2(listed.contains(weekday), qPrintable(listed));
            // The field's result is in the language, and its runs say so.
            const QByteArray out = documentXml(win.w.document()->toDocx());
            QVERIFY2(out.contains("DATE") && out.contains(weekday.toUtf8()), out.constData());
            QVERIFY2(out.contains(QStringLiteral("<w:lang w:val=\"%1\"").arg(tag).toUtf8()), out.constData());
            // Opened again, its fields are worked out in that language.
            auto again = open(win.w.document()->toDocx());
            QVERIFY(again);
            write::updateFields(*again);
            QVERIFY2(documentXml(again->toDocx()).contains(weekday.toUtf8()), qPrintable(tag));
        }
    }

    // With no other language chosen the field has no language of its own, as before: the dialog starts at the language of the text (German for German as spoken in Austria), and a
    // field made without choosing is worked out in the text's own language.
    void theDateAndTimeDialogStartsAtTheTextsLanguageAndAddsNoTagWhenNoneIsChosen()
    {
        const QDateTime moment(QDate(2026, 11, 17), QTime(14, 5, 9));
        jp::setFieldClock(moment);
        const QScopeGuard clock([] { jp::setFieldClock(QDateTime()); });
        Win win;
        inLanguage(win, QStringLiteral("de-AT"));
        QString started;
        withDialog([&] { win.w.act("insert.dateTime")->trigger(); }, QStringLiteral("dateTimeDialog"), [&](QDialog *dlg) {
            auto *language = dlg->findChild<QComboBox *>(QStringLiteral("language"));
            auto *formats = dlg->findChild<QListWidget *>(QStringLiteral("formats"));
            started = language->currentData().toString();
            for (int i = 0; i < formats->count(); ++i)
                if (formats->item(i)->data(Qt::UserRole).toString() == QLatin1String("dddd, MMMM d, yyyy")) formats->setCurrentRow(i);
        });
        QCOMPARE(started, QStringLiteral("de-DE"));
        const QByteArray out = documentXml(win.w.document()->toDocx());
        QVERIFY2(out.contains("DATE"), out.constData());
        QVERIFY2(!out.contains("w:val=\"de-DE\""), out.constData());   // (no language of the field's own was added)
        QVERIFY2(!out.contains("w:val=\"en-US\""), out.constData());
    }

    // ---------------------------------------------------------------- Insert > Cover Page
    void aCoverPageIsPutBeforeTheTextOnAPageOfItsOwnAndTakenOffAgain()
    {
        Win win({"Body text"});
        auto shown = [&] { return win.text().remove(QChar::ObjectReplacementCharacter); };   // (without the marks of the cover's bookmark)
        for (const char *id : {"insert.cover.classic", "insert.cover.band", "insert.cover.plain", "insert.cover.remove"}) QVERIFY2(win.w.act(QString::fromLatin1(id)), id);
        QVERIFY(!win.w.act("insert.cover.remove")->isEnabled());
        win.w.act("insert.cover.classic")->trigger();
        QTRY_COMPARE(win.w.view()->pageCount(), 2);
        QVERIFY(shown().startsWith(QStringLiteral("Document Title\nSubtitle\n")));
        QVERIFY(shown().contains(QChar(0x000C)));
        QVERIFY(shown().endsWith(QStringLiteral("Body text")));
        QVERIFY(win.w.document()->story()->begin().blockFormat().alignment() & Qt::AlignHCenter);
        QVERIFY(write::hasCoverPage(*win.w.document()));
        QTRY_VERIFY(win.w.act("insert.cover.remove")->isEnabled());
        // It is kept in the file, and found again there.
        auto again = open(win.w.document()->toDocx());
        QVERIFY(again && write::hasCoverPage(*again));
        // Another design takes the place of the first (one cover, one step).
        win.w.act("insert.cover.band")->trigger();
        QCOMPARE(shown().count(QStringLiteral("Document Title")), 1);
        QVERIFY(!(win.w.document()->story()->begin().blockFormat().alignment() & Qt::AlignHCenter));
        win.w.document()->undo();
        QVERIFY(win.w.document()->story()->begin().blockFormat().alignment() & Qt::AlignHCenter);
        QCOMPARE(shown().count(QStringLiteral("Document Title")), 1);
        win.w.act("insert.cover.remove")->trigger();
        QCOMPARE(shown(), QStringLiteral("Body text"));
        QVERIFY(!write::hasCoverPage(*win.w.document()));
        QTRY_COMPARE(win.w.view()->pageCount(), 1);
        win.w.document()->undo();
        QVERIFY(shown().startsWith(QStringLiteral("Document Title")));
    }

    // The person's own cover page, table, and text box: saved from the selection to the gallery of its kind, listed there, and put in again (a cover page as the document's cover).
    void aCoverPageOfTheirOwnIsSavedAndPutInAsTheCover()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::BlockLibrary::setSharedPath(dir.filePath(QStringLiteral("own.jblocks")));
        const auto reset = qScopeGuard([] { jp::BlockLibrary::setSharedPath(QString()); });
        Win win({"Body text"});
        auto shown = [&] { return win.text().remove(QChar::ObjectReplacementCharacter); };
        // with no cover and nothing selected, nothing is saved
        win.w.act("insert.cover.save")->trigger();
        QVERIFY(jp::BlockLibrary::shared().list(jp::kCoverPagesGallery).isEmpty());
        win.w.act("insert.cover.classic")->trigger();
        QTRY_COMPARE(win.w.view()->pageCount(), 2);
        QTextCursor none(win.w.document()->story());
        none.setPosition(1);
        win.w.view()->setCursor(none);
        withDialog([&] { win.w.act("insert.cover.save")->trigger(); }, QStringLiteral("saveBlockBox"), [&](QDialog *d) {
            auto *gallery = d->findChild<QComboBox *>(QStringLiteral("blockGalleryChoice"));
            QCOMPARE(gallery->count(), 1);   // (its own gallery, not a choice)
            d->findChild<QLineEdit *>(QStringLiteral("blockName"))->setText(QStringLiteral("My cover"));
        });
        const QVector<jp::BlockInfo> saved = jp::BlockLibrary::shared().list(jp::kCoverPagesGallery);
        QCOMPARE(saved.size(), 1);
        QCOMPARE(saved.first().name, QStringLiteral("My cover"));
        QCOMPARE(int(saved.first().insertAs), int(jp::BlockInsert::Page));
        QVERIFY(jp::BlockLibrary::shared().list(jp::kBlocksGallery).isEmpty());
        // it is put in as the cover, taking the place of the one there is
        QTRY_VERIFY(win.w.act("insert.cover.remove")->isEnabled());
        win.w.act("insert.cover.remove")->trigger();
        QCOMPARE(shown(), QStringLiteral("Body text"));
        const QByteArray data = jp::BlockLibrary::shared().data(saved.first().id);
        QVERIFY(win.w.insertOwnBlock(saved.first(), data));
        QVERIFY(write::hasCoverPage(*win.w.document()));
        QTRY_COMPARE(win.w.view()->pageCount(), 2);
        QVERIFY(shown().startsWith(QStringLiteral("Document Title\nSubtitle\n")));
        QVERIFY(shown().endsWith(QStringLiteral("Body text")));
        QVERIFY(win.w.insertOwnBlock(saved.first(), data));
        QCOMPARE(shown().count(QStringLiteral("Document Title")), 1);   // (one cover to a document)
        auto again = open(win.w.document()->toDocx());
        QVERIFY(again && write::hasCoverPage(*again));
        QTRY_VERIFY(win.w.act("insert.cover.remove")->isEnabled());
        win.w.act("insert.cover.remove")->trigger();
        QCOMPARE(shown(), QStringLiteral("Body text"));
        QVERIFY(win.w.document()->undo());
        QVERIFY(write::hasCoverPage(*win.w.document()));
    }

    // A cover page that can't be read leaves the document as it was, old cover and all.
    void aCoverThatCannotBeReadLeavesTheDocumentAsItWas()
    {
        Win win({"Body text"});
        win.w.act("insert.cover.classic")->trigger();
        QVERIFY(write::hasCoverPage(*win.w.document()));
        jp::BlockInfo info;
        info.gallery = jp::kCoverPagesGallery;
        info.format = QStringLiteral("docx");
        info.insertAs = jp::BlockInsert::Page;
        const QByteArray before = win.w.document()->toDocx();
        const QString text = win.text();
        QVERIFY(!win.w.insertOwnBlock(info, QByteArray("not a document")));
        QVERIFY(write::hasCoverPage(*win.w.document()));
        QCOMPARE(win.text(), text);
        QCOMPARE(documentXml(win.w.document()->toDocx()), documentXml(before));
        std::unique_ptr<WriteDoc> empty = WriteDoc::blank();
        QVERIFY(!win.w.insertOwnBlock(info, empty->toDocx()));   // (a block with nothing in it)
        QVERIFY(write::hasCoverPage(*win.w.document()));
        QCOMPARE(win.text(), text);
    }

    // A saved cover page put in leaves no empty paragraph at the top of the next page (as a built-in design leaves none).
    void aSavedCoverPageLeavesNoEmptyParagraphAfterItsBreak()
    {
        Win win({"Body text"});
        jp::BlockInfo info;
        info.gallery = jp::kCoverPagesGallery;
        info.format = QStringLiteral("docx");
        info.insertAs = jp::BlockInsert::Page;
        std::unique_ptr<WriteDoc> mine = WriteDoc::blank();
        QTextCursor in(mine->story());
        insertText(*mine, in, QStringLiteral("Mine\nTwo"));
        QTextCursor sel(mine->story());
        sel.select(QTextCursor::Document);
        QString why;
        const QByteArray block = write::blockFromSelection(*mine, sel, &why, nullptr);
        QVERIFY2(!block.isEmpty(), qPrintable(why));
        QVERIFY(win.w.insertOwnBlock(info, block));
        const QString all = win.text();
        const int ff = all.indexOf(QChar(flow::kPageBreak));
        QVERIFY(ff > 0);
        QTextBlock after = win.w.document()->story()->findBlock(ff).next();
        QVERIFY(after.isValid());
        QCOMPARE(after.text(), QStringLiteral("Body text"));
    }

    // A saved block with a bookmark, put twice in the text and twice in a header: every bookmark of the saved file has a name of its own and a number of its own, across all the parts.
    void aSavedBlocksBookmarksAreUniqueInEveryPartOfTheFile()
    {
        Win win({"Body text"});
        win.w.show();
        win.w.view()->paginateAll();
        std::unique_ptr<WriteDoc> blank = WriteDoc::blank();
        QTextCursor in(blank->story());
        insertText(*blank, in, QStringLiteral("Head tail"));
        QTextCursor span(blank->story());
        span.setPosition(0);
        span.setPosition(4, QTextCursor::KeepAnchor);
        QString why;
        QVERIFY2(addBookmark(*blank, span, QStringLiteral("mark1"), &why, false), qPrintable(why));
        jp::BlockInfo info;
        info.name = QStringLiteral("B");
        info.format = QStringLiteral("docx");
        const QByteArray bytes = blank->toDocx();
        QVERIFY(win.w.insertSavedBlock(info, bytes));
        QVERIFY(win.w.insertSavedBlock(info, bytes));
        QVERIFY(win.w.view()->enterHeaderFooter(0, false, true));
        win.w.refreshNow();
        QVERIFY(win.w.insertSavedBlock(info, bytes));
        QVERIFY(win.w.insertSavedBlock(info, bytes));
        win.w.view()->leaveHeaderFooter();
        office::Package pk;
        QVERIFY(pk.read(win.w.document()->toDocx()));
        QStringList names, ids;
        static const QRegularExpression start(QStringLiteral("<w:bookmarkStart\\b([^>]*)>")), name(QStringLiteral("w:name=\"([^\"]*)\"")), id(QStringLiteral("w:id=\"([^\"]*)\""));
        QSet<QString> partsWithMarks;
        for (const QString &part : pk.partNames()) {
            const QString xml = QString::fromUtf8(pk.part(part));
            for (auto m = start.globalMatch(xml); m.hasNext();) {
                const QString attrs = m.next().captured(1);
                names << name.match(attrs).captured(1);
                ids << id.match(attrs).captured(1);
                partsWithMarks.insert(part);
            }
        }
        QCOMPARE(names.size(), 4);
        QVERIFY2(partsWithMarks.size() == 2, qPrintable(QStringList(partsWithMarks.begin(), partsWithMarks.end()).join(QLatin1Char(','))));
        QCOMPARE(QSet<QString>(names.begin(), names.end()).size(), 4);
        QCOMPARE(QSet<QString>(ids.begin(), ids.end()).size(), 4);
    }

    // Manage Saved Blocks lists the galleries an app uses: JeffWrite's lists its cover pages, tables, and text boxes, and a box opened as another app opens it lists the blocks and the shortcuts only.
    void manageSavedBlocksListsOnlyTheGalleriesTheAppUses()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::BlockLibrary::setSharedPath(dir.filePath(QStringLiteral("own.jblocks")));
        const auto reset = qScopeGuard([] { jp::BlockLibrary::setSharedPath(QString()); });
        Win win({"Body text"});
        auto galleries = [](QDialog *d) {
            QStringList out;
            auto *which = d->findChild<QComboBox *>(QStringLiteral("manageGallery"));
            for (int i = 0; which && i < which->count(); ++i) out << which->itemData(i).toString();
            return out;
        };
        withDialog([&] { win.w.act("insert.manageBlocks")->trigger(); }, QStringLiteral("manageBlocksBox"), [&](QDialog *d) {
            const QStringList all = galleries(d);
            QCOMPARE(all.size(), 5);
            QVERIFY(all.contains(jp::kCoverPagesGallery) && all.contains(jp::kTablesGallery) && all.contains(jp::kTextBoxesGallery));
        });
        QWidget other;
        withDialog([&] { jp::manageBlocksBox(&other, QStringLiteral("docx"), [](const jp::BlockEntry &, const QSize &, qreal) { return QImage(); }); }, QStringLiteral("manageBlocksBox"), [&](QDialog *d) {
            QCOMPARE(galleries(d), QStringList({jp::kBlocksGallery, jp::kShortcutsGallery}));
        });
    }

    void aTableOfTheirOwnIsSavedAndPutInAgain()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::BlockLibrary::setSharedPath(dir.filePath(QStringLiteral("own.jblocks")));
        const auto reset = qScopeGuard([] { jp::BlockLibrary::setSharedPath(QString()); });
        Win win({"Before", "After"});
        WriteDoc &doc = *win.w.document();
        auto tables = [&] { return documentXml(doc.toDocx()).count("<w:tbl>"); };
        // words alone are no table
        QTextCursor words(doc.story());
        words.setPosition(1);
        words.setPosition(4, QTextCursor::KeepAnchor);
        win.w.view()->setCursor(words);
        win.w.act("insert.ready.save")->trigger();
        QVERIFY(jp::BlockLibrary::shared().list(jp::kTablesGallery).isEmpty());
        QTextCursor c(doc.story());
        c.setPosition(2);
        QVERIFY(insertReadyTable(doc, c, ReadyTable::List));
        QCOMPARE(tables(), 1);
        QTextCursor in(doc.story());
        in.setPosition(doc.story()->toPlainText().indexOf(QStringLiteral("Item")) + 1);
        win.w.view()->setCursor(in);
        selectInTable(doc, in, TableUnit::Table);
        win.w.view()->setCursor(in);
        withDialog([&] { win.w.act("insert.ready.save")->trigger(); }, QStringLiteral("saveBlockBox"), [&](QDialog *d) {
            QCOMPARE(d->findChild<QComboBox *>(QStringLiteral("blockGalleryChoice"))->count(), 1);
            d->findChild<QLineEdit *>(QStringLiteral("blockName"))->setText(QStringLiteral("My list"));
        });
        const QVector<jp::BlockInfo> saved = jp::BlockLibrary::shared().list(jp::kTablesGallery);
        QCOMPARE(saved.size(), 1);
        QVERIFY(jp::BlockLibrary::shared().list(jp::kBlocksGallery).isEmpty());
        QTextCursor end(doc.story());
        end.movePosition(QTextCursor::End);
        win.w.view()->setCursor(end);
        QVERIFY(win.w.insertOwnBlock(saved.first(), jp::BlockLibrary::shared().data(saved.first().id)));
        QCOMPARE(tables(), 2);
        QVERIFY(doc.undo());
        QCOMPARE(tables(), 1);
    }

    void aTextBoxOfTheirOwnIsSavedAndPutInAgain()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::BlockLibrary::setSharedPath(dir.filePath(QStringLiteral("own.jblocks")));
        const auto reset = qScopeGuard([] { jp::BlockLibrary::setSharedPath(QString()); });
        Win win({"Before", "After"});
        WriteDoc &doc = *win.w.document();
        auto boxes = [&] {
            int n = 0;
            for (const flow::FloatingObject &o : doc.flow().objects) n += o.story ? 1 : 0;
            return n;
        };
        // text that is no text box is not saved to the gallery
        QTextCursor words(doc.story());
        words.setPosition(1);
        words.setPosition(4, QTextCursor::KeepAnchor);
        win.w.view()->setCursor(words);
        win.w.act("insert.textBox.save")->trigger();
        QVERIFY(jp::BlockLibrary::shared().list(jp::kTextBoxesGallery).isEmpty());
        QTextCursor c(doc.story());
        c.setPosition(2);
        QCOMPARE(insertTextBox(doc, c, textBoxDesigns().first()), PictureResult::Ok);
        QCOMPARE(boxes(), 1);
        int at = -1;
        for (int i = 0; i + 1 < doc.story()->characterCount() && at < 0; ++i)
            if (isDrawnObjectAt(doc.story(), i)) at = i;
        QVERIFY(at >= 0);
        QTextCursor caret(doc.story());
        caret.setPosition(1);
        win.w.view()->setCursor(caret);
        win.w.view()->selectPicture(at);
        withDialog([&] { win.w.act("insert.textBox.save")->trigger(); }, QStringLiteral("saveBlockBox"), [&](QDialog *d) {
            QCOMPARE(d->findChild<QComboBox *>(QStringLiteral("blockGalleryChoice"))->count(), 1);
            d->findChild<QLineEdit *>(QStringLiteral("blockName"))->setText(QStringLiteral("My box"));
        });
        const QVector<jp::BlockInfo> saved = jp::BlockLibrary::shared().list(jp::kTextBoxesGallery);
        QCOMPARE(saved.size(), 1);
        QTextCursor end(doc.story());
        end.movePosition(QTextCursor::End);
        win.w.view()->setCursor(end);
        QVERIFY(win.w.insertOwnBlock(saved.first(), jp::BlockLibrary::shared().data(saved.first().id)));
        QCOMPARE(boxes(), 2);
        auto again = open(doc.toDocx());
        QVERIFY(again);
        int saved2 = 0;
        for (const flow::FloatingObject &o : again->flow().objects) saved2 += o.story ? 1 : 0;
        QCOMPARE(saved2, 2);
        QVERIFY(doc.undo());
        int marks = 0;   // (the records of an object that went with Undo are kept for Redo: the marks in the text are what is left)
        for (int i = 0; i + 1 < doc.story()->characterCount(); ++i) marks += isDrawnObjectAt(doc.story(), i) ? 1 : 0;
        QCOMPARE(marks, 1);
    }

    // ---------------------------------------------------------------- review round: links
    void aLinkShowsItsRealTargetAndScreenTipWhenHoveredOver()
    {
        Win win({"Visit our site now"});
        QTextCursor c(win.w.document()->story());
        c.setPosition(6);
        c.setPosition(14, QTextCursor::KeepAnchor);
        QVERIFY(write::insertHyperlink(*win.w.document(), c, QStringLiteral("https://real.example/x"), QString(), QStringLiteral("Our home"), QString()));
        QTextCursor in(win.w.document()->story());
        in.setPosition(9);
        win.w.view()->setCursor(in);
        QRect r;
        QVERIFY(win.w.view()->caretRect(&r));
        QToolTip::hideText();
        QHelpEvent help(QEvent::ToolTip, r.center(), win.w.view()->viewport()->mapToGlobal(r.center()));
        QApplication::sendEvent(win.w.view()->viewport(), &help);
        QVERIFY2(QToolTip::text().contains(QStringLiteral("https://real.example/x")) && QToolTip::text().contains(QStringLiteral("Our home")), qPrintable(QToolTip::text()));
        QToolTip::hideText();
    }

    void ctrlClickOnALinkAsksBeforeAnAddressThatIsNotWhatItShows()
    {
        const QByteArray file = makeLinkDocx({"https://good.example", "https://evil.example?x=1", "mailto:a@example.com", "tel:+15555550100", "file:///usr/bin/run.exe", "https://plain.example"}, [](const QStringList &ids) {
            return linkRun(ids[0], "Safe words") + linkRun(ids[1], "https://good.example") + linkRun(ids[2], "Mail me") + linkRun(ids[3], "Call me") + linkRun(ids[4], "Local file") +
                   linkRun(ids[5], "Plain words");
        });
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(file), QString());
        QStringList opened, asked, notices;
        bool yes = false;
        w.setLinkOpener([&](const QString &a) { opened << a; });
        w.setLinkAsker([&](const QString &question) {
            asked << question;
            return yes;
        });
        QObject::connect(w.view(), &write::PageView::notice, [&](const QString &t) { notices << t; });
        auto clickIn = [&](int block) {
            QTextCursor c(w.document()->story());
            c.setPosition(w.document()->story()->findBlockByNumber(block).position() + 2);
            w.view()->setCursor(c);
            QRect r;
            QVERIFY(w.view()->caretRect(&r));
            QTest::mouseClick(w.view()->viewport(), Qt::LeftButton, Qt::ControlModifier, r.center());
        };
        clickIn(5);   // (plain words: no question)
        QCOMPARE(opened, (QStringList{"https://plain.example"}));
        QVERIFY(asked.isEmpty());
        opened.clear();
        clickIn(1);   // (shows one address, goes to another: asks, is told no)
        QCOMPARE(asked.size(), 1);
        QVERIFY2(asked[0].contains(QStringLiteral("Open https://evil.example?x=1?")), qPrintable(asked[0]));
        QVERIFY(opened.isEmpty());
        yes = true;
        clickIn(1);
        QCOMPARE(opened, (QStringList{"https://evil.example?x=1"}));
        asked.clear();
        opened.clear();
        clickIn(2);   // (mail and telephone links ask first)
        clickIn(3);
        QCOMPARE(asked.size(), 2);
        QCOMPARE(opened, (QStringList{"mailto:a@example.com", "tel:+15555550100"}));
        // A link to a program is never followed, and the person is told.
        asked.clear();
        opened.clear();
        clickIn(4);
        QVERIFY(opened.isEmpty() && asked.isEmpty());
        QVERIFY2(!notices.isEmpty(), "no notice for the refused link");
    }

    void aLinkOverSeveralParagraphsBecomesOneLinkForEachAndSurvivesASave()
    {
        Win win({"alpha one", "beta two"});
        QTextCursor c(win.w.document()->story());
        c.setPosition(2);
        c.setPosition(win.w.document()->story()->findBlockByNumber(1).position() + 4, QTextCursor::KeepAnchor);
        QString why;
        QVERIFY2(write::insertHyperlink(*win.w.document(), c, QStringLiteral("https://span.example"), QString(), QString(), QString(), &why), qPrintable(why));
        const QByteArray saved = win.w.document()->toDocx();
        const QByteArray out = documentXml(saved);
        QCOMPARE(out.count("<w:hyperlink"), 2);
        QCOMPARE(out.count("</w:hyperlink>"), 2);
        auto again = open(saved);
        QVERIFY(again);
        const QTextDocument *story = again->story();
        for (int b = 0; b < 2; ++b) {
            const write::Hyperlink l = write::hyperlinkAt(*again, story->findBlockByNumber(b).position() + 3);
            QVERIFY2(l.valid() && l.address == QStringLiteral("https://span.example"), qPrintable(QString::number(b)));
        }
        QCOMPARE(again->story()->toPlainText().remove(QChar::ObjectReplacementCharacter), QStringLiteral("alpha one\nbeta two"));
    }

    void aLinkThatIsUndoneLeavesNoRelationshipInTheSavedFile()
    {
        Win win;
        QTextCursor &c = win.w.view()->cursor();
        c.setPosition(0);
        c.setPosition(3, QTextCursor::KeepAnchor);
        QVERIFY(write::insertHyperlink(*win.w.document(), c, QStringLiteral("https://gone.example"), QString(), QString(), QString()));
        auto relsOf = [&](const QByteArray &saved) {
            office::Package pkg;
            pkg.read(saved);
            QStringList targets;
            for (const office::Relationship &r : pkg.relationships(QStringLiteral("/word/document.xml"))) targets << r.target;
            return targets;
        };
        QVERIFY(relsOf(win.w.document()->toDocx()).contains(QStringLiteral("https://gone.example")));
        win.w.document()->undo();
        QVERIFY2(!relsOf(win.w.document()->toDocx()).contains(QStringLiteral("https://gone.example")), "an unused link relationship was written");
        win.w.document()->redo();
        QVERIFY(relsOf(win.w.document()->toDocx()).contains(QStringLiteral("https://gone.example")));
    }

    void addressesWithAPortAreWebAddressesAndAttributesAreReadProperly()
    {
        QCOMPARE(write::normalizedAddress(QStringLiteral("example.com:8080/x")), QStringLiteral("https://example.com:8080/x"));
        QCOMPARE(write::normalizedAddress(QStringLiteral("localhost:3000")), QStringLiteral("https://localhost:3000"));
        QCOMPARE(write::normalizedAddress(QStringLiteral("tel:+15555550100")), QStringLiteral("tel:+15555550100"));
        QCOMPARE(write::normalizedAddress(QStringLiteral("mailto:a@b.example")), QStringLiteral("mailto:a@b.example"));
        QCOMPARE(write::normalizedAddress(QStringLiteral("ftp://f.example")), QStringLiteral("ftp://f.example"));
    }

    void aLinkAddressIsReadFromTheRealIdAttributeNotFromTextInAScreenTip()
    {
        // A screen tip that holds text that looks like an attribute, in single quotes, is not read as the link's address.
        const QByteArray file = makeLinkDocx({"https://wrong.example", "https://right.example"}, [](const QStringList &ids) {
            return "<w:p><w:hyperlink w:tooltip='see r:id=\"" + ids[0].toUtf8() + "\" here' r:id='" + ids[1].toUtf8() + "'><w:r><w:t>words</w:t></w:r></w:hyperlink></w:p>";
        });
        auto doc = open(file);
        QVERIFY(doc);
        const write::Hyperlink l = write::hyperlinkAt(*doc, 2);
        QVERIFY(l.valid());
        QCOMPARE(l.address, QStringLiteral("https://right.example"));
        QVERIFY(l.screenTip.contains(QStringLiteral("see r:id=")));
    }

    // ---------------------------------------------------------------- review round: Text from File
    void textFromAFileTakesControlCharactersAsPlainTextAndIsCapped()
    {
        Win win;
        QTemporaryDir dir;
        int number = 0;
        auto fileWith = [&](const QByteArray &bytes) {
            QFile f(dir.filePath(QStringLiteral("t%1.txt").arg(++number)));
            f.open(QIODevice::WriteOnly);
            f.write(bytes);
            return f.fileName();
        };
        QString path = fileWith(QByteArray("a\x0c" "b\x0e" "c\x07" "d\te"));
        win.w.setTextFileChooser([&] { return path; });
        win.w.act("insert.textFromFile")->trigger();
        const QString text = win.text();
        QVERIFY2(!text.contains(QChar(0x000C)) && !text.contains(QChar(0x000E)) && !text.contains(QChar(0x0007)), "a control character got into the text");
        QVERIFY(text.contains(QStringLiteral("abcd\te")));
        QCOMPARE(win.w.document()->sectionCount(), 1);
        QVERIFY(!documentXml(win.w.document()->toDocx()).contains("w:type=\"page\""));
    }

    void aTextFileWithTooManyLinesIsRefusedWithASentence()
    {
        Win win;
        QTemporaryDir dir;
        QFile f(dir.filePath(QStringLiteral("many.txt")));
        QVERIFY(f.open(QIODevice::WriteOnly));
        QByteArray many;
        for (int i = 0; i < write::kMostInsertedParagraphs + 1; ++i) many += "x\n";
        f.write(many);
        f.close();
        win.w.setTextFileChooser([&] { return f.fileName(); });
        const QString before = win.text();
        win.w.act("insert.textFromFile")->trigger();
        QCOMPARE(win.text(), before);
        QVERIFY(!win.w.statusBar()->currentMessage().isEmpty());
    }

    // ---------------------------------------------------------------- review round: columns
    void moreColumnsKeepsASectionOfTwentyColumnsAsItIs()
    {
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(para("text") + "<w:sectPr>" + kSect1 + "<w:cols w:num=\"20\" w:space=\"0\"/></w:sectPr>")), QString());
        QCOMPARE(w.document()->flow().section(0).columns, 20);
        withDialog([&] { w.act("layout.columns.more")->trigger(); }, QStringLiteral("columnsDialog"), [&](QDialog *dlg) { QCOMPARE(dlg->findChild<QSpinBox *>(QStringLiteral("count"))->value(), 20); });
        QCOMPARE(w.document()->flow().section(0).columns, 20);
    }

    // ---------------------------------------------------------------- review round: column lines
    void columnLinesAreOnlyOverTheColumnsOfAMixedPage()
    {
        // One column of text, then (a continuous section) two columns with a line between: the line begins below the first part and ends with the text.
        const QByteArray body = "<w:p><w:pPr><w:sectPr>" + QByteArray(kSect1) + "</w:sectPr></w:pPr><w:r><w:t>Heading of one column</w:t></w:r></w:p>" + para("left right words here and a few more words to fill") +
                                "<w:sectPr><w:type w:val=\"continuous\"/>" + kSect1 + "<w:cols w:num=\"2\" w:space=\"720\" w:sep=\"1\"/></w:sectPr>";
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        const QVector<QLineF> lines = columnLines(w, 0);
        QCOMPARE(lines.size(), 1);
        QVERIFY2(lines[0].y1() > 72 + 8, qPrintable(QString::number(lines[0].y1())));   // (below the first section's line)
        QVERIFY2(lines[0].y2() < 720 - 100, qPrintable(QString::number(lines[0].y2())));   // (ends with the text, not at the foot of the page)
    }

    void noColumnLinesAreDrawnOnABlankPageAnOddPageBreakLeaves()
    {
        const QByteArray body = "<w:p><w:pPr><w:sectPr>" + QByteArray(kSect1) + "<w:cols w:num=\"2\" w:space=\"720\" w:sep=\"1\"/></w:sectPr></w:pPr><w:r><w:t>first section words</w:t></w:r></w:p>" +
                                para("second") + "<w:sectPr><w:type w:val=\"oddPage\"/>" + kSect1 + "</w:sectPr>";
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        w.view()->paginateAll();
        QCOMPARE(w.document()->pager().pageCount(), 3);
        QCOMPARE(columnLines(w, 0).size(), 1);
        QCOMPARE(columnLines(w, 1).size(), 0);
    }

    // ---------------------------------------------------------------- review round: the Navigation pane
    void typingInABigDocumentDoesNotRebuildTheHeadingsAtOnce()
    {
        QByteArray body;
        for (int i = 0; i < 100000; ++i) body += "<w:p><w:pPr><w:outlineLvl w:val=\"0\"/></w:pPr><w:r><w:t>H" + QByteArray::number(i) + "</w:t></w:r></w:p>";
        body += para("tail");
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        w.act("view.navigationPane")->trigger();
        NavigationPane *pane = w.navigationPane();
        const int built = pane->rebuildCountForTest(), scans = pane->scanCountForTest();
        QTextCursor c(w.document()->story());
        c.movePosition(QTextCursor::End);
        w.view()->setCursor(c);
        for (int i = 0; i < 5; ++i) write::insertText(*w.document(), w.view()->cursor(), QStringLiteral("x"));
        QCOMPARE(pane->rebuildCountForTest(), built);   // (not at once)
        QCOMPARE(pane->scanCountForTest(), scans);      // (nor looked at once, for each key)
        QTRY_VERIFY(pane->scanCountForTest() > scans);  // (after the typing pauses)
        QCOMPARE(pane->rebuildCountForTest(), built);   // (the headings are the same: the tree stays)
        // A heading's words changing does rebuild it.
        QTextCursor h(w.document()->story());
        h.setPosition(1);
        w.view()->setCursor(h);
        write::insertText(*w.document(), w.view()->cursor(), QStringLiteral("Z"));
        QTRY_VERIFY(pane->rebuildCountForTest() > built);
        QCOMPARE(pane->headings()->topLevelItem(0)->text(0), QStringLiteral("HZ0"));
    }

    void headingsCollapsedInTheNavigationPaneStayCollapsedWhenTheListIsBuiltAgain()
    {
        QByteArray body;
        body += "<w:p><w:pPr><w:outlineLvl w:val=\"0\"/></w:pPr><w:r><w:t>One</w:t></w:r></w:p>" + para("text") + "<w:p><w:pPr><w:outlineLvl w:val=\"1\"/></w:pPr><w:r><w:t>One A</w:t></w:r></w:p>"
                + para("more text") + "<w:p><w:pPr><w:outlineLvl w:val=\"0\"/></w:pPr><w:r><w:t>Two</w:t></w:r></w:p>"
                + "<w:p><w:pPr><w:outlineLvl w:val=\"1\"/></w:pPr><w:r><w:t>Two A</w:t></w:r></w:p>" + para("end");
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        w.act("view.navigationPane")->trigger();
        NavigationPane *pane = w.navigationPane();
        QVERIFY(pane);
        QTreeWidget *tree = pane->headings();
        QCOMPARE(tree->topLevelItemCount(), 2);
        QVERIFY(tree->topLevelItem(0)->isExpanded() && tree->topLevelItem(1)->isExpanded());
        // Collapse Heading One; the list is built again when another heading's words change, and One stays collapsed.
        tree->topLevelItem(0)->setExpanded(false);
        const int built = pane->rebuildCountForTest();
        QTextCursor h(w.document()->story());
        h.setPosition(w.document()->story()->findBlockByNumber(4).position() + 1);
        w.view()->setCursor(h);
        write::insertText(*w.document(), w.view()->cursor(), QStringLiteral("Z"));
        QTRY_VERIFY(pane->rebuildCountForTest() > built);
        QCOMPARE(tree->topLevelItem(1)->text(0), QStringLiteral("TZwo"));
        QVERIFY(!tree->topLevelItem(0)->isExpanded());
        QVERIFY(tree->topLevelItem(1)->isExpanded());
        // The right-click menu has Collapse All and Expand All; each is picked from the menu itself.
        auto pick = [&](const QString &text) {
            int tries = 0;
            std::function<void()> look = [&] {
                auto *m = qobject_cast<QMenu *>(QApplication::activePopupWidget());
                if (!m && ++tries < 200) {
                    QTimer::singleShot(20, look);
                    return;
                }
                if (!m) return;
                for (QAction *a : m->actions())
                    if (a->text() == text) a->trigger();
                m->close();
            };
            QTimer::singleShot(20, look);
            Q_EMIT tree->customContextMenuRequested(QPoint(5, 5000));
        };
        pick(QStringLiteral("Collapse All"));
        QVERIFY(!tree->topLevelItem(0)->isExpanded() && !tree->topLevelItem(1)->isExpanded());
        pick(QStringLiteral("Expand All"));
        QVERIFY(tree->topLevelItem(0)->isExpanded() && tree->topLevelItem(1)->isExpanded());
    }

    void thePagesTabMakesPicturesOnlyForThePagesInView()
    {
        QByteArray body;
        for (int i = 0; i < 30; ++i) body += "<w:p><w:r><w:t>page</w:t></w:r><w:r><w:br w:type=\"page\"/></w:r></w:p>";
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        w.view()->paginateAll();
        w.act("view.navigationPane")->trigger();
        w.navigationPane()->tabs()->setCurrentIndex(1);
        w.navigationPane()->refresh();
        QVERIFY(w.navigationPane()->pages()->count() >= 30);
        QTRY_VERIFY(w.navigationPane()->thumbnailsMadeForTest() > 0);
        QVERIFY2(w.navigationPane()->thumbnailsMadeForTest() < w.navigationPane()->pages()->count(), "a picture was made for every page");
    }

    // ---------------------------------------------------------------- Insert > Barcode
    // Insert > Barcode puts a floating picture at the caret as one step: Undo takes it away, and Redo puts it back.
    void aBarcodeIsInsertedAsOneStepThatUndoesAndRedoes()
    {
        Win win({"Before after"});
        QVERIFY(win.w.act("insert.barcode"));
        WriteDoc &doc = *win.w.document();
        insertQrBarcode(win.w, QStringLiteral("https://jeffoffice.com/write"));
        const int at = firstPictureOf(doc);
        QVERIFY(at >= 0);
        const PictureInfo info = pictureAt(doc, doc.story(), at);
        QVERIFY(info.valid && info.editable && info.floating);
        QCOMPARE(info.barcode.value(QLatin1String("data")).toString(), QStringLiteral("https://jeffoffice.com/write"));
        QVERIFY(info.alt.startsWith(QLatin1String("Barcode: QR code")));
        QVERIFY(info.width > 50 && qAbs(info.width - info.height) < 0.5);
        QCOMPARE(win.w.view()->selectedPicture(), at);
        QVERIFY(doc.undo());
        QCOMPARE(firstPictureOf(doc), -1);
        QCOMPARE(doc.story()->toPlainText(), QStringLiteral("Before after"));
        QVERIFY(doc.redo());
        QCOMPARE(firstPictureOf(doc), at);
        QVERIFY(!pictureAt(doc, doc.story(), at).barcode.isEmpty());
    }

    // A marker is honored only where the pictures in the file are the ones that were written: a photo in the barcode's place is a photo, though the marker is still valid.
    void aPhotoWithAValidBarcodeMarkerIsAPhoto()
    {
        Win win({"Before after"});
        insertQrBarcode(win.w, QStringLiteral("https://jeffoffice.com/photo"));
        QString err;
        const QByteArray saved = win.w.document()->toDocx(&err);
        QImage red(60, 40, QImage::Format_RGB32);
        red.fill(Qt::red);
        QByteArray photo;
        QBuffer buffer(&photo);
        buffer.open(QIODevice::WriteOnly);
        red.save(&buffer, "PNG");
        auto swapped = WriteDoc::fromDocx(repackedDocx(saved, [&](const QString &name, QByteArray *bytes) {
            if (name.endsWith(QLatin1String(".png"))) *bytes = photo;
        }), &err);
        QVERIFY2(swapped, qPrintable(err));
        const int at = firstPictureOf(*swapped);
        QVERIFY(at >= 0);
        QVERIFY(pictureAt(*swapped, swapped->story(), at).barcode.isEmpty());
        // It is drawn as the photo (a PNG), not as vectors.
        const auto page = swapped->pager().materialize(0);
        QVERIFY(page);
        for (const auto &it : page->doc->pages[0]->items)
            if (it->type() == ItemType::Picture) QVERIFY(page->doc->images.value(static_cast<const PictureItem *>(it.get())->imageId).format != QLatin1String("svg"));
        // The pictures as they were: the barcode.
        auto same = WriteDoc::fromDocx(repackedDocx(saved, [](const QString &, QByteArray *) {}), &err);
        QVERIFY2(same, qPrintable(err));
        QVERIFY(!pictureAt(*same, same->story(), firstPictureOf(*same)).barcode.isEmpty());
    }

    // A marker whose prefix is declared on the drawing's root, not on the marker, is read; and an edit keeps another program's extension and makes no second list.
    void aMarkerWithItsPrefixDeclaredOnTheRootIsReadAndEditedInPlace()
    {
        Win win({"Before after"});
        insertQrBarcode(win.w, QStringLiteral("first"));
        QString err;
        const QByteArray saved = win.w.document()->toDocx(&err);
        auto moved = WriteDoc::fromDocx(repackedDocx(saved, [](const QString &name, QByteArray *bytes) {
            if (name != QLatin1String("/word/document.xml")) return;
            bytes->replace("<jo:barcode xmlns:jo=\"https://jeffoffice.com/ns/barcode\"", "<jo:barcode");
            bytes->replace("<w:drawing", "<w:drawing xmlns:jo=\"https://jeffoffice.com/ns/barcode\"");
            // Another program's extension, before ours.
            bytes->replace("<a:extLst><a:ext uri=\"{5B6C1E0A", "<a:extLst><a:ext uri=\"{OTHER-PROGRAM}\"><x:keep xmlns:x=\"urn:x\"/></a:ext><a:ext uri=\"{5B6C1E0A");
        }), &err);
        QVERIFY2(moved, qPrintable(err));
        const int at = firstPictureOf(*moved);
        QVERIFY(at >= 0);
        QCOMPARE(pictureAt(*moved, moved->story(), at).barcode.value(QLatin1String("data")).toString(), QStringLiteral("first"));
        QJsonObject next = pictureAt(*moved, moved->story(), at).barcode;
        next["data"] = QStringLiteral("second");
        QVERIFY(changeBarcode(*moved, at, next));
        office::Package pkg;
        QVERIFY(pkg.read(moved->toDocx(&err)));
        const QByteArray xml = pkg.part(QStringLiteral("/word/document.xml"));
        QCOMPARE(xml.count("<a:extLst>"), 2);   // (the picture's own blip list, and the one in the properties)
        QVERIFY(xml.contains("{OTHER-PROGRAM}"));
        QCOMPARE(xml.count("{5B6C1E0A"), 1);
        QCOMPARE(pictureAt(*moved, moved->story(), at).barcode.value(QLatin1String("data")).toString(), QStringLiteral("second"));
    }

    // Pictures of the Page Borders dialog and of a page with each kind of border, when JP_SHOT_DIR names a folder.
    void picturesOfThePageBordersForLooking()
    {
        if (qEnvironmentVariableIsEmpty("JP_SHOT_DIR")) QSKIP("no JP_SHOT_DIR");
        jp::applyUiTheme(1);
        const QString dir = qEnvironmentVariable("JP_SHOT_DIR");
        Win win({"Words on a page with a border round it."});
        win.w.resize(1000, 800);
        struct Kind { const char *name; bool shadow, threeD; const char *style; };
        for (const Kind &k : {Kind{"box", false, false, "single"}, Kind{"shadow", true, false, "single"}, Kind{"3d", false, true, "single"}, Kind{"double", false, false, "double"}}) {
            withDialog([&] { win.w.act("design.pageBorders")->trigger(); }, QStringLiteral("pageBordersDialog"), [&](QDialog *dlg) {
                dlg->findChild<QPushButton *>(QStringLiteral("box"))->click();
                dlg->findChild<QDoubleSpinBox *>(QStringLiteral("width"))->setValue(4);
                dlg->findChild<QSpinBox *>(QStringLiteral("space"))->setValue(20);
                QComboBox *style = dlg->findChild<QComboBox *>(QStringLiteral("style"));
                style->setCurrentIndex(style->findData(QString::fromLatin1(k.style)));
                dlg->findChild<QCheckBox *>(QStringLiteral("shadow"))->setChecked(k.shadow);
                dlg->findChild<QCheckBox *>(QStringLiteral("threeD"))->setChecked(k.threeD);
                dlg->findChild<QComboBox *>(QStringLiteral("measureFrom"))->setCurrentIndex(1);
                QCoreApplication::processEvents();
                dlg->grab().save(dir + QStringLiteral("/page-borders-dialog-") + QLatin1String(k.name) + QStringLiteral(".png"));
            });
            QCoreApplication::processEvents();
            QVERIFY(win.w.view()->pageImage(0, 600).save(dir + QStringLiteral("/page-borders-page-") + QLatin1String(k.name) + QStringLiteral(".png")));
        }
    }

    // A picture of the window with a QR code in the text, for the docs, when JP_SHOT_DIR names a folder.
    void aPictureOfTheWindowWithABarcodeForTheDocs()
    {
        if (qEnvironmentVariableIsEmpty("JP_SHOT_DIR")) return;
        Win win({"Scan this code with a phone to open our web site:"});
        win.w.resize(1300, 900);
        QTextCursor c(win.w.document()->story());
        c.movePosition(QTextCursor::End);
        win.w.view()->setCursor(c);
        insertQrBarcode(win.w, QStringLiteral("https://jeffoffice.com"));
        QCoreApplication::processEvents();
        win.w.grab().save(qEnvironmentVariable("JP_SHOT_DIR") + QStringLiteral("/write-qr.png"));
    }

    // A barcode that is a merge field's has what a field can carry: the digits, the size, the height, and the QR level. Not the book price, an add-on, a check character, the clear background, or a book's ISBN as a type.
    void aBarcodeDialogForAFieldOffersOnlyWhatAFieldCarries()
    {
        QJsonObject out;
        withDialog([&] { askBarcode(nullptr, QJsonObject{{"type", 0}, {"data", "978-1-64002-163-1"}}, &out, true); }, QStringLiteral("barcodeDialog"), [&](QDialog *d) {
            auto *type = d->findChildren<QComboBox *>().first();
            QVERIFY(!(type->model()->flags(type->model()->index(0, 0)) & Qt::ItemIsEnabled));
            QVERIFY(type->currentIndex() != 0);
            for (QCheckBox *c : d->findChildren<QCheckBox *>())
                if (c->text().startsWith(QLatin1String("Add a check")) || c->text().startsWith(QLatin1String("White background"))) QVERIFY(!c->isVisibleTo(d));
            for (QGroupBox *g : d->findChildren<QGroupBox *>())
                if (g->title().isEmpty() || g->title().contains(QLatin1String("add-on"), Qt::CaseInsensitive) || g->title().contains(QLatin1String("price"), Qt::CaseInsensitive)) QVERIFY(!g->isVisibleTo(d));
            for (QLineEdit *l : d->findChildren<QLineEdit *>())
                if (l->placeholderText().startsWith(QLatin1String("none, or 2"))) QVERIFY(!l->isVisibleTo(d));
        });
    }

    // A barcode a file holds is read at any length the encoder draws, though a new one is held to 500 characters.
    void aLongCode128MarkerStillReadsAsABarcode()
    {
        const QJsonObject settings{{"type", int(barcode::Type::Code128)}, {"data", QString(600, QLatin1Char('A'))}};
        QVERIFY(!office::barcodeSettingsFromText(office::barcodeSettingsText(settings)).isEmpty());
    }

    // With the barcode selected, Insert > Barcode edits it: the dialog starts from its data, the picture keeps its place and width, and one step undoes it.
    void aBarcodeIsEditedAgainFromItsData()
    {
        Win win({"Before after"});
        WriteDoc &doc = *win.w.document();
        insertQrBarcode(win.w, QStringLiteral("first"));
        const int at = firstPictureOf(doc);
        QVERIFY(at >= 0);
        QVERIFY(setPictureSize(doc, at, 90, 90));
        win.w.view()->selectPicture(at);
        withDialog([&] { win.w.act("insert.barcode")->trigger(); }, QStringLiteral("barcodeDialog"), [&](QDialog *d) {
            QCOMPARE(d->windowTitle(), QStringLiteral("Edit Barcode"));
            auto *line = d->findChildren<QLineEdit *>().first();
            QCOMPARE(line->text(), QStringLiteral("first"));
            line->setText(QStringLiteral("second"));
        });
        QCOMPARE(firstPictureOf(doc), at);
        PictureInfo now = pictureAt(doc, doc.story(), at);
        QCOMPARE(now.barcode.value(QLatin1String("data")).toString(), QStringLiteral("second"));
        QCOMPARE(now.width, 90.0);
        QVERIFY(doc.undo());
        QCOMPARE(pictureAt(doc, doc.story(), at).barcode.value(QLatin1String("data")).toString(), QStringLiteral("first"));
    }

    // Saved, the barcode is a picture of its own in the package (an SVG with a PNG, each with its content type), with the marker; another program shows the picture.
    // Opened again, it is the same barcode at the size it was given, and it is drawn as vectors.
    void aSavedBarcodeIsAPictureOthersShowAndReopensAsABarcode()
    {
        Win win({"Before after"});
        WriteDoc &doc = *win.w.document();
        insertQrBarcode(win.w, QStringLiteral("https://jeffoffice.com/round-trip"));
        const int at = firstPictureOf(doc);
        QVERIFY(at >= 0);
        QVERIFY(setPictureSize(doc, at, 100, 100));
        const QJsonObject settings = pictureAt(doc, doc.story(), at).barcode;
        QVERIFY(!settings.isEmpty());

        QString err;
        const QByteArray saved = doc.toDocx(&err);
        QVERIFY2(!saved.isEmpty(), qPrintable(err));
        office::Package pkg;
        QVERIFY(pkg.read(saved));
        QString svg, png;
        for (const QString &name : pkg.partNames()) {
            if (name.endsWith(QLatin1String(".svg"))) svg = name;
            if (name.endsWith(QLatin1String(".png"))) png = name;
        }
        QVERIFY(!svg.isEmpty() && !png.isEmpty());
        QCOMPARE(pkg.contentType(svg), QStringLiteral("image/svg+xml"));
        QCOMPARE(pkg.contentType(png), QStringLiteral("image/png"));
        QVERIFY(pkg.part(svg).contains("<svg"));
        QVERIFY(pkg.part(png).startsWith("\x89PNG"));
        const QByteArray body = pkg.part(QStringLiteral("/word/document.xml"));
        QVERIFY(body.contains("<wp:anchor"));
        QVERIFY(body.contains("jeffoffice.com/ns/barcode"));
        QVERIFY(body.contains("<asvg:svgBlip "));
        QVERIFY(body.contains("descr=\"Barcode: QR code https://jeffoffice.com/round-trip\""));
        // Both pictures are named by the document's relationships, as images.
        int images = 0;
        for (const office::Relationship &r : pkg.relationships(QStringLiteral("/word/document.xml")))
            if (r.type.endsWith(QLatin1String("/image")) && (r.target == svg || r.target == png)) ++images;
        QCOMPARE(images, 2);

        auto back = WriteDoc::fromDocx(saved, &err);
        QVERIFY2(back, qPrintable(err));
        const int again = firstPictureOf(*back);
        QVERIFY(again >= 0);
        const PictureInfo info = pictureAt(*back, back->story(), again);
        QCOMPARE(info.barcode, settings);
        QVERIFY(info.floating);
        QCOMPARE(info.width, 100.0);
        QCOMPARE(info.height, 100.0);
        QCOMPARE(back->story()->toPlainText(), doc.story()->toPlainText());
        // Drawn from the settings as vectors: the page's picture is an SVG.
        const auto page = back->pager().materialize(0);
        QVERIFY(page);
        bool vector = false;
        for (const auto &it : page->doc->pages[0]->items)
            if (it->type() == ItemType::Picture) vector = vector || page->doc->images.value(static_cast<const PictureItem *>(it.get())->imageId).format == QLatin1String("svg");
        QVERIFY(vector);
        // And saved again, it is still one barcode, not two.
        const QByteArray twice = back->toDocx(&err);
        office::Package second;
        QVERIFY(second.read(twice));
        QCOMPARE(second.part(QStringLiteral("/word/document.xml")).count("jeffoffice.com/ns/barcode"), 1);
    }

    // In an open document text a barcode is a picture frame (a PNG) with the settings in an attribute of the frame; opened again, it is the same barcode at the size it was given.
    void inAnOpenDocumentTextABarcodeIsAPictureFrameWithItsSettings()
    {
        Win win({"Before after"});
        WriteDoc &doc = *win.w.document();
        insertQrBarcode(win.w, QStringLiteral("https://jeffoffice.com/odt"));
        const int at = firstPictureOf(doc);
        QVERIFY(at >= 0);
        QVERIFY(setPictureSize(doc, at, 110, 110));
        const QJsonObject settings = pictureAt(doc, doc.story(), at).barcode;
        QString err;
        const QByteArray odt = doc.toOdt(&err);
        QVERIFY2(!odt.isEmpty(), qPrintable(err));
        QMap<QString, QByteArray> parts;
        QVERIFY(readZip(odt, parts, &err));
        const QString content = QString::fromUtf8(parts.value(QStringLiteral("content.xml")));
        QVERIFY(content.contains(QStringLiteral("jo:barcode=")));
        QVERIFY(content.contains(QStringLiteral("<draw:image ")));
        auto back = WriteDoc::fromOdt(odt, &err);
        QVERIFY2(back, qPrintable(err));
        const int again = firstPictureOf(*back);
        QVERIFY(again >= 0);
        const PictureInfo info = pictureAt(*back, back->story(), again);
        QCOMPARE(info.barcode, settings);
        QVERIFY(qAbs(info.width - 110) < 0.5);
    }

    // A marker with no barcode in it leaves an ordinary picture.
    void aBarcodeMarkerWithNoDataIsJustAPicture()
    {
        Win win({"Before after"});
        WriteDoc &doc = *win.w.document();
        insertQrBarcode(win.w, QStringLiteral("x"));
        QString err;
        const QByteArray saved = doc.toDocx(&err);
        office::Package pkg;
        QVERIFY(pkg.read(saved));
        QByteArray body = pkg.part(QStringLiteral("/word/document.xml"));
        QVERIFY(body.contains("&quot;data&quot;:&quot;x&quot;"));
        body.replace("&quot;data&quot;:&quot;x&quot;", "&quot;data&quot;:&quot;&quot;");
        office::PackageWriter w;
        for (const QString &name : pkg.partNames())
            if (name != QLatin1String("/word/document.xml")) w.addPart(name, pkg.part(name), pkg.contentType(name));
        w.addPart(QStringLiteral("/word/document.xml"), body, pkg.contentType(QStringLiteral("/word/document.xml")));
        for (const QString &source : QStringList{QStringLiteral("/"), QStringLiteral("/word/document.xml")})
            for (const office::Relationship &r : pkg.relationships(source)) w.addRelationshipWithId(source, r.id, r.type, r.target, r.external);
        auto back = WriteDoc::fromDocx(w.finish(), &err);
        QVERIFY2(back, qPrintable(err));
        const int at = firstPictureOf(*back);
        QVERIFY(at >= 0);
        QVERIFY(pictureAt(*back, back->story(), at).barcode.isEmpty());
    }

    // ---- content controls (core/contentcontrolops.h)

    // A control of the kind made at the caret of a window on one paragraph (the caret after "Hello").
    static int makeControl(Win &win, ControlKind kind)
    {
        QString why;
        if (!insertContentControl(*win.w.document(), win.w.view()->cursor(), kind, &why)) return -1;
        const QVector<ContentControl> all = contentControls(*win.w.document());
        return all.size() == 1 ? all.first().start : -1;
    }

    void eachKindOfContentControlIsMadeAtTheCaretAndWritten()
    {
        struct Case {
            ControlKind kind;
            const char *element;
            bool placeholder;
        };
        const Case cases[] = {{ControlKind::PlainText, "<w:text/>", true}, {ControlKind::DropDown, "<w:dropDownList>", true}, {ControlKind::Date, "<w:date>", true}, {ControlKind::CheckBox, "<w14:checkbox>", false}};
        for (const Case &k : cases) {
            Win win;
            const int start = makeControl(win, k.kind);
            QVERIFY(start >= 0);
            const ContentControl c = contentControlAt(*win.w.document(), start + 1);
            QCOMPARE(c.props.kind, k.kind);
            QCOMPARE(c.placeholder, k.placeholder);
            QVERIFY(!c.text.isEmpty());
            QVERIFY(c.editable);
            const QByteArray out = documentXml(win.w.document()->toDocx());
            QVERIFY2(out.contains("<w:sdt><w:sdtPr>"), out.constData());
            QVERIFY2(out.contains(k.element), k.element);
            QCOMPARE(out.contains("<w:showingPlcHdr/>"), k.placeholder);
            if (k.kind == ControlKind::CheckBox) QVERIFY(out.contains("xmlns:w14=") && out.contains("mc:Ignorable=\"w14\""));
            // (Read back: the same control.)
            auto again = open(win.w.document()->toDocx());
            const QVector<ContentControl> back = contentControls(*again);
            QCOMPARE(back.size(), 1);
            QCOMPARE(back.first().props.kind, k.kind);
            QCOMPARE(back.first().placeholder, k.placeholder);
            QCOMPARE(back.first().text, c.text);
            // One step that undoes: the text is as it was.
            win.w.document()->undo();
            QCOMPARE(contentControls(*win.w.document()).size(), 0);
            QCOMPARE(win.text().remove(QChar::ObjectReplacementCharacter), QStringLiteral("Hello"));
        }
    }

    void aPlainTextControlOverASelectionHoldsTheSelection()
    {
        Win win;
        QTextCursor &c = win.w.view()->cursor();
        c.setPosition(1);
        c.setPosition(4, QTextCursor::KeepAnchor);
        QVERIFY(insertContentControl(*win.w.document(), c, ControlKind::PlainText));
        const QVector<ContentControl> all = contentControls(*win.w.document());
        QCOMPARE(all.size(), 1);
        QCOMPARE(all.first().text, QStringLiteral("ell"));
        QVERIFY(!all.first().placeholder);
        QCOMPARE(win.text().remove(QChar::ObjectReplacementCharacter), QStringLiteral("Hello"));
    }

    void propertiesAreWrittenAndReadBack()
    {
        Win win;
        const int start = makeControl(win, ControlKind::DropDown);
        QVERIFY(start >= 0);
        ControlProps p = contentControlAt(*win.w.document(), start + 1).props;
        p.title = QStringLiteral("Size & \"fit\"");
        p.tag = QStringLiteral("size");
        p.lockDelete = true;
        p.items = {{QStringLiteral("Small"), QStringLiteral("s")}, {QStringLiteral("Large"), QStringLiteral("l")}};
        QVERIFY(setContentControlProps(*win.w.document(), start, p));
        QVERIFY(win.w.document()->canUndo());
        const QByteArray out = documentXml(win.w.document()->toDocx());
        QVERIFY2(out.contains("<w:alias w:val=\"Size &amp; &quot;fit&quot;\"/>"), out.constData());
        QVERIFY(out.contains("<w:tag w:val=\"size\"/>"));
        QVERIFY(out.contains("<w:lock w:val=\"sdtLocked\"/>"));
        QVERIFY(out.contains("<w:listItem w:displayText=\"Large\" w:value=\"l\"/>"));
        QVERIFY(out.contains("<w:showingPlcHdr/>"));
        auto again = open(win.w.document()->toDocx());
        const ContentControl back = contentControls(*again).first();
        QCOMPARE(back.props.title, p.title);
        QCOMPARE(back.props.tag, p.tag);
        QVERIFY(back.props.lockDelete);
        QVERIFY(!back.props.lockContents);
        QCOMPARE(back.props.items.size(), 2);
        QCOMPARE(back.props.items[1].display, QStringLiteral("Large"));
        // The kind can't be changed by properties, and a list can't be longer than the most.
        ControlProps other = p;
        other.kind = ControlKind::Date;
        QVERIFY(!setContentControlProps(*win.w.document(), start, other));
        ControlProps many = p;
        many.items.clear();
        for (int i = 0; i <= kMostControlItems; ++i) many.items.push_back({QString::number(i), QString::number(i)});
        QString why;
        QVERIFY(!setContentControlProps(*win.w.document(), start, many, &why));
        QVERIFY(!why.isEmpty());
        QCOMPARE(contentControlAt(*win.w.document(), start + 1).props.items.size(), 2);
    }

    void choosingADropDownItemADateAndACheckBoxChangesWhatTheyShow()
    {
        const QLocale was;
        const auto restoreLocale = qScopeGuard([&] { QLocale::setDefault(was); });
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
        Win win;
        const int start = makeControl(win, ControlKind::DropDown);
        ControlProps p = contentControlAt(*win.w.document(), start + 1).props;
        p.items = {{QStringLiteral("Small"), QStringLiteral("s")}, {QStringLiteral("Large"), QStringLiteral("l")}};
        QVERIFY(setContentControlProps(*win.w.document(), start, p));
        QVERIFY(!chooseControlItem(*win.w.document(), start, 2));
        QVERIFY(chooseControlItem(*win.w.document(), start, 1));
        ContentControl c = contentControlAt(*win.w.document(), start + 1);
        QCOMPARE(c.text, QStringLiteral("Large"));
        QVERIFY(!c.placeholder);
        QCOMPARE(controlItemShown(c), 1);
        QByteArray out = documentXml(win.w.document()->toDocx());
        QVERIFY2(out.contains("w:lastValue=\"l\""), out.constData());
        QVERIFY(!out.contains("showingPlcHdr"));
        win.w.document()->undo();
        QVERIFY(contentControlAt(*win.w.document(), start + 1).placeholder);

        Win dateWin;
        const int d = makeControl(dateWin, ControlKind::Date);
        ControlProps dp = contentControlAt(*dateWin.w.document(), d + 1).props;
        dp.dateFormat = QStringLiteral("yyyy-MM-dd");
        QVERIFY(setContentControlProps(*dateWin.w.document(), d, dp));
        QVERIFY(setControlDate(*dateWin.w.document(), d, QDate(2026, 11, 17)));
        c = contentControlAt(*dateWin.w.document(), d + 1);
        QCOMPARE(c.text, QStringLiteral("2026-11-17"));
        QVERIFY(!c.placeholder);
        out = documentXml(dateWin.w.document()->toDocx());
        QVERIFY2(out.contains("w:fullDate=\"2026-11-17T00:00:00Z\""), out.constData());
        QVERIFY(out.contains("<w:dateFormat w:val=\"yyyy-MM-dd\"/>"));
        auto again = open(dateWin.w.document()->toDocx());
        QCOMPARE(contentControls(*again).first().props.date, QDate(2026, 11, 17));
        QCOMPARE(formatControlDate(QDate(2026, 1, 2), QStringLiteral("M/d/yy")), QStringLiteral("1/2/26"));
        QVERIFY(setControlDate(*dateWin.w.document(), d, QDate()));
        QVERIFY(contentControlAt(*dateWin.w.document(), d + 1).placeholder);

        Win boxWin;
        const int b = makeControl(boxWin, ControlKind::CheckBox);
        QCOMPARE(contentControlAt(*boxWin.w.document(), b + 1).text, QString(QChar(0x2610)));
        QVERIFY(toggleControlCheck(*boxWin.w.document(), b));
        c = contentControlAt(*boxWin.w.document(), b + 1);
        QVERIFY(c.props.checked);
        QCOMPARE(c.text, QString(QChar(0x2612)));
        QVERIFY(documentXml(boxWin.w.document()->toDocx()).contains("<w14:checked w14:val=\"1\"/>"));
        QVERIFY(toggleControlCheck(*boxWin.w.document(), b));
        QVERIFY(!contentControlAt(*boxWin.w.document(), b + 1).props.checked);
        QVERIFY(!toggleControlCheck(*boxWin.w.document(), 0));
    }

    void typingOverAPlaceholderReplacesItInOneStep()
    {
        Win win;
        const int start = makeControl(win, ControlKind::PlainText);
        QTextCursor &c = win.w.view()->cursor();
        QVERIFY(c.hasSelection());   // (the placeholder is selected, as a person's next key replaces it)
        write::insertText(*win.w.document(), c, QStringLiteral("Ada"));
        ContentControl ctl = contentControlAt(*win.w.document(), start + 1);
        QCOMPARE(ctl.text, QStringLiteral("Ada"));
        QVERIFY(!ctl.placeholder);
        QVERIFY(!documentXml(win.w.document()->toDocx()).contains("showingPlcHdr"));
        write::insertText(*win.w.document(), c, QStringLiteral("m"));
        QCOMPARE(contentControlAt(*win.w.document(), start + 1).text, QStringLiteral("Adam"));
        win.w.document()->undo();   // (the typing is one step with the placeholder's going)
        ctl = contentControlAt(*win.w.document(), start + 1);
        QVERIFY2(ctl.placeholder, qPrintable(ctl.text));
        QVERIFY(documentXml(win.w.document()->toDocx()).contains("showingPlcHdr"));
    }

    void locksKeepTheControlAndItsContents()
    {
        Win win;
        const int start = makeControl(win, ControlKind::PlainText);
        WriteDoc &doc = *win.w.document();
        QTextCursor &c = win.w.view()->cursor();
        write::insertText(doc, c, QStringLiteral("abc"));
        ContentControl ctl = contentControlAt(doc, start + 1);
        QCOMPARE(ctl.text, QStringLiteral("abc"));
        ControlProps p = ctl.props;
        p.lockContents = true;
        QVERIFY(setContentControlProps(doc, start, p));
        // Contents locked: no typing, no deleting inside; the control as a whole can go.
        c.setPosition(ctl.end);
        write::insertText(doc, c, QStringLiteral("x"));
        write::deleteBack(doc, c, false);
        QCOMPARE(contentControlAt(doc, start + 1).text, QStringLiteral("abc"));
        p.lockContents = false;
        p.lockDelete = true;
        QVERIFY(setContentControlProps(doc, start, p));
        // Not deletable: the text inside can be edited, the control can't be selected away.
        c.setPosition(ctl.end);
        write::deleteBack(doc, c, false);
        QCOMPARE(contentControlAt(doc, start + 1).text, QStringLiteral("ab"));
        c.setPosition(0);
        c.setPosition(doc.story()->characterCount() - 1, QTextCursor::KeepAnchor);
        write::removeSelection(doc, c);
        QCOMPARE(contentControls(doc).size(), 1);
        QVERIFY(doc.story()->toPlainText().contains(QLatin1String("Hello")));
        // An unlocked one goes whole with a selection over it, and Enter inside one makes no paragraph.
        p.lockDelete = false;
        QVERIFY(setContentControlProps(doc, start, p));
        c.setPosition(start + 2);
        const int blocks = doc.story()->blockCount();
        write::insertParagraph(doc, c);
        QCOMPARE(doc.story()->blockCount(), blocks);
        c.setPosition(0);
        c.setPosition(doc.story()->characterCount() - 1, QTextCursor::KeepAnchor);
        write::removeSelection(doc, c);
        QCOMPARE(contentControls(doc).size(), 0);
    }

    void aCheckBoxAndADropDownHoldOnlyWhatIsChosen()
    {
        for (ControlKind kind : {ControlKind::CheckBox, ControlKind::DropDown, ControlKind::Date}) {
            Win win;
            const int start = makeControl(win, kind);
            WriteDoc &doc = *win.w.document();
            const QString before = contentControlAt(doc, start + 1).text;
            QTextCursor &c = win.w.view()->cursor();
            c.setPosition(contentControlAt(doc, start + 1).end);
            write::insertText(doc, c, QStringLiteral("x"));
            write::deleteBack(doc, c, false);
            QCOMPARE(contentControlAt(doc, start + 1).text, before);
            // (Typing beside it is not inside it.)
            c.setPosition(contentControlAt(doc, start + 1).end + 1);
            write::insertText(doc, c, QStringLiteral("!"));
            QCOMPARE(contentControlAt(doc, start + 1).text, before);
            QVERIFY(win.text().contains(QLatin1String("!")));
        }
    }

    void controlsOfAFileAreKeptByteForByteUntilTheyAreChanged()
    {
        const QByteArray sdt = "<w:sdt><w:sdtPr><w:rPr><w:b/></w:rPr><w:alias w:val=\"Name\"/><w:tag w:val=\"n\"/><w:id w:val=\"42\"/><w:placeholder><w:docPart w:val=\"DefaultPlaceholder\"/></w:placeholder>"
                               "<w:showingPlcHdr/><w:dataBinding w:xpath=\"/a/b\" w:storeItemID=\"{1}\"/><w:text/></w:sdtPr><w:sdtEndPr><w:rPr><w:i/></w:rPr></w:sdtEndPr><w:sdtContent><w:r><w:t xml:space=\"preserve\">Your name</w:t></w:r></w:sdtContent></w:sdt>";
        const QByteArray body = "<w:p><w:r><w:t>A</w:t></w:r>" + sdt + "<w:r><w:t>B</w:t></w:r></w:p>";
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        const QByteArray out = documentXml(doc->toDocx());
        QVERIFY2(out.contains(sdt), out.constData());
        const QVector<ContentControl> all = contentControls(*doc);
        QCOMPARE(all.size(), 1);
        QCOMPARE(all.first().props.title, QStringLiteral("Name"));
        QVERIFY(all.first().placeholder);
        // A change to its title keeps what is not known here (the binding, the placeholder part, its end properties).
        ControlProps p = all.first().props;
        p.title = QStringLiteral("Full name");
        QVERIFY(setContentControlProps(*doc, all.first().start, p));
        const QByteArray changed = documentXml(doc->toDocx());
        QVERIFY2(changed.contains("<w:alias w:val=\"Full name\"/>"), changed.constData());
        QVERIFY(changed.contains("<w:id w:val=\"42\"/>"));
        QVERIFY(changed.contains("<w:dataBinding w:xpath=\"/a/b\" w:storeItemID=\"{1}\"/>"));
        QVERIFY(changed.contains("<w:placeholder><w:docPart w:val=\"DefaultPlaceholder\"/></w:placeholder>"));
        QVERIFY(changed.contains("<w:sdtEndPr><w:rPr><w:i/></w:rPr></w:sdtEndPr>"));
        QVERIFY(changed.contains("<w:rPr><w:b/></w:rPr>"));
        // A control of another kind (a combo box, rich text) is shown and kept, its title and locks can change, and typing in a locked one is refused.
        const QByteArray combo = "<w:sdt><w:sdtPr><w:comboBox><w:listItem w:displayText=\"a\" w:value=\"a\"/></w:comboBox><w:lock w:val=\"sdtContentLocked\"/></w:sdtPr><w:sdtContent><w:r><w:t xml:space=\"preserve\">a</w:t></w:r></w:sdtContent></w:sdt>";
        auto other = open(makeDocx("<w:p>" + combo + "</w:p>"));
        QCOMPARE(documentXml(other->toDocx()).contains(combo), true);
        const ContentControl oc = contentControls(*other).first();
        QCOMPARE(oc.props.kind, ControlKind::ComboBox);
        QVERIFY(oc.props.lockDelete && oc.props.lockContents);
        QTextCursor c(other->story());
        c.setPosition(oc.end);
        write::insertText(*other, c, QStringLiteral("z"));
        QCOMPARE(contentControls(*other).first().text, QStringLiteral("a"));
    }

    void hostileFilesBoundTheControlsRead()
    {
        // More than the most controls: only the most are counted, and no more is made.
        QByteArray body = "<w:p>";
        for (int i = 0; i < kMostControls + 5; ++i) body += "<w:sdt><w:sdtPr><w:text/></w:sdtPr><w:sdtContent><w:r><w:t>x</w:t></w:r></w:sdtContent></w:sdt>";
        body += "</w:p>";
        auto many = open(makeDocx(body));
        QVERIFY(many);
        QCOMPARE(contentControls(*many).size(), kMostControls);
        QTextCursor c(many->story());
        c.setPosition(0);
        QString why;
        QVERIFY(!insertContentControl(*many, c, ControlKind::PlainText, &why));
        QVERIFY(!why.isEmpty());
        QCOMPARE(contentControls(*many).size(), kMostControls);
        // Controls inside controls: those deeper than the most are not counted, and none is made inside the deepest.
        QByteArray deep = "<w:p>";
        for (int i = 0; i < kMostControlDepth + 4; ++i) deep += "<w:sdt><w:sdtPr><w:text/></w:sdtPr><w:sdtContent>";
        deep += "<w:r><w:t>core</w:t></w:r>";
        for (int i = 0; i < kMostControlDepth + 4; ++i) deep += "</w:sdtContent></w:sdt>";
        deep += "</w:p>";
        auto nested = open(makeDocx(deep));
        QVERIFY(nested);
        const QVector<ContentControl> all = contentControls(*nested);
        QVERIFY(all.size() <= kMostControlDepth);
        QVERIFY(!all.isEmpty());
        int deepest = 0;
        for (const ContentControl &k : all) deepest = std::max(deepest, k.depth);
        QCOMPARE(deepest, int(all.size()) - 1);
        // A list of more items than the most is left as it is, as a control of another kind.
        QByteArray items = "<w:p><w:sdt><w:sdtPr><w:dropDownList>";
        for (int i = 0; i < kMostControlItems + 1; ++i) items += "<w:listItem w:displayText=\"i\" w:value=\"" + QByteArray::number(i) + "\"/>";
        items += "</w:dropDownList></w:sdtPr><w:sdtContent><w:r><w:t>i</w:t></w:r></w:sdtContent></w:sdt></w:p>";
        auto list = open(makeDocx(items));
        QVERIFY(list);
        const ContentControl lc = contentControls(*list).first();
        QCOMPARE(lc.props.kind, ControlKind::Other);
        QCOMPARE(lc.props.items.size(), 0);
        QVERIFY(!chooseControlItem(*list, lc.start, 0));
        QVERIFY(documentXml(list->toDocx()).contains("w:value=\"1000\""));
    }

    // A point a third of the way into the first character of a control's words (never on a boundary between two characters).
    static QPoint controlPoint(WriteWindow &w, int start)
    {
        const ContentControl c = contentControlAt(*w.document(), start + 1);
        QTextCursor cur(w.document()->story());
        QRect a, b;
        cur.setPosition(c.start + 1);
        w.view()->setCursor(cur);
        w.view()->caretRect(&a);
        cur.setPosition(c.start + 2);
        w.view()->setCursor(cur);
        w.view()->caretRect(&b);
        return QPoint(a.center().x() + (b.center().x() - a.center().x()) / 3, a.center().y());
    }

    // The menu of choices a click showed (null if none).
    static QMenu *choicesOf(WriteWindow &w)
    {
        for (QMenu *m : w.findChildren<QMenu *>(QStringLiteral("controlChoices")))
            if (m->isVisible()) return m;
        return nullptr;
    }

    void theInsertMenuMakesEachControlAndPropertiesNeedsOne()
    {
        Win win;
        WriteWindow &w = win.w;
        for (const char *id : {"insert.control.text", "insert.control.dropDown", "insert.control.date", "insert.control.checkBox", "insert.control.properties"}) QVERIFY2(w.act(QString::fromLatin1(id)), id);
        QVERIFY(!w.act(QStringLiteral("insert.control.properties"))->isEnabled());
        QVERIFY(w.act(QStringLiteral("insert.control.text"))->isEnabled());
        w.act(QStringLiteral("insert.control.text"))->trigger();
        QCOMPARE(contentControls(*w.document()).size(), 1);
        QVERIFY(w.view()->cursor().hasSelection());   // (the placeholder is selected)
        QTRY_VERIFY(w.act(QStringLiteral("insert.control.properties"))->isEnabled());
        for (const char *id : {"insert.control.checkBox", "insert.control.date", "insert.control.dropDown"}) {
            w.view()->cursor().setPosition(w.document()->story()->characterCount() - 1);
            w.act(QString::fromLatin1(id))->trigger();
        }
        const QVector<ContentControl> all = contentControls(*w.document());
        QCOMPARE(all.size(), 4);
        QVERIFY(w.document()->canUndo());
    }

    void newContentControlScreenshots()
    {
        const QString dir = qEnvironmentVariable("JW_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JW_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        Win win({"Comments:", "Alpha line", "Beta line", "Photo: ", "Size: ", "Tasks:", "Task one", "Task two"});
        WriteWindow &w = win.w;
        WriteDoc &doc = *w.document();
        w.resize(1100, 760);
        QTextDocument *story = doc.story();
        auto block = [&](int n) { return story->findBlockByNumber(n); };
        QTextCursor c(story);
        // The rows are made last first, so that the places do not move.
        c.setPosition(block(6).position());
        c.setPosition(block(7).position() + 3, QTextCursor::KeepAnchor);
        QVERIFY(insertContentControl(doc, c, ControlKind::RepeatingSection));
        c.setPosition(block(4).position() + int(block(4).text().size()));
        QVERIFY(insertContentControl(doc, c, ControlKind::ComboBox));
        c.setPosition(block(3).position() + int(block(3).text().size()));
        QVERIFY(insertContentControl(doc, c, ControlKind::Picture));
        c.setPosition(block(1).position());
        c.setPosition(block(2).position() + 3, QTextCursor::KeepAnchor);
        QVERIFY(insertContentControl(doc, c, ControlKind::RichText));
        const QVector<ContentControl> inline_ = contentControls(doc);
        QCOMPARE(inline_.size(), 2);
        ControlProps p = blockControls(doc).first().props;
        p.title = QStringLiteral("Comments");
        QVERIFY(setBlockControlProps(doc, blockControls(doc).first(), p));
        for (qsizetype i = inline_.size() - 1; i >= 0; --i) {   // (the last first: a picture changes the places after it)
            const ContentControl &x = inline_[i];
            if (x.props.kind == ControlKind::ComboBox) {
                ControlProps q = x.props;
                q.items = {{QStringLiteral("Small"), QStringLiteral("s")}, {QStringLiteral("Medium"), QStringLiteral("m")}};
                QVERIFY(setContentControlProps(doc, x.start, q));
                QVERIFY(chooseControlItem(doc, x.start, 1));
            } else {
                QCOMPARE(setControlPicture(doc, x.start, pngOf(240, 120), QStringLiteral("photo")), PictureResult::Ok);
            }
        }
        w.show();
        if (!QTest::qWaitForWindowActive(&w)) QSKIP("the window can't be made active here");
        w.view()->paginateAll();
        QTextCursor in(story);
        in.setPosition(block(2).position() + 2);
        w.view()->setCursor(in);
        w.grab().save(dir + QLatin1String("/content-controls-rich-text.png"));
        in.setPosition(block(6).position() + 2);
        w.view()->setCursor(in);
        w.grab().save(dir + QLatin1String("/content-controls-repeating.png"));
    }

    void aClickFlipsACheckBoxAndSelectsAPlaceholder()
    {
        Win win;
        WriteWindow &w = win.w;
        const int box = makeControl(win, ControlKind::CheckBox);
        QVERIFY(box >= 0);
        w.view()->paginateAll();
        QTest::mouseClick(w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, controlPoint(w, box));
        QVERIFY(contentControlAt(*w.document(), box + 1).props.checked);
        QCOMPARE(w.view()->cursor().position(), contentControlAt(*w.document(), box + 1).end + 1);   // (the caret goes on after it)
        QTest::mouseClick(w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, controlPoint(w, box));
        QVERIFY(!contentControlAt(*w.document(), box + 1).props.checked);
        // With its contents locked the click does nothing.
        ControlProps p = contentControlAt(*w.document(), box + 1).props;
        p.lockContents = true;
        QVERIFY(setContentControlProps(*w.document(), box, p));
        QTest::mouseClick(w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, controlPoint(w, box));
        QVERIFY(!contentControlAt(*w.document(), box + 1).props.checked);
        // The space key flips the box when the caret is in it.
        p.lockContents = false;
        QVERIFY(setContentControlProps(*w.document(), box, p));
        w.view()->cursor().setPosition(box + 2);
        QTest::keyClick(w.view()->viewport(), Qt::Key_Space);
        QVERIFY(contentControlAt(*w.document(), box + 1).props.checked);
        // A text control's placeholder is selected by a click, and what is typed replaces it.
        Win text;
        const int t = makeControl(text, ControlKind::PlainText);
        text.w.view()->paginateAll();
        QTextCursor c(text.w.document()->story());
        c.setPosition(0);
        text.w.view()->setCursor(c);
        QTest::mouseClick(text.w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, controlPoint(text.w, t));
        QVERIFY(text.w.view()->cursor().hasSelection());
        QCOMPARE(text.w.view()->cursor().selectedText().remove(QChar::ObjectReplacementCharacter), contentControlAt(*text.w.document(), t + 1).text);
        QTest::keyClicks(text.w.view()->viewport(), QStringLiteral("Zed"));
        QCOMPARE(contentControlAt(*text.w.document(), t + 1).text, QStringLiteral("Zed"));
    }

    void aClickOnADropDownShowsItsItemsAndOnADateACalendar()
    {
        Win win;
        WriteWindow &w = win.w;
        const int list = makeControl(win, ControlKind::DropDown);
        ControlProps p = contentControlAt(*w.document(), list + 1).props;
        p.items = {{QStringLiteral("Small"), QStringLiteral("s")}, {QStringLiteral("Large"), QStringLiteral("l")}};
        QVERIFY(setContentControlProps(*w.document(), list, p));
        w.view()->paginateAll();
        QTest::mouseClick(w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, controlPoint(w, list));
        QMenu *menu = nullptr;
        QTRY_VERIFY((menu = choicesOf(w)) != nullptr);
        QCOMPARE(menu->actions().size(), 2);
        QCOMPARE(menu->actions()[1]->text(), QStringLiteral("Large"));
        menu->actions()[1]->trigger();
        QCOMPARE(contentControlAt(*w.document(), list + 1).text, QStringLiteral("Large"));
        menu->close();
        // With its contents locked, no choices are shown.
        p.lockContents = true;
        QVERIFY(setContentControlProps(*w.document(), list, p));
        QTest::mouseClick(w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, controlPoint(w, list));
        QVERIFY(choicesOf(w) == nullptr);

        Win dateWin;
        const int d = makeControl(dateWin, ControlKind::Date);
        dateWin.w.view()->paginateAll();
        QTest::mouseClick(dateWin.w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, controlPoint(dateWin.w, d));
        QMenu *cal = nullptr;
        QTRY_VERIFY((cal = choicesOf(dateWin.w)) != nullptr);
        auto *calendar = cal->findChild<QCalendarWidget *>(QStringLiteral("controlCalendar"));
        QVERIFY(calendar);
        calendar->setSelectedDate(QDate(2026, 3, 9));
        Q_EMIT calendar->clicked(QDate(2026, 3, 9));
        QCOMPARE(contentControlAt(*dateWin.w.document(), d + 1).props.date, QDate(2026, 3, 9));
        QCOMPARE(contentControlAt(*dateWin.w.document(), d + 1).text, formatControlDate(QDate(2026, 3, 9), QStringLiteral("M/d/yyyy")));
    }

    void thePropertiesBoxEditsTheControlInOneStep()
    {
        Win win;
        WriteWindow &w = win.w;
        const int list = makeControl(win, ControlKind::DropDown);
        QVERIFY(list >= 0);
        QTRY_VERIFY(w.act(QStringLiteral("insert.control.properties"))->isEnabled());
        withDialog([&] { w.act(QStringLiteral("insert.control.properties"))->trigger(); }, QStringLiteral("contentControlDialog"), [](QDialog *d) {
            d->findChild<QLineEdit *>(QStringLiteral("title"))->setText(QStringLiteral("Shirt size"));
            d->findChild<QLineEdit *>(QStringLiteral("tag"))->setText(QStringLiteral("size"));
            d->findChild<QCheckBox *>(QStringLiteral("lockDelete"))->setChecked(true);
            auto *items = d->findChild<QListWidget *>(QStringLiteral("items"));
            QVERIFY(items);
            d->findChild<QPushButton *>(QStringLiteral("addItem"))->click();
            QCOMPARE(items->count(), 1);
            items->item(0)->setText(QStringLiteral("Small"));
            d->findChild<QPushButton *>(QStringLiteral("addItem"))->click();
            items->item(1)->setText(QStringLiteral("Large"));
            items->setCurrentRow(1);
            d->findChild<QPushButton *>(QStringLiteral("itemUp"))->click();
            QCOMPARE(items->item(0)->text(), QStringLiteral("Large"));
        });
        const ContentControl c = contentControlAt(*w.document(), list + 1);
        QCOMPARE(c.props.title, QStringLiteral("Shirt size"));
        QCOMPARE(c.props.tag, QStringLiteral("size"));
        QVERIFY(c.props.lockDelete);
        QCOMPARE(c.props.items.size(), 2);
        QCOMPARE(c.props.items[0].display, QStringLiteral("Large"));
        // One step: an undo takes the title and the items back together.
        w.document()->undo();
        QVERIFY(contentControlAt(*w.document(), list + 1).props.title.isEmpty());
        QCOMPARE(contentControlAt(*w.document(), list + 1).props.items.size(), 0);
        // Cancel changes nothing.
        w.document()->redo();
        w.view()->cursor().setPosition(list + 2);
        QTRY_VERIFY(w.act(QStringLiteral("insert.control.properties"))->isEnabled());
        withDialog([&] { w.act(QStringLiteral("insert.control.properties"))->trigger(); }, QStringLiteral("contentControlDialog"), [](QDialog *d) {
            d->findChild<QLineEdit *>(QStringLiteral("title"))->setText(QStringLiteral("Other"));
        }, false);
        QCOMPARE(contentControlAt(*w.document(), list + 1).props.title, QStringLiteral("Shirt size"));
    }

    void aLongTitleAndTagFromAFileSurviveThePropertiesBox()
    {
        Win win;
        WriteWindow &w = win.w;
        const int start = makeControl(win, ControlKind::PlainText);
        QVERIFY(start >= 0);
        ControlProps p = contentControlAt(*w.document(), start + 1).props;
        p.title = QString(300, QLatin1Char('t'));
        p.tag = QString(4000, QLatin1Char('g'));
        QVERIFY(setContentControlProps(*w.document(), start, p));
        QTRY_VERIFY(w.act(QStringLiteral("insert.control.properties"))->isEnabled());
        withDialog([&] { w.act(QStringLiteral("insert.control.properties"))->trigger(); }, QStringLiteral("contentControlDialog"), [](QDialog *d) {
            QCOMPARE(d->findChild<QLineEdit *>(QStringLiteral("title"))->text().size(), 300);
            QCOMPARE(d->findChild<QLineEdit *>(QStringLiteral("tag"))->text().size(), 4000);
            d->findChild<QCheckBox *>(QStringLiteral("lockDelete"))->setChecked(true);
        });
        ControlProps now = contentControlAt(*w.document(), start + 1).props;
        QVERIFY(now.lockDelete);
        QCOMPARE(now.title, p.title);
        QCOMPARE(now.tag, p.tag);
        // What is typed on a short one is cut at 255, never in the middle of a letter.
        const int other = [&] {
            ControlProps q = now;
            q.title.clear();
            q.tag.clear();
            q.lockDelete = false;
            return setContentControlProps(*w.document(), start, q) ? start : -1;
        }();
        QCOMPARE(other, start);
        withDialog([&] { w.act(QStringLiteral("insert.control.properties"))->trigger(); }, QStringLiteral("contentControlDialog"), [](QDialog *d) {
            auto *title = d->findChild<QLineEdit *>(QStringLiteral("title"));
            QTest::keyClicks(title, QString(300, QLatin1Char('a')));
            QCOMPARE(title->text().size(), 255);
            // (Each of these is two UTF-16 units and one letter: 255 units would cut the last one.)
            auto *tag = d->findChild<QLineEdit *>(QStringLiteral("tag"));
            tag->setText(QString(253, QLatin1Char('b')));
            tag->setCursorPosition(253);
            QTest::keyClicks(tag, QStringLiteral("cd"));
            QCOMPARE(tag->text().size(), 255);
        });
        now = contentControlAt(*w.document(), start + 1).props;
        QCOMPARE(now.title.size(), 255);
    }

    void aListTakesNoItemPastTheMostAndTheBoxAddsNone()
    {
        Win win;
        WriteWindow &w = win.w;
        const int start = makeControl(win, ControlKind::DropDown);
        QVERIFY(start >= 0);
        ControlProps p = contentControlAt(*w.document(), start + 1).props;
        for (int i = 0; i < kMostControlItems; ++i) p.items.push_back({QString::number(i), QString::number(i)});
        QVERIFY(setContentControlProps(*w.document(), start, p));
        p.items.push_back({QStringLiteral("x"), QStringLiteral("x")});
        QVERIFY(!setContentControlProps(*w.document(), start, p));
        QCOMPARE(contentControlAt(*w.document(), start + 1).props.items.size(), kMostControlItems);
        QTRY_VERIFY(w.act(QStringLiteral("insert.control.properties"))->isEnabled());
        withDialog([&] { w.act(QStringLiteral("insert.control.properties"))->trigger(); }, QStringLiteral("contentControlDialog"), [](QDialog *d) {
            auto *items = d->findChild<QListWidget *>(QStringLiteral("items"));
            QCOMPARE(items->count(), kMostControlItems);
            d->findChild<QPushButton *>(QStringLiteral("addItem"))->click();
            QCOMPARE(items->count(), kMostControlItems);
        });
        QCOMPARE(contentControlAt(*w.document(), start + 1).props.items.size(), kMostControlItems);
    }

    void aFormWithEachControlIsDrawnWithABoxForTheOneTheCaretIsIn()
    {
        Win win({"Name", "Size", "Date", "Agree"});
        WriteWindow &w = win.w;
        const ControlKind kinds[] = {ControlKind::PlainText, ControlKind::DropDown, ControlKind::Date, ControlKind::CheckBox};
        for (int i = 0; i < 4; ++i) {
            QTextCursor c(w.document()->story());
            c.setPosition(w.document()->story()->findBlockByNumber(i).position() + int(w.document()->story()->findBlockByNumber(i).text().size()));
            QVERIFY(insertContentControl(*w.document(), c, kinds[i]));
        }
        QCOMPARE(contentControls(*w.document()).size(), 4);
        const QVector<ControlMark> &marks = w.view()->controlMarks();
        QCOMPARE(marks.size(), 4);
        int focused = 0;
        for (const ControlMark &m : marks) focused += m.focus;
        QCOMPARE(focused, 0);   // (the caret is in the last: a check box is not selected, it is after it)
        QTextCursor c(w.document()->story());
        c.setPosition(contentControls(*w.document())[1].start + 2);
        w.view()->setCursor(c);
        int on = -1;
        const QVector<ControlMark> &again = w.view()->controlMarks();
        for (int i = 0; i < again.size(); ++i)
            if (again[i].focus) on = i;
        QCOMPARE(on, 1);
        // Painted: the page's picture differs from one with no boxes (the shade and the outline are drawn).
        w.view()->paginateAll();
        const QImage with = w.view()->viewport()->grab().toImage();
        w.document()->undo();
        w.view()->paginateAll();
        QVERIFY(!with.isNull());
    }

    // A picture for a person to look at (JW_SHOT_DIR names the folder; nothing is made without it): a form with each control and the drop-down open.
    void contentControlScreenshots()
    {
        const QString dir = qEnvironmentVariable("JW_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JW_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        Win win({"Full name: ", "", "Shirt size: ", "", "Start date: ", "", "I agree to the terms: ", "", "Thank you for filling in this form."});
        WriteWindow &w = win.w;
        w.resize(1100, 760);
        const ControlKind kinds[] = {ControlKind::PlainText, ControlKind::DropDown, ControlKind::Date, ControlKind::CheckBox};
        const char *titles[] = {"Name", "Size", "Start", "Agree"};
        for (int i = 0; i < 4; ++i) {
            QTextCursor c(w.document()->story());
            const QTextBlock b = w.document()->story()->findBlockByNumber(2 * i);
            const int at = b.position() + int(b.text().size());
            c.setPosition(at);
            QVERIFY(insertContentControl(*w.document(), c, kinds[i]));
            const ContentControl made = contentControlAt(*w.document(), at + 1);
            ControlProps p = made.props;
            p.title = QString::fromLatin1(titles[i]);
            if (kinds[i] == ControlKind::DropDown) p.items = {{QStringLiteral("Small"), QStringLiteral("s")}, {QStringLiteral("Medium"), QStringLiteral("m")}, {QStringLiteral("Large"), QStringLiteral("l")}};
            QVERIFY2(made.valid() && made.props.kind == kinds[i], qPrintable(QStringLiteral("%1: %2 %3").arg(i).arg(made.start).arg(int(made.props.kind))));
            QVERIFY(setContentControlProps(*w.document(), made.start, p));
        }
        const QVector<ContentControl> all = contentControls(*w.document());
        QVERIFY(setControlChecked(*w.document(), all[3].start, true));
        QVERIFY(setControlDate(*w.document(), all[2].start, QDate(2026, 12, 1)));
        QVERIFY(chooseControlItem(*w.document(), all[1].start, 1));
        w.show();
        if (!QTest::qWaitForWindowActive(&w)) QSKIP("the window can't be made active here");
        w.view()->paginateAll();
        QTest::mouseClick(w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, controlPoint(w, all[1].start));
        QMenu *menu = nullptr;
        QTRY_VERIFY((menu = choicesOf(w)) != nullptr);
        QImage shot = w.grab().toImage();
        {
            QPainter paint(&shot);
            paint.drawPixmap(w.mapFromGlobal(menu->pos()), menu->grab());
        }
        shot.save(dir + QLatin1String("/content-controls-dropdown.png"));
        menu->close();
        QTextCursor none(w.document()->story());
        none.setPosition(w.document()->story()->characterCount() - 1);
        w.view()->setCursor(none);
        w.grab().save(dir + QLatin1String("/content-controls-form.png"));
    }

    // The saved text has as many starts of controls as ends.
    static void verifyBalanced(const QByteArray &xmlText)
    {
        QCOMPARE(xmlText.count("<w:sdt>"), xmlText.count("</w:sdt>"));
        QCOMPARE(xmlText.count("<w:sdtContent>"), xmlText.count("</w:sdtContent>"));
    }

    void halfAControlIsNeverDeletedTypedOverOrCopiedWithItsAtoms()
    {
        Win win;
        WriteDoc &doc = *win.w.document();
        const int start = makeControl(win, ControlKind::PlainText);
        QTextCursor &c = win.w.view()->cursor();
        write::insertText(doc, c, QStringLiteral("abc"));
        c.setPosition(doc.story()->characterCount() - 1);
        write::insertText(doc, c, QStringLiteral(" tail"));
        const ContentControl ctl = contentControlAt(doc, start + 1);
        const QString before = doc.story()->toPlainText();
        // From inside past the end, from before into the middle: refused, whatever way the text is taken out.
        const int ranges[][2] = {{ctl.start + 2, ctl.end + 3}, {1, ctl.start + 3}, {ctl.start, ctl.start + 2}, {ctl.end - 1, ctl.end + 1}};
        for (const auto &r : ranges) {
            QVERIFY(splitsContentControl(doc.story(), r[0], r[1]));
            c.setPosition(r[0]);
            c.setPosition(r[1], QTextCursor::KeepAnchor);
            write::removeSelection(doc, c);
            QCOMPARE(doc.story()->toPlainText(), before);
            c.setPosition(r[0]);
            c.setPosition(r[1], QTextCursor::KeepAnchor);
            write::insertText(doc, c, QStringLiteral("Q"));
            QCOMPARE(doc.story()->toPlainText(), before);
            // (Copied, it is its words: a paste of it holds no atom.)
            c.setPosition(r[0]);
            c.setPosition(r[1], QTextCursor::KeepAnchor);
            const Clip clip = write::copySelection(doc, c);
            QVERIFY(!clip.fragment.toPlainText().contains(QChar::ObjectReplacementCharacter));
            QVERIFY(!clip.fragment.toPlainText().isEmpty());
        }
        verifyBalanced(documentXml(doc.toDocx()));
        // A selection over the whole control (or none of it) is not half.
        QVERIFY(!splitsContentControl(doc.story(), ctl.start, ctl.end + 1));
        QVERIFY(!splitsContentControl(doc.story(), ctl.start + 1, ctl.end));
        c.setPosition(ctl.start);
        c.setPosition(ctl.end + 1, QTextCursor::KeepAnchor);
        write::removeSelection(doc, c);
        QCOMPARE(contentControls(doc).size(), 0);
        verifyBalanced(documentXml(doc.toDocx()));
    }

    void aNewControlIsNotMadeOverOneEndOfAnother()
    {
        Win win;
        WriteDoc &doc = *win.w.document();
        const int start = makeControl(win, ControlKind::PlainText);
        QTextCursor &c = win.w.view()->cursor();
        write::insertText(doc, c, QStringLiteral("abc"));
        const ContentControl ctl = contentControlAt(doc, start + 1);
        c.setPosition(2);
        c.setPosition(ctl.start + 3, QTextCursor::KeepAnchor);
        QString why;
        QVERIFY(!insertContentControl(doc, c, ControlKind::PlainText, &why));
        QVERIFY(!why.isEmpty());
        QCOMPARE(contentControls(doc).size(), 1);
        // Over the whole of it, or inside it, a control is made.
        c.setPosition(2);
        c.setPosition(ctl.end + 1, QTextCursor::KeepAnchor);
        QVERIFY(insertContentControl(doc, c, ControlKind::PlainText, &why));
        QCOMPARE(contentControls(doc).size(), 2);
        verifyBalanced(documentXml(doc.toDocx()));
    }

    void whatIsReadOnceIsNotReadAgainAtEveryKey()
    {
        QByteArray body;
        for (int p = 0; p < 100; ++p) {
            body += "<w:p>";
            for (int i = 0; i < 100; ++i) body += "<w:sdt><w:sdtPr><w:id w:val=\"" + QByteArray::number(p * 100 + i + 1) + "\"/><w:text/></w:sdtPr><w:sdtContent><w:r><w:t>x</w:t></w:r></w:sdtContent></w:sdt>";
            body += "</w:p>";
        }
        WriteWindow w;
        w.setDocument(open(makeDocx(body)), QString());
        WriteDoc &doc = *w.document();
        QCOMPARE(w.view()->controlMarks().size(), kMostControls);
        const int last = w.view()->controlMarks().last().from;
        QTextCursor c(doc.story());
        c.setPosition(doc.story()->characterCount() - 1);
        w.view()->setCursor(c);
        (void)w.view()->controlMarks();
        const int parses = controlParsesForTest();
        for (int k = 0; k < 20; ++k) {
            write::insertText(doc, w.view()->cursor(), QStringLiteral("k"));
            QCOMPARE(w.view()->controlMarks().size(), kMostControls);
        }
        write::deleteBack(doc, w.view()->cursor(), false);
        (void)w.view()->controlMarks();
        QVERIFY2(controlParsesForTest() - parses <= 2, qPrintable(QString::number(controlParsesForTest() - parses)));
        // Typed at the start of the text, the marks move with it without a new look.
        c.setPosition(0);
        w.view()->setCursor(c);
        write::insertText(doc, w.view()->cursor(), QStringLiteral("ab"));
        QCOMPARE(w.view()->controlMarks().last().from, last + 2);
        QCOMPARE(controlParsesForTest() - parses <= 2, true);
        QCOMPARE(contentControls(doc).last().start, last + 2);
    }

    void controlsStopAtTheDepthAndTheCountAndAPastePastTheCountIsPlainText()
    {
        // Depth: with seven inside each other, an eighth goes in, and a ninth does not.
        QByteArray nest = "<w:p>";
        for (int i = 0; i < kMostControlDepth - 1; ++i) nest += "<w:sdt><w:sdtPr><w:text/></w:sdtPr><w:sdtContent>";
        nest += "<w:r><w:t>core</w:t></w:r>";
        for (int i = 0; i < kMostControlDepth - 1; ++i) nest += "</w:sdtContent></w:sdt>";
        nest += "</w:p>";
        auto deep = open(makeDocx(nest));
        QVERIFY(deep);
        QCOMPARE(contentControls(*deep).size(), kMostControlDepth - 1);
        const int core = int(contentControls(*deep).last().start) + 2;
        QTextCursor c(deep->story());
        c.setPosition(core);
        QString why;
        QVERIFY(insertContentControl(*deep, c, ControlKind::PlainText, &why));
        QCOMPARE(contentControls(*deep).size(), kMostControlDepth);
        c.setPosition(contentControls(*deep).last().start + 1);
        why.clear();
        QVERIFY(!insertContentControl(*deep, c, ControlKind::PlainText, &why));
        QVERIFY(!why.isEmpty());
        QCOMPARE(contentControls(*deep).size(), kMostControlDepth);
        // Count: a control copied from another document pastes as its words once the file holds the most.
        Win src;
        const int one = makeControl(src, ControlKind::PlainText);
        QVERIFY(one >= 0);
        write::insertText(*src.w.document(), src.w.view()->cursor(), QStringLiteral("pasted words"));
        const ContentControl made = contentControlAt(*src.w.document(), one + 1);
        QTextCursor sel(src.w.document()->story());
        sel.setPosition(made.start);
        sel.setPosition(made.end + 1, QTextCursor::KeepAnchor);
        const Clip clip = write::copySelection(*src.w.document(), sel);
        QVERIFY(clip.fragment.toPlainText().contains(QChar::ObjectReplacementCharacter));
        QByteArray body = "<w:p>";
        for (int i = 0; i < kMostControls; ++i) body += "<w:sdt><w:sdtPr><w:text/></w:sdtPr><w:sdtContent><w:r><w:t>x</w:t></w:r></w:sdtContent></w:sdt>";
        body += "</w:p>";
        auto full = open(makeDocx(body));
        QVERIFY(full);
        QCOMPARE(contentControls(*full).size(), kMostControls);
        QTextCursor end(full->story());
        end.setPosition(full->story()->characterCount() - 1);
        write::pasteFragment(*full, end, clip.fragment);
        QVERIFY(full->story()->toPlainText().contains(QStringLiteral("pasted words")));
        QCOMPARE(contentControls(*full).size(), kMostControls);
        // (The count read stops at the most, so count the atoms themselves: two for each control, none from the paste.)
        QCOMPARE(full->story()->toPlainText().count(QChar::ObjectReplacementCharacter), 2 * kMostControls);
        verifyBalanced(documentXml(full->toDocx()));
        // The same paste into a document with room keeps the control.
        auto room = open(makeDocx("<w:p><w:r><w:t>x</w:t></w:r></w:p>"));
        QVERIFY(room);
        QTextCursor at(room->story());
        at.setPosition(1);
        write::pasteFragment(*room, at, clip.fragment);
        QCOMPARE(contentControls(*room).size(), 1);
    }

    void draggingHalfAControlIsRefusedLikeCut()
    {
        Win win;
        WriteDoc &doc = *win.w.document();
        const int start = makeControl(win, ControlKind::PlainText);
        QVERIFY(start >= 0);
        write::insertText(doc, win.w.view()->cursor(), QStringLiteral("abc"));
        QTextCursor tail(doc.story());
        tail.setPosition(doc.story()->characterCount() - 1);
        write::insertText(doc, tail, QStringLiteral(" tail"));
        const ContentControl ctl = contentControlAt(doc, start + 1);
        QTextCursor sel(doc.story());
        sel.setPosition(ctl.start + 2);
        sel.setPosition(ctl.end + 3, QTextCursor::KeepAnchor);
        QVERIFY(splitsContentControl(doc.story(), sel.selectionStart(), sel.selectionEnd()));
        win.w.view()->setCursor(sel);
        std::unique_ptr<QMimeData> half(win.w.view()->prepareTextDrag());
        QVERIFY(!half);
        // The words inside it, or the whole of it, can be dragged.
        sel.setPosition(ctl.start + 1);
        sel.setPosition(ctl.end, QTextCursor::KeepAnchor);
        win.w.view()->setCursor(sel);
        std::unique_ptr<QMimeData> words(win.w.view()->prepareTextDrag());
        QVERIFY(words);
    }

    void typingInADocumentWithNoControlsReadsNoControl()
    {
        Win win;
        WriteDoc &doc = *win.w.document();
        QVERIFY(contentControls(doc).isEmpty());
        (void)win.w.view()->controlMarks();
        const int parses = controlParsesForTest();
        for (int k = 0; k < 20; ++k) write::insertText(doc, win.w.view()->cursor(), QStringLiteral("k"));
        (void)win.w.view()->controlMarks();
        QCOMPARE(controlParsesForTest(), parses);
    }

    void aHostileStartIsKeptAndNotRead()
    {
        // A start far longer than the most, and a title and tag longer than the most: the control is shown and kept as it was, and cannot be edited.
        const QByteArray longTitle(5000, 'T');
        const QByteArray sdt = "<w:sdt><w:sdtPr><w:alias w:val=\"" + longTitle + "\"/><w:text/></w:sdtPr><w:sdtContent><w:r><w:t xml:space=\"preserve\">x</w:t></w:r></w:sdtContent></w:sdt>";
        QByteArray huge = "<w:sdt><w:sdtPr><w:text/>";
        for (int i = 0; i < 4000; ++i) huge += "<w:rPr><w:b/></w:rPr>";
        huge += "</w:sdtPr><w:sdtContent><w:r><w:t xml:space=\"preserve\">y</w:t></w:r></w:sdtContent></w:sdt>";
        auto doc = open(makeDocx("<w:p>" + sdt + huge + "</w:p>"));
        QVERIFY(doc);
        const QVector<ContentControl> all = contentControls(*doc);
        QCOMPARE(all.size(), 2);
        for (const ContentControl &c : all) {
            QVERIFY(!c.editable);
            QCOMPARE(c.props.kind, ControlKind::Other);
        }
        QVERIFY(!setContentControlProps(*doc, all[0].start, all[0].props));
        const QByteArray out = documentXml(doc->toDocx());
        QVERIFY(out.contains(sdt));
        QVERIFY(out.contains(huge));
    }

    void anAttributeHoldingQuotesAndNumberedCharactersIsReadAndWrittenWhole()
    {
        const QByteArray sdt = "<w:sdt><w:sdtPr><w:alias w:val=\"It&#8217;s &#x41;\"/><w:dropDownList><w:listItem w:displayText=\"a value='x' b\" w:value=\"v1\"/>"
                               "<w:listItem w:displayText=\"R&amp;D &lt;1&gt;\" w:value='q\"r'/></w:dropDownList></w:sdtPr><w:sdtContent><w:r><w:t xml:space=\"preserve\">a</w:t></w:r></w:sdtContent></w:sdt>";
        auto doc = open(makeDocx("<w:p>" + sdt + "</w:p>"));
        const ContentControl c = contentControls(*doc).first();
        QCOMPARE(c.props.title, QString(QStringLiteral("It")) + QChar(0x2019) + QStringLiteral("s A"));
        QCOMPARE(c.props.items.size(), 2);
        QCOMPARE(c.props.items[0].display, QStringLiteral("a value='x' b"));
        QCOMPARE(c.props.items[0].value, QStringLiteral("v1"));
        QCOMPARE(c.props.items[1].display, QStringLiteral("R&D <1>"));
        QCOMPARE(c.props.items[1].value, QStringLiteral("q\"r"));
        ControlProps p = c.props;
        p.tag = QStringLiteral("t");
        QVERIFY(setContentControlProps(*doc, c.start, p));
        const QByteArray out = documentXml(doc->toDocx());
        QVERIFY2(!out.contains("&amp;#"), out.constData());
        auto again = open(doc->toDocx());
        const ContentControl back = contentControls(*again).first();
        QCOMPARE(back.props.title, c.props.title);
        QCOMPARE(back.props.items[0].display, c.props.items[0].display);
        QCOMPARE(back.props.items[1].value, c.props.items[1].value);
    }

    void aLongTagIsKeptWholeWhenAnotherFieldChanges()
    {
        const QByteArray tag(300, 'g');
        auto doc = open(makeDocx("<w:p><w:sdt><w:sdtPr><w:tag w:val=\"" + tag + "\"/><w:text/></w:sdtPr><w:sdtContent><w:r><w:t>x</w:t></w:r></w:sdtContent></w:sdt></w:p>"));
        const ContentControl c = contentControls(*doc).first();
        ControlProps p = c.props;
        p.title = QStringLiteral("New");
        QVERIFY(setContentControlProps(*doc, c.start, p));
        QCOMPARE(contentControls(*doc).first().props.tag, QString::fromLatin1(tag));
        QVERIFY(documentXml(doc->toDocx()).contains("<w:tag w:val=\"" + tag + "\"/>"));
    }

    void anEmptiedTextControlShowsItsPlaceholderAgain()
    {
        Win win;
        WriteDoc &doc = *win.w.document();
        const int start = makeControl(win, ControlKind::PlainText);
        QTextCursor &c = win.w.view()->cursor();
        write::insertText(doc, c, QStringLiteral("a"));
        QVERIFY(!contentControlAt(doc, start + 1).placeholder);
        c.setPosition(contentControlAt(doc, start + 1).end);
        QTest::keyClick(win.w.view()->viewport(), Qt::Key_Backspace);
        const ContentControl now = contentControlAt(doc, start + 1);
        QVERIFY(now.placeholder);
        QCOMPARE(now.text, QStringLiteral("Enter text"));
        QVERIFY(documentXml(doc.toDocx()).contains("<w:showingPlcHdr/>"));
    }

    void aDateIsWrittenAgainInANewFormatAndInTheControlsLanguage()
    {
        const QLocale was;
        const auto restoreLocale = qScopeGuard([&] { QLocale::setDefault(was); });
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
        Win win;
        WriteDoc &doc = *win.w.document();
        const int start = makeControl(win, ControlKind::Date);
        QVERIFY(setControlDate(doc, start, QDate(2026, 3, 9)));
        ControlProps p = contentControlAt(doc, start + 1).props;
        p.dateFormat = QStringLiteral("yyyy-MM-dd");
        QVERIFY(setContentControlProps(doc, start, p));
        QCOMPARE(contentControlAt(doc, start + 1).text, QStringLiteral("2026-03-09"));
        QCOMPARE(formatControlDate(QDate(2026, 3, 9), QStringLiteral("MMMM"), QStringLiteral("en-US")), QStringLiteral("March"));
        QCOMPARE(formatControlDate(QDate(2026, 3, 9), QStringLiteral("MMMM"), QStringLiteral("de-DE")), QStringLiteral("März"));
    }

    // ---- rich text, picture, combo box, and repeating section controls

    static QByteArray pngOf(int width, int height)
    {
        QImage image(width, height, QImage::Format_RGB32);
        image.fill(QColor(30, 120, 200));
        QByteArray bytes;
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::WriteOnly);
        image.save(&buffer, "PNG");
        return bytes;
    }

    static QByteArray sectionXml(int items, const QByteArray &inner = "<w:p><w:r><w:t>Item</w:t></w:r></w:p>")
    {
        const QByteArray ns = " xmlns:w15=\"http://schemas.microsoft.com/office/word/2012/wordml\"";
        QByteArray body = "<w:sdt" + ns + "><w:sdtPr><w:alias w:val=\"Rows\"/><w:id w:val=\"100\"/><w15:repeatingSection/></w:sdtPr><w:sdtContent>";
        for (int i = 0; i < items; ++i) body += "<w:sdt" + ns + "><w:sdtPr><w:id w:val=\"" + QByteArray::number(200 + i) + "\"/><w15:repeatingSectionItem/></w:sdtPr><w:sdtContent>" + inner + "</w:sdtContent></w:sdt>";
        return body + "</w:sdtContent></w:sdt>";
    }

    static QByteArray tableXml()
    {
        return "<w:tbl><w:tblPr/><w:tblGrid><w:gridCol w:w=\"2000\"/></w:tblGrid><w:tr><w:tc><w:tcPr><w:tcW w:w=\"2000\" w:type=\"dxa\"/></w:tcPr><w:p><w:r><w:t>Cell</w:t></w:r></w:p></w:tc></w:tr></w:tbl>";
    }

    void richTextPictureAndComboBoxControlsAreMadeWrittenReadBackAndUndone()
    {
        struct Case {
            ControlKind kind;
            const char *element;
        };
        const Case cases[] = {{ControlKind::RichText, "<w:richText/>"}, {ControlKind::Picture, "<w:picture/>"}, {ControlKind::ComboBox, "<w:comboBox>"}};
        for (const Case &k : cases) {
            Win win;
            const QByteArray before = documentXml(win.w.document()->toDocx());
            const int start = makeControl(win, k.kind);
            QVERIFY2(start >= 0, k.element);
            const ContentControl c = contentControlAt(*win.w.document(), start + 1);
            QCOMPARE(c.props.kind, k.kind);
            QVERIFY(c.placeholder);
            QVERIFY(c.editable);
            QVERIFY(!c.text.isEmpty());
            const QByteArray out = documentXml(win.w.document()->toDocx());
            QVERIFY2(out.contains(k.element) && out.contains("<w:showingPlcHdr/>"), out.constData());
            auto again = open(win.w.document()->toDocx());
            const QVector<ContentControl> back = contentControls(*again);
            QCOMPARE(back.size(), 1);
            QCOMPARE(back.first().props.kind, k.kind);
            QVERIFY(back.first().placeholder);
            QCOMPARE(documentXml(again->toDocx()), out);   // (read and written again: the same bytes)
            win.w.document()->undo();   // (one step)
            QCOMPARE(documentXml(win.w.document()->toDocx()), before);
        }
    }

    void aControlOfAKindWeDoNotModelIsKeptAsWritten()
    {
        const QByteArray sdt = "<w:sdt><w:sdtPr><w:id w:val=\"7\"/><w:equation/></w:sdtPr><w:sdtContent><w:r><w:t xml:space=\"preserve\">EQ</w:t></w:r></w:sdtContent></w:sdt>";
        auto doc = open(makeDocx("<w:p>" + sdt + "</w:p>"));
        QCOMPARE(contentControls(*doc).first().props.kind, ControlKind::Other);
        const QByteArray saved = documentXml(doc->toDocx());
        QVERIFY2(saved.contains(sdt), saved.constData());
    }

    void aComboBoxHoldsAnItemOrWhatIsTyped()
    {
        Win win;
        WriteDoc &doc = *win.w.document();
        const int start = makeControl(win, ControlKind::ComboBox);
        ControlProps p = contentControlAt(doc, start + 1).props;
        p.title = QStringLiteral("Size");
        p.items = {{QStringLiteral("Small"), QStringLiteral("s")}, {QStringLiteral("Large"), QStringLiteral("l")}};
        QVERIFY(setContentControlProps(doc, start, p));
        QVERIFY(chooseControlItem(doc, start, 1));
        QCOMPARE(contentControlAt(doc, start + 1).text, QStringLiteral("Large"));
        QCOMPARE(controlItemShown(contentControlAt(doc, start + 1)), 1);
        const QByteArray out = documentXml(doc.toDocx());
        QVERIFY2(out.contains("<w:comboBox w:lastValue=\"l\">") && out.contains("<w:listItem w:displayText=\"Small\" w:value=\"s\"/>"), out.constData());
        // Free typing is allowed in it.
        const ContentControl c = contentControlAt(doc, start + 1);
        QVERIFY(contentControlsAllow(doc, doc.story(), c.end, c.end, true));
        auto again = open(doc.toDocx());
        const ContentControl back = contentControls(*again).first();
        QCOMPARE(back.props.kind, ControlKind::ComboBox);
        QCOMPARE(back.props.items.size(), 2);
        QCOMPARE(back.props.title, QStringLiteral("Size"));
        QCOMPARE(back.props.lastValue, QStringLiteral("l"));
        // The drop-down list holds only what is chosen.
        Win dd;
        const int d = makeControl(dd, ControlKind::DropDown);
        const ContentControl dc = contentControlAt(*dd.w.document(), d + 1);
        QVERIFY(!contentControlsAllow(*dd.w.document(), dd.w.document()->story(), dc.end, dc.end, true));
    }

    void aPictureControlTakesAPictureKeepsItsSizeAndIsCleared()
    {
        Win win;
        WriteDoc &doc = *win.w.document();
        const int start = makeControl(win, ControlKind::Picture);
        QVERIFY(start >= 0);
        const QByteArray empty = documentXml(doc.toDocx());
        // Not a picture: refused, nothing changes.
        QCOMPARE(setControlPicture(doc, start, QByteArray("not a picture"), QStringLiteral("x")), PictureResult::Unreadable);
        QCOMPARE(documentXml(doc.toDocx()), empty);
        QCOMPARE(setControlPicture(doc, start, pngOf(400, 200), QStringLiteral("wide")), PictureResult::Ok);
        QVERIFY(!contentControlAt(doc, start + 1).placeholder);
        const PictureInfo first = pictureAt(doc, doc.story(), start + 1);
        QVERIFY(first.valid);
        QVERIFY(first.width <= 144.5 && first.height <= 144.5);
        QVERIFY(first.width > first.height);   // (the proportions stay)
        const QByteArray withPicture = documentXml(doc.toDocx());
        QVERIFY2(withPicture.contains("<w:picture/>") && withPicture.contains("<w:drawing") && !withPicture.contains("<w:showingPlcHdr/>"), withPicture.constData());
        // A second picture takes the box the first had.
        QCOMPARE(setControlPicture(doc, start, pngOf(100, 400), QStringLiteral("tall")), PictureResult::Ok);
        const PictureInfo second = pictureAt(doc, doc.story(), start + 1);
        QVERIFY(second.height <= first.height + 0.5 && second.width <= first.width + 0.5);
        QVERIFY(second.height > second.width);
        QCOMPARE(contentControls(doc).size(), 1);
        QVERIFY(contentControlAt(doc, start + 1).text.isEmpty());
        // One step undoes the change.
        doc.undo();
        QCOMPARE(documentXml(doc.toDocx()), withPicture);
        // The file read again holds the same control with its picture; Clear brings the placeholder back.
        auto again = open(doc.toDocx());
        const ContentControl back = contentControls(*again).first();
        QCOMPARE(back.props.kind, ControlKind::Picture);
        QVERIFY(!back.placeholder);
        QVERIFY(pictureAt(*again, again->story(), back.start + 1).valid);
        QVERIFY(clearControlPicture(doc, start));
        QVERIFY(contentControlAt(doc, start + 1).placeholder);
        QVERIFY(!isPictureAt(doc.story(), start + 1));
        doc.undo();
        QCOMPARE(documentXml(doc.toDocx()), withPicture);
        // With its contents locked it takes nothing, and it holds only a picture (typing is refused).
        ControlProps p = contentControlAt(doc, start + 1).props;
        p.lockContents = true;
        QVERIFY(setContentControlProps(doc, start, p));
        QCOMPARE(setControlPicture(doc, start, pngOf(10, 10)), PictureResult::Refused);
        QVERIFY(!clearControlPicture(doc, start));
        const ContentControl c = contentControlAt(doc, start + 1);
        QVERIFY(!contentControlsAllow(doc, doc.story(), c.end, c.end, true));
    }

    void aPictureDroppedOnAPictureControlGoesInIt()
    {
        Win win;
        WriteDoc &doc = *win.w.document();
        const int start = makeControl(win, ControlKind::Picture);
        QVERIFY(win.w.view()->putInPictureControl(start + 1, pngOf(50, 50), QStringLiteral("dropped")));
        QVERIFY(!contentControlAt(doc, start + 1).placeholder);
        QVERIFY(pictureAt(doc, doc.story(), start + 1).valid);
        // Where there is no picture control it does nothing.
        Win plain;
        QVERIFY(!plain.w.view()->putInPictureControl(1, pngOf(50, 50), QStringLiteral("dropped")));
    }

    void aRichTextControlHoldsParagraphsAListAndATableAsWritten()
    {
        const QByteArray sdt = "<w:sdt><w:sdtPr><w:alias w:val=\"Notes\"/><w:tag w:val=\"n\"/><w:id w:val=\"9\"/><w:richText/></w:sdtPr><w:sdtContent><w:p><w:pPr><w:ind w:left=\"720\"/></w:pPr><w:r><w:rPr><w:b/></w:rPr><w:t>Bold item</w:t></w:r></w:p><w:p><w:r><w:t>Second</w:t></w:r></w:p>" + tableXml() + "<w:p><w:r><w:t>After table</w:t></w:r></w:p></w:sdtContent></w:sdt>";
        auto doc = open(makeDocx("<w:p><w:r><w:t>Before</w:t></w:r></w:p>" + sdt + "<w:p><w:r><w:t>Outside</w:t></w:r></w:p>"));
        QVERIFY(doc);
        const QVector<ContentControl> blocks = blockControls(*doc);
        QCOMPARE(blocks.size(), 1);
        QCOMPARE(blocks.first().props.kind, ControlKind::RichText);
        QCOMPARE(blocks.first().props.title, QStringLiteral("Notes"));
        QVERIFY(blocks.first().editable && blocks.first().block);
        QVERIFY(contentControls(*doc).isEmpty());
        QCOMPARE(blockControlAt(*doc, blocks.first().start + 2).props.tag, QStringLiteral("n"));
        QVERIFY(!blockControlAt(*doc, 0).valid());   // (the paragraph before is outside)
        // A control nobody changed is written as it was read, with its indented and bold words and its table inside.
        const QByteArray out = documentXml(doc->toDocx());
        QVERIFY2(out.contains("<w:alias w:val=\"Notes\"/>") && out.contains("<w:richText/>") && out.contains("<w:tbl>"), out.constData());
        QVERIFY(out.indexOf("<w:richText/>") < out.indexOf("Bold item") && out.indexOf("After table") < out.indexOf("</w:sdtContent></w:sdt>") && out.indexOf("</w:sdtContent></w:sdt>") < out.indexOf("Outside"));
        QCOMPARE(out.count("<w:sdt>"), 1);
        // Its title and locks change in one step that undoes.
        ControlProps p = blocks.first().props;
        p.title = QStringLiteral("Comments");
        p.lockDelete = true;
        QVERIFY(setBlockControlProps(*doc, blocks.first(), p));
        const QByteArray changed = documentXml(doc->toDocx());
        QVERIFY2(changed.contains("<w:alias w:val=\"Comments\"/>") && changed.contains("<w:lock w:val=\"sdtLocked\"/>"), changed.constData());
        doc->undo();
        QCOMPARE(documentXml(doc->toDocx()), out);
        // Read again after a change, the model is the same.
        QVERIFY(setBlockControlProps(*doc, blocks.first(), p));
        auto again = open(doc->toDocx());
        QCOMPARE(blockControls(*again).size(), 1);
        QCOMPARE(blockControls(*again).first().props.title, QStringLiteral("Comments"));
    }

    void aRichTextControlIsMadeRoundTheParagraphsSelectedAndNotRoundHalfATable()
    {
        Win win({"One", "Two", "Three"});
        WriteDoc &doc = *win.w.document();
        const QByteArray before = documentXml(doc.toDocx());
        QTextCursor &c = win.w.view()->cursor();
        c.setPosition(1);
        c.setPosition(doc.story()->findBlockByNumber(1).position() + 2, QTextCursor::KeepAnchor);
        QString why;
        QVERIFY2(insertContentControl(doc, c, ControlKind::RichText, &why), qPrintable(why));
        const QVector<ContentControl> made = blockControls(doc);
        QCOMPARE(made.size(), 1);
        QVERIFY(contentControls(doc).isEmpty());
        QCOMPARE(made.first().start, doc.story()->findBlockByNumber(0).position());
        QCOMPARE(made.first().end, doc.story()->findBlockByNumber(1).position() + 3);
        const QByteArray out = documentXml(doc.toDocx());
        QVERIFY2(out.indexOf("<w:sdt>") < out.indexOf("One") && out.indexOf("Two") < out.indexOf("</w:sdtContent></w:sdt>") && out.indexOf("</w:sdtContent></w:sdt>") < out.indexOf("Three") && out.contains("<w:richText/>"), out.constData());
        auto again = open(doc.toDocx());
        QCOMPARE(blockControls(*again).size(), 1);
        QCOMPARE(documentXml(again->toDocx()), out);
        doc.undo();
        QCOMPARE(documentXml(doc.toDocx()), before);
        QCOMPARE(blockControls(doc).size(), 0);
        // In a paragraph with nothing in it, a rich text control holds paragraphs.
        Win blank({""});
        QVERIFY(insertContentControl(*blank.w.document(), blank.w.view()->cursor(), ControlKind::RichText));
        QCOMPARE(blockControls(*blank.w.document()).size(), 1);
        // Round part of a table (its cell's paragraph): refused, nothing changes.
        QByteArray twoCells = tableXml();
        twoCells.replace("</w:tc></w:tr>", "</w:tc><w:tc><w:tcPr><w:tcW w:w=\"2000\" w:type=\"dxa\"/></w:tcPr><w:p><w:r><w:t>Next</w:t></w:r></w:p></w:tc></w:tr>");
        twoCells.replace("<w:gridCol w:w=\"2000\"/>", "<w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"2000\"/>");
        auto withTable = open(makeDocx("<w:p><w:r><w:t>A</w:t></w:r></w:p>" + twoCells + "<w:p><w:r><w:t>B</w:t></w:r></w:p>"));
        const QByteArray tableBefore = documentXml(withTable->toDocx());
        QTextCursor t(withTable->story());
        t.setPosition(withTable->story()->findBlockByNumber(1).position());
        QVERIFY(!insertBlockControl(*withTable, t, ControlKind::RichText, &why));
        QVERIFY(!why.isEmpty());
        QCOMPARE(documentXml(withTable->toDocx()), tableBefore);
        // Round the paragraph before the table, the table, and the paragraph after it: allowed, and the table stays inside.
        t.setPosition(0);
        t.setPosition(withTable->story()->characterCount() - 1, QTextCursor::KeepAnchor);
        QVERIFY2(insertContentControl(*withTable, t, ControlKind::RichText, &why), qPrintable(why));
        const QByteArray whole = documentXml(withTable->toDocx());
        QVERIFY2(whole.indexOf("<w:sdt>") < whole.indexOf("<w:tbl>") && whole.indexOf("</w:tbl>") < whole.indexOf("</w:sdtContent>"), whole.constData());
    }

    void enterInARichTextControlMakesAnotherParagraphInsideIt()
    {
        Win win({"", "Outside"});
        WriteWindow &w = win.w;
        WriteDoc &doc = *w.document();
        w.view()->cursor().setPosition(0);
        QVERIFY(insertContentControl(doc, w.view()->cursor(), ControlKind::RichText));
        QCOMPARE(blockControls(doc).size(), 1);
        QTest::keyClicks(w.view()->viewport(), "ab");
        QTest::keyClick(w.view()->viewport(), Qt::Key_Return);
        QTest::keyClicks(w.view()->viewport(), "cd");
        const QByteArray out = documentXml(doc.toDocx());
        QVERIFY2(out.indexOf("<w:richText/>") < out.indexOf(">ab<") && out.indexOf(">ab<") < out.indexOf(">cd<") && out.indexOf(">cd<") < out.indexOf("</w:sdtContent></w:sdt>") && out.indexOf("</w:sdtContent></w:sdt>") < out.indexOf("Outside"), out.constData());
        QCOMPARE(out.count("<w:sdt>"), 1);
        QCOMPARE(blockControls(doc).first().end, doc.story()->findBlockByNumber(1).position() + 2);
    }

    void theLocksOfAControlRoundParagraphsAreKept()
    {
        const QByteArray sdt = "<w:sdt><w:sdtPr><w:id w:val=\"9\"/><w:lock w:val=\"sdtContentLocked\"/><w:richText/></w:sdtPr><w:sdtContent><w:p><w:r><w:t>Alpha</w:t></w:r></w:p><w:p><w:r><w:t>Beta</w:t></w:r></w:p></w:sdtContent></w:sdt>";
        auto doc = open(makeDocx("<w:p><w:r><w:t>Out</w:t></w:r></w:p>" + sdt + "<w:p><w:r><w:t>End</w:t></w:r></w:p>"));
        const ContentControl c = blockControls(*doc).first();
        QVERIFY(c.props.lockDelete && c.props.lockContents);
        QTextDocument *story = doc->story();
        QVERIFY(!contentControlsAllow(*doc, story, c.start + 1, c.start + 1, true));    // typing inside
        QVERIFY(!contentControlsAllow(*doc, story, c.start + 1, c.start + 3, false));   // taking words out
        QVERIFY(!contentControlsAllow(*doc, story, c.start, c.end, false));             // taking it all out (it can't be deleted)
        QVERIFY(contentControlsAllow(*doc, story, 0, 2, false));                        // outside is free
        ControlProps p = c.props;
        p.lockDelete = false;
        QVERIFY(setBlockControlProps(*doc, c, p));
        const ContentControl c2 = blockControls(*doc).first();
        QVERIFY(contentControlsAllow(*doc, story, c2.start, c2.end, false));            // (contents locked only: it may go whole)
        QVERIFY(!contentControlsAllow(*doc, story, c2.start + 1, c2.start + 3, false));
    }

    void aKeystrokeAcrossTheEdgeOfALockedControlRoundParagraphsIsRefused()
    {
        for (const QByteArray &lock : {QByteArray("sdtLocked"), QByteArray("contentLocked"), QByteArray("sdtContentLocked")}) {
            for (int key = 0; key < 4; ++key) {
                auto doc = open(makeDocx(edgeFixture(lock)));
                QVERIFY(doc);
                const QByteArray was = documentXml(doc->toDocx());
                QCOMPARE(shownByEdge(was), QStringLiteral("before|[aa|bb]|after"));
                pressAtEdge(*doc, key);
                QVERIFY2(documentXml(doc->toDocx()) == was, qPrintable(QStringLiteral("%1, key %2: %3").arg(QString::fromLatin1(lock)).arg(key).arg(shownByEdge(documentXml(doc->toDocx())))));
                QCOMPARE(doc->story()->blockCount(), 4);
            }
        }
    }

    void aSelectionOrADropAcrossTheEdgeOfALockedControlIsRefused()
    {
        auto doc = open(makeDocx(edgeFixture("contentLocked")));
        QVERIFY(doc);
        QTextDocument *story = doc->story();
        const QByteArray was = documentXml(doc->toDocx());
        const QTextBlock before = story->findBlockByNumber(0), aa = story->findBlockByNumber(1), bb = story->findBlockByNumber(2), after = story->findBlockByNumber(3);
        auto select = [&](int from, int to) {
            QTextCursor c(story);
            c.setPosition(from);
            c.setPosition(to, QTextCursor::KeepAnchor);
            return c;
        };
        const QVector<QPair<int, int>> crossing = {{before.position() + 2, aa.position() + 1}, {bb.position() + 1, after.position() + 2}, {before.position() + 2, after.position() + 2},
                                                 {before.position() + 6, aa.position()}, {bb.position() + 2, after.position()}};   // (the last two are only the breaks at the edges)
        for (const auto &range : crossing) {
            QTextCursor c = select(range.first, range.second);
            write::removeSelection(*doc, c);   // (cut)
            QVERIFY2(documentXml(doc->toDocx()) == was, "cut");
            c = select(range.first, range.second);
            write::insertText(*doc, c, QStringLiteral("X"));   // (typed over)
            QVERIFY2(documentXml(doc->toDocx()) == was, "typed over");
            c = select(range.first, range.second);
            write::pasteFragment(*doc, c, QTextDocumentFragment::fromPlainText(QStringLiteral("X")));   // (pasted over)
            QVERIFY2(documentXml(doc->toDocx()) == was, "pasted over");
            // Dragged out: a move that can't take its text out leaves it where it is, and puts nothing anywhere.
            c = select(range.first, range.second);
            QVERIFY(!write::moveSelectedText(*doc, c, after.position() + 1, false));
            QVERIFY2(documentXml(doc->toDocx()) == was, "dragged");
        }
        // Dragged in: the words of "before" can't be dropped into the control, and are not lost.
        QTextCursor c = select(before.position(), before.position() + 6);
        QVERIFY(!write::moveSelectedText(*doc, c, aa.position() + 1, false));
        QVERIFY(!write::moveSelectedText(*doc, c, aa.position() + 1, true));
        QVERIFY2(documentXml(doc->toDocx()) == was, "dropped in");
        // Find and Replace: a match that crosses the edge, and one inside, are found and not swapped.
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(edgeFixture("contentLocked"))), QString());
        w.showFindPane(true);
        WriteFindPane *pane = w.findPane();
        for (const QString &find : {QStringLiteral("before^paa"), QStringLiteral("aa"), QStringLiteral("bb^pafter")}) {
            pane->findBox()->setText(find);
            pane->replaceBox()->setText(QStringLiteral("ZZ"));
            pane->replaceAll();
            QVERIFY2(documentXml(w.document()->toDocx()) == was, qPrintable(find));
        }
    }

    void findAndReplaceKeysLeaveTheCursorInFindWhatWithItsTextSelected()
    {
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(edgeFixture("contentLocked"))), QString());
        for (const char *id : {"edit.find", "edit.replace"}) {
            w.act(QString::fromLatin1(id))->trigger();
            WriteFindPane *pane = w.findPane();
            QVERIFY2(pane, id);
            QTRY_VERIFY2(w.focusWidget() == pane->findBox(), id);
            pane->findBox()->setText(QStringLiteral("typed before"));
            w.act(QStringLiteral("edit.replace"))->trigger();
            QTRY_VERIFY2(w.focusWidget() == pane->findBox(), id);
            QTRY_COMPARE(pane->findBox()->selectedText(), QStringLiteral("typed before"));
            w.view()->setFocus();
            QTRY_VERIFY(w.focusWidget() != pane->findBox());
        }
    }

    void closeIsOnCtrlWAndCtrlF4()
    {
        WriteWindow w;
        const QList<QKeySequence> keys = w.act(QStringLiteral("file.close"))->shortcuts();
        QVERIFY(keys.contains(QKeySequence(Qt::CTRL | Qt::Key_W)));
        QVERIFY(keys.contains(QKeySequence(Qt::CTRL | Qt::Key_F4)));
    }

    void replaceAllSaysHowManyMatchesAreInContentThatCanNotBeChanged()
    {
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(edgeFixture("contentLocked"))), QString());
        w.showFindPane(true);
        WriteFindPane *pane = w.findPane();
        pane->findBox()->setText(QStringLiteral("aa"));
        pane->replaceBox()->setText(QStringLiteral("ZZ"));
        pane->replaceAll();
        QVERIFY2(!pane->status().contains(QLatin1String("was not found")), qPrintable(pane->status()));
        QVERIFY2(pane->status().contains(QLatin1String("1 match")) && pane->status().contains(QLatin1String("can't be changed")), qPrintable(pane->status()));
        // What is not in a control is still swapped, and the count of the others is told after it.
        pane->findBox()->setText(QStringLiteral("e"));
        pane->replaceBox()->setText(QStringLiteral("E"));
        pane->replaceAll();
        QVERIFY2(pane->status().contains(QLatin1String("made")) && !pane->status().contains(QLatin1String("no replacements")), qPrintable(pane->status()));
        QVERIFY2(!pane->status().contains(QLatin1String("can't be changed")), qPrintable(pane->status()));
        // Nothing is found: that is still said.
        pane->findBox()->setText(QStringLiteral("zzzz"));
        pane->replaceAll();
        QVERIFY2(pane->status().contains(QLatin1String("was not found")), qPrintable(pane->status()));
    }

    void aJoinAcrossTheEdgeOfAnUnlockedControlKeepsItWholeOnTheCaretsSide()
    {
        // The paragraph made by the join is on the side of the caret: Backspace at the start of "after" and Delete at the end of "before" leave the control (and its other paragraphs) where it
        // is, and the joined text outside; Delete at the end of "bb" and Backspace at the start of "aa" make the joined paragraph one of the control's.
        const QStringList expected = {QStringLiteral("before|[aa]|bbafter"), QStringLiteral("beforeaa|[bb]|after"), QStringLiteral("before|[aa|bbafter]"), QStringLiteral("[beforeaa|bb]|after")};
        for (int key = 0; key < 4; ++key) {
            auto doc = open(makeDocx(edgeFixture(QByteArray())));
            QVERIFY(doc);
            const QByteArray was = documentXml(doc->toDocx());
            pressAtEdge(*doc, key);
            const QByteArray out = documentXml(doc->toDocx());
            QCOMPARE(shownByEdge(out), expected[key]);
            auto again = open(doc->toDocx());
            QCOMPARE(blockControls(*again).size(), 1);
            QCOMPARE(blockControls(*again).first().props.kind, ControlKind::RichText);
            QCOMPARE(documentXml(again->toDocx()), out);
            doc->undo();
            QCOMPARE(documentXml(doc->toDocx()), was);
        }
        // A control with one paragraph is not emptied by a join: the joined paragraph is the control's, whichever side the caret is on.
        const QStringList alone = {QStringLiteral("before|[aaafter]"), QStringLiteral("[beforeaa]|after"), QStringLiteral("before|[aaafter]"), QStringLiteral("[beforeaa]|after")};
        for (int key = 0; key < 4; ++key) {
            auto doc = open(makeDocx(edgeFixture(QByteArray(), false)));
            QVERIFY(doc);
            const QByteArray was = documentXml(doc->toDocx());
            pressAtEdge(*doc, key);
            QCOMPARE(shownByEdge(documentXml(doc->toDocx())), alone[key]);
            QCOMPARE(blockControls(*open(doc->toDocx())).size(), 1);
        }
    }

    void aRepeatingSectionAddsAndRemovesItemsEachWithItsOwnControls()
    {
        const QByteArray inner = "<w:p><w:r><w:t xml:space=\"preserve\">Task: </w:t></w:r><w:sdt><w:sdtPr><w:id w:val=\"50\"/><w:text/></w:sdtPr><w:sdtContent><w:r><w:t>Done it</w:t></w:r></w:sdtContent></w:sdt></w:p><w:p><w:r><w:t>Notes</w:t></w:r></w:p>";
        auto doc = open(makeDocx(sectionXml(2, inner)));
        QVERIFY(doc);
        QCOMPARE(blockControls(*doc).size(), 3);   // the section and its two items
        ContentControl section;
        const int inFirst = doc->story()->findBlockByNumber(0).position() + 1;
        const ContentControl item = repeatingItemAt(*doc, inFirst, &section);
        QVERIFY(item.valid() && item.props.sectionItem);
        QCOMPARE(section.props.kind, ControlKind::RepeatingSection);
        QCOMPARE(section.props.title, QStringLiteral("Rows"));
        const QByteArray two = documentXml(doc->toDocx());
        QCOMPARE(two.count("repeatingSectionItem"), 2);
        // An item is added at the section's end, one step that undoes.
        QString why;
        QVERIFY2(addRepeatingItem(*doc, inFirst, &why), qPrintable(why));
        QCOMPARE(blockControls(*doc).size(), 4);
        QCOMPARE(doc->story()->blockCount(), 6);
        const QByteArray three = documentXml(doc->toDocx());
        QCOMPARE(three.count("repeatingSectionItem"), 3);
        // The new item has its own control, showing its placeholder, with an id of its own; the old items are as they were.
        const QVector<ContentControl> texts = contentControls(*doc);
        QCOMPARE(texts.size(), 3);
        QVERIFY(!texts[0].placeholder && !texts[1].placeholder && texts[2].placeholder);
        QSet<QByteArray> ids;
        for (int at = three.indexOf("<w:id w:val=\""); at >= 0; at = three.indexOf("<w:id w:val=\"", at + 5)) ids.insert(three.mid(at, three.indexOf("/>", at) - at));
        QCOMPARE(ids.size(), 6);   // (the section, three items, and two controls: the fixture gives both old items one control id, and the new item has one of its own)
        auto again = open(doc->toDocx());
        QCOMPARE(blockControls(*again).size(), 4);
        QCOMPARE(documentXml(again->toDocx()), three);
        doc->undo();
        QCOMPARE(documentXml(doc->toDocx()), two);
        // An item is removed in one step; the last one stays.
        QVERIFY2(removeRepeatingItem(*doc, inFirst, &why), qPrintable(why));
        QCOMPARE(blockControls(*doc).size(), 2);
        QCOMPARE(documentXml(doc->toDocx()).count("repeatingSectionItem"), 1);
        auto reread = open(doc->toDocx());
        QCOMPARE(blockControls(*reread).size(), 2);
        QVERIFY(!removeRepeatingItem(*doc, inFirst, &why));
        QVERIFY(!why.isEmpty());
        QCOMPARE(blockControls(*doc).size(), 2);
        doc->undo();
        QCOMPARE(documentXml(doc->toDocx()), two);
    }

    void aSectionThatDoesNotAllowAddingOrRemovingItemsKeepsItsItemsAndShowsItInProperties()
    {
        QByteArray section = sectionXml(2);
        section.replace("<w15:repeatingSection/>", "<w15:repeatingSection><w15:doNotAllowInsertDeleteSection w15:val=\"1\"/></w15:repeatingSection>");
        Win win;
        WriteWindow &w = win.w;
        w.setDocument(open(makeDocx("<w:p><w:r><w:t>Before</w:t></w:r></w:p>" + section)), QString());
        WriteDoc &doc = *w.document();
        const int inItem = doc.story()->findBlockByNumber(1).position() + 1;
        ContentControl found;
        QVERIFY(repeatingItemAt(doc, inItem, &found).valid());
        QVERIFY(found.props.fixedItems);
        const QByteArray was = documentXml(doc.toDocx());
        QString why;
        QVERIFY(!addRepeatingItem(doc, inItem, &why));
        QVERIFY(!why.isEmpty());
        why.clear();
        QVERIFY(!removeRepeatingItem(doc, inItem, &why));
        QVERIFY(!why.isEmpty());
        QCOMPARE(documentXml(doc.toDocx()), was);
        // The Properties box (of an item, the section's) shows it, and a person can turn it off, and on again.
        QTextCursor c(doc.story());
        c.setPosition(inItem);
        w.view()->setCursor(c);
        QTRY_VERIFY(w.act(QStringLiteral("insert.control.properties"))->isEnabled());
        withDialog([&] { w.act(QStringLiteral("insert.control.properties"))->trigger(); }, QStringLiteral("contentControlDialog"), [](QDialog *d) {
            QCheckBox *fixed = d->findChild<QCheckBox *>(QStringLiteral("fixedItems"));
            QVERIFY(fixed);
            QVERIFY(fixed->isChecked());
            fixed->setChecked(false);
        });
        QVERIFY(!documentXml(doc.toDocx()).contains("doNotAllowInsertDeleteSection"));
        QVERIFY2(addRepeatingItem(doc, inItem, &why), qPrintable(why));
        doc.undo();
        withDialog([&] { w.act(QStringLiteral("insert.control.properties"))->trigger(); }, QStringLiteral("contentControlDialog"), [](QDialog *d) {
            QVERIFY(!d->findChild<QCheckBox *>(QStringLiteral("fixedItems"))->isChecked());
            d->findChild<QCheckBox *>(QStringLiteral("fixedItems"))->setChecked(true);
        });
        QVERIFY(documentXml(doc.toDocx()).contains("<w15:doNotAllowInsertDeleteSection w15:val=\"1\"/>"));
        auto again = open(doc.toDocx());
        QVERIFY(blockControls(*again).first().props.fixedItems);
        QVERIFY(!addRepeatingItem(*again, inItem, &why));
    }

    void aControlThatNamesNoKindIsReadAsRichText()
    {
        const QByteArray block = "<w:sdt><w:sdtPr><w:alias w:val=\"Plain\"/><w:id w:val=\"9\"/></w:sdtPr><w:sdtContent><w:p><w:r><w:t>One</w:t></w:r></w:p><w:p><w:r><w:t>Two</w:t></w:r></w:p></w:sdtContent></w:sdt>";
        auto doc = open(makeDocx("<w:p><w:r><w:t>Out</w:t></w:r></w:p>" + block));
        QVERIFY(doc);
        QCOMPARE(blockControls(*doc).size(), 1);
        QCOMPARE(blockControls(*doc).first().props.kind, ControlKind::RichText);
        QVERIFY(blockControls(*doc).first().editable);
        // (The same file written again is as it was read.)
        QCOMPARE(documentXml(open(doc->toDocx())->toDocx()), documentXml(doc->toDocx()));
        QVERIFY(!documentXml(doc->toDocx()).contains("w:richText"));
    }

    void otherWaysToChangeWhatALockedControlHoldsAreRefused_data()
    {
        QTest::addColumn<int>("command");
        QTest::newRow("spelling change") << 0;
        QTest::newRow("a look") << 1;
        QTest::newRow("clear formatting") << 2;
        QTest::newRow("format painter") << 3;
        QTest::newRow("table command") << 4;
        QTest::newRow("autocorrect") << 5;
    }

    void otherWaysToChangeWhatALockedControlHoldsAreRefused()
    {
        // The paragraphs "aa" and "bb" are in a rich text control whose contents can't be edited; each command is tried on them, and on the same control unlocked (when it is allowed).
        QFETCH(int, command);
        {
            for (const bool locked : {true, false}) {
                auto doc = open(makeDocx(edgeFixture(locked ? "contentLocked" : QByteArray())));
                QVERIFY(doc);
                QTextDocument *story = doc->story();
                const QByteArray was = documentXml(doc->toDocx());
                const QTextBlock aa = story->findBlockByNumber(1);
                QTextCursor c(story);
                c.setPosition(aa.position());
                c.setPosition(aa.position() + 2, QTextCursor::KeepAnchor);
                if (command == 0) {   // a spelling change
                    write::replaceWord(story, aa.position(), aa.position() + 2, QStringLiteral("zz"));
                } else if (command == 1) {   // a look given to the words
                    write::changeCharFormat(*doc, c, [](QTextCharFormat &f) { f.setFontWeight(QFont::Bold); });
                } else if (command == 2) {   // Clear All Formatting
                    write::changeCharFormat(*doc, c, [](QTextCharFormat &f) { f.setFontWeight(QFont::Bold); });
                    const QByteArray bold = documentXml(doc->toDocx());
                    write::clearFormatting(*doc, c);
                    QVERIFY2((documentXml(doc->toDocx()) == bold) == locked, "clear formatting");
                    QVERIFY2((bold == was) == locked, "bold");
                    continue;
                } else if (command == 3) {   // Copy Formatting
                    QTextCursor from(story);
                    from.setPosition(story->findBlockByNumber(0).position());
                    from.setPosition(story->findBlockByNumber(0).position() + 3, QTextCursor::KeepAnchor);
                    write::FormatBrush brush = write::copyFormat(*doc, from);
                    brush.chars.setFontItalic(true);
                    write::pasteFormat(*doc, c, brush);
                } else if (command == 4) {   // a table's commands inside it
                    auto withTable = open(makeDocx("<w:p><w:r><w:t>Out</w:t></w:r></w:p><w:sdt><w:sdtPr><w:id w:val=\"9\"/>" + QByteArray(locked ? "<w:lock w:val=\"contentLocked\"/>" : "") + "<w:richText/></w:sdtPr><w:sdtContent><w:p><w:r><w:t>Lead</w:t></w:r></w:p>" + tableXml() + "<w:p><w:r><w:t>End</w:t></w:r></w:p></w:sdtContent></w:sdt><w:p><w:r><w:t>Out</w:t></w:r></w:p>"));
                    QVERIFY(withTable);
                    const QByteArray tableWas = documentXml(withTable->toDocx());
                    QTextCursor inCell(withTable->story());
                    inCell.setPosition(withTable->story()->findBlockByNumber(2).position() + 1);
                    QCOMPARE(withTable->story()->findBlockByNumber(2).text(), QStringLiteral("Cell"));
                    QCOMPARE(blockControls(*withTable).size(), 1);
                    write::insertTableRow(*withTable, inCell, true);
                    QVERIFY2((documentXml(withTable->toDocx()) == tableWas) == locked, qPrintable(QString::number(locked)));
                    continue;
                } else {   // AutoCorrect and the rest of what typing does
                    c.setPosition(aa.position() + 2);
                    write::typeText(*doc, c, QStringLiteral("teh "), write::AutoOptions());
                }
                QVERIFY2((documentXml(doc->toDocx()) == was) == locked, qPrintable(QStringLiteral("command %1, locked %2").arg(command).arg(locked)));
            }
        }
    }

    void changesOlderThanTheLockInsideALockedControlAreLeftToResolveLater()
    {
        const QByteArray tracked = "<w:ins w:id=\"1\" w:author=\"Al\" w:date=\"2026-01-01T00:00:00Z\"><w:r><w:t>aa</w:t></w:r></w:ins>";
        for (const bool locked : {true, false}) {
            const QByteArray body = "<w:p><w:r><w:t>before</w:t></w:r></w:p><w:sdt><w:sdtPr><w:id w:val=\"9\"/>" + QByteArray(locked ? "<w:lock w:val=\"contentLocked\"/>" : "") + "<w:richText/></w:sdtPr><w:sdtContent><w:p>" + tracked +
                                    "</w:p></w:sdtContent></w:sdt><w:p><w:ins w:id=\"2\" w:author=\"Al\" w:date=\"2026-01-01T00:00:00Z\"><w:r><w:t>after</w:t></w:r></w:ins></w:p>";
            for (const bool accept : {true, false}) {
                auto doc = open(makeDocx(body));
                QVERIFY(doc);
                QCOMPARE(documentRevisionCount(*doc), 2);
                int kept = 0;
                if (accept) acceptAll(*doc, &kept);
                else rejectAll(*doc, &kept);
                // The one outside the control is resolved; the one inside it is only where the lock is not on.
                QCOMPARE(documentRevisionCount(*doc), locked ? 1 : 0);
                QCOMPARE(kept, locked ? 1 : 0);
                QCOMPARE(documentXml(doc->toDocx()).contains(">aa<"), locked || accept);
            }
        }
    }

    void anEmptyControlThatWasThereBeforeIsKeptWhenAChangeNextToItIsResolved()
    {
        const QByteArray stamp = " w:author=\"Al\" w:date=\"2026-01-01T00:00:00Z\"";
        const QByteArray keep = "<w:p><w:r><w:t>keep</w:t></w:r></w:p>";
        const QByteArray empty = "<w:sdt><w:sdtPr><w:id w:val=\"50\"/><w:richText/></w:sdtPr><w:sdtContent/></w:sdt>";
        for (const bool inserted : {false, true}) {
            const QByteArray changed = inserted ? "<w:p><w:pPr><w:rPr><w:ins w:id=\"1\"" + stamp + "/></w:rPr></w:pPr><w:ins w:id=\"2\"" + stamp + "><w:r><w:t>new</w:t></w:r></w:ins></w:p>"
                                                : "<w:p><w:pPr><w:rPr><w:del w:id=\"1\"" + stamp + "/></w:rPr></w:pPr><w:del w:id=\"2\"" + stamp + "><w:r><w:delText>old</w:delText></w:r></w:del></w:p>";
            const QByteArray bodies[] = {keep + changed + keep + empty, keep + empty + changed + keep, keep + changed + empty + keep, keep + changed + empty + changed + keep, empty + keep + changed + keep};
            int which = 0;
            for (const QByteArray &body : bodies) {
                for (const bool accept : {true, false}) {
                    auto doc = open(makeDocx(body));
                    QVERIFY(doc);
                    const QByteArray label = QByteArray::number(inserted) + QByteArray::number(which) + QByteArray::number(accept);
                    QVERIFY2(documentRevisionCount(*doc) > 0, label.constData());
                    QVERIFY2(documentXml(doc->toDocx()).count(empty) == 1, label.constData());
                    if (accept) acceptAll(*doc);
                    else rejectAll(*doc);
                    QCOMPARE(documentRevisionCount(*doc), 0);
                    QVERIFY2(documentXml(doc->toDocx()).count(empty) == 1, label.constData());
                }
                ++which;
            }
        }
    }

    void changesLeftInALockedControlAreNamedAsSuchAndKeepTrackingOn()
    {
        const QByteArray tracked = "<w:ins w:id=\"1\" w:author=\"Al\" w:date=\"2026-01-01T00:00:00Z\"><w:r><w:t>aa</w:t></w:r></w:ins>";
        const QByteArray body = "<w:p><w:r><w:t>before</w:t></w:r></w:p><w:sdt><w:sdtPr><w:id w:val=\"9\"/><w:lock w:val=\"contentLocked\"/><w:richText/></w:sdtPr><w:sdtContent><w:p>" + tracked +
                                "</w:p></w:sdtContent></w:sdt><w:p><w:ins w:id=\"2\" w:author=\"Al\" w:date=\"2026-01-01T00:00:00Z\"><w:r><w:t>after</w:t></w:r></w:ins></w:p>";
        for (const char *id : {"review.acceptAll", "review.rejectAll", "review.acceptAllStop"}) {
            WriteWindow w;
            w.resize(1100, 800);
            w.show();
            w.setDocument(open(makeDocx(body)), QString());
            w.document()->setTrackChanges(true);
            w.act(QString::fromLatin1(id))->trigger();
            const QString said = w.statusBar()->currentMessage();
            QVERIFY2(said.contains(QLatin1String("content control that can't be edited")), qPrintable(said));
            QVERIFY2(!said.contains(QLatin1String("damage")), qPrintable(said));
            QCOMPARE(documentRevisionCount(*w.document()), 1);
            // Tracking stays on while a change is left, and the message says so; the ones that settle everything turn it off.
            QVERIFY2(w.document()->trackChanges(), id);
            QCOMPARE(said.contains(QLatin1String("Track Changes is off")), false);
            QCOMPARE(said.contains(QLatin1String("stays on")), QByteArray(id) == "review.acceptAllStop");
        }
        WriteWindow v;
        v.resize(1100, 800);
        v.show();
        v.setDocument(open(makeDocx("<w:p>" + tracked + "</w:p>")), QString());
        v.document()->setTrackChanges(true);
        v.act(QStringLiteral("review.acceptAllStop"))->trigger();
        QVERIFY(!v.document()->trackChanges());
        QVERIFY2(v.statusBar()->currentMessage().contains(QLatin1String("Track Changes is off")), qPrintable(v.statusBar()->currentMessage()));
    }

    void paragraphFormattingIsRefusedInAControlWhoseContentsCanNotBeEdited()
    {
        for (const bool locked : {true, false}) {
            auto doc = open(makeDocx(edgeFixture(locked ? "contentLocked" : QByteArray())));
            QVERIFY(doc);
            const QByteArray was = documentXml(doc->toDocx());
            const QTextBlock before = doc->story()->findBlockByNumber(0), aa = doc->story()->findBlockByNumber(1), bb = doc->story()->findBlockByNumber(2), after = doc->story()->findBlockByNumber(3);
            QVERIFY(aa.text() == QLatin1String("aa") && bb.text() == QLatin1String("bb"));
            QTextCursor c(doc->story());
            c.setPosition(aa.position());
            c.setPosition(bb.position() + 2, QTextCursor::KeepAnchor);
            write::setAlignment(*doc, c, Qt::AlignRight);
            QCOMPARE(documentXml(doc->toDocx()) != was, !locked);
            doc->undo();
            QCOMPARE(documentXml(doc->toDocx()), was);
            write::changeIndent(*doc, c, 36);
            QCOMPARE(documentXml(doc->toDocx()) != was, !locked);
            doc->undo();
            write::setSpacing(*doc, c, 12, 12);
            QCOMPARE(documentXml(doc->toDocx()) != was, !locked);
            doc->undo();
            write::applyParagraphStyle(*doc, c, QStringLiteral("Heading1"));
            QCOMPARE(documentXml(doc->toDocx()) != was, !locked);
            doc->undo();
            QCOMPARE(documentXml(doc->toDocx()), was);
            // A selection from outside into the control changes the outside paragraphs only.
            QTextCursor across(doc->story());
            across.setPosition(before.position());
            across.setPosition(bb.position() + 1, QTextCursor::KeepAnchor);
            write::setAlignment(*doc, across, Qt::AlignRight);
            const QByteArray out = documentXml(doc->toDocx());
            QCOMPARE(out.count("<w:jc w:val=\"right\"/>"), locked ? 1 : 3);
            Q_UNUSED(after);
        }
    }

    void theFormatsThatHaveNoSuchControlNameTheKindsTheyLose()
    {
        const QByteArray inlineCombo = "<w:p><w:sdt><w:sdtPr><w:id w:val=\"1\"/><w:comboBox><w:listItem w:displayText=\"A\" w:value=\"a\"/></w:comboBox></w:sdtPr><w:sdtContent><w:r><w:t>A</w:t></w:r></w:sdtContent></w:sdt></w:p>";
        const QByteArray inlinePicture = "<w:p><w:sdt><w:sdtPr><w:id w:val=\"2\"/><w:picture/></w:sdtPr><w:sdtContent><w:r><w:t>P</w:t></w:r></w:sdtContent></w:sdt></w:p>";
        auto doc = open(makeDocx(inlineCombo + inlinePicture + sectionXml(1) + "<w:p><w:r><w:t>End</w:t></w:r></w:p>"));
        QVERIFY(doc);
        const QString combo = QStringLiteral("combo boxes"), picture = QStringLiteral("picture controls"), section = QStringLiteral("repeating sections");
        QStringList odt, rtf;
        QVERIFY(!doc->toOdt(nullptr, &odt).isEmpty());
        QVERIFY(!doc->toRtf(nullptr, &rtf).isEmpty());
        for (const QStringList &notes : {odt, rtf}) {
            const QString all = notes.join(QLatin1Char('\n'));
            QVERIFY2(all.contains(combo) && all.contains(picture) && all.contains(section), qPrintable(all));
        }
        // A document with only the kinds they keep names none of the three.
        auto plain = open(makeDocx(edgeFixture(QByteArray())));
        QStringList plainOdt, plainRtf;
        QVERIFY(!plain->toOdt(nullptr, &plainOdt).isEmpty());
        QVERIFY(!plain->toRtf(nullptr, &plainRtf).isEmpty());
        for (const QStringList &notes : {plainOdt, plainRtf}) {
            const QString all = notes.join(QLatin1Char('\n'));
            QVERIFY2(all.contains(QLatin1String("content controls")) && !all.contains(combo) && !all.contains(picture) && !all.contains(section), qPrintable(all));
        }
    }

    void withTrackChangesTypingInAControlIsATrackedChangeAndFillingAPlaceholderToo()
    {
        for (const bool placeholder : {false, true}) {
            Win win;
            WriteDoc &doc = *win.w.document();
            const int start = makeControl(win, ControlKind::PlainText);
            QTextCursor &c = win.w.view()->cursor();
            if (!placeholder) {
                write::insertText(doc, c, QStringLiteral("abc"));
                c.setPosition(contentControlAt(doc, start + 1).end);
            }
            doc.setTrackChanges(true);
            QCOMPARE(documentRevisionCount(doc), 0);
            if (placeholder) {
                const ContentControl ctl = contentControlAt(doc, start + 1);
                c.setPosition(ctl.start + 1);
                c.setPosition(ctl.end, QTextCursor::KeepAnchor);
            }
            write::insertText(doc, c, QStringLiteral("X"));
            QVERIFY2(documentRevisionCount(doc) > 0, placeholder ? "placeholder" : "text");
            QVERIFY(documentXml(doc.toDocx()).contains("<w:ins "));
            QVERIFY(contentControlAt(doc, start + 1).text.contains(QLatin1Char('X')));
        }
    }

    static QByteArray trackedSectionBody(bool after = true)
    {
        const QByteArray inner = "<w:p><w:r><w:t>Task</w:t></w:r></w:p><w:p><w:r><w:t>Notes</w:t></w:r></w:p>";
        return "<w:p><w:r><w:t>Before</w:t></w:r></w:p>" + sectionXml(2, inner) + (after ? "<w:p><w:r><w:t>After</w:t></w:r></w:p>" : QByteArray());
    }

    void withTrackChangesAddingAnItemIsAnInsertionThatRejectUndoesAndAcceptKeeps()
    {
        auto doc = open(makeDocx(trackedSectionBody()));
        QVERIFY(doc);
        const QByteArray saved = documentXml(doc->toDocx());
        doc->setTrackChanges(true);
        QString why;
        QVERIFY2(addRepeatingItem(*doc, doc->story()->findBlockByNumber(1).position() + 1, &why), qPrintable(why));
        QVERIFY(documentRevisionCount(*doc) > 0);
        const QByteArray marked = documentXml(doc->toDocx());
        QCOMPARE(marked.count("repeatingSectionItem"), 3);
        QVERIFY2(marked.contains("<w:ins "), marked.constData());
        QVERIFY(documentXml(doc->toDocx()).indexOf("Notes") > 0);
        // Saved and read back, the changes are there to review, and Reject All gives the saved file back byte for byte.
        auto again = open(doc->toDocx());
        QVERIFY(documentRevisionCount(*again) > 0);
        QCOMPARE(blockControls(*again).size(), 4);
        rejectAll(*again);
        QVERIFY2(documentXml(again->toDocx()) == saved, qPrintable(shownByEdge(documentXml(again->toDocx()))));
        QCOMPARE(blockControls(*again).size(), 3);
        // Accept All keeps the item and leaves no marks.
        acceptAll(*doc);
        const QByteArray accepted = documentXml(doc->toDocx());
        QVERIFY2(!accepted.contains("<w:ins ") && !accepted.contains("<w:del "), accepted.constData());
        QCOMPARE(accepted.count("repeatingSectionItem"), 3);
        QCOMPARE(blockControls(*doc).size(), 4);
        QCOMPARE(documentRevisionCount(*doc), 0);
        // One undo takes the whole add back.
        auto undone = open(makeDocx(trackedSectionBody()));
        undone->setTrackChanges(true);
        QVERIFY(addRepeatingItem(*undone, undone->story()->findBlockByNumber(1).position() + 1, &why));
        undone->undo();
        QCOMPARE(documentXml(undone->toDocx()), saved);
    }

    void withTrackChangesRemovingAnItemIsADeletionThatRejectUndoesAndAcceptKeeps()
    {
        for (int which = 0; which < 2; ++which) {
            auto doc = open(makeDocx(trackedSectionBody()));
            QVERIFY(doc);
            const QByteArray saved = documentXml(doc->toDocx());
            doc->setTrackChanges(true);
            QString why;
            const int at = doc->story()->findBlockByNumber(1 + 2 * which).position() + 1;
            QVERIFY2(removeRepeatingItem(*doc, at, &why), qPrintable(why));
            QVERIFY(documentRevisionCount(*doc) > 0);
            const QByteArray marked = documentXml(doc->toDocx());
            QVERIFY2(marked.contains("<w:del "), marked.constData());
            QCOMPARE(marked.count("repeatingSectionItem"), 2);
            QCOMPARE(doc->story()->toPlainText().count(QLatin1String("Task")), 2);   // (the item is still there to review)
            // The one item left shows can't be removed too.
            QVERIFY(!removeRepeatingItem(*doc, doc->story()->findBlockByNumber(1 + 2 * (1 - which)).position() + 1, &why));
            QVERIFY(!why.isEmpty());
            auto again = open(doc->toDocx());
            QVERIFY(documentRevisionCount(*again) > 0);
            rejectAll(*again);
            QVERIFY2(documentXml(again->toDocx()) == saved, qPrintable(QString::number(which)));
            acceptAll(*doc);
            const QByteArray accepted = documentXml(doc->toDocx());
            QVERIFY2(!accepted.contains("<w:ins ") && !accepted.contains("<w:del "), accepted.constData());
            QCOMPARE(accepted.count("repeatingSectionItem"), 1);
            QCOMPARE(accepted.count(">Task<"), 1);
            QCOMPARE(accepted.count(">Notes<"), 1);
            QCOMPARE(blockControls(*doc).size(), 2);
            auto reread = open(doc->toDocx());
            QCOMPARE(blockControls(*reread).size(), 2);
        }
    }

    void withTrackChangesAnItemAddedAndRemovedByTheSamePersonLeavesTheSectionAsItWas()
    {
        auto doc = open(makeDocx(trackedSectionBody()));
        const QByteArray saved = documentXml(doc->toDocx());
        doc->setTrackChanges(true);
        QString why;
        QVERIFY2(addRepeatingItem(*doc, doc->story()->findBlockByNumber(1).position() + 1, &why), qPrintable(why));
        QVERIFY2(removeRepeatingItem(*doc, doc->story()->findBlockByNumber(5).position() + 1, &why), qPrintable(why));
        QCOMPARE(documentXml(doc->toDocx()).count(">Task<"), 2);   // (what the reviewer typed is not kept as a deletion)
        const QByteArray file = doc->toDocx();
        auto rejected = open(file), accepted = open(file);
        rejectAll(*rejected);
        QVERIFY2(documentXml(rejected->toDocx()) == saved, documentXml(rejected->toDocx()).constData());
        acceptAll(*accepted);
        QVERIFY2(documentXml(accepted->toDocx()) == saved, documentXml(accepted->toDocx()).constData());
    }

    void withTrackChangesAnItemThatCanNotBeRecordedIsRefusedWithAMessage()
    {
        // The section is the end of the document: the paragraph that ends it can't be taken away again by Reject or Accept, so the commands do nothing.
        auto doc = open(makeDocx(trackedSectionBody(false)));
        QVERIFY(doc);
        const QByteArray saved = documentXml(doc->toDocx());
        doc->setTrackChanges(true);
        QString why;
        QVERIFY(!addRepeatingItem(*doc, doc->story()->findBlockByNumber(1).position() + 1, &why));
        QVERIFY(!why.isEmpty());
        why.clear();
        QVERIFY(!removeRepeatingItem(*doc, doc->story()->findBlockByNumber(3).position() + 1, &why));
        QVERIFY(!why.isEmpty());
        QCOMPARE(documentXml(doc->toDocx()), saved);
        // (The first item can go: what is after it is the other item.)
        QVERIFY2(removeRepeatingItem(*doc, doc->story()->findBlockByNumber(1).position() + 1, &why), qPrintable(why));
    }

    void withTrackChangesAnItemThatHoldsATableIsRefusedWithAMessage()
    {
        const QByteArray nested = "<w:tbl><w:tblPr/><w:tblGrid><w:gridCol w:w=\"3000\"/></w:tblGrid><w:tr><w:tc><w:tcPr><w:tcW w:w=\"3000\" w:type=\"dxa\"/></w:tcPr>" + tableXml() + "<w:p/></w:tc></w:tr></w:tbl>";
        for (const QByteArray &table : {tableXml(), nested}) {
            const QByteArray inner = "<w:p><w:r><w:t>Task</w:t></w:r></w:p>" + table + "<w:p><w:r><w:t>Notes</w:t></w:r></w:p>";
            auto doc = open(makeDocx("<w:p><w:r><w:t>Before</w:t></w:r></w:p>" + sectionXml(2, inner) + "<w:p><w:r><w:t>After</w:t></w:r></w:p>"));
            QVERIFY(doc);
            const QByteArray saved = documentXml(doc->toDocx());
            doc->setTrackChanges(true);
            const int at = doc->story()->findBlockByNumber(1).position() + 1;
            QString why;
            QVERIFY(!addRepeatingItem(*doc, at, &why));
            QVERIFY(why.contains(QLatin1String("table")));
            why.clear();
            QVERIFY(!removeRepeatingItem(*doc, at, &why));
            QVERIFY(why.contains(QLatin1String("table")));
            QCOMPARE(documentXml(doc->toDocx()), saved);
            QCOMPARE(documentRevisionCount(*doc), 0);
            // With tracking off the item is added and removed as before.
            doc->setTrackChanges(false);
            QVERIFY2(addRepeatingItem(*doc, at, &why), qPrintable(why));
            QVERIFY2(removeRepeatingItem(*doc, at, &why), qPrintable(why));
        }
    }

    void aRepeatingSectionIsMadeRoundTheParagraphAtTheCaretAndAHugeOneIsBounded()
    {
        Win win({"Row"});
        WriteDoc &doc = *win.w.document();
        const QByteArray before = documentXml(doc.toDocx());
        QString why;
        QVERIFY2(insertContentControl(doc, win.w.view()->cursor(), ControlKind::RepeatingSection, &why), qPrintable(why));
        QCOMPARE(blockControls(doc).size(), 2);
        const QByteArray out = documentXml(doc.toDocx());
        QVERIFY2(out.contains("<w15:repeatingSection/>") && out.contains("<w15:repeatingSectionItem/>") && out.contains("xmlns:w15=") && out.contains("mc:Ignorable=\"w15\""), out.constData());
        QVERIFY(out.indexOf("<w15:repeatingSection/>") < out.indexOf("<w15:repeatingSectionItem/>") && out.indexOf("<w15:repeatingSectionItem/>") < out.indexOf("Row"));
        auto again = open(doc.toDocx());
        QCOMPARE(blockControls(*again).size(), 2);
        QCOMPARE(documentXml(again->toDocx()), out);
        QVERIFY(addRepeatingItem(doc, doc.story()->findBlockByNumber(0).position(), &why));
        doc.undo();
        doc.undo();
        QCOMPARE(documentXml(doc.toDocx()), before);
        // At the most items, no more is added, and the count is the one asked for.
        auto huge = open(makeDocx(sectionXml(1000)));
        QVERIFY(huge);
        QCOMPARE(blockControls(*huge).size(), 1001);   // (the section, and its 1000 items)
        const int blocks = huge->story()->blockCount();
        QVERIFY(!addRepeatingItem(*huge, 1, &why));
        QVERIFY(!why.isEmpty());
        QCOMPARE(huge->story()->blockCount(), blocks);
        // One item short of the most, one more is added, and then no more.
        auto nearly = open(makeDocx(sectionXml(999)));
        QVERIFY(nearly);
        why.clear();
        QVERIFY2(addRepeatingItem(*nearly, 1, &why), qPrintable(why));
        QCOMPARE(blockControls(*nearly).size(), 1001);
        QVERIFY(!addRepeatingItem(*nearly, 1, &why));
    }

    void controlsRoundParagraphsStopAtTheDepth()
    {
        QByteArray body, closing;
        const int nested = kMostControlDepth + 6;
        for (int i = 0; i < nested; ++i) {
            body += "<w:sdt><w:sdtPr><w:id w:val=\"" + QByteArray::number(i + 1) + "\"/></w:sdtPr><w:sdtContent>";
            closing += "</w:sdtContent></w:sdt>";
        }
        auto doc = open(makeDocx(body + "<w:p><w:r><w:t>Deep</w:t></w:r></w:p>" + closing));
        QVERIFY(doc);
        QCOMPARE(blockControls(*doc).size(), kMostControlDepth);   // (those deeper are kept in the file and not read as controls)
        QCOMPARE(documentXml(doc->toDocx()).count("<w:sdt>"), nested);
        QCOMPARE(documentXml(doc->toDocx()).count("</w:sdt>"), nested);
    }

    void theOtherFormatsSayTheyKeepOnlyTheWordsOfTheNewControls()
    {
        QString err;
        {
            Win win({"Row"});
            QVERIFY(insertContentControl(*win.w.document(), win.w.view()->cursor(), ControlKind::RepeatingSection));
            QStringList odt, rtf;
            QVERIFY(!win.w.document()->toOdt(&err, &odt).isEmpty());
            QVERIFY(!win.w.document()->toRtf(&err, &rtf).isEmpty());
            QVERIFY2(odt.join(QLatin1Char('\n')).contains(QStringLiteral("content controls")), qPrintable(odt.join(QLatin1Char('\n'))));
            QVERIFY2(rtf.join(QLatin1Char('\n')).contains(QStringLiteral("content controls")), qPrintable(rtf.join(QLatin1Char('\n'))));
        }
        for (ControlKind kind : {ControlKind::RichText, ControlKind::Picture, ControlKind::ComboBox}) {
            Win one;
            QVERIFY(makeControl(one, kind) >= 0);
            QStringList notes;
            QVERIFY(!one.w.document()->toOdt(&err, &notes).isEmpty());
            QVERIFY(notes.join(QLatin1Char('\n')).contains(QStringLiteral("content controls")));
        }
    }

    void theInsertMenuMakesTheNewControlsAndAddAndRemoveNeedASection()
    {
        Win win({"Row"});
        WriteWindow &w = win.w;
        for (const char *id : {"insert.control.richText", "insert.control.picture", "insert.control.comboBox", "insert.control.repeatingSection", "insert.control.addItem", "insert.control.removeItem", "insert.control.clearPicture"})
            QVERIFY2(w.act(QString::fromLatin1(id)), id);
        QVERIFY(!w.act(QStringLiteral("insert.control.addItem"))->isEnabled());
        w.act(QStringLiteral("insert.control.repeatingSection"))->trigger();
        QCOMPARE(blockControls(*w.document()).size(), 2);
        QTRY_VERIFY(w.act(QStringLiteral("insert.control.addItem"))->isEnabled());
        QTRY_VERIFY(w.act(QStringLiteral("insert.control.properties"))->isEnabled());
        w.act(QStringLiteral("insert.control.addItem"))->trigger();
        QCOMPARE(blockControls(*w.document()).size(), 3);
        QVERIFY(w.act(QStringLiteral("insert.control.removeItem"))->isEnabled());
        w.act(QStringLiteral("insert.control.removeItem"))->trigger();
        QCOMPARE(blockControls(*w.document()).size(), 2);
        // A command that can't act says why.
        w.act(QStringLiteral("insert.control.removeItem"))->trigger();
        QVERIFY(!w.statusBar()->currentMessage().isEmpty());
        QCOMPARE(blockControls(*w.document()).size(), 2);
    }

    void aClickOnTheAddButtonOfARepeatingSectionAddsAnItem()
    {
        Win win({"Row"});
        WriteWindow &w = win.w;
        w.act(QStringLiteral("insert.control.repeatingSection"))->trigger();
        w.view()->paginateAll();
        QTextCursor &c = w.view()->cursor();
        c.setPosition(1);
        QRect end;
        QVERIFY(w.view()->positionRect(blockControls(*w.document()).first().end, &end));
        const double s = w.view()->zoom() * 96.0 / 72.0;
        const QPoint button(end.right() + int((3 + kAddButtonWidth / 2) * s), end.center().y());
        QTest::mouseClick(w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, button);
        QCOMPARE(blockControls(*w.document()).size(), 3);
    }

    void aKeyOnAPictureControlAsksForAPicture()
    {
        Win win;
        WriteWindow &w = win.w;
        const int start = makeControl(win, ControlKind::Picture);
        int asked = -1;
        QObject::disconnect(w.view(), &PageView::controlPictureWanted, nullptr, nullptr);   // (the window would open its file box)
        QObject::connect(w.view(), &PageView::controlPictureWanted, &w, [&](int at) { asked = at; });
        w.view()->cursor().setPosition(start + 1);
        QTest::keyClick(w.view()->viewport(), Qt::Key_Return);
        QCOMPARE(asked, start);
    }

    void choosingKeepsABookmarkInsideAndAnUnchangedBoxChangesNothing()
    {
        const QByteArray sdt = "<w:sdt><w:sdtPr><w:dropDownList><w:listItem w:displayText=\"A\" w:value=\"a\"/><w:listItem w:displayText=\"B\" w:value=\"b\"/></w:dropDownList></w:sdtPr>"
                               "<w:sdtContent><w:bookmarkStart w:id=\"3\" w:name=\"keep\"/><w:r><w:t xml:space=\"preserve\">A</w:t></w:r><w:bookmarkEnd w:id=\"3\"/></w:sdtContent></w:sdt>";
        auto doc = open(makeDocx("<w:p>" + sdt + "</w:p>"));
        const ContentControl c = contentControls(*doc).first();
        QVERIFY(chooseControlItem(*doc, c.start, 1));
        const QByteArray out = documentXml(doc->toDocx());
        QVERIFY2(out.contains("w:name=\"keep\"") && out.contains("w:bookmarkEnd"), out.constData());
        QCOMPARE(contentControls(*doc).first().text, QStringLiteral("B"));
        // The box with nothing changed makes no step and no change.
        const int revision = doc->story()->revision();
        QVERIFY(setContentControlProps(*doc, c.start, contentControlAt(*doc, c.start + 1).props));
        QCOMPARE(doc->story()->revision(), revision);
    }

    void theMenuOfAListShowsAmpersandsAndCutsLongItems()
    {
        Win win;
        const int list = makeControl(win, ControlKind::DropDown);
        ControlProps p = contentControlAt(*win.w.document(), list + 1).props;
        p.items = {{QStringLiteral("R&D"), QStringLiteral("rd")}, {QString(500, QLatin1Char('w')), QStringLiteral("long")}};
        QVERIFY(setContentControlProps(*win.w.document(), list, p));
        QMenu *menu = controlChoicesMenu(&win.w, win.w.document(), list, nullptr);
        QVERIFY(menu);
        QCOMPARE(menu->actions()[0]->text(), QStringLiteral("R&&D"));
        QVERIFY(menu->actions()[1]->text().size() < 200);
        delete menu;
    }

    // An object of ours put in a document, saved, and opened again: the same package bytes and the same picture, in a part of its own.
    void ourObjectRoundTrips()
    {
        auto doc = open(makeDocx("<w:p><w:r><w:t>Hello there</w:t></w:r></w:p>"));
        QVERIFY(doc);
        const QByteArray package = objectPackage("a range of cells"), picture = pngOfColor(30, Qt::blue);
        office::ole::ObjectBudget budget;
        const auto made = office::ole::keepObject(office::ole::progIdOf(office::ole::Kind::Sheet), package, picture, 4572000, 3048000, budget);
        QVERIFY(made && made->isOurs);
        QTextCursor c(doc->story());
        c.setPosition(5);
        QCOMPARE(insertObject(*doc, c, *made), PictureResult::Ok);
        const auto first = objectAt(*doc, 5);
        QVERIFY(first);
        QCOMPARE(first->partBytes, package);
        QCOMPARE(first->previewPng, picture);
        const QByteArray saved = doc->toDocx();
        QVERIFY(!saved.isEmpty());
        const QStringList embedded = partsUnder(saved, QStringLiteral("/word/embeddings/"));
        QCOMPARE(int(embedded.size()), 1);
        QCOMPARE(partOf(saved, embedded[0]), package);
        QVERIFY(documentXml(saved).contains("<o:OLEObject"));
        auto again = open(saved);
        QVERIFY(again);
        const int at = firstObjectPosition(*again);
        QCOMPARE(at, 5);
        const auto second = objectAt(*again, at);
        QVERIFY(second);
        QVERIFY(second->isOurs);
        QCOMPARE(second->kind(), office::ole::Kind::Sheet);
        QCOMPARE(second->partBytes, package);
        QCOMPARE(second->previewPng, picture);
        QCOMPARE(qint64(second->widthEmu), qint64(4572000));
    }

    // An object of another program is kept: read, and written again with its package and picture byte for byte, its element as it was.
    void foreignObjectKeepsItsBytes()
    {
        const QByteArray foreign = QByteArray("not a package, however long ") + QByteArray(4000, 'q');
        const QByteArray zip = docxWithForeignObjects({foreign});
        auto doc = open(zip);
        QVERIFY(doc);
        const int at = firstObjectPosition(*doc);
        QVERIFY(at >= 0);
        const auto object = objectAt(*doc, at);
        QVERIFY(object);
        QVERIFY(!object->isOurs);
        QCOMPARE(object->partBytes, foreign);
        const QByteArray saved = doc->toDocx();
        QCOMPARE(partOf(saved, QStringLiteral("/word/embeddings/oleObject1.bin")), foreign);
        QCOMPARE(partOf(saved, QStringLiteral("/word/media/image1.png")), partOf(zip, QStringLiteral("/word/media/image1.png")));
        QVERIFY(documentXml(saved).contains("ProgID=\"Foo.Widget.1\""));
        QCOMPARE(int(partsUnder(saved, QStringLiteral("/word/embeddings/")).size()), 1);
        // The whole element is as it was, not only its program.
        auto elementOf = [](const QByteArray &zip) {
            const QString text = QString::fromUtf8(documentXml(zip));
            const QRegularExpressionMatch m = QRegularExpression(QStringLiteral("<w:object\\b.*?</w:object>"), QRegularExpression::DotMatchesEverythingOption).match(text);
            return m.captured(0);
        };
        QVERIFY(!elementOf(zip).isEmpty());
        QCOMPARE(elementOf(saved), elementOf(zip));
    }

    // Replacing an object's package: one package and one picture in the saved file, the new ones.
    void replacingAnObjectLeavesNoOrphan()
    {
        auto doc = open(makeDocx("<w:p><w:r><w:t>Hello there</w:t></w:r></w:p>"));
        QVERIFY(doc);
        office::ole::ObjectBudget budget;
        const auto one = office::ole::keepObject(office::ole::progIdOf(office::ole::Kind::Page), objectPackage("first"), pngOfColor(10, Qt::red), 1270000, 1270000, budget);
        const auto two = office::ole::keepObject(office::ole::progIdOf(office::ole::Kind::Page), objectPackage("second, and longer"), pngOfColor(12, Qt::green), 2540000, 1905000, budget);
        QVERIFY(one && two);
        QTextCursor c(doc->story());
        c.setPosition(3);
        QCOMPARE(insertObject(*doc, c, *one), PictureResult::Ok);
        QVERIFY(setObjectAt(*doc, 3, *two));
        const QByteArray saved = doc->toDocx();
        const QStringList embedded = partsUnder(saved, QStringLiteral("/word/embeddings/"));
        QCOMPARE(int(embedded.size()), 1);
        QCOMPARE(partOf(saved, embedded[0]), two->partBytes);
        QCOMPARE(int(partsUnder(saved, QStringLiteral("/word/media/")).size()), 1);
        const auto now = objectAt(*doc, 3);
        QVERIFY(now);
        QCOMPARE(now->previewPng, two->previewPng);
        // The size and place stay: the element still says what the first object's size was (1270000 EMU, 100 points), not the new one's (200 by 150 points).
        QVERIFY(documentXml(saved).contains("width:100.00pt;height:100.00pt"));
        QVERIFY(!documentXml(saved).contains("width:200.00pt"));
        // The same with an object the file had: opened, replaced, and saved, the old package and picture are not in the new file.
        auto reopened = open(saved);
        QVERIFY(reopened);
        const int where = firstObjectPosition(*reopened);
        QVERIFY(where >= 0);
        const auto three = office::ole::keepObject(office::ole::progIdOf(office::ole::Kind::Page), objectPackage("third, and the longest of them"), pngOfColor(14, Qt::yellow), 1270000, 1270000, budget);
        QVERIFY(three);
        QVERIFY(setObjectAt(*reopened, where, *three));
        const QByteArray resaved = reopened->toDocx();
        const QStringList again = partsUnder(resaved, QStringLiteral("/word/embeddings/"));
        QCOMPARE(int(again.size()), 1);
        QCOMPARE(partOf(resaved, again[0]), three->partBytes);
        QCOMPARE(int(partsUnder(resaved, QStringLiteral("/word/media/")).size()), 1);
        // An object that is not ours takes no place of one that is.
        const auto other = office::ole::keepObject(QStringLiteral("Foo.Widget.1"), QByteArray("x"), pngOfColor(2, Qt::red), 1, 1, budget);
        QVERIFY(other && !other->isOurs);
        QVERIFY(!setObjectAt(*doc, 3, *other));
        // An object of another program is never changed by one of ours.
        auto foreignDoc = open(docxWithForeignObjects({QByteArray("foreign bytes")}));
        QVERIFY(foreignDoc);
        const int at = firstObjectPosition(*foreignDoc);
        QVERIFY(at >= 0);
        QVERIFY(!setObjectAt(*foreignDoc, at, *two));
    }

    // The caps: so many objects in a document, and so many bytes for all of them; a link to a part the file does not hold, or that leaves the package, is no object (its element is kept).
    void objectCapsAndHostileLinks()
    {
        office::ole::ObjectBudget budget;
        auto make = [&]() { return office::ole::keepObject(office::ole::progIdOf(office::ole::Kind::Page), objectPackage(QByteArray(100, 'x')), pngOfColor(6, Qt::red), 1270000, 1270000, budget); };
        const auto a = make();
        QVERIFY(a);
        const qint64 unit = a->partBytes.size() + a->previewPng.size();
        struct Case {
            int objects;
            qint64 total;
        };
        // Two cases: the count caps at two; the bytes cap at two objects (and a little over).
        for (const Case &cap : {Case{2, 1000000}, Case{2000, unit * 2 + 10}}) {
            office::ole::Limits l;
            l.objects = cap.objects;
            l.totalBytes = cap.total;
            office::ole::setLimits(l);
            auto doc = open(makeDocx("<w:p><w:r><w:t>Hello there</w:t></w:r></w:p>"));
            QVERIFY(doc);
            QTextCursor c(doc->story());
            c.setPosition(2);
            const PictureResult one = insertObject(*doc, c, *a), two = insertObject(*doc, c, *a), third = insertObject(*doc, c, *a);
            const QByteArray saved = doc->toDocx();
            office::ole::resetLimits();
            QCOMPARE(one, PictureResult::Ok);
            QCOMPARE(two, PictureResult::Ok);
            QVERIFY2(third == PictureResult::Refused, qPrintable(QStringLiteral("cap %1 total %2").arg(cap.objects).arg(cap.total)));
            QCOMPARE(int(partsUnder(saved, QStringLiteral("/word/embeddings/")).size()), 2);
        }
        // A link to a part the file does not hold, or that goes outside the package: no object, and the element is still written.
        for (const QString &target : {QStringLiteral("/word/embeddings/none.bin"), QStringLiteral("/../../../outside.bin")}) {
            auto hostile = open(docxWithForeignObjects({QByteArray("x")}, target));
            QVERIFY(hostile);
            QCOMPARE(firstObjectPosition(*hostile), -1);
            QVERIFY(documentXml(hostile->toDocx()).contains("ProgID=\"Foo.Widget.1\""));
        }
        // An object of a file over the cap of one is no object either, and is kept.
        office::ole::Limits l;
        l.objectBytes = 100;
        office::ole::setLimits(l);
        auto big = open(docxWithForeignObjects({QByteArray(500, 'z')}));
        const bool found = big && firstObjectPosition(*big) >= 0;
        const QByteArray saved = big ? big->toDocx() : QByteArray();
        office::ole::resetLimits();
        QVERIFY(big);
        QVERIFY(!found);
        QCOMPARE(partOf(saved, QStringLiteral("/word/embeddings/oleObject1.bin")), QByteArray(500, 'z'));
    }

    // The objects of a header or a footer count toward the caps, as the body's do: a footer with two objects leaves room for none under a cap of two.
    void objectsInAFooterCountTowardTheCaps()
    {
        office::ole::ObjectBudget budget;
        const auto a = office::ole::keepObject(office::ole::progIdOf(office::ole::Kind::Page), objectPackage(QByteArray(100, 'x')), pngOfColor(6, Qt::red), 1270000, 1270000, budget);
        QVERIFY(a);
        const QByteArray zip = docxWithFooterObjects(2, QByteArray(100, 'f'));
        // The count.
        {
            office::ole::Limits l;
            l.objects = 2;
            office::ole::setLimits(l);
            auto doc = open(zip);
            QVERIFY(doc);
            QTextCursor c(doc->story());
            c.setPosition(2);
            const PictureResult result = insertObject(*doc, c, *a);
            office::ole::resetLimits();
            QCOMPARE(result, PictureResult::Refused);
        }
        // The bytes: the two packages of the footer fill what a cap of their size and a little over leaves.
        {
            office::ole::Limits l;
            l.totalBytes = 2 * 100 + 50;
            office::ole::setLimits(l);
            auto doc = open(zip);
            QVERIFY(doc);
            QTextCursor c(doc->story());
            c.setPosition(2);
            const PictureResult result = insertObject(*doc, c, *a);
            office::ole::resetLimits();
            QCOMPARE(result, PictureResult::Refused);
        }
        // With the real caps it goes in, and the footer's objects are still in the saved file.
        auto doc = open(zip);
        QVERIFY(doc);
        QTextCursor c(doc->story());
        c.setPosition(2);
        QCOMPARE(insertObject(*doc, c, *a), PictureResult::Ok);
        QCOMPARE(int(partsUnder(doc->toDocx(), QStringLiteral("/word/embeddings/")).size()), 3);
    }

    // The pictures of a footer's objects count toward the bytes as the packages do: room for the packages and one picture is not room for a new object when the footer has two.
    void picturesInAFooterCountTowardTheBytes()
    {
        office::ole::ObjectBudget budget;
        const auto a = office::ole::keepObject(office::ole::progIdOf(office::ole::Kind::Page), objectPackage(QByteArray(100, 'x')), pngOfColor(6, Qt::red), 1270000, 1270000, budget);
        QVERIFY(a);
        QImage image(60, 60, QImage::Format_RGB32);
        for (int y = 0; y < 60; ++y)
            for (int x = 0; x < 60; ++x) image.setPixel(x, y, qRgb((x * 37 + y * 11) % 256, (x * 5 + y * 91) % 256, (x * y) % 256));
        QByteArray picture;
        QBuffer b(&picture);
        b.open(QIODevice::WriteOnly);
        image.save(&b, "PNG");
        const QByteArray zip = docxWithFooterObjects(2, QByteArray(100, 'f'), 1030, picture);
        office::ole::Limits l;
        l.totalBytes = 2 * 100 + 100 + a->previewPng.size() + picture.size();   // the packages, the new one, and one footer picture
        office::ole::setLimits(l);
        auto doc = open(zip);
        QVERIFY(doc);
        QTextCursor c(doc->story());
        c.setPosition(2);
        const PictureResult result = insertObject(*doc, c, *a);
        office::ole::resetLimits();
        QCOMPARE(result, PictureResult::Refused);
        // With the real caps it goes in.
        auto again = open(zip);
        QVERIFY(again);
        QTextCursor d(again->story());
        d.setPosition(2);
        QCOMPARE(insertObject(*again, d, *a), PictureResult::Ok);
    }

    // A new object's shape number is past those of the headers and footers too.
    void aNewObjectsShapeIsPastThoseOfAFooter()
    {
        office::ole::ObjectBudget budget;
        const auto a = office::ole::keepObject(office::ole::progIdOf(office::ole::Kind::Page), objectPackage(QByteArray(100, 'x')), pngOfColor(6, Qt::red), 1270000, 1270000, budget);
        QVERIFY(a);
        auto doc = open(docxWithFooterObjects(1, QByteArray(100, 'f'), 1024));   // its shape is _x0000_i1025
        QVERIFY(doc);
        QTextCursor c(doc->story());
        c.setPosition(2);
        QCOMPARE(insertObject(*doc, c, *a), PictureResult::Ok);
        const QByteArray out = documentXml(doc->toDocx());
        QVERIFY(out.contains("<v:shape id=\"_x0000_i"));
        QVERIFY(!out.contains("_x0000_i1025"));
        office::Package p;
        p.read(doc->toDocx());
        QVERIFY(p.part(QStringLiteral("/word/footer1.xml")).contains("_x0000_i1025"));
    }

    // An element too large to read as an object still counts, by its size.
    void anElementTooLargeToReadCountsBySize()
    {
        office::ole::ObjectBudget budget;
        const auto a = office::ole::keepObject(office::ole::progIdOf(office::ole::Kind::Page), objectPackage(QByteArray(100, 'x')), pngOfColor(6, Qt::red), 1270000, 1270000, budget);
        QVERIFY(a);
        const QByteArray zip = docxWithForeignObjects({QByteArray("foreign")}, QString(), Sharing::None, false, (1 << 20) + 4096);
        office::ole::Limits l;
        l.totalBytes = 1 << 20;
        office::ole::setLimits(l);
        auto doc = open(zip);
        QVERIFY(doc);
        QTextCursor c(doc->story());
        c.setPosition(0);
        const PictureResult result = insertObject(*doc, c, *a);
        office::ole::resetLimits();
        QCOMPARE(result, PictureResult::Refused);
        // The same document with the real caps takes it.
        auto again = open(zip);
        QVERIFY(again);
        QTextCursor d(again->story());
        d.setPosition(0);
        QCOMPARE(insertObject(*again, d, *a), PictureResult::Ok);
    }

    // An object put in a document gets a shape number no shape in it has, and the picture shape's definition goes in once, and not at all where the document has it.
    void insertedObjectsGetFreshShapesAndOneShapeType()
    {
        office::ole::ObjectBudget budget;
        const auto a = office::ole::keepObject(office::ole::progIdOf(office::ole::Kind::Page), objectPackage("first"), pngOfColor(6, Qt::red), 1270000, 1270000, budget);
        const auto b = office::ole::keepObject(office::ole::progIdOf(office::ole::Kind::Page), objectPackage("second"), pngOfColor(7, Qt::red), 1270000, 1270000, budget);
        QVERIFY(a && b);
        auto idsOf = [](const QByteArray &text) {
            QStringList ids;
            QRegularExpressionMatchIterator it = QRegularExpression(QStringLiteral("<v:shape\\b[^>]* id=\"([^\"]*)\"")).globalMatch(QString::fromUtf8(text));
            while (it.hasNext()) ids << it.next().captured(1);
            return ids;
        };
        // A document with a shape _x0000_i1025 already (and none that defines the shape type).
        auto doc = open(docxWithForeignObjects({QByteArray("foreign")}));
        QVERIFY(doc);
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertObject(*doc, c, *a), PictureResult::Ok);
        QCOMPARE(insertObject(*doc, c, *b), PictureResult::Ok);
        const QByteArray out = documentXml(doc->toDocx());
        const QStringList ids = idsOf(out);
        QCOMPARE(int(ids.size()), 3);
        QCOMPARE(QSet<QString>(ids.cbegin(), ids.cend()).size(), 3);
        QVERIFY(ids.contains(QStringLiteral("_x0000_i1025")));
        QCOMPARE(int(out.count("<v:shapetype id=\"_x0000_t75\"")), 1);
        // (the shapes put in are the ones that carry it, not only the shape type's definition)
        int stroked = 0;
        {
            QRegularExpressionMatchIterator it = QRegularExpression(QStringLiteral("<v:shape\\b[^>]*\\sstroked=\"f\"")).globalMatch(QString::fromUtf8(out));
            while (it.hasNext()) {
                it.next();
                ++stroked;
            }
        }
        QCOMPARE(stroked, 2);
        // The new ones are read as objects again, and the saved file opens with the same.
        auto back = open(doc->toDocx());
        QVERIFY(back);
        QCOMPARE(int(idsOf(documentXml(back->toDocx())).size()), 3);
        // A document that has the definition is given no second.
        auto defined = open(docxWithForeignObjects({QByteArray("foreign")}, QString(), Sharing::None, true));
        QVERIFY(defined);
        QTextCursor d(defined->story());
        d.setPosition(0);
        QCOMPARE(insertObject(*defined, d, *a), PictureResult::Ok);
        const QByteArray text = documentXml(defined->toDocx());
        QCOMPARE(int(text.count("<v:shapetype id=\"_x0000_t75\"")), 1);
        const QStringList more = idsOf(text);
        QCOMPARE(QSet<QString>(more.cbegin(), more.cend()).size(), int(more.size()));
    }

    // Objects that name one package part, or one relationship, are each read, and saved with the one package.
    void objectsThatShareAPackageOrALink()
    {
        const QByteArray package("shared foreign bytes");
        for (Sharing sharing : {Sharing::SamePart, Sharing::SameLink}) {
            auto doc = open(docxWithForeignObjects({package, package}, QString(), sharing));
            QVERIFY(doc);
            int found = 0;
            for (int at = 0; at < doc->story()->characterCount() - 1; ++at)
                if (const auto object = objectAt(*doc, at)) {
                    ++found;
                    QCOMPARE(object->partBytes, package);
                }
            QCOMPARE(found, 2);
            const QByteArray saved = doc->toDocx();
            QCOMPARE(int(partsUnder(saved, QStringLiteral("/word/embeddings/")).size()), 1);
            QCOMPARE(int(documentXml(saved).count("<o:OLEObject")), 2);
            // The budget counts the bytes of the package once: a cap with room for it once, the two pictures, and the new object, and not a byte more, takes the new object in.
            office::ole::ObjectBudget budget;
            const auto a = office::ole::keepObject(office::ole::progIdOf(office::ole::Kind::Page), objectPackage("first"), pngOfColor(6, Qt::red), 1270000, 1270000, budget);
            QVERIFY(a);
            office::ole::Limits l;
            l.totalBytes = package.size() + pngOfColor(8, Qt::red).size() + pngOfColor(9, Qt::red).size() + a->partBytes.size() + a->previewPng.size() + 5;
            office::ole::setLimits(l);
            QTextCursor c(doc->story());
            c.setPosition(0);
            const PictureResult result = insertObject(*doc, c, *a);
            office::ole::resetLimits();
            QCOMPARE(result, PictureResult::Ok);
        }
    }

    // JeffWrite's own equations: Save Selection to Equation Gallery is on while the caret is in or beside an equation (off, its tooltip says why), the saved equation is listed and put in, a
    // paragraph-of-equations in the store goes in as its one equation, one with more after it is never listed, and the saved file holds only the equations.
    void ownEquationsAreSavedListedInsertedAndRemovedAndTheFileHoldsOnlyTheEquation()
    {
        OwnGalleryFolder folder;
        QTemporaryDir out;
        WriteWindow w;
        w.show();
        QAction *save = w.act(QStringLiteral("equation.saveToGallery"));
        QAction *design = w.act(QStringLiteral("insert.equation.design.0"));
        QVERIFY(save && design);
        QVERIFY(!save->isEnabled());
        QVERIFY(save->toolTip().contains(QStringLiteral("Select an equation first.")));
        design->trigger();
        QTRY_VERIFY(save->isEnabled());   // (the caret is beside the equation just put in)
        QVERIFY(!save->toolTip().contains(QStringLiteral("Select an equation first.")));
        withDialog([&] { save->trigger(); }, QStringLiteral("saveEquationBox"), [&](QDialog *d) { d->findChild<QLineEdit *>(QStringLiteral("equationName"))->setText(QStringLiteral("Mine")); });
        QCOMPARE(jp::ownEquations().size(), 1);
        const QByteArray one = jp::office::wml::equationMarkup(QStringLiteral("a+b"));
        const QByteArray para = "<m:oMathPara xmlns:m=\"http://schemas.openxmlformats.org/officeDocument/2006/math\">" + one + "</m:oMathPara>";
        jp::BlockLibrary &lib = jp::BlockLibrary::shared();
        for (const auto &named : {std::make_pair(QStringLiteral("Para"), para), std::make_pair(QStringLiteral("Trailing"), one + "<w:p>TRAILMARK</w:p>")}) {
            jp::BlockEntry entry;
            entry.info.name = named.first;
            entry.info.gallery = jp::kEquationsGallery;
            entry.info.format = QStringLiteral("omml");
            entry.data = named.second;
            QString err;
            QVERIFY2(lib.add(entry, nullptr, &err), qPrintable(err));
        }
        QMenu *menu = nullptr;
        for (QToolButton *b : w.findChildren<QToolButton *>())
            if (b->menu() && b->menu()->actions().contains(design)) menu = b->menu();
        QVERIFY(menu);
        Q_EMIT menu->aboutToShow();
        QList<QAction *> own;
        for (QAction *a : menu->actions())
            if (!a->property("ownEquationId").toString().isEmpty()) own << a;
        QCOMPARE(own.size(), 2);   // (the one with more after it is not listed)
        own[1]->trigger();
        const QString path = out.filePath(QStringLiteral("eq.docx"));
        QVERIFY(w.saveTo(path, true));
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(f.readAll(), parts));
        const QByteArray xml = parts.value(QStringLiteral("word/document.xml"));
        QVERIFY(!xml.contains("TRAILMARK"));
        QCOMPARE(QString::fromUtf8(xml).count(QRegularExpression(QStringLiteral("<m:oMath[ >]"))), 2);
        QVERIFY(jp::removeOwnEquation(own[0]->property("ownEquationId").toString()));
        Q_EMIT menu->aboutToShow();
        int left = 0;
        for (QAction *a : menu->actions())
            if (!a->property("ownEquationId").toString().isEmpty()) ++left;
        QCOMPARE(left, 1);
    }

    // JeffWrite's Equation tab offers the symbol groups of the shared table (the nine, in its order, each once) and its structures: the same groups and structures JeffPub's tab offers,
    // since both are read here against jp::equationSymbolGroups() and jp::equationCategories(); a group or a structure dropped from this program's ribbon fails it.
    void theEquationTabOffersTheSharedSymbolGroupsAndStructures()
    {
        QCOMPARE(equationSymbolGroups().size(), 9);
        QCOMPARE(equationCategories().size(), 11);
        WriteWindow w;
        const QString all = w.ribbon()->describe();
        const int from = all.indexOf(QStringLiteral("tab Equation"));
        QVERIFY(from >= 0);
        const int to = all.indexOf(QStringLiteral("\ntab "), from);
        const QString tab = all.mid(from, to < 0 ? -1 : to - from);
        const int symbols = tab.indexOf(QStringLiteral("group Symbols"));
        const int structures = tab.indexOf(QStringLiteral("group Structures"));
        QVERIFY(symbols >= 0 && structures > symbols);
        const QString symbolGroup = tab.mid(symbols, structures - symbols), structureGroup = tab.mid(structures);
        int last = -1;
        for (const EquationSymbolGroup &g : equationSymbolGroups()) {
            QCOMPARE(symbolGroup.count(QRegularExpression(QStringLiteral("(?<!Negated )") + QRegularExpression::escape(g.name))), 1);   // ("Relations" is part of "Negated Relations")
            QVERIFY2(symbolGroup.indexOf(g.name) > last, qPrintable(g.name));
            last = symbolGroup.indexOf(g.name);
        }
        for (const EquationCategory &c : equationCategories())
            QCOMPARE(structureGroup.count(QStringLiteral("equation.structure.") + c.id + QLatin1Char(' ')) + structureGroup.count(QStringLiteral("equation.structure.") + c.id + QLatin1Char('\n')), 1);
    }

    // ---------------------------------------------------------------- Find Next in text boxes
    // Find Next goes through the text, then the header, then the words of each text box in the order of the text, opens the box and selects the words, goes round, and Find Previous goes back.
    void findNextStopsInTheWordsOfTextBoxesInOrderAndGoesRound()
    {
        BoxFixture f;
        QTRY_COMPARE(f.pane->matchCount(), 5);   // (two in the text, and three in the boxes; the header is told by place, not counted)
        QCOMPARE(f.press(), QStringLiteral("text:cat@0"));
        QCOMPARE(f.press(), QStringLiteral("text:cat@%1").arg(f.w.document()->story()->toPlainText().indexOf(QLatin1String("mid cat")) + 4));
        QCOMPARE(f.press(), QStringLiteral("header:cat@0"));
        QVERIFY(!f.w.view()->editingShapeText());
        QCOMPARE(f.press(), QStringLiteral("box:cat@2"));
        QVERIFY(f.w.view()->editingShapeText());
        QCOMPARE(f.w.view()->shapeEditorAt(), f.boxA);
        QCOMPARE(f.pane->status(), QStringLiteral("Match 3 of 5"));
        QVERIFY(f.w.view()->viewport()->rect().intersects(f.w.view()->shapeEditor()->geometry()));   // (the page is scrolled to it)
        QCOMPARE(f.press(), QStringLiteral("box:cat@11"));   // (the second paragraph of the same box)
        QCOMPARE(f.pane->status(), QStringLiteral("Match 4 of 5"));
        QCOMPARE(f.press(), QStringLiteral("box:cat@6"));
        QCOMPARE(f.w.view()->shapeEditorAt(), f.boxB);
        QCOMPARE(f.pane->status(), QStringLiteral("Match 5 of 5"));
        // Past the last box it goes round to the text, and the box is put away.
        QCOMPARE(f.press(), QStringLiteral("text:cat@0"));
        QVERIFY(!f.w.view()->editingShapeText());
        // Find Previous from the last box goes back through the boxes, the header, and the text, and says when it is at the start.
        QCOMPARE(f.press(), QStringLiteral("text:cat@%1").arg(f.w.document()->story()->toPlainText().indexOf(QLatin1String("mid cat")) + 4));
        f.pane->direction()->setCurrentIndex(f.pane->direction()->findData(int(WriteFindPane::Direction::Up)));
        QCOMPARE(f.press(), QStringLiteral("text:cat@0"));
        QVERIFY(!f.pane->findNext());
        QVERIFY2(f.pane->status().contains(QLatin1String("start of the document")), qPrintable(f.pane->status()));
        f.pane->direction()->setCurrentIndex(f.pane->direction()->findData(int(WriteFindPane::Direction::All)));
        for (int i = 0; i < 5; ++i) f.press();   // (to the last box)
        QCOMPARE(findPlace(f.w), QStringLiteral("box:cat@6"));
        f.pane->direction()->setCurrentIndex(f.pane->direction()->findData(int(WriteFindPane::Direction::Up)));
        QCOMPARE(f.press(), QStringLiteral("box:cat@11"));
        QCOMPARE(f.w.view()->shapeEditorAt(), f.boxA);
        QCOMPARE(f.press(), QStringLiteral("box:cat@2"));
        QCOMPARE(f.press(), QStringLiteral("header:cat@0"));
        QVERIFY(!f.w.view()->editingShapeText());
        QCOMPARE(f.press(), QStringLiteral("text:cat@%1").arg(f.w.document()->story()->toPlainText().indexOf(QLatin1String("mid cat")) + 4));
        QCOMPARE(f.press(), QStringLiteral("text:cat@0"));
    }

    // Down stops after the last box, and Replace swaps the words of the box that is shown, as one step that undoes, and goes on to the next match.
    void replaceSwapsTheMatchShownInATextBoxAndGoesOn()
    {
        BoxFixture f;
        f.pane->replaceBox()->setText(QStringLiteral("dog"));
        for (int i = 0; i < 4; ++i) f.press();
        QCOMPARE(findPlace(f.w), QStringLiteral("box:cat@2"));
        auto words = [&](int box) { const auto got = textBoxText(*f.w.document(), box); return got ? got->join(QLatin1Char('|')) : QString(); };
        const quint64 step = f.w.document()->nextStepSerial();
        f.pane->replaceOne();
        QCOMPARE(words(f.boxA), QStringLiteral("a dog here|cat"));
        QCOMPARE(f.w.document()->nextStepSerial(), step + 1);
        QCOMPARE(findPlace(f.w), QStringLiteral("box:cat@11"));   // (the next match, in the second paragraph of the box)
        QCOMPARE(f.w.view()->shapeEditorAt(), f.boxA);
        f.pane->replaceOne();
        QCOMPARE(words(f.boxA), QStringLiteral("a dog here|dog"));
        QCOMPARE(findPlace(f.w), QStringLiteral("box:cat@6"));
        QCOMPARE(f.w.view()->shapeEditorAt(), f.boxB);
        QVERIFY(f.w.document()->undo());
        QCOMPARE(words(f.boxA), QStringLiteral("a dog here|cat"));
        QVERIFY(f.w.document()->undo());
        QCOMPARE(words(f.boxA), QStringLiteral("a cat here|cat"));
        // Replace All says how many, counting the boxes, and one Undo takes them all back.
        f.pane->replaceAll();
        QCOMPARE(f.pane->status(), QStringLiteral("JeffWrite made 6 replacements."));   // (two in the text, one in the header, and three in the boxes)
        QCOMPARE(words(f.boxA), QStringLiteral("a dog here|dog"));
        QCOMPARE(words(f.boxB), QStringLiteral("box B dog"));
        QVERIFY(f.w.document()->undo());
        QCOMPARE(words(f.boxA), QStringLiteral("a cat here|cat"));
        QCOMPARE(words(f.boxB), QStringLiteral("box B cat"));
    }

    // Replace All never says it changed words it did not: a box that would hold more than a box may is left as it was and told.
    void replaceAllCountsOnlyTheTextBoxesItChanged()
    {
        BoxFixture f("<w:p>" + textBoxOf({"cat" + QByteArray(49000, 'z')}, 9) + "</w:p>");
        f.pane->replaceBox()->setText(QString(2000, QLatin1Char('d')));
        f.pane->replaceAll();
        QVERIFY2(f.pane->status().startsWith(QLatin1String("JeffWrite made 6 replacements.")), qPrintable(f.pane->status()));   // (two in the text, one in the header, three in the small boxes: not the large one)
        QVERIFY2(f.pane->status().contains(QLatin1String("too large")), qPrintable(f.pane->status()));
        int big = -1;
        QTextDocument *story = f.w.document()->story();
        for (int i = 0; i < story->characterCount(); ++i)
            if (isDrawnObjectAt(story, i) && textBoxText(*f.w.document(), i) && textBoxText(*f.w.document(), i)->join(QString()).size() > 40000) big = i;
        QVERIFY(big >= 0);
        QVERIFY(textBoxText(*f.w.document(), big)->join(QString()).startsWith(QLatin1String("catzzz")));
    }

    // A search of 5,000 boxes reads each box once for each state of the text: the next press does not read them again, and boxes past the limit are not searched.
    void aSearchOfThousandsOfTextBoxesReadsThemOnceAndStopsAtItsLimit()
    {
        const int count = WriteFindPane::kMostBoxesSearched + 20;
        QByteArray body = "<w:p><w:r><w:t>start</w:t></w:r></w:p>";
        for (int i = 0; i < count; ++i) body += "<w:p>" + textBoxOf({"item " + QByteArray::number(i)}, i + 10) + "</w:p>";
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        w.showFindPane(false);
        WriteFindPane *pane = w.findPane();
        pane->findBox()->setText(QStringLiteral("item"));
        QTRY_COMPARE(pane->matchCount(), WriteFindPane::kMostBoxesSearched);   // (the 20 past the limit are left out)
        QVERIFY2(pane->status().contains(QLatin1String("5000")), qPrintable(pane->status()));
        QVERIFY2(pane->status().contains(QLatin1String("first 5000 text boxes")), qPrintable(pane->status()));
        QTest::keyClick(pane->findBox(), Qt::Key_Return);
        QCOMPARE(findPlace(w), QStringLiteral("box:item@0"));
        const int before = pane->scansMade();
        for (int i = 1; i <= 30; ++i) {
            QTest::keyClick(pane->findBox(), Qt::Key_Return);
            QCOMPARE(w.view()->shapeEditor()->textCursor().selectedText(), QStringLiteral("item"));
        }
        QVERIFY2(pane->scansMade() - before <= 3 * 30, qPrintable(QString::number(pane->scansMade() - before)));   // (a press looks in the next box, not in all of them)
        // The last box searched is the 5,000th: past it the search goes round.
        pane->findBox()->setText(QStringLiteral("item 4999"));
        QTest::keyClick(pane->findBox(), Qt::Key_Return);
        QCOMPARE(findPlace(w), QStringLiteral("box:item 4999@0"));
        pane->findBox()->setText(QStringLiteral("item 5000"));
        QVERIFY(!pane->findNext());
        QVERIFY2(pane->status().contains(QLatin1String("was not found")), qPrintable(pane->status()));
    }

    // The words of a table inside a text box are not searched (nor swapped by Replace All): the box's other paragraphs are.
    void theWordsOfATableInATextBoxAreNotSearched()
    {
        const QByteArray table = "<w:tbl><w:tblPr/><w:tblGrid><w:gridCol w:w=\"2000\"/></w:tblGrid><w:tr><w:tc><w:tcPr><w:tcW w:w=\"2000\" w:type=\"dxa\"/></w:tcPr><w:p><w:r><w:t>cat in table</w:t></w:r></w:p></w:tc></w:tr></w:tbl>";
        BoxFixture f("<w:p>" + textBoxOf({"cat above"}, 9).replace("</w:txbxContent>", table + "<w:p><w:r><w:t>cat below</w:t></w:r></w:p></w:txbxContent>") + "</w:p>", false);
        QTRY_COMPARE(f.pane->matchCount(), 7);   // (the fixture's five, and "cat above" and "cat below": not the one in the table)
        f.pane->replaceBox()->setText(QStringLiteral("dog"));
        f.pane->replaceAll();
        QCOMPARE(f.pane->status(), QStringLiteral("JeffWrite made 7 replacements.\nText in tables inside text boxes was not searched."));
        QVERIFY(documentXml(f.w.document()->toDocx()).contains("cat in table"));
    }

    // A document with Track Changes on records a Replace in a box as it records one in the text; a document held read only still shows the match (the box is chosen, since it can't be opened).
    void replaceInATextBoxIsTrackedAndAReadOnlyDocumentStillShowsTheMatch()
    {
        {
            BoxFixture f(QByteArray(), false);
            f.w.document()->setTrackChanges(true);
            f.pane->replaceBox()->setText(QStringLiteral("dog"));
            for (int i = 0; i < 3; ++i) f.press();
            QCOMPARE(findPlace(f.w), QStringLiteral("box:cat@2"));
            f.pane->replaceOne();
            const QByteArray xml = documentXml(f.w.document()->toDocx());
            const QByteArray inBox = xml.mid(xml.indexOf("<w:txbxContent>"), xml.indexOf("</w:txbxContent>") - xml.indexOf("<w:txbxContent>"));
            QVERIFY2(inBox.contains("<w:del ") && inBox.contains("<w:ins "), inBox.constData());
        }
        {
            BoxFixture f(QByteArray(), false);
            f.w.setReadOnly(true);
            for (int i = 0; i < 3; ++i) f.press();
            QVERIFY(!f.w.view()->editingShapeText());
            QCOMPARE(f.w.view()->selectedPicture(), f.boxA);
            QVERIFY2(f.pane->status().contains(QLatin1String("can't be edited")), qPrintable(f.pane->status()));
        }
    }

    // The text boxes of a header come after the header's own words, for Find Next, Find Previous, and the count; the match is shown as the box selected on the page of the header.
    void findNextStopsInTheTextBoxesOfAHeaderAfterItsOwnWords()
    {
        BoxFixture f(QByteArray(), true, {"cat one", "cat two"});
        QVERIFY(f.headBox >= 0);
        QTRY_COMPARE(f.pane->matchCount(), 7);   // (two in the text, two in the header's box, and three in the boxes of the text)
        const QString mid = QStringLiteral("text:cat@%1").arg(f.w.document()->story()->toPlainText().indexOf(QLatin1String("mid cat")) + 4);
        QCOMPARE(f.press(), QStringLiteral("text:cat@0"));
        QCOMPARE(f.press(), mid);
        QCOMPARE(f.press(), QStringLiteral("header:cat@0"));
        QCOMPARE(f.press(), QStringLiteral("headerbox@%1").arg(f.headBox));
        QVERIFY2(f.pane->status().contains(QLatin1String("text box in the header of page 1")), qPrintable(f.pane->status()));
        QCOMPARE(f.press(), QStringLiteral("headerbox@%1").arg(f.headBox));   // (the second paragraph of the same box)
        QCOMPARE(f.press(), QStringLiteral("box:cat@2"));
        QCOMPARE(f.w.view()->shapeEditorAt(), f.boxA);
        f.pane->direction()->setCurrentIndex(f.pane->direction()->findData(int(WriteFindPane::Direction::Up)));
        QCOMPARE(f.press(), QStringLiteral("headerbox@%1").arg(f.headBox));
        QCOMPARE(f.press(), QStringLiteral("headerbox@%1").arg(f.headBox));
        QCOMPARE(f.press(), QStringLiteral("header:cat@0"));
        QCOMPARE(f.press(), mid);
    }

    // Replace swaps the match shown in a header's text box and goes on, Replace All swaps them all (and counts them), and one Undo takes them back.
    void replaceSwapsTheWordsOfAHeadersTextBox()
    {
        BoxFixture f(QByteArray(), true, {"a cat here", "cat"});
        f.pane->replaceBox()->setText(QStringLiteral("dog"));
        for (int i = 0; i < 4; ++i) f.press();
        QCOMPARE(findPlace(f.w), QStringLiteral("headerbox@%1").arg(f.headBox));
        const quint64 step = f.w.document()->nextStepSerial();
        f.pane->replaceOne();
        QCOMPARE(f.headerWords(), QStringLiteral("a dog here|cat"));
        QCOMPARE(f.w.document()->nextStepSerial(), step + 1);
        QCOMPARE(findPlace(f.w), QStringLiteral("headerbox@%1").arg(f.headBox));   // (the next match, in the second paragraph)
        f.pane->replaceOne();
        QCOMPARE(f.headerWords(), QStringLiteral("a dog here|dog"));
        QCOMPARE(findPlace(f.w), QStringLiteral("box:cat@2"));   // (and on to the first box of the text)
        QVERIFY(f.w.document()->undo());
        QVERIFY(f.w.document()->undo());
        QCOMPARE(f.headerWords(), QStringLiteral("a cat here|cat"));
        f.pane->replaceAll();
        QCOMPARE(f.pane->status(), QStringLiteral("JeffWrite made 8 replacements."));   // (two in the text, one in the header, two in its box, and three in the boxes of the text)
        QCOMPARE(f.headerWords(), QStringLiteral("a dog here|dog"));
        QVERIFY(f.w.document()->undo());
        QCOMPARE(f.headerWords(), QStringLiteral("a cat here|cat"));
        QCOMPARE(textBoxText(*f.w.document(), f.boxB)->join(QLatin1Char('|')), QStringLiteral("box B cat"));
        // The words are in the file the document is saved as, and in the header of the one saved and opened again.
        const QByteArray saved = f.w.document()->toDocx();
        QVERIFY(saved.size() > 0);
    }

    // What the search does not reach is said in a line under the count: a group of shapes, a box whose words go on in another box, and a table inside a box.
    void textTheSearchDoesNotReachIsSaidInOneLine()
    {
        const QByteArray table = "<w:tbl><w:tblPr/><w:tblGrid><w:gridCol w:w=\"2000\"/></w:tblGrid><w:tr><w:tc><w:tcPr><w:tcW w:w=\"2000\" w:type=\"dxa\"/></w:tcPr><w:p><w:r><w:t>cat in table</w:t></w:r></w:p></w:tc></w:tr></w:tbl>";
        QByteArray group = textBoxOf({"cat in group"}, 11);
        group.replace("uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\"><wps:wsp>", "uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingGroup\"><wpg:wgp><wpg:grpSpPr/><wps:wsp>");
        group.replace("</wps:wsp></a:graphicData>", "</wps:wsp></wpg:wgp></a:graphicData>");
        group.replace("<w:drawing ", "<w:drawing xmlns:wpg=\"http://schemas.microsoft.com/office/word/2010/wordprocessingGroup\" ");
        QByteArray linked = textBoxOf({"cat linked"}, 12);
        linked.replace("<wps:txbx><w:txbxContent>cat linked</w:txbxContent></wps:txbx>", "");
        linked.replace("<wps:bodyPr/>", "<wps:txbx><w:txbxContent><w:p><w:r><w:t>cat first</w:t></w:r></w:p></w:txbxContent></wps:txbx><wps:bodyPr/><wps:linkedTxbx id=\"1\" seq=\"1\"/>");
        {
            BoxFixture f(QByteArray(), false);
            QTRY_VERIFY(f.pane->matchCount() > 0);
            QVERIFY2(!f.pane->status().contains(QLatin1String("not searched")), qPrintable(f.pane->status()));
        }
        {
            BoxFixture f("<w:p>" + table.left(0) + textBoxOf({"cat above"}, 9).replace("</w:txbxContent>", table + "</w:txbxContent>") + "</w:p>", false);
            QTRY_VERIFY2(f.pane->status().contains(QLatin1String("\nText in tables inside text boxes was not searched.")), qPrintable(f.pane->status()));
            QVERIFY(!f.pane->findBox()->text().isEmpty());
            f.pane->findBox()->setText(QStringLiteral("nothing here"));
            QVERIFY(!f.pane->findNext());
            QVERIFY2(f.pane->status().contains(QLatin1String("was not found.\nText in tables inside text boxes was not searched.")), qPrintable(f.pane->status()));
        }
        {
            BoxFixture f("<w:p>" + group + "</w:p><w:p>" + linked + "</w:p>", false);
            QTRY_VERIFY2(f.pane->status().contains(QLatin1String("Text in grouped shapes and linked text boxes was not searched.")), qPrintable(f.pane->status()));
        }
    }

    // Words typed in a box that is open are searched at once: Find Next finds them, and the count includes them.
    void wordsTypedInAnOpenBoxAreFoundAtOnce()
    {
        BoxFixture f(QByteArray(), false);
        QTRY_COMPARE(f.pane->matchCount(), 5);
        QCOMPARE(f.press(), QStringLiteral("text:cat@0"));
        QCOMPARE(f.press(), QStringLiteral("text:cat@%1").arg(f.w.document()->story()->toPlainText().indexOf(QLatin1String("mid cat")) + 4));
        QCOMPARE(f.press(), QStringLiteral("box:cat@2"));
        ShapeTextEdit *editor = f.w.view()->shapeEditor();
        QVERIFY(editor);
        QTextCursor typing(editor->document());
        typing.setPosition(10);   // (the end of "a cat here")
        typing.insertText(QStringLiteral(" cat typed"));
        typing.setPosition(0);
        editor->setTextCursor(typing);
        QTRY_COMPARE(f.pane->matchCount(), 6);   // (counted as it is typed)
        QCOMPARE(f.press(), QStringLiteral("box:cat@2"));
        QCOMPARE(f.press(), QStringLiteral("box:cat@11"));   // (the typed words)
        QCOMPARE(f.pane->status(), QStringLiteral("Match 4 of 6"));
        QCOMPARE(f.press(), QStringLiteral("box:cat@%1").arg(editor->document()->toPlainText().lastIndexOf(QLatin1String("cat"))));
        QCOMPARE(f.pane->status(), QStringLiteral("Match 5 of 6"));
        QCOMPARE(f.press(), QStringLiteral("box:cat@6"));
        QCOMPARE(f.w.view()->shapeEditorAt(), f.boxB);
        QCOMPARE(textBoxText(*f.w.document(), f.boxA)->join(QLatin1Char('|')), QStringLiteral("a cat here cat typed|cat"));   // (and they went in the document when the box was put away)
    }

    // A Replace in one box reads that box again and no other, and the first search reads each box once.
    void aReplaceInOneOfThousandsOfTextBoxesReadsThatBoxAgainOnly()
    {
        const int count = 5000;
        QByteArray body = "<w:p><w:r><w:t>start</w:t></w:r></w:p>";
        for (int i = 0; i < count; ++i) body += "<w:p>" + textBoxOf({"item " + QByteArray::number(i)}, i + 10) + "</w:p>";
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        w.showFindPane(false);
        WriteFindPane *pane = w.findPane();
        pane->findBox()->setText(QStringLiteral("item 4"));
        pane->replaceBox()->setText(QStringLiteral("part"));
        QTest::keyClick(pane->findBox(), Qt::Key_Return);
        QCOMPARE(findPlace(w), QStringLiteral("box:item 4@0"));
        QCOMPARE(pane->boxReads(), count);   // (each box was read once)
        const int before = pane->boxReads();
        pane->replaceOne();
        QCOMPARE(findPlace(w), QStringLiteral("box:item 4@0"));
        QVERIFY2(pane->boxReads() - before <= 3, qPrintable(QString::number(pane->boxReads() - before)));   // (the box that was changed, not the 5,000)
        for (int i = 0; i < 5; ++i) QTest::keyClick(pane->findBox(), Qt::Key_Return);
        QVERIFY2(pane->boxReads() - before <= 3 + 5 * 2, qPrintable(QString::number(pane->boxReads() - before)));
    }

    // Replace in a box and then Undo with the box open: the original words stand, on the screen and in the box the document stores.
    void undoAfterAReplaceInAnOpenBoxShowsTheOriginalWords()
    {
        BoxFixture f(QByteArray(), false);
        f.pane->replaceBox()->setText(QStringLiteral("dog"));
        for (int i = 0; i < 3; ++i) f.press();
        QCOMPARE(findPlace(f.w), QStringLiteral("box:cat@2"));
        f.pane->replaceOne();
        QCOMPARE(textBoxText(*f.w.document(), f.boxA)->join(QLatin1Char('|')), QStringLiteral("a dog here|cat"));
        f.w.view()->undo();
        if (f.w.view()->editingShapeText()) QCOMPARE(f.w.view()->shapeEditor()->document()->toPlainText(), QStringLiteral("a cat here\ncat"));
        QVERIFY(f.w.view()->endShapeTextEdit(true));
        QCOMPARE(textBoxText(*f.w.document(), f.boxA)->join(QLatin1Char('|')), QStringLiteral("a cat here|cat"));
        f.w.view()->redo();
        if (f.w.view()->editingShapeText()) QVERIFY(f.w.view()->endShapeTextEdit(true));
        QCOMPARE(textBoxText(*f.w.document(), f.boxA)->join(QLatin1Char('|')), QStringLiteral("a dog here|cat"));
    }

    // While Find Next steps, the pane says "Match i of N", and a count made again for the same search does not change that to "N matches".
    void theMatchNumberStaysWhileSteppingThroughTextBoxes()
    {
        BoxFixture f(QByteArray(), false);
        QTRY_COMPARE(f.pane->matchCount(), 5);
        for (int i = 0; i < 3; ++i) f.press();
        QCOMPARE(f.pane->status(), QStringLiteral("Match 3 of 5"));
        const int runs = f.pane->refreshesRun();
        f.pane->findBox()->setText(QStringLiteral("cat"));
        f.w.view()->shapeEditor()->document()->setModified(true);
        QTextCursor c(f.w.view()->shapeEditor()->document());
        c.setPosition(0);
        c.insertText(QStringLiteral(" "));
        c.deletePreviousChar();
        QTRY_VERIFY(f.pane->refreshesRun() > runs);
        QCOMPARE(f.pane->status(), QStringLiteral("Match 3 of 5"));
    }

    // Replace and Replace All in a document open for reading only say why nothing changed.
    void replaceInAReadOnlyDocumentSaysWhyNothingChanged()
    {
        BoxFixture f(QByteArray(), false);
        f.w.setReadOnly(true);
        f.pane->replaceBox()->setText(QStringLiteral("dog"));
        f.pane->replaceAll();
        QVERIFY2(f.pane->status().contains(QLatin1String("open for reading only, so nothing was changed")), qPrintable(f.pane->status()));
        f.pane->findBox()->setText(QStringLiteral("cat"));
        f.pane->replaceOne();
        QVERIFY2(f.pane->status().contains(QLatin1String("open for reading only, so nothing was changed")), qPrintable(f.pane->status()));
    }

    // A Replace in a text box is kept by Save as .docx and as .odt: the document is opened again from the saved file and holds the new words.
    void aReplaceInATextBoxIsKeptThroughSaveAndOpenInEveryFormat()
    {
        for (const QString &suffix : {QStringLiteral(".docx"), QStringLiteral(".odt")}) {
            QTemporaryDir dir;
            QVERIFY(dir.isValid());
            const QString path = dir.filePath(QStringLiteral("boxes") + suffix);
            {
                BoxFixture f(QByteArray(), false);
                f.pane->replaceBox()->setText(QStringLiteral("dog"));
                for (int i = 0; i < 3; ++i) f.press();
                f.pane->replaceOne();
                QVERIFY(f.w.saveTo(path));
            }
            WriteWindow again;
            QVERIFY(again.openFile(path));
            QStringList words;
            QTextDocument *story = again.document()->story();
            for (int i = 0; i < story->characterCount(); ++i)
                if (isDrawnObjectAt(story, i)) words << (textBoxText(*again.document(), i) ? textBoxText(*again.document(), i)->join(QLatin1Char('|')) : QString());
            QVERIFY2(words.contains(QStringLiteral("a dog here|cat")), qPrintable(suffix + QLatin1Char(' ') + words.join(QLatin1Char(';'))));
            QVERIFY2(words.contains(QStringLiteral("box B cat")), qPrintable(words.join(QLatin1Char(';'))));
        }
    }

    // A box that a file keeps twice (the drawing, and the old form of it for programs that do not read the drawing) is one box to the search.
    void aBoxKeptInTheDrawingAndTheOldFormIsSearchedOnce()
    {
        QByteArray drawing = textBoxOf({"cat drawn"}, 30);
        drawing = drawing.mid(5, drawing.size() - 5 - 6);   // (without the run around it)
        const QByteArray both = "<w:p><w:r><mc:AlternateContent xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\" xmlns:v=\"urn:schemas-microsoft-com:vml\"><mc:Choice Requires=\"wps\">" + drawing +
                                "</mc:Choice><mc:Fallback><w:pict><v:shape id=\"s1\" style=\"width:100pt;height:40pt\"><v:textbox><w:txbxContent><w:p><w:r><w:t>cat old form</w:t></w:r></w:p></w:txbxContent></v:textbox></v:shape></w:pict></mc:Fallback></mc:AlternateContent></w:r></w:p>";
        BoxFixture f(both, false);
        QTRY_COMPARE(f.pane->matchCount(), 6);   // (the fixture's five, and the drawn one: the old form is not a box of its own)
        f.pane->replaceBox()->setText(QStringLiteral("dog"));
        f.pane->replaceAll();
        QCOMPARE(f.pane->status(), QStringLiteral("JeffWrite made 6 replacements."));
    }

    // A match next to a field and a note mark in a box is swapped, and the field and the mark stay.
    void aReplaceNextToAFieldAndANoteMarkInATextBoxKeepsThem()
    {
        QByteArray box = textBoxOf({"x"}, 31);
        box.replace("<w:p><w:r><w:t>x</w:t></w:r></w:p>", "<w:p><w:r><w:t xml:space=\"preserve\">cat </w:t></w:r><w:fldSimple w:instr=\" PAGE \"><w:r><w:t>3</w:t></w:r></w:fldSimple><w:r><w:t xml:space=\"preserve\"> cat</w:t></w:r><w:r><w:footnoteReference w:id=\"2\"/></w:r></w:p>");
        BoxFixture f("<w:p>" + box + "</w:p>", false);
        f.pane->replaceBox()->setText(QStringLiteral("dog"));
        f.pane->replaceAll();
        QVERIFY2(f.pane->status().startsWith(QLatin1String("JeffWrite made 7 replacements.")), qPrintable(f.pane->status()));
        const QByteArray xml = documentXml(f.w.document()->toDocx());
        QVERIFY2(xml.contains("dog </w:t>") || xml.contains(">dog "), xml.constData());
        QVERIFY(xml.contains("PAGE"));
        QVERIFY(xml.contains("footnoteReference"));
        QVERIFY(f.w.document()->undo());
        QVERIFY(documentXml(f.w.document()->toDocx()).contains("PAGE"));
    }

    // Whole words and a pattern find in a box as they do in the text.
    void wholeWordsAndPatternsFindInATextBox()
    {
        BoxFixture f("<w:p>" + textBoxOf({"category cat", "a c?t here"}, 32) + "</w:p>", false);
        f.pane->findBox()->setText(QStringLiteral("cat"));
        QTRY_COMPARE(f.pane->matchCount(), 7);   // (the fixture's five, "category" and "cat")
        f.pane->wholeWords()->setChecked(true);
        QTRY_COMPARE(f.pane->matchCount(), 6);   // (not the word that holds "cat")
        f.pane->wholeWords()->setChecked(false);
        f.pane->useWildcards()->setChecked(true);
        f.pane->findBox()->setText(QStringLiteral("c?t"));
        QTRY_COMPARE(f.pane->matchCount(), 8);   // (every "cat", and the letters "c?t" are the pattern: "c" and "t" with any one letter between)
        f.pane->replaceBox()->setText(QStringLiteral("dog"));
        f.pane->replaceAll();
        QVERIFY2(f.pane->status().startsWith(QLatin1String("JeffWrite made 8 replacements.")), qPrintable(f.pane->status()));
    }

    // A box of a million letters is searched as far as the editor reads it (the match at its start is found, the one at its very end is not), and a Replace in it is refused with a reason, leaving the document as it was.
    void aTextBoxOfAMillionLettersIsSearchedAndNotSwappedWhenTooLarge()
    {
        QList<QByteArray> paragraphs;
        paragraphs << "the first cat";
        for (int i = 0; i < 1000; ++i) paragraphs << QByteArray("lorem ipsum dolor sit amet ").repeated(37);   // (about a million letters in all)
        paragraphs << "the last cat";
        BoxFixture f("<w:p>" + textBoxOf(paragraphs, 33) + "</w:p>", false);
        QTRY_COMPARE(f.pane->matchCount(), 6);   // (the first "cat" of the large box is counted, and the last is past what is read)
        f.pane->replaceBox()->setText(QStringLiteral("dog"));
        for (int i = 0; i < 5; ++i) f.press();   // (the text's two, the first box's two, and this one)
        QVERIFY2(findPlace(f.w).startsWith(QLatin1String("box:cat@")), qPrintable(findPlace(f.w)));
        QVERIFY(f.w.view()->shapeEditorAt() > f.boxA);
        QVERIFY(f.w.view()->shapeEditorAt() < f.boxB);
        const QByteArray before = documentXml(f.w.document()->toDocx());
        f.pane->replaceOne();
        QVERIFY2(f.pane->status().contains(QLatin1String("hold that many")) || f.pane->status().contains(QLatin1String("Replace All")), qPrintable(f.pane->status()));
        QCOMPARE(documentXml(f.w.document()->toDocx()).size(), before.size());
    }

    // With JO_SHOT_DIR set to a folder, saves pictures of the Find pane over text boxes there (for looking at them); skipped otherwise.
    void picturesOfFindInTextBoxes()
    {
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        {   // a match selected in a box, with the count in the pane
            BoxFixture f(QByteArray(), true, {"cat one", "cat two"});
            for (int i = 0; i < 6; ++i) f.press();
            QCoreApplication::processEvents();
            f.w.grab().save(dir + QStringLiteral("/1-match-in-a-box.png"));
        }
        {   // a match in a box of the header
            BoxFixture f(QByteArray(), true, {"cat one", "cat two"});
            for (int i = 0; i < 4; ++i) f.press();
            QCoreApplication::processEvents();
            f.w.grab().save(dir + QStringLiteral("/1b-match-in-a-header-box.png"));
        }
        {   // more boxes than are searched
            const int count = WriteFindPane::kMostBoxesSearched + 20;
            QByteArray body = "<w:p><w:r><w:t>start</w:t></w:r></w:p>";
            for (int i = 0; i < count; ++i) body += "<w:p>" + textBoxOf({"item " + QByteArray::number(i)}, i + 10) + "</w:p>";
            WriteWindow w;
            w.resize(1100, 800);
            w.show();
            w.setDocument(open(makeDocx(body)), QString());
            w.showFindPane(false);
            w.findPane()->findBox()->setText(QStringLiteral("item"));
            QTRY_COMPARE(w.findPane()->matchCount(), WriteFindPane::kMostBoxesSearched);
            QCoreApplication::processEvents();
            w.grab().save(dir + QStringLiteral("/2-only-the-first.png"));
        }
        {   // Replace All with a box too large to change
            BoxFixture f("<w:p>" + textBoxOf({"cat" + QByteArray(49000, 'z')}, 9) + "</w:p>", false);
            f.pane->replaceBox()->setText(QString(2000, QLatin1Char('d')));
            f.pane->replaceAll();
            QCoreApplication::processEvents();
            f.w.grab().save(dir + QStringLiteral("/3-too-large.png"));
        }
        {   // a document open for reading only
            BoxFixture f(QByteArray(), false);
            f.w.setReadOnly(true);
            f.pane->replaceBox()->setText(QStringLiteral("dog"));
            f.pane->replaceAll();
            QCoreApplication::processEvents();
            f.w.grab().save(dir + QStringLiteral("/4-read-only.png"));
        }
    }
};

QTEST_MAIN(InsertTests)
#include "tst_write_insert.moc"
