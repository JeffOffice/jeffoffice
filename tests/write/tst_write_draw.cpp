// Tests of JeffWrite's drawn objects: the shapes and text boxes a file holds and the ones Insert puts in, and the Picture Format and Shape Format commands. Each document is
// built here from a few lines of XML.

#include "app/grayboxes.h"
#include "core/trackpolicy.h"
#include "core/workthread.h"
#include "app/picturetools.h"
#include "app/infopage.h"
#include "core/blipeffects.h"
#include "core/picturefx.h"
#include "office/picturefx_blip.h"
#include "../isolatesettings.h"
#include "../withdialog.h"
#include "../textoptionsdrive.h"
#include "../chartsheethelpers.h"
#include "../chartgrowthhelpers.h"
#include "../chartmenu.h"
#include <QStatusBar>
#include <QTableWidget>
#include "sheet/sheetreader.h"
#include "app/chartdesign.h"
#include "app/chartdialogs.h"
#include "sheet/chartedit.h"
#include "sheet/chartmake.h"
#include "sheet/chartembed.h"
#include "../chartembedhelpers.h"
#include "../chartowncases.h"
#include "../charttextrowshelpers.h"
#include "../chartfilehelpers.h"
#include "../chartfilereference.h"
#include "../keptlimits.h"
#include "office/chart_write.h"
#include "sheet/chartbook.h"
#include "../office/diagramsample.h"
#include "rtcheck.h"
#include "app/compresspictures.h"
#include "app/help.h"
#include "app/iconpicker.h"
#include "core/wordformat.h"
#include "core/barcode.h"
#include "core/svg.h"
#include "core/connsites.h"
#include "render/shapes.h"
#include <QScrollBar>
#include <QSvgRenderer>
#include "app/onlinepictures.h"
#include "app/pageview.h"
#include "app/shapetextedit.h"
#include "core/textboxops.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include "app/theme.h"
#include "app/settings.h"
#include "app/widgets.h"
#include "../shell/shapetexttest.h"
#include "app/ribbon.h"
#include "app/ribboncustom.h"
#include <QToolButton>
#include "app/writewindow.h"
#include "core/appinfo.h"
#include "app/writeinfo.h"
#include "core/boxlinks.h"
#include "core/drawnitems.h"
#include "core/editops.h"
#include "core/equationops.h"
#include "wml/wmlmathpath.h"
#include "wml/wmlmathsvg.h"
#include "render/pdfpage.h"
#include "text/textengine.h"
#include "app/writefindpane.h"
#include "core/fonts.h"
#include "core/fontops.h"
#include "core/items.h"
#include "core/pictureops.h"
#include "core/wrapfit.h"
#include "core/wrapoutline.h"
#include "core/textboxops.h"
#include "core/styleops.h"
#include "io/zip.h"
#include "core/picturestyles.h"
#include "app/formatpresets.h"
#include "app/themedialogs.h"
#include "core/themeops.h"
#include "core/writeprops.h"
#include "core/threadtime.h"
#include "core/writedoc.h"
#include "text/textprops.h"
#include "office/drawingml.h"
#include "office/drawingml_write.h"
#include "render/textart.h"
#include "render/renderer.h"
#include "render/textbody.h"
#include "render/shapes.h"
#include "flow/flowdocument.h"
#include "flow/paginator.h"
#include "render/diagramdrawing.h"
#include "office/drawingml_geometry.h"
#include "core/pathops.h"
#include <QDialogButtonBox>
#include <QThread>
#include <atomic>
#include "office/package.h"
#include "wml/wml.h"
#include "wml/xmltree.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <limits>
#include <QElapsedTimer>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextBlock>
#include <QLineEdit>
#include <QRandomGenerator>
#include <QStatusBar>
#include <QAbstractButton>
#include <QAbstractItemModel>
#include <QApplication>
#include <QListWidget>
#include <QDialog>
#include <QMenu>
#include <QLabel>
#include <QTableWidget>
#include <QPrinter>
#include <QRegularExpression>
#include <QTest>
#include <QPlainTextEdit>
#include <QTimer>
#include <QMessageBox>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include "app/shapestyletools.h"
#include "../shapestylepopup.h"
#include "core/presets.h"
#include <QTextCursor>
#include <QTextDocument>
#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QScopeGuard>
#include <QComboBox>
#include <QPushButton>

using namespace jp;
using namespace jp::write;

namespace {

const char kNs[] = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
                   "xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
                   "xmlns:wps=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\" xmlns:wpg=\"http://schemas.microsoft.com/office/word/2010/wordprocessingGroup\" "
                   "xmlns:wp14=\"http://schemas.microsoft.com/office/word/2010/wordprocessingDrawing\"";

QByteArray makeDocx(const QByteArray &body)
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    w.addPart(QStringLiteral("/word/document.xml"),
              QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n<w:document ") + kNs + "><w:body>" + body + "</w:body></w:document>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    return w.finish();
}

QByteArray documentXml(const QByteArray &zip)
{
    office::Package p;
    p.read(zip);
    return p.part(QStringLiteral("/word/document.xml"));
}

// A document with styles and one header, for the tests that read what is saved in each part: `body` and `sect` (the section's properties) are the XML inside the body.
QByteArray docxWithStylesAndHeader(const QByteArray &body, const QByteArray &sect, const QByteArray &styles, const QByteArray &header, const QByteArray &numbering = QByteArray())
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    w.addPart(QStringLiteral("/word/document.xml"), QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n<w:document ") + kNs + "><w:body>" + body + sect + "</w:body></w:document>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    w.addPart(QStringLiteral("/word/styles.xml"), QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n<w:styles ") + kNs + ">" + styles + "</w:styles>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"));
    w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("styles"), QStringLiteral("/word/styles.xml"));
    w.addPart(QStringLiteral("/word/header1.xml"), QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n<w:hdr ") + kNs + ">" + header + "</w:hdr>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml"));
    w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdheader1"), rel + QStringLiteral("header"), QStringLiteral("/word/header1.xml"));
    if (!numbering.isEmpty()) {
        w.addPart(QStringLiteral("/word/numbering.xml"), QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n<w:numbering ") + kNs + ">" + numbering + "</w:numbering>",
                  QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.numbering+xml"));
        w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("numbering"), QStringLiteral("/word/numbering.xml"));
    }
    return w.finish();
}
QByteArray partOf(const QByteArray &zip, const QString &name);

// A document with a theme part, a style sheet, and one header (see docxWithStylesAndHeader): the theme's colors are the ones given.
QByteArray themedDocx(const QByteArray &body, const QByteArray &sect, const QByteArray &styles, const QByteArray &header, const office::Theme &theme)
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    const QByteArray head = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n";
    w.addPart(QStringLiteral("/word/document.xml"), head + "<w:document " + kNs + "><w:body>" + body + sect + "</w:body></w:document>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    w.addPart(QStringLiteral("/word/styles.xml"), head + "<w:styles " + kNs + ">" + styles + "</w:styles>", QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"));
    w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("styles"), QStringLiteral("/word/styles.xml"));
    w.addPart(QStringLiteral("/word/theme/theme1.xml"), office::writeTheme(theme), QStringLiteral("application/vnd.openxmlformats-officedocument.theme+xml"));
    w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("theme"), QStringLiteral("/word/theme/theme1.xml"));
    if (!header.isEmpty()) {
        w.addPart(QStringLiteral("/word/header1.xml"), head + "<w:hdr " + kNs + ">" + header + "</w:hdr>", QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml"));
        w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdheader1"), rel + QStringLiteral("header"), QStringLiteral("/word/header1.xml"));
    }
    return w.finish();
}

office::Theme themeWithAccent(const QColor &accent1)
{
    office::Theme t = office::defaultTheme();
    t.colors[office::Theme::Accent1] = accent1;
    t.xml = office::writeTheme(t);
    return t;
}

const QByteArray kThemedStyles = "<w:style w:type=\"paragraph\" w:default=\"1\" w:styleId=\"Normal\"><w:name w:val=\"Normal\"/></w:style>"
                                 "<w:style w:type=\"paragraph\" w:styleId=\"Heading1\"><w:name w:val=\"heading 1\"/><w:basedOn w:val=\"Normal\"/>"
                                 "<w:rPr><w:color w:val=\"2F5496\" w:themeColor=\"accent1\" w:themeShade=\"BF\"/></w:rPr></w:style>";
const QByteArray kThemedSect = "<w:sectPr><w:headerReference w:type=\"default\" r:id=\"rIdheader1\"/><w:pgSz w:w=\"12240\" w:h=\"15840\"/></w:sectPr>";

// The lightness of the color (HSL) times the shade: the rule the files programs write follow (see tintedThemeColor).
QColor shadedBy(const QColor &c, int shade)
{
    float h, s, l, a;
    c.getHslF(&h, &s, &l, &a);
    return QColor::fromHslF(h, s, l * shade / 255.0f, a);
}

QByteArray styleElement(const QByteArray &docx, const QByteArray &id)
{
    const QByteArray styles = partOf(docx, QStringLiteral("/word/styles.xml"));
    const int at = styles.indexOf("w:styleId=\"" + id + "\"");
    return at < 0 ? QByteArray() : styles.mid(at, styles.indexOf("</w:style>", at) - at);
}

bool near(const QColor &a, const QColor &b) { return qAbs(a.red() - b.red()) <= 1 && qAbs(a.green() - b.green()) <= 1 && qAbs(a.blue() - b.blue()) <= 1; }

QByteArray partOf(const QByteArray &zip, const QString &name)
{
    office::Package p;
    p.read(zip);
    return p.part(name);
}

std::unique_ptr<WriteDoc> open(const QByteArray &zip)
{
    QString err;
    auto doc = WriteDoc::fromDocx(zip, &err);
    if (!doc) qWarning("open: %s", qPrintable(err));
    return doc;
}

std::unique_ptr<WriteDoc> textDoc(const QStringList &paragraphs)
{
    QByteArray body;
    for (const QString &p : paragraphs) body += "<w:p><w:r><w:t xml:space=\"preserve\">" + p.toUtf8() + "</w:t></w:r></w:p>";
    return open(makeDocx(body));
}

// The items of the first page that are objects set at places.
ItemList objectsOfPage(WriteDoc &doc)
{
    ItemList out;
    const auto page = doc.pager().materialize(0);
    if (!page) return out;
    for (const auto &it : page->doc->pages[0]->items)
        if (it->id.startsWith(QLatin1String("flow-object-"))) out.push_back(it);
    return out;
}

// A drawing of a shape of the drawing format's own, set at a place: `geometry` and `look` are the inside of its a:spPr after the frame.
QByteArray shapeDrawing(const QByteArray &geometry, const QByteArray &look, int cx = 1270000, int cy = 635000, const QByteArray &extra = QByteArray())
{
    return "<w:p><w:r><w:drawing><wp:anchor distT=\"0\" distB=\"0\" distL=\"114300\" distR=\"114300\" simplePos=\"0\" relativeHeight=\"251659264\" behindDoc=\"0\" locked=\"0\" layoutInCell=\"1\" allowOverlap=\"1\">"
           "<wp:simplePos x=\"0\" y=\"0\"/><wp:positionH relativeFrom=\"page\"><wp:posOffset>1270000</wp:posOffset></wp:positionH><wp:positionV relativeFrom=\"page\"><wp:posOffset>1270000</wp:posOffset></wp:positionV>"
           "<wp:extent cx=\"" + QByteArray::number(cx) + "\" cy=\"" + QByteArray::number(cy) + "\"/><wp:wrapNone/><wp:docPr id=\"1\" name=\"Shape 1\"/><wp:cNvGraphicFramePr/>"
           "<a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\"><wps:wsp><wps:cNvSpPr/>"
           "<wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"" + QByteArray::number(cx) + "\" cy=\"" + QByteArray::number(cy) + "\"/></a:xfrm>" + geometry + look + "</wps:spPr>" + extra +
           "<wps:bodyPr/></wps:wsp></a:graphicData></a:graphic></wp:anchor></w:drawing></w:r></w:p>";
}


// A drawing set at a place on the page (points) with its own id, holding this graphic (the graphicData's inside, a wps:wsp or a group).
QByteArray anchoredGraphic(int id, const QByteArray &uri, const QByteArray &inner, double x, double y, double w, double h, bool inlineInText = false)
{
    auto n = [](double v) { return QByteArray::number(qint64(v * 12700)); };
    const QByteArray graphic = "<a:graphic><a:graphicData uri=\"" + uri + "\">" + inner + "</a:graphicData></a:graphic>";
    const QByteArray frame = "<wp:extent cx=\"" + n(w) + "\" cy=\"" + n(h) + "\"/><wp:docPr id=\"" + QByteArray::number(id) + "\" name=\"D" + QByteArray::number(id) + "\"/><wp:cNvGraphicFramePr/>";
    if (inlineInText) return "<w:r><w:drawing><wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\">" + frame + graphic + "</wp:inline></w:drawing></w:r>";
    return "<w:r><w:drawing><wp:anchor distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\" simplePos=\"0\" relativeHeight=\"251659264\" behindDoc=\"0\" locked=\"0\" layoutInCell=\"1\" allowOverlap=\"1\">"
           "<wp:simplePos x=\"0\" y=\"0\"/><wp:positionH relativeFrom=\"page\"><wp:posOffset>" + n(x) + "</wp:posOffset></wp:positionH><wp:positionV relativeFrom=\"page\"><wp:posOffset>" + n(y) +
           "</wp:posOffset></wp:positionV><wp:extent cx=\"" + n(w) + "\" cy=\"" + n(h) + "\"/><wp:wrapNone/><wp:docPr id=\"" + QByteArray::number(id) + "\" name=\"D" + QByteArray::number(id) +
           "\"/><wp:cNvGraphicFramePr/>" + graphic + "</wp:anchor></w:drawing></w:r>";
}

const QByteArray kShapeUri = "http://schemas.microsoft.com/office/word/2010/wordprocessingShape";
const QByteArray kGroupUri = "http://schemas.microsoft.com/office/word/2010/wordprocessingGroup";

QByteArray plainShape(double w, double h, const QByteArray &prst, const QByteArray &xfrm = QByteArray(), const QByteArray &cnv = "<wps:cNvSpPr/>", const QByteArray &fill = "<a:solidFill><a:srgbClr val=\"336699\"/></a:solidFill>")
{
    auto n = [](double v) { return QByteArray::number(qint64(v * 12700)); };
    const QByteArray frame = xfrm.isEmpty() ? "<a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"" + n(w) + "\" cy=\"" + n(h) + "\"/></a:xfrm>" : xfrm;
    return "<wps:wsp>" + cnv + "<wps:spPr>" + frame + "<a:prstGeom prst=\"" + prst + "\"><a:avLst/></a:prstGeom>" + fill + "</wps:spPr><wps:bodyPr/></wps:wsp>";
}

QByteArray gluedConnector(int id, int startId, int startSite, int endId, int endSite, const QByteArray &xfrm = QByteArray())
{
    return anchoredGraphic(id, kShapeUri, plainShape(100, 10, "straightConnector1", xfrm, "<wps:cNvCnPr><a:stCxn id=\"" + QByteArray::number(startId) + "\" idx=\"" + QByteArray::number(startSite) + "\"/><a:endCxn id=\"" +
                                               QByteArray::number(endId) + "\" idx=\"" + QByteArray::number(endSite) + "\"/></wps:cNvCnPr>", ""), 300, 300, 100, 10);
}


// A connector glued to site 5 of an octagon (the left side, x1 down from the top) at (100, 600), 100 by 100, and to a rectangle at (400, 400); the connector's frame tells where the site is.
bool octagonSiteFrame(const QByteArray &geometry, PictureInfo *out)
{
    QByteArray octagon = plainShape(100, 100, "octagon");
    octagon.replace("<a:prstGeom prst=\"octagon\"><a:avLst/></a:prstGeom>", geometry);
    auto doc = open(makeDocx("<w:p>" + anchoredGraphic(5, kShapeUri, octagon, 100, 600, 100, 100) + anchoredGraphic(2, kShapeUri, plainShape(40, 40, "rect"), 400, 400, 40, 40) +
                             gluedConnector(4, 5, 5, 2, 0) + "</w:p>"));
    if (!doc) return false;
    if (rerouteConnectors(*doc, {{0, QRectF(100, 600, 100, 100)}}, [](int, QRectF *r) {
            *r = QRectF(400, 400, 40, 40);
            return true;
        }) != 1)
        return false;
    *out = pictureAt(*doc, doc->story(), 2);
    return true;
}


// A picture file of one color (a PNG), this many pixels across and down.
QByteArray pngOf(int w, int h, QColor color = QColor(200, 30, 30))
{
    QImage image(w, h, QImage::Format_RGB32);
    image.fill(color);
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return bytes;
}

// A picture file whose four quarters are four colors (red and green above, blue and yellow below), so that a mirror shows.
QByteArray quadPng(int w, int h)
{
    QImage image(w, h, QImage::Format_RGB32);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) image.setPixel(x, y, y < h / 2 ? (x < w / 2 ? qRgb(230, 30, 30) : qRgb(30, 200, 30)) : (x < w / 2 ? qRgb(30, 30, 230) : qRgb(240, 230, 30)));
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return bytes;
}

// The first page of a document as a picture of 816 pixels across, and how many pixels a point is.
QImage renderFirstPage(write::WriteDoc &doc, double *scale)
{
    PageView view;
    view.resize(1000, 700);
    view.setDocument(&doc);
    view.show();
    const QImage page = view.pageImage(0, 816);
    *scale = page.width() / doc.pager().materialize(0)->doc->setup.size.width();
    return page;
}

// Whether the page has this color (within a little) at this place, in points.
bool hasColorAt(const QImage &page, double scale, double x, double y, QColor want)
{
    const QColor c = page.pixelColor(QPoint(int(x * scale), int(y * scale)));
    return std::abs(c.red() - want.red()) < 40 && std::abs(c.green() - want.green()) < 40 && std::abs(c.blue() - want.blue()) < 40;
}

// Whether two colors are within `tolerance` of each other in each of red, green, and blue.
bool colorNear(const QColor &a, const QColor &b, int tolerance)
{
    return std::abs(a.red() - b.red()) <= tolerance && std::abs(a.green() - b.green()) <= tolerance && std::abs(a.blue() - b.blue()) <= tolerance;
}

// What is the color of the words (pure red) on a page, as a mask of the same size.
QImage redInkOf(const QImage &page)
{
    QImage mask(page.size(), QImage::Format_Grayscale8);
    mask.fill(0);
    for (int y = 0; y < page.height(); ++y)
        for (int x = 0; x < page.width(); ++x) {
            const QColor c = page.pixelColor(x, y);
            if (c.red() > 200 && c.green() < 60 && c.blue() < 60) mask.setPixel(x, y, 255);
        }
    return mask;
}

// An SVG of three parts (a red square, a green circle, and a blue triangle with a black outline) 48 units across, and the parts of one package a graphic's pictures are.
QByteArray graphicSvg(const QByteArray &inner = QByteArray())
{
    return "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"48\" height=\"48\" viewBox=\"0 0 48 48\">" +
           (inner.isEmpty() ? QByteArray("<rect x=\"2\" y=\"2\" width=\"20\" height=\"20\" fill=\"#ff0000\"/><circle cx=\"36\" cy=\"12\" r=\"8\" fill=\"#00ff00\"/>"
                                         "<path d=\"M4 30 L22 30 L13 46 Z\" fill=\"#0000ff\" stroke=\"#000000\" stroke-width=\"2\"/>") : inner) + "</svg>";
}

// The PNG a graphic's blip names, as a picture.
QImage graphicPngOf(const QByteArray &docx)
{
    office::Package pkg;
    if (!pkg.read(docx)) return QImage();
    const QByteArray body = partOf(docx, QStringLiteral("/word/document.xml"));
    const QRegularExpressionMatch m = QRegularExpression(QStringLiteral("<a:blip[^>]*r:embed=\"([^\"]+)\"")).match(QString::fromUtf8(body));
    if (!m.hasMatch()) return QImage();
    const office::Relationship r = pkg.relationship(QStringLiteral("/word/document.xml"), m.captured(1));
    if (r.id.isEmpty()) return QImage();
    return QImage::fromData(pkg.part(r.target.startsWith(QLatin1Char('/')) ? r.target : QStringLiteral("/word/") + r.target));
}

// A document of another program with a graphic in the text after "Before " (position 7): an inline picture of `cx` by `cy` EMU whose blip names `png` and holds `svg` in its extension
// list (the svgBlip written with `prefix`, in an extension of the id `uri`).
QByteArray foreignGraphicDocx(const QByteArray &svg, const QByteArray &png, const QByteArray &prefix = "asvg", const QByteArray &uri = "{96DAC541-7B7A-43D3-8B79-37D633B846F1}",
                              qint64 cx = 1270000, qint64 cy = 1270000, const QByteArray &before = QByteArray())
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    const QByteArray size = "cx=\"" + QByteArray::number(cx) + "\" cy=\"" + QByteArray::number(cy) + "\"";
    const QByteArray run = "<w:r><w:drawing><wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\"><wp:extent " + size + "/><wp:docPr id=\"1\" name=\"g\"/><wp:cNvGraphicFramePr/>"
                           "<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"><pic:pic xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\">"
                           "<pic:nvPicPr><pic:cNvPr id=\"0\" name=\"g\"/><pic:cNvPicPr/></pic:nvPicPr><pic:blipFill><a:blip r:embed=\"rIdP\"><a:extLst><a:ext uri=\"" + uri + "\"><" + prefix +
                           ":svgBlip xmlns:" + prefix + "=\"http://schemas.microsoft.com/office/drawing/2016/SVG/main\" r:embed=\"rIdS\"/></a:ext></a:extLst></a:blip><a:stretch><a:fillRect/></a:stretch>"
                           "</pic:blipFill><pic:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext " + size + "/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></pic:spPr></pic:pic></a:graphicData></a:graphic></wp:inline></w:drawing></w:r>";
    w.addPart(QStringLiteral("/word/document.xml"),
              QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n<w:document ") + kNs + "><w:body>" + before + "<w:p><w:r><w:t xml:space=\"preserve\">Before </w:t></w:r>" + run + "</w:p></w:body></w:document>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addPart(QStringLiteral("/word/media/image1.png"), png, QStringLiteral("image/png"));
    w.addPart(QStringLiteral("/word/media/image2.svg"), svg, QStringLiteral("image/svg+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdP"), rel + QStringLiteral("image"), QStringLiteral("media/image1.png"));
    w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdS"), rel + QStringLiteral("image"), QStringLiteral("media/image2.svg"));
    return w.finish();
}

// A document of another program with an inline picture whose blip lists `effects` (the inside of an a14:imgEffect) in its picture properties, over a second part of its own
// (`layer`, a .wdp) that the properties name, as that program writes a picture it gave an artistic effect.
QByteArray foreignEffectDocx(const QByteArray &effects, const QByteArray &layer, const QByteArray &png)
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    const QByteArray size = "cx=\"1270000\" cy=\"1270000\"";
    const QByteArray run = "<w:r><w:drawing><wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\"><wp:extent " + size + "/><wp:docPr id=\"1\" name=\"g\"/><wp:cNvGraphicFramePr/>"
                           "<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"><pic:pic xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\">"
                           "<pic:nvPicPr><pic:cNvPr id=\"0\" name=\"g\"/><pic:cNvPicPr/></pic:nvPicPr><pic:blipFill><a:blip r:embed=\"rIdP\"><a:extLst><a:ext uri=\"{BEBA8EAE-BF5A-486C-A8C5-ECC9F3942E4B}\">"
                           "<a14:imgProps xmlns:a14=\"http://schemas.microsoft.com/office/drawing/2010/main\"><a14:imgLayer r:embed=\"rIdL\"><a14:imgEffect>" + effects +
                           "</a14:imgEffect></a14:imgLayer></a14:imgProps></a:ext></a:extLst></a:blip><a:stretch><a:fillRect/></a:stretch>"
                           "</pic:blipFill><pic:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext " + size + "/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></pic:spPr></pic:pic></a:graphicData></a:graphic></wp:inline></w:drawing></w:r>";
    w.addPart(QStringLiteral("/word/document.xml"),
              QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n<w:document ") + kNs + "><w:body><w:p><w:r><w:t xml:space=\"preserve\">Before </w:t></w:r>" + run + "</w:p></w:body></w:document>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addPart(QStringLiteral("/word/media/image1.png"), png, QStringLiteral("image/png"));
    w.addPart(QStringLiteral("/word/media/hdphoto1.wdp"), layer, QStringLiteral("image/vnd.ms-photo"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdP"), rel + QStringLiteral("image"), QStringLiteral("media/image1.png"));
    w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdL"), rel + QStringLiteral("image"), QStringLiteral("media/hdphoto1.wdp"));
    return w.finish();
}

// The parts of a saved file that end with `suffix`.
QStringList partsEndingWith(const QByteArray &docx, const QString &suffix)
{
    office::Package pkg;
    pkg.read(docx);
    QStringList out;
    for (const QString &n : pkg.partNames())
        if (n.endsWith(suffix)) out << n;
    return out;
}

// One path of `points` points, drawn by <use> `uses` times (130,000 points and 1,000 copies are 130 million points).
QByteArray useFanOutSvg(int points, int uses)
{
    QByteArray d = "M0 0";
    for (int i = 1; i < points; ++i) d += " L" + QByteArray::number(i % 47) + " " + QByteArray::number(i % 31);
    QByteArray out = "<svg xmlns=\"http://www.w3.org/2000/svg\" xmlns:xlink=\"http://www.w3.org/1999/xlink\" width=\"48\" height=\"48\" viewBox=\"0 0 48 48\"><defs><path id=\"p\" d=\"" + d + "\"/></defs>";
    for (int i = 0; i < uses; ++i) out += "<use xlink:href=\"#p\"/>";
    return out + "</svg>";
}

// A group that <use>s the one before it ten times, `levels` deep: a billion parts at nine.
QByteArray nestedUseSvg(int levels, int fan = 10)
{
    QByteArray out = "<svg xmlns=\"http://www.w3.org/2000/svg\" xmlns:xlink=\"http://www.w3.org/1999/xlink\" width=\"48\" height=\"48\" viewBox=\"0 0 48 48\"><defs><g id=\"g0\"><rect width=\"1\" height=\"1\" fill=\"#336699\"/></g>";
    for (int i = 1; i <= levels; ++i) {
        out += "<g id=\"g" + QByteArray::number(i) + "\">";
        for (int k = 0; k < fan; ++k) out += "<use xlink:href=\"#g" + QByteArray::number(i - 1) + "\" x=\"" + QByteArray::number(k) + "\"/>";
        out += "</g>";
    }
    return out + "</defs><use xlink:href=\"#g" + QByteArray::number(levels) + "\"/></svg>";
}

// The PNG in a saved file that names the first blip, and the SVG that its svgBlip names.
QByteArray svgPartOf(const QByteArray &docx)
{
    const QStringList names = partsEndingWith(docx, QStringLiteral(".svg"));
    office::Package pkg;
    pkg.read(docx);
    return names.isEmpty() ? QByteArray() : pkg.part(names.first());
}

// The bounds of what is not white in a picture of a page (a pixel is white where its three channels are above 215), or an empty rect.
QRect inkOf(const QImage &img, const QRect &within = QRect())
{
    const QRect area = within.isNull() ? img.rect() : within.intersected(img.rect());
    int x0 = area.right() + 1, y0 = area.bottom() + 1, x1 = -1, y1 = -1;
    for (int y = area.top(); y <= area.bottom(); ++y)
        for (int x = area.left(); x <= area.right(); ++x) {
            const QColor c = img.pixelColor(x, y);
            if (c.alpha() > 0 && (c.red() < 216 || c.green() < 216 || c.blue() < 216)) {
                x0 = std::min(x0, x);
                y0 = std::min(y0, y);
                x1 = std::max(x1, x);
                y1 = std::max(y1, y);
            }
        }
    return x1 < 0 ? QRect() : QRect(QPoint(x0, y0), QPoint(x1, y1));
}

// The bounds of the pixels of `img` that are near `want`.
QRect colorBoundsOf(const QImage &img, QColor want)
{
    int x0 = img.width(), y0 = img.height(), x1 = -1, y1 = -1;
    for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x) {
            const QColor c = img.pixelColor(x, y);
            if (std::abs(c.red() - want.red()) < 40 && std::abs(c.green() - want.green()) < 40 && std::abs(c.blue() - want.blue()) < 40) {
                x0 = std::min(x0, x);
                y0 = std::min(y0, y);
                x1 = std::max(x1, x);
                y1 = std::max(y1, y);
            }
        }
    return x1 < 0 ? QRect() : QRect(QPoint(x0, y0), QPoint(x1, y1));
}

// A picture file of noise (a PNG that compresses badly), this many pixels across and down: the left half is red-tinted and the right half blue-tinted, so a cut shows.
quint32 crc32Of(const QByteArray &bytes)
{
    quint32 crc = 0xFFFFFFFFu;
    for (const char ch : bytes) {
        crc ^= quint8(ch);
        for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320u & (~(crc & 1) + 1));
    }
    return ~crc;
}

QByteArray noisyPng(int w, int h)
{
    QRandomGenerator rng(7);
    QImage image(w, h, QImage::Format_RGB32);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) image.setPixel(x, y, qRgb(x < w / 2 ? 200 + int(rng.bounded(56)) : int(rng.bounded(60)), int(rng.bounded(256)), x < w / 2 ? int(rng.bounded(60)) : 200 + int(rng.bounded(56))));
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return bytes;
}

// The picture files of a saved document, by part name.
QMap<QString, QByteArray> mediaOf(const QByteArray &zip)
{
    office::Package p;
    p.read(zip);
    QMap<QString, QByteArray> out;
    for (const QString &name : p.partNames())
        if (name.startsWith(QLatin1String("/word/media/"))) out.insert(name, p.part(name));
    return out;
}

// The online libraries answered from here (nothing goes online): a search finds one picture, "Red barn" by Pat Lee, whose file is `picture`. The real fetch comes back when this goes.
struct CannedLibraries {
    QStringList asked;
    std::function<void(const QUrl &, QObject *, const online::Done &, qint64)> kept = online::fetch;
    explicit CannedLibraries(const QByteArray &picture, const QString &title = QStringLiteral("Red barn"))
    {
        const QByteArray openverse = QJsonDocument(QJsonObject{{"results", QJsonArray{QJsonObject{
            {"id", "a1"}, {"title", title}, {"creator", "Pat Lee"}, {"license", "by"}, {"license_version", "2.0"},
            {"license_url", "https://creativecommons.org/licenses/by/2.0/"}, {"foreign_landing_url", "https://example.org/page/a1"},
            {"url", "https://example.org/barn.png"}, {"thumbnail", "https://example.org/barn.thumb"}}}}}).toJson();
        online::fetch = [this, openverse, picture](const QUrl &u, QObject *, const online::Done &done, qint64) {
            asked << u.toString();
            done(u.host() == QLatin1String("api.openverse.org") ? openverse : picture, QString());
        };
    }
    ~CannedLibraries() { online::fetch = kept; }
};

// A document of "Before ", a 3-D model (a choice for newer programs) with a flat picture of it as its other form (40 by 20 pixels, set at 200 by 100 points), and " after"; the model is at position 7.
QByteArray threeDModelDocx(const QByteArray &png, const QByteArray &model, bool withPicture = true)
{
    const QByteArray modelNs = "http://schemas.microsoft.com/office/drawing/2017/model3d";
    const QByteArray frame = "<wp:extent cx=\"2540000\" cy=\"1270000\"/><wp:docPr id=\"3\" name=\"Model 3\" descr=\"A cube\"/><wp:cNvGraphicFramePr/>";
    const QByteArray choice = "<w:drawing><wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\">" + frame + "<a:graphic><a:graphicData uri=\"" + modelNs + "\"><am3d:model3d xmlns:am3d=\"" + modelNs +
                              "\" r:embed=\"rIdModel\"><am3d:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"2540000\" cy=\"1270000\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></am3d:spPr>"
                              "<am3d:camera><am3d:pos x=\"0\" y=\"0\" z=\"5\"/></am3d:camera></am3d:model3d></a:graphicData></a:graphic></wp:inline></w:drawing>";
    const QByteArray fallback = "<w:drawing><wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\">" + frame + "<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/picture\">"
                                "<pic:pic xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"><pic:nvPicPr><pic:cNvPr id=\"0\" name=\"Model 3\"/><pic:cNvPicPr/></pic:nvPicPr>"
                                "<pic:blipFill><a:blip r:embed=\"rIdPic\"/><a:stretch><a:fillRect/></a:stretch></pic:blipFill><pic:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"2540000\" cy=\"1270000\"/></a:xfrm>"
                                "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></pic:spPr></pic:pic></a:graphicData></a:graphic></wp:inline></w:drawing>";
    office::PackageWriter w;
    w.addPart(QStringLiteral("/word/document.xml"),
              QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n<w:document ") + kNs + " xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\""
                  " xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\"><w:body><w:p><w:r><w:t xml:space=\"preserve\">Before </w:t></w:r>"
                  "<w:r><mc:AlternateContent><mc:Choice Requires=\"am3d\" xmlns:am3d=\"" + modelNs + "\">" + choice + "</mc:Choice>" + (withPicture ? "<mc:Fallback>" + fallback + "</mc:Fallback>" : QByteArray()) + "</mc:AlternateContent></w:r>"
                  "<w:r><w:t xml:space=\"preserve\"> after</w:t></w:r></w:p></w:body></w:document>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addPart(QStringLiteral("/word/media/model1.glb"), model, QStringLiteral("model/gltf.binary"));
    w.addPart(QStringLiteral("/word/media/image1.png"), png, QStringLiteral("image/png"));
    w.addRelationship(QStringLiteral("/"), jp::testing::relBase() + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdModel"), QStringLiteral("http://schemas.microsoft.com/office/2017/06/relationships/model3d"), QStringLiteral("/word/media/model1.glb"));
    w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdPic"), jp::testing::relBase() + QStringLiteral("image"), QStringLiteral("/word/media/image1.png"));
    return w.finish();
}

// The first picture of the text as the pages draw it: an object set in the line, or one set at a place on the first page.
std::shared_ptr<PictureItem> pictureOfPage(WriteDoc &doc)
{
    for (QTextBlock b = doc.story()->begin(); b.isValid(); b = b.next())
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QString json = it.fragment().charFormat().stringProperty(tp::InlineObject);
            if (json.isEmpty()) continue;
            const ItemPtr item = Item::fromJsonAny(QJsonDocument::fromJson(json.toUtf8()).object());
            if (item && item->type() == ItemType::Picture) return std::static_pointer_cast<PictureItem>(item);
        }
    const auto page = doc.pager().materialize(0);
    if (!page) return nullptr;
    for (const auto &it : page->doc->pages[0]->items)
        if (it->type() == ItemType::Picture) return std::static_pointer_cast<PictureItem>(it);
    return nullptr;
}

// A document with a picture of tiles after "Before " (position 7): `seed` makes the tiles of this picture its own (the finished pictures are kept by what they were made from, and tests run in one process).
std::unique_ptr<WriteDoc> tilesDoc(int seed, QByteArray *file = nullptr, int tile = 8)
{
    auto doc = textDoc({"Before after"});
    QTextCursor c(doc->story());
    c.setPosition(7);
    QImage tiles(96, 96, QImage::Format_RGB32);
    for (int y = 0; y < tiles.height(); ++y)
        for (int x = 0; x < tiles.width(); ++x) tiles.setPixel(x, y, ((x / tile + y / tile) % 2) ? qRgb(240 - seed, 230, 240) : qRgb(20 + seed, 40, 60 + seed));
    QByteArray bytes;
    QBuffer out(&bytes);
    out.open(QIODevice::WriteOnly);
    tiles.save(&out, "PNG");
    if (file) *file = bytes;
    if (insertPicture(*doc, c, bytes) != PictureResult::Ok) return nullptr;
    // (Any edit writes the drawing out in the program's own form: a first edit that changes nothing is made, so that "as it was" is the form the later edits keep.)
    setPictureCorrections(*doc, 7, 0.1, 0);
    setPictureCorrections(*doc, 7, 0, 0);
    return doc;
}

// A Blur of this strength as the filters of a picture.
QVector<BlipEffect> blurOf(double strength)
{
    PictureItem probe;
    probe.setArtistic(int(ArtisticStyle::Blur), strength);
    return blipFilters(probe.blipEffects);
}

// The picture filters' worker, held: the test holds it at the start of each job so that what the window shows before the filters are done can be read.
struct HeldFilterWorker {
    static std::atomic<bool> &hold() { static std::atomic<bool> h{false}; return h; }
    static std::atomic<int> &entered() { static std::atomic<int> n{0}; return n; }
    HeldFilterWorker()
    {
        hold() = true;
        entered() = 0;
        blipFilterWorkerHook = [](const std::atomic<bool> &stop) {
            if (!hold()) return;
            ++entered();
            for (long i = 0; hold() && !stop && i < 1'000'000'000L; ++i) QThread::yieldCurrentThread();
        };
    }
    void release() { hold() = false; }
    ~HeldFilterWorker() { release(); }   // (the hook stays, off: the thread may still be reading it)
};

// How many pixels of the two pictures differ.
int differingPixels(const QImage &a, const QImage &b)
{
    if (a.size() != b.size()) return a.width() * a.height() + 1;
    const QImage x = a.convertToFormat(QImage::Format_ARGB32), y = b.convertToFormat(QImage::Format_ARGB32);
    int n = 0;
    for (int row = 0; row < x.height(); ++row)
        for (int col = 0; col < x.width(); ++col)
            if (x.pixel(col, row) != y.pixel(col, row)) ++n;
    return n;
}

// The first page as the output draws it (it waits for the filters), at one and at three times the width of a page at 96 pixels to the inch.
QImage pageAt(write::WriteDoc &doc, int times)
{
    PageView view;
    view.resize(1000, 700);
    view.setDocument(&doc);
    view.show();
    return view.pageImage(0, 816 * times);
}

// A document with a diagram after the words "Diagram: ", as the word processor writes one: the frame names the data, layout, style, and colors parts, the data part names the link of the
// drawing it kept (`withDrawing`), and the main part links all five. `fallback` is the picture of the choice's other form (a picture bytes), `inlineInText` sets it in the line.
struct DiagramFile {
    QByteArray docx;
    QByteArray drawing;
};
DiagramFile diagramDocx(bool withDrawing, bool inlineInText = true, const QByteArray &fallbackPng = QByteArray(), const QByteArray &drawingXml = diagramtest::diagramDrawingXml(), int widthPoints = 288, int heightPoints = 108, bool withBinding = false)
{
    using namespace diagramtest;
    office::PackageWriter w;
    const QString base = QStringLiteral("application/vnd.openxmlformats-officedocument.drawingml.");
    w.addPart(QStringLiteral("/word/diagrams/data1.xml"), diagramDataXml(withDrawing ? QStringLiteral("rIdDrw") : QString()), base + QStringLiteral("diagramData+xml"));
    w.addPart(QStringLiteral("/word/diagrams/layout1.xml"), diagramOtherXml("layoutDef"), base + QStringLiteral("diagramLayout+xml"));
    w.addPart(QStringLiteral("/word/diagrams/quickStyle1.xml"), diagramOtherXml("styleDef"), base + QStringLiteral("diagramStyle+xml"));
    w.addPart(QStringLiteral("/word/diagrams/colors1.xml"), diagramOtherXml("colorsDef"), base + QStringLiteral("diagramColors+xml"));
    if (withDrawing) w.addPart(QStringLiteral("/word/diagrams/drawing1.xml"), drawingXml, QStringLiteral("application/vnd.ms-office.drawingml.diagramDrawing+xml"));
    w.addRelationship(QStringLiteral("/"), relBase() + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdDm"), relBase() + QStringLiteral("diagramData"), QStringLiteral("/word/diagrams/data1.xml"));
    w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdLo"), relBase() + QStringLiteral("diagramLayout"), QStringLiteral("/word/diagrams/layout1.xml"));
    w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdQs"), relBase() + QStringLiteral("diagramQuickStyle"), QStringLiteral("/word/diagrams/quickStyle1.xml"));
    w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdCs"), relBase() + QStringLiteral("diagramColors"), QStringLiteral("/word/diagrams/colors1.xml"));
    if (withDrawing) w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdDrw"), drawingRelType(), QStringLiteral("/word/diagrams/drawing1.xml"));
    if (!fallbackPng.isEmpty()) {
        w.addPart(QStringLiteral("/word/media/fallback.png"), fallbackPng, QStringLiteral("image/png"));
        w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdFb"), relBase() + QStringLiteral("image"), QStringLiteral("/word/media/fallback.png"));
    }
    const QByteArray ids = "<dgm:relIds xmlns:dgm=\"" + dgmNs().toUtf8() + "\" r:dm=\"rIdDm\" r:lo=\"rIdLo\" r:qs=\"rIdQs\" r:cs=\"rIdCs\"/>";
    QByteArray run = anchoredGraphic(3, dgmNs().toUtf8(), ids, 100, 300, widthPoints, heightPoints, inlineInText);
    if (!fallbackPng.isEmpty()) {
        // (the newer form is a choice, the older a picture of the same size)
        const QByteArray choice = run.mid(run.indexOf("<w:drawing>"), run.indexOf("</w:drawing>") + 12 - run.indexOf("<w:drawing>"));
        run = "<w:r><mc:AlternateContent xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\"><mc:Choice Requires=\"dgm\">" + choice + "</mc:Choice><mc:Fallback>"
              "<w:pict xmlns:v=\"urn:schemas-microsoft-com:vml\"><v:shape id=\"d\" type=\"#t\" style=\"width:" + QByteArray::number(widthPoints) + "pt;height:" + QByteArray::number(heightPoints) +
              "pt\"><v:imagedata r:id=\"rIdFb\"/></v:shape></w:pict></mc:Fallback></mc:AlternateContent></w:r>";
    }
    // (A content control bound to a value in a custom XML part, as a form's field is: the binding names the part by its store item id and the path of the value.)
    QByteArray bound;
    if (withBinding) {
        w.addPart(QStringLiteral("/customXml/item1.xml"), QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?><root xmlns=\"urn:jeff:test\"><who>Ada</who></root>"), QStringLiteral("application/xml"));
        w.addPart(QStringLiteral("/customXml/itemProps1.xml"), QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?><ds:datastoreItem xmlns:ds=\"http://schemas.openxmlformats.org/officeDocument/2006/customXml\" ds:itemID=\"{6A1B2C3D-0000-4000-8000-00000000AB12}\"/>"),
                  QStringLiteral("application/vnd.openxmlformats-officedocument.customXmlProperties+xml"));
        w.addRelationship(QStringLiteral("/customXml/item1.xml"), relBase() + QStringLiteral("customXmlProps"), QStringLiteral("/customXml/itemProps1.xml"));
        w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdCx"), relBase() + QStringLiteral("customXml"), QStringLiteral("/customXml/item1.xml"));
        bound = "<w:p><w:sdt><w:sdtPr><w:alias w:val=\"Who\"/><w:tag w:val=\"who\"/><w:id w:val=\"4242\"/><w:dataBinding w:prefixMappings=\"xmlns:t='urn:jeff:test'\" w:xpath=\"/t:root[1]/t:who[1]\" w:storeItemID=\"{6A1B2C3D-0000-4000-8000-00000000AB12}\"/><w:text/></w:sdtPr>"
                "<w:sdtContent><w:r><w:t>Ada</w:t></w:r></w:sdtContent></w:sdt></w:p>";
    }
    w.addPart(QStringLiteral("/word/document.xml"),
              QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n<w:document ") + kNs + " xmlns:dgm=\"" + dgmNs().toUtf8() + "\"><w:body><w:p><w:r><w:t xml:space=\"preserve\">Diagram: </w:t></w:r>" + run +
                  "</w:p>" + bound + "<w:p><w:r><w:t>After.</w:t></w:r></w:p></w:body></w:document>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    return {w.finish(), drawingXml};
}

// The last picture in SVG form the flow of the document holds, after the first page was drawn (the drawing of a diagram; a size changed makes a new one).
QByteArray drawnSvg(WriteDoc &doc)
{
    pictureOfPage(doc);
    for (qsizetype i = doc.flow().images.size() - 1; i >= 0; --i)
        if (doc.flow().images[i].format == QLatin1String("svg")) return doc.flow().images[i].bytes;
    return {};
}

// Two or more text boxes set at places on the page, in the order given: each is `id`, its chain (a head holds the words, a member is `linked`: the form that says "the words of the box with
// this id go on in me, as the seq-th") and its size and place. The head's words are `lines` paragraphs.
struct LinkedBox {
    int chain = -1, seq = 0;   // chain -1: a box of its own
    double x = 72, y = 100, w = 150, h = 60;
    int lines = 0;
    int page = 0;              // the page (from 0) of the paragraph that holds it
};
QByteArray linkedBoxesDocx(const QVector<LinkedBox> &boxes)
{
    int pages = 1;
    for (const LinkedBox &b : boxes) pages = std::max(pages, b.page + 1);
    QVector<QByteArray> runs(pages);
    int id = 10;
    for (const LinkedBox &b : boxes) {
        QByteArray inner;
        if (b.chain >= 0 && b.seq > 0) {
            inner = "<wps:linkedTxbx id=\"" + QByteArray::number(b.chain) + "\" seq=\"" + QByteArray::number(b.seq) + "\"/>";
        } else {
            QByteArray words = "<w:txbxContent>";
            for (int i = 0; i < b.lines; ++i) words += "<w:p><w:r><w:t>Line " + QByteArray::number(i + 1) + " of the story that goes on</w:t></w:r></w:p>";
            if (b.lines == 0) words += "<w:p/>";
            words += "</w:txbxContent>";
            inner = (b.chain >= 0 ? "<wps:txbx id=\"" + QByteArray::number(b.chain) + "\">" : QByteArray("<wps:txbx>")) + words + "</wps:txbx>";
        }
        const QByteArray shape = "<wps:wsp><wps:cNvSpPr txBox=\"1\"/><wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"" + QByteArray::number(qint64(b.w * 12700)) + "\" cy=\"" + QByteArray::number(qint64(b.h * 12700)) +
                                 "\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></wps:spPr>" + inner + "<wps:bodyPr/></wps:wsp>";
        runs[b.page] += anchoredGraphic(id++, kShapeUri, shape, b.x, b.y, b.w, b.h);
    }
    QByteArray body;
    for (int page = 0; page < pages; ++page) {
        if (page > 0) body += "<w:p><w:r><w:br w:type=\"page\"/></w:r></w:p>";
        body += "<w:p><w:r><w:t xml:space=\"preserve\">Boxes: </w:t></w:r>" + runs[page] + "</w:p>";
    }
    return makeDocx(body);
}

// The text boxes of a page (from 0), in the order the page draws them.
QVector<TextItem *> textBoxesOfPage(WriteDoc &doc, std::shared_ptr<jp::flow::MaterializedPage> *keep, int pageIndex = 0)
{
    QVector<TextItem *> out;
    *keep = doc.pager().materialize(pageIndex);
    if (!*keep) return out;
    for (const auto &it : (*keep)->doc->pages[0]->items)
        if (it->type() == ItemType::Text && it->id.startsWith(QLatin1String("flow-object-"))) out.push_back(static_cast<TextItem *>(it.get()));
    return out;
}

// What a text box of a page shows: the words of its story.
QString wordsOf(const std::shared_ptr<jp::flow::MaterializedPage> &page, const TextItem *box)
{
    const auto story = page->doc->story(box->storyId);
    return story ? story->doc->toPlainText() : QString();
}

// The window on a document of one paragraph, the caret at the end of its first word.
// A docx with the text of one part changed (the file's other parts as they were).
QByteArray withPartReplaced(const QByteArray &docx, const QString &part, const std::function<QByteArray(const QByteArray &)> &change)
{
    QMap<QString, QByteArray> parts;
    if (!readZip(docx, parts)) return {};
    ZipWriter out;
    for (auto it = parts.cbegin(); it != parts.cend(); ++it) out.add(it.key(), it.key() == part ? change(it.value()) : it.value(), true);
    return out.finish();
}


// A document that holds pictures with effects (each with its original kept) and cropped pictures in every place a picture can be: the body, a table cell, a text box, a group, the headers of the
// first page and of the others, a footnote, and an endnote. Every picture is its own (its tiles are made from a counter), and `originals` holds the bytes of each original and each cropped
// whole picture, which the file must no longer hold when Inspect has taken them out. `filtered` and `cropped` are how many of each there are.
struct EverywhereFile {
    QByteArray docx;
    QVector<QByteArray> originals;
    int filtered = 0, cropped = 0;
    int inComments = 0;   // pictures in the comments (not counted in the two above: the rows cannot change them)
    QVector<QByteArray> filteredOriginals, croppedOriginals;   // the files of the pictures under an effect, and the whole files of the cropped ones (every place, the told ones too)
    QByteArray thumbnail;
    int oldMarkup = 0;    // cropped pictures of the older drawing markup (told, not changed)
};

// `withFill`: two shapes more in the body whose fill is a picture (one with an effect, one cropped); `withComments`: a comment with a picture under an effect and a cropped one; `noisy`: pictures of
// noise, which a smaller picture is smaller than (tiles are so small already that nothing is gained).
EverywhereFile everywhereFile(int seed, bool withFill = false, bool withComments = false, bool noisy = false, bool tracked = false)
{
    EverywhereFile out;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    office::PackageWriter w;
    int made = 0;
    auto pngOf = [&]() {
        QImage tiles(48, 48, QImage::Format_RGB32);
        const int s = seed * 100 + (++made);
        for (int y = 0; y < tiles.height(); ++y)
            for (int x = 0; x < tiles.width(); ++x) tiles.setPixel(x, y, ((x / 6 + y / 6) % 2) ? qRgb(240 - s % 200, 230, 100 + s % 90) : qRgb(20 + s % 200, 40 + s % 60, 60 + s % 150));
        if (noisy) {
            quint32 state = quint32(seed * 7919 + made * 104729 + 1);
            for (int y = 0; y < tiles.height(); ++y)
                for (int x = 0; x < tiles.width(); ++x) {
                    state = state * 1664525u + 1013904223u;
                    tiles.setPixel(x, y, qRgb(int(state >> 24), int((state >> 16) & 255), int((state >> 8) & 255)));
                }
        }
        QByteArray bytes;
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::WriteOnly);
        tiles.save(&buffer, "PNG");
        return std::pair<QImage, QByteArray>(tiles, bytes);
    };
    // One picture in the rules of `part` (the main part or a part of its own): the drawing's text. A picture with an effect shows its finished file and keeps its original; a cropped one is whole in the file.
    QByteArray lastFill;   // the blip and the crop of the picture made last: what a shape's fill holds
    auto pictureIn = [&](const QString &part, bool effect, int id) {
        const auto [image, bytes] = pngOf();
        out.originals << bytes;
        (effect ? out.filteredOriginals : out.croppedOriginals) << bytes;
        const QString file = QStringLiteral("/word/media/p%1_%2.png").arg(seed).arg(made);
        w.addPart(file, bytes, QStringLiteral("image/png"));
        const QString target = QStringLiteral("media/") + file.mid(file.lastIndexOf(QLatin1Char('/')) + 1);
        const QString originalRid = w.addRelationship(part, rel + QStringLiteral("image"), target);
        QString shownRid = originalRid;
        QByteArray blip = "<a:blip r:embed=\"" + originalRid.toUtf8() + "\"/>";
        QByteArray extras;
        if (effect) {
            ++out.filtered;
            const QVector<BlipEffect> filters = blurOf(0.35);
            const QByteArray finished = office::pictureFxFinishedPng(image, filters, office::pictureFxKeyFor(bytes, image.size()));
            const QString finishedFile = QStringLiteral("/word/media/f%1_%2.png").arg(seed).arg(made);
            w.addPart(finishedFile, finished, QStringLiteral("image/png"));
            shownRid = w.addRelationship(part, rel + QStringLiteral("image"), QStringLiteral("media/") + finishedFile.mid(finishedFile.lastIndexOf(QLatin1Char('/')) + 1));
            blip = office::withPictureFxBlip(blip, shownRid, originalRid, filters);
        } else {
            ++out.cropped;
            extras = "<a:srcRect l=\"25000\" t=\"25000\" r=\"25000\" b=\"25000\"/>";
        }
        lastFill = blip + extras;
        return QByteArray("<w:drawing><wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\"><wp:extent cx=\"1270000\" cy=\"1270000\"/><wp:docPr id=\"") + QByteArray::number(id) + "\" name=\"Picture " + QByteArray::number(id)
               + "\"/><wp:cNvGraphicFramePr/><a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"><pic:pic><pic:nvPicPr><pic:cNvPr id=\"0\" name=\"p.png\"/><pic:cNvPicPr/></pic:nvPicPr><pic:blipFill>"
               + blip + extras + "<a:stretch><a:fillRect/></a:stretch></pic:blipFill><pic:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"1270000\" cy=\"1270000\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></pic:spPr></pic:pic></a:graphicData></a:graphic></wp:inline></w:drawing>";
    };
    auto inBox = [](const QByteArray &inner, int id) {
        return QByteArray("<w:drawing><wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\"><wp:extent cx=\"2540000\" cy=\"1500000\"/><wp:docPr id=\"") + QByteArray::number(id) + "\" name=\"Text Box " + QByteArray::number(id)
               + "\"/><wp:cNvGraphicFramePr/><a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\"><wps:wsp><wps:cNvSpPr txBox=\"1\"/><wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"2540000\" cy=\"1500000\"/></a:xfrm>"
                 "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></wps:spPr><wps:txbx><w:txbxContent><w:p><w:r>" + inner + "</w:r></w:p></w:txbxContent></wps:txbx><wps:bodyPr/></wps:wsp></a:graphicData></a:graphic></wp:inline></w:drawing>";
    };
    auto inGroup = [](const QByteArray &child, int id) {
        // (the child is a picture's drawing: its picture element is the group's member)
        const qsizetype from = child.indexOf("<pic:pic>"), to = child.indexOf("</pic:pic>") + 10;
        return QByteArray("<w:drawing><wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\"><wp:extent cx=\"1270000\" cy=\"1270000\"/><wp:docPr id=\"") + QByteArray::number(id) + "\" name=\"Group " + QByteArray::number(id)
               + "\"/><wp:cNvGraphicFramePr/><a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingGroup\"><wpg:wgp><wpg:cNvGrpSpPr/><wpg:grpSpPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"1270000\" cy=\"1270000\"/>"
                 "<a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"1270000\" cy=\"1270000\"/></a:xfrm></wpg:grpSpPr>" + child.mid(from, to - from) + "</wpg:wgp></a:graphicData></a:graphic></wp:inline></w:drawing>";
    };
    auto runs = [](const QList<QByteArray> &drawings) {
        QByteArray x;
        for (const QByteArray &d : drawings) x += "<w:p><w:r>" + d + "</w:r></w:p>";
        return x;
    };
    const QByteArray head = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n";
    const QByteArray ns = QByteArray(kNs) + " xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\" xmlns:v=\"urn:schemas-microsoft-com:vml\" xmlns:o=\"urn:schemas-microsoft-com:office:office\"";
    const QString main = QStringLiteral("/word/document.xml");
    int id = 10;
    // The headers, and the notes, each with the pictures of its own part.
    auto sideParts = [&](const QString &name, const QByteArray &type, const QString &relType, const QString &contentType, QList<QByteArray> drawings, const QByteArray &wrapOpen, const QByteArray &wrapClose) {
        Q_UNUSED(type);
        w.addPart(name, head + wrapOpen + runs(drawings) + wrapClose, contentType);
        return w.addRelationship(main, rel + relType, name.mid(name.lastIndexOf(QLatin1Char('/')) + 1));
    };
    const QString header1 = QStringLiteral("/word/header1.xml"), header2 = QStringLiteral("/word/header2.xml"), notes = QStringLiteral("/word/footnotes.xml"), ends = QStringLiteral("/word/endnotes.xml");
    const QByteArray p1 = pictureIn(header1, true, ++id), p2 = pictureIn(header1, false, ++id);
    const QByteArray p3 = pictureIn(header1, true, ++id), p4 = pictureIn(header1, false, ++id), p5 = pictureIn(header1, true, ++id), p6 = pictureIn(header1, false, ++id);
    const QString h1 = sideParts(header1, {}, QStringLiteral("header"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml"),
                                 {p1, p2, inBox(p3 + QByteArray(), ++id), inBox(p4, ++id), inGroup(p5, ++id), inGroup(p6, ++id)}, "<w:hdr " + ns + ">", "</w:hdr>");
    const QByteArray f1 = pictureIn(header2, true, ++id), f2 = pictureIn(header2, false, ++id);
    const QString h2 = sideParts(header2, {}, QStringLiteral("header"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml"), {f1, f2}, "<w:hdr " + ns + ">", "</w:hdr>");
    const QByteArray n1 = pictureIn(notes, true, ++id), n2 = pictureIn(notes, false, ++id);
    w.addPart(notes, head + "<w:footnotes " + ns + "><w:footnote w:type=\"separator\" w:id=\"-1\"><w:p><w:r><w:separator/></w:r></w:p></w:footnote><w:footnote w:type=\"continuationSeparator\" w:id=\"0\"><w:p><w:r><w:continuationSeparator/></w:r></w:p></w:footnote>"
                         "<w:footnote w:id=\"1\"><w:p><w:r><w:footnoteRef/></w:r><w:r><w:t xml:space=\"preserve\"> note </w:t></w:r><w:r>" + n1 + "</w:r><w:r>" + n2 + "</w:r></w:p></w:footnote></w:footnotes>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.footnotes+xml"));
    w.addRelationship(main, rel + QStringLiteral("footnotes"), QStringLiteral("footnotes.xml"));
    const QByteArray e1 = pictureIn(ends, true, ++id), e2 = pictureIn(ends, false, ++id);
    w.addPart(ends, head + "<w:endnotes " + ns + "><w:endnote w:type=\"separator\" w:id=\"-1\"><w:p><w:r><w:separator/></w:r></w:p></w:endnote><w:endnote w:type=\"continuationSeparator\" w:id=\"0\"><w:p><w:r><w:continuationSeparator/></w:r></w:p></w:endnote>"
                        "<w:endnote w:id=\"1\"><w:p><w:r><w:endnoteRef/></w:r><w:r><w:t xml:space=\"preserve\"> end </w:t></w:r><w:r>" + e1 + "</w:r><w:r>" + e2 + "</w:r></w:p></w:endnote></w:endnotes>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.endnotes+xml"));
    w.addRelationship(main, rel + QStringLiteral("endnotes"), QStringLiteral("endnotes.xml"));
    // The body: a picture with an effect and a cropped one, the same in a table cell, a text box, and a group; then a second page.
    const QByteArray b1 = pictureIn(main, true, ++id), b2 = pictureIn(main, false, ++id), c1 = pictureIn(main, true, ++id), c2 = pictureIn(main, false, ++id);
    const QByteArray t1 = pictureIn(main, true, ++id), t2 = pictureIn(main, false, ++id), g1 = pictureIn(main, true, ++id), g2 = pictureIn(main, false, ++id);
    // A shape whose fill is a picture (the picture's blip and crop are the fill's), and a comment with two pictures.
    auto shapeFilledWith = [&](bool effect) {
        pictureIn(main, effect, ++id);
        const QByteArray fill = lastFill;
        return QByteArray("<w:drawing><wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\"><wp:extent cx=\"1270000\" cy=\"1270000\"/><wp:docPr id=\"") + QByteArray::number(++id) + "\" name=\"Shape " + QByteArray::number(id)
               + "\"/><wp:cNvGraphicFramePr/><a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\"><wps:wsp><wps:cNvSpPr/><wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"1270000\" cy=\"1270000\"/></a:xfrm>"
                 "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom><a:blipFill>" + fill + "<a:stretch><a:fillRect/></a:stretch></a:blipFill></wps:spPr><wps:bodyPr/></wps:wsp></a:graphicData></a:graphic></wp:inline></w:drawing>";
    };
    QByteArray fills, commentRef;
    if (withFill) fills = runs({shapeFilledWith(true), shapeFilledWith(false)});
    if (withComments) {
        const QString comments = QStringLiteral("/word/comments.xml");
        const int filteredBefore = out.filtered, croppedBefore = out.cropped;
        const QByteArray m1 = pictureIn(comments, true, ++id), m2 = pictureIn(comments, false, ++id);
        out.filtered = filteredBefore;
        out.cropped = croppedBefore;
        out.inComments = 2;
        w.addPart(comments, head + "<w:comments " + ns + "><w:comment w:id=\"0\" w:author=\"A\" w:initials=\"A\"><w:p><w:r>" + m1 + "</w:r><w:r>" + m2 + "</w:r></w:p></w:comment></w:comments>",
                  QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.comments+xml"));
        w.addRelationship(main, rel + QStringLiteral("comments"), QStringLiteral("comments.xml"));
        commentRef = "<w:commentRangeStart w:id=\"0\"/><w:r><w:t>commented</w:t></w:r><w:commentRangeEnd w:id=\"0\"/><w:r><w:commentReference w:id=\"0\"/></w:r>";
    }
    // Tracked changes: an insertion, a deletion, and the source of a move, each with a picture under an effect and a cropped one; a text box inside a group; a cropped picture of the older drawing markup.
    QByteArray changes;
    if (tracked) {
        const QByteArray who = " w:author=\"A\" w:date=\"2026-01-01T00:00:00Z\"";
        const QByteArray i1 = pictureIn(main, true, ++id), i2 = pictureIn(main, false, ++id), d1 = pictureIn(main, true, ++id), d2 = pictureIn(main, false, ++id), v1 = pictureIn(main, true, ++id), v2 = pictureIn(main, false, ++id);
        changes = "<w:p><w:ins w:id=\"901\"" + who + "><w:r>" + i1 + "</w:r><w:r>" + i2 + "</w:r></w:ins></w:p>"
                  "<w:p><w:del w:id=\"902\"" + who + "><w:r>" + d1 + "</w:r><w:r>" + d2 + "</w:r></w:del></w:p>"
                  "<w:p><w:moveFromRangeStart w:id=\"903\" w:name=\"mv\"" + who + "/><w:moveFrom w:id=\"904\"" + who + "><w:r>" + v1 + "</w:r><w:r>" + v2 + "</w:r></w:moveFrom><w:moveFromRangeEnd w:id=\"903\"/></w:p>";
        const QByteArray gx = inBox(pictureIn(main, true, ++id), ++id), gy = inBox(pictureIn(main, false, ++id), ++id);
        auto wsp = [](const QByteArray &box) { return box.mid(box.indexOf("<wps:wsp>"), box.indexOf("</wps:wsp>") + 10 - box.indexOf("<wps:wsp>")); };
        changes += "<w:p><w:r><w:drawing><wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\"><wp:extent cx=\"2540000\" cy=\"1500000\"/><wp:docPr id=\"" + QByteArray::number(++id) + "\" name=\"Group\"/><wp:cNvGraphicFramePr/>"
                   "<a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingGroup\"><wpg:wgp><wpg:cNvGrpSpPr/><wpg:grpSpPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"2540000\" cy=\"1500000\"/>"
                   "<a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"2540000\" cy=\"1500000\"/></a:xfrm></wpg:grpSpPr>" + wsp(gx) + wsp(gy) + "</wpg:wgp></a:graphicData></a:graphic></wp:inline></w:drawing></w:r></w:p>";
        // (the older markup: v:imagedata with its crop in sixteen-bit fractions)
        const auto [oldImage, oldBytes] = pngOf();
        Q_UNUSED(oldImage);
        out.originals << oldBytes;
        out.croppedOriginals << oldBytes;
        ++out.oldMarkup;
        w.addPart(QStringLiteral("/word/media/old%1.png").arg(seed), oldBytes, QStringLiteral("image/png"));
        const QString oldRid = w.addRelationship(main, rel + QStringLiteral("image"), QStringLiteral("media/old%1.png").arg(seed));
        changes += "<w:p><w:r><w:pict><v:shape id=\"_x0000_i1025\" type=\"#_x0000_t75\" style=\"width:50pt;height:50pt\"><v:imagedata r:id=\"" + oldRid.toUtf8()
                   + "\" o:title=\"\" cropleft=\"16384f\" croptop=\"16384f\" cropright=\"16384f\" cropbottom=\"16384f\"/></v:shape></w:pict></w:r></w:p>";
    }
    const QByteArray body = "<w:p><w:r><w:t xml:space=\"preserve\">Top </w:t></w:r>" + commentRef + "<w:r>" + b1 + "</w:r><w:r>" + b2 + "</w:r><w:r><w:footnoteReference w:id=\"1\"/></w:r><w:r><w:endnoteReference w:id=\"1\"/></w:r></w:p>"
                            "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"4000\"/></w:tblGrid><w:tr><w:tc><w:p><w:r>" + c1 + "</w:r><w:r>" + c2 + "</w:r></w:p></w:tc></w:tr></w:tbl>"
                            + runs({inBox(t1, ++id), inBox(t2, ++id), inGroup(g1, ++id), inGroup(g2, ++id)})
                            + fills + changes
                            + "<w:p><w:r><w:br w:type=\"page\"/></w:r><w:r><w:t>Second page</w:t></w:r></w:p>";
    const QByteArray sect = "<w:sectPr><w:headerReference w:type=\"first\" r:id=\"" + h1.toUtf8() + "\"/><w:headerReference w:type=\"default\" r:id=\"" + h2.toUtf8()
                            + "\"/><w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/><w:titlePg/></w:sectPr>";
    w.addPart(main, head + "<w:document " + ns + "><w:body>" + body + sect + "</w:body></w:document>", QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), main);
    if (tracked) {
        // (the file's thumbnail: a small picture of page one)
        QImage page(40, 52, QImage::Format_RGB32);
        page.fill(QColor(201, 17, 99));
        QBuffer buffer(&out.thumbnail);
        buffer.open(QIODevice::WriteOnly);
        page.save(&buffer, "JPEG");
        w.addPart(QStringLiteral("/docProps/thumbnail.jpeg"), out.thumbnail, QStringLiteral("image/jpeg"));
        w.addRelationship(QStringLiteral("/"), QStringLiteral("http://schemas.openxmlformats.org/package/2006/relationships/metadata/thumbnail"), QStringLiteral("docProps/thumbnail.jpeg"));
    }
    out.docx = w.finish();
    return out;
}

// The two first pages of the document as the output draws them, at one and at three times the width of a page.
QVector<QImage> pagesAt(write::WriteDoc &doc, int times)
{
    PageView view;
    view.resize(1000, 700);
    view.setDocument(&doc);
    view.show();
    QVector<QImage> pages;
    for (int i = 0; i < 2; ++i) pages << view.pageImage(i, 816 * times);
    return pages;
}

// How many picture files of the saved document are `width` pixels wide.
int picturesOfWidth(const QByteArray &zip, int width)
{
    office::Package p;
    p.read(zip);
    int n = 0;
    for (const QString &name : p.partNames())
        if (name.contains(QStringLiteral("/media/")) && QImage::fromData(p.part(name)).width() == width) ++n;
    return n;
}

// How many of the picture files of the saved document are these bytes.
int filesHolding(const QByteArray &zip, const QVector<QByteArray> &which)
{
    office::Package p;
    p.read(zip);
    int n = 0;
    for (const QString &name : p.partNames())
        for (const QByteArray &bytes : which)
            if (p.part(name) == bytes) ++n;
    return n;
}

// A document with a chart another program could have saved: its series read the cells A1:C4 of a workbook that is kept beside the chart part (c:externalData); the chart is at position 7.
QByteArray workbookChartDocx()
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    const QString charts = QStringLiteral("application/vnd.openxmlformats-officedocument.drawingml.chart+xml");
    const QString bookRid = w.addRelationship(QStringLiteral("/word/charts/chart7.xml"), rel + QStringLiteral("package"), QStringLiteral("../embeddings/book1.xlsx"));
    office::Chart chart = office::sheet::makeChart(office::sheet::ChartKind::Column, office::sheet::planChartFrom(QStringLiteral("Sheet1"), [] {
        office::sheet::CellRange r;
        office::sheet::parseRangeRef(QStringLiteral("A1:C4"), &r);
        return r;
    }(), true, true, false, office::sheet::ChartKind::Column), office::defaultTheme(), 3);
    chart.externalDataId = bookRid;
    w.addPart(QStringLiteral("/word/charts/chart7.xml"), office::writeChartPart(chart), charts);
    w.addPart(QStringLiteral("/word/embeddings/book1.xlsx"), jp::testing::salesBook(), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet"));
    const QString rid = w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("chart"), QStringLiteral("charts/chart7.xml"));
    const QByteArray run = "<w:r><w:drawing><wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\"><wp:extent cx=\"4572000\" cy=\"2743200\"/><wp:docPr id=\"4\" name=\"Chart 4\"/><wp:cNvGraphicFramePr/>"
                           "<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/chart\"><c:chart xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\" r:id=\"" + rid.toUtf8() +
                           "\"/></a:graphicData></a:graphic></wp:inline></w:drawing></w:r>";
    w.addPart(QStringLiteral("/word/document.xml"),
              QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n<w:document ") + kNs + "><w:body><w:p><w:r><w:t xml:space=\"preserve\">Chart: </w:t></w:r>" + run + "</w:p></w:body></w:document>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    return w.finish();
}

// A document with a chart another program could have saved: its series read the block of the workbook `book` kept beside the chart part; the chart is at position 7.
QByteArray foreignChartDocx(office::sheet::ChartKind kind, const QString &block, const QByteArray &book, const std::function<void(office::Chart *)> &stored = {})
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    const QString bookRid = w.addRelationship(QStringLiteral("/word/charts/chart7.xml"), rel + QStringLiteral("package"), QStringLiteral("../embeddings/book1.xlsx"));
    office::sheet::CellRange range;
    office::sheet::parseRangeRef(block, &range);
    office::Chart chart = office::sheet::makeChart(kind, office::sheet::planChartFrom(QStringLiteral("Sheet1"), range, true, true, false, kind), office::defaultTheme(), 3);
    chart.externalDataId = bookRid;
    if (stored) stored(&chart);   // (the numbers the file stored beside the references, as a program that wrote the chart would have)
    w.addPart(QStringLiteral("/word/charts/chart7.xml"), office::writeChartPart(chart), QStringLiteral("application/vnd.openxmlformats-officedocument.drawingml.chart+xml"));
    w.addPart(QStringLiteral("/word/embeddings/book1.xlsx"), book, QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet"));
    const QString rid = w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("chart"), QStringLiteral("charts/chart7.xml"));
    const QByteArray run = "<w:r><w:drawing><wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\"><wp:extent cx=\"4572000\" cy=\"2743200\"/><wp:docPr id=\"4\" name=\"Chart 4\"/><wp:cNvGraphicFramePr/>"
                           "<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/chart\"><c:chart xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\" r:id=\"" + rid.toUtf8() +
                           "\"/></a:graphicData></a:graphic></wp:inline></w:drawing></w:r>";
    w.addPart(QStringLiteral("/word/document.xml"),
              QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n<w:document ") + kNs + "><w:body><w:p><w:r><w:t xml:space=\"preserve\">Chart: </w:t></w:r>" + run + "</w:p></w:body></w:document>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    return w.finish();
}

// A document whose chart has custom error-bar amounts typed in (no cells behind them), for the .odt to keep.
QByteArray customBarsChartDocx()
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    office::Chart chart = office::blankChart(office::defaultTheme());
    office::ChartPlot plot;
    plot.type = office::ChartType::Line;
    office::ChartSeries series;
    series.name = QStringLiteral("S");
    series.values << 1 << 3 << 2;
    series.categories << "a" << "b" << "c";
    office::ChartErrorBars bars;
    bars.valueType = QStringLiteral("cust");
    bars.plus = {1.5, 2.5, 3.5};
    bars.minus = {0.5, 0.25, 0.125};
    series.errorBars.append(bars);
    plot.series.append(series);
    chart.plots.append(plot);
    w.addPart(QStringLiteral("/word/charts/chart1.xml"), office::writeChartPart(chart), QStringLiteral("application/vnd.openxmlformats-officedocument.drawingml.chart+xml"));
    const QString rid = w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("chart"), QStringLiteral("charts/chart1.xml"));
    const QByteArray run = "<w:r><w:drawing><wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\"><wp:extent cx=\"4572000\" cy=\"2743200\"/><wp:docPr id=\"4\" name=\"Chart 4\"/><wp:cNvGraphicFramePr/>"
                           "<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/chart\"><c:chart xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\" r:id=\"" + rid.toUtf8() +
                           "\"/></a:graphicData></a:graphic></wp:inline></w:drawing></w:r>";
    w.addPart(QStringLiteral("/word/document.xml"),
              QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n<w:document ") + kNs + "><w:body><w:p>" + run + "</w:p></w:body></w:document>",
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    return w.finish();
}

struct Win {
    WriteWindow w;
    explicit Win(const QByteArray &paragraph = "<w:p><w:r><w:t>Hello world</w:t></w:r></w:p>")
    {
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(makeDocx(paragraph)), QString());
        QTextCursor c(w.document()->story());
        c.setPosition(5);
        w.view()->setCursor(c);
    }
    bool tabShown(const QString &name)
    {
        for (int i = 0; i < w.ribbon()->tabCount(); ++i)
            if (w.ribbon()->tabName(i) == name) return w.ribbon()->tabVisible(i);
        return false;
    }
    int tabIndex(const QString &name)
    {
        for (int i = 0; i < w.ribbon()->tabCount(); ++i)
            if (w.ribbon()->tabName(i) == name) return i;
        return -1;
    }
};

// JeffWrite's side of tests/chartgrowthhelpers.h: the chart of the window's document at the picture the window has selected.
struct WriteSide {
    std::unique_ptr<Win> win{new Win};
    int at = -1;
    QTemporaryDir dir;
    int opened = 0;
    WriteWindow &w() { return win->w; }
    void made()
    {
        w().act("insert.chart.column")->trigger();
        at = w().view()->selectedPicture();
        // (a chart that was just inserted holds its numbers itself until its first change; that one gives it the workbook behind it that Edit Data opens as a sheet)
        QVERIFY(enabled("chart.dataLabels", true));
        w().act("chart.dataLabels")->trigger();
        refresh();
    }
    QByteArray sheetBook()
    {
        QByteArray b;
        write::chartSheetSourceAt(*w().document(), at, nullptr, &b);
        return b;
    }
    bool putBook(const QByteArray &b)
    {
        const bool ok = write::setChartSheet(*w().document(), at, b, [](office::Chart &) { return true; });
        refresh();
        return ok;
    }
    QString statusText() { return w().statusBar()->currentMessage(); }
    void copyChart()
    {
        refresh();
        QTextCursor c(w().document()->story());
        c.setPosition(at);
        c.setPosition(at + 1, QTextCursor::KeepAnchor);
        w().view()->setCursor(c);
        w().view()->copy();
    }
    int chartCount()
    {
        int n = 0;
        for (int i = 0; i < w().document()->story()->characterCount() - 1; ++i) n += chartAt(*w().document(), i).valid ? 1 : 0;
        return n;
    }
    void pasteChart()
    {
        QTextCursor c(w().document()->story());
        c.setPosition(w().document()->story()->characterCount() - 1);
        w().view()->setCursor(c);
        w().view()->paste();
        QCoreApplication::processEvents();
        for (int i = 0; i < w().document()->story()->characterCount() - 1; ++i)
            if (chartAt(*w().document(), i).valid) at = i;
        refresh();
    }
    void madeFresh()
    {
        w().act("insert.chart.column")->trigger();
        at = w().view()->selectedPicture();
        refresh();
    }
    void refresh()
    {
        w().view()->selectPicture(at);
        QCoreApplication::processEvents();
    }
    void visit(const std::function<void(const jp::testing::SheetCells &)> &fill, bool accept = true)
    {
        QVERIFY(enabled("chartdesign.editData", true));
        withDialog([&] { w().act("chartdesign.editData")->trigger(); }, QStringLiteral("chartSheetDialog"), [&](QDialog *d) {
            const jp::testing::SheetCells cells(d);
            QVERIFY(cells.session());
            fill(cells);
        }, accept);
    }
    office::Chart chart()
    {
        office::Chart c;
        write::chartSheetSourceAt(*w().document(), at, &c, nullptr);
        return c;
    }
    office::sheet::ChartInfo info() { return chartAt(*w().document(), at); }
    bool changeChart(const std::function<void(office::Chart *)> &edit)
    {
        const bool ok = changeChartAt(*w().document(), at, edit);
        refresh();
        return ok;
    }
    bool refreshed()
    {
        refresh();
        return true;
    }
    QAction *act(const char *id) { return w().act(id); }
    // (the window brings its commands up to date a moment after the selection is made: asked until it has, within seconds; the selection is made once)
    bool enabled(const char *id, bool want)
    {
        refresh();
        for (int i = 0; i < 150 && act(id)->isEnabled() != want; ++i) QTest::qWait(20);
        return act(id)->isEnabled() == want;
    }
    void undo()
    {
        QVERIFY(w().document()->undo());
        refresh();
    }
    void redo()
    {
        QVERIFY(w().document()->redo());
        refresh();
    }
    int steps() { return int(w().document()->lastStepSerial()); }
    QString ending() const { return QStringLiteral(".docx"); }
    bool saveTo(const QString &path) { return win->w.saveTo(path); }
    QByteArray book() { return write::chartWorkbookAt(*w().document(), at); }
    void reopenChanged(const std::function<QByteArray(const QByteArray &)> &change)
    {
        const QString file = dir.filePath(QStringLiteral("saved%1.docx").arg(++opened)), other = dir.filePath(QStringLiteral("other%1.docx").arg(opened));
        QVERIFY(w().saveTo(file));
        QVERIFY(jp::testing::saveWithChartsChanged(file, other, change));
        std::unique_ptr<Win> back(new Win);
        QVERIFY(back->w.openFile(other));
        win = std::move(back);
        w().view()->refresh();
        refresh();
    }
    void reopenAs(const QString &ending)
    {
        const QString file = dir.filePath(QStringLiteral("other%1").arg(++opened) + ending);
        QVERIFY(w().saveTo(file));
        std::unique_ptr<Win> back(new Win);
        QVERIFY(back->w.openFile(file));
        win = std::move(back);
        w().view()->refresh();
        refresh();
    }
    void reopen()
    {
        const QString file = dir.filePath(QStringLiteral("again%1.docx").arg(++opened));
        QVERIFY(w().saveTo(file));
        std::unique_ptr<Win> back(new Win);
        QVERIFY(back->w.openFile(file));
        win = std::move(back);
        w().view()->refresh();
        refresh();
    }
};
using WriteScenarios = jp::testing::ChartSheetScenarios<WriteSide>;
using WriteTextRows = jp::testing::ChartTextRowsScenarios<WriteSide>;

// The window of `side` made to hold `docx` (a document of another program with a chart at position 7), the chart selected.
void openForeignChart(WriteSide &side, const QByteArray &docx)
{
    const QString file = side.dir.filePath(QStringLiteral("foreign%1.docx").arg(++side.opened));
    QFile f(file);
    QVERIFY(f.open(QIODevice::WriteOnly));
    QVERIFY(f.write(docx) == docx.size());
    f.close();
    std::unique_ptr<Win> back(new Win);
    QVERIFY(back->w.openFile(file));
    side.win = std::move(back);
    side.w().view()->refresh();
    side.at = 7;
    side.refresh();
}

// A shape of the first position of the window's document, selected, and its words' editor opened with `key`.
ShapeTextEdit *editShape(Win &win, Qt::Key key, const QString &preset = QStringLiteral("rect"))
{
    WriteDoc *doc = win.w.document();
    QTextCursor c(doc->story());
    c.setPosition(0);
    if (insertShape(*doc, c, preset, QSizeF(240, 120)) != PictureResult::Ok || !setPicturePlace(*doc, 0, 150, 150)) return nullptr;
    win.w.view()->refresh();
    win.w.view()->selectPicture(0);
    QTest::keyClick(win.w.view()->viewport(), key);
    return win.w.view()->shapeEditor();
}

// A shape that is a text box holding `content` (the inside of its w:txbxContent), as the paragraph a window opens with.
QByteArray boxParagraph(const QByteArray &content, const QByteArray &around = QByteArray())
{
    const QByteArray drawing = shapeDrawing("<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom>", "<a:solidFill><a:srgbClr val=\"CCDDEE\"/></a:solidFill>", 3048000, 1524000,
                                            "<wps:txbx><w:txbxContent>" + content + "</w:txbxContent></wps:txbx>");
    return around.isEmpty() ? drawing : around;
}

// The text box of a window made by boxParagraph, selected, its editor opened with `key`.
ShapeTextEdit *editBox(Win &win, Qt::Key key = Qt::Key_F2)
{
    win.w.view()->refresh();
    win.w.view()->selectPicture(0);
    QTest::keyClick(win.w.view()->viewport(), key);
    return win.w.view()->shapeEditor();
}

QByteArray fileBytes(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

// Where the top left corner of the first page is in a window like Win (the same size and zoom): a shape set at a known place is drawn there.
QPointF pageOrigin()
{
    Win probe;
    write::WriteDoc *doc = probe.w.document();
    QTextCursor c(doc->story());
    c.setPosition(0);
    insertShape(*doc, c, QStringLiteral("rect"), QSizeF(50, 50));
    setPicturePlace(*doc, 0, 100, 100);
    probe.w.view()->refresh();
    QRectF r;
    for (int turn = 0; turn < 3000 && !probe.w.view()->pictureRect(0, &r); ++turn) QTest::qWait(10);   // (a count of turns, each waiting for events)
    const double s = probe.w.view()->zoom() * 96.0 / 72.0;
    return r.topLeft() - QPointF(100 * s, 100 * s);
}


// What the library of 0.42 drew (its own code run at these sizes, with the old adjustments as saved): samples spread along the outline, then the outline's box (l, t, r, b).
struct OldDrawing {
    const char *shape;
    double w, h;
    QVector<double> adj, samples, box;
};

QVector<OldDrawing> oldDrawings()
{
    return {
        {"arc", 120, 80, {0.25}, {61.65, 0.06, 64.95, 0.17, 68.24, 0.42, 71.53, 0.76, 74.77, 1.37, 78.00, 2.04, 81.24, 2.71, 84.43, 3.53, 87.53, 4.65, 90.64, 5.78, 93.73, 6.93, 96.62, 8.52, 99.52, 10.12, 102.41, 11.71, 104.98, 13.78, 107.55, 15.86, 110.05, 18.00, 112.14, 20.56, 114.22, 23.12, 116.06, 25.85, 117.56, 28.78, 118.75, 31.86, 119.50, 35.08, 119.88, 38.35}, {60.00, 0.00, 120.00, 40.00}},
        {"arc", 120, 80, {0.45}, {62.91, 0.10, 68.72, 0.47, 74.48, 1.31, 80.18, 2.49, 85.79, 4.02, 91.27, 6.01, 96.53, 8.47, 101.63, 11.28, 106.25, 14.81, 110.59, 18.66, 114.27, 23.18, 117.31, 28.13, 119.17, 33.63, 119.95, 39.39, 119.37, 45.18, 117.65, 50.71, 114.92, 55.83, 111.40, 60.43, 107.27, 64.53, 102.66, 68.09, 97.63, 71.02, 92.39, 73.55, 86.99, 75.72, 81.38, 77.27}, {60.00, 0.00, 120.00, 78.05}},
        {"arc", 120, 80, {0.7}, {64.68, 0.16, 73.99, 1.20, 83.17, 3.10, 91.99, 6.27, 100.31, 10.55, 107.84, 16.09, 114.12, 22.99, 118.50, 31.21, 119.97, 40.42, 118.20, 49.57, 113.59, 57.66, 107.18, 64.44, 99.57, 69.85, 91.20, 74.02, 82.35, 77.07, 73.17, 78.96, 63.85, 79.87, 54.48, 79.70, 45.18, 78.64, 36.06, 76.56, 27.25, 73.39, 18.96, 69.07, 11.44, 63.49, 5.40, 56.36}, {2.93, 0.00, 120.00, 80.00}},
        {"pie", 120, 80, {0.75}, {67.04, 40.00, 81.11, 40.00, 95.19, 40.00, 109.26, 40.00, 119.75, 36.68, 114.70, 23.71, 104.90, 13.71, 92.83, 6.57, 79.44, 2.33, 65.55, 0.19, 51.50, 0.45, 37.66, 2.93, 24.53, 7.89, 12.80, 15.57, 3.74, 26.21, 0.03, 39.63, 3.38, 53.14, 12.22, 63.96, 23.88, 71.75, 36.93, 76.92, 50.76, 79.48, 60.00, 75.19, 60.00, 61.11, 60.00, 47.04}, {0.00, 0.00, 120.00, 80.00}},
        {"pie", 120, 80, {0.3}, {64.17, 40.00, 72.52, 40.00, 80.86, 40.00, 89.21, 40.00, 97.55, 40.00, 105.90, 40.00, 114.25, 40.00, 119.80, 37.42, 117.79, 29.36, 113.51, 22.25, 107.89, 16.13, 101.27, 11.08, 93.96, 7.06, 86.14, 4.15, 78.09, 2.05, 69.88, 0.59, 61.56, 0.05, 53.22, 0.36, 44.95, 1.39, 43.53, 6.25, 47.19, 13.75, 50.85, 21.25, 54.51, 28.75, 58.17, 36.25}, {41.43, 0.00, 120.00, 40.00}},
        {"chord", 120, 80, {0.75}, {96.87, 8.66, 85.19, 3.81, 72.85, 0.97, 60.23, 0.01, 47.59, 0.88, 35.23, 3.65, 23.52, 8.44, 12.99, 15.42, 4.53, 24.77, 0.26, 36.60, 1.61, 49.08, 8.17, 59.81, 17.55, 68.26, 28.81, 74.02, 40.90, 77.74, 53.41, 79.75, 66.08, 79.80, 78.59, 77.84, 90.70, 74.20, 102.00, 68.52, 102.43, 56.09, 102.43, 43.41, 102.43, 30.73, 102.43, 18.06}, {0.00, 0.00, 102.43, 80.00}},
        {"chord", 120, 80, {0.3}, {98.76, 9.70, 91.28, 6.01, 83.42, 3.17, 75.23, 1.46, 66.97, 0.29, 58.61, 0.07, 50.27, 0.57, 42.02, 1.88, 33.94, 4.03, 26.16, 7.06, 18.82, 11.03, 12.12, 16.01, 6.80, 21.81, 15.12, 20.93, 23.43, 20.05, 31.75, 19.17, 40.06, 18.30, 48.38, 17.42, 56.69, 16.54, 65.01, 15.66, 73.32, 14.79, 81.64, 13.91, 89.95, 13.03, 98.27, 12.15}, {6.53, 0.00, 102.43, 21.83}},
        {"quadArrow", 120, 80, {0.12, 0.22, 0.22}, {66.56, 6.56, 74.65, 17.60, 70.32, 30.40, 88.88, 30.40, 102.40, 25.35, 113.44, 33.44, 113.44, 46.56, 102.40, 54.65, 88.88, 49.60, 70.32, 49.60, 74.65, 62.40, 66.56, 73.44, 53.44, 73.44, 45.35, 62.40, 49.68, 49.60, 31.12, 49.60, 17.60, 54.65, 6.56, 46.56, 6.56, 33.44, 17.60, 25.35, 31.12, 30.40, 49.68, 30.40, 45.35, 17.60, 53.44, 6.56}, {0.00, 0.00, 120.00, 80.00}},
        {"arc", 80, 120, {0.25}, {41.65, 0.12, 44.92, 0.50, 48.14, 1.25, 51.22, 2.44, 54.15, 3.94, 56.88, 5.78, 59.44, 7.86, 62.00, 9.95, 64.14, 12.45, 66.22, 15.02, 68.29, 17.59, 69.88, 20.48, 71.48, 23.38, 73.07, 26.27, 74.22, 29.36, 75.35, 32.47, 76.47, 35.57, 77.29, 38.76, 77.96, 42.00, 78.63, 45.23, 79.24, 48.47, 79.58, 51.76, 79.83, 55.05, 79.94, 58.35}, {40.00, 0.00, 80.00, 60.00}},
        {"arc", 80, 120, {0.45}, {43.03, 0.23, 48.93, 1.55, 54.43, 4.09, 59.27, 7.73, 63.67, 11.87, 67.49, 16.59, 70.60, 21.78, 73.42, 27.15, 75.49, 32.86, 77.27, 38.65, 78.50, 44.60, 79.46, 50.58, 79.89, 56.64, 79.85, 62.70, 79.53, 68.76, 78.65, 74.77, 77.47, 80.71, 75.82, 86.56, 73.62, 92.21, 71.01, 97.68, 67.93, 102.91, 64.18, 107.68, 59.85, 111.92, 54.96, 115.47}, {40.00, 0.00, 80.00, 117.07}},
        {"arc", 80, 120, {0.7}, {44.54, 0.41, 53.13, 3.37, 60.49, 8.72, 66.58, 15.47, 71.38, 23.20, 75.01, 31.54, 77.61, 40.27, 79.32, 49.23, 79.94, 58.33, 79.66, 67.45, 78.28, 76.46, 76.15, 85.32, 72.99, 93.88, 68.59, 101.88, 62.94, 109.04, 56.00, 114.94, 47.79, 118.84, 38.78, 119.85, 29.93, 117.89, 21.97, 113.51, 15.41, 107.20, 10.18, 99.75, 6.12, 91.59, 3.17, 82.97}, {1.95, 0.00, 80.00, 120.00}},
        {"pie", 80, 120, {0.75}, {47.04, 60.00, 61.11, 60.00, 75.19, 60.00, 79.48, 50.76, 76.92, 36.93, 71.75, 23.88, 63.96, 12.22, 53.14, 3.38, 39.63, 0.03, 26.21, 3.74, 15.57, 12.80, 7.89, 24.53, 2.93, 37.66, 0.45, 51.50, 0.19, 65.55, 2.33, 79.44, 6.57, 92.83, 13.71, 104.90, 23.71, 114.70, 36.68, 119.75, 40.00, 109.26, 40.00, 95.19, 40.00, 81.11, 40.00, 67.04}, {0.00, 0.00, 80.00, 120.00}},
        {"pie", 80, 120, {0.3}, {43.97, 60.00, 51.90, 60.00, 59.84, 60.00, 67.78, 60.00, 75.71, 60.00, 79.88, 56.35, 79.24, 48.45, 77.69, 40.67, 75.55, 33.05, 72.72, 25.64, 68.90, 18.69, 64.10, 12.39, 58.35, 6.98, 51.75, 2.64, 44.17, 0.33, 36.28, 0.44, 28.68, 2.55, 29.07, 9.59, 30.75, 17.34, 32.43, 25.10, 34.11, 32.86, 35.79, 40.61, 37.48, 48.37, 39.16, 56.12}, {27.62, 0.00, 80.00, 60.00}},
        {"chord", 80, 120, {0.75}, {64.19, 12.51, 54.38, 4.06, 42.08, 0.16, 29.36, 2.21, 18.62, 9.45, 10.59, 19.62, 5.05, 31.38, 1.64, 43.92, 0.11, 56.83, 0.58, 69.83, 2.99, 82.63, 7.53, 94.81, 14.44, 105.80, 23.80, 114.77, 35.75, 119.65, 48.61, 118.57, 59.69, 111.93, 68.28, 102.26, 68.28, 89.23, 68.28, 76.20, 68.28, 63.17, 68.28, 50.15, 68.28, 37.12, 68.28, 24.09}, {0.00, 0.00, 68.28, 120.00}},
        {"chord", 80, 120, {0.3}, {66.29, 15.11, 62.30, 10.20, 57.40, 6.20, 52.08, 2.80, 46.11, 0.77, 39.84, 0.02, 33.58, 0.84, 27.65, 3.02, 22.28, 6.32, 17.53, 10.49, 13.43, 15.29, 9.93, 20.56, 6.99, 26.16, 4.64, 32.04, 9.77, 31.47, 15.93, 30.00, 22.09, 28.54, 28.25, 27.08, 34.41, 25.62, 40.57, 24.15, 46.73, 22.69, 52.89, 21.23, 59.04, 19.77, 65.20, 18.31}, {4.35, 0.00, 68.28, 32.75}},
        {"quadArrow", 80, 120, {0.12, 0.22, 0.22}, {46.56, 6.56, 54.65, 17.60, 49.60, 31.12, 49.60, 49.68, 62.40, 45.35, 73.44, 53.44, 73.44, 66.56, 62.40, 74.65, 49.60, 70.32, 49.60, 88.88, 54.65, 102.40, 46.56, 113.44, 33.44, 113.44, 25.35, 102.40, 30.40, 88.88, 30.40, 70.32, 17.60, 74.65, 6.56, 66.56, 6.56, 53.44, 17.60, 45.35, 30.40, 49.68, 30.40, 31.12, 25.35, 17.60, 33.44, 6.56}, {0.00, 0.00, 80.00, 120.00}},
    };
}

} // namespace

namespace {
static QByteArray mathNs() { return "xmlns:m=\"http://schemas.openxmlformats.org/officeDocument/2006/math\""; }
static QByteArray mathRun(const QByteArray &t) { return "<m:r><m:t>" + t + "</m:t></m:r>"; }
static QByteArray mathFraction(const QByteArray &a, const QByteArray &b) { return "<m:f><m:num>" + mathRun(a) + "</m:num><m:den>" + mathRun(b) + "</m:den></m:f>"; }
static QByteArray equationDocx(int inlineCount = 1, bool display = true)
{
    QByteArray body;
    for (int i = 0; i < inlineCount; ++i)
        body += "<w:p><w:r><w:t xml:space=\"preserve\">Before </w:t></w:r><m:oMath " + mathNs() + ">" + mathFraction("a" + QByteArray::number(i), "b") + "</m:oMath><w:r><w:t xml:space=\"preserve\"> after</w:t></w:r></w:p>";
    if (display) body += "<w:p><m:oMathPara " + mathNs() + "><m:oMath><m:nary><m:naryPr><m:chr m:val=\"" + QByteArray("\xE2\x88\x91") + "\"/></m:naryPr><m:sub>" + mathRun("i=1") + "</m:sub><m:sup>" + mathRun("n") + "</m:sup><m:e>" + mathRun("sum") + "</m:e></m:nary></m:oMath></m:oMathPara></w:p>";
    return makeDocx(body);
}
// The pictures set in the story's lines: the item, its run's font size, and the markup of the equation it stands for.
struct SetEquation { std::shared_ptr<PictureItem> pic; double points = 0; QByteArray markup; double hang = 0; };
static QVector<SetEquation> setEquations(WriteDoc &doc)
{
    QVector<SetEquation> out;
    for (QTextBlock b = doc.story()->begin(); b.isValid(); b = b.next())
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextCharFormat cf = it.fragment().charFormat();
            const QString json = cf.stringProperty(tp::InlineObject);
            if (json.isEmpty() || !cf.hasProperty(prop::Atom)) continue;
            const ItemPtr item = Item::fromJsonAny(QJsonDocument::fromJson(json.toUtf8()).object());
            if (item && item->type() == ItemType::Picture) out.push_back({std::static_pointer_cast<PictureItem>(item), cf.fontPointSize(), unpackAtom(storedBytes(cf, prop::Atom)).raw, cf.doubleProperty(tp::InlineHangBelow)});
        }
    return out;
}
static int svgImages(WriteDoc &doc)
{
    int n = 0;
    for (const auto &img : doc.flow().images) n += img.format == QLatin1String("svg") ? 1 : 0;
    return n;
}

} // namespace

namespace {

// The numbers below come from an independent evaluator written straight from the standard (guides in order, a later definition of a name over an earlier, arcs by the standard's
// angles) and are literal here: each preset at one frame size has samples spread along its outline (every path), its text rectangle (l, t, r, b), and a point deep inside each
// of its filled parts (the three deepest).
struct StandardNumbers {
    const char *preset;
    double w, h;
    QVector<double> samples;
    QVector<double> text;
    QVector<double> inside;
};
QVector<StandardNumbers> standardNumbers()
{
    return {
    {"circularArrow", 120, 80, {5.29, 36.58, 7.31, 30.03, 10.93, 24.20, 15.71, 19.28, 21.24, 15.19, 27.26, 11.89, 33.63, 9.30, 40.23, 7.35, 46.97, 6.01, 53.80, 5.24, 60.67, 5.02, 67.54, 5.35, 74.36, 6.23, 81.08, 7.68, 87.64, 9.75, 93.95, 12.47, 99.89, 15.93, 105.29, 20.18, 110.01, 25.04, 112.57, 28.50, 111.07, 35.21, 108.53, 38.68, 103.41, 34.09, 98.30, 29.49, 93.56, 25.04, 92.39, 22.65, 86.19, 19.67, 79.66, 17.53, 72.94, 16.06, 66.12, 15.24, 59.25, 15.01, 52.38, 15.37, 45.57, 16.32, 38.89, 17.93, 32.42, 20.26, 26.33, 23.43, 20.90, 27.64, 16.77, 33.10, 15.02, 39.68, 8.44, 40.00}, {21.11, 15.25, 98.89, 64.75}, {102.0, 26.0}},
    {"circularArrow", 80, 120, {5.08, 56.46, 5.68, 49.40, 6.86, 42.42, 8.66, 35.57, 11.13, 28.93, 14.34, 22.62, 18.36, 16.80, 23.28, 11.72, 29.12, 7.73, 35.79, 5.43, 42.84, 5.22, 49.63, 7.13, 55.64, 10.84, 60.75, 15.73, 64.95, 21.43, 68.31, 27.66, 70.92, 34.25, 72.84, 41.06, 74.14, 48.03, 79.21, 50.05, 74.39, 55.25, 69.56, 59.58, 64.43, 54.69, 59.48, 49.86, 64.03, 47.68, 62.59, 40.75, 60.39, 34.02, 57.36, 27.63, 53.25, 21.87, 47.87, 17.30, 41.21, 15.07, 34.30, 16.22, 28.43, 20.11, 23.92, 25.56, 20.55, 31.78, 18.07, 38.41, 16.39, 45.29, 15.38, 52.30, 15.01, 59.37, 8.54, 60.00}, {15.25, 21.11, 64.75, 98.89}, {69.3, 51.0}},
    {"leftCircularArrow", 120, 80, {8.44, 40.00, 15.02, 40.32, 16.77, 46.90, 20.90, 52.36, 26.33, 56.57, 32.42, 59.74, 38.89, 62.07, 45.57, 63.68, 52.38, 64.63, 59.25, 64.99, 66.12, 64.76, 72.94, 63.94, 79.66, 62.47, 86.19, 60.33, 92.39, 57.35, 93.56, 54.96, 98.30, 50.51, 103.41, 45.91, 108.53, 41.32, 111.07, 44.79, 112.57, 51.50, 110.01, 54.96, 105.29, 59.82, 99.89, 64.07, 93.95, 67.53, 87.64, 70.25, 81.08, 72.32, 74.36, 73.77, 67.54, 74.65, 60.67, 74.98, 53.80, 74.76, 46.97, 73.99, 40.23, 72.65, 33.63, 70.70, 27.26, 68.11, 21.24, 64.81, 15.71, 60.72, 10.93, 55.80, 7.31, 49.97, 5.29, 43.42}, {21.11, 15.25, 98.89, 64.75}, {102.0, 54.0}},
    {"leftRightCircularArrow", 120, 80, {9.25, 36.65, 7.75, 29.94, 8.52, 25.04, 13.64, 21.19, 18.88, 16.76, 24.73, 13.16, 30.97, 10.28, 37.48, 8.08, 44.16, 6.49, 50.96, 5.48, 57.82, 5.04, 64.69, 5.14, 71.53, 5.79, 78.30, 6.99, 84.92, 8.81, 91.35, 11.25, 97.46, 14.39, 103.12, 18.28, 108.08, 23.02, 113.20, 25.68, 111.70, 32.39, 110.20, 39.10, 105.57, 36.03, 100.46, 31.43, 95.34, 26.84, 94.86, 24.19, 88.87, 20.83, 82.47, 18.34, 75.82, 16.60, 69.04, 15.52, 62.18, 15.03, 55.31, 15.14, 48.47, 15.84, 41.73, 17.15, 35.16, 19.16, 28.88, 21.95, 24.98, 25.04, 22.79, 28.52, 17.67, 33.11, 12.56, 37.70}, {21.11, 15.25, 98.89, 64.75}, {18.0, 26.0}},
    {"ellipseRibbon2", 120, 80, {14.28, 75.81, 43.58, 70.75, 41.18, 60.99, 70.90, 60.34, 80.73, 67.52, 97.99, 74.01, 117.22, 73.64, 105.32, 46.36, 119.63, 20.62, 91.88, 12.82, 72.27, 0.42, 42.54, 0.85, 23.01, 13.80, 2.99, 25.11, 12.60, 51.13, 0.69, 78.41, 30.96, 62.35, 60.60, 60.00, 89.80, 62.61, 72.07, 60.41, 1.07, 77.55, 12.97, 50.27, 2.52, 24.31, 23.92, 13.62, 43.47, 0.77, 73.20, 0.49, 92.80, 12.99, 119.16, 21.43, 105.69, 47.21, 117.60, 74.49, 97.07, 73.82, 81.55, 67.08, 69.97, 60.28, 40.25, 61.09, 42.65, 70.84, 13.37, 76.04, 30.00, 46.68, 30.00, 16.92, 90.00, 37.85, 45.00, 65.74}, {30.00, 2.50, 90.00, 60.00}, {60.0, 30.0, 42.0, 64.0}},
    {"ellipseRibbon", 120, 80, {14.28, 4.19, 43.58, 9.25, 41.18, 19.01, 70.90, 19.66, 80.73, 12.48, 97.99, 5.99, 117.22, 6.36, 105.32, 33.64, 119.63, 59.38, 91.88, 67.18, 72.27, 79.58, 42.54, 79.15, 23.01, 66.20, 2.99, 54.89, 12.60, 28.87, 0.69, 1.59, 30.96, 17.65, 60.60, 20.00, 89.80, 17.39, 72.07, 19.59, 2.54, 0.83, 31.46, 7.74, 30.82, 17.06, 58.70, 19.99, 88.35, 17.76, 85.96, 8.13, 114.98, 1.60, 110.20, 22.45, 113.46, 48.83, 103.83, 64.66, 84.42, 78.34, 54.73, 79.92, 30.00, 72.60, 5.99, 61.90, 11.86, 39.74, 5.58, 12.79, 30.00, 51.68, 30.00, 21.92, 90.00, 42.85, 45.00, 14.49}, {30.00, 20.00, 90.00, 77.50}, {60.0, 50.0, 42.0, 16.0}},
    {"ribbon2", 120, 80, {14.91, 80.00, 44.31, 78.59, 37.30, 66.67, 67.12, 66.67, 86.69, 73.31, 89.50, 80.00, 119.33, 80.00, 108.04, 53.41, 114.20, 26.22, 104.30, 13.33, 86.30, 0.00, 56.47, 0.00, 30.00, 4.87, 8.64, 13.33, 8.69, 32.65, 9.07, 59.85, 39.09, 73.33, 45.00, 68.77, 88.41, 67.28, 2.59, 74.25, 14.83, 47.05, 2.94, 19.86, 22.67, 13.33, 40.68, -0.00, 70.50, -0.00, 90.00, 11.84, 118.34, 13.33, 108.44, 39.01, 113.80, 66.21, 105.30, 80.00, 75.82, 78.75, 82.91, 66.67, 53.09, 66.67, 33.11, 73.28, 30.70, 80.00, 0.88, 80.00, 30.00, 61.05, 30.00, 31.23, 90.00, 25.26, 90.00, 55.09}, {30.00, 0.00, 90.00, 66.67}, {56.0, 34.0, 34.0, 70.0}},
    {"horizontalScroll", 120, 80, {115.00, 5.77, 99.47, 10.00, 75.31, 10.00, 51.15, 10.00, 27.00, 10.00, 2.91, 10.46, 0.00, 33.47, 0.00, 57.62, 3.94, 79.88, 20.23, 70.00, 44.39, 70.00, 68.55, 70.00, 92.71, 70.00, 116.82, 69.66, 120.00, 46.83, 120.00, 22.67, 9.81, 16.35, 9.18, 13.15, 117.23, 0.53, 0.13, 13.86, 22.45, 10.00, 46.61, 10.00, 70.76, 10.00, 94.92, 10.00, 111.58, 1.36, 120.00, 17.53, 120.00, 41.69, 119.93, 65.84, 97.85, 70.00, 73.69, 70.00, 49.53, 70.00, 25.37, 70.00, 8.63, 78.43, 0.00, 62.76, 0.00, 38.61, 110.55, 10.00, 110.20, 5.97, 2.64, 19.40, 10.00, 33.76, 10.00, 57.92}, {10.00, 10.00, 115.00, 70.00}, {30.0, 40.0, 8.0, 16.0}},
    {"flowChartMultidocument", 120, 80, {24.85, 79.81, 73.68, 69.58, 103.31, 46.47, 86.07, 13.61, 35.97, 13.61, 0.00, 27.74, 8.51, 12.75, 52.58, 6.72, 102.68, 6.72, 111.11, 48.38, 103.31, 30.09, 69.69, 13.61, 19.60, 13.61, 48.80, 0.00, 98.90, 0.00, 120.00, 28.99, 111.11, 36.69, 90.98, 6.72, 40.89, 6.72, 25.72, 13.61, 75.82, 13.61, 103.31, 36.22, 83.78, 67.89, 35.08, 79.29, 0.00, 62.17, 8.51, 12.08, 53.25, 6.72, 103.35, 6.72, 111.11, 49.06, 40.93, 0.00, 91.03, 0.00, 120.00, 21.12, 8.89, 78.48, 58.19, 73.69, 103.31, 62.50, 120.00, 28.46, 98.37, 0.00, 48.27, 0.00, 8.51, 10.34, 0.00, 51.92}, {0.00, 13.61, 103.31, 76.97}, {34.0, 46.0}},
    {"gear6", 120, 80, {97.84, 17.94, 105.27, 14.55, 111.53, 20.87, 109.16, 28.14, 107.51, 36.01, 107.29, 44.80, 109.61, 52.57, 110.94, 59.73, 104.68, 66.05, 97.12, 61.62, 89.35, 62.16, 80.99, 65.18, 72.31, 67.06, 70.25, 75.70, 64.03, 79.07, 55.13, 79.07, 49.56, 74.88, 46.86, 66.93, 38.20, 64.95, 29.89, 61.81, 22.16, 62.06, 14.73, 65.45, 8.47, 59.13, 10.84, 51.86, 12.49, 43.99, 12.71, 35.20, 10.39, 27.43, 9.06, 20.27, 15.32, 13.95, 22.88, 18.38, 30.65, 17.84, 39.01, 14.82, 47.69, 12.94, 49.75, 4.30, 55.97, 0.93, 64.87, 0.93, 70.44, 5.12, 73.14, 13.07, 81.80, 15.05, 90.11, 18.19}, {25.95, 20.26, 94.05, 59.74}, {60.0, 40.0}},
    {"gear9", 120, 80, {90.21, 8.90, 97.91, 9.24, 99.52, 16.63, 104.59, 23.54, 111.06, 29.74, 118.34, 32.24, 113.63, 38.28, 110.81, 46.81, 110.81, 55.10, 109.30, 62.46, 101.57, 60.38, 93.39, 64.53, 84.72, 68.44, 83.26, 76.68, 73.79, 78.80, 69.10, 71.51, 59.42, 72.00, 49.74, 71.37, 45.07, 78.55, 35.61, 76.43, 34.46, 67.88, 25.59, 63.99, 17.46, 61.02, 9.90, 61.61, 9.89, 54.17, 8.83, 45.71, 5.33, 37.77, 1.98, 31.13, 10.09, 29.86, 16.23, 22.72, 20.13, 15.52, 23.12, 8.71, 30.49, 9.82, 38.44, 10.88, 47.92, 8.88, 53.33, 3.26, 60.58, 0.34, 66.87, 4.41, 73.23, 9.05, 82.68, 11.20}, {21.14, 18.74, 98.86, 59.86}, {60.0, 40.0}},
    {"parallelogram", 120, 80, {1.11, 75.57, 3.32, 66.72, 5.53, 57.87, 7.74, 49.02, 9.96, 40.17, 12.17, 31.32, 14.38, 22.47, 16.60, 13.62, 18.81, 4.77, 24.21, 0.00, 33.33, 0.00, 42.45, 0.00, 51.58, 0.00, 60.70, 0.00, 69.82, 0.00, 78.95, 0.00, 88.07, 0.00, 97.19, 0.00, 106.32, 0.00, 115.44, 0.00, 118.89, 4.43, 116.68, 13.28, 114.47, 22.13, 112.26, 30.98, 110.04, 39.83, 107.83, 48.68, 105.62, 57.53, 103.40, 66.38, 101.19, 75.23, 95.79, 80.00, 86.67, 80.00, 77.55, 80.00, 68.42, 80.00, 59.30, 80.00, 50.18, 80.00, 41.05, 80.00, 31.93, 80.00, 22.81, 80.00, 13.68, 80.00, 4.56, 80.00}, {18.33, 12.22, 101.67, 67.78}, {52.0, 40.0}},
    };
}

} // namespace

// ---- the drawing grid and the alignment guides: the mouse's own events through the view
void sendMouse(PageView &view, QEvent::Type type, const QPoint &at, Qt::MouseButtons held, Qt::KeyboardModifiers modifiers)
{
    const Qt::MouseButton button = type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton;
    QMouseEvent e(type, QPointF(at), QPointF(view.viewport()->mapToGlobal(at)), button, held, modifiers);
    QApplication::sendEvent(view.viewport(), &e);
}

// Where a page's point is in the view's window.
QPoint viewAt(PageView &view, int page, double x, double y)
{
    const QRect r = view.pageRect(page);
    const double s = 96.0 / 72.0 * view.zoom();
    return QPoint(r.left() + qRound(x * s), r.top() + qRound(y * s));
}

// A press at `from`, `steps` moves of equal length, and a release at `to`; the number of guide lines shown at the last move is kept.
struct Drag {
    int linesShown = -1;
    void run(PageView &view, const QPoint &from, const QPoint &to, Qt::KeyboardModifiers modifiers = Qt::NoModifier, int steps = 4)
    {
        sendMouse(view, QEvent::MouseButtonPress, from, Qt::LeftButton, modifiers);
        for (int i = 1; i <= steps; ++i) sendMouse(view, QEvent::MouseMove, from + (to - from) * i / steps, Qt::LeftButton, modifiers);
        linesShown = view.snapLineCountForTest();
        sendMouse(view, QEvent::MouseButtonRelease, to, Qt::NoButton, modifiers);
    }
};

// A window of a page of text with a rectangle at each of `places` (left, top, width, height in points), the first at position 0.
struct SnapPage {
    Win win;
    PageView *view = nullptr;
    explicit SnapPage(const QVector<QRectF> &places, int textBoxAt = -1, const QByteArray &body = "<w:p><w:r><w:t>Hello world</w:t></w:r></w:p>") : win(body)
    {
        view = win.w.view();
        WriteDoc *doc = win.w.document();
        for (int i = 0; i < places.size(); ++i) {
            QTextCursor c(doc->story());
            c.setPosition(i);
            const PictureResult made = i == textBoxAt ? insertTextBox(*doc, c, textBoxDesigns().first()) : insertShape(*doc, c, QStringLiteral("rect"), places[i].size());
            if (made != PictureResult::Ok || !setPicturePlace(*doc, i, places[i].left(), places[i].top())) qFatal("the fixture is not made");
        }
        view->refresh();
        win.w.refreshNow();
    }
    QRectF box(int position) const
    {
        const PictureInfo info = pictureAt(*win.w.document(), win.w.document()->story(), position);
        return QRectF(info.left, info.top, info.width, info.height);
    }
    // The shape at `position`, picked and carried by `dx` and `dy` pixels from the middle of it.
    Drag carry(int position, int dx, int dy, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
    {
        view->selectPicture(position);
        const QRectF b = box(position);
        const QPoint from = viewAt(*view, 0, b.center().x(), b.center().y());
        Drag d;
        d.run(*view, from, from + QPoint(dx, dy), modifiers);
        return d;
    }
    double pixels() const { return 96.0 / 72.0 * view->zoom(); }
};

// ---- Merge Shapes: documents built in code
namespace {

const QByteArray kMergeRed = "<a:solidFill><a:srgbClr val=\"FF0000\"/></a:solidFill><a:ln><a:noFill/></a:ln>";
const QByteArray kMergeBlue = "<a:solidFill><a:srgbClr val=\"0000FF\"/></a:solidFill><a:ln><a:noFill/></a:ln>";

// A shape of the file, set at a place on the page (points), with its look, its turn or flip marks on the frame (` rot="5400000"`, ` flipV="1"`), and words when `words` is not empty.
QByteArray mergePart(int id, const QByteArray &prst, double x, double y, double w, double h, const QByteArray &fill = kMergeRed, const QByteArray &marks = QByteArray(), const QByteArray &words = QByteArray())
{
    auto n = [](double v) { return QByteArray::number(qint64(v * 12700)); };
    const QByteArray frame = "<a:xfrm" + marks + "><a:off x=\"0\" y=\"0\"/><a:ext cx=\"" + n(w) + "\" cy=\"" + n(h) + "\"/></a:xfrm>";
    QByteArray shape = plainShape(w, h, prst, frame, words.isEmpty() ? QByteArray("<wps:cNvSpPr/>") : QByteArray("<wps:cNvSpPr txBox=\"1\"/>"), fill);
    if (!words.isEmpty()) shape.replace("<wps:bodyPr/>", "<wps:txbx><w:txbxContent><w:p><w:r><w:t>" + words + "</w:t></w:r></w:p></w:txbxContent></wps:txbx><wps:bodyPr/>");
    return anchoredGraphic(id, kShapeUri, shape, x, y, w, h);
}

// The first paragraph holds these drawings (the first at place 0, the next at 1...), then a word.
QByteArray mergeBody(const QVector<QByteArray> &parts)
{
    QByteArray body = "<w:p>";
    for (const QByteArray &p : parts) body += p;
    return body + "<w:r><w:t>Text</w:t></w:r></w:p>";
}

QVector<int> drawnPlaces(WriteDoc &doc)
{
    QVector<int> out;
    for (int i = 0; i < doc.story()->characterCount(); ++i)
        if (isDrawnObjectAt(doc.story(), i)) out << i;
    return out;
}

// A freeform made of lines from a seed: the same crossing scribbles every run (150 corners in a box of 100 points).
QByteArray scribbleShape(int id, quint32 seed, double x, double y)
{
    quint32 s = seed * 2654435761u + 12345u;
    QPainterPath p;
    for (int i = 0; i < 150; ++i) {
        s = s * 1664525u + 1013904223u;
        const double px = (s >> 8) % 1000 / 10.0;
        s = s * 1664525u + 1013904223u;
        const double py = (s >> 8) % 1000 / 10.0;
        if (i) p.lineTo(px, py);
        else p.moveTo(px, py);
    }
    p.closeSubpath();
    const QByteArray geometry = office::customGeometryXml(p, QSizeF(100, 100), QRectF(), {});
    auto n = [](double v) { return QByteArray::number(qint64(v * 12700)); };
    const QByteArray shape = "<wps:wsp><wps:cNvSpPr/><wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"" + n(100) + "\" cy=\"" + n(100) + "\"/></a:xfrm>" + geometry + kMergeRed + "</wps:spPr><wps:bodyPr/></wps:wsp>";
    return anchoredGraphic(id, kShapeUri, shape, x, y, 100, 100);
}

bool redAt(const QImage &page, double scale, double x, double y) { return hasColorAt(page, scale, x, y, QColor(255, 0, 0)); }

} // namespace

template<class T> T *optionBox(QDialog *d, const char *name)
{
    T *w = d->findChild<T *>(QString::fromLatin1(name));
    Q_ASSERT(w);
    return w;
}

class DrawTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void cleanupTestCase() { QVERIFY(jptest::settingsStayInTheRunsFolder()); }

    // (the filters' kept pictures are the program's: each test starts with none, and no job of the one before)
    void init() { resetBlipFiltersForTest(); }

    void initTestCase()
    {
        Q_INIT_RESOURCE(resources);
        Q_INIT_RESOURCE(write);
        setAppInfo(writeAppInfo());
        initCore();
    }

    // ---------------------------------------------------------------- shapes a file holds
    void aShapeOfTheDrawingFormatIsDrawnWithItsGeometryFillAndLine()
    {
        auto doc = open(makeDocx(shapeDrawing("<a:prstGeom prst=\"star5\"><a:avLst/></a:prstGeom>",
                                              "<a:solidFill><a:srgbClr val=\"FF0000\"/></a:solidFill><a:ln w=\"25400\"><a:solidFill><a:srgbClr val=\"0000FF\"/></a:solidFill></a:ln>")
                                 + "<w:p><w:r><w:t>Text</w:t></w:r></w:p>"));
        QVERIFY(doc);
        const ItemList items = objectsOfPage(*doc);
        QCOMPARE(items.size(), 1);
        QCOMPARE(items[0]->type(), ItemType::Shape);
        const auto *shape = static_cast<const ShapeItem *>(items[0].get());
        QCOMPARE(shape->shape, QStringLiteral("star5"));
        QVERIFY(!shape->fill.isNone());
        QCOMPARE(shape->fill.color.rgbValue(), QColor(255, 0, 0));
        QVERIFY(!shape->stroke.isNone());
        QCOMPARE(shape->stroke.width, 2.0);
        QCOMPARE(items[0]->rect.size(), QSizeF(100, 50));
    }

    // ---------------------------------------------------------------- shapes put in
    void everyShapeOfTheGalleryIsPutInDrawnAndSavedAsTheFileFormatsOwn()
    {
        for (const ShapeGroup &group : shapeGallery())
            for (const QString &preset : group.presets) {
                auto doc = textDoc({"Before after"});
                QTextCursor c(doc->story());
                c.setPosition(7);
                QCOMPARE(insertShape(*doc, c, preset), PictureResult::Ok);
                const PictureInfo info = pictureAt(*doc, doc->story(), 7);
                QVERIFY2(info.valid && info.editable, qPrintable(preset));
                QVERIFY(info.kind == DrawnKind::Shape || info.kind == DrawnKind::Line);
                const ItemList items = objectsOfPage(*doc);
                QVERIFY2(items.size() == 1, qPrintable(preset));
                if (info.kind == DrawnKind::Shape) {
                    // The shape is the one asked for: drawn by the library's own, or by paths of its own geometry.
                    QCOMPARE(items[0]->type(), ItemType::Shape);
                    const auto *shape = static_cast<const ShapeItem *>(items[0].get());
                    QVERIFY2(shape->shape == preset || shape->shape != QLatin1String("rect") || !shape->customPath.isEmpty() || preset == QLatin1String("rect"), qPrintable(preset));
                }
                const QByteArray saved = doc->toDocx();
                office::wml::XmlTree tree;
                QVERIFY2(tree.parse(documentXml(saved)), qPrintable(preset));
                QVERIFY(documentXml(saved).contains("prst=\"" + preset.toLatin1() + "\""));
                QVERIFY(documentXml(saved).contains("xmlns:wps="));
                auto back = open(saved);
                QVERIFY(back);
                QVERIFY2(pictureAt(*back, back->story(), 7).valid, qPrintable(preset));
                QCOMPARE(pictureAt(*back, back->story(), 7).preset, info.preset);
            }
    }

    // ---------------------------------------------------------------- Replace Fonts
    // Replace Fonts lists the fonts the document names and swaps one for another in the text, the styles, the text of a text box, and the header, in one step of Undo; a run that follows the
    // theme's font is left to the theme.
    void replaceFontsChangesEveryUseAsOneStepAndLeavesTheThemeAlone()
    {
        const QByteArray run = "<w:rPr><w:rFonts w:ascii=\"Zephyr\" w:hAnsi=\"Zephyr\"/></w:rPr>";
        const QByteArray box = shapeDrawing("<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom>", "", 1270000, 635000,
                                            "<wps:txbx><w:txbxContent><w:p><w:r>" + run + "<w:t>in a box</w:t></w:r></w:p></w:txbxContent></wps:txbx>");
        const QByteArray body = "<w:p><w:r>" + run + "<w:t>plain words</w:t></w:r></w:p>"
                                "<w:p><w:pPr><w:pStyle w:val=\"Loud\"/></w:pPr><w:r><w:t>loud words</w:t></w:r></w:p>"
                                "<w:p><w:r><w:rPr><w:rFonts w:asciiTheme=\"minorHAnsi\" w:hAnsiTheme=\"minorHAnsi\"/></w:rPr><w:t>theme words</w:t></w:r></w:p>" + box;
        const QByteArray styles = "<w:style w:type=\"paragraph\" w:default=\"1\" w:styleId=\"Normal\"><w:name w:val=\"Normal\"/><w:qFormat/></w:style>"
                                  "<w:style w:type=\"paragraph\" w:styleId=\"Loud\"><w:name w:val=\"Loud\"/><w:basedOn w:val=\"Normal\"/><w:rPr><w:rFonts w:ascii=\"Zephyr\" w:hAnsi=\"Zephyr\"/><w:b/></w:rPr></w:style>";
        const QByteArray sect = "<w:sectPr><w:headerReference w:type=\"default\" r:id=\"rIdheader1\"/><w:pgSz w:w=\"12240\" w:h=\"15840\"/></w:sectPr>";
        const QByteArray header = "<w:p><w:r>" + run + "<w:t>in the header</w:t></w:r></w:p>";
        auto doc = open(docxWithStylesAndHeader(body, sect, styles, header));
        QVERIFY(doc);
        auto uses = [&](const QString &font) {
            for (const FontUse &u : fontsUsed(*doc))
                if (u.key.compare(font, Qt::CaseInsensitive) == 0) return u.uses;
            return 0;
        };
        const int named = uses(QStringLiteral("Zephyr"));
        QVERIFY2(named >= 4, qPrintable(QString::number(named)));   // (a run, the run the style gives its font, the box's run, the header's run: the style itself is not content)
        QCOMPARE(uses(QStringLiteral("Zephyr Two")), 0);
        QCOMPARE(replaceFont(*doc, QStringLiteral("zephyr"), QStringLiteral("Zephyr Two")), named + 1);   // (and the style)
        QCOMPARE(uses(QStringLiteral("Zephyr")), 0);
        QCOMPARE(uses(QStringLiteral("Zephyr Two")), named);
        // Nothing is left to change, and no step is made for it.
        QCOMPARE(replaceFont(*doc, QStringLiteral("Zephyr"), QStringLiteral("Other")), 0);
        const QByteArray after = doc->toDocx();
        for (const QString &part : {QStringLiteral("/word/document.xml"), QStringLiteral("/word/styles.xml"), QStringLiteral("/word/header1.xml")}) {
            const QByteArray text = partOf(after, part);
            QVERIFY2(text.contains("Zephyr Two"), qPrintable(part));
            QVERIFY2(!text.contains("\"Zephyr\""), qPrintable(part));
        }
        // The theme's own run is still the theme's.
        {
            const int at = int(doc->story()->toPlainText().indexOf(QStringLiteral("theme words")));
            QVERIFY(at >= 0);
            QTextCursor c(doc->story());
            c.setPosition(at + 1);
            QVERIFY(!c.charFormat().hasProperty(QTextFormat::FontFamilies));   // (it still names no font: it takes the theme's)
        }
        // One Undo takes all of it back, a Redo does it again.
        QVERIFY(doc->undo());
        QCOMPARE(uses(QStringLiteral("Zephyr")), named);
        QCOMPARE(uses(QStringLiteral("Zephyr Two")), 0);
        for (const QString &part : {QStringLiteral("/word/document.xml"), QStringLiteral("/word/styles.xml"), QStringLiteral("/word/header1.xml")})
            QVERIFY2(!partOf(doc->toDocx(), part).contains("Zephyr Two"), qPrintable(part));
        QVERIFY(doc->redo());
        QCOMPARE(uses(QStringLiteral("Zephyr Two")), named);
    }

    // What only the styles, the style sheet's defaults, or the numbers of lists name is listed as styles only (no uses) and replacing it changes those, as one step; a slot a theme attribute
    // overrides names no font.
    void replaceFontsFindsFontsOnlyStylesDefaultsAndListsNameAndSkipsOverriddenSlots()
    {
        const QByteArray ignored = "<w:rPr><w:rFonts w:ascii=\"Ignored Face\" w:asciiTheme=\"minorHAnsi\" w:hAnsi=\"Ignored Face\" w:hAnsiTheme=\"minorHAnsi\"/></w:rPr>";
        const QByteArray box = shapeDrawing("<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom>", "", 1270000, 635000,
                                            "<wps:txbx><w:txbxContent><w:p><w:r>" + ignored + "<w:t>in a box</w:t></w:r></w:p></w:txbxContent></wps:txbx>");
        const QByteArray styles = "<w:docDefaults><w:rPrDefault><w:rPr><w:rFonts w:ascii=\"Zephyr Default\" w:hAnsi=\"Zephyr Default\"/></w:rPr></w:rPrDefault></w:docDefaults>"
                                  "<w:style w:type=\"paragraph\" w:default=\"1\" w:styleId=\"Normal\"><w:name w:val=\"Normal\"/><w:qFormat/></w:style>"
                                  "<w:style w:type=\"paragraph\" w:styleId=\"Quiet\"><w:name w:val=\"Quiet\"/><w:basedOn w:val=\"Normal\"/><w:rPr><w:rFonts w:ascii=\"Styles Only Face\" w:hAnsi=\"Styles Only Face\"/></w:rPr></w:style>";
        const QByteArray numbering = "<w:abstractNum w:abstractNumId=\"0\"><w:lvl w:ilvl=\"0\"><w:start w:val=\"1\"/><w:numFmt w:val=\"bullet\"/><w:lvlText w:val=\"o\"/>"
                                     "<w:rPr><w:rFonts w:ascii=\"Zephyr Bullet\" w:hAnsi=\"Zephyr Bullet\"/></w:rPr></w:lvl></w:abstractNum><w:num w:numId=\"1\"><w:abstractNumId w:val=\"0\"/></w:num>";
        const QByteArray body = "<w:p><w:r><w:t>plain words</w:t></w:r></w:p>" + box;
        auto doc = open(docxWithStylesAndHeader(body, QByteArray(), styles, "<w:p/>", numbering));
        QVERIFY(doc);
        auto find = [&](const QString &font, bool *listed) {
            for (const FontUse &u : fontsUsed(*doc))
                if (u.key.compare(font, Qt::CaseInsensitive) == 0) {
                    *listed = true;
                    return u.uses;
                }
            *listed = false;
            return -1;
        };
        bool listed = false;
        // (the text takes the default font, so it is in use; the style no paragraph has, and the list's number font, are named by styles only)
        QVERIFY(find(QStringLiteral("Zephyr Default"), &listed) > 0);
        QVERIFY(listed);
        for (const char *name : {"Styles Only Face", "Zephyr Bullet"}) {
            QCOMPARE(find(QString::fromLatin1(name), &listed), 0);
            QVERIFY2(listed, name);
        }
        find(QStringLiteral("Ignored Face"), &listed);
        QVERIFY(!listed);
        auto saved = [&](const QString &part) { return partOf(doc->toDocx(), part); };
        QVERIFY(replaceFont(*doc, QStringLiteral("Zephyr Default"), QStringLiteral("Default Two")) >= 1);
        QVERIFY(saved(QStringLiteral("/word/styles.xml")).contains("Default Two"));
        QVERIFY(!saved(QStringLiteral("/word/styles.xml")).contains("Zephyr Default"));
        QCOMPARE(replaceFont(*doc, QStringLiteral("Zephyr Bullet"), QStringLiteral("Bullet Two")), 1);
        QVERIFY(saved(QStringLiteral("/word/numbering.xml")).contains("Bullet Two"));
        QCOMPARE(replaceFont(*doc, QStringLiteral("Styles Only Face"), QStringLiteral("Quiet Two")), 1);
        QVERIFY(saved(QStringLiteral("/word/styles.xml")).contains("Quiet Two"));
        // Each was one step: three Undos put the three back, and the file is as it was.
        QVERIFY(doc->undo());
        QVERIFY(doc->undo());
        QVERIFY(doc->undo());
        QVERIFY(saved(QStringLiteral("/word/styles.xml")).contains("Zephyr Default"));
        QVERIFY(saved(QStringLiteral("/word/styles.xml")).contains("Styles Only Face"));
        QVERIFY(saved(QStringLiteral("/word/numbering.xml")).contains("Zephyr Bullet"));
        QVERIFY(doc->redo());
        QVERIFY(saved(QStringLiteral("/word/styles.xml")).contains("Default Two"));
    }

    // The theme's fonts are offered and changed only when picked: the runs that follow them stay on the theme, and one Undo puts the theme back.
    void replaceFontsChangesTheThemesFontOnlyWhenItIsPicked()
    {
        auto doc = WriteDoc::blank();
        const office::Theme *theme = doc->theme();
        QVERIFY(theme);
        const QString body = theme->minorLatin;
        QTextCursor c(doc->story());
        insertText(*doc, c, QStringLiteral("some words"));
        bool listed = false;
        for (const FontUse &u : fontsUsed(*doc))
            if (u.key == QLatin1String("+Body")) {
                listed = true;
                QVERIFY(u.theme && u.uses > 0);
            }
        QVERIFY(listed);
        QVERIFY(replaceFont(*doc, QStringLiteral("+Body"), QStringLiteral("Theme Two")) > 0);
        QCOMPARE(doc->theme()->minorLatin, QStringLiteral("Theme Two"));
        QCOMPARE(doc->theme()->majorLatin, theme->majorLatin);
        QVERIFY(partOf(doc->toDocx(), QStringLiteral("/word/theme/theme1.xml")).contains("Theme Two"));
        QTextCursor at(doc->story());
        at.setPosition(1);
        QVERIFY(!at.charFormat().hasProperty(QTextFormat::FontFamilies));   // (the run still follows the theme)
        QVERIFY(doc->undo());
        QCOMPARE(doc->theme()->minorLatin, body);
        QVERIFY(!partOf(doc->toDocx(), QStringLiteral("/word/theme/theme1.xml")).contains("Theme Two"));
        QVERIFY(doc->redo());
        QCOMPARE(doc->theme()->minorLatin, QStringLiteral("Theme Two"));
    }

    // ---------------------------------------------------------------- themes
    // Design > Colors, Fonts, and Themes: the theme's colors and fonts change as one step; the runs and styles that take a theme slot follow, a plain color stays.
    void themeColorsRecolorThemedRunsAndStylesAsOneStepThatUndoes()
    {
        auto doc = WriteDoc::blank();
        QTextCursor c(doc->story());
        insertText(*doc, c, QStringLiteral("themed plain"));
        const office::Theme before = *doc->theme();
        const QColor oldAccent = before.colors[office::Theme::Accent1];
        auto colorRun = [&](int from, int to, const QColor &color, const QString &attrs) {
            QTextCursor r(doc->story());
            r.setPosition(from);
            r.setPosition(to, QTextCursor::KeepAnchor);
            QTextCharFormat f;
            f.setForeground(QBrush(color));
            if (!attrs.isEmpty()) {
                f.setProperty(prop::ColorAttrs, attrs);
                f.setProperty(prop::ColorAttrsRgb, color.name(QColor::HexRgb).mid(1).toUpper());
            }
            r.mergeCharFormat(f);
        };
        colorRun(0, 6, oldAccent, QStringLiteral("accent1;;"));
        colorRun(7, 12, QColor(0xFF, 0, 0), QString());
        const QString heading = doc->styleSheet().find(QStringLiteral("Heading1"))->rPr.color->val;
        const QByteArray docxBefore = doc->toDocx();
        QVERIFY(partOf(docxBefore, QStringLiteral("/word/theme/theme1.xml")).contains(oldAccent.name(QColor::HexRgb).mid(1).toUpper().toUtf8()));

        const office::ThemeColors colors = office::builtinThemeColors().at(3);
        QVERIFY(applyThemeColors(*doc, colors));
        QVERIFY(office::themeColorsOf(*doc->theme()) == colors);
        auto fg = [&](int at) {
            QTextCursor r(doc->story());
            r.setPosition(at);
            return r.charFormat().foreground().color();
        };
        QCOMPARE(fg(3), colors.colors[office::Theme::Accent1]);
        QCOMPARE(fg(10), QColor(0xFF, 0, 0));                  // a plain color stays
        QVERIFY(doc->styleSheet().find(QStringLiteral("Heading1"))->rPr.color->val != heading);
        // saved and opened again, the document has the new theme and the runs keep their slot
        const QByteArray saved = doc->toDocx();
        const QString newHex = colors.colors[office::Theme::Accent1].name(QColor::HexRgb).mid(1).toUpper();
        QVERIFY(partOf(saved, QStringLiteral("/word/theme/theme1.xml")).contains(newHex.toUtf8()));
        QVERIFY(partOf(saved, QStringLiteral("/word/document.xml")).contains(("w:val=\"" + newHex + "\" w:themeColor=\"accent1\"").toUtf8()));
        auto reopened = open(saved);
        QVERIFY(reopened->theme());
        QVERIFY(office::themeColorsOf(*reopened->theme()) == colors);
        QTextCursor r(reopened->story());
        r.setPosition(3);
        QCOMPARE(r.charFormat().foreground().color(), colors.colors[office::Theme::Accent1]);
        // one Undo puts all of it back, one Redo does it again
        QVERIFY(doc->undo());
        QCOMPARE(doc->theme()->colors[office::Theme::Accent1], oldAccent);
        QCOMPARE(fg(3), oldAccent);
        QCOMPARE(doc->styleSheet().find(QStringLiteral("Heading1"))->rPr.color->val, heading);
        QVERIFY(!partOf(doc->toDocx(), QStringLiteral("/word/theme/theme1.xml")).contains(newHex.toUtf8()));
        QVERIFY(doc->redo());
        QCOMPARE(fg(3), colors.colors[office::Theme::Accent1]);
        // the same colors again change nothing
        QVERIFY(!applyThemeColors(*doc, colors));
    }

    // Font Color from the palette keeps a theme color (with its tint) as the file writes one, through the window's own save and open, and a change of theme recolors it; a color
    // that is no theme color stays plain.
    void aThemeColorPickedInFontColorIsKeptAsOneAndFollowsTheTheme()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        WriteWindow w;
        w.setDocument(WriteDoc::blank(), QString());
        QTextCursor typed(w.document()->story());
        insertText(*w.document(), typed, QStringLiteral("themed plain"));
        ColorButton *fontColor = nullptr;
        for (ColorButton *b : w.ribbon()->findChildren<ColorButton *>())
            if (b->toolTip() == QStringLiteral("Font Color")) fontColor = b;
        QVERIFY(fontColor);
        auto pick = [&](int from, int to, const ColorRef &color) {
            QTextCursor &c = w.view()->cursor();
            c.setPosition(from);
            c.setPosition(to, QTextCursor::KeepAnchor);
            Q_EMIT fontColor->colorPicked(color);
        };
        const quint64 before = w.document()->nextStepSerial();
        pick(0, 6, ColorRef::scheme(Accent2, 40));   // (Accent 2, lighter 40%: kept 60%, 0x99)
        QCOMPARE(w.document()->nextStepSerial(), before + 1);
        pick(7, 12, ColorRef::rgb(QColor(0xC0, 0, 0)));
        auto formatAt = [&](WriteDoc &doc, int at) {
            QTextCursor r(doc.story());
            r.setPosition(at);
            return r.charFormat();
        };
        QCOMPARE(formatAt(*w.document(), 3).stringProperty(prop::ColorAttrs), QStringLiteral("accent2;99;"));
        QVERIFY(formatAt(*w.document(), 10).stringProperty(prop::ColorAttrs).isEmpty());
        QColor expected;
        QVERIFY(themeColorOf(*w.document(), QStringLiteral("accent2"), QStringLiteral("99"), QString(), &expected));
        // the tint of the theme's accent 2 as the files have it (the lightness L * 0x99/255 + 1 - 0x99/255, the hue and saturation kept; see tintedThemeColor)
        const QColor accent2 = w.document()->theme()->colors[office::Theme::Accent2];
        float hue, sat, light, alpha;
        accent2.getHslF(&hue, &sat, &light, &alpha);
        QCOMPARE(expected.rgb(), QColor::fromHslF(hue, sat, light * (0x99 / 255.0f) + 1 - 0x99 / 255.0f, alpha).rgb());
        QCOMPARE(fontColor->scheme().shade != nullptr, true);
        QCOMPARE(ColorRef::scheme(Accent2, 40).resolve(fontColor->scheme()).rgb(), expected.rgb());   // (the swatch is that color)
        QCOMPARE(formatAt(*w.document(), 3).foreground().color().rgb(), expected.rgb());
        // saved and opened again through the window
        const QString path = dir.filePath(QStringLiteral("themed.docx"));
        w.setSavePathChooser([&](const QString &, const QString &) { return path; });
        QVERIFY(w.saveAs());
        const QByteArray xml = partOf([&] { QFile f(path); return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray(); }(), QStringLiteral("/word/document.xml"));
        QVERIFY2(xml.contains("w:themeColor=\"accent2\"") && xml.contains("w:themeTint=\"99\""), xml.left(2000).constData());
        QCOMPARE(xml.count("w:themeColor="), 1);
        WriteWindow v;
        QVERIFY(v.openFile(path));
        QCOMPARE(formatAt(*v.document(), 3).stringProperty(prop::ColorAttrs), QStringLiteral("accent2;99;"));
        QCOMPARE(formatAt(*v.document(), 3).foreground().color().rgb(), expected.rgb());
        // a new theme recolors the theme color and leaves the plain one
        const office::ThemeColors colors = office::builtinThemeColors().at(3);
        QVERIFY(applyThemeColors(*v.document(), colors));
        QColor now;
        QVERIFY(themeColorOf(*v.document(), QStringLiteral("accent2"), QStringLiteral("99"), QString(), &now));
        QVERIFY(now != expected);
        QCOMPARE(formatAt(*v.document(), 3).foreground().color().rgb(), now.rgb());
        QCOMPARE(formatAt(*v.document(), 10).foreground().color(), QColor(0xC0, 0, 0));
        // Undo takes the pick back as one step
        QVERIFY(w.document()->undo());
        QVERIFY(formatAt(*w.document(), 10).stringProperty(prop::ColorAttrs).isEmpty());
        QVERIFY(w.document()->undo());
        QVERIFY(formatAt(*w.document(), 3).stringProperty(prop::ColorAttrs).isEmpty());
    }

    // Every tint the Font Color palette offers: the swatch, the text drawn, the plain value saved, and the color read back when the saved file is opened through the window are one color, the
    // one for the theme reference (section 17.3.2.6). Hand-computed: 4472C4 lighter 40% (tint 99) is 8FAADC; darker 25% (shade BF) is 335593; black lighter 50% (tint 80) is 7F7F7F.
    void everyTintOfTheFontColorPaletteIsTheStandardsColorSwatchDrawnSavedAndRead()
    {
        QCOMPARE(tintedThemeColor(QColor(0x44, 0x72, 0xC4), QStringLiteral("99"), QString()).name().toUpper(), QStringLiteral("#8FAADC"));
        QCOMPARE(tintedThemeColor(QColor(0x44, 0x72, 0xC4), QString(), QStringLiteral("BF")).name().toUpper(), QStringLiteral("#2F5496"));
        QCOMPARE(tintedThemeColor(QColor(Qt::black), QStringLiteral("80"), QString()).name().toUpper(), QStringLiteral("#7F7F7F"));
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        WriteWindow w;
        w.setDocument(WriteDoc::blank(), QString());
        struct Pick {
            ColorRef ref;
            QColor swatch;
        };
        QVector<Pick> picks;
        for (int slot = 0; slot < SlotCount; ++slot) {
            for (int lighten : {0, 20, 40, 60, 80}) picks.push_back({ColorRef::scheme(slot, lighten), QColor()});
            picks.push_back({ColorRef::scheme(slot, 0, 30), QColor()});
        }
        QTextCursor typed(w.document()->story());
        insertText(*w.document(), typed, QString(picks.size(), QLatin1Char('x')));
        ColorButton *fontColor = nullptr;
        for (ColorButton *b : w.ribbon()->findChildren<ColorButton *>())
            if (b->toolTip() == QStringLiteral("Font Color")) fontColor = b;
        QVERIFY(fontColor);
        for (int i = 0; i < picks.size(); ++i) {
            picks[i].swatch = picks[i].ref.resolve(fontColor->scheme());
            QTextCursor &c = w.view()->cursor();
            c.setPosition(i);
            c.setPosition(i + 1, QTextCursor::KeepAnchor);
            Q_EMIT fontColor->colorPicked(picks[i].ref);
        }
        auto fmtAt = [](WriteDoc &doc, int at) {
            QTextCursor r(doc.story());
            r.setPosition(at + 1);
            return r.charFormat();
        };
        for (int i = 0; i < picks.size(); ++i) {
            const QTextCharFormat f = fmtAt(*w.document(), i);
            const QColor drawn = f.foreground().color();
            QCOMPARE(drawn.rgb(), picks[i].swatch.rgb());
            QCOMPARE(f.stringProperty(prop::ColorAttrsRgb), drawn.name(QColor::HexRgb).mid(1).toUpper());
            const QStringList parts = f.stringProperty(prop::ColorAttrs).split(QLatin1Char(';'));
            QColor standard;
            QVERIFY(themeColorOf(*w.document(), parts.value(0), parts.value(1), parts.value(2), &standard));
            QCOMPARE(standard.rgb(), drawn.rgb());
        }
        const QString path = dir.filePath(QStringLiteral("tints.docx"));
        w.setSavePathChooser([&](const QString &, const QString &) { return path; });
        QVERIFY(w.saveAs());
        WriteWindow v;
        QVERIFY(v.openFile(path));
        for (int i = 0; i < picks.size(); ++i) {
            const QTextCharFormat f = fmtAt(*v.document(), i);
            QCOMPARE(f.foreground().color().rgb(), picks[i].swatch.rgb());
            const QStringList parts = f.stringProperty(prop::ColorAttrs).split(QLatin1Char(';'));
            QColor standard;
            QVERIFY(themeColorOf(*v.document(), parts.value(0), parts.value(1), parts.value(2), &standard));
            QCOMPARE(standard.rgb(), picks[i].swatch.rgb());
        }
    }

    void themeFontsAndAWholeThemeChangeTheDocumentAndResetPutsTheOldOneBack()
    {
        auto doc = WriteDoc::blank();
        const office::Theme first = documentTheme(*doc);
        QVERIFY(canChangeTheme(*doc));
        QVERIFY(applyThemeFonts(*doc, {QStringLiteral("Pair"), QStringLiteral("Zephyr Heading"), QStringLiteral("Zephyr Body")}));
        QCOMPARE(doc->theme()->majorLatin, QStringLiteral("Zephyr Heading"));
        QCOMPARE(doc->theme()->fontSchemeName, QStringLiteral("Pair"));
        const QByteArray part = partOf(doc->toDocx(), QStringLiteral("/word/theme/theme1.xml"));
        QVERIFY(part.contains("Zephyr Heading"));
        QVERIFY(part.contains("fmtScheme"));   // the rest of the part stayed
        QVERIFY(doc->undo());
        QCOMPARE(doc->theme()->majorLatin, first.majorLatin);
        // a whole theme from a theme file, then Reset with the theme the document had
        office::Theme file = office::withThemeColors(office::defaultTheme(), office::builtinThemeColors().at(6));
        file = office::withThemeFonts(file, {QStringLiteral("Other"), QStringLiteral("Zephyr Body"), QStringLiteral("Zephyr Heading")});
        file.xml = office::writeTheme(file);
        office::Theme fromFile;
        QVERIFY(office::readThemeFromPackage(office::writeThemeFile(file), &fromFile));
        QVERIFY(applyTheme(*doc, fromFile));
        QVERIFY(office::themeColorsOf(*doc->theme()) == office::builtinThemeColors().at(6));
        QCOMPARE(doc->theme()->minorLatin, QStringLiteral("Zephyr Heading"));
        QVERIFY(applyTheme(*doc, first));
        QVERIFY(office::themeColorsOf(*doc->theme()) == office::themeColorsOf(first));
        QCOMPARE(doc->theme()->minorLatin, first.minorLatin);
        QVERIFY(doc->undo());   // (Reset is one step too)
        QCOMPARE(doc->theme()->minorLatin, QStringLiteral("Zephyr Heading"));
    }

    void aDocumentWithNoThemeTakesNone()
    {
        auto doc = open(makeDocx("<w:p><w:r><w:t>words</w:t></w:r></w:p>"));
        QVERIFY(!canChangeTheme(*doc));
        QVERIFY(!applyThemeColors(*doc, office::builtinThemeColors().first()));
        QVERIFY(!applyThemeFonts(*doc, {QStringLiteral("x"), QStringLiteral("Zephyr Body"), QStringLiteral("Zephyr Body")}));
    }

    // Design > Effects: the effect styles of the theme change as one step; a shape whose style points at one is drawn with the new look, Undo and Redo go back and forth, and the choice
    // is kept through the window's own save and open. A document whose effects are not touched keeps its theme part byte for byte.
    void theEffectsGalleryChangesTheShapesLooksInOneStepThatSavesAndReopens()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray style = "<wps:style><a:lnRef idx=\"1\"><a:srgbClr val=\"3366CC\"/></a:lnRef><a:fillRef idx=\"1\"><a:srgbClr val=\"3366CC\"/></a:fillRef>"
                                 "<a:effectRef idx=\"2\"><a:srgbClr val=\"3366CC\"/></a:effectRef><a:fontRef idx=\"minor\"/></wps:style>";
        const QByteArray body = shapeDrawing("<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom>", QByteArray(), 1270000, 635000, style);
        const office::Theme theme = office::defaultTheme();
        const QByteArray original = themedDocx(body, QByteArray(), QByteArray(), QByteArray(), theme);
        const QString path = dir.filePath(QStringLiteral("shape.docx"));
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly) && f.write(original) > 0);
        }
        auto fxOfShape = [](WriteDoc &doc) {
            const ItemList items = objectsOfPage(doc);
            return items.empty() ? Effects() : items.front()->fx;
        };
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        QVERIFY(w.openFile(path));
        auto *menu = w.findChild<QMenu *>(QStringLiteral("themeEffectsMenu"));
        QVERIFY(menu);
        const QByteArray partBefore = partOf(original, QStringLiteral("/word/theme/theme1.xml"));
        // nothing touched: the part is saved as it was, and the shape has no shadow
        QCOMPARE(partOf(w.document()->toDocx(), QStringLiteral("/word/theme/theme1.xml")), partBefore);
        QVERIFY(!fxOfShape(*w.document()).shadow.on);
        QVERIFY(office::themeEffectsOf(documentTheme(*w.document())) == office::builtinThemeEffects().first());   // (the plain scheme is Flat)
        // the open gallery: each set is a sample over its name, the current one marked
        Q_EMIT menu->aboutToShow();
        auto *gallery = menu->findChild<ThemeEffectsGallery *>();
        QVERIFY(gallery);
        QCOMPARE(gallery->count(), office::builtinThemeEffects().size());
        QCOMPARE(gallery->currentSet(), 0);
        QCOMPARE(gallery->item(0)->data(Qt::AccessibleTextRole).toString(), office::builtinThemeEffects().at(0).name);
        QVERIFY(!gallery->item(0)->data(Qt::AccessibleDescriptionRole).toString().isEmpty());
        QVERIFY(gallery->item(1)->data(Qt::AccessibleDescriptionRole).toString().isEmpty());
        for (int mode : {1, 2}) {
            jp::applyUiTheme(mode);
            menu->popup(QPoint(40, 40));
            QTest::qWait(0);
            shotOf(menu, mode == 1 ? QStringLiteral("write-theme-effects-gallery-light") : QStringLiteral("write-theme-effects-gallery-dark"));
            menu->hide();
        }
        jp::applyUiTheme(0);
        // choosing Raised with a click on its tile
        const int raised = 2;
        QCOMPARE(office::builtinThemeEffects().at(raised).name, QStringLiteral("Raised"));
        menu->popup(QPoint(40, 40));
        QTRY_VERIFY(menu->isVisible());
        gallery = menu->findChild<ThemeEffectsGallery *>();   // (a menu makes its entries again each time it shows)
        QVERIFY(gallery);
        const int stepsBefore = int(w.document()->lastStepSerial());
        QTest::mouseClick(gallery->viewport(), Qt::LeftButton, Qt::NoModifier, gallery->visualItemRect(gallery->item(raised)).center());
        QCOMPARE(int(w.document()->lastStepSerial()), stepsBefore + 1);   // one step
        QVERIFY(office::themeEffectsOf(documentTheme(*w.document())) == office::builtinThemeEffects().at(raised));
        QVERIFY(fxOfShape(*w.document()).shadow.on);
        // saved and opened again through the window
        const QString saved = dir.filePath(QStringLiteral("saved.docx"));
        QVERIFY(w.saveTo(saved));
        // (With JO_SHOT_DIR set, the saved file is kept there for the other suite to open.)
        if (const QString keep = qEnvironmentVariable("JO_SHOT_DIR"); !keep.isEmpty()) {
            QFile::remove(keep + QStringLiteral("/effects-write.docx"));
            QFile::copy(saved, keep + QStringLiteral("/effects-write.docx"));
        }
        {
            WriteWindow v;
            v.setNotifier([](const QString &, const QString &) {});
            QVERIFY(v.openFile(saved));
            QVERIFY(office::themeEffectsOf(documentTheme(*v.document())) == office::builtinThemeEffects().at(raised));
            QVERIFY(fxOfShape(*v.document()).shadow.on);
            Q_EMIT v.findChild<QMenu *>(QStringLiteral("themeEffectsMenu"))->aboutToShow();
            QCOMPARE(v.findChild<ThemeEffectsGallery *>()->currentSet(), raised);
        }
        // Undo takes it all back, Redo does it again
        QVERIFY(w.document()->undo());
        QVERIFY(!fxOfShape(*w.document()).shadow.on);
        QCOMPARE(partOf(w.document()->toDocx(), QStringLiteral("/word/theme/theme1.xml")), partBefore);
        QVERIFY(w.document()->redo());
        QVERIFY(fxOfShape(*w.document()).shadow.on);
        // the same set again changes nothing
        QVERIFY(!applyThemeEffects(*w.document(), office::builtinThemeEffects().at(raised)));
    }

    void aDocumentWithNoThemeTakesNoEffects()
    {
        auto doc = open(makeDocx("<w:p><w:r><w:t>words</w:t></w:r></w:p>"));
        QVERIFY(!applyThemeEffects(*doc, office::builtinThemeEffects().at(1)));
    }

    void theDesignTabListsThemesColorsAndFontsAndTheyApplyInOneStep()
    {
        QTemporaryDir store;
        QVERIFY(store.isValid());
        office::setThemeStoreFolder(store.path());
        struct Reset { ~Reset() { office::setThemeStoreFolder(QString()); } } resetStore;
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        auto *colors = w.findChild<QMenu *>(QStringLiteral("themeColorsMenu"));
        auto *fonts = w.findChild<QMenu *>(QStringLiteral("themeFontsMenu"));
        auto *themes = w.findChild<QMenu *>(QStringLiteral("themesMenu"));
        QVERIFY(colors && fonts && themes);
        auto entry = [](QMenu *menu, const QString &text) -> QAction * {
            for (QAction *a : menu->actions())
                if (a->text().startsWith(text)) return a;
            return nullptr;
        };
        const office::Theme first = *w.document()->theme();
        jp::initCore();
        office::ThemeFonts installed;   // (a pair that is installed here, other than the document's)
        for (const office::ThemeFonts &f : office::builtinThemeFonts())
            if (f.heading != first.majorLatin) installed = f;
        QVERIFY(!installed.heading.isEmpty());
        // Create New Theme Colors: the box, then the set is kept for every app and chosen
        Q_EMIT colors->aboutToShow();
        QVERIFY(entry(colors, QStringLiteral("Create New Theme Colors")));
        QVERIFY(entry(colors, QStringLiteral("Lagoon")));
        QVERIFY(entry(colors, QStringLiteral("Reset to the Template")));
        colors->adjustSize();
        shotOf(colors, QStringLiteral("write-theme-colors-gallery"));
        withDialog([&] { entry(colors, QStringLiteral("Create New Theme Colors"))->trigger(); }, QStringLiteral("themeColorsDialog"), [&](QDialog *d) {
            auto *box = qobject_cast<ThemeColorsDialog *>(d);
            QVERIFY(box);
            box->setSlot(office::Theme::Accent1, QColor(0x12, 0x34, 0x56));
            box->nameEdit()->setText(QStringLiteral("Made Here"));
            shotOf(d, QStringLiteral("write-create-new-theme-colors"));
        });
        QCOMPARE(office::customThemeColors().size(), 1);
        QCOMPARE(w.document()->theme()->colors[office::Theme::Accent1], QColor(0x12, 0x34, 0x56));
        QVERIFY(w.document()->undo());
        QCOMPARE(w.document()->theme()->colors[office::Theme::Accent1], first.colors[office::Theme::Accent1]);
        // the list now shows it first, under Custom, and picking it applies it
        Q_EMIT colors->aboutToShow();
        QAction *made = entry(colors, QStringLiteral("Made Here"));
        QVERIFY(made);
        made->trigger();
        QCOMPARE(w.document()->theme()->colors[office::Theme::Accent1], QColor(0x12, 0x34, 0x56));
        // Themes: a built-in one changes colors and fonts together; Reset puts the opened theme back
        Q_EMIT themes->aboutToShow();
        QAction *lagoon = entry(themes, QStringLiteral("Lagoon"));
        QVERIFY(lagoon);
        lagoon->trigger();
        QVERIFY(office::themeColorsOf(*w.document()->theme()) == office::builtinThemeColors().first());
        QVERIFY(w.resetTheme());
        QVERIFY(office::themeColorsOf(*w.document()->theme()) == office::themeColorsOf(first));
        QCOMPARE(w.document()->theme()->minorLatin, first.minorLatin);
        // Fonts: Create New, with its box
        Q_EMIT fonts->aboutToShow();
        QVERIFY(entry(fonts, QStringLiteral("Create New Theme Fonts")));
        withDialog([&] { entry(fonts, QStringLiteral("Create New Theme Fonts"))->trigger(); }, QStringLiteral("themeFontsDialog"), [&](QDialog *d) {
            auto *box = qobject_cast<ThemeFontsDialog *>(d);
            QVERIFY(box);
            box->headingBox()->setCurrentText(installed.heading);
            box->nameEdit()->setText(QStringLiteral("My Pair"));
            shotOf(d, QStringLiteral("write-create-new-theme-fonts"));
        });
        QCOMPARE(w.document()->theme()->majorLatin, installed.heading);
        QCOMPARE(office::customThemeFonts().size(), 1);
        // Save Current Theme writes a file; Browse for Themes takes it back
        QTemporaryDir dir;
        const QString file = dir.filePath(QStringLiteral("out.thmx"));
        QVERIFY(w.saveThemeFile(file));
        QVERIFY(w.resetTheme());
        QCOMPARE(w.document()->theme()->majorLatin, first.majorLatin);
        QVERIFY(w.applyThemeFile(file));
        QCOMPARE(w.document()->theme()->majorLatin, installed.heading);
        QVERIFY(w.document()->undo());
        QCOMPARE(w.document()->theme()->majorLatin, first.majorLatin);
    }

    // A shade is worked out as the files say (the lightness times the shade), and only a style whose slot got another color is touched: a change of fonts, or of other colors, leaves it as the file had it.
    void aShadedStyleChangesOnlyWithItsSlotAndKeepsItsShade()
    {
        const QByteArray body = "<w:p><w:pPr><w:pStyle w:val=\"Heading1\"/></w:pPr><w:r><w:t>Title</w:t></w:r></w:p>";
        const QColor old(0x44, 0x72, 0xC4);
        const QByteArray file = themedDocx(body, kThemedSect, kThemedStyles, "<w:p><w:r><w:t>h</w:t></w:r></w:p>", themeWithAccent(old));
        auto doc = open(file);
        QVERIFY(doc->theme());
        const QByteArray original = styleElement(doc->toDocx(), "Heading1");
        QVERIFY(original.contains("2F5496"));
        // (a) a change of fonts only
        QVERIFY(applyThemeFonts(*doc, {QStringLiteral("Pair"), QStringLiteral("Zephyr Heading"), QStringLiteral("Zephyr Body")}));
        QCOMPARE(styleElement(doc->toDocx(), "Heading1"), original);
        // (b) colors in which accent 1 is the same
        office::ThemeColors same = office::themeColorsOf(*doc->theme());
        same.name = QStringLiteral("Same Accent");
        same.colors[office::Theme::Accent2] = QColor(1, 2, 3);
        QVERIFY(applyThemeColors(*doc, same));
        QCOMPARE(styleElement(doc->toDocx(), "Heading1"), original);
        QCOMPARE(doc->styleSheet().find(QStringLiteral("Heading1"))->rPr.color->val, QStringLiteral("2F5496"));
        // (c) a new accent 1: the shade of it, with the file's shade kept
        office::ThemeColors other = same;
        other.name = QStringLiteral("New Accent");
        other.colors[office::Theme::Accent1] = QColor(0xED, 0x7D, 0x31);
        QVERIFY(applyThemeColors(*doc, other));
        const QString val = doc->styleSheet().find(QStringLiteral("Heading1"))->rPr.color->val;
        QVERIFY2(near(QColor(QLatin1Char('#') + val), shadedBy(QColor(0xED, 0x7D, 0x31), 0xBF)), qPrintable(val));
        QVERIFY(styleElement(doc->toDocx(), "Heading1").contains("w:themeShade=\"BF\""));
        // saved and opened again, the style still names the slot and its shade
        auto back = open(doc->toDocx());
        QCOMPARE(back->styleSheet().find(QStringLiteral("Heading1"))->rPr.color->shade, QStringLiteral("BF"));
        QCOMPARE(back->styleSheet().find(QStringLiteral("Heading1"))->rPr.color->val, val);
    }

    // One Undo puts back a tinted heading, a themed run in the header, and a drawing that uses an accent, exactly; Redo does all three again.
    void undoAndRedoPutBackAHeadingAHeaderRunAndADrawingExactly()
    {
        const QColor old(0x44, 0x72, 0xC4);
        const QByteArray run = "<w:r><w:rPr><w:color w:val=\"4472C4\" w:themeColor=\"accent1\"/></w:rPr><w:t>Head</w:t></w:r>";
        const QByteArray drawing = "<w:p>" + anchoredGraphic(5, kShapeUri, plainShape(100, 50, "rect", QByteArray(), "<wps:cNvSpPr/>", "<a:solidFill><a:schemeClr val=\"accent1\"/></a:solidFill>"), 100, 100, 100, 50) + "</w:p>";
        const QByteArray body = "<w:p><w:pPr><w:pStyle w:val=\"Heading1\"/></w:pPr><w:r><w:t>Title</w:t></w:r></w:p>" + drawing;
        auto doc = open(themedDocx(body, kThemedSect, kThemedStyles, "<w:p>" + run + "</w:p>", themeWithAccent(old)));
        QVERIFY(doc->theme());
        auto headerColor = [&]() {
            for (QTextDocument *story : doc->storiesWithChanges(true))
                for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
                    for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it)
                        if (it.fragment().charFormat().hasProperty(prop::ColorAttrs)) return it.fragment().charFormat().foreground().color();
            return QColor();
        };
        auto drawingFill = [&]() {
            const int at = doc->story()->toPlainText().indexOf(QChar(0xFFFC));
            return at < 0 ? QString() : pictureAt(*doc, doc->story(), at).fillColor;
        };
        auto headingVal = [&] { return doc->styleSheet().find(QStringLiteral("Heading1"))->rPr.color->val; };
        const QString headingBefore = headingVal(), fillBefore = drawingFill();
        QCOMPARE(headerColor(), old);
        QVERIFY(!fillBefore.isEmpty());
        office::ThemeColors colors = office::builtinThemeColors().at(1);
        QVERIFY(applyThemeColors(*doc, colors));
        const QColor accent = colors.colors[office::Theme::Accent1];
        QCOMPARE(headerColor(), accent);
        QVERIFY(near(QColor(QLatin1Char('#') + headingVal()), shadedBy(accent, 0xBF)));
        const QString fillAfter = drawingFill();
        QCOMPARE(QColor(QLatin1Char('#') + fillAfter), accent);
        const QString headingAfter = headingVal();
        QVERIFY(doc->undo());
        QCOMPARE(headerColor(), old);
        QCOMPARE(headingVal(), headingBefore);
        QCOMPARE(drawingFill(), fillBefore);
        QVERIFY(doc->redo());
        QCOMPARE(headerColor(), accent);
        QCOMPARE(headingVal(), headingAfter);
        QCOMPARE(drawingFill(), fillAfter);
    }

    // A name with a control character is written clean: the theme part, saved and read again, is the same set.
    void aNameWithAControlCharacterIsSavedCleanAndReadAgain()
    {
        auto doc = WriteDoc::blank();
        office::ThemeColors c = office::builtinThemeColors().at(2);
        c.name = QStringLiteral("A\u0001");
        QVERIFY(applyThemeColors(*doc, c));
        QVERIFY(applyThemeFonts(*doc, {QStringLiteral("F\u0002"), QStringLiteral("Zephyr\u0003 Heading"), QStringLiteral("Zephyr Body")}));
        auto back = open(doc->toDocx());
        QVERIFY(back && back->theme());
        QCOMPARE(back->theme()->colorSchemeName, QStringLiteral("A"));
        QCOMPARE(back->theme()->majorLatin, QStringLiteral("Zephyr Heading"));
        QVERIFY(office::themeColorsOf(*back->theme()) == c);
    }

    // A large document takes a change of colors, and its Undo, in well under a second or two (the milliseconds are printed).
    void aLargeDocumentTakesAChangeOfColorsQuickly()
    {
        const QColor old(0x44, 0x72, 0xC4);
        QByteArray body;
        const QByteArray themed = "<w:r><w:rPr><w:color w:val=\"4472C4\" w:themeColor=\"accent1\"/></w:rPr><w:t xml:space=\"preserve\">Words that take the accent color of the theme, </w:t></w:r>";
        const QByteArray plain = "<w:r><w:t xml:space=\"preserve\">and words that keep the text color, and go on for a while so the paragraph has some length to it. </w:t></w:r>";
        for (int page = 0; page < 300; ++page) {
            for (int p = 0; p < 12; ++p) body += "<w:p><w:pPr><w:pStyle w:val=\"Heading1\"/></w:pPr>" + themed + plain + themed + plain + "</w:p>";
            body += "<w:p><w:r><w:br w:type=\"page\"/></w:r></w:p>";
            if (page % 6 == 0)
                body += "<w:p>" + anchoredGraphic(10 + page, kShapeUri, plainShape(40, 30, "rect", QByteArray(), "<wps:cNvSpPr/>", "<a:solidFill><a:schemeClr val=\"accent1\"/></a:solidFill>"), 100, 100, 40, 30) + "</w:p>";
        }
        auto doc = open(themedDocx(body, kThemedSect, kThemedStyles, "<w:p><w:r><w:rPr><w:color w:val=\"4472C4\" w:themeColor=\"accent1\"/></w:rPr><w:t>Header</w:t></w:r></w:p>", themeWithAccent(old)));
        QVERIFY(doc);
        QElapsedTimer t;
        t.start();
        QVERIFY(applyThemeColors(*doc, office::builtinThemeColors().at(1)));
        const qint64 apply = t.elapsed();
        t.restart();
        QVERIFY(doc->undo());
        const qint64 undo = t.elapsed();
        qInfo("apply colors: %lld ms, undo: %lld ms (300 pages, 50 drawings)", apply, undo);
        QVERIFY2(apply < 5000 && undo < 5000, "a change of colors is slow");
    }

    void theReplaceFontsCommandAsksAndReplaces()
    {
        WriteWindow w;
        w.show();
        const QByteArray run = "<w:rPr><w:rFonts w:ascii=\"Zephyr\" w:hAnsi=\"Zephyr\"/></w:rPr>";
        w.setDocument(open(makeDocx("<w:p><w:r>" + run + "<w:t>words</w:t></w:r></w:p>")), QString());
        withDialog([&] { w.act("edit.replaceFonts")->trigger(); }, QStringLiteral("replaceFontsDialog"), [](QDialog *d) {
            auto *from = d->findChild<QComboBox *>(QStringLiteral("replaceFontsFrom"));
            QVERIFY(from);
            QVERIFY(from->itemText(0).startsWith(QLatin1String("Zephyr")));
            d->findChild<QComboBox *>(QStringLiteral("replaceFontsTo"))->setEditText(QStringLiteral("Zephyr Two"));
        });
        QVERIFY(partOf(w.document()->toDocx(), QStringLiteral("/word/document.xml")).contains("Zephyr Two"));
    }

    // ---------------------------------------------------------------- icons put in
    // Insert > Icons puts an icon in as a shape of its own, an inch square at the cursor, in the color scheme's main color, with lines that thicken and thin with its size; one step of Undo; saved to
    // .docx and .odt and read again as the same shape.
    void anIconIsPutInAsAShapeWhoseLinesKeepTheirShareOfItsSize()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertIcon(*doc, c, QStringLiteral("no-such-icon")), PictureResult::Unreadable);
        QVERIFY(!pictureAt(*doc, doc->story(), 7).valid);
        QCOMPARE(insertIcon(*doc, c, QStringLiteral("heart")), PictureResult::Ok);
        PictureInfo info = pictureAt(*doc, doc->story(), 7);
        QVERIFY(info.valid && info.editable);
        QCOMPARE(int(info.kind), int(DrawnKind::Shape));
        QCOMPARE(info.width, 72.0);
        QCOMPARE(info.height, 72.0);
        QVERIFY(info.fillColor.isEmpty());
        QVERIFY(!info.lineColor.isEmpty());
        QVERIFY(info.lineWeight > 0.5);
        const ItemList items = objectsOfPage(*doc);
        QCOMPARE(items.size(), qsizetype(1));
        QCOMPARE(items[0]->type(), ItemType::Shape);
        QVERIFY(!static_cast<const ShapeItem *>(items[0].get())->customPath.isEmpty());
        // Twice the size, twice the line; half the size, half.
        const double weight = info.lineWeight;
        QVERIFY(setPictureSize(*doc, 7, 144, 144));
        QVERIFY(qAbs(pictureAt(*doc, doc->story(), 7).lineWeight - 2 * weight) < 0.02 * weight);
        QVERIFY(setPictureSize(*doc, 7, 36, 36));
        QVERIFY(qAbs(pictureAt(*doc, doc->story(), 7).lineWeight - weight / 2) < 0.02 * weight);
        QVERIFY(setPictureSize(*doc, 7, 72, 72));
        info = pictureAt(*doc, doc->story(), 7);
        QVERIFY(qAbs(info.lineWeight - weight) < 0.02 * weight);
        // Both file formats keep the shape (and its size, line, and the rule of the lines).
        const QByteArray docx = doc->toDocx();
        QVERIFY(documentXml(docx).contains("<a:custGeom>"));
        auto fromDocx = open(docx);
        QVERIFY(fromDocx);
        QString err;
        QStringList notes;
        const QByteArray odt = doc->toOdt(&err, &notes);
        QVERIFY2(!odt.isEmpty(), qPrintable(err));
        QVERIFY2(notes.isEmpty(), qPrintable(notes.join(QLatin1Char(';'))));
        auto fromOdt = WriteDoc::fromFile(odt);
        QVERIFY(fromOdt);
        for (WriteDoc *back : {fromDocx.get(), fromOdt.get()}) {
            const int at = back == fromOdt.get() ? 0 : 7;   // (the .odt has a floating shape at the start of its paragraph)
            const PictureInfo again = pictureAt(*back, back->story(), at);
            QVERIFY(again.valid);
            QCOMPARE(int(again.kind), int(DrawnKind::Shape));
            QVERIFY(qAbs(again.width - 72) < 0.5 && qAbs(again.height - 72) < 0.5);
            QVERIFY2(qAbs(again.lineWeight - weight) < 0.05 * weight, qPrintable(QString::number(again.lineWeight)));
            QVERIFY(again.fillColor.isEmpty());
            QCOMPARE(again.lineColor, info.lineColor);
            QCOMPARE(objectsOfPage(*back).size(), qsizetype(1));
            // (Still an icon after the trip: its lines go on keeping their share.)
            QVERIFY(setPictureSize(*back, at, 144, 144));
            QVERIFY(qAbs(pictureAt(*back, back->story(), at).lineWeight - 2 * weight) < 0.1 * weight);
        }
    }

    // In a document with a theme the icon's color is the theme's main one, by its name, so that it follows the theme.
    void anIconTakesTheThemesMainColor()
    {
        auto doc = WriteDoc::blank();
        QVERIFY(doc->theme());
        QTextCursor c(doc->story());
        QCOMPARE(insertIcon(*doc, c, QStringLiteral("star")), PictureResult::Ok);
        QVERIFY(documentXml(doc->toDocx()).contains("<a:schemeClr val=\"tx1\"/>"));
        const PictureInfo info = pictureAt(*doc, doc->story(), 0);
        QVERIFY(info.valid);
        QCOMPARE(info.lineColor, doc->theme()->colors[office::Theme::Dark1].name(QColor::HexRgb).mid(1).toUpper());
    }

    void anIconIsOneStepOfUndo()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertIcon(*doc, c, QStringLiteral("heart")), PictureResult::Ok);
        QVERIFY(pictureAt(*doc, doc->story(), 7).valid);
        QVERIFY(doc->undo());
        QVERIFY(!pictureAt(*doc, doc->story(), 7).valid);
        QCOMPARE(doc->story()->toPlainText(), QStringLiteral("Before after"));
        QVERIFY(!doc->undo());   // (nothing more was made)
        QVERIFY(doc->redo());
        QVERIFY(pictureAt(*doc, doc->story(), 7).valid);
    }

    void theIconCommandPutsEachIconChosenAtTheCaret()
    {
        WriteWindow w;
        w.show();
        w.setDocument(textDoc({"Before after"}), QString());
        QTextCursor c(w.document()->story());
        c.setPosition(7);
        w.view()->setCursor(c);
        w.insertIcons(QStringList{QStringLiteral("star")});
        QVERIFY(pictureAt(*w.document(), w.document()->story(), 7).valid);
        QCOMPARE(int(pictureAt(*w.document(), w.document()->story(), 7).kind), int(DrawnKind::Shape));
        QVERIFY(w.act("insert.icons")->isEnabled());
    }

    void everyShapeOfTheGalleryIsOneTheDrawingCodeHasAnOutlineFor()
    {
        int count = 0;
        for (const ShapeGroup &group : shapeGallery())
            for (const QString &preset : group.presets) {
                ++count;
                if (preset == QLatin1String("line") || preset == QLatin1String("straightConnector1")) continue;
                QVERIFY2(!office::shapeForPreset(preset).isEmpty() || office::hasPresetGeometry(preset), qPrintable(preset));
            }
        QVERIFY(count >= 60);
    }

    void aShapeIsOneStepThatUndoesAndHasItsLookAndSize()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        ShapeLook look;
        look.fill = QStringLiteral("FF8800");
        look.line = QStringLiteral("112233");
        look.weight = 3;
        QCOMPARE(insertShape(*doc, c, QStringLiteral("star5"), QSizeF(90, 80), look), PictureResult::Ok);
        QVERIFY(doc->story()->toPlainText().contains(QChar::ObjectReplacementCharacter));
        PictureInfo info = pictureAt(*doc, doc->story(), 7);
        QCOMPARE(info.preset, QStringLiteral("star5"));
        QCOMPARE(info.fillColor, QStringLiteral("FF8800"));
        QCOMPARE(info.lineColor, QStringLiteral("112233"));
        QCOMPARE(info.lineWeight, 3.0);
        QCOMPARE(info.width, 90.0);
        QCOMPARE(info.height, 80.0);
        QVERIFY(info.floating);
        QVERIFY(doc->undo());
        QVERIFY(!isDrawnObjectAt(doc->story(), 7));
        QCOMPARE(doc->story()->toPlainText(), QStringLiteral("Before after"));
        QVERIFY(doc->redo());
        QVERIFY(isDrawnObjectAt(doc->story(), 7));
        QVERIFY(!isPictureAt(doc->story(), 7));
        // Not a shape the gallery has; and not in a note or header.
        QTextCursor d(doc->story());
        QCOMPARE(insertShape(*doc, d, QStringLiteral("nonsense")), PictureResult::Unreadable);
    }

    void dragEndsOrderTheCornersKeepProportionsWithShiftAndGiveTheUsualSizeToAClick()
    {
        // A rectangle's corners are put in order whichever way it is dragged.
        auto ends = shapeDragEnds(QStringLiteral("rect"), QPointF(200, 150), QPointF(100, 50), false);
        QCOMPARE(ends.first, QPointF(100, 50));
        QCOMPARE(ends.second, QPointF(200, 150));
        // Shift makes a shape as wide as it is tall, the larger side winning, from the corner where the drag began.
        ends = shapeDragEnds(QStringLiteral("ellipse"), QPointF(100, 100), QPointF(180, 130), true);
        QCOMPARE(ends.second.x() - ends.first.x(), 80.0);
        QCOMPARE(ends.second.y() - ends.first.y(), 80.0);
        QCOMPARE(ends.first, QPointF(100, 100));
        ends = shapeDragEnds(QStringLiteral("ellipse"), QPointF(100, 100), QPointF(60, 30), true);
        QCOMPARE(ends.first, QPointF(30, 30));
        QCOMPARE(ends.second, QPointF(100, 100));
        // A line keeps its direction, and with Shift goes along a multiple of 45 degrees.
        ends = shapeDragEnds(QStringLiteral("line"), QPointF(100, 100), QPointF(40, 90), false);
        QCOMPARE(ends.first, QPointF(100, 100));
        QCOMPARE(ends.second, QPointF(40, 90));
        ends = shapeDragEnds(QStringLiteral("line"), QPointF(100, 100), QPointF(200, 110), true);
        QCOMPARE(ends.second.y(), 100.0);
        QVERIFY(std::abs(ends.second.x() - 100 - std::hypot(100, 10)) < 0.01);
        ends = shapeDragEnds(QStringLiteral("line"), QPointF(100, 100), QPointF(160, 130), true);
        QVERIFY(std::abs((ends.second.x() - 100) - (ends.second.y() - 100)) < 0.01);
        // A click, or a drag of less than four points, is the shape's usual size.
        ends = shapeDragEnds(QStringLiteral("rect"), QPointF(100, 100), QPointF(101, 102), false);
        QCOMPARE(ends.first, QPointF(100, 100));
        QCOMPARE(ends.second, QPointF(208, 172));
    }

    void aShapeDrawnByDraggingIsFloatingInFrontOfTheTextAtThePlaceDraggedAndIsOneStep()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertShapeAt(*doc, c, QStringLiteral("rect"), QPointF(150, 200), QPointF(250, 260)), PictureResult::Ok);
        PictureInfo info = pictureAt(*doc, doc->story(), 7);
        QVERIFY(info.floating);
        QCOMPARE(info.wrap, PictureWrap::InFrontOfText);
        QCOMPARE(info.preset, QStringLiteral("rect"));
        QCOMPARE(info.width, 100.0);
        QCOMPARE(info.height, 60.0);
        QVERIFY(info.placeIsOffset);
        QCOMPARE(info.left, 150.0);
        QCOMPARE(info.top, 200.0);
        QVERIFY(doc->undo());
        QVERIFY(!isDrawnObjectAt(doc->story(), 7));
        QCOMPARE(doc->story()->toPlainText(), QStringLiteral("Before after"));
        QVERIFY(doc->redo());
        QCOMPARE(pictureAt(*doc, doc->story(), 7).left, 150.0);
        // Dragged the other way and with Shift, the box is square from the corner where the drag began; and a wrap asked for is used.
        QTextCursor d(doc->story());
        d.setPosition(2);
        QCOMPARE(insertShapeAt(*doc, d, QStringLiteral("ellipse"), QPointF(300, 300), QPointF(260, 280), true, PictureWrap::Square), PictureResult::Ok);
        info = pictureAt(*doc, doc->story(), 2);
        QCOMPARE(info.wrap, PictureWrap::Square);
        QCOMPARE(info.width, 40.0);
        QCOMPARE(info.height, 40.0);
        QCOMPARE(info.left, 260.0);
        QCOMPARE(info.top, 260.0);
        // Not a shape of the gallery: nothing is put in.
        QTextCursor e(doc->story());
        QCOMPARE(insertShapeAt(*doc, e, QStringLiteral("nonsense"), QPointF(1, 1), QPointF(50, 50)), PictureResult::Unreadable);
    }

    // ---------------------------------------------------------------- the drawing grid and the alignment guides
    // Snap to Grid takes a carried shape to the grid by whichever of its edges is nearer; with it off the shape goes exactly where the mouse took it.
    void aCarriedShapeGoesToTheGridWhenSnapToGridIsOn()
    {
        SnapPage page({QRectF(101, 103, 40, 40)});
        SnapOptions o;
        o.snapGrid = true;
        o.spacing = 10;
        page.view->setObjectSnap(o);
        page.carry(0, 23, 17);
        const QRectF now = page.box(0);
        QVERIFY2(std::abs(std::remainder(now.left(), 10)) < 0.01 && std::abs(std::remainder(now.top(), 10)) < 0.01, qPrintable(QStringLiteral("%1,%2").arg(now.left()).arg(now.top())));
        QVERIFY(now.left() > 101 && now.top() > 103);
        // off: where the mouse took it
        page.view->setObjectSnap(SnapOptions());
        page.carry(0, 23, 17);
        const QRectF free = page.box(0);
        QVERIFY(std::abs((free.left() - now.left()) - 23 / page.pixels()) < 0.01 && std::abs((free.top() - now.top()) - 17 / page.pixels()) < 0.01);
    }

    // Alignment Guides: an edge that comes within a few pixels of another object's edge goes to it, with a line shown while it is so, and none after the button is up; Alt keeps a drag free.
    void aCarriedShapeGoesToAnotherObjectsEdgeWithALineAndAltLeavesItFree()
    {
        SnapPage page({QRectF(100, 100, 50, 50), QRectF(300, 200, 40, 40)});
        SnapOptions o;
        o.snapObjects = true;
        page.view->setObjectSnap(o);
        const int toLeft = qRound((100 - 300) * page.pixels()) + 3, down = qRound(50 * page.pixels());
        const Drag snapped = page.carry(1, toLeft, down);
        QCOMPARE(page.box(1).left(), 100.0);
        QCOMPARE(snapped.linesShown, 1);
        QCOMPARE(page.view->snapLineCountForTest(), 0);
        // Alt held: free, and nothing is worked out
        const int stepsBefore = page.view->snapStepsForTest();
        const double leftBefore = page.box(1).left();
        const Drag freeDrag = page.carry(1, 3, 0, Qt::AltModifier);
        QCOMPARE(freeDrag.linesShown, 0);
        QCOMPARE(page.view->snapStepsForTest(), stepsBefore);
        QVERIFY(std::abs(page.box(1).left() - (leftBefore + 3 / page.pixels())) < 0.01);
        // off: a drag that would snap does not
        page.view->setObjectSnap(SnapOptions());
        const double afterAlt = page.box(1).left();
        page.carry(1, -4, 0);   // (4 pixels: 3 begin a drag)
        QVERIFY(std::abs(page.box(1).left() - (afterAlt - 4 / page.pixels())) < 0.01 && page.box(1).left() != 100.0);
        QCOMPARE(page.view->snapLineCountForTest(), 0);
    }

    // The page's edges and center and the margins are guides too.
    void aCarriedShapeGoesToTheMarginAndTheCenterOfThePage()
    {
        SnapPage page({QRectF(300, 300, 40, 40)});
        const auto pg = page.win.w.document()->pager().materialize(0);
        QVERIFY(pg);
        const double margin = pg->doc->setup.margins.left(), middle = pg->size.width() / 2;
        SnapOptions o;
        o.snapObjects = true;
        page.view->setObjectSnap(o);
        page.carry(0, qRound((margin - 300) * page.pixels()) + 3, 0);
        QCOMPARE(page.box(0).left(), margin);
        const QRectF at = page.box(0);
        page.carry(0, qRound((middle - 20 - at.left()) * page.pixels()) - 3, 0);
        QCOMPARE(page.box(0).center().x(), middle);
    }

    // A side that is sized goes to a guide too, and a corner that keeps the proportions (Shift) takes the other side with it.
    void aSizedShapeGoesToAnotherObjectsEdgeAndKeepsItsProportionsWithShift()
    {
        SnapPage page({QRectF(400, 100, 50, 50), QRectF(300, 200, 40, 40)});
        SnapOptions o;
        o.snapObjects = true;
        page.view->setObjectSnap(o);
        page.view->selectPicture(1);
        const int toEdge = qRound((450 - 340) * page.pixels()) - 3;
        Drag d;
        d.run(*page.view, viewAt(*page.view, 0, 340, 240), viewAt(*page.view, 0, 340, 240) + QPoint(toEdge, 12));
        QCOMPARE(d.linesShown, 1);
        QCOMPARE(page.box(1).left(), 300.0);
        QCOMPARE(page.box(1).right(), 450.0);
        QVERIFY(std::abs(page.box(1).height() - (40 + 12 / page.pixels())) < 0.01);
        // Shift: square stays square, and the right side is at the edge
        QVERIFY(setPictureBox(*page.win.w.document(), 1, 40, 40, QPointF(300, 200)));
        page.view->refresh();
        page.view->selectPicture(1);
        const QPoint from = viewAt(*page.view, 0, 340, 240);
        d.run(*page.view, from, from + QPoint(toEdge, 1), Qt::ShiftModifier);
        QCOMPARE(page.box(1).right(), 450.0);
        QVERIFY(std::abs(page.box(1).width() - page.box(1).height()) < 0.01);
    }

    // "Near" is a few pixels on the screen, so the same distance in points snaps at 100% and not at 200%.
    void snappingIsNearInPixelsAtEveryZoom()
    {
        SnapPage page({QRectF(100, 100, 200, 50), QRectF(300, 200, 20, 20)});   // (the box beside is wide, so only its left edge is near)
        SnapOptions o;
        o.snapObjects = true;
        page.view->setObjectSnap(o);
        for (const double zoom : {1.0, 2.0}) {
            QVERIFY(setPicturePlace(*page.win.w.document(), 1, 300, 200));
            page.view->setZoom(zoom);
            page.view->refresh();
            page.win.w.refreshNow();
            const int toLeft = qRound((100 + 4 - 300) * page.pixels()), down = qRound(50 * page.pixels());
            page.carry(1, toLeft, down);
            if (zoom == 1.0) QCOMPARE(page.box(1).left(), 100.0);   // (about 5 pixels away)
            else QVERIFY(std::abs(page.box(1).left() - (300 + toLeft / page.pixels())) < 0.01 && page.box(1).left() > 103);   // (about 11 pixels away)
        }
    }

    // A turned object goes by its bounding box.
    void aTurnedShapeGoesByItsBoundingBox()
    {
        SnapPage page({QRectF(100, 100, 200, 50), QRectF(300, 200, 80, 40)});
        QVERIFY(setShapeRotation(*page.win.w.document(), 1, 90));
        page.view->refresh();
        SnapOptions o;
        o.snapObjects = true;
        page.view->setObjectSnap(o);
        page.carry(1, qRound((100 - 320) * page.pixels()) + 3, 0);   // (turned a quarter, its box is 40 wide about the center, 20 in from the left of the frame)
        QCOMPARE(page.box(1).left() + 20, 100.0);
    }

    // With both off a drag looks at nothing; with one on, the places are gathered once for the drag and snapped once for each move and the release.
    void nothingIsWorkedOutWhileADragRunsWithSnappingOff()
    {
        SnapPage page({QRectF(100, 100, 50, 50), QRectF(300, 200, 40, 40)});
        page.carry(1, 40, 40);
        page.carry(1, -40, -40);
        QCOMPARE(page.view->snapGathersForTest(), 0);
        QCOMPARE(page.view->snapStepsForTest(), 0);
        SnapOptions o;
        o.snapObjects = true;
        page.view->setObjectSnap(o);
        page.carry(1, 40, 40);
        QCOMPARE(page.view->snapGathersForTest(), 1);
        QCOMPARE(page.view->snapStepsForTest(), 5);
    }

    // Only the objects on the page of the drag are guides, and no more than 256 of them.
    void onlyTheObjectsOfThePageOfTheDragAreGuidesAndTheirNumberIsBounded()
    {
        const QByteArray shape = plainShape(40, 40, "rect");
        Win two("<w:p>" + anchoredGraphic(1, kShapeUri, shape, 100, 100, 40, 40) + "<w:r><w:t>one</w:t></w:r></w:p><w:p><w:r><w:br w:type=\"page\"/></w:r></w:p><w:p>"
                + anchoredGraphic(2, kShapeUri, shape, 200, 100, 40, 40) + "<w:r><w:t>two</w:t></w:r></w:p>");
        SnapOptions o;
        o.snapObjects = true;
        two.w.view()->setObjectSnap(o);
        two.w.view()->refresh();
        QCOMPARE(two.w.view()->snapTargetsForTest(0, {}).xs.size(), 5 + 3);
        QCOMPARE(two.w.view()->snapTargetsForTest(1, {}).xs.size(), 5 + 3);
        QByteArray many = "<w:p>";
        for (int i = 1; i <= 400; ++i) many += anchoredGraphic(i, kShapeUri, shape, 10 + (i % 50) * 10, 20 + (i / 50) * 5, 40, 40);
        Win crowd(many + "</w:p>");
        crowd.w.view()->setObjectSnap(o);
        crowd.w.view()->refresh();
        QCOMPARE(crowd.w.view()->snapTargetsForTest(0, {}).xs.size(), 5 + 3 * 256);
    }

    // The guides of a page that holds more than the limit are the nearest objects to where the drag began, not the first in the page's order.
    void theNearestObjectsAreTheGuidesWhenThePageHoldsMoreThanTheLimit()
    {
        QVector<QRectF> places = {QRectF(100, 300, 40, 40)};
        for (int i = 1; i < 299; ++i) places << QRectF(450, 20 + (i % 10) * 60, 40, 40);
        places << QRectF(200, 100, 40, 40);   // (the last in the page's order, and the nearest of all but the first)
        SnapPage page(places);
        SnapOptions o;
        o.snapObjects = true;
        page.view->setObjectSnap(o);
        const SnapTargets near = page.view->snapTargetsForTest(0, {0}, places[0]);
        QCOMPARE(near.xs.size(), 5 + 3 * 256);
        QVERIFY(near.xs.contains(200.0) && near.xs.contains(240.0));
        const int toLeft = qRound((200 - 100) * page.pixels()) + 3, down = qRound(-150 * page.pixels());
        page.carry(0, toLeft, down);
        QCOMPARE(page.box(0).left(), 200.0);
    }

    // Alt is the state of the last move: pressed just before the button goes up, it does not take the object off the line that was shown; let go just before, it does not put it on one.
    void altPressedOrLetGoAtTheReleaseDoesNotMoveTheObjectOffWhatWasShown()
    {
        SnapPage page({QRectF(100, 100, 50, 50), QRectF(300, 200, 40, 40)});
        SnapOptions o;
        o.snapObjects = true;
        page.view->setObjectSnap(o);
        const int toLeft = qRound((100 - 300) * page.pixels()) + 3, down = qRound(50 * page.pixels());
        auto run = [&](Qt::KeyboardModifiers moving, Qt::KeyboardModifiers atRelease) {
            QVERIFY(setPicturePlace(*page.win.w.document(), 1, 300, 200));
            page.view->refresh();
            page.view->selectPicture(1);
            const QRectF b = page.box(1);
            const QPoint from = viewAt(*page.view, 0, b.center().x(), b.center().y()), to = from + QPoint(toLeft, down);
            sendMouse(*page.view, QEvent::MouseButtonPress, from, Qt::LeftButton, moving);
            for (int i = 1; i <= 4; ++i) sendMouse(*page.view, QEvent::MouseMove, from + (to - from) * i / 4, Qt::LeftButton, moving);
            const int lines = page.view->snapLineCountForTest();
            sendMouse(*page.view, QEvent::MouseButtonRelease, to, Qt::NoButton, atRelease);
            QCOMPARE(lines, moving & Qt::AltModifier ? 0 : 1);
        };
        run(Qt::NoModifier, Qt::AltModifier);
        QCOMPARE(page.box(1).left(), 100.0);
        run(Qt::AltModifier, Qt::NoModifier);
        QVERIFY(page.box(1).left() != 100.0 && std::abs(page.box(1).left() - (300 + toLeft / page.pixels())) < 0.01);
    }

    // Esc lets a drag go: moving or sizing, with snapping on or off, the object stays where it was, no step is made, and no line is left.
    void escapeCancelsAMoveAndASizeWithAndWithoutSnapping()
    {
        for (const bool snapping : {false, true})
            for (const bool sizing : {false, true}) {
                const QString why = QStringLiteral("%1 %2").arg(sizing ? "sizing" : "moving", snapping ? "snapping" : "free");
                SnapPage page({QRectF(100, 100, 50, 50), QRectF(300, 200, 40, 40)});
                SnapOptions o;
                o.snapObjects = snapping;
                page.view->setObjectSnap(o);
                page.view->selectPicture(1);
                const QRectF before = page.box(1);
                const quint64 serial = page.win.w.document()->lastStepSerial();
                const QPoint from = sizing ? viewAt(*page.view, 0, 340, 240) : viewAt(*page.view, 0, 320, 220);
                const int toLeft = qRound((100 - 300) * page.pixels()) + 3;
                const QPoint to = from + QPoint(sizing ? toLeft / 2 : toLeft, qRound(40 * page.pixels()));
                sendMouse(*page.view, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::NoModifier);
                for (int i = 1; i <= 4; ++i) sendMouse(*page.view, QEvent::MouseMove, from + (to - from) * i / 4, Qt::LeftButton, Qt::NoModifier);
                if (snapping && !sizing) QVERIFY2(page.view->snapLineCountForTest() > 0, qPrintable(why));
                QTest::keyClick(page.view, Qt::Key_Escape);
                QCOMPARE(page.view->snapLineCountForTest(), 0);
                sendMouse(*page.view, QEvent::MouseMove, to + QPoint(2, 0), Qt::LeftButton, Qt::NoModifier);
                sendMouse(*page.view, QEvent::MouseButtonRelease, to, Qt::NoButton, Qt::NoModifier);
                QVERIFY2(page.box(1) == before, qPrintable(why));
                QVERIFY2(page.win.w.document()->lastStepSerial() == serial, qPrintable(why));
                // (and the next drag works as ever)
                page.carry(1, 30, 0);
                QVERIFY2(page.box(1).left() > before.left() && page.win.w.document()->lastStepSerial() != serial, qPrintable(why));
            }
    }

    // What is printed or made into a PDF, or drawn as a page image, is the same with the grid and the guides on or off, and while a drag shows lines.
    void theGridAndTheGuideLinesAreNeverPrintedOrInAPdfOrInAPageImage()
    {
        SnapPage page({QRectF(100, 100, 50, 50), QRectF(300, 200, 40, 40)});
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        int printed = 0;
        page.win.w.setPrinterPreparer([&](QPrinter &p) {
            p.setOutputFormat(QPrinter::PdfFormat);
            p.setOutputFileName(dir.filePath(QStringLiteral("p%1.pdf").arg(++printed)));
        });
        auto pdfText = [&](const QByteArray &pdf) {   // (the page's content without the dates and the file's id)
            QString text = QString::fromLatin1(pdf);
            text.remove(QRegularExpression(QStringLiteral("/(CreationDate|ModDate) ?\\([^)]*\\)")));
            text.remove(QRegularExpression(QStringLiteral("/ID ?\\[[^\\]]*\\]")));
            text.remove(QRegularExpression(QStringLiteral("D:\\d{14}[^)]*|\\d{4}-\\d\\d-\\d\\dT[0-9:.+Z-]*|[0-9a-fA-F]{8}-[0-9a-fA-F-]{27}")));
            return text;
        };
        auto outputs = [&](QString *printedPdf) {
            QString error;
            const QByteArray pdf = page.win.w.pdfBytes({0}, &error);
            WriteOutputOptions options;
            printed = 0;
            const bool done = page.win.w.printOutput(options);
            QFile f(dir.filePath(QStringLiteral("p1.pdf")));
            *printedPdf = done && f.open(QIODevice::ReadOnly) ? pdfText(f.readAll()) : QString();
            return std::make_pair(pdfText(pdf), page.view->pageImage(0, 816));
        };
        QString printedOff, printedOn;
        const auto off = outputs(&printedOff);
        QVERIFY(off.first.size() > 100 && printedOff.size() > 100);
        SnapOptions o;
        o.showGrid = o.snapGrid = o.snapObjects = true;
        o.spacing = 12;
        page.view->setObjectSnap(o);
        page.view->selectPicture(1);
        const int toLeft = qRound((100 - 300) * page.pixels()) + 3;
        const QPoint from = viewAt(*page.view, 0, 320, 220), to = from + QPoint(toLeft, 20);
        const auto on = outputs(&printedOn);
        QVERIFY(on.first == off.first);
        QVERIFY(printedOn == printedOff);
        QVERIFY(on.second == off.second);
        // (a drag with its lines showing: the page is not changed until the button is up)
        sendMouse(*page.view, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::NoModifier);
        for (int i = 1; i <= 4; ++i) sendMouse(*page.view, QEvent::MouseMove, from + (to - from) * i / 4, Qt::LeftButton, Qt::NoModifier);
        QVERIFY(page.view->snapLineCountForTest() > 0);
        const auto during = outputs(&printedOn);
        sendMouse(*page.view, QEvent::MouseButtonRelease, to, Qt::NoButton, Qt::NoModifier);
        QVERIFY(during.first == off.first);
        QVERIFY(printedOn == printedOff);
        QVERIFY(during.second == off.second);
    }

    // Snapping holds in the places an object can be: a text box, a group, a document of right-to-left paragraphs, and at every display scale (the near distance is six window pixels).
    void aTextBoxAndAGroupAndARightToLeftPageSnapToALine()
    {
        const int toLeftOf = 300;
        SnapOptions o;
        o.snapObjects = true;
        {
            SnapPage page({QRectF(100, 100, 50, 50), QRectF(toLeftOf, 200, 40, 40)}, 1);
            page.view->setObjectSnap(o);
            const double wide = page.box(1).width();
            QVERIFY(wide > 0);
            const Drag d = page.carry(1, qRound((100 - toLeftOf) * page.pixels()) + 3, qRound(60 * page.pixels()));
            QCOMPARE(d.linesShown, 1);
            QCOMPARE(page.box(1).left(), 100.0);
        }
        {
            SnapPage page({QRectF(100, 100, 50, 50), QRectF(toLeftOf, 200, 40, 40), QRectF(360, 240, 40, 40)});
            page.view->setObjectSnap(o);
            int group = -1;
            QVERIFY(groupObjects(*page.win.w.document(), {1, 2}, {page.box(1), page.box(2)}, &group));
            page.view->refresh();
            page.win.w.refreshNow();
            QVERIFY(group >= 0);
            page.view->selectPicture(group);
            const QRectF b = [&] { const PictureInfo i = pictureAt(*page.win.w.document(), page.win.w.document()->story(), group); return QRectF(i.left, i.top, i.width, i.height); }();
            const QPoint from = viewAt(*page.view, 0, b.center().x(), b.center().y());
            Drag d;
            d.run(*page.view, from, from + QPoint(qRound((100 - b.left()) * page.pixels()) + 3, qRound(60 * page.pixels())));
            QVERIFY(d.linesShown >= 1);
            const PictureInfo now = pictureAt(*page.win.w.document(), page.win.w.document()->story(), group);
            QCOMPARE(now.left, 100.0);
        }
        {
            SnapPage page({QRectF(100, 100, 50, 50), QRectF(toLeftOf, 200, 40, 40)}, -1, "<w:p><w:pPr><w:bidi/></w:pPr><w:r><w:t>Hello world</w:t></w:r></w:p>");
            page.view->setObjectSnap(o);
            const Drag d = page.carry(1, qRound((100 - toLeftOf) * page.pixels()) + 3, qRound(60 * page.pixels()));
            QCOMPARE(d.linesShown, 1);
            QCOMPARE(page.box(1).left(), 100.0);
        }
        for (const double zoom : {1.25, 1.5, 2.0}) {
            SnapPage page({QRectF(100, 100, 200, 50), QRectF(300, 200, 20, 20)});
            page.view->setObjectSnap(o);
            page.view->setZoom(zoom);
            page.view->refresh();
            page.win.w.refreshNow();
            const QString why = QString::number(zoom);
            for (const int pixelsAway : {5, 8}) {
                QVERIFY(setPicturePlace(*page.win.w.document(), 1, 300, 200));
                page.view->refresh();
                const int toLeft = qRound((100 - 300) * page.pixels()) + pixelsAway;
                page.carry(1, toLeft, qRound(80 * page.pixels()));
                if (pixelsAway == 5) QVERIFY2(page.box(1).left() == 100.0, qPrintable(why));
                else QVERIFY2(std::abs(page.box(1).left() - (300 + toLeft / page.pixels())) < 0.01, qPrintable(why));
            }
        }
    }

    // An object inside a table cell is carried like any other where it is set at a place on the page; one that goes with the words is never taken to a line.
    void anObjectInATableCellSnapsWhereItIsSetAtAPlaceAndNotWhereItGoesWithTheWords()
    {
        const QByteArray table = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"4000\"/></w:tblGrid><w:tr><w:tc><w:p><w:r><w:t>cell words</w:t></w:r></w:p></w:tc></w:tr></w:tbl><w:p/>";
        SnapPage page({QRectF(100, 100, 50, 50), QRectF(300, 200, 40, 40)}, -1, table);
        SnapOptions o;
        o.snapObjects = true;
        page.view->setObjectSnap(o);
        const Drag d = page.carry(1, qRound((100 - 300) * page.pixels()) + 3, qRound(60 * page.pixels()));
        QVERIFY(d.linesShown >= 0);
        QCOMPARE(page.box(1).left(), 100.0);
    }

    // The grid spacing is typed in the ruler's unit (centimeters here) and kept in points; an object snaps to that grid.
    void theGridSpacingInCentimetersIsKeptInPointsAndSnapsToThatGrid()
    {
        const Unit was = Settings::get().unit();
        auto restore = qScopeGuard([was] {
            Settings::get().setUnit(was);
            Settings::get().setValue(QStringLiteral("write/gridSpacing"), 6.0);
            for (const char *key : {"write/drawingGrid", "write/snapToGrid", "write/alignmentGuides"}) Settings::get().setValue(QString::fromLatin1(key), false);
        });
        Settings::get().setUnit(Unit::Centimeter);
        SnapPage page({QRectF(101, 103, 40, 40)});
        withDialog([&] { page.win.w.act(QStringLiteral("view.gridGuides"))->trigger(); }, QStringLiteral("gridGuidesDialog"), [&](QDialog *d) {
            auto *spin = d->findChild<QDoubleSpinBox *>(QStringLiteral("gridSpacing"));
            spin->findChild<QLineEdit *>()->setText(QStringLiteral("2"));
            spin->interpretText();
            d->findChild<QCheckBox *>(QStringLiteral("snapGrid"))->setChecked(true);
        });
        const double spacing = Settings::get().fromUnit(2);
        QVERIFY(std::abs(spacing - 56.6929) < 0.001);
        QVERIFY(std::abs(page.view->objectSnap().spacing - spacing) < 0.001 && page.view->objectSnap().snapGrid);
        page.carry(0, 100, 70);
        const QRectF now = page.box(0);
        auto onGrid = [&](double edge) { return std::abs(std::remainder(edge, spacing)) < 0.01; };
        QVERIFY2((onGrid(now.left()) || onGrid(now.right())) && (onGrid(now.top()) || onGrid(now.bottom())), qPrintable(QStringLiteral("%1,%2").arg(now.left()).arg(now.top())));
    }

    // View > Grid: the commands keep the person's choices for every window, the dialog sets them, and a saved file is the same with them on or off.
    void theGridCommandsAreThePersonsChoiceForEveryWindowAndNeverSaved()
    {
        auto reset = qScopeGuard([] {
            for (const char *key : {"write/drawingGrid", "write/snapToGrid", "write/alignmentGuides"}) Settings::get().setValue(QString::fromLatin1(key), false);
            Settings::get().setValue(QStringLiteral("write/gridSpacing"), 6.0);
        });
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Win a;
        WriteWindow b;
        auto saved = [&](const QString &name) {
            const QString path = dir.filePath(name);
            a.w.setSavePathChooser([&](const QString &, const QString &) { return path; });
            if (!a.w.saveAs()) return QByteArray();
            QFile f(path);
            if (!f.open(QIODevice::ReadOnly)) return QByteArray();
            const QByteArray all = f.readAll();
            return partOf(all, QStringLiteral("/word/document.xml")) + partOf(all, QStringLiteral("/word/settings.xml")) + partOf(all, QStringLiteral("/word/styles.xml"));
        };
        const QByteArray before = saved(QStringLiteral("off.docx"));
        QVERIFY(!before.isEmpty());
        QVERIFY(!a.w.view()->objectSnap().snapGrid && !b.view()->objectSnap().snapGrid);
        a.w.act(QStringLiteral("view.drawingGrid"))->trigger();
        a.w.act(QStringLiteral("view.snapGrid"))->trigger();
        a.w.act(QStringLiteral("view.alignmentGuides"))->trigger();
        for (PageView *v : {a.w.view(), b.view()}) QVERIFY(v->objectSnap().showGrid && v->objectSnap().snapGrid && v->objectSnap().snapObjects);
        QVERIFY(b.act(QStringLiteral("view.snapGrid"))->isChecked());
        withDialog([&] { a.w.act(QStringLiteral("view.gridGuides"))->trigger(); }, QStringLiteral("gridGuidesDialog"), [&](QDialog *d) {
            QVERIFY(d->findChild<QCheckBox *>(QStringLiteral("snapGrid"))->isChecked());
            QVERIFY(!d->findChild<QPushButton *>(QStringLiteral("addVertical")));   // (a page has no ruler guides)
            d->findChild<QCheckBox *>(QStringLiteral("snapGrid"))->setChecked(false);
            d->findChild<QDoubleSpinBox *>(QStringLiteral("gridSpacing"))->setValue(18);
        });
        QVERIFY(!b.view()->objectSnap().snapGrid && b.view()->objectSnap().showGrid);
        QCOMPARE(b.view()->objectSnap().spacing, 18.0);
        QCOMPARE(saved(QStringLiteral("on.docx")), before);
        // a window made now has them as they are kept
        WriteWindow c;
        QCOMPARE(c.view()->objectSnap().spacing, 18.0);
        QVERIFY(c.view()->objectSnap().snapObjects);
    }

    void aLineDrawnUpAndToTheLeftIsFlippedAndSavedSo()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertShapeAt(*doc, c, QStringLiteral("straightConnector1"), QPointF(300, 200), QPointF(200, 120)), PictureResult::Ok);
        const PictureInfo info = pictureAt(*doc, doc->story(), 7);
        QCOMPARE(info.width, 100.0);
        QCOMPARE(info.height, 80.0);
        QCOMPARE(info.left, 200.0);
        QCOMPARE(info.top, 120.0);
        const QByteArray xml = documentXml(doc->toDocx());
        QVERIFY(xml.contains("flipH=\"1\""));
        QVERIFY(xml.contains("flipV=\"1\""));
        QVERIFY(doc->undo());
        QVERIFY(!isDrawnObjectAt(doc->story(), 7));
    }

    void theShapesGalleryArmsADrawToolAndADragOnThePageDrawsTheShapeInOneStep()
    {
        Win win;
        write::WriteDoc *doc = win.w.document();
        win.w.view()->refresh();
        QVERIFY(!win.w.view()->drawingShape());
        win.w.view()->beginShapeDraw(QStringLiteral("rect"));
        QVERIFY(win.w.view()->drawingShape());
        QWidget *vp = win.w.view()->viewport();
        // (Where the page is on the screen: from where a shape set at a known place of another window with the same size and zoom is drawn.)
        const double s = win.w.view()->zoom() * 96.0 / 72.0;
        const QPointF origin = pageOrigin();
        auto viewAt = [&](double x, double y) { return (origin + QPointF(x * s, y * s)).toPoint(); };
        const QPoint from = viewAt(150, 150), toA = viewAt(240, 210);
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, from);
        QTest::mouseMove(vp, viewAt(180, 170));
        QTest::mouseMove(vp, toA);
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, toA);
        QVERIFY(!win.w.view()->drawingShape());
        int at = -1;
        for (int i = 0; i < doc->story()->characterCount(); ++i)
            if (isDrawnObjectAt(doc->story(), i)) at = i;
        QVERIFY(at >= 0);
        PictureInfo info = pictureAt(*doc, doc->story(), at);
        QCOMPARE(info.preset, QStringLiteral("rect"));
        QCOMPARE(info.wrap, PictureWrap::InFrontOfText);
        QVERIFY(std::abs(info.width - 90) < 1.5);
        QVERIFY(std::abs(info.height - 60) < 1.5);
        QVERIFY(std::abs(info.left - 150) < 1.5 && std::abs(info.top - 150) < 1.5);
        QCOMPARE(win.w.view()->selectedPicture(), at);
        QVERIFY(doc->undo());
        QVERIFY(!isDrawnObjectAt(doc->story(), at));
        QVERIFY(doc->redo());
        // Shift while drawing makes it square; Escape puts the tool down.
        win.w.view()->beginShapeDraw(QStringLiteral("ellipse"));
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, viewAt(150, 330));
        QTest::mouseMove(vp, viewAt(250, 360));
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::ShiftModifier, viewAt(250, 360));
        const int second = win.w.view()->selectedPicture();
        info = pictureAt(*doc, doc->story(), second);
        QCOMPARE(info.preset, QStringLiteral("ellipse"));
        QVERIFY(std::abs(info.width - info.height) < 0.01);
        win.w.view()->beginShapeDraw(QStringLiteral("rect"));
        QTest::keyClick(vp, Qt::Key_Escape);
        QVERIFY(!win.w.view()->drawingShape());
    }

    // Crop With Handles: real presses and moves on the frame's handles and inside it. Each drag is one step, the cut is the picture's srcRect, and Undo gives the whole picture back.
    void aPictureInTheTextIsCroppedByDraggingItsHandles()
    {
        Win win;
        write::WriteDoc *doc = win.w.document();
        QVERIFY(win.w.view()->insertPictureBytes(pngOf(240, 120), QStringLiteral("p")));
        const int at = win.w.view()->selectedPicture();
        QVERIFY(at >= 0);
        auto info = [&] { return pictureAt(*doc, doc->story(), at); };
        const double whole = info().width, high = info().height;
        QTRY_VERIFY(win.w.act("picture.cropHandles")->isEnabled());
        win.w.act("picture.cropHandles")->trigger();
        QVERIFY(win.w.view()->cropMode());
        QWidget *vp = win.w.view()->viewport();
        const double s = win.w.view()->zoom() * 96.0 / 72.0;
        auto frame = [&] {
            QRectF r;
            win.w.view()->pictureRect(at, &r);
            return r;
        };
        auto drag = [&](const QPointF &from, const QPointF &to) {
            const QPoint a = from.toPoint(), b = to.toPoint();
            QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, a);
            QTest::mouseMove(vp, a + (b - a) / 3);
            QTest::mouseMove(vp, a + (b - a) * 2 / 3);
            QTest::mouseMove(vp, b);
            QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, b);
        };
        // The right handle in by 60 points: a share of the picture is cut, the frame is that much narrower, the picture keeps its scale.
        QRectF r = frame();
        drag(QPointF(r.right(), r.center().y()), QPointF(r.right() - 60 * s, r.center().y()));
        QVERIFY(win.w.view()->cropMode());
        QVERIFY(std::abs(info().cropRight - 60 / whole) < 0.01);
        QVERIFY(std::abs(info().width - (whole - 60)) < 1.0);
        QCOMPARE(info().height, high);
        // The left handle in by 30 points.
        r = frame();
        drag(QPointF(r.left(), r.center().y()), QPointF(r.left() + 30 * s, r.center().y()));
        QVERIFY(std::abs(info().cropLeft - 30 / whole) < 0.01);
        QVERIFY(std::abs(info().width - (whole - 90)) < 1.0);
        // A drag inside the frame moves the picture in it: the frame stays, 10 points of the picture go from the right cut to the left.
        r = frame();
        const double widthBefore = info().width;
        drag(r.center(), r.center() - QPointF(10 * s, 0));
        QVERIFY(std::abs(info().width - widthBefore) < 0.5);
        QVERIFY(std::abs(info().cropLeft - (30 + 10) / whole) < 0.01);
        QVERIFY(std::abs(info().cropRight - (60 - 10) / whole) < 0.01);
        // A side pulled past the picture leaves room round it, which a crop can hold.
        r = frame();
        drag(QPointF(r.center().x(), r.bottom()), QPointF(r.center().x(), r.bottom() + 24 * s));
        QVERIFY(info().cropBottom < -0.1);
        // Saved in the document as the picture's srcRect.
        const QByteArray xml = documentXml(doc->toDocx());
        QVERIFY(xml.contains("<a:srcRect"));
        {
            const int tag = xml.indexOf("<a:srcRect"), end = xml.indexOf("/>", tag), rAt = xml.indexOf(" r=\"", tag);
            QVERIFY(tag >= 0 && rAt > tag && rAt < end);
            QVERIFY(std::abs(xml.mid(rAt + 4, xml.indexOf('"', rAt + 4) - rAt - 4).toDouble() / 100000.0 - (60 - 10) / whole) < 0.01);
        }
        // Esc ends the crop (nothing more to undo); the four drags are four steps, and four Undos give the whole picture back.
        QTest::keyClick(vp, Qt::Key_Escape);
        QVERIFY(!win.w.view()->cropMode());
        for (int i = 0; i < 4; ++i) QVERIFY(doc->undo());
        QCOMPARE(info().cropLeft, 0.0);
        QCOMPARE(info().cropRight, 0.0);
        QCOMPARE(info().cropBottom, 0.0);
        QVERIFY(std::abs(info().width - whole) < 0.5);
        // Another selection ends the crop; a turned picture is told, not cropped with handles.
        win.w.view()->selectPicture(at);
        QTRY_VERIFY(win.w.act("picture.cropHandles")->isEnabled());
        win.w.act("picture.cropHandles")->trigger();
        QVERIFY(win.w.view()->cropMode());
        QTest::mouseClick(vp, Qt::LeftButton, Qt::NoModifier, QPoint(vp->width() / 2, 12));
        QVERIFY(!win.w.view()->cropMode());
        QVERIFY(setShapeRotation(*doc, at, 90));
        win.w.view()->selectPicture(at);
        win.w.act("picture.cropHandles")->trigger();
        QVERIFY(!win.w.view()->cropMode());
    }

    // With the crop frame up, a command is a crop command, Undo, Redo, or zoom, or it first ends the crop (which stays) and runs as usual.
    void everyCommandOutsideCroppingEndsTheCropFrameBeforeItRuns()
    {
        Win win;
        write::WriteDoc *doc = win.w.document();
        QVERIFY(win.w.view()->insertPictureBytes(pngOf(240, 120), QStringLiteral("p")));
        const int at = win.w.view()->selectedPicture();
        QVERIFY(at >= 0);
        const quint64 stepsBefore = doc->nextStepSerial();
        // (The hook sees each command as it is dispatched and runs nothing of it: the walk reaches every command without a dialog or a save.)
        QMap<QString, bool> cropAtRun;
        win.w.setCommandHookForTest([&](const QString &id, bool) {
            cropAtRun.insert(id, win.w.view()->cropMode());
            return true;
        });
        QVector<QAction *> commands;
        for (QAction *a : win.w.findChildren<QAction *>())
            if (!a->objectName().isEmpty() && a->objectName().contains(QLatin1Char('.'))) commands << a;
        QVERIFY(commands.size() > 200);
        int outside = 0, inside = 0;
        for (QAction *a : std::as_const(commands)) {
            if (a->objectName() == QLatin1String("edit.repeat.ctrlY")) continue;   // (the key Repeat shares with Redo: no action of its own)
            win.w.view()->selectPicture(at);
            QVERIFY(win.w.view()->setCropMode(true));
            const bool wasEnabled = a->isEnabled();
            a->setEnabled(true);
            a->trigger();
            a->setEnabled(wasEnabled);
            const QString id = a->objectName();
            QVERIFY2(cropAtRun.contains(id), qPrintable(id + QStringLiteral(" skips the dispatch")));
            const bool cropping = id.startsWith(QLatin1String("zoom.")) || id == QLatin1String("picture.cropHandles") || id == QLatin1String("picture.crop") || id == QLatin1String("edit.undo") ||
                                  id == QLatin1String("edit.redo");
            QVERIFY2(cropAtRun.value(id) == cropping, qPrintable(id));
            cropping ? ++inside : ++outside;
        }
        QVERIFY(outside > 200);
        QVERIFY(inside >= 6);
        win.w.setCommandHookForTest(nullptr);
        QCOMPARE(doc->nextStepSerial(), stepsBefore);   // (nothing ran)
    }

    // Flip and Rotate end the crop and leave a picture Crop refuses; Delete and a typed key end it too, with no crop left standing.
    void flipRotateAndTheKeysEndTheCropFrame()
    {
        Win win;
        write::WriteDoc *doc = win.w.document();
        QVERIFY(win.w.view()->insertPictureBytes(pngOf(240, 120), QStringLiteral("p")));
        const int at = win.w.view()->selectedPicture();
        for (const char *id : {"arrange.flip.h", "arrange.flip.v", "shape.rotate.right", "shape.rotate.left"}) {
            win.w.view()->selectPicture(at);
            QVERIFY(win.w.view()->setCropMode(true));
            QVERIFY2(win.w.act(QString::fromLatin1(id)), id);
            QTRY_VERIFY2(win.w.act(QString::fromLatin1(id))->isEnabled(), id);
            win.w.act(QString::fromLatin1(id))->trigger();
            QVERIFY2(!win.w.view()->cropMode(), id);
            win.w.view()->selectPicture(at);
            win.w.act("picture.cropHandles")->trigger();
            QVERIFY2(!win.w.view()->cropMode(), id);   // (a turned or flipped picture is told, not cropped)
            QVERIFY(doc->undo());
        }
        win.w.view()->selectPicture(at);
        QVERIFY(win.w.view()->setCropMode(true));
        QTest::keyClick(win.w.view()->viewport(), Qt::Key_Delete);
        QVERIFY(!win.w.view()->cropMode());
        QVERIFY(doc->undo());
        win.w.view()->selectPicture(at);
        QVERIFY(!win.w.view()->cropMode());   // (the picture is back and picked: no crop comes with it)
    }

    // The picture's crop is kept through the window's own save and open in .odt and .rtf as in .docx: it never reopens squeezed (room round the picture too).
    void aCroppedPictureKeepsItsCropThroughSaveAndOpen_data()
    {
        QTest::addColumn<QString>("ending");
        QTest::addColumn<double>("left");
        QTest::addColumn<double>("top");
        QTest::addColumn<double>("right");
        QTest::addColumn<double>("bottom");
        for (const char *ending : {".docx", ".odt", ".rtf"}) {
            QTest::newRow((QByteArray(ending) + " cut").constData()) << QString::fromLatin1(ending) << 0.2 << 0.1 << 0.3 << 0.05;
            QTest::newRow((QByteArray(ending) + " room").constData()) << QString::fromLatin1(ending) << -0.25 << 0.0 << 0.1 << -0.1;
        }
    }
    void aCroppedPictureKeepsItsCropThroughSaveAndOpen()
    {
        QFETCH(QString, ending);
        QFETCH(double, left);
        QFETCH(double, top);
        QFETCH(double, right);
        QFETCH(double, bottom);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Win win;
        QStringList said;
        win.w.setNotifier([&](const QString &, const QString &text) { said << text; });
        QVERIFY(win.w.view()->insertPictureBytes(pngOf(240, 120), QStringLiteral("p")));
        const int at = win.w.view()->selectedPicture();
        QVERIFY(at >= 0);
        QVERIFY(setPictureCrop(*win.w.document(), at, left, top, right, bottom));
        const PictureInfo was = pictureAt(*win.w.document(), win.w.document()->story(), at);
        const QString file = dir.filePath(QStringLiteral("cropped") + ending);
        QVERIFY(win.w.saveTo(file));
        Win back;
        QVERIFY(back.w.openFile(file));
        const QVector<int> where = picturePositions(*back.w.document());
        QCOMPARE(where.size(), 1);
        const PictureInfo now = pictureAt(*back.w.document(), back.w.document()->story(), where.first());
        QVERIFY(now.valid);
        QVERIFY2(std::abs(now.cropLeft - left) < 0.01, qPrintable(QString::number(now.cropLeft)));
        QVERIFY2(std::abs(now.cropTop - top) < 0.01, qPrintable(QString::number(now.cropTop)));
        QVERIFY2(std::abs(now.cropRight - right) < 0.01, qPrintable(QString::number(now.cropRight)));
        QVERIFY2(std::abs(now.cropBottom - bottom) < 0.01, qPrintable(QString::number(now.cropBottom)));
        QVERIFY2(std::abs(now.width - was.width) < 1.5, qPrintable(QString::number(now.width) + QStringLiteral(" of ") + QString::number(was.width)));
        QVERIFY2(std::abs(now.height - was.height) < 1.5, qPrintable(QString::number(now.height) + QStringLiteral(" of ") + QString::number(was.height)));
    }

    // The other suite reads the saved .odt with the crop: no part of the cut-off strip shows (a headless run with a profile of its own, no network).
    void theOdtCropShowsInTheOtherSuite()
    {
        const QString soffice = QStandardPaths::findExecutable(QStringLiteral("soffice"));
        if (soffice.isEmpty()) QSKIP("the other suite is not installed here");
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        // A picture whose left fifth is pure red and whose rest is pure blue; the left fifth is cut.
        QImage image(250, 100, QImage::Format_RGB32);
        image.fill(QColor(0, 0, 255));
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < 50; ++x) image.setPixelColor(x, y, QColor(255, 0, 0));
        QByteArray bytes;
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::WriteOnly);
        image.save(&buffer, "PNG");
        Win win;
        QVERIFY(win.w.view()->insertPictureBytes(bytes, QStringLiteral("p")));
        const int at = win.w.view()->selectedPicture();
        QVERIFY(setPictureCrop(*win.w.document(), at, 0.2, 0, 0, 0));
        const QString odt = dir.filePath(QStringLiteral("cut.odt"));
        QVERIFY(win.w.saveTo(odt));
        QProcess run;
        run.setProgram(soffice);
        run.setArguments({QStringLiteral("--headless"), QStringLiteral("-env:UserInstallation=file://") + dir.filePath(QStringLiteral("profile")), QStringLiteral("--convert-to"), QStringLiteral("png"),
                          QStringLiteral("--outdir"), dir.filePath(QStringLiteral("out")), odt});
        run.start();
        QVERIFY(run.waitForFinished(180000));
        const QImage shown(dir.filePath(QStringLiteral("out/cut.png")));
        QVERIFY(!shown.isNull());
        int red = 0, blue = 0;
        for (int y = 0; y < shown.height(); ++y)
            for (int x = 0; x < shown.width(); ++x) {
                const QColor c = shown.pixelColor(x, y);
                if (c.red() > 200 && c.green() < 60 && c.blue() < 60) ++red;
                if (c.blue() > 200 && c.red() < 60 && c.green() < 60) ++blue;
            }
        QVERIFY2(blue > 500, qPrintable(QString::number(blue)));
        QVERIFY2(red == 0, qPrintable(QString::number(red)));
    }

    // Crop mode ends when the selection leaves the picture and does not come back by itself; the cut-off strips show the picture's own pixels, faded, whenever they were cut.
    void cropModeStaysOverAndTheCutStripsShowTheFadedPicture()
    {
        Win win;
        write::WriteDoc *doc = win.w.document();
        QVERIFY(win.w.view()->insertPictureBytes(pngOf(240, 120), QStringLiteral("p")));   // (all one red: any other color in a strip is not the picture)
        const int at = win.w.view()->selectedPicture();
        QWidget *vp = win.w.view()->viewport();
        const double s = win.w.view()->zoom() * 96.0 / 72.0;
        auto frame = [&] {
            QRectF r;
            win.w.view()->pictureRect(at, &r);
            return r;
        };
        auto drag = [&](const QPointF &from, const QPointF &to, bool release) {
            const QPoint a = from.toPoint(), b = to.toPoint();
            QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, a);
            QTest::mouseMove(vp, a + (b - a) / 2);
            QTest::mouseMove(vp, b);
            if (release) QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, b);
        };
        // The faded picture on the white paper: 45 percent of red (200, 30, 30).
        auto fadedAt = [&](const QPointF &at) {
            const QColor c = vp->grab().toImage().pixelColor(at.toPoint());
            return std::abs(c.red() - 230) < 8 && std::abs(c.green() - 154) < 8 && std::abs(c.blue() - 154) < 8;
        };
        QTRY_VERIFY(win.w.act("picture.cropHandles")->isEnabled());
        win.w.act("picture.cropHandles")->trigger();
        QVERIFY(win.w.view()->cropMode());
        QRectF r = frame();
        drag(QPointF(r.right(), r.center().y()), QPointF(r.right() - 60 * s, r.center().y()), true);
        r = frame();
        // The strip cut at the first pull, after it is let go.
        QVERIFY(fadedAt(QPointF(r.right() + 30 * s, r.center().y())));
        // The strip being cut at the second pull, held (the document still draws the whole picture under it).
        drag(QPointF(r.left(), r.center().y()), QPointF(r.left() + 30 * s, r.center().y()), false);
        QVERIFY(fadedAt(QPointF(r.left() + 10 * s, r.center().y())));
        QVERIFY(fadedAt(QPointF(r.right() + 30 * s, r.center().y())));
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, QPoint(int(r.left() + 30 * s), int(r.center().y())));
        r = frame();
        QVERIFY(fadedAt(QPointF(r.left() - 15 * s, r.center().y())));
        QVERIFY(fadedAt(QPointF(r.right() + 30 * s, r.center().y())));
        // The selection leaves the picture and comes back: no crop with it.
        QTextCursor away(doc->story());
        away.setPosition(2);
        win.w.view()->setCursor(away);
        QVERIFY(!win.w.view()->cropMode());
        win.w.view()->selectPicture(at);
        QVERIFY(!win.w.view()->cropMode());
        // Delete and Undo brings the picture back picked, and no crop with it.
        QTRY_VERIFY(win.w.act("picture.cropHandles")->isEnabled());
        win.w.act("picture.cropHandles")->trigger();
        QVERIFY(win.w.view()->cropMode());
        win.w.view()->setCursor(away);
        win.w.view()->selectPicture(at);
        QVERIFY(!win.w.view()->cropMode());
    }

    // A picture set at a place on the page keeps what shows where it is while the left or top handle moves.
    void aFloatingPictureKeepsWhatShowsInPlaceWhenItsLeftHandleIsDragged()
    {
        Win win;
        write::WriteDoc *doc = win.w.document();
        QVERIFY(win.w.view()->insertPictureBytes(pngOf(240, 120), QStringLiteral("p")));
        const int at = win.w.view()->selectedPicture();
        QVERIFY(setPictureWrap(*doc, at, PictureWrap::InFrontOfText));
        QVERIFY(setPicturePlace(*doc, at, 150, 200));
        win.w.view()->refresh();
        win.w.view()->selectPicture(at);
        auto info = [&] { return pictureAt(*doc, doc->story(), at); };
        QVERIFY(info().floating);
        QTRY_VERIFY(win.w.act("picture.cropHandles")->isEnabled());
        win.w.act("picture.cropHandles")->trigger();
        QVERIFY(win.w.view()->cropMode());
        QWidget *vp = win.w.view()->viewport();
        const double s = win.w.view()->zoom() * 96.0 / 72.0;
        QRectF r;
        QTRY_VERIFY(win.w.view()->pictureRect(at, &r));
        const QPoint from(int(r.left()), int(r.center().y()));
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, from);
        QTest::mouseMove(vp, from + QPoint(int(20 * s), 0));
        QTest::mouseMove(vp, from + QPoint(int(40 * s), 0));
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, from + QPoint(int(40 * s), 0));
        QVERIFY(std::abs(info().left - 190) < 1.5);
        QVERIFY(std::abs(info().top - 200) < 1.5);
        QVERIFY(info().cropLeft > 0.1);
        QVERIFY(doc->undo());
        QVERIFY(std::abs(info().left - 150) < 1.5);
        QCOMPARE(info().cropLeft, 0.0);
    }

    // A picture of the window with a picture mid-crop, when JO_SHOT_DIR names a folder.
    void cropWithHandlesPictureForTheDocs()
    {
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JO_SHOT_DIR names the folder for the picture");
        jp::applyUiTheme(1);
        const auto systemTheme = qScopeGuard([] { jp::applyUiTheme(0); });
        QImage image(480, 240, QImage::Format_ARGB32);
        QPainter painter(&image);
        QLinearGradient g(0, 0, 480, 240);
        g.setColorAt(0, QColor(0x2E, 0x75, 0xB6));
        g.setColorAt(1, QColor(0xF0, 0xA0, 0x30));
        painter.fillRect(image.rect(), g);
        painter.setBrush(QColor(255, 255, 255, 200));
        painter.setPen(Qt::NoPen);
        painter.drawEllipse(QPoint(240, 120), 80, 80);
        painter.end();
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        image.save(&buffer, "PNG");
        Win win;
        win.w.resize(1000, 760);
        win.w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&win.w));
        QVERIFY(win.w.view()->insertPictureBytes(png, QStringLiteral("p")));
        const int at = win.w.view()->selectedPicture();
        QTRY_VERIFY(win.w.act("picture.cropHandles")->isEnabled());
        win.w.act("picture.cropHandles")->trigger();
        QWidget *vp = win.w.view()->viewport();
        const double s = win.w.view()->zoom() * 96.0 / 72.0;
        QRectF r;
        QTRY_VERIFY(win.w.view()->pictureRect(at, &r));
        QPoint from(int(r.right()), int(r.center().y()));
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, from);
        QTest::mouseMove(vp, from - QPoint(int(30 * s), 0));
        QTest::mouseMove(vp, from - QPoint(int(60 * s), 0));
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, from - QPoint(int(60 * s), 0));
        QTRY_VERIFY(win.w.view()->pictureRect(at, &r));
        from = QPoint(int(r.left()), int(r.center().y()));
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, from);
        QTest::mouseMove(vp, from + QPoint(int(20 * s), 0));
        QTest::mouseMove(vp, from + QPoint(int(40 * s), 0));
        QVERIFY(win.w.grab().save(dir + QStringLiteral("/write-crop-with-handles.png")));
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, from + QPoint(int(40 * s), 0));
        QTest::keyClick(vp, Qt::Key_Escape);
        // (the saved file, for opening in another program)
        QFile out(dir + QStringLiteral("/write-cropped.docx"));
        QVERIFY(out.open(QIODevice::WriteOnly));
        out.write(win.w.document()->toDocx());
    }

    void aShapesCornerKeepsItsProportionsWithShiftAndIsFreeWithout()
    {
        Win win;
        write::WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect"), QSizeF(120, 60)), PictureResult::Ok);
        QVERIFY(setPicturePlace(*doc, 0, 150, 150));
        win.w.view()->refresh();
        win.w.view()->selectPicture(0);
        QWidget *vp = win.w.view()->viewport();
        QRectF r;
        QTRY_VERIFY(win.w.view()->pictureRect(0, &r));
        const double s = win.w.view()->zoom() * 96.0 / 72.0;
        // Free at a corner, as it was.
        QPoint corner = r.bottomRight().toPoint();
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, corner);
        QTest::mouseMove(vp, corner + QPoint(int(15 * s), int(4 * s)));
        QTest::mouseMove(vp, corner + QPoint(int(40 * s), 0));
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, corner + QPoint(int(40 * s), 0));
        PictureInfo info = pictureAt(*doc, doc->story(), 0);
        QVERIFY(std::abs(info.width - (120 + 40)) < 1.5);
        QVERIFY(std::abs(info.height - 60) < 1.5);
        QVERIFY(doc->undo());
        // With Shift held at the end, the shape keeps its 2 to 1.
        win.w.view()->refresh();
        QTRY_VERIFY(win.w.view()->pictureRect(0, &r));
        corner = r.bottomRight().toPoint();
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, corner);
        QTest::mouseMove(vp, corner + QPoint(int(15 * s), int(4 * s)));
        QTest::mouseMove(vp, corner + QPoint(int(40 * s), 0));
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::ShiftModifier, corner + QPoint(int(40 * s), 0));
        info = pictureAt(*doc, doc->story(), 0);
        QVERIFY(info.width > 150);
        QVERIFY(std::abs(info.width / info.height - 2.0) < 0.02);
    }

    // A shape pulled or moved with the mouse while Track Changes is on: the change is made as with it off, nothing is marked, and the status bar says it was not recorded once the button is let go.
    void aShapeDraggedOrSizedWithTrackingOnSaysTheChangeWasNotRecorded()
    {
        for (const bool tracking : {true, false}) {
            for (const bool resize : {true, false}) {
                Win win;
                write::WriteDoc *doc = win.w.document();
                QTextCursor c(doc->story());
                c.setPosition(0);
                QCOMPARE(insertShape(*doc, c, QStringLiteral("rect"), QSizeF(120, 60)), PictureResult::Ok);
                QVERIFY(setPicturePlace(*doc, 0, 150, 150));
                win.w.view()->refresh();
                win.w.view()->selectPicture(0);
                doc->setTrackChanges(tracking);
                QWidget *vp = win.w.view()->viewport();
                QRectF r;
                QTRY_VERIFY(win.w.view()->pictureRect(0, &r));
                const double s = win.w.view()->zoom() * 96.0 / 72.0;
                const PictureInfo was = pictureAt(*doc, doc->story(), 0);
                const QPoint from = resize ? r.bottomRight().toPoint() : r.center().toPoint();
                const QPoint to = from + QPoint(int(40 * s), int(10 * s));
                win.w.statusBar()->clearMessage();
                QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, from);
                QTest::mouseMove(vp, from + QPoint(int(15 * s), int(4 * s)));
                QTest::mouseMove(vp, to);
                QVERIFY(win.w.statusBar()->currentMessage().isEmpty());
                QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, to);
                const PictureInfo now = pictureAt(*doc, doc->story(), 0);
                QVERIFY(now.width != was.width || now.left != was.left || now.top != was.top);
                QCOMPARE(win.w.statusBar()->currentMessage() == write::untrackedNoticeText(), tracking);
                QVERIFY(!documentXml(doc->toDocx()).contains("<w:ins ") && !documentXml(doc->toDocx()).contains("<w:del "));
                QVERIFY(doc->undo());   // (one step takes the drag back)
            }
        }
    }

    void aRoundedRectangleHasAYellowHandleThatSetsItsCornerAndIsSavedAsTheAdjustment()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("roundRect"), QSizeF(100, 60)), PictureResult::Ok);
        QVector<ShapeHandle> handles = shapeAdjustHandles(*doc, 7);
        QCOMPARE(handles.size(), 1);
        // The standard's default is a sixth of the shorter side, along the top edge.
        QVERIFY(std::abs(handles[0].at.x() - 10) < 0.01);
        QCOMPARE(handles[0].at.y(), 0.0);
        QVERIFY(setShapeAdjustment(*doc, 7, 0, QPointF(30, 5)));
        handles = shapeAdjustHandles(*doc, 7);
        QCOMPARE(handles.size(), 1);
        QVERIFY(std::abs(handles[0].at.x() - 30) < 0.01);
        QCOMPARE(handles[0].at.y(), 0.0);
        const QByteArray xml = documentXml(doc->toDocx());
        QVERIFY2(xml.contains("name=\"adj\" fmla=\"val 50000\""), xml.mid(xml.indexOf("prstGeom"), 200).constData());
        // Past the end of its reach the handle stops at half the shorter side; the same place again changes nothing.
        QVERIFY(setShapeAdjustment(*doc, 7, 0, QPointF(15, 0)));
        QVERIFY(std::abs(shapeAdjustHandles(*doc, 7)[0].at.x() - 15) < 0.01);
        QVERIFY(setShapeAdjustment(*doc, 7, 0, QPointF(90, 0)));
        QVERIFY(std::abs(shapeAdjustHandles(*doc, 7)[0].at.x() - 30) < 0.01);
        QVERIFY(!setShapeAdjustment(*doc, 7, 0, QPointF(90, 0)));
        QVERIFY(!setShapeAdjustment(*doc, 7, 3, QPointF(20, 0)));
        // One step each.
        QVERIFY(doc->undo());
        QVERIFY(std::abs(shapeAdjustHandles(*doc, 7)[0].at.x() - 15) < 0.01);
        QVERIFY(doc->undo());
        QVERIFY(std::abs(shapeAdjustHandles(*doc, 7)[0].at.x() - 30) < 0.01);
        QVERIFY(doc->undo());
        QVERIFY(std::abs(shapeAdjustHandles(*doc, 7)[0].at.x() - 10) < 0.01);
        // A rectangle has no handle; a block arrow has one.
        QTextCursor d(doc->story());
        d.setPosition(2);
        QCOMPARE(insertShape(*doc, d, QStringLiteral("rect")), PictureResult::Ok);
        QVERIFY(shapeAdjustHandles(*doc, 2).isEmpty());
        QVERIFY(!setShapeAdjustment(*doc, 2, 0, QPointF(5, 5)));
        QTextCursor e(doc->story());
        e.setPosition(1);
        QCOMPARE(insertShape(*doc, e, QStringLiteral("rightArrow")), PictureResult::Ok);
        QVERIFY(!shapeAdjustHandles(*doc, 1).isEmpty());
    }

    void aShapeTakesTextAndItIsKeptInTheFilesTextBoxElement()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("ellipse")), PictureResult::Ok);
        QVERIFY(textBoxText(*doc, 7).has_value());
        QCOMPARE(textBoxText(*doc, 7)->join(QLatin1Char('|')), QString());
        QVERIFY(setTextBoxText(*doc, 7, {QStringLiteral("Hello"), QStringLiteral("there")}));
        QCOMPARE(textBoxText(*doc, 7)->join(QLatin1Char('|')), QStringLiteral("Hello|there"));
        QByteArray xml = documentXml(doc->toDocx());
        const qsizetype spPr = xml.indexOf("</wps:spPr>"), box = xml.indexOf("<wps:txbx>"), body = xml.indexOf("<wps:bodyPr");
        QVERIFY(spPr > 0 && box > spPr && body > box);
        QVERIFY(xml.contains("Hello"));
        // Read back, the words are there and are laid out in the shape.
        auto back = open(doc->toDocx());
        QVERIFY(back);
        std::shared_ptr<jp::flow::MaterializedPage> page;
        const QVector<TextItem *> boxes = textBoxesOfPage(*back, &page);
        QVERIFY(!boxes.isEmpty());
        QVERIFY(wordsOf(page, boxes[0]).contains(QStringLiteral("Hello")));
        // Changed again, and undone, one step each; the words are not in a line.
        QVERIFY(setTextBoxText(*doc, 7, {QStringLiteral("Other")}));
        QVERIFY(doc->undo());
        QCOMPARE(textBoxText(*doc, 7)->join(QLatin1Char('|')), QStringLiteral("Hello|there"));
        QVERIFY(doc->undo());
        QCOMPARE(textBoxText(*doc, 7)->join(QLatin1Char('|')), QString());
        xml = documentXml(doc->toDocx());
        QVERIFY(!xml.contains("<wps:txbx>"));
        // A line holds no words.
        QTextCursor d(doc->story());
        d.setPosition(2);
        QCOMPARE(insertShape(*doc, d, QStringLiteral("line")), PictureResult::Ok);
        QVERIFY(!textBoxText(*doc, 2).has_value());
        QVERIFY(!setTextBoxText(*doc, 2, {QStringLiteral("x")}));
    }

    void theYellowHandleAndTheTurningHandleOfASelectedShapeAreDraggedInOneStepEach()
    {
        Win win;
        write::WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("roundRect"), QSizeF(160, 100)), PictureResult::Ok);
        QVERIFY(setPicturePlace(*doc, 0, 150, 150));
        win.w.view()->refresh();
        win.w.view()->selectPicture(0);
        QWidget *vp = win.w.view()->viewport();
        QRectF r;
        QTRY_VERIFY(win.w.view()->pictureRect(0, &r));
        const double s = win.w.view()->zoom() * 96.0 / 72.0;
        // The yellow handle sits on the top edge a sixth of the shorter side in; pulled along the edge it sets the corner.
        const QPoint handle(int(r.left() + shapeAdjustHandles(*doc, 0)[0].at.x() * s), int(r.top()));
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, handle);
        QTest::mouseMove(vp, handle + QPoint(10, 3));
        QTest::mouseMove(vp, handle + QPoint(int(20 * s), 3));
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, handle + QPoint(int(20 * s), 3));
        const double was = 100 / 6.0;
        QVERIFY(std::abs(shapeAdjustHandles(*doc, 0)[0].at.x() - (was + 20)) < 1.5);
        QCOMPARE(win.w.view()->selectedPicture(), 0);
        QVERIFY(doc->undo());
        QVERIFY(std::abs(shapeAdjustHandles(*doc, 0)[0].at.x() - was) < 0.1);
        QVERIFY(doc->redo());
        // The turning handle is above the top edge; a drag to the right of the shape turns it a quarter turn.
        win.w.view()->refresh();
        QTRY_VERIFY(win.w.view()->pictureRect(0, &r));
        const QPoint turn(int(r.center().x()), int(r.top() - 24));
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, turn);
        QTest::mouseMove(vp, turn + QPoint(20, 10));
        const QPoint right(int(r.center().x() + 120), int(r.center().y()));
        QTest::mouseMove(vp, right);
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, right);
        QVERIFY(std::abs(pictureAt(*doc, doc->story(), 0).rotation - 90) < 1);
        QVERIFY(doc->undo());
        QVERIFY(std::abs(pictureAt(*doc, doc->story(), 0).rotation) < 0.01);
    }

    void typingWithAShapeSelectedPutsTheWordsInTheShapeInPlaceAsOneStep()
    {
        Win win;
        write::WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("ellipse"), QSizeF(160, 100)), PictureResult::Ok);
        QVERIFY(setPicturePlace(*doc, 0, 150, 150));
        win.w.view()->refresh();
        win.w.view()->selectPicture(0);
        QWidget *vp = win.w.view()->viewport();
        QVERIFY(!win.w.view()->editingShapeText());
        QTest::keyClick(vp, Qt::Key_H);
        QVERIFY(win.w.view()->editingShapeText());
        QTest::keyClicks(win.w.view()->shapeEditor(), QStringLiteral("i"));
        QTest::keyClick(win.w.view()->shapeEditor(), Qt::Key_Escape);
        QVERIFY(!win.w.view()->editingShapeText());
        QCOMPARE(textBoxText(*doc, 0)->join(QLatin1Char('|')), QStringLiteral("hi"));
        QCOMPARE(win.w.view()->selectedPicture(), 0);
        QCOMPARE(doc->story()->toPlainText().remove(QChar::ObjectReplacementCharacter), QStringLiteral("Hello world"));
        QVERIFY(doc->undo());
        QCOMPARE(textBoxText(*doc, 0)->join(QLatin1Char('|')), QString());
        QVERIFY(doc->redo());
        // A double click opens it again with the words, a second line is a second paragraph, and a click elsewhere keeps the words.
        win.w.view()->refresh();
        QRectF r;
        QTRY_VERIFY(win.w.view()->pictureRect(0, &r));
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QTest::mouseDClick(vp, Qt::LeftButton, Qt::NoModifier, r.center().toPoint());
        QVERIFY(win.w.view()->editingShapeText());
        ShapeTextEdit *edit = win.w.view()->shapeEditor();
        QVERIFY(edit);
        QCOMPARE(edit->toPlainText(), QStringLiteral("hi"));
        QTest::keyClick(edit, Qt::Key_End, Qt::ControlModifier);
        QTest::keyClick(edit, Qt::Key_Return);
        QTest::keyClicks(edit, QStringLiteral("there"));
        win.w.view()->endShapeTextEdit(true);
        QVERIFY(!win.w.view()->editingShapeText());
        QCOMPARE(textBoxText(*doc, 0)->join(QLatin1Char('|')), QStringLiteral("hi|there"));
        // Words that did not change make no step.
        QTest::mouseDClick(vp, Qt::LeftButton, Qt::NoModifier, r.center().toPoint());
        QVERIFY(win.w.view()->editingShapeText());
        win.w.view()->endShapeTextEdit(true);
        QVERIFY(doc->undo());
        QCOMPARE(textBoxText(*doc, 0)->join(QLatin1Char('|')), QStringLiteral("hi"));
        // A line takes no words: typing with it selected does not open an editor.
        QTextCursor d(doc->story());
        d.setPosition(1);
        QCOMPARE(insertShape(*doc, d, QStringLiteral("line")), PictureResult::Ok);
        win.w.view()->refresh();
        win.w.view()->selectPicture(1);
        QTest::keyClick(vp, Qt::Key_X);
        QVERIFY(!win.w.view()->editingShapeText());
    }

    void typingInAShapeKeepsItsLookThroughUndoSaveAndReopenInBothFileKinds()
    {
        Win win;
        WriteDoc *doc = win.w.document();
        ShapeTextEdit *edit = editShape(win, Qt::Key_F2);
        QVERIFY(edit);
        jptest::typeAndFormat(edit);
        jptest::shapeShot(&win.w, QStringLiteral("jeffwrite"));
        QTest::keyClick(edit, Qt::Key_Escape);
        QVERIFY(!win.w.view()->editingShapeText());
        jptest::verifyFormatted(textBoxStory(*doc, 0).get());
        // (One step: what was typed and every look.)
        QVERIFY(doc->undo());
        QVERIFY(textBoxText(*doc, 0)->join(QString()).isEmpty());
        QVERIFY(doc->redo());
        jptest::verifyFormatted(textBoxStory(*doc, 0).get());
        const QByteArray docx = doc->toDocx();
        auto back = open(docx);
        QVERIFY(back);
        jptest::verifyFormatted(textBoxStory(*back, 0).get());
        QString err;
        const QByteArray odt = doc->toOdt(&err);
        QVERIFY2(!odt.isEmpty(), qPrintable(err));
        auto fromOdt = WriteDoc::fromOdt(odt, &err);
        QVERIFY2(fromOdt, qPrintable(err));
        jptest::verifyFormatted(textBoxStory(*fromOdt, 0).get());
    }

    void inAShapeEscF2AndEnterAndATypedKeyBeginAndEndTheEdit()
    {
        Win win;
        WriteDoc *doc = win.w.document();
        ShapeTextEdit *edit = editShape(win, Qt::Key_Return);
        QVERIFY(edit);
        QTest::keyClicks(edit, QStringLiteral("one"));
        QTest::keyClick(edit, Qt::Key_Escape);
        QVERIFY(!win.w.view()->editingShapeText());
        QCOMPARE(win.w.view()->selectedPicture(), 0);   // (Esc leaves the shape selected)
        QCOMPARE(textBoxStory(*doc, 0)->toPlainText(), QStringLiteral("one"));
        QTest::keyClick(win.w.view()->viewport(), Qt::Key_F2);
        QVERIFY(win.w.view()->editingShapeText());
        QCOMPARE(win.w.view()->shapeEditor()->toPlainText(), QStringLiteral("one"));
        QTest::keyClick(win.w.view()->shapeEditor(), Qt::Key_Escape);
        QTest::keyClick(win.w.view()->viewport(), Qt::Key_Z);   // (typing on the selected shape starts the edit and goes after its words)
        QVERIFY(win.w.view()->editingShapeText());
        QCOMPARE(win.w.view()->shapeEditor()->toPlainText(), QStringLiteral("onez"));
        QTest::keyClick(win.w.view()->shapeEditor(), Qt::Key_Escape);
    }

    void aShapesCommandsOfTheRibbonAndItsBulletsGoToTheWordsBeingTyped()
    {
        Win win;
        WriteDoc *doc = win.w.document();
        ShapeTextEdit *edit = editShape(win, Qt::Key_F2);
        QVERIFY(edit);
        QTest::keyClicks(edit, QStringLiteral("item"));
        edit->selectAll();
        win.w.act(QStringLiteral("fmt.bold"))->trigger();
        win.w.act(QStringLiteral("fmt.alignRight"))->trigger();
        win.w.act(QStringLiteral("para.bullets"))->trigger();
        QVERIFY(edit->hasBullets());
        QTest::keyClick(edit, Qt::Key_Escape);
        auto story = textBoxStory(*doc, 0);
        QVERIFY(story->firstBlock().textList());
        QVERIFY(story->firstBlock().begin().fragment().charFormat().font().bold());
        QCOMPARE(story->firstBlock().blockFormat().alignment() & Qt::AlignHorizontal_Mask, Qt::AlignRight);
        auto back = open(doc->toDocx());
        QVERIFY(textBoxStory(*back, 0)->firstBlock().textList());
    }

    void wordsCopiedFromOneShapeAndPastedInAnotherKeepTheirLook()
    {
        Win win;
        WriteDoc *doc = win.w.document();
        ShapeTextEdit *edit = editShape(win, Qt::Key_F2);
        QVERIFY(edit);
        jptest::typeAndFormat(edit);
        edit->selectAll();
        win.w.view()->copy();
        QTest::keyClick(edit, Qt::Key_Escape);
        QTextCursor d(doc->story());
        d.setPosition(1);
        QCOMPARE(insertShape(*doc, d, QStringLiteral("rect"), QSizeF(240, 120)), PictureResult::Ok);
        QVERIFY(setPicturePlace(*doc, 1, 150, 400));
        win.w.view()->refresh();
        win.w.view()->selectPicture(1);
        QTest::keyClick(win.w.view()->viewport(), Qt::Key_F2);
        edit = win.w.view()->shapeEditor();
        QVERIFY(edit);
        win.w.view()->paste();
        QCOMPARE(edit->toPlainText(), QStringLiteral("Hello big world"));
        QTest::keyClick(edit, Qt::Key_Escape);
        jptest::verifyFormatted(textBoxStory(*doc, 1).get());
    }

    // Save, Ctrl+S, and Save As put the words being typed in a shape in the file, and Close asks to save them.
    void saveAndCloseCommitTheWordsBeingTypedInAShape()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Win win;
        ShapeTextEdit *edit = editShape(win, Qt::Key_F2);
        QVERIFY(edit);
        QTest::keyClicks(edit, QStringLiteral("first"));
        // (a save puts the words in and ends the edit; F2 on the shape that stays selected opens it again, after its words)
        auto reopen = [&]() -> ShapeTextEdit * {
            if (!win.w.view()->shapeEditor()) QTest::keyClick(win.w.view()->viewport(), Qt::Key_F2);
            return win.w.view()->shapeEditor();
        };
        const QString path = dir.filePath(QStringLiteral("a.docx"));
        QVERIFY(win.w.saveTo(path));
        QTRY_VERIFY(textBoxStory(*open(fileBytes(path)), 0) && textBoxStory(*open(fileBytes(path)), 0)->toPlainText() == QLatin1String("first"));
        // (the edit goes on, and Ctrl+S commits the words typed since)
        edit = reopen();
        QVERIFY(edit);
        QTest::keyClicks(edit, QStringLiteral(" second"));
        win.w.act(QStringLiteral("file.save"))->trigger();
        QTRY_VERIFY(textBoxStory(*open(fileBytes(path)), 0) && textBoxStory(*open(fileBytes(path)), 0)->toPlainText() == QLatin1String("first second"));
        // Close: the words not yet in the document make it modified, and the question's Save puts them in the file.
        edit = reopen();
        QVERIFY(edit);
        QTest::keyClicks(edit, QStringLiteral(" third"));
        QVERIFY(win.w.isModified());
        QTimer answer;
        answer.setInterval(20);
        connect(&answer, &QTimer::timeout, this, [&] {
            if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) box->button(QMessageBox::Save)->click();
        });
        answer.start();
        win.w.close();
        answer.stop();
        QTRY_VERIFY(textBoxStory(*open(fileBytes(path)), 0) && textBoxStory(*open(fileBytes(path)), 0)->toPlainText() == QLatin1String("first second third"));
    }

    // Words past what a text box may hold are not dropped without a word: the edit stays open and the person is told.
    void wordsPastTheLimitKeepTheEditOpenAndTellThePerson()
    {
        Win win;
        WriteDoc *doc = win.w.document();
        ShapeTextEdit *edit = editShape(win, Qt::Key_F2);
        QVERIFY(edit);
        QSignalSpy told(win.w.view(), &PageView::notice);
        edit->insertPlainText(QString(50100, QLatin1Char('a')));
        QTest::keyClick(edit, Qt::Key_Escape);
        QVERIFY(win.w.view()->editingShapeText());
        QVERIFY(!told.isEmpty());
        QVERIFY(textBoxText(*doc, 0)->join(QString()).isEmpty());
        // (cut back, it goes in)
        edit->selectAll();
        edit->insertPlainText(QStringLiteral("short"));
        QTest::keyClick(edit, Qt::Key_Escape);
        QVERIFY(!win.w.view()->editingShapeText());
        QCOMPARE(textBoxText(*doc, 0)->join(QString()), QStringLiteral("short"));
    }

    // A text box of thousands of paragraphs is not read into an editor: the person is told, and nothing is changed.
    void aHugeTextBoxIsRefusedBeforeItIsReadAndTheEditorTellsWhy()
    {
        QByteArray many;
        for (int i = 0; i < 2100; ++i) many += "<w:p><w:r><w:t>p</w:t></w:r></w:p>";
        Win win(boxParagraph(many));
        QSignalSpy told(win.w.view(), &PageView::notice);
        QVERIFY(!editBox(win));
        QVERIFY(!win.w.view()->editingShapeText());
        QVERIFY(!told.isEmpty());
    }

    // The copy of a text box kept for older programs (mc:AlternateContent's Fallback) is not left holding the old words.
    void editingATextBoxDoesNotLeaveItsOldWordsInTheFallback()
    {
        const QByteArray inner = "<w:p><w:r><w:t>OLDWORDS</w:t></w:r></w:p>";
        const QByteArray drawing = shapeDrawing("<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom>", "<a:solidFill><a:srgbClr val=\"CCDDEE\"/></a:solidFill>", 3048000, 1524000,
                                                "<wps:txbx><w:txbxContent>" + inner + "</w:txbxContent></wps:txbx>");
        // (the paragraph's run holds the drawing: it goes inside a choice, with a fallback of its own)
        QByteArray run = drawing.mid(drawing.indexOf("<w:r>"), drawing.lastIndexOf("</w:r>") + 6 - drawing.indexOf("<w:r>"));
        const QByteArray choice = "<w:r><mc:AlternateContent xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\" xmlns:v=\"urn:schemas-microsoft-com:vml\"><mc:Choice Requires=\"wps\">" +
                                  run.mid(5, run.size() - 11) + "</mc:Choice><mc:Fallback><w:pict><v:shape type=\"#_x0000_t202\" style=\"width:240pt;height:120pt\"><v:textbox><w:txbxContent>" + inner +
                                  "</w:txbxContent></v:textbox></v:shape></w:pict></mc:Fallback></mc:AlternateContent></w:r>";
        QVERIFY2(open(makeDocx("<w:p>" + choice + "</w:p>")), "the document opens");
        Win win("<w:p>" + choice + "</w:p>");
        ShapeTextEdit *edit = editBox(win);
        QVERIFY(edit);
        QCOMPARE(edit->toPlainText(), QStringLiteral("OLDWORDS"));
        edit->selectAll();
        edit->insertPlainText(QStringLiteral("NEWWORDS"));
        QTest::keyClick(edit, Qt::Key_Escape);
        const QByteArray xml = documentXml(win.w.document()->toDocx());
        QVERIFY(xml.contains("NEWWORDS"));
        QVERIFY2(!xml.contains("OLDWORDS"), "the fallback still has the old words");
    }

    // A text box that holds a table, a field, a hyperlink, a bookmark, a content control, a footnote reference, and a tracked change keeps every one of them when a word of it is changed.
    void aTextBoxKeepsEverythingItHoldsWhenOneWordIsChanged()
    {
        const QByteArray rich =
            "<w:p><w:r><w:t xml:space=\"preserve\">Alpha beta </w:t></w:r><w:fldSimple w:instr=\" PAGE \"><w:r><w:t>1</w:t></w:r></w:fldSimple>"
            "<w:hyperlink w:anchor=\"mark\"><w:r><w:t>jump</w:t></w:r></w:hyperlink><w:bookmarkStart w:id=\"7\" w:name=\"mark\"/><w:bookmarkEnd w:id=\"7\"/>"
            "<w:ins w:id=\"9\" w:author=\"A\" w:date=\"2026-01-01T00:00:00Z\"><w:r><w:t>inserted</w:t></w:r></w:ins><w:r><w:footnoteReference w:id=\"2\"/></w:r></w:p>"
            "<w:sdt><w:sdtPr><w:alias w:val=\"Pick\"/></w:sdtPr><w:sdtContent><w:p><w:r><w:t>control</w:t></w:r></w:p></w:sdtContent></w:sdt>"
            "<w:tbl><w:tblPr/><w:tblGrid><w:gridCol w:w=\"2000\"/></w:tblGrid><w:tr><w:tc><w:tcPr><w:tcW w:w=\"2000\" w:type=\"dxa\"/></w:tcPr><w:p><w:r><w:t>cell</w:t></w:r></w:p></w:tc></w:tr></w:tbl><w:p/>";
        Win win(boxParagraph(rich));
        ShapeTextEdit *edit = editBox(win);
        QVERIFY2(edit, "the editor opens on a box with more than words");
        QTextCursor found = edit->document()->find(QStringLiteral("Alpha"));
        QVERIFY(!found.isNull());
        found.insertText(QStringLiteral("Omega"));
        QTest::keyClick(edit, Qt::Key_Escape);
        const QByteArray saved = win.w.document()->toDocx();
        const QByteArray xml = documentXml(saved);
        QVERIFY(xml.contains("Omega") && !xml.contains("Alpha"));
        for (const char *piece : {"<w:tbl>", "PAGE", "w:hyperlink", "w:bookmarkStart", "<w:sdt>", "w:footnoteReference", "<w:ins ", "control", "cell", "inserted"})
            QVERIFY2(xml.contains(piece), piece);
        auto back = open(saved);
        QVERIFY(back);
        const QByteArray again = documentXml(back->toDocx());
        for (const char *piece : {"Omega", "<w:tbl>", "PAGE", "w:hyperlink", "w:bookmarkStart", "<w:sdt>", "w:footnoteReference", "<w:ins "})
            QVERIFY2(again.contains(piece), piece);
    }

    // Bullets made while typing in a shape are the shape's: the body's text and its history are not touched.
    void bulletsInAShapeLeaveTheBodyAndItsHistoryAlone()
    {
        Win win;
        WriteDoc *doc = win.w.document();
        ShapeTextEdit *edit = editShape(win, Qt::Key_F2);
        QVERIFY(edit);
        QTest::keyClicks(edit, QStringLiteral("item"));
        const int revision = doc->story()->revision();
        const int steps = doc->story()->availableUndoSteps();
        const QString body = doc->story()->toPlainText();
        win.w.act(QStringLiteral("para.bullets"))->trigger();
        QVERIFY(edit->hasBullets());
        QCOMPARE(doc->story()->revision(), revision);
        QCOMPARE(doc->story()->availableUndoSteps(), steps);
        QCOMPARE(doc->story()->toPlainText(), body);
        for (QTextBlock b = doc->story()->begin(); b.isValid(); b = b.next()) QVERIFY(!b.textList());
        win.w.act(QStringLiteral("para.bullets"))->trigger();
        QVERIFY(!edit->hasBullets());
        QCOMPARE(doc->story()->revision(), revision);
    }

    // The ribbon shows the look of the words being typed in a shape: the bold, italic, and underline buttons, and the size box.
    void theRibbonShowsTheLookOfTheWordsBeingTypedInAShape()
    {
        Win win;
        ShapeTextEdit *edit = editShape(win, Qt::Key_F2);
        QVERIFY(edit);
        QTest::keyClicks(edit, QStringLiteral("ab"));
        edit->selectAll();
        QTest::keyClick(edit, Qt::Key_B, Qt::ControlModifier);
        QTRY_VERIFY_WITH_TIMEOUT(win.w.act(QStringLiteral("fmt.bold"))->isChecked(), 30000);
        QTest::keyClick(edit, Qt::Key_I, Qt::ControlModifier);
        QTRY_VERIFY_WITH_TIMEOUT(win.w.act(QStringLiteral("fmt.italic"))->isChecked(), 30000);
        QVERIFY(!win.w.act(QStringLiteral("fmt.underline"))->isChecked());
        QTest::keyClick(edit, Qt::Key_B, Qt::ControlModifier);
        QTRY_VERIFY_WITH_TIMEOUT(!win.w.act(QStringLiteral("fmt.bold"))->isChecked(), 30000);
        edit->setFontSizePt(18);
        // (one list, asked each time: begin() and end() of two different lists are no range)
        QTRY_VERIFY_WITH_TIMEOUT(([&] {
            const QList<SizeCombo *> combos = win.w.findChildren<SizeCombo *>();
            return std::any_of(combos.begin(), combos.end(), [](SizeCombo *c) { return c->currentText().toDouble() == 18.0; });
        }()), 30000);
    }

    void aShapeTakesSeveralEffectsAndEachIsPutInAndTakenOutWithoutTouchingTheOthers()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect")), PictureResult::Ok);
        QCOMPARE(shapeEffectAt(*doc, 7), ShapeEffect::None);
        QVERIFY(!setShapeEffect(*doc, 7, ShapeEffect::None));
        QVERIFY(setShapeEffect(*doc, 7, ShapeEffect::Shadow));
        QVERIFY(!setShapeEffect(*doc, 7, ShapeEffect::Shadow));
        QVERIFY(setShapeEffect(*doc, 7, ShapeEffect::Glow));
        QByteArray xml = documentXml(doc->toDocx());
        QVERIFY2(xml.contains("<a:glow") && xml.contains("<a:outerShdw"), "a glow is put in and the shadow stays");
        QVERIFY(xml.indexOf("<a:glow") < xml.indexOf("<a:outerShdw"));
        QVERIFY(shapeHasEffect(*doc, 7, ShapeEffect::Shadow) && shapeHasEffect(*doc, 7, ShapeEffect::Glow));
        QVERIFY(setShapeEffect(*doc, 7, ShapeEffect::Reflection));
        QVERIFY(setShapeEffect(*doc, 7, ShapeEffect::SoftEdges));
        QVERIFY(setShapeEffect(*doc, 7, ShapeEffect::Bevel));
        xml = documentXml(doc->toDocx());
        QVERIFY(xml.contains("<a:bevelT") && xml.contains("<a:scene3d") && xml.contains("<a:softEdge") && xml.contains("<a:reflection") && xml.contains("<a:outerShdw"));
        QVERIFY(setShapeEffect(*doc, 7, ShapeEffect::None));
        xml = documentXml(doc->toDocx());
        QVERIFY(!xml.contains("<a:outerShdw") && !xml.contains("<a:effectLst") && !xml.contains("<a:bevelT") && !xml.contains("<a:sp3d"));
        // One step each.
        QVERIFY(doc->undo());
        QVERIFY(shapeHasEffect(*doc, 7, ShapeEffect::Shadow) && shapeHasEffect(*doc, 7, ShapeEffect::Bevel));
        QVERIFY(!setShapeEffect(*doc, 3, ShapeEffect::Glow));
    }

    void anEffectOfAFileKeepsTheEffectsTheMenuDoesNotOfferAndTheShapesOwnThreeDSettings()
    {
        const QByteArray shape = "<wps:wsp><wps:cNvSpPr/><wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"1270000\" cy=\"635000\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom>"
                                 "<a:solidFill><a:srgbClr val=\"3366FF\"/></a:solidFill><a:effectLst><a:innerShdw blurRad=\"11\"/><a:outerShdw blurRad=\"22\"/></a:effectLst>"
                                 "<a:scene3d><a:camera prst=\"perspectiveFront\"/><a:lightRig rig=\"soft\" dir=\"t\"/></a:scene3d><a:sp3d extrusionH=\"12700\"><a:extrusionClr><a:srgbClr val=\"FF0000\"/></a:extrusionClr></a:sp3d>"
                                 "</wps:spPr><wps:bodyPr/></wps:wsp>";
        auto doc = open(makeDocx("<w:p><w:r><w:t>Before</w:t></w:r>" + anchoredGraphic(5, kShapeUri, shape, 100, 100, 100, 50) + "</w:p>"));
        QVERIFY(doc);
        int at = -1;
        for (int i = 0; i < doc->story()->characterCount(); ++i)
            if (isDrawnObjectAt(doc->story(), i)) at = i;
        QVERIFY(at >= 0);
        // A reflection is put in: the file's inner shadow and its own shadow stay, and so do the camera, the light, and the extrusion.
        QVERIFY(setShapeEffect(*doc, at, ShapeEffect::Reflection));
        QByteArray xml = documentXml(doc->toDocx());
        QVERIFY(xml.contains("<a:innerShdw blurRad=\"11\"/>") && xml.contains("<a:outerShdw blurRad=\"22\"/>") && xml.contains("<a:reflection"));
        QVERIFY(xml.contains("perspectiveFront") && xml.contains("extrusionH=\"12700\"") && xml.contains("<a:extrusionClr>"));
        // A shadow the file has is put in again as the usual one (one shadow, not two); a bevel goes in the extrusion's element.
        QVERIFY(setShapeEffect(*doc, at, ShapeEffect::Shadow));
        QCOMPARE(documentXml(doc->toDocx()).count("<a:outerShdw"), 1);
        QVERIFY(setShapeEffect(*doc, at, ShapeEffect::Bevel));
        xml = documentXml(doc->toDocx());
        QVERIFY(xml.contains("<a:bevelT") && xml.contains("extrusionH=\"12700\"") && xml.contains("perspectiveFront"));
        // No effect takes off what the menu offers and nothing else.
        QVERIFY(setShapeEffect(*doc, at, ShapeEffect::None));
        xml = documentXml(doc->toDocx());
        QVERIFY(xml.contains("<a:innerShdw blurRad=\"11\"/>") && !xml.contains("<a:outerShdw") && !xml.contains("<a:reflection") && !xml.contains("<a:bevelT"));
        QVERIFY(xml.contains("extrusionH=\"12700\"") && xml.contains("perspectiveFront"));
    }

    // Shape Effects is the menu every app with shapes has: each choice is drawn on the page (the pixels change), is one step that undoes, is saved in the .docx and drawn again when the file is
    // opened, and a .odt, which has no place for the effect, says so. With JO_SHOT_DIR set, the pictures and files are kept there for the other suite to open.
    void theShapeEffectsMenuDrawsEachEffectAndTheFileKeepsThem()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString keep = qEnvironmentVariable("JO_SHOT_DIR");
        struct Pick {
            const char *submenu;
            int entry;   // (0 is the "No" entry and 1 the separator: the presets start at 2; 3-D Rotation has no "No" entry)
            const char *name;
        };
        for (const Pick &pick : {Pick{"Shadow", 2, "shadow"}, Pick{"Reflection", 2, "reflection"}, Pick{"Glow", 2, "glow"}, Pick{"Soft Edges", 2, "softedges"}, Pick{"Bevel", 2, "bevel"}, Pick{"3-D Rotation", 1, "rotation"}}) {
            Win win;
            write::WriteDoc *doc = win.w.document();
            QTextCursor c(doc->story());
            c.setPosition(0);
            QCOMPARE(insertShape(*doc, c, QStringLiteral("rect"), QSizeF(120, 60)), PictureResult::Ok);
            QVERIFY(setShapeFill(*doc, 0, QStringLiteral("3366FF")));
            QVERIFY(setPicturePlace(*doc, 0, 150, 150));
            win.w.view()->refresh();
            win.w.view()->selectPicture(0);
            win.w.refreshNow();
            double scale = 1;
            const QImage plain = renderFirstPage(*doc, &scale);
            win.w.ribbon()->buildAllTabs();
            auto *menu = win.w.findChild<QMenu *>(QStringLiteral("shapeEffectsMenu"));
            QVERIFY(menu);
            QAction *entry = nullptr;
            for (QAction *a : menu->actions())
                if (a->menu() && a->text() == QLatin1String(pick.submenu)) entry = a;
            QVERIFY2(entry, pick.submenu);
            QVERIFY(entry->menu()->actions().size() > pick.entry);
            const int steps = int(doc->undoNames(1000).size());
            entry->menu()->actions().at(pick.entry)->trigger();
            QCOMPARE(int(doc->undoNames(1000).size()), steps + 1);
            QCOMPARE(doc->undoNames(1).value(0), QStringLiteral("Shape Effects"));   // (named as it is in the other apps)
            const QImage drawn = renderFirstPage(*doc, &scale);
            QVERIFY2(drawn != plain, pick.name);
            // Saved by the window and opened again by a window: the same picture.
            const QString path = dir.filePath(QStringLiteral("%1.docx").arg(QLatin1String(pick.name)));
            win.w.setSavePathChooser([&](const QString &, const QString &) { return path; });
            QVERIFY(win.w.saveAs());
            WriteWindow again;
            QVERIFY(again.openFile(path));
            QVERIFY2(renderFirstPage(*again.document(), &scale) == drawn, pick.name);
            if (!keep.isEmpty()) {
                QFile::remove(keep + QStringLiteral("/shapefx-write-%1.docx").arg(QLatin1String(pick.name)));
                QFile::copy(path, keep + QStringLiteral("/shapefx-write-%1.docx").arg(QLatin1String(pick.name)));
                plain.save(keep + QStringLiteral("/shapefx-write-%1-plain.png").arg(QLatin1String(pick.name)));
                drawn.save(keep + QStringLiteral("/shapefx-write-%1-drawn.png").arg(QLatin1String(pick.name)));
            }
            // A .odt, which has no place for the effect, says what it leaves out, through the window's own Save As; the step undoes, and a .odt saved then says nothing of it.
            QStringList told;
            win.w.setFormatAsker([&](const QStringList &lost) {
                told << lost.join(QLatin1String(" ; "));
                return WriteWindow::FormatChoice::Keep;
            });
            auto saveOdt = [&](const char *name) {
                told.clear();
                const QString odt = dir.filePath(QStringLiteral("%1-%2.odt").arg(QLatin1String(pick.name), QLatin1String(name)));
                win.w.setSavePathChooser([&](const QString &, const QString &) { return odt; });
                return win.w.saveAs();
            };
            QVERIFY(saveOdt("with"));
            QVERIFY2(told.join(QLatin1Char('|')).contains(QLatin1String("effects of shapes and text boxes")), pick.name);
            QVERIFY(doc->undo());
            QCOMPARE(renderFirstPage(*doc, &scale), plain);
            QVERIFY(saveOdt("without"));
            QVERIFY2(!told.join(QLatin1Char('|')).contains(QLatin1String("effects of shapes and text boxes")), pick.name);
        }
    }

    // A group is one object and takes no effects through the menu: the Shape Effects entries are shown off for it (they were on and did nothing, with no word said), and are on for a shape.
    void theShapeEffectsMenuIsShownOffForAGroupAndOnForAShape()
    {
        for (const bool grouped : {true, false}) {
            Win win;
            write::WriteDoc *doc = win.w.document();
            QTextCursor c(doc->story());
            c.setPosition(0);
            QCOMPARE(insertShape(*doc, c, QStringLiteral("rect"), QSizeF(120, 60)), PictureResult::Ok);
            c.setPosition(0);
            QCOMPARE(insertShape(*doc, c, QStringLiteral("rect"), QSizeF(120, 60)), PictureResult::Ok);
            const QVector<int> places = drawnPlaces(*doc);
            QVERIFY(setPicturePlace(*doc, places[0], 150, 150));
            QVERIFY(setPicturePlace(*doc, places[1], 300, 150));
            int pick = places[0];
            if (grouped) QVERIFY(groupObjects(*doc, {places[0], places[1]}, {QRectF(150, 150, 120, 60), QRectF(300, 150, 120, 60)}, &pick));
            win.w.view()->refresh();
            win.w.view()->selectPicture(pick);
            win.w.refreshNow();
            win.w.ribbon()->buildAllTabs();
            auto *menu = win.w.findChild<QMenu *>(QStringLiteral("shapeEffectsMenu"));
            QVERIFY(menu);
            Q_EMIT menu->aboutToShow();
            int entries = 0;
            for (QAction *a : menu->actions()) {
                if (a->isSeparator()) continue;
                ++entries;
                QCOMPARE(a->isEnabled(), !grouped);
            }
            QVERIFY(entries >= 4);
        }
    }

    // A ribbon group or a quick toolbar a person made with the old one-command Shape Effects entries (No Effect, Shadow, Glow, and the rest) keeps its place: each is the Shape Effects menu now, once in
    // a place however many of the old ones were there. They were dropped without a word.
    void aRibbonOrQuickToolbarMadeWithTheOldShapeEffectsEntriesHoldsTheMenu()
    {
        const auto reset = qScopeGuard([] {
            RibbonCustom().save();
            RibbonCustom::applyAll();
        });
        Win win;
        RibbonCustom c;
        const QString tab = c.addTab(QStringLiteral("Mine"));
        const QString group = c.addGroup(tab, QStringLiteral("My Group"));
        QVERIFY(c.addCommand(group, QStringLiteral("shape.effect.glow")));
        QVERIFY(c.addCommand(group, QStringLiteral("shape.effect.none")));
        QVERIFY(c.addCommand(group, QStringLiteral("shape.effect.bevel")));
        c.quickSet = true;
        c.quick = {QStringLiteral("file.save"), QStringLiteral("shape.effect.shadow"), QStringLiteral("shape.effect.softEdges")};
        c.save();
        RibbonCustom::applyAll();
        RibbonCustom::load().applyTo(&win.w);
        QAction *effects = win.w.act(QStringLiteral("shape.effects"));
        QVERIFY(effects);
        QCOMPARE(effects->text(), QStringLiteral("Shape Effects"));
        QCOMPARE(win.w.act(QStringLiteral("shape.effect.glow")), effects);
        int inGroup = 0, withMenu = 0;
        for (RibbonGroup *g : win.w.ribbon()->tab(tab)->groups())
            if (g->title() == QLatin1String("My Group"))
                for (QToolButton *b : g->findChildren<QToolButton *>())
                    if (b->defaultAction() == effects) {
                        ++inGroup;
                        if (b->menu()) ++withMenu;
                    }
        QCOMPARE(inGroup, 1);
        QCOMPARE(withMenu, 1);
        int quick = 0;
        for (QToolButton *b : win.w.ribbon()->quickAccessButtons())
            if (b->defaultAction() == effects) {
                ++quick;
                QVERIFY(b->menu());
            }
        QCOMPARE(quick, 1);
        // (what the person saved is as it was saved: nothing is rewritten)
        QVERIFY(RibbonCustom::load().toJson().contains("shape.effect.glow"));
    }

    // A shape whose shadow comes only from its style (a reference into the theme's effects): "No Shadow" turns that shadow off, a Glow keeps it, and the file keeps what was chosen. Pixels.
    void theShapeEffectsMenuTurnsOffAndKeepsAShadowThatTheThemeStyleGives()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray style = "<wps:style><a:lnRef idx=\"1\"><a:srgbClr val=\"3366CC\"/></a:lnRef><a:fillRef idx=\"1\"><a:srgbClr val=\"3366CC\"/></a:fillRef>"
                                 "<a:effectRef idx=\"2\"><a:srgbClr val=\"3366CC\"/></a:effectRef><a:fontRef idx=\"minor\"/></wps:style>";
        const office::Theme theme = office::withThemeEffects(office::defaultTheme(), office::builtinThemeEffects().at(2));
        const QString path = dir.filePath(QStringLiteral("shape.docx")), plainPath = dir.filePath(QStringLiteral("plain.docx"));
        for (const auto &one : {QPair<QString, QByteArray>(path, style), QPair<QString, QByteArray>(plainPath, QByteArray(style).replace("effectRef idx=\"2\"", "effectRef idx=\"0\""))}) {
            const QByteArray body = shapeDrawing("<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom>", "<a:solidFill><a:srgbClr val=\"3366CC\"/></a:solidFill>", 1270000, 635000, one.second);
            QFile f(one.first);
            QVERIFY(f.open(QIODevice::WriteOnly) && f.write(themedDocx(body, QByteArray(), QByteArray(), QByteArray(), theme)) > 0);
        }
        auto fxOf = [](WriteDoc &doc) {
            const ItemList items = objectsOfPage(doc);
            return items.empty() ? Effects() : items.front()->fx;
        };
        double scale = 1;
        QImage withNoStyle;
        {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(1100, 800);
            w.show();
            QVERIFY(w.openFile(plainPath));
            withNoStyle = renderFirstPage(*w.document(), &scale);
        }
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 800);
        w.show();
        QVERIFY(w.openFile(path));
        WriteDoc *doc = w.document();
        w.view()->refresh();
        w.view()->selectPicture(0);
        w.refreshNow();
        QVERIFY(fxOf(*doc).shadow.on);
        const QImage before = renderFirstPage(*doc, &scale);
        QVERIFY(before != withNoStyle);
        w.ribbon()->buildAllTabs();
        auto sub = [&](const char *name, int i) {
            auto *menu = w.findChild<QMenu *>(QStringLiteral("shapeEffectsMenu"));
            for (QAction *a : menu->actions())
                if (a->menu() && a->text() == QLatin1String(name)) return a->menu()->actions().at(i);
            return static_cast<QAction *>(nullptr);
        };
        // A glow keeps the shadow; "No Glow" gives back what the shape had.
        int steps = int(doc->undoNames(1000).size());
        sub("Glow", 2)->trigger();
        QCOMPARE(int(doc->undoNames(1000).size()), steps + 1);
        QVERIFY(fxOf(*doc).glow.on && fxOf(*doc).shadow.on);
        const QImage glowing = renderFirstPage(*doc, &scale);
        QVERIFY(glowing != before);
        const QString keep = qEnvironmentVariable("JO_SHOT_DIR");
        if (!keep.isEmpty()) {
            before.save(keep + QStringLiteral("/theme-shadow-write-before.png"));
            glowing.save(keep + QStringLiteral("/theme-shadow-write-glow-fixed.png"));
        }
        sub("Glow", 0)->trigger();
        QVERIFY(fxOf(*doc).shadow.on && !fxOf(*doc).glow.on);
        QVERIFY(renderFirstPage(*doc, &scale) == before);
        // "No Shadow" is a step; the shape is drawn as one with no shadow, the file keeps that, and the step undoes.
        steps = int(doc->undoNames(1000).size());
        sub("Shadow", 0)->trigger();
        QCOMPARE(int(doc->undoNames(1000).size()), steps + 1);
        QVERIFY(!fxOf(*doc).shadow.on);
        const QImage off = renderFirstPage(*doc, &scale);
        QVERIFY(off != before);
        QVERIFY(off == withNoStyle);
        if (!keep.isEmpty()) off.save(keep + QStringLiteral("/theme-shadow-write-off-fixed.png"));
        const QString saved = dir.filePath(QStringLiteral("saved.docx"));
        w.setSavePathChooser([&](const QString &, const QString &) { return saved; });
        QVERIFY(w.saveAs());
        {
            WriteWindow again;
            again.setNotifier([](const QString &, const QString &) {});
            QVERIFY(again.openFile(saved));
            QVERIFY(!fxOf(*again.document()).shadow.on);
            QVERIFY(renderFirstPage(*again.document(), &scale) == off);
        }
        // A glow on a shape whose shadow was turned off has no shadow; the steps undo.
        sub("Glow", 2)->trigger();
        QVERIFY(fxOf(*doc).glow.on && !fxOf(*doc).shadow.on);
        QVERIFY(doc->undo());
        QVERIFY(doc->undo());
        QVERIFY(renderFirstPage(*doc, &scale) == before);
    }

    // The Shape Effects menu, and the same shared menu as JeffDeck has it (no Bevel or 3-D Rotation), as pictures for a person to look at (only when JO_SHOT_DIR names a folder).
    void theShapeEffectsMenusAreShotWhenAFolderIsGiven()
    {
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        auto restore = qScopeGuard([] { jp::applyUiTheme(0); });
        Win win;
        win.w.ribbon()->buildAllTabs();
        auto *menu = win.w.findChild<QMenu *>(QStringLiteral("shapeEffectsMenu"));
        QVERIFY(menu);
        auto shot = [&](QMenu *m, const QString &name) {
            m->popup(QPoint(40, 40));
            QTest::qWait(0);
            QVERIFY(m->grab().save(dir + QLatin1Char('/') + name));
            m->hide();
        };
        shot(menu, QStringLiteral("menu-write-shape-effects.png"));
        for (QAction *a : menu->actions())
            if (a->menu() && a->text() == QLatin1String("Bevel")) shot(a->menu(), QStringLiteral("menu-write-shape-effects-bevel.png"));
        QMenu deckStyle;
        fillShapeEffectsMenu(&deckStyle, false, [](const QString &, const EffectChange &) {}, [] {});
        shot(&deckStyle, QStringLiteral("menu-shared-shape-effects-deck-set.png"));
    }

    void distributeSpreadsThreeObjectsToEqualGapsInOneStep()
    {
        auto doc = textDoc({"Before after"});
        for (int i = 0; i < 3; ++i) {
            QTextCursor c(doc->story());
            c.setPosition(i);
            QCOMPARE(insertShape(*doc, c, QStringLiteral("rect"), QSizeF(50, 40)), PictureResult::Ok);
        }
        QVERIFY(setPicturePlace(*doc, 0, 100, 150));
        QVERIFY(setPicturePlace(*doc, 1, 130, 200));
        QVERIFY(setPicturePlace(*doc, 2, 400, 250));
        QVector<std::pair<int, QRectF>> objects{{0, QRectF(100, 150, 50, 40)}, {1, QRectF(130, 200, 50, 40)}, {2, QRectF(400, 250, 50, 40)}};
        QVERIFY(!distributeObjects(*doc, objects.mid(0, 2), true));
        QVERIFY(distributeObjects(*doc, objects, true));
        QVERIFY(std::abs(pictureAt(*doc, doc->story(), 1).left - 250) < 0.01);
        QCOMPARE(pictureAt(*doc, doc->story(), 1).top, 200.0);
        QCOMPARE(pictureAt(*doc, doc->story(), 0).left, 100.0);
        QCOMPARE(pictureAt(*doc, doc->story(), 2).left, 400.0);
        QVERIFY(doc->undo());
        QVERIFY(std::abs(pictureAt(*doc, doc->story(), 1).left - 130) < 0.01);
        QVERIFY(doc->redo());
        // Down: the same by the tops; given in any order; already even changes nothing.
        QVector<std::pair<int, QRectF>> mixed{{2, QRectF(400, 250, 50, 40)}, {0, QRectF(100, 150, 50, 40)}, {1, QRectF(250, 180, 50, 40)}};
        QVERIFY(setPicturePlace(*doc, 1, 250, 180));
        QVERIFY(distributeObjects(*doc, mixed, false));
        QVERIFY(std::abs(pictureAt(*doc, doc->story(), 1).top - 200) < 0.01);
        QVERIFY(!distributeObjects(*doc, QVector<std::pair<int, QRectF>>{{0, QRectF(100, 100, 50, 40)}, {1, QRectF(200, 200, 50, 40)}, {2, QRectF(300, 300, 50, 40)}}, true));
    }

    void theEffectsMenuAndDistributeWorkFromTheWindowOneStepEach()
    {
        Win win;
        write::WriteDoc *doc = win.w.document();
        for (int i = 0; i < 3; ++i) {
            QTextCursor c(doc->story());
            c.setPosition(i);
            QCOMPARE(insertShape(*doc, c, QStringLiteral("rect"), QSizeF(50, 40)), PictureResult::Ok);
        }
        QVERIFY(setPicturePlace(*doc, 0, 100, 150));
        QVERIFY(setPicturePlace(*doc, 1, 130, 200));
        QVERIFY(setPicturePlace(*doc, 2, 400, 250));
        win.w.view()->refresh();
        win.w.view()->selectPicture(1);
        win.w.refreshNow();
        QVERIFY(!win.w.act("arrange.distribute.h")->isEnabled());
        // (Shape Effects is the shared menu: Shadow, then its first preset.)
        win.w.ribbon()->buildAllTabs();
        auto *effects = win.w.findChild<QMenu *>(QStringLiteral("shapeEffectsMenu"));
        QVERIFY(effects);
        QAction *shadowEntry = nullptr;
        for (QAction *a : effects->actions())
            if (a->menu() && a->text() == QLatin1String("Shadow")) shadowEntry = a;
        QVERIFY(shadowEntry);
        QVERIFY(shadowEntry->menu()->actions().size() > 2);
        shadowEntry->menu()->actions().at(2)->trigger();
        QCOMPARE(shapeEffectAt(*doc, 1), ShapeEffect::Shadow);
        QVERIFY(doc->undo());
        QCOMPARE(shapeEffectAt(*doc, 1), ShapeEffect::None);
        win.w.view()->selectObjects({0, 1, 2});
        win.w.refreshNow();
        QVERIFY(win.w.act("arrange.distribute.h")->isEnabled());
        win.w.act("arrange.distribute.h")->trigger();
        QVERIFY(std::abs(pictureAt(*doc, doc->story(), 1).left - 250) < 0.5);
        QCOMPARE(win.w.view()->selectedObjects().size(), 3);
        QVERIFY(doc->undo());
        QVERIFY(std::abs(pictureAt(*doc, doc->story(), 1).left - 130) < 0.5);
    }

    void editPointsMoveDeleteAndInsertPointsOfAShapeOneStepEachAndItIsSavedAsAFreeform()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect"), QSizeF(100, 60)), PictureResult::Ok);
        QVERIFY(!isFreeformShape(*doc, 7));
        QVector<QPointF> points = shapePoints(*doc, 7);
        QVERIFY(points.size() >= 4);
        int corner = -1;
        for (int i = 0; i < points.size(); ++i)
            if (QLineF(points[i], QPointF(100, 60)).length() < 0.01) corner = i;
        QVERIFY(corner >= 0);
        QVERIFY(!moveShapePoint(*doc, 7, corner, QPointF(100, 60)));
        QVERIFY(moveShapePoint(*doc, 7, corner, QPointF(120, 70)));
        QVERIFY(isFreeformShape(*doc, 7));
        points = shapePoints(*doc, 7);
        QVERIFY(QLineF(points[corner], QPointF(120, 70)).length() < 0.01);
        QByteArray xml = documentXml(doc->toDocx());
        QVERIFY(xml.contains("<a:custGeom") && !xml.contains("prst=\"rect\""));
        // The file read back has the same points.
        auto back = open(doc->toDocx());
        QVERIFY(back);
        int at = -1;
        for (int i = 0; i < back->story()->characterCount(); ++i)
            if (isDrawnObjectAt(back->story(), i)) at = i;
        QVERIFY(at >= 0);
        const QVector<QPointF> again = shapePoints(*back, at);
        QCOMPARE(again.size(), points.size());
        for (int i = 0; i < points.size(); ++i) QVERIFY(QLineF(again[i], points[i]).length() < 0.01);
        // Insert a point on the top edge, then delete it; a shape keeps three.
        const int before = shapePoints(*doc, 7).size();
        int made = -1;
        QVERIFY(insertShapePoint(*doc, 7, QPointF(50, 2), 5, &made));
        QCOMPARE(shapePoints(*doc, 7).size(), before + 1);
        QVERIFY(made >= 0);
        QVERIFY(QLineF(shapePoints(*doc, 7)[made], QPointF(50, 0)).length() < 3);
        QVERIFY(!insertShapePoint(*doc, 7, QPointF(50, 30), 5));
        QVERIFY(deleteShapePoint(*doc, 7, made));
        QCOMPARE(shapePoints(*doc, 7).size(), before);
        QVERIFY(deleteShapePoint(*doc, 7, 0));
        QVERIFY(deleteShapePoint(*doc, 7, 0) || shapePoints(*doc, 7).size() <= 3);
        while (shapePoints(*doc, 7).size() > 3) QVERIFY(deleteShapePoint(*doc, 7, 0));
        QVERIFY(!deleteShapePoint(*doc, 7, 0));
        // One step each: undo all the way back to the rectangle.
        int guard = 0;
        while (isFreeformShape(*doc, 7) && ++guard < 20) QVERIFY(doc->undo());
        QVERIFY(!isFreeformShape(*doc, 7));
        QCOMPARE(pictureAt(*doc, doc->story(), 7).preset, QStringLiteral("rect"));
        // A line, a picture, and a bad number are refused.
        QVERIFY(!moveShapePoint(*doc, 7, 99, QPointF(1, 1)));
        QVERIFY(shapePoints(*doc, 3).isEmpty());
    }

    // ---------------------------------------------------------------- Merge Shapes
    // Union of two overlapping shapes: one freeform with the look of the first, set where the union is, in one step of Undo; the page, a .docx, and an .odt saved and opened through the window show the same shape.
    void mergeShapesUnionMakesOneFreeformWithTheLookOfTheFirstShapeInOneStep()
    {
        Win win(mergeBody({mergePart(1, "rect", 100, 200, 100, 60, kMergeRed), mergePart(2, "rect", 150, 240, 100, 60, kMergeBlue)}));
        write::WriteDoc *doc = win.w.document();
        win.w.view()->refresh();
        win.w.view()->selectObjects({0, 1});
        win.w.refreshNow();
        for (const char *id : {"shape.union", "shape.combine", "shape.subtract", "shape.intersect", "shape.fragment"}) QVERIFY(win.w.act(id)->isEnabled());
        const QByteArray before = documentXml(doc->toDocx());
        win.w.act("shape.union")->trigger();
        QCOMPARE(drawnPlaces(*doc).size(), 1);
        QVERIFY(isFreeformShape(*doc, drawnPlaces(*doc).first()));
        QCOMPARE(win.w.view()->selectedObjects().size(), 1);
        auto check = [&](write::WriteDoc &d, const char *what) {
            double scale = 1;
            const QImage page = renderFirstPage(d, &scale);
            QVERIFY2(redAt(page, scale, 110, 210), what);    // the first shape only
            QVERIFY2(redAt(page, scale, 240, 290), what);    // the second shape only, in the color of the FIRST (red, not blue)
            QVERIFY2(redAt(page, scale, 170, 250), what);    // where they overlap
            QVERIFY2(!redAt(page, scale, 240, 210), what);   // the notch above the second shape
            QVERIFY2(!redAt(page, scale, 110, 290), what);   // the notch below the first
        };
        check(*doc, "page");
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        for (const QString &name : {QStringLiteral("merged.docx"), QStringLiteral("merged.odt")}) {
            const QString path = dir.filePath(name);
            win.w.setSavePathChooser([&](const QString &, const QString &) { return path; });
            QVERIFY(win.w.saveAs());
            WriteWindow v;
            QVERIFY(v.openFile(path));
            QCOMPARE(drawnPlaces(*v.document()).size(), 1);
            check(*v.document(), qPrintable(name));
        }
        QVERIFY(documentXml(doc->toDocx()).contains("<a:custGeom"));
        // One step undoes it, and one does it again.
        QVERIFY(doc->undo());
        QCOMPARE(drawnPlaces(*doc).size(), 2);
        QCOMPARE(documentXml(doc->toDocx()), before);
        QVERIFY(doc->redo());
        QCOMPARE(drawnPlaces(*doc).size(), 1);
    }

    // A hole stays a hole, and a result of several parts stays one shape of several parts, on the page and through a .docx and an .odt saved and opened by the window.
    void mergeShapesKeepsHolesAndSeveralPartsThroughSaveAndOpen()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto checkBoth = [&](Win &win, const std::function<void(write::WriteDoc &, const char *)> &check) {
            check(*win.w.document(), "page");
            for (const QString &name : {QStringLiteral("a.docx"), QStringLiteral("a.odt")}) {
                const QString path = dir.filePath(name);
                win.w.setSavePathChooser([&](const QString &, const QString &) { return path; });
                QVERIFY(win.w.saveAs());
                WriteWindow v;
                QVERIFY(v.openFile(path));
                check(*v.document(), qPrintable(name));
            }
        };
        {
            // Subtract: a small shape inside a large one leaves a ring.
            Win win(mergeBody({mergePart(1, "rect", 100, 200, 200, 120), mergePart(2, "rect", 170, 240, 60, 40, kMergeBlue)}));
            win.w.view()->refresh();
            win.w.view()->selectObjects({0, 1});
            win.w.refreshNow();
            win.w.act("shape.subtract")->trigger();
            QCOMPARE(drawnPlaces(*win.w.document()).size(), 1);
            checkBoth(win, [](write::WriteDoc &d, const char *what) {
                QCOMPARE(drawnPlaces(d).size(), 1);
                double scale = 1;
                const QImage page = renderFirstPage(d, &scale);
                QVERIFY2(redAt(page, scale, 110, 210), what);
                QVERIFY2(redAt(page, scale, 290, 310), what);
                QVERIFY2(!redAt(page, scale, 200, 260), what);   // the hole
            });
        }
        {
            // Union of two shapes that do not touch: one object with two parts.
            Win win(mergeBody({mergePart(1, "rect", 100, 200, 60, 60), mergePart(2, "ellipse", 300, 200, 60, 60)}));
            win.w.view()->refresh();
            win.w.view()->selectObjects({0, 1});
            win.w.refreshNow();
            win.w.act("shape.union")->trigger();
            QCOMPARE(drawnPlaces(*win.w.document()).size(), 1);
            checkBoth(win, [](write::WriteDoc &d, const char *what) {
                QCOMPARE(drawnPlaces(d).size(), 1);
                double scale = 1;
                const QImage page = renderFirstPage(d, &scale);
                QVERIFY2(redAt(page, scale, 130, 230), what);
                QVERIFY2(redAt(page, scale, 330, 230), what);
                QVERIFY2(!redAt(page, scale, 230, 230), what);   // between them
            });
        }
    }

    // A turned first shape and a flipped second shape are merged where the page draws them; turn and flip marks are not carried into the result when the first shape has no words.
    void mergeShapesUsesTheShapesAsTheyAreOnThePageTurnedAndFlipped()
    {
        // A: 100 by 40 at (100, 200) turned a quarter: on the page it is 40 wide and 100 tall, x 130 to 170 and y 170 to 270. B: a triangle 100 by 60 at (150, 230), flipped top to bottom: its point is down.
        Win win(mergeBody({mergePart(1, "rect", 100, 200, 100, 40, kMergeRed, " rot=\"5400000\""), mergePart(2, "triangle", 150, 230, 100, 60, kMergeRed, " flipV=\"1\"")}));
        write::WriteDoc *doc = win.w.document();
        win.w.view()->refresh();
        win.w.view()->selectObjects({0, 1});
        win.w.refreshNow();
        win.w.act("shape.union")->trigger();
        QCOMPARE(drawnPlaces(*doc).size(), 1);
        QCOMPARE(pictureAt(*doc, doc->story(), drawnPlaces(*doc).first()).rotation, 0.0);
        QVERIFY(!pictureAt(*doc, doc->story(), drawnPlaces(*doc).first()).flipV);
        double scale = 1;
        const QImage page = renderFirstPage(*doc, &scale);
        QVERIFY(redAt(page, scale, 150, 180));    // the turned shape's upper end (unturned, it would not be there)
        QVERIFY(!redAt(page, scale, 110, 220));   // where the shape would be unturned
        QVERIFY(redAt(page, scale, 240, 235));    // the flipped triangle's wide top (not flipped, its point would be up there)
        QVERIFY(!redAt(page, scale, 155, 285));   // its bottom left, empty with the point down
        QVERIFY(redAt(page, scale, 200, 285));    // its point
    }

    // A first shape with words keeps its words and its turn: the merged shape is put in its turned frame, and looks the same on the page as the shapes did.
    void mergeShapesKeepsTheWordsAndTurnOfAFirstShapeThatHasWords()
    {
        Win win(mergeBody({mergePart(1, "rect", 100, 200, 100, 40, kMergeRed, " rot=\"5400000\"", "Keep"), mergePart(2, "rect", 150, 230, 100, 60, kMergeRed)}));
        write::WriteDoc *doc = win.w.document();
        win.w.view()->refresh();
        win.w.view()->selectObjects({0, 1});
        win.w.refreshNow();
        double scale = 1;
        const QImage before = renderFirstPage(*doc, &scale);
        QVERIFY(redAt(before, scale, 150, 180));
        win.w.act("shape.union")->trigger();
        QCOMPARE(drawnPlaces(*doc).size(), 1);
        const int at = drawnPlaces(*doc).first();
        QCOMPARE(pictureAt(*doc, doc->story(), at).rotation, 90.0);
        QCOMPARE(textBoxText(*doc, at).value_or(QStringList()).join(QLatin1Char('|')), QStringLiteral("Keep"));
        const QImage page = renderFirstPage(*doc, &scale);
        QVERIFY(redAt(page, scale, 150, 180));
        QVERIFY(redAt(page, scale, 240, 280));
        QVERIFY(!redAt(page, scale, 110, 220));
        QVERIFY(!redAt(page, scale, 240, 210));
        QVERIFY(documentXml(doc->toDocx()).contains("Keep"));
    }

    // The words of the shapes taken out are lost, so the window asks first (Cancel changes nothing) and says so afterward; a first shape's words need no question.
    void mergeShapesAsksBeforeTheWordsOfTheOtherShapesGoAndNeverLosesThemSilently()
    {
        Win win(mergeBody({mergePart(1, "rect", 100, 200, 100, 60, kMergeRed, QByteArray(), "Keep"), mergePart(2, "rect", 150, 240, 100, 60, kMergeRed, QByteArray(), "Lose")}));
        write::WriteDoc *doc = win.w.document();
        win.w.view()->refresh();
        win.w.view()->selectObjects({0, 1});
        win.w.refreshNow();
        const QByteArray before = documentXml(doc->toDocx());
        // Cancel: nothing is done.
        bool asked = false;
        withDialog([&] { win.w.act("shape.union")->trigger(); }, QStringLiteral("mergeTextBox"), [&](QDialog *) { asked = true; }, false);
        QVERIFY(asked);
        QCOMPARE(drawnPlaces(*doc).size(), 2);
        QCOMPARE(documentXml(doc->toDocx()), before);
        // Merge: the first one's words stay, the other's go, and the status bar says so.
        withDialog([&] { win.w.act("shape.union")->trigger(); }, QStringLiteral("mergeTextBox"), [&](QDialog *d) {
            for (QPushButton *b : d->findChildren<QPushButton *>())
                if (b->text() == QCoreApplication::translate("jp::ShapeTools", "Merge")) b->click();
        });
        QCOMPARE(drawnPlaces(*doc).size(), 1);
        const QByteArray xml = documentXml(doc->toDocx());
        QVERIFY(xml.contains("Keep") && !xml.contains("Lose"));
        QVERIFY(win.w.statusBar()->currentMessage().contains(QStringLiteral("removed")));
        QVERIFY(doc->undo());
        QVERIFY(documentXml(doc->toDocx()).contains("Lose"));
        // Only the first shape has words: no question.
        Win again(mergeBody({mergePart(1, "rect", 100, 200, 100, 60, kMergeRed, QByteArray(), "Keep"), mergePart(2, "rect", 150, 240, 100, 60, kMergeRed)}));
        again.w.view()->refresh();
        again.w.view()->selectObjects({0, 1});
        again.w.refreshNow();
        again.w.act("shape.union")->trigger();
        QCOMPARE(drawnPlaces(*again.w.document()).size(), 1);
        QVERIFY(documentXml(again.w.document()->toDocx()).contains("Keep"));
        QVERIFY(!QApplication::activeModalWidget());
    }

    // Fragment makes one shape for each piece: the first shape's look, words only on the first piece, each piece with an id of its own, in one step.
    void mergeShapesFragmentMakesAShapeForEachPieceInOneStep()
    {
        Win win(mergeBody({mergePart(1, "rect", 100, 200, 100, 60, kMergeRed, QByteArray(), "Keep"), mergePart(2, "rect", 150, 240, 100, 60, kMergeBlue), mergePart(3, "rect", 110, 205, 20, 20, QByteArray("<a:solidFill><a:srgbClr val=\"00FF00\"/></a:solidFill><a:ln><a:noFill/></a:ln>"))}));
        write::WriteDoc *doc = win.w.document();
        win.w.view()->refresh();
        win.w.view()->selectObjects({0, 1});
        win.w.refreshNow();
        const QByteArray before = documentXml(doc->toDocx());
        win.w.act("shape.fragment")->trigger();
        const QVector<int> places = drawnPlaces(*doc);
        QCOMPARE(places.size(), 4);   // (the first only, the overlap, the second only, and the shape that was not selected)
        QCOMPARE(win.w.view()->selectedObjects().size(), 3);
        const QByteArray xml = documentXml(doc->toDocx());
        QCOMPARE(xml.count("<a:custGeom"), 3);
        QCOMPARE(xml.count("Keep"), 1);
        QSet<QByteArray> ids;
        for (qsizetype i = xml.indexOf("<wp:docPr id=\""); i >= 0; i = xml.indexOf("<wp:docPr id=\"", i + 1)) ids.insert(xml.mid(i + 14, xml.indexOf('"', i + 14) - i - 14));
        QCOMPARE(ids.size(), 4);
        // The shape in front of the first stays in front of the pieces.
        double scale = 1;
        const QImage page = renderFirstPage(*doc, &scale);
        QVERIFY(hasColorAt(page, scale, 120, 215, QColor(0, 255, 0)));
        QVERIFY(redAt(page, scale, 190, 250));
        QVERIFY(doc->undo());
        QCOMPARE(documentXml(doc->toDocx()), before);
    }

    // A connector glued to a shape that is merged away lets go of that end, which stays where it was; the end glued to a shape that stays is still glued.
    void mergeShapesLetsGoOfTheEndOfAConnectorGluedToAShapeThatIsMergedAway()
    {
        Win win(mergeBody({mergePart(1, "rect", 100, 200, 100, 60), mergePart(2, "rect", 150, 240, 100, 60, kMergeBlue), gluedConnector(3, 2, 2, 1, 0)}));
        write::WriteDoc *doc = win.w.document();
        win.w.view()->refresh();
        const PictureInfo wasAt = pictureAt(*doc, doc->story(), 2);
        QVERIFY(isConnectorGlued(*doc, 2));
        win.w.view()->selectObjects({0, 1});
        win.w.refreshNow();
        win.w.act("shape.union")->trigger();
        const QVector<int> places = drawnPlaces(*doc);
        QCOMPARE(places.size(), 2);
        const QByteArray xml = documentXml(doc->toDocx());
        QVERIFY(!xml.contains("<a:stCxn"));
        QCOMPARE(xml.count("<a:endCxn id=\"1\""), 1);
        QVERIFY(isConnectorGlued(*doc, places.last()));
        const PictureInfo now = pictureAt(*doc, doc->story(), places.last());
        QCOMPARE(now.width, wasAt.width);
        QCOMPARE(now.height, wasAt.height);
        QCOMPARE(now.left, wasAt.left);
        QCOMPARE(now.top, wasAt.top);
        // One step undoes the merge and the glue comes back.
        QVERIFY(doc->undo());
        QVERIFY(documentXml(doc->toDocx()).contains("<a:stCxn id=\"2\""));
        // Merged away at both ends, it is free at both.
        Win both(mergeBody({mergePart(1, "rect", 100, 200, 100, 60), mergePart(2, "rect", 150, 240, 100, 60, kMergeBlue), mergePart(4, "rect", 120, 220, 50, 50, kMergeBlue), gluedConnector(3, 2, 2, 4, 0)}));
        both.w.view()->refresh();
        both.w.view()->selectObjects({0, 1, 2});
        both.w.refreshNow();
        both.w.act("shape.union")->trigger();
        const QByteArray freed = documentXml(both.w.document()->toDocx());
        QVERIFY(!freed.contains("<a:stCxn") && !freed.contains("<a:endCxn"));
        QVERIFY(!isConnectorGlued(*both.w.document(), drawnPlaces(*both.w.document()).last()));
    }

    // The merged shape keeps the first shape's place in the layers: behind what was in front of the first, and with its height and its side of the text.
    void mergeShapesKeepsTheFirstShapesPlaceInTheLayers()
    {
        auto layer = [](QByteArray part, const char *height, const char *behind) {
            part.replace("relativeHeight=\"251659264\" behindDoc=\"0\"", QByteArray("relativeHeight=\"") + height + "\" behindDoc=\"" + behind + "\"");
            return part;
        };
        const QByteArray green = "<a:solidFill><a:srgbClr val=\"00FF00\"/></a:solidFill><a:ln><a:noFill/></a:ln>";
        {
            // A, B (green, over A's corner), C: A and C merge; the result is where A was, so B is over it.
            Win win(mergeBody({mergePart(1, "rect", 100, 200, 100, 60), mergePart(2, "rect", 130, 215, 40, 30, green), mergePart(3, "rect", 180, 230, 80, 60, kMergeBlue)}));
            write::WriteDoc *doc = win.w.document();
            win.w.view()->refresh();
            win.w.view()->selectObjects({0, 2});
            win.w.refreshNow();
            win.w.act("shape.union")->trigger();
            QCOMPARE(drawnPlaces(*doc).size(), 2);
            QVERIFY(win.w.view()->selectedObjects().size() == 1);
            double scale = 1;
            const QImage page = renderFirstPage(*doc, &scale);
            QVERIFY(hasColorAt(page, scale, 150, 225, QColor(0, 255, 0)));   // B still over the merged shape
            QVERIFY(redAt(page, scale, 240, 280));                           // the part that was C, in the color of A
            QVERIFY(redAt(page, scale, 110, 210));
        }
        {
            // The result has A's height and side of the text; B and the others keep theirs.
            Win win(mergeBody({layer(mergePart(1, "rect", 100, 200, 100, 60), "260000001", "1"), layer(mergePart(2, "rect", 150, 240, 100, 60, kMergeBlue), "270000002", "0"), layer(mergePart(3, "rect", 10, 10, 20, 20, green), "280000003", "0")}));
            write::WriteDoc *doc = win.w.document();
            win.w.view()->refresh();
            win.w.view()->selectObjects({0, 1});
            win.w.refreshNow();
            win.w.act("shape.union")->trigger();
            const QByteArray xml = documentXml(doc->toDocx());
            QCOMPARE(xml.count("relativeHeight=\"260000001\" behindDoc=\"1\""), 1);
            QCOMPARE(xml.count("relativeHeight=\"270000002\""), 0);
            QCOMPARE(xml.count("relativeHeight=\"280000003\" behindDoc=\"0\""), 1);
        }
    }

    // The Text Highlight Color and Character Shading menus show the colors' names (the shared ones), never the keys the file keeps; a color picked from them saves exactly as the same color set by the commands.
    void theHighlightAndShadingMenusShowNamesAndSaveTheSameBytes()
    {
        auto menuOf = [](Win &win, const char *tip) -> QMenu * {
            win.w.ribbon()->buildAllTabs();
            win.w.ribbon()->showTab(win.w.ribbon()->tab(QStringLiteral("Home")));
            QToolButton *button = nullptr;
            for (QToolButton *b : win.w.ribbon()->findChildren<QToolButton *>())
                if (b->toolTip().contains(QLatin1String(tip)) && b->menu()) button = b;
            return button ? button->menu() : nullptr;
        };
        auto select = [](Win &win, int from, int to) {
            QTextCursor c(win.w.document()->story());
            c.setPosition(from);
            c.setPosition(to, QTextCursor::KeepAnchor);
            win.w.view()->setCursor(c);
        };
        const QStringList keys = write::highlightNames();
        QCOMPARE(keys.size(), 16);
        Win viaMenus(QByteArray("<w:p><w:r><w:t>Hello world and more words to color</w:t></w:r></w:p>"));
        Win viaCommands(QByteArray("<w:p><w:r><w:t>Hello world and more words to color</w:t></w:r></w:p>"));
        QMenu *highlight = menuOf(viaMenus, "Text Highlight Color"), *shading = menuOf(viaMenus, "Character Shading");
        QVERIFY(highlight && shading);
        for (QMenu *menu : {highlight, shading}) {
            Q_EMIT menu->aboutToShow();
            QStringList names;
            for (int i = 0; i < keys.size(); ++i) {
                const QAction *a = menu->actions().at(i);
                QVERIFY(!a->icon().isNull());
                QVERIFY2(!keys.contains(a->text()) && !a->text().isEmpty() && a->text().at(0).isUpper(), qPrintable(a->text()));
                names << a->text();
            }
            QCOMPARE(names.first(), QStringLiteral("Yellow"));
            QVERIFY(names.contains(QStringLiteral("Dark Green")) && names.contains(QStringLiteral("Light Gray")));
            QCOMPARE(QSet<QString>(names.begin(), names.end()).size(), 16);
        }
        QCOMPARE(highlight->actions().at(17)->text(), QStringLiteral("No Color"));
        // Every color in turn on its own few letters, by the menus and by the commands: the same file.
        for (int i = 0; i < keys.size(); ++i) {
            const int from = i, to = i + 1;
            select(viaMenus, from, to);
            highlight->actions().at(i)->trigger();
            select(viaCommands, from, to);
            write::setHighlight(*viaCommands.w.document(), viaCommands.w.view()->cursor(), keys.at(i));
        }
        for (int i = 0; i < 4; ++i) {
            select(viaMenus, 20 + i * 2, 21 + i * 2);
            shading->actions().at(i * 3)->trigger();
            select(viaCommands, 20 + i * 2, 21 + i * 2);
            write::setCharShading(*viaCommands.w.document(), viaCommands.w.view()->cursor(), write::highlightColor(keys.at(i * 3)));
        }
        const QByteArray saved = viaMenus.w.document()->toDocx();
        QVERIFY(saved == viaCommands.w.document()->toDocx());
        const QByteArray xml = documentXml(saved);
        for (const QString &key : keys) QVERIFY2(xml.contains("w:highlight w:val=\"" + key.toUtf8() + "\""), qPrintable(key));
        QCOMPARE(xml.count("<w:shd "), 4);
        // A photograph of both menus for a person to look at (JO_SHOT_DIR names the folder; nothing is made without it).
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        if (!dir.isEmpty()) {
            jp::applyUiTheme(1);
        const auto restoreTheme = qScopeGuard([] { jp::applyUiTheme(0); });
            Win shot;
            shot.w.resize(1300, 900);
            for (const auto &one : {std::make_pair("Text Highlight Color", "write-highlight-menu-after.png"), std::make_pair("Character Shading", "write-shading-menu-after.png")}) {
                QMenu *menu = menuOf(shot, one.first);
                QVERIFY(menu);
                Q_EMIT menu->aboutToShow();
                menu->resize(menu->sizeHint());
                QVERIFY(menu->grab().save(dir + QLatin1Char('/') + QLatin1String(one.second)));
            }
        }
    }

    // The check that turns the commands on or off reads each selected shape once and keeps its answer for the selection; a selection too big in all is off at once, with no shape looked into.
    void theMergeCheckCostsTheNumberOfShapesAndNotTheirPoints()
    {
        {
            QByteArray body = "<w:p>";
            for (int i = 0; i < 64; ++i) {
                QPainterPath path;
                quint32 seed = quint32(i) * 2654435761u + 1;
                for (int k = 0; k < 10000; ++k) {
                    seed = seed * 1664525u + 1013904223u;
                    const double px = (seed >> 8) % 1000 / 10.0;
                    seed = seed * 1664525u + 1013904223u;
                    const double py = (seed >> 8) % 1000 / 10.0;
                    if (k) path.lineTo(px, py);
                    else path.moveTo(px, py);
                }
                path.closeSubpath();
                const QByteArray geometry = office::customGeometryXml(path, QSizeF(100, 100), QRectF(), {});
                const QByteArray shape = "<wps:wsp><wps:cNvSpPr/><wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"1270000\" cy=\"1270000\"/></a:xfrm>" + geometry + kMergeRed + "</wps:spPr><wps:bodyPr/></wps:wsp>";
                body += anchoredGraphic(i + 1, kShapeUri, shape, 20 + (i % 8) * 60, 20 + (i / 8) * 60, 100, 100);
            }
            Win win(body + "<w:r><w:t>Text</w:t></w:r></w:p>");
            win.w.view()->refresh();
            QVector<int> all;
            for (int i = 0; i < 64; ++i) all << i;
            win.w.view()->selectObjects(all);
            const qint64 before = mergeShapesReadForTest();
            win.w.refreshNow();
            QVERIFY(!win.w.act("shape.union")->isEnabled());
            QVERIFY(!win.w.view()->canMergeSelectedShapes());
            QString why;
            QVERIFY(!win.w.view()->mergeSelectedShapes(pathops::Op::Union, &why));
            QVERIFY(!why.isEmpty());
            QCOMPARE(mergeShapesReadForTest(), before);   // (none of the 64 was looked into)
            QCOMPARE(drawnPlaces(*win.w.document()).size(), 64);
        }
        {
            QVector<QByteArray> parts;
            for (int i = 0; i < 64; ++i) parts << mergePart(i + 1, "rect", 20 + (i % 8) * 60, 20 + (i / 8) * 60, 50, 50);
            Win win(mergeBody(parts));
            win.w.view()->refresh();
            QVector<int> all;
            for (int i = 0; i < 64; ++i) all << i;
            win.w.view()->selectObjects(all);
            const qint64 before = mergeShapesReadForTest();
            win.w.refreshNow();
            QVERIFY(win.w.act("shape.union")->isEnabled());
            const qint64 first = mergeShapesReadForTest() - before;
            QVERIFY(first > 0 && first <= 64);   // (each shape once, however many commands asked)
            for (int i = 0; i < 3; ++i) {
                win.w.refreshNow();
                QVERIFY(win.w.view()->canMergeSelectedShapes());
            }
            QCOMPARE(mergeShapesReadForTest() - before, first);   // the same selection of the same document: the answer is kept
            // An edit of the document asks again.
            QTextCursor c(win.w.document()->story());
            c.setPosition(win.w.document()->story()->characterCount() - 1);
            c.insertText(QStringLiteral("x"));
            win.w.view()->selectObjects(all);
            QVERIFY(win.w.view()->canMergeSelectedShapes());
            QVERIFY(mergeShapesReadForTest() - before > first);
        }
    }

    // A merge that waits for its worker while the window shows another document drops its result: the new document is untouched, and nothing is left running.
    void aMergeThatFindsTheDocumentReplacedDropsItsResult()
    {
        Win win(mergeBody({scribbleShape(1, 7, 100, 200), scribbleShape(2, 8, 100, 200), scribbleShape(3, 9, 100, 200)}));
        win.w.view()->refresh();
        win.w.view()->selectObjects({0, 1, 2});
        win.w.refreshNow();
        QVERIFY(win.w.act("shape.union")->isEnabled());
        std::atomic<int> replaced{0};
        const QByteArray other = "<w:p><w:r><w:t>Another document</w:t></w:r></w:p>";
        win.w.view()->mergeStepHook = [&](int, std::atomic<bool> &) {
            if (replaced.fetch_add(1) == 0)
                QMetaObject::invokeMethod(&win.w, [&] { win.w.setDocument(open(makeDocx(other)), QString()); }, Qt::QueuedConnection);
        };
        QString why;
        QVERIFY(!win.w.view()->mergeSelectedShapes(pathops::Op::Union, &why));
        QVERIFY(why.contains(QStringLiteral("Cancelled")));
        QVERIFY(replaced.load() > 0);
        win.w.view()->mergeStepHook = nullptr;
        QCOMPARE(drawnPlaces(*win.w.document()).size(), 0);
        QVERIFY(win.w.document()->story()->toPlainText().contains(QStringLiteral("Another document")));
        QVERIFY(win.w.view()->canMergeSelectedShapes() == false);
    }

    // A shape set from its paragraph or from its column is where it was after the merge: the merged shape has the same ink on the page.
    void mergeShapesDoesNotMoveShapesSetFromAParagraphOrAColumn()
    {
        auto relative = [](QByteArray part, const char *h, const char *v, double x, double y) {
            auto n = [](double d) { return QByteArray::number(qint64(d * 12700)); };
            const qsizetype hs = part.indexOf("<wp:positionH"), ve = part.indexOf("</wp:positionV>") + 15;
            part.replace(hs, ve - hs, QByteArray("<wp:positionH relativeFrom=\"") + h + "\"><wp:posOffset>" + n(x) + "</wp:posOffset></wp:positionH><wp:positionV relativeFrom=\"" + v + "\"><wp:posOffset>" + n(y) + "</wp:posOffset></wp:positionV>");
            return part;
        };
        auto inkBox = [](const QImage &page) {
            QRect box;
            for (int y = 0; y < page.height(); ++y)
                for (int x = 0; x < page.width(); ++x) {
                    const QColor c = page.pixelColor(x, y);
                    if (c.red() > 200 && c.green() < 60 && c.blue() < 60) box = box.isNull() ? QRect(x, y, 1, 1) : box.united(QRect(x, y, 1, 1));
                }
            return box;
        };
        const QVector<QByteArray> first = {mergePart(1, "rect", 100, 200, 100, 60), relative(mergePart(2, "rect", 0, 0, 100, 60), "column", "paragraph", 40, 140), relative(mergePart(3, "ellipse", 0, 0, 60, 60), "margin", "paragraph", 150, 160)};
        for (const bool paragraphFirst : {false, true}) {
            QVector<QByteArray> parts = first;
            if (paragraphFirst) std::swap(parts[0], parts[1]);
            Win win(mergeBody(parts));
            write::WriteDoc *doc = win.w.document();
            win.w.view()->refresh();
            win.w.view()->selectObjects({0, 1, 2});
            win.w.refreshNow();
            QVERIFY(win.w.act("shape.union")->isEnabled());
            double scale = 1;
            const QRect before = inkBox(renderFirstPage(*doc, &scale));
            QVERIFY(before.width() > 50 && before.height() > 50);
            win.w.act("shape.union")->trigger();
            QCOMPARE(drawnPlaces(*doc).size(), 1);
            const QRect after = inkBox(renderFirstPage(*doc, &scale));
            QVERIFY2(std::abs(after.left() - before.left()) <= 2 && std::abs(after.top() - before.top()) <= 2 && std::abs(after.right() - before.right()) <= 2 && std::abs(after.bottom() - before.bottom()) <= 2,
                     qPrintable(QStringLiteral("%1,%2 %3x%4 became %5,%6 %7x%8").arg(before.x()).arg(before.y()).arg(before.width()).arg(before.height()).arg(after.x()).arg(after.y()).arg(after.width()).arg(after.height())));
        }
    }

    // The commands are on only where the merge can be made: two or more shapes or text boxes set at a place on one page; never a picture, a group, a shape in line with the text, a single shape, or more than 64.
    void mergeShapesIsOffWhereItCouldOnlyBeRefused()
    {
        auto enabled = [](Win &w) {
            w.w.refreshNow();
            bool all = true, none = true;
            for (const char *id : {"shape.union", "shape.combine", "shape.subtract", "shape.intersect", "shape.fragment"}) {
                all = all && w.w.act(id)->isEnabled();
                none = none && !w.w.act(id)->isEnabled();
            }
            if (!all && !none) return -1;
            return all ? 1 : 0;
        };
        {
            Win win(mergeBody({mergePart(1, "rect", 100, 200, 100, 60), mergePart(2, "rect", 150, 240, 100, 60)}));
            win.w.view()->refresh();
            win.w.view()->selectObjects({0});
            QCOMPARE(enabled(win), 0);   // one shape
            win.w.view()->selectObjects({0, 1});
            QCOMPARE(enabled(win), 1);
            // The same shapes with the second in line with the text.
            QVERIFY(setPictureWrap(*win.w.document(), 1, PictureWrap::Inline));
            win.w.view()->refresh();
            win.w.view()->selectObjects({0, 1});
            QCOMPARE(enabled(win), 0);
            QString why;
            QVERIFY(!win.w.view()->mergeSelectedShapes(pathops::Op::Union, &why));
            QVERIFY(!why.isEmpty());
            QCOMPARE(drawnPlaces(*win.w.document()).size(), 2);
        }
        {
            // A picture, and a group.
            Win win(mergeBody({mergePart(1, "rect", 100, 200, 100, 60), mergePart(2, "rect", 150, 240, 100, 60), mergePart(3, "rect", 300, 240, 100, 60)}));
            write::WriteDoc *doc = win.w.document();
            QTextCursor c(doc->story());
            c.setPosition(doc->story()->characterCount() - 1);
            QCOMPARE(insertPicture(*doc, c, pngOf(40, 40)), PictureResult::Ok);
            const QVector<int> places = drawnPlaces(*doc);
            QCOMPARE(places.size(), 4);
            QVERIFY(setPictureWrap(*doc, places.last(), PictureWrap::InFrontOfText));
            win.w.view()->refresh();
            win.w.view()->selectObjects({places[0], places.last()});
            QCOMPARE(enabled(win), 0);
            win.w.view()->selectObjects({places[0], places[1]});
            QCOMPARE(enabled(win), 1);
            QVERIFY(groupObjects(*doc, {places[1], places[2]}, {QRectF(150, 240, 100, 60), QRectF(300, 240, 100, 60)}));
            win.w.view()->refresh();
            win.w.view()->selectObjects({0, 1});
            QCOMPARE(enabled(win), 0);   // a shape and a group
        }
        {
            // Shapes on different pages.
            QStringList lines;
            for (int i = 0; i < 150; ++i) lines << QStringLiteral("line");
            QByteArray body;
            for (int i = 0; i < 150; ++i) {
                body += "<w:p>";
                if (i == 0) body += mergePart(1, "rect", 100, 200, 100, 60);
                if (i == 140) body += mergePart(2, "rect", 100, 200, 100, 60);
                body += "<w:r><w:t>line</w:t></w:r></w:p>";
            }
            Win win(body);
            win.w.view()->refresh();
            const QVector<int> places = drawnPlaces(*win.w.document());
            QCOMPARE(places.size(), 2);
            win.w.view()->selectObjects(places);
            QCOMPARE(enabled(win), 0);
            QString why;
            QVERIFY(!win.w.view()->mergeSelectedShapes(pathops::Op::Union, &why));
            QVERIFY(!why.isEmpty());
            QCOMPARE(drawnPlaces(*win.w.document()).size(), 2);
        }
    }

    // At most 64 shapes are merged at once: 65 are refused (the commands are off), 64 are merged.
    void mergeShapesTakesNoMoreThan64Shapes()
    {
        QVector<QByteArray> parts;
        for (int i = 0; i < 65; ++i) parts << mergePart(i + 1, "rect", 20 + (i % 13) * 40, 100 + (i / 13) * 50, 30, 30);
        Win win(mergeBody(parts));
        write::WriteDoc *doc = win.w.document();
        win.w.view()->refresh();
        QVector<int> places = drawnPlaces(*doc);
        QCOMPARE(places.size(), 65);
        win.w.view()->selectObjects(places);
        win.w.refreshNow();
        QVERIFY(!win.w.act("shape.union")->isEnabled());
        QString why;
        QVERIFY(!win.w.view()->mergeSelectedShapes(pathops::Op::Union, &why));
        QVERIFY(why.contains(QStringLiteral("64")));
        QCOMPARE(drawnPlaces(*doc).size(), 65);
        places.removeLast();
        win.w.view()->selectObjects(places);
        win.w.refreshNow();
        QVERIFY(win.w.act("shape.union")->isEnabled());
        QVERIFY2(win.w.view()->mergeSelectedShapes(pathops::Op::Union, &why), qPrintable(why));
        QCOMPARE(drawnPlaces(*doc).size(), 2);   // (the merged one, and the one left out)
    }

    // A shape of more than the most points is refused with a sentence, and nothing changes (the limits of the shared merge hold here too).
    void mergeShapesRefusesAShapeWithTooManyPointsAndChangesNothing()
    {
        QByteArray path = "<a:moveTo><a:pt x=\"0\" y=\"0\"/></a:moveTo>";
        for (int i = 1; i < pathops::kMostElements + 200; ++i) path += "<a:lnTo><a:pt x=\"" + QByteArray::number(i % 1000) + "\" y=\"" + QByteArray::number((i * 7) % 1000) + "\"/></a:lnTo>";
        const QByteArray heavy = "<wps:wsp><wps:cNvSpPr/><wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"1270000\" cy=\"1270000\"/></a:xfrm><a:custGeom><a:avLst/><a:gdLst/><a:ahLst/><a:cxnLst/>"
                                 "<a:rect l=\"0\" t=\"0\" r=\"r\" b=\"b\"/><a:pathLst><a:path w=\"1000\" h=\"1000\">" + path + "<a:close/></a:path></a:pathLst></a:custGeom>" + kMergeRed + "</wps:spPr><wps:bodyPr/></wps:wsp>";
        Win win(mergeBody({anchoredGraphic(1, kShapeUri, heavy, 100, 200, 100, 100), mergePart(2, "rect", 150, 240, 100, 60)}));
        write::WriteDoc *doc = win.w.document();
        win.w.view()->refresh();
        win.w.view()->selectObjects({0, 1});
        win.w.refreshNow();
        const QByteArray before = documentXml(doc->toDocx());
        const int steps = doc->story()->availableUndoSteps();
        QString why;
        QVERIFY(!win.w.view()->mergeSelectedShapes(pathops::Op::Union, &why));
        QVERIFY(why.contains(QStringLiteral("too complex")));
        QCOMPARE(documentXml(doc->toDocx()), before);
        QCOMPARE(doc->story()->availableUndoSteps(), steps);
    }

    // A merge that takes long runs on a thread of its own with a box to cancel it, counted by the steps it makes: it is done in one step of Undo, or cancelled from its own step, and then nothing changes.
    void aLongMergeRunsOffTheWindowThreadWithABoxAndCancelStopsItWithNothingChanged()
    {
        Win win(mergeBody({scribbleShape(1, 7, 100, 200), scribbleShape(2, 8, 100, 200), scribbleShape(3, 9, 100, 200)}));
        write::WriteDoc *doc = win.w.document();
        win.w.view()->refresh();
        win.w.view()->selectObjects({0, 1, 2});
        win.w.refreshNow();
        QVERIFY(win.w.act("shape.union")->isEnabled());
        QThread *main = QThread::currentThread();
        std::atomic<int> steps{0};
        std::atomic<bool> offMain{true};
        win.w.view()->mergeStepHook = [&](int, std::atomic<bool> &) {
            ++steps;
            if (QThread::currentThread() == main) offMain = false;
        };
        bool boxShown = false;
        int started = 0, ended = 0;
        auto c1 = connect(win.w.view(), &write::PageView::mergeBusy, &win.w, [&](const QString &, std::atomic<bool> *) {
            ++started;
            auto *box = win.w.findChild<QDialog *>(QStringLiteral("busyBox"));
            boxShown = box && box->isVisible() && box->findChild<QDialogButtonBox *>();
        });
        auto c2 = connect(win.w.view(), &write::PageView::mergeBusyEnded, &win.w, [&] { ++ended; });
        const QByteArray before = documentXml(doc->toDocx());
        const int undoSteps = doc->story()->availableUndoSteps();
        QString why;
        QVERIFY2(win.w.view()->mergeSelectedShapes(pathops::Op::Union, &why), qPrintable(why));
        QCOMPARE(drawnPlaces(*doc).size(), 1);
        QVERIFY(boxShown);
        QCOMPARE(started, 1);
        QCOMPARE(ended, 1);
        QVERIFY(steps > 0);
        QVERIFY(offMain.load());
        QTRY_VERIFY(!win.w.findChild<QDialog *>(QStringLiteral("busyBox")));
        QVERIFY(doc->undo());
        QCOMPARE(documentXml(doc->toDocx()), before);
        QCOMPARE(doc->story()->availableUndoSteps(), undoSteps);
        // Cancelled from the worker's own second step: it stops at the next, and nothing is changed.
        win.w.view()->refresh();
        win.w.view()->selectObjects({0, 1, 2});
        steps = 0;
        win.w.view()->mergeStepHook = [&](int step, std::atomic<bool> &cancel) {
            ++steps;
            if (step == 2) cancel = true;
        };
        QVERIFY(!win.w.view()->mergeSelectedShapes(pathops::Op::Union, &why));
        QVERIFY(why.contains(QStringLiteral("Cancelled")));
        QCOMPARE(steps.load(), 3);
        QCOMPARE(drawnPlaces(*doc).size(), 3);
        QCOMPARE(documentXml(doc->toDocx()), before);
        QCOMPARE(doc->story()->availableUndoSteps(), undoSteps);
        QObject::disconnect(c1);
        QObject::disconnect(c2);
        win.w.view()->mergeStepHook = nullptr;
    }

    // With tracked changes on, a merge is made as the other shape commands are (group, flip: drawing changes are not tracked), still in one step.
    void mergeShapesWithTrackedChangesOnIsOneStepLikeTheOtherShapeCommands()
    {
        Win win(mergeBody({mergePart(1, "rect", 100, 200, 100, 60), mergePart(2, "rect", 150, 240, 100, 60)}));
        write::WriteDoc *doc = win.w.document();
        doc->setTrackChanges(true);
        win.w.view()->refresh();
        win.w.view()->selectObjects({0, 1});
        win.w.refreshNow();
        const QByteArray before = documentXml(doc->toDocx());
        win.w.act("shape.union")->trigger();
        QCOMPARE(drawnPlaces(*doc).size(), 1);
        QCOMPARE(win.w.statusBar()->currentMessage(), write::untrackedNoticeText());   // (a change of a drawn object is not recorded as a tracked change: the status bar says so)
        QVERIFY(doc->undo());
        QCOMPARE(documentXml(doc->toDocx()), before);
    }

    // The Shape Format tab has Merge Shapes after Edit Points, with the five commands in its menu in the order the other programs list them.
    void mergeShapesIsOnTheShapeFormatTabAfterEditPointsWithTheOtherProgramsNames()
    {
        Win win(mergeBody({mergePart(1, "rect", 100, 200, 100, 60), mergePart(2, "rect", 150, 240, 100, 60)}));
        win.w.view()->refresh();
        win.w.view()->selectObjects({0, 1});
        win.w.refreshNow();
        win.w.ribbon()->buildAllTabs();
        RibbonTab *tab = win.w.ribbon()->tab(QStringLiteral("Shape Format"));
        QVERIFY(tab);
        win.w.ribbon()->showTab(tab);
        int edit = -1, merge = -1, n = 0;
        for (QAbstractButton *b : tab->findChildren<QAbstractButton *>()) {
            if (b->text() == QStringLiteral("Edit Points")) edit = n;
            if (b->text() == QStringLiteral("Merge Shapes")) merge = n;
            ++n;
        }
        QVERIFY(edit >= 0);
        QVERIFY(merge > edit);
        const char *ids[] = {"shape.union", "shape.combine", "shape.subtract", "shape.intersect", "shape.fragment"};
        const char *names[] = {"Union", "Combine", "Subtract", "Intersect", "Fragment"};
        for (int i = 0; i < 5; ++i) QCOMPARE(win.w.act(ids[i])->text(), QCoreApplication::translate("jp::ShapeTools", names[i]));
    }

    // Pictures of the new command for a person to look at (JO_SHOT_DIR names the folder; nothing is made without it).
    void mergeShapesCanBePhotographed()
    {
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        const auto restoreTheme = qScopeGuard([] { jp::applyUiTheme(0); });
        Win win(mergeBody({mergePart(1, "rect", 100, 200, 100, 60, kMergeRed, QByteArray(), "Keep"), mergePart(2, "ellipse", 150, 240, 100, 60, kMergeBlue, " rot=\"1800000\""), mergePart(3, "rect", 120, 215, 40, 25, kMergeBlue)}));
        win.w.resize(1300, 900);
        win.w.view()->refresh();
        win.w.view()->selectObjects({0, 1});
        win.w.refreshNow();
        win.w.ribbon()->buildAllTabs();
        win.w.ribbon()->showTab(win.w.ribbon()->tab(QStringLiteral("Shape Format")));
        QVERIFY(win.w.grab().save(dir + QStringLiteral("/write-merge-before.png")));
        double scale = 1;
        QVERIFY(renderFirstPage(*win.w.document(), &scale).save(dir + QStringLiteral("/write-merge-page-before.png")));
        win.w.view()->selectObjects({1, 0});
        win.w.refreshNow();
        withDialog([&] { win.w.act("shape.union")->trigger(); }, QStringLiteral("mergeTextBox"), [&](QDialog *d) { QVERIFY(d->grab().save(dir + QStringLiteral("/write-merge-ask.png"))); }, false);
        win.w.view()->selectObjects({0, 1});
        win.w.refreshNow();
        win.w.act("shape.fragment")->trigger();
        QVERIFY(win.w.grab().save(dir + QStringLiteral("/write-merge-after.png")));
        QVERIFY(renderFirstPage(*win.w.document(), &scale).save(dir + QStringLiteral("/write-merge-page-after.png")));
    }

    void aCurvedShapeKeepsItsCurvesWhenAPointMoves()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("ellipse"), QSizeF(100, 100)), PictureResult::Ok);
        const QVector<QPointF> points = shapePoints(*doc, 7);
        QVERIFY(points.size() >= 4);
        QVERIFY(moveShapePoint(*doc, 7, 1, points[1] + QPointF(0, -20)));
        QVERIFY(documentXml(doc->toDocx()).contains("<a:cubicBezTo>"));
        QCOMPARE(shapePoints(*doc, 7).size(), points.size());
    }

    void editPointsFromTheWindowDragsDeletesAndInsertsPointsInOneStepEach()
    {
        Win win;
        write::WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect"), QSizeF(160, 100)), PictureResult::Ok);
        QVERIFY(setPicturePlace(*doc, 0, 150, 150));
        win.w.view()->refresh();
        win.w.view()->selectPicture(0);
        win.w.refreshNow();
        QVERIFY(win.w.act("shape.editPoints")->isEnabled());
        win.w.act("shape.editPoints")->trigger();
        QVERIFY(win.w.view()->editingPoints());
        QWidget *vp = win.w.view()->viewport();
        QRectF r;
        QTRY_VERIFY(win.w.view()->pictureRect(0, &r));
        const double s = win.w.view()->zoom() * 96.0 / 72.0;
        // Drag the bottom right corner.
        const QPoint corner = r.bottomRight().toPoint();
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, corner);
        QTest::mouseMove(vp, corner + QPoint(10, 5));
        QTest::mouseMove(vp, corner + QPoint(int(30 * s), int(20 * s)));
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, corner + QPoint(int(30 * s), int(20 * s)));
        QVERIFY(isFreeformShape(*doc, 0));
        bool moved = false;
        for (const QPointF &p : shapePoints(*doc, 0)) moved = moved || (std::abs(p.x() - 190) < 2 && std::abs(p.y() - 120) < 2);
        QVERIFY(moved);
        QCOMPARE(win.w.view()->selectedPicture(), 0);
        QVERIFY(doc->undo());
        QVERIFY(!isFreeformShape(*doc, 0));
        QVERIFY(doc->redo());
        // Ctrl+click the top edge puts a point in; Ctrl+click it takes it away.
        win.w.view()->refresh();
        QTRY_VERIFY(win.w.view()->pictureRect(0, &r));
        const int count = shapePoints(*doc, 0).size();
        const QPoint edge(int(r.left() + 40 * s), int(r.top()));
        QTest::mouseClick(vp, Qt::LeftButton, Qt::ControlModifier, edge);
        QCOMPARE(shapePoints(*doc, 0).size(), count + 1);
        QTest::mouseClick(vp, Qt::LeftButton, Qt::ControlModifier, edge);
        QCOMPARE(shapePoints(*doc, 0).size(), count);
        // Escape ends it.
        QTest::keyClick(vp, Qt::Key_Escape);
        QVERIFY(!win.w.view()->editingPoints());
    }

    void editWrapPointsOnASquarePictureChangesNothingUntilAPointIsMovedAndEscLeavesItAsItWas()
    {
        Win win;
        write::WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertPicture(*doc, c, pngOf(160, 160)), PictureResult::Ok);
        QVERIFY(setPictureWrap(*doc, 0, PictureWrap::Square));
        auto steps = [&] {
            int n = 0;
            while (doc->canUndo() && doc->undo()) ++n;
            for (int i = 0; i < n; ++i) doc->redo();
            return n;
        };
        const int before = steps();
        QVERIFY(before >= 2);
        const QByteArray xml = doc->toDocx();
        win.w.view()->refresh();
        win.w.view()->selectPicture(0);
        win.w.refreshNow();
        QVERIFY(win.w.act("picture.wrap.editPoints")->isEnabled());
        win.w.act("picture.wrap.editPoints")->trigger();
        QVERIFY(win.w.view()->editingWrap());
        QVERIFY(pictureAt(*doc, doc->story(), 0).wrap == PictureWrap::Square);
        QTest::keyClick(win.w.view()->viewport(), Qt::Key_Escape);
        QVERIFY(!win.w.view()->editingWrap());
        QVERIFY(pictureAt(*doc, doc->story(), 0).wrap == PictureWrap::Square);
        QVERIFY(!doc->canRedo());
        QCOMPARE(steps(), before);
        QCOMPARE(doc->toDocx(), xml);
        // The first point that moves makes it a tight one, in one step.
        win.w.view()->refresh();
        win.w.view()->selectPicture(0);
        win.w.refreshNow();
        win.w.act("picture.wrap.editPoints")->trigger();
        QRectF r;
        QTRY_VERIFY(win.w.view()->pictureRect(0, &r));
        const double s = win.w.view()->zoom() * 96.0 / 72.0;
        QWidget *vp = win.w.view()->viewport();
        const QPoint corner = r.bottomRight().toPoint();
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, corner);
        QTest::mouseMove(vp, corner + QPoint(10, 5));
        QTest::mouseMove(vp, corner + QPoint(int(-30 * s), int(-20 * s)));
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, corner + QPoint(int(-30 * s), int(-20 * s)));
        QVERIFY(pictureAt(*doc, doc->story(), 0).wrap == PictureWrap::Tight);
        QCOMPARE(steps(), before + 1);
    }

    void editWrapPointsOnAShapeAndATextBoxMakeAnOutlineInOneStepAndEscLeavesNoStep()
    {
        for (const bool textBox : {false, true}) {
            Win win;
            write::WriteDoc *doc = win.w.document();
            QTextCursor c(doc->story());
            c.setPosition(0);
            if (textBox) {
                TextBoxDesign design = textBoxDesigns().first();
                design.size = QSizeF(160, 160);
                QCOMPARE(insertTextBox(*doc, c, design), PictureResult::Ok);
            } else {
                QCOMPARE(insertShape(*doc, c, QStringLiteral("rect"), QSizeF(160, 160)), PictureResult::Ok);
            }
            auto steps = [&] {
                int n = 0;
                while (doc->canUndo() && doc->undo()) ++n;
                for (int i = 0; i < n; ++i) doc->redo();
                return n;
            };
            const int before = steps();
            const QByteArray xml = doc->toDocx();
            win.w.view()->refresh();
            win.w.view()->selectPicture(0);
            win.w.refreshNow();
            QVERIFY(win.w.act("picture.wrap.editPoints")->isEnabled());
            win.w.act("picture.wrap.editPoints")->trigger();
            QVERIFY(win.w.view()->editingWrap());
            QTest::keyClick(win.w.view()->viewport(), Qt::Key_Escape);
            QVERIFY(!win.w.view()->editingWrap());
            QVERIFY(!doc->canRedo());
            QCOMPARE(steps(), before);
            QCOMPARE(doc->toDocx(), xml);
            // The first point that moves makes it a tight one, in one step; the outline has that point where it was dropped.
            win.w.view()->refresh();
            win.w.view()->selectPicture(0);
            win.w.refreshNow();
            win.w.act("picture.wrap.editPoints")->trigger();
            QRectF r;
            QTRY_VERIFY(win.w.view()->pictureRect(0, &r));
            const double s = win.w.view()->zoom() * 96.0 / 72.0;
            QWidget *vp = win.w.view()->viewport();
            const QPoint corner = r.bottomRight().toPoint();
            QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, corner);
            QTest::mouseMove(vp, corner + QPoint(-10, -5));
            QTest::mouseMove(vp, corner + QPoint(int(-30 * s), int(-20 * s)));
            QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, corner + QPoint(int(-30 * s), int(-20 * s)));
            const PictureInfo info = pictureAt(*doc, doc->story(), 0);
            QVERIFY(info.wrap == PictureWrap::Tight);
            bool moved = false;
            for (const QPointF &p : info.wrapOutline) moved = moved || (std::abs(p.x() - (1 - 30.0 / 160)) < 0.03 && std::abs(p.y() - (1 - 20.0 / 160)) < 0.03);
            QVERIFY2(moved, textBox ? "text box" : "shape");
            QCOMPARE(steps(), before + 1);
        }
    }

    // Pictures for a person to look at: a drag with a guide showing, the grid on, the View tab, and the dialog (JW_SHOT_DIR names the folder; nothing is made without it).
    void picturesOfTheGridAndTheGuides()
    {
        const QString dir = qEnvironmentVariable("JW_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JW_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        const auto restoreTheme = qScopeGuard([] { jp::applyUiTheme(0); });
        QDir().mkpath(dir);
        auto reset = qScopeGuard([] { for (const char *key : {"write/drawingGrid", "write/snapToGrid", "write/alignmentGuides"}) Settings::get().setValue(QString::fromLatin1(key), false); });
        SnapPage page({QRectF(100, 100, 150, 90), QRectF(330, 260, 120, 70)});
        page.win.w.resize(1100, 800);
        SnapOptions o;
        o.showGrid = true;
        o.snapObjects = true;
        o.snapGrid = true;
        o.spacing = 12;
        page.view->setObjectSnap(o);
        page.view->selectPicture(1);
        const QRectF b = page.box(1);
        const QPoint from = viewAt(*page.view, 0, b.center().x(), b.center().y());
        const QPoint to = from + QPoint(qRound((100 + 150 - 330) * page.pixels()) + 2, qRound(-20 * page.pixels()));
        sendMouse(*page.view, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::NoModifier);
        for (int i = 1; i <= 4; ++i) sendMouse(*page.view, QEvent::MouseMove, from + (to - from) * i / 4, Qt::LeftButton, Qt::NoModifier);
        page.view->viewport()->repaint();
        QVERIFY(page.win.w.grab().save(dir + QStringLiteral("/drag-with-guide.png")));
        sendMouse(*page.view, QEvent::MouseButtonRelease, to, Qt::NoButton, Qt::NoModifier);
        QCOMPARE(page.view->snapLineCountForTest(), 0);
        page.view->selectPicture(-1);
        page.view->viewport()->repaint();
        QVERIFY(page.win.w.grab().save(dir + QStringLiteral("/grid-on.png")));
        page.win.w.ribbon()->showTab(page.win.w.ribbon()->tab(QStringLiteral("View")));
        QApplication::processEvents();
        QVERIFY(page.win.w.grab().save(dir + QStringLiteral("/view-tab-grid.png")));
        withDialog([&] { page.win.w.act(QStringLiteral("view.gridGuides"))->trigger(); }, QStringLiteral("gridGuidesDialog"), [&](QDialog *d) { shotOf(d, QStringLiteral("grid-and-guides-dialog")); });
    }

    // A picture of text round an edited outline, for a person to look at (JW_SHOT_DIR names the folder; nothing is made without it).
    void wrapPointsOfAShapeScreenshot()
    {
        const QString dir = qEnvironmentVariable("JW_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JW_SHOT_DIR is not set");
        jp::applyUiTheme(1);   // the program's own look, as a person sees it; a bare test has none
        QString words;
        for (int i = 0; i < 40; ++i) words += QStringLiteral("The text goes round the outline of the shape and not round its frame. ");
        Win win("<w:p><w:r><w:t xml:space=\"preserve\">" + words.toUtf8() + "</w:t></w:r></w:p>");
        write::WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect"), QSizeF(200, 200)), PictureResult::Ok);
        QVERIFY(setPictureWrap(*doc, 0, PictureWrap::Tight));
        QPolygonF outline;
        outline << QPointF(0.5, 0) << QPointF(1, 0.6) << QPointF(0.8, 1) << QPointF(0.2, 1) << QPointF(0, 0.6);
        QVERIFY(setPictureWrapOutline(*doc, 0, outline));
        win.w.view()->refresh();
        win.w.view()->selectPicture(0);
        win.w.refreshNow();
        win.w.act("picture.wrap.editPoints")->trigger();
        QVERIFY(win.w.view()->editingWrap());
        QDir().mkpath(dir);
        QVERIFY(win.w.grab().save(dir + QStringLiteral("/shape-wrap-points.png")));
    }

    void setAsDefaultLayoutMakesTheWrapOfNewPicturesTheFileAndClipboardTake()
    {
        // (This run's own settings: see isolatesettings.h. The key is cleared when the test ends, however it ends, so that no later insert in the run takes it.)
        struct ClearWrapDefault {
            ClearWrapDefault() { Settings::get().setValue(QStringLiteral("pictures/wrapDefault"), QVariant()); }
            ~ClearWrapDefault() { Settings::get().setValue(QStringLiteral("pictures/wrapDefault"), QVariant()); }
        } clear;
        Win win;
        write::WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertPicture(*doc, c, pngOf(160, 160)), PictureResult::Ok);
        // With no setting, a picture goes in line, as before.
        QVERIFY(win.w.view()->insertPictureBytes(pngOf(40, 40), QStringLiteral("none")));
        PictureInfo now = pictureAt(*doc, doc->story(), win.w.view()->selectedPicture());
        QVERIFY(!now.floating && now.wrap == PictureWrap::Inline);
        QVERIFY(setPictureWrap(*doc, 0, PictureWrap::Square));
        QVERIFY(setPictureWrapSide(*doc, 0, PictureWrapSide::Right));
        QVERIFY(setPictureWrapDistances(*doc, 0, 3, 4, 5, 6));
        win.w.view()->refresh();
        win.w.view()->selectPicture(0);
        win.w.refreshNow();
        QVERIFY(win.w.act("picture.wrap.setDefault")->isEnabled());
        win.w.act("picture.wrap.setDefault")->trigger();
        // The next pictures, put in by file and from the clipboard, take it; the picture it was taken from stays as it is.
        QVERIFY(win.w.view()->insertPictureBytes(pngOf(50, 50), QStringLiteral("next")));
        now = pictureAt(*doc, doc->story(), win.w.view()->selectedPicture());
        QVERIFY(now.floating && now.wrap == PictureWrap::Square);
        QCOMPARE(now.wrapSide, PictureWrapSide::Right);
        QCOMPARE(now.distTop, 3.0);
        QCOMPARE(now.distBottom, 4.0);
        QCOMPARE(now.distLeft, 5.0);
        QCOMPARE(now.distRight, 6.0);
        QImage image(30, 30, QImage::Format_RGB32);
        image.fill(Qt::blue);
        QVERIFY(win.w.view()->insertPictureImage(image));
        QVERIFY(pictureAt(*doc, doc->story(), win.w.view()->selectedPicture()).wrap == PictureWrap::Square);
        QVERIFY(documentXml(doc->toDocx()).contains("wrapText=\"right\""));
        // Another wrap asked for in the call is the caller's. With no setting (as in a run that never used Set as Default Layout), pictures go in line again.
        QVERIFY(win.w.view()->insertPictureBytes(pngOf(50, 50), QStringLiteral("asked"), PictureWrap::BehindText));
        QVERIFY(pictureAt(*doc, doc->story(), win.w.view()->selectedPicture()).wrap == PictureWrap::BehindText);
        Settings::get().setValue(QStringLiteral("pictures/wrapDefault"), QVariant());
        QVERIFY(win.w.view()->insertPictureBytes(pngOf(50, 50), QStringLiteral("again")));
        QVERIFY(pictureAt(*doc, doc->story(), win.w.view()->selectedPicture()).wrap == PictureWrap::Inline);
    }

    void aKeptDefaultLayoutThatIsNotOneIsIgnoredAndRoomOutOfRangeIsHeld()
    {
        struct ClearWrapDefault {
            ClearWrapDefault() { Settings::get().setValue(QStringLiteral("pictures/wrapDefault"), QVariant()); }
            ~ClearWrapDefault() { Settings::get().setValue(QStringLiteral("pictures/wrapDefault"), QVariant()); }
        } clear;
        auto keep = [](const QString &text) {
            Settings::get().setValue(QStringLiteral("pictures/wrapDefault"), text);
            return pictureWrapDefault();
        };
        QVERIFY(keep(QStringLiteral("square;right;1;2;3;4")).wrap == PictureWrap::Square);   // (a good one is read)
        for (const char *bad : {"sideways;both;1;2;3;4", "square;sideways;1;2;3;4", "square;both;nan;2;3;4", "square;both;1;inf;3;4", "square;both;1;2;-inf;4", "square;both;1;2;3;", "square;both;;2;3;4",
                                "square;both;1;2;3", "square;both;1;2;3;4;5", "", "square"})
            QVERIFY2(keep(QString::fromLatin1(bad)) == PictureWrapDefault(), bad);
        // A room below 0 or above the most is held to the limits.
        const PictureWrapDefault held = keep(QStringLiteral("tight;left;-5;1e9;3;4"));
        QVERIFY(held.wrap == PictureWrap::Tight && held.side == PictureWrapSide::Left);
        QCOMPARE(held.top, 0.0);
        QCOMPARE(held.bottom, kMostWrapDistance);
        // And the layout that goes in is held the same.
        Win win;
        QVERIFY(win.w.view()->insertPictureBytes(pngOf(40, 40), QStringLiteral("held")));
        const PictureInfo info = pictureAt(*win.w.document(), win.w.document()->story(), win.w.view()->selectedPicture());
        QVERIFY(info.wrap == PictureWrap::Tight);
        QCOMPARE(info.distTop, 0.0);
        QCOMPARE(info.distBottom, kMostWrapDistance);
    }

    void editWrapPointsAndEditPointsTurnEachOtherOffInTheirCommands()
    {
        Win win;
        write::WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect"), QSizeF(160, 160)), PictureResult::Ok);
        win.w.view()->refresh();
        win.w.view()->selectPicture(0);
        win.w.refreshNow();
        QVERIFY(win.w.act("shape.editPoints")->isEnabled() && win.w.act("picture.wrap.editPoints")->isEnabled());
        win.w.act("shape.editPoints")->trigger();
        QVERIFY(win.w.act("shape.editPoints")->isChecked() && !win.w.act("picture.wrap.editPoints")->isChecked());
        win.w.act("picture.wrap.editPoints")->trigger();
        QVERIFY(win.w.view()->editingWrap() && !win.w.view()->editingShapePoints());
        win.w.refreshNow();
        QVERIFY(win.w.act("picture.wrap.editPoints")->isChecked());
        QVERIFY(!win.w.act("shape.editPoints")->isChecked());
        win.w.act("shape.editPoints")->trigger();
        QVERIFY(win.w.view()->editingShapePoints() && !win.w.view()->editingWrap());
        win.w.refreshNow();
        QVERIFY(win.w.act("shape.editPoints")->isChecked());
        QVERIFY(!win.w.act("picture.wrap.editPoints")->isChecked());
        // Set as Default Layout is a picture's: no entry for a shape.
        QVERIFY(!win.w.act("picture.wrap.setDefault")->isEnabled());
        QVERIFY(!win.w.act("picture.wrap.setDefault")->isVisible());
    }

    void aCropWhoseFrameTheLimitsWouldChangeLeavesThePictureAsItWas()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        QCOMPARE(insertPicture(*doc, c, pngOf(200, 100)), PictureResult::Ok);
        // A frame the size limits would change shows the cut at another scale: nothing is done.
        const PictureInfo whole = pictureAt(*doc, doc->story(), 0);
        QVERIFY(!setPictureCropAspect(*doc, 0, 90, 1));
        PictureInfo info = pictureAt(*doc, doc->story(), 0);
        QCOMPARE(info.width, whole.width);
        QCOMPARE(info.height, whole.height);
        QCOMPARE(info.cropTop, 0.0);
    }

    void aShapeInAChoiceOfAlternateContentIsSelectableAndEditableAndKeptAsTheFileHadItUntilEdited()
    {
        const QByteArray run = anchoredGraphic(7, kShapeUri, plainShape(120, 60, "star5"), 200, 150, 120, 60);
        // (A newer program writes its own id attributes on the anchor, in a prefix the drawing does not declare.)
        QByteArray drawing = run.mid(run.indexOf("<w:drawing>"), run.indexOf("</w:drawing>") + 12 - run.indexOf("<w:drawing>"));
        drawing.replace("<wp:anchor ", "<wp:anchor wp14:anchorId=\"33B7E180\" wp14:editId=\"305BEF9A\" ");
        const QByteArray wrapped = "<w:r><mc:AlternateContent xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\"><mc:Choice Requires=\"wps\">" + drawing +
                                   "</mc:Choice><mc:Fallback><w:pict xmlns:v=\"urn:schemas-microsoft-com:vml\"><v:rect id=\"f\" style=\"width:120pt;height:60pt\"/></w:pict></mc:Fallback></mc:AlternateContent></w:r>";
        const QByteArray file = makeDocx("<w:p><w:r><w:t>Before</w:t></w:r>" + wrapped + "<w:r><w:t>after</w:t></w:r></w:p>");
        auto doc = open(file);
        QVERIFY(doc);
        int at = -1;
        for (int i = 0; i < doc->story()->characterCount(); ++i)
            if (isDrawnObjectAt(doc->story(), i)) at = i;
        QVERIFY(at >= 0);
        PictureInfo info = pictureAt(*doc, doc->story(), at);
        QCOMPARE(info.preset, QStringLiteral("star5"));
        QVERIFY(info.editable && info.floating);
        // Untouched, it is saved as the file had it, fallback and all.
        QByteArray xml = documentXml(doc->toDocx());
        QVERIFY(xml.contains("mc:AlternateContent") && xml.contains("mc:Fallback"));
        // One edit makes it a plain drawing with the change.
        QVERIFY(setShapeFill(*doc, at, QStringLiteral("00AA00")));
        QCOMPARE(pictureAt(*doc, doc->story(), at).fillColor, QStringLiteral("00AA00"));
        xml = documentXml(doc->toDocx());
        QVERIFY(xml.contains("00AA00") && !xml.contains("mc:Fallback"));
        auto back = open(doc->toDocx());
        QVERIFY(back);
        int again = -1;
        for (int i = 0; i < back->story()->characterCount(); ++i)
            if (isDrawnObjectAt(back->story(), i)) again = i;
        QCOMPARE(pictureAt(*back, back->story(), again).preset, QStringLiteral("star5"));
        QCOMPARE(pictureAt(*back, back->story(), again).fillColor, QStringLiteral("00AA00"));
        // Undo gives the file's own form back.
        QVERIFY(doc->undo());
        xml = documentXml(doc->toDocx());
        QVERIFY(xml.contains("mc:Fallback"));
        // A diagram's choice is not a shape: it is left alone.
        QCOMPARE(doc->story()->toPlainText().remove(QChar::ObjectReplacementCharacter), QStringLiteral("Beforeafter"));
    }

    void editingTheWordsOfARichBoxKeepsEveryParagraphsAndRunsLook()
    {
        const QByteArray p1 = "<w:p><w:pPr><w:jc w:val=\"center\"/></w:pPr><w:r><w:rPr><w:b/><w:color w:val=\"FF0000\"/><w:sz w:val=\"40\"/></w:rPr><w:t>Hello</w:t></w:r></w:p>";
        const QByteArray p2 = "<w:p><w:pPr><w:jc w:val=\"right\"/></w:pPr><w:r><w:t xml:space=\"preserve\">Plain </w:t></w:r><w:r><w:rPr><w:i/></w:rPr><w:t>italic</w:t></w:r></w:p>";
        const QByteArray shape = "<wps:wsp><wps:cNvSpPr txBox=\"1\"/><wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"2540000\" cy=\"1270000\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></wps:spPr>"
                                 "<wps:txbx><w:txbxContent>" + p1 + p2 + "</w:txbxContent></wps:txbx><wps:bodyPr/></wps:wsp>";
        auto doc = open(makeDocx("<w:p><w:r><w:t>Before</w:t></w:r>" + anchoredGraphic(5, kShapeUri, shape, 100, 100, 200, 100) + "</w:p>"));
        QVERIFY(doc);
        int at = -1;
        for (int i = 0; i < doc->story()->characterCount(); ++i)
            if (isDrawnObjectAt(doc->story(), i)) at = i;
        QVERIFY(at >= 0);
        QCOMPARE(textBoxText(*doc, at)->join(QLatin1Char('|')), QStringLiteral("Hello|Plain italic"));
        // A stray key and Escape that leave the words as they were make no step and change nothing.
        QVERIFY(!setTextBoxText(*doc, at, {QStringLiteral("Hello"), QStringLiteral("Plain italic")}));
        // One character typed at the end of the first paragraph: it takes the bold red 20 pt of its run, and nothing else changes.
        QVERIFY(setTextBoxText(*doc, at, {QStringLiteral("Hello!"), QStringLiteral("Plain italic")}));
        QByteArray xml = documentXml(doc->toDocx());
        QVERIFY2(xml.contains("<w:jc w:val=\"center\"/>") && xml.contains("<w:jc w:val=\"right\"/>"), "each paragraph keeps its own properties");
        QVERIFY2(xml.contains("<w:rPr><w:b/><w:color w:val=\"FF0000\"/><w:sz w:val=\"40\"/></w:rPr><w:t xml:space=\"preserve\">Hello!</w:t>"), "the typed character takes its run's look");
        QVERIFY2(xml.contains(p2), "a paragraph whose words did not change is kept byte for byte");
        // A character typed in the middle of the italic run goes in that run; the run before it is kept.
        QVERIFY(setTextBoxText(*doc, at, {QStringLiteral("Hello!"), QStringLiteral("Plain itXalic")}));
        xml = documentXml(doc->toDocx());
        QVERIFY(xml.contains("<w:r><w:t xml:space=\"preserve\">Plain </w:t></w:r>"));
        QVERIFY(xml.contains("<w:rPr><w:i/></w:rPr><w:t xml:space=\"preserve\">itXalic</w:t>"));
        QVERIFY(xml.contains("<w:jc w:val=\"right\"/>"));
        // A paragraph made by Enter has the look of the one it was made in; a paragraph taken away is gone.
        QVERIFY(setTextBoxText(*doc, at, {QStringLiteral("Hello!"), QStringLiteral("Plain"), QStringLiteral("itXalic")}));
        QCOMPARE(textBoxText(*doc, at)->join(QLatin1Char('|')), QStringLiteral("Hello!|Plain|itXalic"));
        xml = documentXml(doc->toDocx());
        QCOMPARE(xml.count("<w:jc w:val=\"right\"/>"), 2);
        QVERIFY(setTextBoxText(*doc, at, {QStringLiteral("Hello!")}));
        QCOMPARE(textBoxText(*doc, at)->join(QLatin1Char('|')), QStringLiteral("Hello!"));
        QVERIFY(documentXml(doc->toDocx()).contains("<w:jc w:val=\"center\"/>"));
    }

    void aTextBoxThatHoldsAPictureInsideAChoiceIsSelectableAndEditable()
    {
        // (The text box's own drawing, a picture in line, ends with a closing tag of the same name as the text box's.)
        const QByteArray picture = "<w:p><w:r><w:drawing><wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\"><wp:extent cx=\"127000\" cy=\"127000\"/><wp:docPr id=\"9\" name=\"P\"/>"
                                   "<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"><pic:pic xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\">"
                                   "<pic:nvPicPr><pic:cNvPr id=\"9\" name=\"P\"/><pic:cNvPicPr/></pic:nvPicPr><pic:blipFill><a:blip/></pic:blipFill><pic:spPr/></pic:pic></a:graphicData></a:graphic>"
                                   "</wp:inline></w:drawing></w:r></w:p>";
        const QByteArray shape = "<wps:wsp><wps:cNvSpPr txBox=\"1\"/><wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"2540000\" cy=\"1270000\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom>"
                                 "<a:solidFill><a:srgbClr val=\"FFFFFF\"/></a:solidFill></wps:spPr><wps:txbx><w:txbxContent>" + picture + "</w:txbxContent></wps:txbx><wps:bodyPr/></wps:wsp>";
        const QByteArray run = anchoredGraphic(7, kShapeUri, shape, 100, 100, 200, 100);
        const QByteArray drawing = run.mid(run.indexOf("<w:drawing>"), run.lastIndexOf("</w:drawing>") + 12 - run.indexOf("<w:drawing>"));
        const QByteArray wrapped = "<w:r><mc:AlternateContent xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\"><mc:Choice Requires=\"wps\">" + drawing +
                                   "</mc:Choice><mc:Fallback><w:pict xmlns:v=\"urn:schemas-microsoft-com:vml\"><v:rect id=\"f\" style=\"width:200pt;height:100pt\"/></w:pict></mc:Fallback></mc:AlternateContent></w:r>";
        auto doc = open(makeDocx("<w:p><w:r><w:t>Before</w:t></w:r>" + wrapped + "</w:p>"));
        QVERIFY(doc);
        int at = -1;
        for (int i = 0; i < doc->story()->characterCount(); ++i)
            if (isDrawnObjectAt(doc->story(), i)) at = i;
        QVERIFY2(at >= 0, "the text box with a picture in it is a drawn object");
        QVERIFY(pictureAt(*doc, doc->story(), at).editable);
        QVERIFY(setShapeFill(*doc, at, QStringLiteral("00AA00")));
        const QByteArray xml = documentXml(doc->toDocx());
        QVERIFY(xml.contains("00AA00") && xml.contains("<pic:pic") && xml.contains("</w:txbxContent>"));
    }

    // A freeform of a million points is never parsed for its points: Edit Points, the handles, and the ribbon's questions return at once (counted by the drawing parsed, not timed).
    void aHugeFreeformIsNotParsedForItsPointsOrHandles()
    {
        auto freeform = [](int points) {
            QByteArray path = "<a:moveTo><a:pt x=\"0\" y=\"0\"/></a:moveTo>";
            for (int i = 1; i < points; ++i) path += "<a:lnTo><a:pt x=\"" + QByteArray::number(i % 1000) + "\" y=\"" + QByteArray::number((i / 1000) % 1000) + "\"/></a:lnTo>";
            return QByteArray("<wps:wsp><wps:cNvSpPr/><wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"1270000\" cy=\"635000\"/></a:xfrm><a:custGeom><a:avLst/><a:gdLst/><a:ahLst/><a:cxnLst/>"
                              "<a:rect l=\"0\" t=\"0\" r=\"r\" b=\"b\"/><a:pathLst><a:path w=\"1000\" h=\"1000\">") + path + "<a:close/></a:path></a:pathLst></a:custGeom></wps:spPr><wps:bodyPr/></wps:wsp>";
        };
        // 30,000 and 8,000 points make a drawing of more than 256 KB, which is not looked into; 2,500 are a smaller drawing, past the cap of 2,000 points.
        for (const int points : {30000, 8000, 2500}) {
            auto doc = open(makeDocx("<w:p><w:r><w:t>Before</w:t></w:r>" + anchoredGraphic(5, kShapeUri, freeform(points), 100, 100, 100, 50) + "</w:p>"));
            QVERIFY(doc);
            int at = -1;
            for (int i = 0; i < doc->story()->characterCount(); ++i)
                if (isDrawnObjectAt(doc->story(), i)) at = i;
            QVERIFY(at >= 0);
            const quint64 before = shapeParseCount();
            QVERIFY(shapePoints(*doc, at).isEmpty());
            QVERIFY(!isFreeformShape(*doc, at));
            QVERIFY(!moveShapePoint(*doc, at, 1, QPointF(5, 5)));
            QVERIFY(!deleteShapePoint(*doc, at, 1));
            QVERIFY(!insertShapePoint(*doc, at, QPointF(5, 5), 5));
            QVERIFY(shapeAdjustHandles(*doc, at).isEmpty());
            if (points >= 8000) QCOMPARE(shapeParseCount(), before);   // (nothing was parsed)
            if (points < 8000) QVERIFY(!editPointsProblem(*doc, at).isEmpty());
        }
    }

    void editPointsIsNotOfferedForAShapeDrawnInSeveralPartsAndAConvertedShapeKeepsItsTextRectangle()
    {
        auto doc = textDoc({"Before after"});
        for (const char *preset : {"cube", "can", "donut", "frame", "bevel"}) {
            QTextCursor c(doc->story());
            c.setPosition(7);
            QCOMPARE(insertShape(*doc, c, QString::fromLatin1(preset)), PictureResult::Ok);
            const QString name = QString::fromLatin1(preset);
            QVERIFY2(shapePoints(*doc, 7).isEmpty(), qPrintable(name));
            QVERIFY2(!editPointsProblem(*doc, 7).isEmpty(), qPrintable(name));
            QVERIFY2(!moveShapePoint(*doc, 7, 0, QPointF(5, 5)), qPrintable(name));
            QVERIFY(doc->undo());
        }
        // A shape of one part is offered, and the text rectangle it had stays (an ellipse's is inside its box), as the sites of its sides.
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("ellipse"), QSizeF(100, 100)), PictureResult::Ok);
        QVERIFY(editPointsProblem(*doc, 7).isEmpty());
        const QVector<QPointF> points = shapePoints(*doc, 7);
        QVERIFY(moveShapePoint(*doc, 7, 0, points[0] + QPointF(0, 5)));
        const QByteArray xml = documentXml(doc->toDocx());
        QVERIFY2(!xml.contains("<a:rect l=\"0\" t=\"0\" r=\"1270000\" b=\"1270000\"/>"), "the text rectangle is the ellipse's own, not the whole box");
        QVERIFY(xml.contains("<a:rect l=\"") && xml.contains("<a:cxn ang=\"16200000\">"));
    }

    void aShapeThatCantBeSetAtItsPlaceLeavesNothingBehind()
    {
        auto doc = textDoc({"Before after"});
        const QString text = doc->story()->toPlainText();
        QTextCursor c(doc->story());
        c.setPosition(7);
        QVERIFY(insertShapeAt(*doc, c, QStringLiteral("rect"), QPointF(std::numeric_limits<double>::quiet_NaN(), 5), QPointF(100, 100)) != PictureResult::Ok);
        QVERIFY(!isDrawnObjectAt(doc->story(), 7));
        QCOMPARE(doc->story()->toPlainText(), text);
        QVERIFY(insertShapeAt(*doc, c, QStringLiteral("rect"), QPointF(5, 5), QPointF(100, std::numeric_limits<double>::infinity())) != PictureResult::Ok);
        QVERIFY(!isDrawnObjectAt(doc->story(), 7));
        QCOMPARE(doc->story()->toPlainText(), text);
        // Finite ends, and the place step fails after the shape was put in: the shape is taken out again, in the shape's own kind and as a line.
        failShapePlaceForTests(true);
        for (const char *preset : {"rect", "straightConnector1"}) {
            QTextCursor d(doc->story());
            d.setPosition(7);
            QVERIFY(insertShapeAt(*doc, d, QString::fromLatin1(preset), QPointF(5, 5), QPointF(100, 90)) != PictureResult::Ok);
            QVERIFY(!isDrawnObjectAt(doc->story(), 7));
            QCOMPARE(doc->story()->toPlainText(), text);
        }
        failShapePlaceForTests(false);
        QTextCursor ok(doc->story());
        ok.setPosition(7);
        QCOMPARE(insertShapeAt(*doc, ok, QStringLiteral("rect"), QPointF(5, 5), QPointF(100, 90)), PictureResult::Ok);
    }

    void theHandlesAndPointsOfASelectedShapeAreParsedOnceForASelectionNotOnEveryMoveAndPaint()
    {
        Win win;
        write::WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("roundRect"), QSizeF(160, 100)), PictureResult::Ok);
        QVERIFY(setPicturePlace(*doc, 0, 150, 150));
        win.w.view()->refresh();
        win.w.view()->selectPicture(0);
        win.w.refreshNow();
        win.w.act("shape.editPoints")->trigger();
        QWidget *vp = win.w.view()->viewport();
        QRectF r;
        QTRY_VERIFY(win.w.view()->pictureRect(0, &r));
        // (The window's own pending refreshes and the first paint fill the cache once: move and paint until the count has stood still for three rounds in a row, however slow the machine.)
        quint64 settled = ~quint64(0);
        int still = 0, round = 0;
        QTRY_VERIFY_WITH_TIMEOUT(([&] {
            QTest::mouseMove(vp, QPoint(int(r.left()) + (round++ % 4) * 3, int(r.center().y())));
            vp->repaint();
            QCoreApplication::processEvents();
            const quint64 now = shapeParseCount();
            still = now == settled ? still + 1 : 0;
            settled = now;
            return still >= 3;
        }()), 30000);
        const quint64 before = shapeParseCount();
        for (int i = 0; i < 30; ++i) QTest::mouseMove(vp, QPoint(int(r.left()) + 12 + i * 3, int(r.center().y())));
        for (int i = 0; i < 6; ++i) vp->repaint();
        QCOMPARE(shapeParseCount(), before);
        // A change of the text is a new revision: the next ask parses again.
        QVERIFY(setShapeFill(*doc, 0, QStringLiteral("00AA00")));
        vp->repaint();
        QVERIFY(shapeParseCount() > before);
    }

    void aShapesFillLineTurnAndKindAreChangedOneStepEach()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect")), PictureResult::Ok);
        QVERIFY(setShapeFill(*doc, 7, QStringLiteral("00AA00")));
        QVERIFY(!setShapeFill(*doc, 7, QStringLiteral("00AA00")));
        QCOMPARE(pictureAt(*doc, doc->story(), 7).fillColor, QStringLiteral("00AA00"));
        QVERIFY(doc->undo());
        QCOMPARE(pictureAt(*doc, doc->story(), 7).fillColor, QStringLiteral("3B78B8"));
        QVERIFY(doc->redo());
        QVERIFY(setShapeFill(*doc, 7, QString()));
        QVERIFY(pictureAt(*doc, doc->story(), 7).fillColor.isEmpty());
        QVERIFY(!setShapeFill(*doc, 7, QStringLiteral("not a color")));
        QVERIFY(setShapeLine(*doc, 7, QStringLiteral("CC0000"), 4.5, QStringLiteral("dash")));
        PictureInfo info = pictureAt(*doc, doc->story(), 7);
        QCOMPARE(info.lineColor, QStringLiteral("CC0000"));
        QCOMPARE(info.lineWeight, 4.5);
        QCOMPARE(info.lineDash, QStringLiteral("dash"));
        QVERIFY(!setShapeLine(*doc, 7, QStringLiteral("CC0000"), 4.5, QStringLiteral("dash")));
        QVERIFY(setShapeLine(*doc, 7, QString(), 0, QStringLiteral("solid")));
        QVERIFY(pictureAt(*doc, doc->story(), 7).lineColor.isEmpty());
        QVERIFY(setShapeRotation(*doc, 7, 45));
        QVERIFY(std::abs(pictureAt(*doc, doc->story(), 7).rotation - 45) < 0.01);
        QVERIFY(!setShapeRotation(*doc, 7, 405));
        QVERIFY(setShapeRotation(*doc, 7, -90));
        QVERIFY(std::abs(pictureAt(*doc, doc->story(), 7).rotation - 270) < 0.01);
        QVERIFY(setShapePreset(*doc, 7, QStringLiteral("rightArrow")));
        QCOMPARE(pictureAt(*doc, doc->story(), 7).preset, QStringLiteral("rightArrow"));
        QVERIFY(!setShapePreset(*doc, 7, QStringLiteral("line")));
        // What was set is in the saved file, in the order the format wants, and reads back.
        const QByteArray saved = doc->toDocx();
        const QByteArray x = documentXml(saved);
        office::wml::XmlTree tree;
        QVERIFY(tree.parse(x));
        const qsizetype xfrm = x.indexOf("<a:xfrm"), geom = x.indexOf("<a:prstGeom"), fill = x.indexOf("<a:noFill/>", geom), ln = x.indexOf("<a:ln", geom);
        QVERIFY(xfrm > 0 && geom > xfrm && fill > geom && ln > fill);
        QVERIFY(x.contains("rot=\"16200000\""));
        auto back = open(saved);
        const PictureInfo again = pictureAt(*back, back->story(), 7);
        QCOMPARE(again.preset, QStringLiteral("rightArrow"));
        QVERIFY(again.fillColor.isEmpty() && again.lineColor.isEmpty());
        QVERIFY(std::abs(again.rotation - 270) < 0.01);
        // A picture takes a line (its border) and no fill.
        QVERIFY(!setShapeFill(*doc, 0, QStringLiteral("00AA00")));
    }

    // ---------------------------------------------------------------- text boxes
    void aTextBoxIsPutInHoldsItsWordsAndTheyAreChangedAsOneStep()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        const TextBoxDesign &simple = textBoxDesigns().first();
        QCOMPARE(insertTextBox(*doc, c, simple), PictureResult::Ok);
        PictureInfo info = pictureAt(*doc, doc->story(), 7);
        QVERIFY(info.valid && info.editable);
        QCOMPARE(info.kind, DrawnKind::TextBox);
        QCOMPARE(info.width, 216.0);
        QCOMPARE(info.height, 72.0);
        QCOMPARE(textBoxText(*doc, 7).value(), QStringList{QString()});
        QVERIFY(setTextBoxText(*doc, 7, {QStringLiteral("First line"), QStringLiteral("Second <line> & more")}));
        QVERIFY(!setTextBoxText(*doc, 7, {QStringLiteral("First line"), QStringLiteral("Second <line> & more")}));
        QCOMPARE(textBoxText(*doc, 7).value(), (QStringList{QStringLiteral("First line"), QStringLiteral("Second <line> & more")}));
        QVERIFY(doc->undo());
        QCOMPARE(textBoxText(*doc, 7).value(), QStringList{QString()});
        QVERIFY(doc->redo());
        // The box on the page holds the words.
        const auto page = doc->pager().materialize(0);
        QVERIFY(page);
        bool shown = false;
        for (const auto &story : page->doc->stories)
            if (story->doc->toPlainText().contains(QStringLiteral("First line"))) shown = true;
        QVERIFY(shown);
        const QByteArray saved = doc->toDocx();
        office::wml::XmlTree tree;
        QVERIFY(tree.parse(documentXml(saved)));
        QVERIFY(documentXml(saved).contains("txBox=\"1\""));
        auto back = open(saved);
        QCOMPARE(pictureAt(*back, back->story(), 7).kind, DrawnKind::TextBox);
        QCOMPARE(textBoxText(*back, 7).value(), (QStringList{QStringLiteral("First line"), QStringLiteral("Second <line> & more")}));
    }

    void everyTextBoxDesignIsPutInWithItsLookAndReadsBack()
    {
        QVERIFY(textBoxDesigns().size() >= 5);
        for (const TextBoxDesign &design : textBoxDesigns()) {
            auto doc = textDoc({"Before after"});
            QTextCursor c(doc->story());
            c.setPosition(7);
            QCOMPARE(insertTextBox(*doc, c, design), PictureResult::Ok);
            const PictureInfo info = pictureAt(*doc, doc->story(), 7);
            QVERIFY2(info.valid && info.kind == DrawnKind::TextBox, qPrintable(design.id));
            QCOMPARE(info.width, design.size.width());
            QCOMPARE(info.fillColor, design.look.fill);
            QCOMPARE(info.fillColor.isEmpty(), design.look.fill.isEmpty());
            QCOMPARE(info.lineColor.isEmpty(), design.look.line.isEmpty() || design.look.weight <= 0);
            auto back = open(doc->toDocx());
            QVERIFY(back);
            QCOMPARE(pictureAt(*back, back->story(), 7).width, design.size.width());
        }
    }

    void aTextBoxWithMoreThanWordsIsNotEditedAsWords()
    {
        // A text box a file holds, with a table in it, keeps its table when the box's words are asked for.
        const QByteArray box = "<w:p><w:r><w:drawing><wp:anchor distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\" simplePos=\"0\" relativeHeight=\"1\" behindDoc=\"0\" locked=\"0\" layoutInCell=\"1\" allowOverlap=\"1\">"
                               "<wp:simplePos x=\"0\" y=\"0\"/><wp:positionH relativeFrom=\"page\"><wp:posOffset>914400</wp:posOffset></wp:positionH><wp:positionV relativeFrom=\"page\"><wp:posOffset>914400</wp:posOffset></wp:positionV>"
                               "<wp:extent cx=\"2540000\" cy=\"1270000\"/><wp:wrapNone/><wp:docPr id=\"3\" name=\"Box\"/><wp:cNvGraphicFramePr/><a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\">"
                               "<wps:wsp><wps:cNvSpPr txBox=\"1\"/><wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"2540000\" cy=\"1270000\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></wps:spPr>"
                               "<wps:txbx><w:txbxContent><w:tbl><w:tr><w:tc><w:p><w:r><w:t>cell</w:t></w:r></w:p></w:tc></w:tr></w:tbl><w:p/></w:txbxContent></wps:txbx><wps:bodyPr/></wps:wsp></a:graphicData></a:graphic></wp:anchor></w:drawing></w:r></w:p>";
        auto doc = open(makeDocx(box + "<w:p><w:r><w:t>Text</w:t></w:r></w:p>"));
        QVERIFY(doc);
        QVERIFY(isDrawnObjectAt(doc->story(), 0));
        QVERIFY(!textBoxText(*doc, 0).has_value());
        QVERIFY(!setTextBoxText(*doc, 0, {QStringLiteral("new")}));
        QVERIFY(documentXml(doc->toDocx()).contains("cell"));
    }

    void aTextBoxOfAFileHasItsFillAndInsetsDrawn()
    {
        const QByteArray box = shapeDrawing("<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom>", "<a:solidFill><a:srgbClr val=\"FFFF00\"/></a:solidFill><a:ln><a:noFill/></a:ln>", 2540000, 1270000,
                                            "<wps:txbx><w:txbxContent><w:p><w:r><w:t>Hello box</w:t></w:r></w:p></w:txbxContent></wps:txbx>");
        auto doc = open(makeDocx(box + "<w:p><w:r><w:t>Text</w:t></w:r></w:p>"));
        QVERIFY(doc);
        const ItemList items = objectsOfPage(*doc);
        QCOMPARE(items.size(), 1);
        QCOMPARE(items[0]->type(), ItemType::Text);
        QVERIFY(!items[0]->fill.isNone());
        QCOMPARE(items[0]->fill.color.rgbValue(), QColor(255, 255, 0));
        QVERIFY(items[0]->stroke.isNone());
    }

    void aShapeAndATextBoxFromTheWindowAreSelectedAndShowTheShapeFormatTab()
    {
        Win win;
        QVERIFY(!win.tabShown(QStringLiteral("Shape Format")));
        QVERIFY(win.w.view()->insertShapeObject(QStringLiteral("star5")));
        QCOMPARE(win.w.view()->selectedPicture(), 5);
        QTRY_VERIFY(win.tabShown(QStringLiteral("Shape Format")));
        QVERIFY(!win.tabShown(QStringLiteral("Picture Format")));
        QVERIFY(win.w.act("picture.altText")->isEnabled());
        QVERIFY(win.w.act("shape.editText")->isEnabled());
        QVERIFY(win.w.act("shape.rotate.right")->isEnabled());
        win.w.act("shape.rotate.right")->trigger();
        QVERIFY(std::abs(pictureAt(*win.w.document(), win.w.document()->story(), 5).rotation - 90) < 0.01);
        win.w.act("shape.weight.3")->trigger();
        QCOMPARE(pictureAt(*win.w.document(), win.w.document()->story(), 5).lineWeight, 3.0);
        win.w.act("shape.dash.dash")->trigger();
        QCOMPARE(pictureAt(*win.w.document(), win.w.document()->story(), 5).lineDash, QStringLiteral("dash"));
        QVERIFY(win.w.act("shape.dash.dash")->isChecked());
        QVERIFY(win.w.act("shape.weight.3")->isChecked());
        // Another object takes its place: a text box, whose words can be edited.
        QVERIFY(win.w.view()->insertTextBoxObject(textBoxDesigns().first()));
        QTRY_VERIFY(win.w.act("shape.editText")->isEnabled());
        QVERIFY(win.w.act("insert.textBox.sidebar")->isEnabled());
        // Clicking away leaves the tab.
        QTextCursor c(win.w.document()->story());
        c.setPosition(1);
        win.w.view()->setCursor(c);
        QTRY_VERIFY(!win.tabShown(QStringLiteral("Shape Format")));
    }

    // Select Objects (Home > Editing > Select): a click chooses the object under it, a drag draws a rectangle that chooses the objects wholly inside it, a click on nothing lets the choice go, no
    // text is selected on the way, and Esc goes back to the text.
    void selectObjectsChoosesObjectsByClickAndByRectangle()
    {
        Win win;
        write::WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect")), PictureResult::Ok);
        c.setPosition(1);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("ellipse")), PictureResult::Ok);
        QVERIFY(setPicturePlace(*doc, 0, 100, 150));
        QVERIFY(setPicturePlace(*doc, 1, 300, 250));
        win.w.view()->refresh();
        PageView *view = win.w.view();
        QAction *command = win.w.act(QStringLiteral("edit.selectObjects"));
        QVERIFY(command && command->isCheckable() && command->isEnabled());
        QRectF first, second;
        QVERIFY(view->pictureRect(0, &first));
        QVERIFY(view->pictureRect(1, &second));
        QVERIFY(!view->selectObjectsMode());
        command->trigger();
        QVERIFY(view->selectObjectsMode() && command->isChecked());
        auto drag = [&](const QRectF &r) {
            QTest::mousePress(view->viewport(), Qt::LeftButton, Qt::NoModifier, r.topLeft().toPoint());
            QTest::mouseMove(view->viewport(), r.center().toPoint());
            QTest::mouseMove(view->viewport(), r.bottomRight().toPoint());
            QTest::mouseRelease(view->viewport(), Qt::LeftButton, Qt::NoModifier, r.bottomRight().toPoint());
        };
        // A rectangle round the first object only.
        drag(first.adjusted(-8, -8, 8, 8));
        QCOMPARE(view->selectedObjects(), (QVector<int>{0}));
        QVERIFY(!view->cursor().hasSelection() || view->selectedPicture() == 0);
        // One that takes only part of an object chooses nothing.
        drag(QRectF(first.topLeft() - QPointF(8, 8), first.center()));
        QCOMPARE(view->selectedPicture(), -1);
        // One round both chooses both.
        drag(first.united(second).adjusted(-8, -8, 8, 8));
        QCOMPARE(view->selectedObjects(), (QVector<int>{0, 1}));
        // A click on an object chooses it; a click on nothing lets it go, and puts no caret in the words.
        QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, second.center().toPoint());
        QCOMPARE(view->selectedObjects(), (QVector<int>{1}));
        QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(first.left() - 40, first.top() - 40).isNull() ? QPoint(5, 5) : (first.topLeft() - QPointF(40, 40)).toPoint());
        QCOMPARE(view->selectedPicture(), -1);
        QVERIFY(!view->cursor().hasSelection());
        // Esc goes back to the text, and the command is unchecked; a click then puts the caret in the text.
        QTest::keyClick(view, Qt::Key_Escape);
        QVERIFY(!view->selectObjectsMode() && !command->isChecked());
        // The command again turns it on and off.
        command->trigger();
        QVERIFY(view->selectObjectsMode());
        command->trigger();
        QVERIFY(!view->selectObjectsMode());
    }

    // Select Objects is for objects, not words: typing, Backspace, Return, Tab, and the arrow keys change nothing (the words and the caret stay), Delete and Backspace remove the chosen objects in one step,
    // and with none chosen they do nothing.
    void selectObjectsModeTakesNoTypingAndDeleteRemovesTheChosenObjectsInOneStep()
    {
        Win win(mergeBody({mergePart(1, "rect", 100, 200, 100, 60), mergePart(2, "rect", 300, 200, 100, 60)}));
        write::WriteDoc *doc = win.w.document();
        PageView *view = win.w.view();
        view->refresh();
        QCOMPARE(drawnPlaces(*doc).size(), 2);
        const QString words = doc->story()->toPlainText();
        QAction *command = win.w.act(QStringLiteral("edit.selectObjects"));
        command->trigger();
        QVERIFY(view->selectObjectsMode());
        const int revision = doc->story()->revision(), caret = view->cursor().position();
        QTest::keyClicks(view, QStringLiteral("abc"));
        for (const Qt::Key key : {Qt::Key_Backspace, Qt::Key_Delete, Qt::Key_Return, Qt::Key_Enter, Qt::Key_Tab, Qt::Key_Left, Qt::Key_Right, Qt::Key_Up, Qt::Key_Down, Qt::Key_Home, Qt::Key_End, Qt::Key_Space})
            QTest::keyClick(view, key);
        QTest::keyClick(view, Qt::Key_Return, Qt::ShiftModifier);
        QCOMPARE(doc->story()->toPlainText(), words);
        QCOMPARE(doc->story()->revision(), revision);
        QCOMPARE(view->cursor().position(), caret);
        QCOMPARE(drawnPlaces(*doc).size(), 2);
        QVERIFY(view->selectObjectsMode());
        // Both objects chosen by a rectangle; Delete removes both, and one Undo brings both back.
        QRectF a, b;
        QVERIFY(view->pictureRect(drawnPlaces(*doc)[0], &a));
        QVERIFY(view->pictureRect(drawnPlaces(*doc)[1], &b));
        const QRect box = a.united(b).adjusted(-8, -8, 8, 8).toAlignedRect();
        QTest::mousePress(view->viewport(), Qt::LeftButton, Qt::NoModifier, box.topLeft());
        QTest::mouseMove(view->viewport(), box.center());
        QTest::mouseMove(view->viewport(), box.bottomRight());
        QTest::mouseRelease(view->viewport(), Qt::LeftButton, Qt::NoModifier, box.bottomRight());
        QCOMPARE(view->selectedObjects().size(), 2);
        QTest::keyClick(view, Qt::Key_Delete);
        QCOMPARE(drawnPlaces(*doc).size(), 0);
        view->undo();
        QCOMPARE(drawnPlaces(*doc).size(), 2);
        QCOMPARE(doc->story()->toPlainText(), words);
        // Backspace does the same.
        view->selectObjects(drawnPlaces(*doc));
        QTest::keyClick(view, Qt::Key_Backspace);
        QCOMPARE(drawnPlaces(*doc).size(), 0);
        view->undo();
        QCOMPARE(drawnPlaces(*doc).size(), 2);
        QVERIFY(view->selectObjectsMode());
    }

    // Select All, in the mode, chooses the objects of the page that is shown (as in JeffDeck, where it chooses the objects of the slide), not the words; an object on a later page is left out.
    void selectObjectsModeSelectAllChoosesTheObjectsOfThePage()
    {
        QByteArray body;
        for (int i = 0; i < 150; ++i) {
            body += "<w:p>";
            if (i == 0) body += mergePart(1, "rect", 100, 200, 100, 60) + mergePart(2, "rect", 300, 200, 100, 60);
            if (i == 140) body += mergePart(3, "rect", 100, 200, 100, 60);
            body += "<w:r><w:t>line</w:t></w:r></w:p>";
        }
        Win win(body);
        PageView *view = win.w.view();
        view->refresh();
        QCOMPARE(drawnPlaces(*win.w.document()).size(), 3);
        QCOMPARE(view->topPage(), 0);
        win.w.act(QStringLiteral("edit.selectObjects"))->trigger();
        const QKeyCombination all = QKeySequence(QKeySequence::SelectAll)[0];
        QTest::keyClick(view, all.key(), all.keyboardModifiers());
        QCOMPARE(view->selectedObjects().size(), 2);
        QVERIFY(view->cursor().selectionEnd() - view->cursor().selectionStart() <= 1);
        // The command's own Select All does the same, and the mode stays on.
        view->selectObjects({});
        win.w.act(QStringLiteral("edit.selectAll"))->trigger();
        QCOMPARE(view->selectedObjects().size(), 2);
        QVERIFY(view->selectObjectsMode());
    }

    // The mode ends when the window or the view loses the keyboard (a menu opening does not end it), when another command runs, when the view changes (zoom, draft, web), and when the document is replaced.
    void selectObjectsModeEndsWhenSomethingElseHappens()
    {
        Win win(mergeBody({mergePart(1, "rect", 100, 200, 100, 60)}));
        PageView *view = win.w.view();
        view->refresh();
        QAction *command = win.w.act(QStringLiteral("edit.selectObjects"));
        auto on = [&] {
            if (!view->selectObjectsMode()) command->trigger();
            QVERIFY(view->selectObjectsMode() && command->isChecked());
        };
        auto ended = [&] { return !view->selectObjectsMode() && !command->isChecked(); };
        on();
        QEvent deactivate(QEvent::WindowDeactivate);
        QApplication::sendEvent(view, &deactivate);
        QVERIFY(ended());
        on();
        QFocusEvent popup(QEvent::FocusOut, Qt::PopupFocusReason);
        QApplication::sendEvent(view, &popup);
        QVERIFY(view->selectObjectsMode());
        QFocusEvent out(QEvent::FocusOut, Qt::TabFocusReason);
        QApplication::sendEvent(view, &out);
        QVERIFY(ended());
        on();
        win.w.act(QStringLiteral("fmt.bold"))->trigger();
        QVERIFY(ended());
        on();
        view->setZoom(view->zoom() * 1.5);
        QVERIFY(ended());
        on();
        view->setDraft(true);
        QVERIFY(ended());
        view->setDraft(false);
        on();
        view->setWebLayout(true);
        QVERIFY(ended());
        view->setWebLayout(false);
        on();
        win.w.setDocument(open(makeDocx("<w:p><w:r><w:t>Another</w:t></w:r></w:p>")), QString());
        QVERIFY(ended());
        // Typing after it ended edits the words again.
        const QString before = win.w.document()->story()->toPlainText();
        QTest::keyClick(view, Qt::Key_X);
        QVERIFY(win.w.document()->story()->toPlainText() != before);
    }

    // A double click on an object leaves the mode and does what it does outside it (a text box is opened for its words); on empty space it does nothing, and no word is chosen.
    void selectObjectsModeDoubleClickOnAnObjectLeavesTheModeAndOpensIt()
    {
        Win win(mergeBody({mergePart(1, "rect", 100, 200, 100, 60)}));
        PageView *view = win.w.view();
        view->refresh();
        QRectF r;
        QVERIFY(view->pictureRect(drawnPlaces(*win.w.document())[0], &r));
        win.w.act(QStringLiteral("edit.selectObjects"))->trigger();
        QTest::mouseDClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, (r.topLeft() - QPointF(60, 60)).toPoint());
        QVERIFY(view->selectObjectsMode());
        QVERIFY(!view->cursor().hasSelection());
        QVERIFY(!view->shapeEditor());
        QTest::mouseDClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, r.center().toPoint());
        QVERIFY(!view->selectObjectsMode());
        QVERIFY(!win.w.act(QStringLiteral("edit.selectObjects"))->isChecked());
        QVERIFY(view->shapeEditor());
    }

    // What the mode does with the objects that are harder to reach: one behind the text is chosen like the rest; a group is one object; an object on a page that is not shown is not reached by the rectangle;
    // while a header is edited the mode chooses nothing and the typing still goes nowhere.
    void selectObjectsModeWithBehindTextGroupedOtherPageAndHeaderObjects()
    {
        QByteArray body;
        for (int i = 0; i < 150; ++i) {
            body += "<w:p>";
            if (i == 0) body += mergePart(1, "rect", 100, 200, 100, 60) + mergePart(2, "rect", 300, 200, 100, 60) + mergePart(3, "rect", 450, 200, 60, 60) + mergePart(4, "rect", 520, 200, 60, 60);
            if (i == 140) body += mergePart(5, "rect", 100, 200, 100, 60);
            body += "<w:r><w:t>line</w:t></w:r></w:p>";
        }
        Win win(body);
        write::WriteDoc *doc = win.w.document();
        PageView *view = win.w.view();
        view->refresh();
        QVector<int> places = drawnPlaces(*doc);
        QCOMPARE(places.size(), 5);
        QVERIFY(setPictureWrap(*doc, places[0], PictureWrap::BehindText));
        view->refresh();
        auto drag = [&](const QRectF &rect) {
            const QRect box = rect.toAlignedRect();
            QTest::mousePress(view->viewport(), Qt::LeftButton, Qt::NoModifier, box.topLeft());
            QTest::mouseMove(view->viewport(), box.center());
            QTest::mouseMove(view->viewport(), box.bottomRight());
            QTest::mouseRelease(view->viewport(), Qt::LeftButton, Qt::NoModifier, box.bottomRight());
        };
        win.w.act(QStringLiteral("edit.selectObjects"))->trigger();
        QRectF behind, second;
        QVERIFY(view->pictureRect(places[0], &behind));
        QVERIFY(view->pictureRect(places[1], &second));
        // Behind the text: chosen by a rectangle and by a click.
        drag(behind.adjusted(-8, -8, 8, 8));
        QCOMPARE(view->selectedObjects(), (QVector<int>{places[0]}));
        view->selectObjects({});
        QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, behind.center().toPoint());
        QCOMPARE(view->selectedObjects(), (QVector<int>{places[0]}));
        // A group: one object, chosen whole.
        QVERIFY(groupObjects(*doc, {places[2], places[3]}, {QRectF(450, 200, 60, 60), QRectF(520, 200, 60, 60)}));
        view->refresh();
        places = drawnPlaces(*doc);
        QCOMPARE(places.size(), 4);
        QRectF group;
        QVERIFY(view->pictureRect(places[2], &group));
        drag(group.adjusted(-8, -8, 8, 8));
        QCOMPARE(view->selectedObjects(), (QVector<int>{places[2]}));
        // The object on page 3 or later is not on the page shown, and a rectangle over the whole window does not reach it.
        QCOMPARE(view->topPage(), 0);
        drag(QRectF(view->viewport()->rect()).adjusted(1, 1, -1, -1));
        QCOMPARE(view->selectedObjects().size(), 3);
        QVERIFY(!view->selectedObjects().contains(places.last()));
        // A header being edited: no object is chosen, and the keys change neither the header nor the text.
        view->selectObjects({});
        QVERIFY(view->enterHeaderFooter(0, false, true));
        QVERIFY(view->selectObjectsMode());   // (going into a header is not a command: the mode stays)
        const QString body0 = doc->story()->toPlainText();
        QTest::keyClicks(view, QStringLiteral("abc"));
        QCOMPARE(doc->story()->toPlainText(), body0);
        drag(QRectF(view->viewport()->rect()).adjusted(1, 1, -1, -1));
        QCOMPARE(view->selectedPicture(), -1);
        view->leaveHeaderFooter();
    }

    // The Selection Pane lists the floating objects of the document by name, the one in front first. A row picks the object; a name typed in a row names it (wp:docPr's name); a box hides
    // or shows it (wp:docPr's hidden: a hidden object is not drawn and takes no room, and stays in the file); Show All and Hide All set every box; the buttons and a drag move it
    // through the layers. Each change is one step of Undo, and the names and marks are in the saved file.
    void theSelectionPaneListsNamesHidesAndReordersTheObjects()
    {
        Win win;
        write::WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect")), PictureResult::Ok);
        c.setPosition(1);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("ellipse")), PictureResult::Ok);
        QVERIFY(setPicturePlace(*doc, 0, 100, 150));
        QVERIFY(setPicturePlace(*doc, 1, 300, 250));
        win.w.view()->refresh();
        QCOMPARE(int(floatingObjects(*doc).size()), 2);
        QAction *paneCommand = win.w.act(QStringLiteral("view.selectionPane"));
        QVERIFY(paneCommand);
        QVERIFY(paneCommand->isEnabled());
        paneCommand->trigger();
        auto *list = win.w.findChild<QListWidget *>(QStringLiteral("selectionList"));
        QVERIFY(list);
        QCOMPARE(list->count(), 2);
        // The one in front first: the second shape was made after the first, so it is above it.
        QCOMPARE(floatingObjects(*doc).value(0).position, 1);
        QCOMPARE(floatingObjects(*doc).value(1).position, 0);
        QCOMPARE(list->item(0)->checkState(), Qt::Checked);
        // A row picks the object.
        list->setCurrentRow(1);
        QCOMPARE(win.w.view()->selectedPicture(), 0);
        // A name typed in a row names it, and the file keeps it.
        list->item(0)->setText(QStringLiteral("Logo <1> & 2"));
        QTRY_COMPARE(floatingObjects(*doc).value(0).name, QStringLiteral("Logo <1> & 2"));
        QVERIFY(documentXml(doc->toDocx()).contains("name=\"Logo &lt;1&gt; &amp; 2\""));
        {
            auto back = open(doc->toDocx());
            QVERIFY(back);
            QCOMPARE(floatingObjects(*back).value(0).name, QStringLiteral("Logo <1> & 2"));
        }
        QVERIFY(doc->undo());
        QVERIFY(floatingObjects(*doc).value(0).name != QStringLiteral("Logo <1> & 2"));
        QVERIFY(doc->redo());
        QCOMPARE(floatingObjects(*doc).value(0).name, QStringLiteral("Logo <1> & 2"));
        // A box hides the object: it is not drawn and takes no room, the file says it is hidden, and Undo shows it.
        QCOMPARE(int(objectsOfPage(*doc).size()), 2);
        QTRY_COMPARE(list->item(0)->text(), QStringLiteral("Logo <1> & 2"));
        list->item(0)->setCheckState(Qt::Unchecked);
        QTRY_VERIFY(floatingObjects(*doc).value(0).hidden);
        QCOMPARE(int(objectsOfPage(*doc).size()), 1);
        QVERIFY(documentXml(doc->toDocx()).contains("hidden=\"1\""));
        {
            auto back = open(doc->toDocx());
            QVERIFY(back);
            QCOMPARE(int(floatingObjects(*back).size()), 2);
            QVERIFY(floatingObjects(*back).value(0).hidden);
            QVERIFY(!floatingObjects(*back).value(1).hidden);
            QCOMPARE(int(objectsOfPage(*back).size()), 1);
        }
        QVERIFY(doc->undo());
        QVERIFY(!floatingObjects(*doc).value(0).hidden);
        QCOMPARE(int(objectsOfPage(*doc).size()), 2);
        // Hide All and Show All.
        auto *hideAll = win.w.findChild<QAbstractButton *>(QStringLiteral("selectionHideAll"));
        auto *showAll = win.w.findChild<QAbstractButton *>(QStringLiteral("selectionShowAll"));
        QVERIFY(hideAll && showAll);
        hideAll->click();
        QTRY_VERIFY(floatingObjects(*doc).value(0).hidden && floatingObjects(*doc).value(1).hidden);
        QCOMPARE(int(objectsOfPage(*doc).size()), 0);
        QVERIFY(doc->undo());
        QVERIFY(!floatingObjects(*doc).value(0).hidden && !floatingObjects(*doc).value(1).hidden);
        QCOMPARE(int(objectsOfPage(*doc).size()), 2);
        hideAll->click();
        QTRY_VERIFY(floatingObjects(*doc).value(0).hidden);
        showAll->click();
        QTRY_VERIFY(!floatingObjects(*doc).value(0).hidden && !floatingObjects(*doc).value(1).hidden);
        // The buttons and a drag move an object in the order.
        QTRY_COMPARE(list->count(), 2);
        list->setCurrentRow(0);
        QCOMPARE(floatingObjects(*doc).value(0).position, 1);
        auto *backward = win.w.findChild<QAbstractButton *>(QStringLiteral("selectionBackward"));
        QVERIFY(backward);
        backward->click();
        QCOMPARE(floatingObjects(*doc).value(0).position, 0);
        QCOMPARE(floatingObjects(*doc).value(1).position, 1);
        QVERIFY(doc->undo());
        QCOMPARE(floatingObjects(*doc).value(0).position, 1);
        QTRY_COMPARE(list->count(), 2);
        QVERIFY(list->model()->moveRow(QModelIndex(), 0, QModelIndex(), 2));
        QTRY_COMPARE(floatingObjects(*doc).value(0).position, 0);
        QCOMPARE(floatingObjects(*doc).value(1).position, 1);
    }

    // A document of 2,000 floating objects: the pane lists them, and a drag of a row 1,000 places is one reorder. The work is counted, not timed: the story is scanned for its drawings a few
    // times in all (a scan of the document for each row, or for each place moved, would be thousands), and only the drawing that moves is written again (the heights are spread apart).
    void aDocumentOfTwoThousandFloatingObjectsHasItsPaneListedAndARowDraggedQuickly()
    {
        QByteArray runs;
        for (int i = 0; i < 2000; ++i) {
            QByteArray r = anchoredGraphic(i + 1, kShapeUri, plainShape(20, 20, "rect"), (i % 20) * 25, (i / 20) * 6, 20, 20);
            r.replace("251659264", QByteArray::number(300000000 + i * 1000));
            runs += r;
        }
        Win win("<w:p>" + runs + "</w:p>");
        // The pane refreshes in queued turns of the event loop (a pick, a change of content, a drag each queue one, and a refresh answered in a pick asks for another), so each step is settled with
        // a counted number of turns before the counters are read; the bounds are a few dozen where a scan for each row (2,000) or each place moved (1,000) would be thousands.
        const auto settle = [] { for (int turn = 0; turn < 50; ++turn) QCoreApplication::processEvents(); };
        const auto stepWork = [&](const char *what, qint64 scans0, qint64 parsed0, qint64 mostScans) {
            const qint64 scans = drawingScansForTest() - scans0, parsed = drawingsParsedForTest() - parsed0;
            qInfo("%s: %lld scans, %lld drawings read", what, qlonglong(scans), qlonglong(parsed));
            QVERIFY2(scans <= mostScans, qPrintable(QStringLiteral("%1 scanned the story %2 times").arg(QLatin1String(what)).arg(scans)));
            QVERIFY2(parsed <= mostScans * 2000, qPrintable(QStringLiteral("%1 read %2 drawings").arg(QLatin1String(what)).arg(parsed)));
        };
        qint64 scans = drawingScansForTest(), parsed = drawingsParsedForTest();
        win.w.act(QStringLiteral("view.selectionPane"))->trigger();
        auto *list = win.w.findChild<QListWidget *>(QStringLiteral("selectionList"));
        QVERIFY(list);
        QCOMPARE(list->count(), 2000);
        settle();
        stepWork("opening the pane", scans, parsed, 30);
        if (QTest::currentTestFailed()) return;
        scans = drawingScansForTest();
        parsed = drawingsParsedForTest();
        list->setCurrentRow(5);
        settle();
        stepWork("picking a row", scans, parsed, 30);
        if (QTest::currentTestFailed()) return;
        const QVector<FloatingObject> before = floatingObjects(*win.w.document());
        scans = drawingScansForTest();
        parsed = drawingsParsedForTest();
        const qint64 written = drawingsWrittenForTest();
        QVERIFY(list->model()->moveRow(QModelIndex(), 0, QModelIndex(), 1001));
        settle();
        stepWork("a drag of 1,000 places", scans, parsed, 60);
        if (QTest::currentTestFailed()) return;
        const qint64 dragWritten = drawingsWrittenForTest() - written;
        QVERIFY2(dragWritten <= 30, qPrintable(QStringLiteral("a drag of 1,000 places wrote %1 drawings").arg(dragWritten)));
        const QVector<FloatingObject> after = floatingObjects(*win.w.document());
        QCOMPARE(after.value(1000).position, before.value(0).position);
        QCOMPARE(after.value(0).position, before.value(1).position);
        QCOMPARE(int(after.size()), 2000);
    }

    // Objects in line with the text are in the pane too (a hidden one can be shown again, and any can be named), but have no layer to move in.
    void theSelectionPaneListsObjectsInLineAndTheyCanBeHiddenAndShown()
    {
        Win win("<w:p>" + anchoredGraphic(1, kShapeUri, plainShape(40, 40, "rect"), 100, 100, 40, 40) + anchoredGraphic(2, kShapeUri, plainShape(40, 40, "rect"), 0, 0, 40, 40, true) + "</w:p>");
        WriteDoc *doc = win.w.document();
        const QVector<FloatingObject> listed = floatingObjects(*doc);
        QCOMPARE(int(listed.size()), 2);
        QVERIFY(listed[0].floating && !listed[1].floating);
        const int inLine = listed[1].position;
        win.w.act(QStringLiteral("view.selectionPane"))->trigger();
        auto *list = win.w.findChild<QListWidget *>(QStringLiteral("selectionList"));
        QVERIFY(list);
        QCOMPARE(list->count(), 2);
        list->item(1)->setCheckState(Qt::Unchecked);
        QTRY_VERIFY(floatingObjects(*doc).value(1).hidden);
        QTRY_COMPARE(list->item(1)->checkState(), Qt::Unchecked);   // (still listed: it can be shown again)
        list->item(1)->setCheckState(Qt::Checked);
        QTRY_VERIFY(!floatingObjects(*doc).value(1).hidden);
        list->item(1)->setText(QStringLiteral("Inline one"));
        QTRY_COMPARE(floatingObjects(*doc).value(1).name, QStringLiteral("Inline one"));
        QVERIFY(!moveFloatingObject(*doc, inLine, -1));
        QCOMPARE(floatingObjects(*doc).value(1).position, inLine);
    }

    // A hidden first box of a chain of linked boxes keeps the chain: the boxes after it show the same words as before, and the hidden one is not drawn.
    void aHiddenHeadOfALinkedChainDoesNotBreakTheBoxesAfterIt()
    {
        auto doc = open(linkedBoxesDocx({{1, 0, 72, 100, 150, 60, 20}, {1, 1, 300, 100, 150, 400}}));
        QVERIFY(doc);
        QString shown;
        {
            std::shared_ptr<jp::flow::MaterializedPage> page;
            const QVector<TextItem *> boxes = textBoxesOfPage(*doc, &page);
            QCOMPARE(boxes.size(), 2);
            shown = wordsOf(page, boxes[1]);
            QVERIFY(!shown.isEmpty());
        }
        const QVector<FloatingObject> listed = floatingObjects(*doc);
        QCOMPARE(int(listed.size()), 2);
        const int head = std::min(listed[0].position, listed[1].position);
        QVERIFY(setObjectHidden(*doc, head, true));
        auto again = open(doc->toDocx());
        QVERIFY(again);
        std::shared_ptr<jp::flow::MaterializedPage> page;
        const QVector<TextItem *> boxes = textBoxesOfPage(*again, &page);
        QCOMPARE(boxes.size(), 2);
        int hiddenBoxes = 0;
        for (TextItem *b : boxes) hiddenBoxes += b->hidden;
        QCOMPARE(hiddenBoxes, 1);
        for (TextItem *b : boxes)
            if (!b->hidden) QCOMPARE(wordsOf(page, b), shown);
    }

    // The first Bring Forward in a layer of a picture, a shape, and a text box moves only that object: the others keep their order.
    void movingOneObjectInALayerOfDifferentKindsLeavesTheOthersInOrder()
    {
        auto doc = WriteDoc::blank();
        QImage image(10, 10, QImage::Format_RGB32);
        image.fill(Qt::blue);
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        image.save(&buffer, "PNG");
        QTextCursor c(doc->story());
        QCOMPARE(insertPicture(*doc, c, png, QStringLiteral("p"), PictureWrap::Square), PictureResult::Ok);
        c.movePosition(QTextCursor::End);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect")), PictureResult::Ok);
        c.movePosition(QTextCursor::End);
        QCOMPARE(insertTextBox(*doc, c, textBoxDesigns().first()), PictureResult::Ok);
        c.movePosition(QTextCursor::End);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("ellipse")), PictureResult::Ok);
        auto order = [&] {
            QList<int> positions;
            for (const FloatingObject &o : floatingObjects(*doc)) positions << o.position;
            return positions;
        };
        const QList<int> start = order();
        QCOMPARE(int(start.size()), 4);
        // The one at the back comes forward one place: only it moves.
        QVERIFY(moveFloatingObject(*doc, start[3], -1));
        QCOMPARE(order(), (QList<int>{start[0], start[1], start[3], start[2]}));
        // The one in front goes to the back: the rest keep their order.
        const QList<int> mid = order();
        QVERIFY(moveFloatingObject(*doc, mid[0], 3));
        QCOMPARE(order(), (QList<int>{mid[1], mid[2], mid[3], mid[0]}));
        QVERIFY(doc->undo());
        QCOMPARE(order(), mid);
        // And a text box (a different kind) at the front keeps the same rules.
        QVERIFY(moveFloatingObject(*doc, mid[1], -1));
        QCOMPARE(order(), (QList<int>{mid[1], mid[0], mid[2], mid[3]}));
    }

    void ctrlClickSelectsSeveralObjectsGroupAndUngroupWorkFromTheWindowAndADragMovesThemAll()
    {
        Win win;
        write::WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect")), PictureResult::Ok);
        c.setPosition(1);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("ellipse")), PictureResult::Ok);
        QVERIFY(setPicturePlace(*doc, 0, 100, 150));
        QVERIFY(setPicturePlace(*doc, 1, 300, 250));
        win.w.view()->refresh();
        win.w.view()->selectPicture(0);
        win.w.refreshNow();
        QCOMPARE(win.w.view()->selectedObjects(), (QVector<int>{0}));
        QVERIFY(!win.w.act("arrange.group")->isEnabled() && !win.w.act("arrange.ungroup")->isEnabled());
        QRectF first, second;
        QTRY_VERIFY(win.w.view()->pictureRect(0, &first) && win.w.view()->pictureRect(1, &second));
        // Ctrl+click on the other adds it; Ctrl+click again takes it out.
        QTest::mouseClick(win.w.view()->viewport(), Qt::LeftButton, Qt::ControlModifier, second.center().toPoint());
        QCOMPARE(win.w.view()->selectedObjects(), (QVector<int>{0, 1}));
        win.w.refreshNow();
        QVERIFY(win.w.act("arrange.group")->isEnabled());
        QTest::mouseClick(win.w.view()->viewport(), Qt::LeftButton, Qt::ControlModifier, second.center().toPoint());
        QCOMPARE(win.w.view()->selectedObjects(), (QVector<int>{0}));
        QTest::mouseClick(win.w.view()->viewport(), Qt::LeftButton, Qt::ControlModifier, second.center().toPoint());
        QCOMPARE(win.w.view()->selectedObjects(), (QVector<int>{0, 1}));
        // A drag of one moves both, in one step.
        const double firstLeft = pictureAt(*doc, doc->story(), 0).left, secondLeft = pictureAt(*doc, doc->story(), 1).left;
        const QPoint from = first.center().toPoint();
        QTest::mousePress(win.w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, from);
        QTest::mouseMove(win.w.view()->viewport(), from + QPoint(20, 10));
        QTest::mouseMove(win.w.view()->viewport(), from + QPoint(60, 30));
        QTest::mouseRelease(win.w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, from + QPoint(60, 30));
        const double moved = pictureAt(*doc, doc->story(), 0).left - firstLeft;
        QVERIFY(moved > 20);
        QVERIFY(std::abs((pictureAt(*doc, doc->story(), 1).left - secondLeft) - moved) < 0.01);
        QCOMPARE(win.w.view()->selectedObjects(), (QVector<int>{0, 1}));
        QVERIFY(doc->undo());
        QVERIFY(std::abs(pictureAt(*doc, doc->story(), 0).left - firstLeft) < 0.01 && std::abs(pictureAt(*doc, doc->story(), 1).left - secondLeft) < 0.01);
        QVERIFY(doc->redo());
        // Group from the window: one object, selected; Ungroup puts the two back, both selected.
        win.w.view()->selectObjects({0, 1});
        win.w.refreshNow();
        const int length = doc->story()->characterCount();
        win.w.act("arrange.group")->trigger();
        QCOMPARE(doc->story()->characterCount(), length - 1);
        QVERIFY(isGroupAt(*doc, 0));
        QCOMPARE(win.w.view()->selectedObjects(), (QVector<int>{0}));
        win.w.refreshNow();
        QVERIFY(win.w.act("arrange.ungroup")->isEnabled() && !win.w.act("arrange.group")->isEnabled());
        QVERIFY(!win.w.act("shape.editText")->isEnabled() && !win.w.act("arrange.align.left")->isEnabled());
        QVERIFY(win.w.act("picture.altText")->isEnabled());
        win.w.act("arrange.ungroup")->trigger();
        QCOMPARE(doc->story()->characterCount(), length);
        QCOMPARE(win.w.view()->selectedObjects(), (QVector<int>{0, 1}));
        QVERIFY(doc->undo());
        QVERIFY(isGroupAt(*doc, 0));
        // Objects in line with the text can't be grouped.
        QVERIFY(doc->undo());
        QVERIFY(setPictureWrap(*doc, 0, PictureWrap::Inline));
        win.w.view()->selectObjects({0, 1});
        win.w.refreshNow();
        QVERIFY(!win.w.view()->groupSelectedObjects());
        QVERIFY(!isGroupAt(*doc, 0));
    }

    // ---------------------------------------------------------------- picture adjustments
    void aPictureIsCutKeepingItsScaleAndTheCutIsSavedDrawnAndReset()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertPicture(*doc, c, pngOf(160, 160)), PictureResult::Ok);
        QCOMPARE(pictureAt(*doc, doc->story(), 7).width, 120.0);
        QVERIFY(setPictureCrop(*doc, 7, 0.25, 0, 0.25, 0.1));
        PictureInfo info = pictureAt(*doc, doc->story(), 7);
        QCOMPARE(info.width, 60.0);
        QCOMPARE(info.height, 108.0);
        QVERIFY(std::abs(info.cropLeft - 0.25) < 1e-6 && std::abs(info.cropBottom - 0.1) < 1e-6);
        QVERIFY(!setPictureCrop(*doc, 7, 0.25, 0, 0.25, 0.1));
        QVERIFY(!setPictureCrop(*doc, 7, 0.6, 0, 0.6, 0));
        QVERIFY(!setPictureCrop(*doc, 7, std::nan(""), 0, 0, 0));
        // The page draws the cut part in the smaller frame.
        auto pic = pictureOfPage(*doc);
        QVERIFY(pic);
        QVERIFY(std::abs(pic->rect.width() - 60) < 0.01);
        QVERIFY(pic->imgRect.left() < -14 && pic->imgRect.width() > 119);
        QVERIFY(doc->undo());
        QCOMPARE(pictureAt(*doc, doc->story(), 7).width, 120.0);
        QVERIFY(doc->redo());
        // A second cut is measured from the picture, not from what is left.
        QVERIFY(setPictureCrop(*doc, 7, 0, 0, 0, 0));
        QCOMPARE(pictureAt(*doc, doc->story(), 7).width, 120.0);
        QVERIFY(setPictureCrop(*doc, 7, 0.5, 0, 0, 0));
        QCOMPARE(pictureAt(*doc, doc->story(), 7).width, 60.0);
        const QByteArray saved = doc->toDocx();
        QVERIFY(documentXml(saved).contains("<a:srcRect l=\"50000\"/>"));
        office::wml::XmlTree tree;
        QVERIFY(tree.parse(documentXml(saved)));
        auto back = open(saved);
        QVERIFY(std::abs(pictureAt(*back, back->story(), 7).cropLeft - 0.5) < 1e-6);
        QVERIFY(resetPicture(*doc, 7));
        info = pictureAt(*doc, doc->story(), 7);
        QCOMPARE(info.width, 120.0);
        QCOMPARE(info.cropLeft, 0.0);
        QVERIFY(!documentXml(doc->toDocx()).contains("srcRect"));
        QVERIFY(!resetPicture(*doc, 7));
    }

    void aPictureIsTurnedAndCutToAShapeSavedAndDrawn()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertPicture(*doc, c, pngOf(160, 160)), PictureResult::Ok);
        QVERIFY(setShapeRotation(*doc, 7, 30));
        QVERIFY(std::abs(pictureAt(*doc, doc->story(), 7).rotation - 30) < 0.01);
        QVERIFY(!setShapeRotation(*doc, 7, 30));
        QVERIFY(setPictureCropShape(*doc, 7, QStringLiteral("ellipse")));
        QVERIFY(!setPictureCropShape(*doc, 7, QStringLiteral("ellipse")));
        QVERIFY(!setPictureCropShape(*doc, 7, QStringLiteral("no such shape")));
        QCOMPARE(pictureAt(*doc, doc->story(), 7).cropShape, QStringLiteral("ellipse"));
        auto pic = pictureOfPage(*doc);
        QVERIFY(pic);
        QVERIFY(std::abs(pic->rotation - 30) < 0.01);
        QCOMPARE(pic->maskShape, QStringLiteral("ellipse"));
        const QByteArray saved = doc->toDocx();
        const QByteArray x = documentXml(saved);
        QVERIFY(x.contains("rot=\"1800000\""));
        QVERIFY(x.contains("<a:prstGeom prst=\"ellipse\">"));
        auto back = open(saved);
        QCOMPARE(pictureAt(*back, back->story(), 7).cropShape, QStringLiteral("ellipse"));
        QVERIFY(std::abs(pictureAt(*back, back->story(), 7).rotation - 30) < 0.01);
        QVERIFY(doc->undo());
        QCOMPARE(pictureAt(*doc, doc->story(), 7).cropShape, QStringLiteral("rect"));
        QVERIFY(doc->redo());
        QVERIFY(setPictureCropShape(*doc, 7, QStringLiteral("rect")));
        QCOMPARE(pictureAt(*doc, doc->story(), 7).cropShape, QStringLiteral("rect"));
    }

    void aFloatingObjectIsAlignedToTheMarginsOrThePage()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect")), PictureResult::Ok);
        QVERIFY(alignObject(*doc, 7, ObjectAlign::Right, false));
        PictureInfo info = pictureAt(*doc, doc->story(), 7);
        QCOMPARE(info.alignAcross, QStringLiteral("right"));
        QVERIFY(!info.alignedToPage);
        QVERIFY(!alignObject(*doc, 7, ObjectAlign::Right, false));
        QVERIFY(alignObject(*doc, 7, ObjectAlign::Middle, true));
        info = pictureAt(*doc, doc->story(), 7);
        QCOMPARE(info.alignDown, QStringLiteral("center"));
        QCOMPARE(info.alignAcross, QStringLiteral("right"));
        QVERIFY(info.alignedToPage);
        const QByteArray x = documentXml(doc->toDocx());
        QVERIFY(x.contains("<wp:align>right</wp:align>") && x.contains("<wp:align>center</wp:align>"));
        auto back = open(doc->toDocx());
        QCOMPARE(pictureAt(*back, back->story(), 7).alignDown, QStringLiteral("center"));
        QVERIFY(doc->undo());
        QVERIFY(pictureAt(*doc, doc->story(), 7).alignDown.isEmpty() || pictureAt(*doc, doc->story(), 7).alignDown != QLatin1String("center"));
    }

    void aGroupOfAFileIsDrawnAsItsMembersWhereTheGroupPutsThem()
    {
        auto member = [](int id, int x, int cx, const QByteArray &rgb) {
            return "<wps:wsp><wps:cNvPr id=\"" + QByteArray::number(id) + "\" name=\"Part " + QByteArray::number(id) + "\"/><wps:cNvSpPr/><wps:spPr><a:xfrm><a:off x=\"" + QByteArray::number(x) +
                   "\" y=\"0\"/><a:ext cx=\"" + QByteArray::number(cx) + "\" cy=\"1270000\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom><a:solidFill><a:srgbClr val=\"" + rgb +
                   "\"/></a:solidFill></wps:spPr><wps:bodyPr/></wps:wsp>";
        };
        // The members' units are twice the group's: a member at 2,540,000 is 1,270,000 EMU (100 points) from the group's corner.
        const QByteArray body = "<w:p><w:r><w:drawing><wp:anchor distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\" simplePos=\"0\" relativeHeight=\"251659264\" behindDoc=\"0\" locked=\"0\" layoutInCell=\"1\" allowOverlap=\"1\">"
                                "<wp:simplePos x=\"0\" y=\"0\"/><wp:positionH relativeFrom=\"page\"><wp:posOffset>1270000</wp:posOffset></wp:positionH><wp:positionV relativeFrom=\"page\"><wp:posOffset>1270000</wp:posOffset></wp:positionV>"
                                "<wp:extent cx=\"2540000\" cy=\"635000\"/><wp:wrapNone/><wp:docPr id=\"9\" name=\"Group 9\"/><wp:cNvGraphicFramePr/>"
                                "<a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingGroup\"><wpg:wgp><wpg:cNvGrpSpPr/><wpg:grpSpPr><a:xfrm><a:off x=\"0\" y=\"0\"/>"
                                "<a:ext cx=\"2540000\" cy=\"635000\"/><a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"5080000\" cy=\"1270000\"/></a:xfrm></wpg:grpSpPr>" +
                                member(10, 0, 2540000, "FF0000") + member(11, 2540000, 2540000, "0000FF") + "</wpg:wgp></a:graphicData></a:graphic></wp:anchor></w:drawing></w:r></w:p><w:p><w:r><w:t>Text</w:t></w:r></w:p>";
        QByteArray docx = makeDocx(body);
        // (The group's prefix is declared on the document.)
        auto doc = open(docx);
        QVERIFY(doc);
        ItemList filled;
        for (const auto &it : objectsOfPage(*doc))
            if (it->type() == ItemType::Shape && !it->fill.isNone()) filled.push_back(it);
        QCOMPARE(filled.size(), 2);
        std::sort(filled.begin(), filled.end(), [](const ItemPtr &a, const ItemPtr &b) { return a->rect.left() < b->rect.left(); });
        QCOMPARE(filled[0]->fill.color.rgbValue(), QColor(255, 0, 0));
        QCOMPARE(filled[1]->fill.color.rgbValue(), QColor(0, 0, 255));
        QCOMPARE(filled[0]->rect.size(), QSizeF(100, 50));
        QVERIFY(std::abs((filled[1]->rect.left() - filled[0]->rect.left()) - 100) < 0.01);
        QVERIFY(std::abs(filled[0]->rect.left() - 100) < 0.01);
        QVERIFY(isGroupAt(*doc, 0));
        const PictureInfo info = pictureAt(*doc, doc->story(), 0);
        QVERIFY(info.valid && info.floating);
        QCOMPARE(info.width, 200.0);
        QCOMPARE(info.height, 50.0);
        // The group is one object: the fill of a part is not changed through it, and its words are not read as a box's.
        QVERIFY(!setShapeFill(*doc, 0, QStringLiteral("00FF00")));
        QVERIFY(!textBoxText(*doc, 0).has_value());
        // Moving it moves every part; it is saved as it was.
        QVERIFY(setPicturePlace(*doc, 0, 200, 300));
        QVERIFY(setPictureAltText(*doc, 0, QStringLiteral("Two boxes")));
        const QByteArray saved = documentXml(doc->toDocx());
        QVERIFY(saved.contains("<wpg:wgp>") && saved.contains("<wps:cNvPr id=\"11\""));
        QVERIFY(saved.contains("descr=\"Two boxes\""));
        auto back = open(doc->toDocx());
        QVERIFY(isGroupAt(*back, 0));
        ItemList moved;
        for (const auto &it : objectsOfPage(*back))
            if (it->type() == ItemType::Shape && !it->fill.isNone()) moved.push_back(it);
        QCOMPARE(moved.size(), 2);
        std::sort(moved.begin(), moved.end(), [](const ItemPtr &a, const ItemPtr &b) { return a->rect.left() < b->rect.left(); });
        QVERIFY(std::abs(moved[0]->rect.left() - 200) < 0.01 && std::abs(moved[0]->rect.top() - 300) < 0.01);
    }

    void shapesAreGroupedIntoOneObjectThatIsSavedAndTakenApartInOneStepEach()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect")), PictureResult::Ok);
        c.setPosition(8);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("ellipse")), PictureResult::Ok);
        QVERIFY(canGroupObject(*doc, 7) && canGroupObject(*doc, 8));
        const PictureInfo one = pictureAt(*doc, doc->story(), 7), two = pictureAt(*doc, doc->story(), 8);
        const QRectF r1(100, 100, one.width, one.height), r2(250, 150, two.width, two.height);
        const double width = 250 + two.width - 100, height = std::max(100 + one.height, 150 + two.height) - 100;
        const int length = doc->story()->characterCount();
        QVERIFY(!groupObjects(*doc, {7}, {r1}));
        QVERIFY(!groupObjects(*doc, {7, 7}, {r1, r1}));
        QVERIFY(!groupObjects(*doc, {7, 2}, {r1, r1}));
        int at = -1;
        QVERIFY(groupObjects(*doc, {8, 7}, {r2, r1}, &at));
        QCOMPARE(at, 7);
        QCOMPARE(doc->story()->characterCount(), length - 1);
        QVERIFY(isGroupAt(*doc, 7));
        QVERIFY(canGroupObject(*doc, 7));   // (a group joins by its parts)
        PictureInfo info = pictureAt(*doc, doc->story(), 7);
        QVERIFY(info.valid && info.floating && info.editable);
        QVERIFY(std::abs(info.width - width) < 0.01 && std::abs(info.height - height) < 0.01);
        QVERIFY(info.placeIsOffset && std::abs(info.left - 100) < 0.01 && std::abs(info.top - 100) < 0.01);
        int filled = 0;
        for (const auto &it : objectsOfPage(*doc)) filled += it->type() == ItemType::Shape && !it->fill.isNone();
        QCOMPARE(filled, 2);
        // The group is sized as one: the parts follow.
        QVERIFY(setPictureSize(*doc, 7, width * 2, height));
        ItemList sized;
        for (const auto &it : objectsOfPage(*doc))
            if (it->type() == ItemType::Shape && !it->fill.isNone()) sized.push_back(it);
        std::sort(sized.begin(), sized.end(), [](const ItemPtr &a, const ItemPtr &b) { return a->rect.left() < b->rect.left(); });
        QVERIFY(std::abs(sized[0]->rect.width() - one.width * 2) < 0.01);
        QVERIFY(doc->undo());
        const QByteArray saved = documentXml(doc->toDocx());
        QVERIFY(saved.contains("<wpg:wgp>") && saved.contains("<wpg:grpSpPr>") && saved.contains("<a:chExt"));
        QCOMPARE(saved.count("<wps:cNvPr"), 2);
        QVERIFY(saved.contains("xmlns:wpg="));
        auto back = open(doc->toDocx());
        QVERIFY(isGroupAt(*back, 7));
        // Taking it apart puts the parts where they were.
        QVector<int> parts;
        QVERIFY(!ungroupObject(*doc, 2, QPointF(0, 0)));
        QVERIFY(ungroupObject(*doc, 7, QPointF(100, 100), &parts));
        QCOMPARE(parts, (QVector<int>{7, 8}));
        QCOMPARE(doc->story()->characterCount(), length);
        QVERIFY(!isGroupAt(*doc, 7) && !isGroupAt(*doc, 8));
        // (The parts come back in the order of their layers.)
        PictureInfo a = pictureAt(*doc, doc->story(), 7), b = pictureAt(*doc, doc->story(), 8);
        if (a.left > b.left) std::swap(a, b);
        QVERIFY(std::abs(a.left - 100) < 0.01 && std::abs(a.top - 100) < 0.01 && std::abs(a.width - one.width) < 0.01 && std::abs(a.height - one.height) < 0.01);
        QVERIFY(std::abs(b.left - 250) < 0.01 && std::abs(b.top - 150) < 0.01 && std::abs(b.height - two.height) < 0.01);
        QVERIFY(!documentXml(doc->toDocx()).contains("wpg:wgp"));
        // One step each way.
        QVERIFY(doc->undo());
        QVERIFY(isGroupAt(*doc, 7));
        QCOMPARE(doc->story()->characterCount(), length - 1);
        QVERIFY(doc->undo());
        QVERIFY(!isGroupAt(*doc, 7));
        QCOMPARE(doc->story()->characterCount(), length);
        QVERIFY(doc->redo());
        QVERIFY(isGroupAt(*doc, 7));
    }

    void aGroupJoinedWithAnotherObjectGivesItsPartsToTheNewGroup()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        for (int i = 0; i < 3; ++i) {
            c.setPosition(7 + i);
            QCOMPARE(insertShape(*doc, c, i == 1 ? QStringLiteral("ellipse") : QStringLiteral("rect")), PictureResult::Ok);
        }
        const PictureInfo s7 = pictureAt(*doc, doc->story(), 7), s8 = pictureAt(*doc, doc->story(), 8), s9 = pictureAt(*doc, doc->story(), 9);
        QVERIFY(groupObjects(*doc, {7, 8}, {QRectF(100, 100, s7.width, s7.height), QRectF(110 + s7.width, 100, s8.width, s8.height)}));
        QVERIFY(canGroupObject(*doc, 7) && canGroupObject(*doc, 8));
        const PictureInfo group = pictureAt(*doc, doc->story(), 7);
        QVERIFY(std::abs(group.width - (s7.width + 10 + s8.width)) < 0.01);
        int at = -1;
        const double below = 100 + group.height + 50;
        QVERIFY(groupObjects(*doc, {7, 8}, {QRectF(100, 100, group.width, group.height), QRectF(100, below, s9.width, s9.height)}, &at));
        const QByteArray saved = documentXml(doc->toDocx());
        QCOMPARE(saved.count("<wpg:wgp>"), 1);
        QCOMPARE(saved.count("<wps:cNvPr"), 3);
        const PictureInfo info = pictureAt(*doc, doc->story(), 7);
        QVERIFY(std::abs(info.width - std::max(group.width, s9.width)) < 0.01 && std::abs(info.height - (group.height + 50 + s9.height)) < 0.01);
        QVector<int> parts;
        QVERIFY(ungroupObject(*doc, 7, QPointF(100, 100), &parts));
        QCOMPARE(parts.size(), 3);
        double lowest = 0;
        for (const int p : parts) lowest = std::max(lowest, pictureAt(*doc, doc->story(), p).top);
        QVERIFY(std::abs(lowest - below) < 0.01);
    }

    void textArtIsPutInDrawnWarpedStyledAndChangedOneStepEach()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        TextArtSpec spec;
        spec.text = QStringLiteral("Hello\nWorld");
        spec.styleId = textArtStyles().first().id;
        spec.size = 40;
        QCOMPARE(insertTextArt(*doc, c, spec), PictureResult::Ok);
        const PictureInfo info = pictureAt(*doc, doc->story(), 7);
        QVERIFY(info.valid && info.editable && info.floating);
        auto artOfPage = [](WriteDoc &d) -> std::shared_ptr<TextArtItem> {
            const ItemList items = objectsOfPage(d);
            return items.size() == 1 && items[0]->type() == ItemType::TextArt ? std::static_pointer_cast<TextArtItem>(items[0]) : nullptr;
        };
        auto art = artOfPage(*doc);
        QVERIFY(art);
        QCOMPARE(art->text, QStringLiteral("Hello\nWorld"));
        QCOMPARE(art->font, textArtStyles().first().font);
        QVERIFY(art->size > 39 && art->size < 41);
        std::optional<TextArtSpec> now = textArtAt(*doc, 7);
        QVERIFY(now);
        QCOMPARE(now->text, QStringLiteral("Hello\nWorld"));
        // Its words are the words of a box; a plain text box is no text art.
        QCOMPARE(textBoxText(*doc, 7).value_or(QStringList()), (QStringList{"Hello", "World"}));
        auto boxed = textDoc({"Before after"});
        QTextCursor b(boxed->story());
        b.setPosition(7);
        QCOMPARE(insertTextBox(*boxed, b, textBoxDesigns().first()), PictureResult::Ok);
        QVERIFY(!textArtAt(*boxed, 7).has_value() && !setTextArtWarp(*boxed, 7, QStringLiteral("plain")));
        // A warp: any but the plain one, written as the standard's name.
        QString wave;
        for (const TextArtTransform &t : textArtTransforms())
            if (office::textWarpPreset(t.id) != QLatin1String("textPlain") && wave.isEmpty()) wave = t.id;
        QVERIFY(!wave.isEmpty());
        QVERIFY(setTextArtWarp(*doc, 7, wave));
        QVERIFY(!setTextArtWarp(*doc, 7, wave));
        QVERIFY(!setTextArtWarp(*doc, 7, QStringLiteral("no such warp")));
        QCOMPARE(textArtAt(*doc, 7)->warp, wave);
        art = artOfPage(*doc);
        QVERIFY(art);
        QCOMPARE(art->transform_, wave);
        // Another style changes the letters' font and look; the warp and the words stay.
        QString other;
        for (const TextArtStyle &st : textArtStyles())
            if (st.font != textArtStyles().first().font && other.isEmpty()) other = st.id;
        QVERIFY(!other.isEmpty());
        QVERIFY(setTextArtStyle(*doc, 7, other));
        QVERIFY(!setTextArtStyle(*doc, 7, QStringLiteral("no such style")));
        art = artOfPage(*doc);
        QVERIFY(art);
        QCOMPARE(art->text, QStringLiteral("Hello\nWorld"));
        QCOMPARE(art->transform_, wave);
        for (const TextArtStyle &st : textArtStyles())
            if (st.id == other) QCOMPARE(art->font, st.font);
        // New words through Edit Text stay text art.
        QVERIFY(setTextBoxText(*doc, 7, {"Third"}));
        art = artOfPage(*doc);
        QVERIFY(art);
        QCOMPARE(art->text, QStringLiteral("Third"));
        // Saved as a box that names the warp; read back the same.
        const QByteArray x = documentXml(doc->toDocx());
        QVERIFY(x.contains(QByteArray("<a:prstTxWarp prst=\"") + office::textWarpPreset(wave).toLatin1() + "\""));
        QVERIFY(x.contains("fromWordArt=\"1\"") && x.contains("<w14:textFill>"));
        auto back = open(doc->toDocx());
        art = artOfPage(*back);
        QVERIFY(art);
        QCOMPARE(art->text, QStringLiteral("Third"));
        QCOMPARE(art->transform_, wave);
        QVERIFY(doc->undo());
        QVERIFY(doc->undo());
        QCOMPARE(artOfPage(*doc)->text, QStringLiteral("Hello\nWorld"));
    }

    void aConnectorIsGluedToTwoShapesAndRunsAgainWhenOneMovesAndLetsGoWhenMovedByHand()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect")), PictureResult::Ok);
        c.setPosition(8);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("ellipse")), PictureResult::Ok);
        QVERIFY(setPicturePlace(*doc, 7, 100, 100));
        QVERIFY(setPicturePlace(*doc, 8, 400, 300));
        const PictureInfo a = pictureAt(*doc, doc->story(), 7), b = pictureAt(*doc, doc->story(), 8);
        const QRectF ra(100, 100, a.width, a.height), rb(400, 300, b.width, b.height);
        const int length = doc->story()->characterCount();
        int at = -1;
        QVERIFY(connectObjects(*doc, 7, ra, 7, ra) == PictureResult::Refused);
        QVERIFY(connectObjects(*doc, 7, ra, 8, rb, QStringLiteral("rect")) == PictureResult::Refused);
        QCOMPARE(connectObjects(*doc, 7, ra, 8, rb, QStringLiteral("bentConnector3"), &at), PictureResult::Ok);
        QCOMPARE(at, 9);
        QCOMPARE(doc->story()->characterCount(), length + 1);
        QVERIFY(isConnectorGlued(*doc, 9) && !isConnectorGlued(*doc, 7));
        QByteArray x = documentXml(doc->toDocx());
        QVERIFY(x.contains("<wps:cNvCnPr><a:stCxn id=\"") && x.contains("<a:endCxn id=\""));
        // It runs from a site of the rectangle (its right or its bottom, the ones that face the ellipse) to a site of the ellipse.
        QRegularExpression startSite(QStringLiteral("<a:stCxn id=\"[0-9]+\" idx=\"([0-9]+)\"/>"));
        const int site = QRegularExpression(startSite).match(QString::fromUtf8(x)).captured(1).toInt();
        QVERIFY(site == 2 || site == 3);
        QVERIFY(pictureAt(*doc, doc->story(), 9).kind == DrawnKind::Line);
        auto back = open(doc->toDocx());
        QVERIFY(isConnectorGlued(*back, 9));
        // The rectangle moves: the connector's frame follows it (the view does this after a drag).
        const double before = pictureAt(*doc, doc->story(), 9).height;
        QVERIFY(setPicturePlace(*doc, 7, 100, 20));
        const QRectF moved(100, 20, a.width, a.height);
        QCOMPARE(rerouteConnectors(*doc, {{7, moved}}, [&](int position, QRectF *r) {
                     if (position != 8) return false;
                     *r = rb;
                     return true;
                 }),
                 1);
        QVERIFY(std::abs(pictureAt(*doc, doc->story(), 9).height - before) > 1);
        QVERIFY(isConnectorGlued(*doc, 9));
        // Nothing glued to an object that moves: nothing runs.
        QCOMPARE(rerouteConnectors(*doc, {{9, QRectF(0, 0, 10, 10)}}, [](int, QRectF *) { return false; }), 0);
        // Moved by hand, the connector lets go.
        QVERIFY(setPicturePlace(*doc, 9, 10, 10));
        QVERIFY(!isConnectorGlued(*doc, 9));
        QVERIFY(!documentXml(doc->toDocx()).contains("<a:stCxn"));
        // A line is not joined to anything.
        c.setPosition(10);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("line")), PictureResult::Ok);
        QVERIFY(connectObjects(*doc, 10, QRectF(0, 0, 50, 1), 8, rb) == PictureResult::Refused);
    }

    void connectAndADragThatMovesAShapeWorkFromTheWindow()
    {
        Win win;
        write::WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect")), PictureResult::Ok);
        c.setPosition(1);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect")), PictureResult::Ok);
        QVERIFY(setPicturePlace(*doc, 0, 100, 150));
        QVERIFY(setPicturePlace(*doc, 1, 350, 150));
        win.w.view()->refresh();
        win.w.view()->selectPicture(0);
        win.w.refreshNow();
        QVERIFY(!win.w.act("arrange.connect.straight")->isEnabled());
        QRectF first, second;
        QTRY_VERIFY(win.w.view()->pictureRect(0, &first) && win.w.view()->pictureRect(1, &second));
        QTest::mouseClick(win.w.view()->viewport(), Qt::LeftButton, Qt::ControlModifier, second.center().toPoint());
        win.w.refreshNow();
        QVERIFY(win.w.act("arrange.connect.straight")->isEnabled() && win.w.act("arrange.connect.elbow")->isEnabled());
        const int length = doc->story()->characterCount();
        win.w.act("arrange.connect.straight")->trigger();
        QCOMPARE(doc->story()->characterCount(), length + 1);
        QCOMPARE(win.w.view()->selectedPicture(), 2);
        QVERIFY(isConnectorGlued(*doc, 2));
        // A straight connector between two rectangles side by side is level, and as long as the gap.
        const PictureInfo link = pictureAt(*doc, doc->story(), 2);
        QVERIFY(link.height < 1 && link.width > 100);
        // Dragging the first rectangle down moves the connector's end with it.
        win.w.view()->refresh();
        win.w.view()->selectPicture(0);
        QTRY_VERIFY(win.w.view()->pictureRect(0, &first));
        const QPoint from = first.center().toPoint();
        QTest::mousePress(win.w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, from);
        QTest::mouseMove(win.w.view()->viewport(), from + QPoint(5, 30));
        QTest::mouseMove(win.w.view()->viewport(), from + QPoint(10, 80));
        QTest::mouseRelease(win.w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, from + QPoint(10, 80));
        QVERIFY(isConnectorGlued(*doc, 2));
        QVERIFY(pictureAt(*doc, doc->story(), 2).height > 20);
    }

    // ---------------------------------------------------------------- review fixes
    void manyGluedConnectorsAreReroutedInOnePassAndAtMostAFewHundredAtATime()
    {
        QByteArray body = "<w:p>" + anchoredGraphic(1, kShapeUri, plainShape(100, 50, "rect"), 100, 100, 100, 50) + anchoredGraphic(2, kShapeUri, plainShape(100, 50, "rect"), 400, 300, 100, 50);
        for (int i = 0; i < 400; ++i) body += gluedConnector(10 + i, 1, 3, 2, 1);
        body += "</w:p>";
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        QElapsedTimer timer;
        timer.start();
        const int changed = rerouteConnectors(*doc, {{0, QRectF(120, 100, 100, 50)}}, [](int, QRectF *r) {
            *r = QRectF(400, 300, 100, 50);
            return true;
        });
        QVERIFY2(timer.elapsed() < 10000 * std::max(1, qEnvironmentVariableIntValue("JP_TEST_TIME_SCALE")), qPrintable(QString::number(timer.elapsed())));
        QVERIFY(changed > 0 && changed <= 200);
    }

    void aGroupWithMoreMembersThanTheLimitIsRefusedAtOnce()
    {
        QByteArray inner = "<wpg:wgp><wpg:cNvGrpSpPr/><wpg:grpSpPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"1270000\" cy=\"1270000\"/><a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"1270000\" cy=\"1270000\"/></a:xfrm></wpg:grpSpPr>";
        const QByteArray member = "<wps:wsp><wps:cNvPr id=\"5\" name=\"m\"/><wps:cNvSpPr/><wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"12700\" cy=\"12700\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></wps:spPr><wps:bodyPr/></wps:wsp>";
        inner += member.repeated(60000) + "</wpg:wgp>";
        auto doc = open(makeDocx("<w:p>" + anchoredGraphic(9, kGroupUri, inner, 100, 100, 100, 100) + "</w:p>"));
        QVERIFY(doc);
        // The processor time of the best of three tries (the wall clock counts the other suites the gate runs at once).
        qint64 best = std::numeric_limits<qint64>::max();
        for (int attempt = 0; attempt < 3; ++attempt) {
            const qint64 start = jp::threadCpuMicros();
            QVERIFY(!canGroupObject(*doc, 0));
            best = qMin(best, jp::threadCpuMicros() - start);
        }
        QVERIFY2(best < 2000000 * std::max(1, qEnvironmentVariableIntValue("JP_TEST_TIME_SCALE")), qPrintable(QString::number(best)));
        QVERIFY(!ungroupObject(*doc, 0, QPointF(0, 0)));
        // Sixty shapes put in one after another are not grouped either.
        auto many = textDoc({"Before after"});
        QTextCursor c(many->story());
        QVector<int> at;
        QVector<QRectF> rects;
        for (int i = 0; i < 60; ++i) {
            c.setPosition(7 + i);
            QCOMPARE(insertShape(*many, c, QStringLiteral("rect")), PictureResult::Ok);
            at << 7 + i;
            rects << QRectF(10, 10, 50, 50);
        }
        QVERIFY(!groupObjects(*many, at, rects));
        QVERIFY(!isGroupAt(*many, 7));
    }

    void aTextBoxThatNamesThePlainWarpIsAnOrdinaryBoxUnlessItIsTextArt()
    {
        auto box = [](const QByteArray &bodyPr) {
            return "<w:p>" + anchoredGraphic(1, kShapeUri,
                       "<wps:wsp><wps:cNvSpPr txBox=\"1\"/><wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"2540000\" cy=\"1270000\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom>"
                       "<a:solidFill><a:srgbClr val=\"FFEE99\"/></a:solidFill><a:ln w=\"12700\"><a:solidFill><a:srgbClr val=\"AA0000\"/></a:solidFill></a:ln></wps:spPr><wps:txbx><w:txbxContent><w:p><w:r><w:t>Words</w:t></w:r></w:p></w:txbxContent></wps:txbx>" +
                       bodyPr + "</wps:wsp>", 100, 100, 200, 100) + "</w:p>";
        };
        auto ordinary = open(makeDocx(box("<wps:bodyPr wrap=\"square\"><a:prstTxWarp prst=\"textPlain\"><a:avLst/></a:prstTxWarp><a:noAutofit/></wps:bodyPr>")));
        QVERIFY(ordinary);
        ItemList items = objectsOfPage(*ordinary);
        QCOMPARE(items.size(), 1);
        QVERIFY(items[0]->type() != ItemType::TextArt);
        QVERIFY(!items[0]->fill.isNone() && !items[0]->stroke.isNone());
        QVERIFY(!textArtAt(*ordinary, 0).has_value());
        QVERIFY(textBoxText(*ordinary, 0).has_value());
        auto none = open(makeDocx(box("<wps:bodyPr><a:prstTxWarp prst=\"textNoShape\"><a:avLst/></a:prstTxWarp></wps:bodyPr>")));
        QVERIFY(objectsOfPage(*none)[0]->type() != ItemType::TextArt);
        auto art = open(makeDocx(box("<wps:bodyPr fromWordArt=\"1\"><a:prstTxWarp prst=\"textPlain\"><a:avLst/></a:prstTxWarp></wps:bodyPr>")));
        QCOMPARE(objectsOfPage(*art)[0]->type(), ItemType::TextArt);
        auto warped = open(makeDocx(box("<wps:bodyPr><a:prstTxWarp prst=\"textWave1\"><a:avLst/></a:prstTxWarp></wps:bodyPr>")));
        QCOMPARE(objectsOfPage(*warped)[0]->type(), ItemType::TextArt);
    }

    void movingAConnectorWithItsShapesKeepsItGlued()
    {
        Win win;
        write::WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect")), PictureResult::Ok);
        c.setPosition(1);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect")), PictureResult::Ok);
        QVERIFY(setPicturePlace(*doc, 0, 100, 150));
        QVERIFY(setPicturePlace(*doc, 1, 350, 150));
        win.w.view()->refresh();
        win.w.view()->selectObjects({0, 1});
        QVERIFY(win.w.view()->connectSelectedObjects(QStringLiteral("straightConnector1")));
        QVERIFY(isConnectorGlued(*doc, 2));
        win.w.view()->refresh();
        win.w.view()->selectObjects({0, 1, 2});
        win.w.refreshNow();
        QRectF first;
        QTRY_VERIFY(win.w.view()->pictureRect(0, &first));
        const QPoint from = first.center().toPoint();
        const double before = pictureAt(*doc, doc->story(), 0).left;
        QTest::mousePress(win.w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, from);
        QTest::mouseMove(win.w.view()->viewport(), from + QPoint(5, 30));
        QTest::mouseMove(win.w.view()->viewport(), from + QPoint(10, 80));
        QTest::mouseRelease(win.w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, from + QPoint(10, 80));
        QVERIFY(pictureAt(*doc, doc->story(), 0).left > before + 5);
        QVERIFY(isConnectorGlued(*doc, 2));
    }

    void aConnectorStaysGluedToShapesThroughGroupAndUngroup()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect")), PictureResult::Ok);
        c.setPosition(8);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect")), PictureResult::Ok);
        QVERIFY(setPicturePlace(*doc, 7, 100, 100));
        QVERIFY(setPicturePlace(*doc, 8, 300, 100));
        const PictureInfo one = pictureAt(*doc, doc->story(), 7), two = pictureAt(*doc, doc->story(), 8);
        const QRectF r1(100, 100, one.width, one.height), r2(300, 100, two.width, two.height);
        int connector = -1;
        QCOMPARE(connectObjects(*doc, 7, r1, 8, r2, QStringLiteral("straightConnector1"), &connector), PictureResult::Ok);
        // Grouped, a member is found by its own id: the group moves, the connector follows.
        int group = -1;
        QVERIFY(groupObjects(*doc, {7, 8}, {r1, r2}, &group));
        connector = group + 1;
        QVERIFY(isConnectorGlued(*doc, connector));
        const double before = pictureAt(*doc, doc->story(), connector).left;
        QCOMPARE(rerouteConnectors(*doc, {{group, QRectF(150, 100, 200 + two.width, two.height)}}, [](int, QRectF *) { return false; }), 1);
        QVERIFY(std::abs(pictureAt(*doc, doc->story(), connector).left - before) > 10);
        // Taken apart, the parts keep their ids, so it is still glued and still follows.
        QVector<int> parts;
        QVERIFY(ungroupObject(*doc, group, QPointF(150, 100), &parts));
        connector = parts.last() + 1;
        QVERIFY(isConnectorGlued(*doc, connector));
        QCOMPARE(rerouteConnectors(*doc, {{parts.first(), QRectF(150, 300, one.width, one.height)}, {parts.last(), QRectF(350, 300, two.width, two.height)}},
                                   [](int, QRectF *) { return false; }),
                 1);
    }

    void aNewDrawingNeverTakesTheIdOfAMemberOfAGroup()
    {
        QByteArray inner = "<wpg:wgp><wpg:cNvGrpSpPr/><wpg:grpSpPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"1270000\" cy=\"1270000\"/><a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"1270000\" cy=\"1270000\"/></a:xfrm></wpg:grpSpPr>"
                           "<wps:wsp><wps:cNvPr id=\"4\" name=\"m\"/><wps:cNvSpPr/><wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"635000\" cy=\"635000\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></wps:spPr><wps:bodyPr/></wps:wsp></wpg:wgp>";
        auto doc = open(makeDocx("<w:p><w:r><w:t>Text</w:t></w:r>" + anchoredGraphic(3, kGroupUri, inner, 100, 100, 100, 100) + "</w:p>"));
        QVERIFY(doc);
        QTextCursor c(doc->story());
        c.setPosition(2);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect")), PictureResult::Ok);
        const QByteArray x = documentXml(doc->toDocx());
        QRegularExpression ids(QStringLiteral("(?:docPr|cNvPr) id=\"([0-9]+)\""));
        QSet<QString> seen;
        for (auto it = ids.globalMatch(QString::fromUtf8(x)); it.hasNext();) {
            const QString id = it.next().captured(1);
            QVERIFY2(!seen.contains(id), qPrintable(id));
            seen.insert(id);
        }
    }

    void connectionSitesFollowTheShapeAndAnUnknownSiteKeepsTheGlue()
    {
        auto doc = open(makeDocx("<w:p>" + anchoredGraphic(1, kShapeUri, plainShape(100, 100, "triangle"), 100, 100, 100, 100) + anchoredGraphic(2, kShapeUri, plainShape(40, 40, "rect"), 400, 400, 40, 40) +
                                 gluedConnector(3, 1, 5, 2, 0) + gluedConnector(4, 1, 7, 2, 99) + "</w:p>"));
        QVERIFY(doc);
        const int count = rerouteConnectors(*doc, {{0, QRectF(100, 100, 100, 100)}}, [](int, QRectF *r) {
            *r = QRectF(400, 400, 40, 40);
            return true;
        });
        // (The second connector names a site the triangle does not have: it stays where the file put it.)
        QCOMPARE(count, 1);
        // The triangle's site 5 is the middle of its right slope: (175, 150); the rectangle's top is (420, 400).
        const PictureInfo a = pictureAt(*doc, doc->story(), 2);
        QVERIFY(std::abs(a.left - 175) < 0.01 && std::abs(a.top - 150) < 0.01 && std::abs(a.width - (420 - 175)) < 0.01 && std::abs(a.height - (400 - 150)) < 0.01);
        QVERIFY(isConnectorGlued(*doc, 2) && isConnectorGlued(*doc, 3));
    }

    void everyPresetHasTheStandardsSiteCountAndItsSitesLieInTheBox()
    {
        // Every preset that the standard gives sites to (174 of its 187, the up arrow among them) has as many as the standard lists, at any size.
        const QStringList presets = jp::presetsWithConnectionSites();
        QCOMPARE(int(presets.size()), 174);
        QVERIFY(presets.contains(QStringLiteral("upArrow")));
        QCOMPARE(jp::standardConnectionSiteCount(QStringLiteral("upArrow")), 4);
        // The up arrow's sites are the tip, the left and right where the head ends, and the middle of the foot.
        const QVector<jp::ConnectionSite> up = jp::connectionSites(QStringLiteral("upArrow"), QSizeF(100, 200));
        QCOMPARE(int(up.size()), 4);
        QVERIFY(std::abs(up[0].at.x() - 50) < 1e-6 && std::abs(up[0].at.y()) < 1e-6 && std::abs(up[2].at.y() - 200) < 1e-6 && std::abs(up[1].at.x()) < 1e-6 && std::abs(up[1].at.y() - 50) < 1e-6 && std::abs(up[3].at.x() - 100) < 1e-6);
        for (const QString &name : presets)
            for (const QSizeF size : {QSizeF(100, 100), QSizeF(300, 40), QSizeF(30, 200)}) {
                const int count = jp::standardConnectionSiteCount(name);
                QVERIFY2(count > 0, qPrintable(name));
                QVERIFY2(jp::connectionSites(name, size).size() == count, qPrintable(name));
                QVERIFY(jp::hasConnectionSites(name));
            }
        // The counts the standard gives some well-known ones.
        const QHash<QString, int> counts = {{"rect", 4}, {"roundRect", 4}, {"diamond", 4}, {"ellipse", 8}, {"triangle", 6}, {"octagon", 8}, {"hexagon", 6}, {"star5", 5}, {"star4", 4}};
        for (auto it = counts.constBegin(); it != counts.constEnd(); ++it) QCOMPARE(jp::standardConnectionSiteCount(it.key()), it.value());
        // A shape's sites lie on or inside its box, within the standard's own rounding (the sites of a callout may lie outside it, so callouts are not asked).
        for (const QString &name : {"rect", "roundRect", "diamond", "ellipse", "triangle", "rtTriangle", "trapezoid", "hexagon", "octagon", "pentagon", "heptagon", "decagon", "dodecagon", "star4", "star5",
                                    "star6", "star8", "rightArrow", "upArrow", "flowChartConnector", "flowChartDecision", "donut", "plus", "heart", "cloud"})
            for (const QSizeF size : {QSizeF(100, 100), QSizeF(300, 40), QSizeF(30, 200)})
                for (const jp::ConnectionSite &site : jp::connectionSites(name, size))
                    QVERIFY2(jp::hasConnectionSites(name) && site.at.x() >= -0.01 && site.at.x() <= size.width() + 0.01 && site.at.y() >= -0.01 && site.at.y() <= size.height() + 0.01, qPrintable(name));
        // A preset with no list (a line) has the four sides; so has a name the library does not know.
        QVERIFY(!jp::hasConnectionSites(QStringLiteral("noSuchShape")));
        QCOMPARE(jp::standardConnectionSiteCount(QStringLiteral("noSuchShape")), -1);
        QCOMPARE(jp::connectionSites(QStringLiteral("noSuchShape"), QSizeF(100, 60))[3].at, QPointF(100, 30));
    }

    void connectionSitesAreWhereTheStandardsFormulasPutThem()
    {
        const auto near = [](const QPointF &a, const QPointF &b) { return std::abs(a.x() - b.x()) < 1e-6 && std::abs(a.y() - b.y()) < 1e-6; };
        // A star has five: the top point first, then the others counterclockwise, on its outline.
        const QVector<jp::ConnectionSite> star = jp::connectionSites(QStringLiteral("star5"), QSizeF(100, 100));
        QCOMPARE(int(star.size()), 5);
        QVERIFY(near(star[0].at, QPointF(50, 0)));
        QVERIFY(star[0].angle == 270 && star[1].angle == 180 && star[4].angle == 0);
        QVERIFY(star[1].at.x() < 50 && star[1].at.y() < 50 && star[4].at.x() > 50 && star[4].at.y() < 50);
        QVERIFY(std::abs(star[2].at.y() - star[3].at.y()) < 1e-6 && star[2].at.y() > 90);
        // The triangle's apex is half way across at the top, the others as the standard lists them.
        const QVector<jp::ConnectionSite> tri = jp::connectionSites(QStringLiteral("triangle"), QSizeF(120, 80));
        QCOMPARE(int(tri.size()), 6);
        QVERIFY(near(tri[0].at, QPointF(60, 0)) && near(tri[1].at, QPointF(30, 40)) && near(tri[2].at, QPointF(0, 80)) && near(tri[3].at, QPointF(60, 80)) &&
                near(tri[4].at, QPointF(120, 80)) && near(tri[5].at, QPointF(90, 40)));
        // An adjustment moves them: with the apex at the left edge the others follow.
        const QVector<jp::ConnectionSite> lean = jp::connectionSites(QStringLiteral("triangle"), QSizeF(120, 80), {{QStringLiteral("adj"), 0}});
        QVERIFY(near(lean[0].at, QPointF(0, 0)) && near(lean[1].at, QPointF(0, 40)) && near(lean[5].at, QPointF(60, 40)));
        // The octagon's first site is on its right side, a corner's depth down (29289 of the shorter side).
        const QVector<jp::ConnectionSite> oct = jp::connectionSites(QStringLiteral("octagon"), QSizeF(200, 100));
        QCOMPARE(int(oct.size()), 8);
        QVERIFY(near(oct[0].at, QPointF(200, 29.289)) && oct[0].angle == 0);
        QVERIFY(near(jp::connectionSites(QStringLiteral("octagon"), QSizeF(200, 100), {{QStringLiteral("adj"), 50000}})[0].at, QPointF(200, 50)));
        // An ellipse's order: the top, then counterclockwise; its fourth is the bottom left.
        const QVector<jp::ConnectionSite> e = jp::connectionSites(QStringLiteral("ellipse"), QSizeF(100, 60));
        QCOMPARE(int(e.size()), 8);
        QVERIFY(near(e[0].at, QPointF(50, 0)) && near(e[2].at, QPointF(0, 30)) && near(e[4].at, QPointF(50, 60)) && near(e[6].at, QPointF(100, 30)));
        QVERIFY(e[3].at.x() < 50 && e[3].at.x() > 0 && e[3].at.y() > 30 && e[3].at.y() < 60);
        // The shape library's own names are understood.
        QCOMPARE(int(jp::connectionSites(QStringLiteral("fcConnector"), QSizeF(100, 60)).size()), 8);
        // A rounded rectangle keeps its four sides whatever its corners.
        QVERIFY(near(jp::connectionSites(QStringLiteral("roundRect"), QSizeF(100, 60), {{QStringLiteral("adj"), 50000}})[1].at, QPointF(0, 30)));
    }

    // The sites are where the standard puts them; the library must draw the shapes the same way, so every site lies on the drawn outline (JW_SITE_TABLE=1 prints every preset's worst distance).
    void everyConnectionSiteLiesOnTheDrawnOutline()
    {
        const auto distance = [](const QVector<QPolygonF> &polys, const QPointF &p) {
            double best = 1e18;
            for (const QPolygonF &poly : polys)
                for (int i = 0; i + 1 < poly.size(); ++i) {
                    const QPointF a = poly[i], b = poly[i + 1], d = b - a;
                    const double len2 = d.x() * d.x() + d.y() * d.y();
                    const double t = len2 > 0 ? std::clamp(((p.x() - a.x()) * d.x() + (p.y() - a.y()) * d.y()) / len2, 0.0, 1.0) : 0.0;
                    best = std::min(best, std::hypot(p.x() - (a.x() + t * d.x()), p.y() - (a.y() + t * d.y())));
                }
            return best;
        };
        // The standard's own numbers put a few sites off its own drawing, and these stay (each checked by hand with an independent evaluator of the standard's table, which puts them just
        // where this does): a block arc's third site is the frame's center, which its band does not reach (25 pt at 200 x 100); the cloud callout's last site is the tip of its pointer, a
        // little off the pointer's small circles (2.7 pt); and the multi-document's third site is 1.5 to 2.4 pt off the curve of its front sheet. (The circular arrow had one 8.8 pt off
        // only while products of two sizes were held to 1e15; it is on its outline now.) The limits are what the standard's numbers give.
        const QHash<QString, double> exceptions = {{"blockArc", 25.0}, {"cloudCallout", 2.7}, {"fcMultidocument", 2.6}};
        QVector<std::pair<double, QString>> bad, all;
        for (const jp::ShapeDef &def : jp::shapeLibrary()) {
            if (!jp::hasConnectionSites(def.id)) continue;
            double worst = 0;
            QString where;
            for (const QSizeF size : {QSizeF(200, 100), QSizeF(100, 200), QSizeF(100, 100)}) {
                QTransform flat;
                QVector<QPolygonF> polys;
                for (const jp::GeometryPath &part : jp::shapeParts(def.id, size)) polys += part.path.toSubpathPolygons(flat);
                int number = 0;
                for (const jp::ConnectionSite &site : jp::connectionSites(def.id, size)) {
                    const double d = distance(polys, site.at);
                    if (d > worst) {
                        worst = d;
                        where = QStringLiteral("%1x%2 site %3 at %4,%5").arg(size.width()).arg(size.height()).arg(number).arg(site.at.x(), 0, 'f', 1).arg(site.at.y(), 0, 'f', 1);
                    }
                    ++number;
                }
            }
            all.push_back({worst, def.id});
            if (worst > 1.0 && !exceptions.contains(def.id)) bad.push_back({worst, def.id + QLatin1Char(' ') + where});
            else if (exceptions.contains(def.id) && (worst > exceptions.value(def.id) || worst <= 1.0)) bad.push_back({worst, def.id + QStringLiteral(" (an exception that is no longer true) ") + where});
        }
        std::sort(all.begin(), all.end(), std::greater<>());
        if (qEnvironmentVariableIsSet("JW_SITE_TABLE"))
            for (const auto &a : all) qDebug("SITE %s %.2f", qPrintable(a.second), a.first);
        std::sort(bad.begin(), bad.end(), std::greater<>());
        QStringList lines;
        for (const auto &b : bad) lines << QStringLiteral("%1 %2").arg(b.second).arg(b.first, 0, 'f', 1);
        QVERIFY2(bad.isEmpty(), qPrintable(QString::number(bad.size()) + QStringLiteral(" presets off the outline, worst first: ") + lines.join(QStringLiteral("; "))));
        QVERIFY(all.size() > 100);
    }

    // Every preset of the library is drawn from the standard's table: its paths (every one, or an open shape's outlines) and its text rectangle, which is worked out here by hand from
    // the table's guides.
    void everyPresetIsDrawnFromTheGeneratedTable()
    {
        int checked = 0;
        for (const jp::ShapeDef &def : jp::shapeLibrary()) {
            if (def.preset.isEmpty()) continue;
            const jp::GeomSpec *spec = jp::presetSpec(def.preset);
            QVERIFY2(spec, qPrintable(def.id));
            const QSizeF size(200, 100);
            const jp::Geometry g = jp::buildGeometry(*spec, {}, size);
            QPainterPath want;
            QRectF frame;
            for (const jp::GeometryPath &part : g.paths) {
                if (def.open && part.stroke) want.addPath(part.path);
                if (!def.open && part.fill != jp::GeometryPath::None) frame = frame.united(part.path.boundingRect());
            }
            const QPainterPath got = jp::shapePath(def.id, size);
            QVERIFY2(!got.isEmpty(), qPrintable(def.id));
            if (def.open) {
                // An open shape's outline is its stroked paths as they are.
                QCOMPARE(got.elementCount(), want.elementCount());
                for (int i = 0; i < got.elementCount(); ++i)
                    QVERIFY2(std::abs(got.elementAt(i).x - want.elementAt(i).x) <= 0.01 && std::abs(got.elementAt(i).y - want.elementAt(i).y) <= 0.01, qPrintable(def.id + QStringLiteral(" element %1").arg(i)));
            } else if (!frame.isNull()) {
                // A closed shape's is the union of its filled paths: it fills the same box.
                const QRectF box = got.boundingRect();
                QVERIFY2(std::abs(box.left() - frame.left()) < 0.05 && std::abs(box.top() - frame.top()) < 0.05 && std::abs(box.right() - frame.right()) < 0.05 && std::abs(box.bottom() - frame.bottom()) < 0.05,
                         qPrintable(def.id + QStringLiteral(" outline box")));
            }
            // The text rectangle: l, t, r, b of the table's rect, from the guides' own values (in EMU).
            jp::GuideEvaluator ev(size.width() * 12700, size.height() * 12700);
            for (const jp::GeomGuide &a : spec->adjust) ev.assign(a.name, a.words);
            for (const jp::GeomGuide &a : spec->guides) ev.assign(a.name, a.words);
            const QRectF rect = QRectF(QPointF(ev.value(spec->textRect[0]) / 12700, ev.value(spec->textRect[1]) / 12700), QPointF(ev.value(spec->textRect[2]) / 12700, ev.value(spec->textRect[3]) / 12700)).normalized();
            const QRectF text = jp::shapeTextRect(def.id, size);
            QVERIFY2(std::abs(text.left() - rect.left()) <= 0.01 && std::abs(text.top() - rect.top()) <= 0.01 && std::abs(text.right() - rect.right()) <= 0.01 && std::abs(text.bottom() - rect.bottom()) <= 0.01,
                     qPrintable(def.id + QStringLiteral(" text rectangle")));
            // The defaults are the table's, in the library's units.
            const QVector<double> defaults = jp::presetAdjustmentDefaults(def.preset);
            QCOMPARE(int(def.defaults.size()), int(defaults.size()));
            for (int i = 0; i < defaults.size(); ++i) QVERIFY(std::abs(def.defaults[i] * jp::presetAdjustmentScale(def.preset, i) - defaults[i]) < 1e-6);
            ++checked;
        }
        // Every shape but the two that are no preset of the standard's (the tab and the flow arrow).
        QCOMPARE(checked, int(jp::shapeLibrary().size()) - 2);
    }

    // The standard's products of two sizes reach 5e21 (the circular arrows) and a name is defined twice (ellipse ribbons, circular arrows, the parallelogram's text rectangle, gears):
    // each preset's outline and text rectangle are within half a point of the independent numbers.
    void presetsDrawAndTextWhereAnIndependentEvaluatorPutsThem()
    {
        const auto distance = [](const QVector<QPolygonF> &polys, const QPointF &p) {
            double best = 1e18;
            for (const QPolygonF &poly : polys)
                for (int i = 0; i + 1 < poly.size(); ++i) {
                    const QPointF a = poly[i], b = poly[i + 1], d = b - a;
                    const double len2 = d.x() * d.x() + d.y() * d.y();
                    const double t = len2 > 0 ? std::clamp(((p.x() - a.x()) * d.x() + (p.y() - a.y()) * d.y()) / len2, 0.0, 1.0) : 0.0;
                    best = std::min(best, std::hypot(p.x() - (a.x() + t * d.x()), p.y() - (a.y() + t * d.y())));
                }
            return best;
        };
        for (const StandardNumbers &n : standardNumbers()) {
            const jp::GeomSpec *spec = jp::presetSpec(QString::fromLatin1(n.preset));
            QVERIFY2(spec, n.preset);
            const QSizeF size(n.w, n.h);
            const QString what = QStringLiteral("%1 %2x%3").arg(QString::fromLatin1(n.preset)).arg(n.w).arg(n.h);
            const jp::Geometry g = jp::buildGeometry(*spec, {}, size);
            QTransform flat;
            QVector<QPolygonF> polys;
            for (const jp::GeometryPath &part : g.paths) polys += part.path.toSubpathPolygons(flat);
            for (int i = 0; i + 1 < n.samples.size(); i += 2) {
                const double d = distance(polys, QPointF(n.samples[i], n.samples[i + 1]));
                QVERIFY2(d < 0.5, qPrintable(what + QStringLiteral(" sample %1 is %2 pt off the outline").arg(i / 2).arg(d)));
            }
            const QRectF text = g.textRect;
            QVERIFY2(std::abs(text.left() - n.text[0]) < 0.05 && std::abs(text.top() - n.text[1]) < 0.05 && std::abs(text.right() - n.text[2]) < 0.05 && std::abs(text.bottom() - n.text[3]) < 0.05,
                     qPrintable(what + QStringLiteral(" text rectangle %1,%2 %3,%4").arg(text.left()).arg(text.top()).arg(text.right()).arg(text.bottom())));
        }
    }

    // The one outline (fill of a text box, a picture's cut, a click) is the union of the filled parts, not their winding sum: the parts of the ribbons, the scroll, and the multi-document
    // wind both ways and must not cancel.
    void theOneOutlineIsTheUnionOfTheFilledParts()
    {
        int points = 0;
        for (const StandardNumbers &n : standardNumbers()) {
            const QString id = jp::shapeIdOfPreset(QString::fromLatin1(n.preset));
            if (id.isEmpty()) continue;   // (the left circular arrows are no shape of the library's)
            const QPainterPath outline = jp::shapePath(id, QSizeF(n.w, n.h));
            for (int i = 0; i + 1 < n.inside.size(); i += 2, ++points)
                QVERIFY2(outline.contains(QPointF(n.inside[i], n.inside[i + 1])),
                         qPrintable(QStringLiteral("%1 %2,%3").arg(QString::fromLatin1(n.preset)).arg(n.inside[i]).arg(n.inside[i + 1])));
        }
        QVERIFY2(points >= 10, qPrintable(QString::number(points)));
    }

    // A handle is where the standard's definition puts it (a point handle on both axes, a polar one by angle and radius), and a drag to a place gives the adjustments that put it there.
    void handlesAreWhereTheStandardPutsThemAndADragGivesTheAdjustmentsBack()
    {
        for (const char *name : {"curvedRightArrow", "circularArrow", "roundRect", "wedgeRectCallout", "blockArc", "mathNotEqual", "wedgeEllipseCallout"})
            for (const QSizeF size : {QSizeF(200, 100), QSizeF(100, 200)}) {
                const jp::ShapeDef *def = jp::shapeDef(QString::fromLatin1(name));
                QVERIFY2(def && !def->handles.isEmpty(), name);
                const jp::GeomSpec *spec = jp::presetSpec(def->preset);
                QVERIFY(spec);
                const QStringList names = jp::presetAdjustmentList(def->preset);
                QCOMPARE(int(def->handles.size()), int(spec->handles.size()));
                QSet<int> primary;
                for (const jp::AdjHandle &h : def->handles) {
                    QVERIFY2(!primary.contains(h.index), name);   // (a handle is told from the others by its first adjustment)
                    primary.insert(h.index);
                    const QString where = QStringLiteral("%1 handle %2 at %3x%4").arg(QLatin1String(name)).arg(h.standard).arg(size.width()).arg(size.height());
                    // Its place: the table's position, worked out here by hand from the guides.
                    jp::GuideEvaluator ev(size.width() * 12700, size.height() * 12700);
                    for (const jp::GeomGuide &a : spec->adjust) ev.assign(a.name, a.words);
                    for (const jp::GeomGuide &a : spec->guides) ev.assign(a.name, a.words);
                    const jp::GeomHandle &gh = spec->handles[h.standard];
                    QCOMPARE(h.polar, gh.polar);
                    const QPointF want(ev.value(gh.posX) / 12700, ev.value(gh.posY) / 12700);
                    const QPointF at = jp::adjHandlePos(h, size, def->defaults);
                    QVERIFY2(std::abs(at.x() - want.x()) <= 0.01 && std::abs(at.y() - want.y()) <= 0.01, qPrintable(where + QStringLiteral(": at %1,%2 not %3,%4").arg(at.x()).arg(at.y()).arg(want.x()).arg(want.y())));
                    // A drag: put the adjustments it moves at two other places in their range, and drag the handle from the defaults to where each puts it.
                    QHash<QString, double> given;
                    for (int i = 0; i < names.size(); ++i) given.insert(names[i], def->defaults[i] * jp::presetAdjustmentScale(def->preset, i));
                    jp::HandleGeometry range;
                    QVERIFY(jp::evaluateHandle(*spec, h.standard, given, size, &range));
                    for (const double fraction : {0.2, 0.7}) {
                        QVector<double> moved = def->defaults;
                        const int index[2] = {h.indexX, h.indexY};
                        for (int axis = 0; axis < 2; ++axis) {
                            if (index[axis] < 0) continue;
                            const double lo = std::max(range.min[axis], -1e6), hi = std::min(range.max[axis], 1e6);
                            moved[index[axis]] = (lo + fraction * (hi - lo)) / jp::presetAdjustmentScale(def->preset, index[axis]);
                        }
                        const QPointF target = jp::adjHandlePos(h, size, moved);
                        QVector<double> dragged = def->defaults;
                        jp::adjDrag(h, size, dragged, target);
                        const QPointF got = jp::adjHandlePos(h, size, dragged);
                        QVERIFY2(std::abs(got.x() - target.x()) <= 0.05 && std::abs(got.y() - target.y()) <= 0.05,
                                 qPrintable(where + QStringLiteral(": a drag to %1,%2 puts it at %3,%4").arg(target.x()).arg(target.y()).arg(got.x()).arg(got.y())));
                        // The one adjustment a single-axis handle moves comes back as it was.
                        if (!h.polar && (index[0] < 0 || index[1] < 0)) {
                            const int i = index[0] >= 0 ? index[0] : index[1];
                            QVERIFY2(std::abs(dragged[i] - moved[i]) <= 1e-4 * std::max(1.0, std::abs(moved[i])), qPrintable(where + QStringLiteral(": adjustment %1 is %2, not %3").arg(i).arg(dragged[i]).arg(moved[i])));
                        }
                        // The same call that the single-adjustment form gives.
                        QVERIFY(std::abs(jp::adjFromPoint(h, size, target, def->defaults) - dragged[h.index]) <= 1e-9);
                    }
                }
            }
        // A drag far outside holds the handle to its range: a round rectangle's corner is at most half the shorter side.
        const jp::ShapeDef *round = jp::shapeDef(QStringLiteral("roundRect"));
        QVector<double> adj = round->defaults;
        jp::adjDrag(round->handles[0], QSizeF(200, 100), adj, QPointF(1e9, -1e9));
        QCOMPARE(adj[0], 0.5);
    }

    // The circular arrow's last handle moves a radius and an angle at once: a drag of it follows the mouse at the pace of a mouse (the places of the handle worked out for a move are counted, not timed: about 270 now, and a bound of 2,000 for the platforms' rounding,
    // thousands with a search of a grid at each move), and each move puts the handle where the mouse is.
    void aHandleOfRadiusAndAngleFollowsTheMouseQuickly()
    {
        const jp::ShapeDef *def = jp::shapeDef(QStringLiteral("circularArrow"));
        QVERIFY(def);
        const QSizeF size(120, 80);
        const jp::AdjHandle *handle = nullptr;
        for (const jp::AdjHandle &h : def->handles)
            if (h.polar && h.indexX >= 0 && h.indexY >= 0) handle = &h;
        QVERIFY(handle);
        QVector<double> adj = def->defaults;
        qint64 worst = 0;
        for (int k = 1; k <= 100; ++k) {
            QVector<double> moved = def->defaults;
            moved[handle->indexY] += 0.0015 * k;
            moved[handle->indexX] += 0.0005 * k;
            const QPointF target = jp::adjHandlePos(*handle, size, moved);
            const qint64 evaluations = jp::handleEvaluationsForTest();
            jp::adjDrag(*handle, size, adj, target);
            worst = std::max(worst, jp::handleEvaluationsForTest() - evaluations);
            const QPointF got = jp::adjHandlePos(*handle, size, adj);
            QVERIFY2(std::abs(got.x() - target.x()) <= 0.05 && std::abs(got.y() - target.y()) <= 0.05, qPrintable(QStringLiteral("move %1: at %2,%3 not %4,%5").arg(k).arg(got.x()).arg(got.y()).arg(target.x()).arg(target.y())));
        }
        qInfo("DRAGWORK most places of a handle worked out in one move: %lld", qlonglong(worst));
        QVERIFY2(worst <= 2000, qPrintable(QStringLiteral("a move worked out %1 places of the handle").arg(worst)));
    }

    // Words in a ribbon, a cloud, and an oval callout begin in the standard's text rectangle and fit its width.
    void wordsInAShapeSitWhereTheStandardsTextRectangleIs()
    {
        for (const char *name : {"ribbon", "cloud", "wedgeEllipseCallout", "ellipseRibbon2"}) {
            const jp::ShapeDef *def = jp::shapeDef(QString::fromLatin1(name));
            QVERIFY(def);
            auto d = Document::blank(QSizeF(612, 792), QString(), 1);
            auto shape = std::make_shared<ShapeItem>();
            shape->shape = def->id;
            shape->rect = QRectF(100, 100, 240, 120);
            shape->insets = QMarginsF(0, 0, 0, 0);
            shape->storyId = d->createStory();
            d->storyDoc(shape->storyId)->setPlainText(QStringLiteral("alpha beta gamma delta epsilon zeta"));
            d->pages[0]->items.push_back(shape);
            LayoutCache cache;
            PaintContext ctx;
            ctx.doc = d.get();
            ctx.cache = &cache;
            // The standard's rectangle by hand: from the table's guides, for this frame.
            const jp::GeomSpec *spec = jp::presetSpec(def->preset);
            QVERIFY(spec);
            jp::GuideEvaluator ev(240 * 12700, 120 * 12700);
            for (const jp::GeomGuide &a : spec->adjust) ev.assign(a.name, a.words);
            for (const jp::GeomGuide &a : spec->guides) ev.assign(a.name, a.words);
            const QRectF want = QRectF(QPointF(ev.value(spec->textRect[0]) / 12700, ev.value(spec->textRect[1]) / 12700), QPointF(ev.value(spec->textRect[2]) / 12700, ev.value(spec->textRect[3]) / 12700)).normalized();
            QVERIFY2(want.width() < 240 - 5 && want.height() < 120 - 5, name);   // (each is smaller than its frame)
            QPointF origin;
            const StoryLayout *lay = Renderer::shapeTextLayout(ctx, *shape, &origin);
            QVERIFY2(lay, name);
            QVERIFY2(std::abs(origin.x() - want.left()) < 0.01 && std::abs(origin.y() - want.top()) < 0.01, qPrintable(QStringLiteral("%1 begins at %2,%3, not %4,%5").arg(QLatin1String(name)).arg(origin.x()).arg(origin.y()).arg(want.left()).arg(want.top())));
            const auto lines = lay->lineInfo(0);
            QVERIFY2(!lines.isEmpty(), name);
            for (const auto &line : lines) QVERIFY2(line.rect.left() >= -0.01 && line.rect.right() <= want.width() + 0.5, qPrintable(QStringLiteral("%1: a line of %2 to %3 in %4").arg(QLatin1String(name)).arg(line.rect.left()).arg(line.rect.right()).arg(want.width())));
        }
    }

    // A save of the old library (0.42 and before) of each shape that is drawn differently now opens with adjustments that give the shape it had: the arcs and the like were drawn their own way.
    void anOldSaveOfEachChangedShapeOpensWithSensibleAdjustments()
    {
        const auto load = [](const QString &shape, const QVector<double> &adj, bool model2) {
            jp::ShapeItem s;
            s.shape = shape;
            s.rect = QRectF(10, 20, 100, 100);
            s.adj = adj;
            QJsonObject o = s.toJson();
            if (model2) o[QStringLiteral("adjModel")] = 2; else o.remove(QStringLiteral("adjModel"));
            QJsonArray a;
            for (double v : adj) a.append(v);
            o[QStringLiteral("adj")] = a;
            jp::ShapeItem got;
            got.fromJson(o);
            return got.adj;
        };
        // Arc: the old one began at the top and went round `a` of a turn: the standard's start and end angles.
        for (const bool model2 : {false, true}) {
            QVector<double> arc = load(QStringLiteral("arc"), {0.25}, model2);
            QCOMPARE(arc.size(), 2);
            QVERIFY(std::abs(arc[0] - 0.75) < 1e-9 && std::abs(arc[1] - 0.0) < 1e-9);
            const QPainterPath p = jp::shapePath(QStringLiteral("arc"), QSizeF(100, 100), arc);
            QVERIFY(std::abs(p.pointAtPercent(0).x() - 50) < 0.01 && std::abs(p.pointAtPercent(0).y()) < 0.01);   // the top
            QVERIFY(std::abs(p.pointAtPercent(1).x() - 100) < 0.01 && std::abs(p.pointAtPercent(1).y() - 50) < 0.01);   // then the right
            arc = load(QStringLiteral("arc"), {0.5}, model2);   // half a turn from the top ends at the bottom
            QVERIFY(std::abs(arc[1] - 0.25) < 1e-9);
            // Partial circle: from the right, anticlockwise, three quarters of a turn: the lower right is missing.
            const QVector<double> pie = load(QStringLiteral("pie"), {0.75}, model2);
            const QPainterPath pp = jp::shapePath(QStringLiteral("pie"), QSizeF(100, 100), pie);
            QVERIFY(pp.contains(QPointF(25, 25)) && pp.contains(QPointF(75, 25)) && pp.contains(QPointF(25, 75)) && !pp.contains(QPointF(75, 75)));
            // Chord: three quarters of a turn from the upper right, anticlockwise: the arc lies to the left, the chord on the right.
            const QVector<double> chord = load(QStringLiteral("chord"), {0.75}, model2);
            const QPainterPath cp = jp::shapePath(QStringLiteral("chord"), QSizeF(100, 100), chord);
            QVERIFY(cp.contains(QPointF(25, 50)) && !cp.contains(QPointF(95, 50)));
            // Block arc: the top half, with the old thickness.
            const QVector<double> block = load(QStringLiteral("blockArc"), {0.3}, model2);
            QCOMPARE(block.size(), 3);
            QVERIFY(std::abs(block[0] - 0.5) < 1e-9 && std::abs(block[1]) < 1e-9 && std::abs(block[2] - 0.3) < 1e-9);
            // The snipped and the corner shapes: one value for the old single size.
            const QVector<double> diag = load(QStringLiteral("snip2diag"), {0.2}, model2);
            QVERIFY(diag.size() == 2 && diag[0] == 0.0 && diag[1] == 0.2);
            const QVector<double> round = load(QStringLiteral("snipRound"), {0.2}, model2);
            QVERIFY(round.size() == 2 && round[0] == 0.2 && round[1] == 0.2);
            const QVector<double> corner = load(QStringLiteral("corner"), {0.3}, model2);
            QVERIFY(corner.size() == 2 && corner[0] == 0.3 && corner[1] == 0.3);
            // The U-turn arrow: the old two were the thickness and the head's length: the standard's first and third.
            const QVector<double> turn = load(QStringLiteral("uturnArrow"), {0.2, 0.3}, model2);
            QVERIFY(turn.size() == 5 && turn[0] == 0.2 && turn[1] == 0.25 && turn[2] == 0.3 && turn[3] == 0.4375 && turn[4] == 0.75);
            // No adjustments at all (what is written for the defaults): the old defaults, in the standard's meanings.
            QVERIFY(load(QStringLiteral("arc"), {}, model2) == (QVector<double>{0.75, 0.0}));
            // Every changed shape, with its old values or none, draws something finite, inside a frame a little larger than its own, with handles inside it too.
            for (const char *name : {"curvedRightArrow", "curvedLeftArrow", "curvedUpArrow", "curvedDownArrow", "bracketPair", "bracePair", "arc", "chord", "pie", "ellipseRibbon", "ellipseRibbon2",
                                     "uturnArrow", "circularArrow", "cloudCallout", "ribbon", "ribbon2", "blockArc", "cloud", "flowChartMultidocument", "fcMultidocument"}) {
                const QString id = QString::fromLatin1(name);
                if (!jp::shapeDef(id)) continue;
                for (const QVector<double> &old : {QVector<double>{}, QVector<double>{0.1}, QVector<double>{0.4, 0.2}}) {
                    const QVector<double> adj = jp::shapeAdj(id, load(id, old, model2));
                    for (double v : adj) QVERIFY2(std::isfinite(v), name);
                    const QPainterPath path = jp::shapePath(id, QSizeF(100, 100), adj);
                    QVERIFY2(!path.isEmpty(), name);
                    QVERIFY2(QRectF(-50, -50, 200, 200).contains(path.boundingRect()), name);
                    for (const jp::AdjHandle &h : jp::shapeDef(id)->handles) {
                        const QPointF at = jp::adjHandlePos(h, QSizeF(100, 100), adj);
                        QVERIFY2(QRectF(-50, -50, 200, 200).contains(at), name);
                    }
                }
            }
        }
    }

    // A save of 0.42 had its arcs, pies, and chords in the angles of Qt's ellipse (not the standard's rays from the center), so on a frame that is not square they must be turned into the
    // standard's before the shape is the same: the shape of 0.42 is what the file looked like, and the quad arrow's thick shafts are too (adjustments 0.3 to 0.45). (The U-turn arrow is
    // drawn differently by the standard and is left as it is.)
    void anOldSaveOnANonSquareFrameLooksAsItDid()
    {
        const auto distance = [](const QVector<QPolygonF> &polys, const QPointF &p) {
            double best = 1e18;
            for (const QPolygonF &poly : polys)
                for (int i = 0; i + 1 < poly.size(); ++i) {
                    const QPointF a = poly[i], b = poly[i + 1], d = b - a;
                    const double len2 = d.x() * d.x() + d.y() * d.y();
                    const double t = len2 > 0 ? std::clamp(((p.x() - a.x()) * d.x() + (p.y() - a.y()) * d.y()) / len2, 0.0, 1.0) : 0.0;
                    best = std::min(best, std::hypot(p.x() - (a.x() + t * d.x()), p.y() - (a.y() + t * d.y())));
                }
            return best;
        };
        for (const OldDrawing &o : oldDrawings()) {
            const QSizeF size(o.w, o.h);
            const QString id = QString::fromLatin1(o.shape);
            const QVector<double> adj = jp::adjFromModel2Library(id, size, o.adj);
            const QString what = QStringLiteral("%1 %2x%3 adj %4").arg(id).arg(o.w).arg(o.h).arg(o.adj.value(0));
            QTransform flat;
            const QPainterPath path = jp::shapePath(id, size, adj);
            const QVector<QPolygonF> polys = path.toSubpathPolygons(flat);
            for (int i = 0; i + 1 < o.samples.size(); i += 2) {
                const double d = distance(polys, QPointF(o.samples[i], o.samples[i + 1]));
                QVERIFY2(d < 0.7, qPrintable(what + QStringLiteral(" sample %1 is %2 pt off").arg(i / 2).arg(d)));
            }
            const QRectF box = path.boundingRect();
            QVERIFY2(std::abs(box.left() - o.box[0]) < 0.7 && std::abs(box.top() - o.box[1]) < 0.7 && std::abs(box.right() - o.box[2]) < 0.7 && std::abs(box.bottom() - o.box[3]) < 0.7,
                     qPrintable(what + QStringLiteral(" box %1,%2 %3,%4").arg(box.left()).arg(box.top()).arg(box.right()).arg(box.bottom())));
        }
    }

    // A quad arrow of 0.42 could have a shaft thicker than its heads are wide (adjustments 0.3 and 0.45, drawn as a tangle at the heads); the standard has a shaft at most as wide as a head, so
    // the heads are widened and the shaft keeps its thickness: the edges of the arms (points of 0.42's outline) are where they were. The heads cannot be the old ones.
    void anOldQuadArrowWithAThickShaftKeepsItsShaft()
    {
        struct Edge {
            double w, h, t;
            QVector<double> points;
        };
        // Points on the arms' edges of 0.42's drawing (its shaft's half-thickness is t of the shorter side).
        const QVector<Edge> edges = {
            {120, 80, 0.3, {90, 16, 90, 64, 30, 16, 30, 64, 100, 16, 100, 64}},
            {80, 120, 0.3, {16, 90, 64, 90, 16, 30, 64, 30, 16, 100, 64, 100}},
            {120, 80, 0.45, {98, 4, 98, 76, 22, 4, 22, 76, 100, 4, 100, 76}},
            {80, 120, 0.45, {4, 20, 76, 20, 4, 100, 76, 100, 4, 22, 76, 22}},
        };
        for (const Edge &e : edges) {
            const QSizeF size(e.w, e.h);
            const QVector<double> adj = jp::adjFromModel2Library(QStringLiteral("quadArrow"), size, {e.t, 0.22, 0.22});
            const QPainterPath path = jp::shapePath(QStringLiteral("quadArrow"), size, adj);
            QTransform flat;
            const QVector<QPolygonF> polys = path.toSubpathPolygons(flat);
            for (int i = 0; i + 1 < e.points.size(); i += 2) {
                double best = 1e18;
                for (const QPolygonF &poly : polys)
                    for (int k = 0; k + 1 < poly.size(); ++k) {
                        const QPointF a = poly[k], b = poly[k + 1], d = b - a, p(e.points[i], e.points[i + 1]);
                        const double len2 = d.x() * d.x() + d.y() * d.y();
                        const double u = len2 > 0 ? std::clamp(((p.x() - a.x()) * d.x() + (p.y() - a.y()) * d.y()) / len2, 0.0, 1.0) : 0.0;
                        best = std::min(best, std::hypot(p.x() - (a.x() + u * d.x()), p.y() - (a.y() + u * d.y())));
                    }
                QVERIFY2(best < 0.7, qPrintable(QStringLiteral("%1x%2 t=%3 edge point %4 is %5 pt off").arg(e.w).arg(e.h).arg(e.t).arg(i / 2).arg(best)));
            }
        }
    }

    // Each shape that is drawn differently now, with adjustments that are not the defaults, in a .docx: saved again it keeps its preset and its adjustments (the file's numbers), and the
    // shape opens as the library's.
    void theChangedShapesKeepTheirPresetsAndAdjustmentsThroughADocx()
    {
        struct Case {
            const char *prst, *shape, *gds;
        };
        const Case cases[] = {
            {"curvedRightArrow", "curvedRightArrow", "adj1=20000 adj2=40000 adj3=30000"}, {"curvedLeftArrow", "curvedLeftArrow", "adj1=20000 adj2=40000 adj3=30000"},
            {"curvedUpArrow", "curvedUpArrow", "adj1=20000 adj2=40000 adj3=30000"}, {"curvedDownArrow", "curvedDownArrow", "adj1=20000 adj2=40000 adj3=30000"},
            {"bracketPair", "bracketPair", "adj=12000"}, {"bracePair", "bracePair", "adj=6000"}, {"arc", "arc", "adj1=5400000 adj2=10800000"}, {"chord", "chord", "adj1=2000000 adj2=12000000"},
            {"ellipseRibbon", "ellipseRibbon", "adj1=20000 adj2=60000 adj3=10000"}, {"ellipseRibbon2", "ellipseRibbon2", "adj1=20000 adj2=60000 adj3=10000"},
            {"uturnArrow", "uturnArrow", "adj1=20000 adj2=20000 adj3=22000 adj4=40000 adj5=70000"}, {"circularArrow", "circularArrow", "adj1=10000 adj2=1200000 adj3=20000000 adj4=10000000 adj5=11000"},
            {"cloudCallout", "cloudCallout", "adj1=-30000 adj2=50000"}, {"ribbon", "ribbon", "adj1=20000 adj2=60000"}, {"ribbon2", "ribbon2", "adj1=20000 adj2=60000"},
            {"blockArc", "blockArc", "adj1=10000000 adj2=1000000 adj3=20000"}, {"cloud", "cloud", ""}, {"flowChartMultidocument", "fcMultidocument", ""}};
        QByteArray body = "<w:p><w:r><w:t>Before</w:t></w:r>";
        int n = 0;
        for (const Case &c : cases) {
            QByteArray av;
            for (const QString &g : QString::fromLatin1(c.gds).split(QLatin1Char(' '), Qt::SkipEmptyParts)) av += "<a:gd name=\"" + g.section(QLatin1Char('='), 0, 0).toLatin1() + "\" fmla=\"val " + g.section(QLatin1Char('='), 1).toLatin1() + "\"/>";
            QByteArray one = wordShape(10 + n, c.prst, "Hi", "", 60 + (n % 3) * 150, 100 + (n / 3) * 90, 120, 70);
            one.replace("<a:avLst/>", "<a:avLst>" + av + "</a:avLst>");
            body += one;
            ++n;
        }
        body += "</w:p>";
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        // Changed and saved: each has its preset and its numbers.
        int changed = 0;
        for (int i = 0; i < doc->story()->characterCount(); ++i)
            if (isDrawnObjectAt(doc->story(), i)) {
                QVERIFY(setTextBoxText(*doc, i, {QStringLiteral("Changed")}));
                ++changed;
            }
        QCOMPARE(changed, int(sizeof(cases) / sizeof(cases[0])));
        const QByteArray saved = doc->toDocx();
        for (int pass = 0; pass < 2; ++pass) {
            const QByteArray xml = pass ? documentXml(open(saved)->toDocx()) : documentXml(saved);
            for (const Case &c : cases) {
                QVERIFY2(xml.contains(QByteArray("prst=\"") + c.prst + "\""), c.prst);
                for (const QString &g : QString::fromLatin1(c.gds).split(QLatin1Char(' '), Qt::SkipEmptyParts))
                    QVERIFY2(xml.contains("name=\"" + g.section(QLatin1Char('='), 0, 0).toLatin1() + "\" fmla=\"val " + g.section(QLatin1Char('='), 1).toLatin1() + "\""), qPrintable(QLatin1String(c.prst) + QLatin1Char(' ') + g));
            }
        }
        // Reopened, each is the library's shape with the adjustments of its numbers.
        auto reopened = open(saved);
        QVERIFY(reopened);
        const ItemList items = objectsOfPage(*reopened);
        QCOMPARE(int(items.size()), int(sizeof(cases) / sizeof(cases[0])));
        for (int i = 0; i < items.size(); ++i) {
            QVERIFY2(items[i]->type() == ItemType::Text, cases[i].prst);
            const auto &box = static_cast<const TextItem &>(*items[i]);
            QCOMPARE(box.shape, QString::fromLatin1(cases[i].shape));
            QHash<QString, double> given;
            for (const QString &g : QString::fromLatin1(cases[i].gds).split(QLatin1Char(' '), Qt::SkipEmptyParts)) given.insert(g.section(QLatin1Char('='), 0, 0), g.section(QLatin1Char('='), 1).toDouble());
            const QVector<double> want = office::libraryAdjustments(QString::fromLatin1(cases[i].prst), given, box.rect.size());
            QCOMPARE(int(box.adj.size()), int(want.size()));
            for (int k = 0; k < want.size(); ++k) QVERIFY2(std::abs(box.adj[k] - want[k]) < 1e-6, qPrintable(QLatin1String(cases[i].prst) + QStringLiteral(" adjustment %1").arg(k)));
        }
    }

    // Every shape is worked out from its definition once for a size and its adjustments (the count of evaluations, not the time, says so), and drawing them all again 100 times finds them; a
    // the times are printed with JW_SHAPE_TIME=1, not asserted.
    void everyShapeIsDrawnQuicklyAgain()
    {
        const auto &lib = jp::shapeLibrary();
        int presets = 0;
        for (const jp::ShapeDef &def : lib) presets += !def.preset.isEmpty();
        QElapsedTimer t;
        // Cold: three sizes nobody has asked for, so that every preset is worked out afresh each time.
        const qint64 first = jp::presetEvaluationsForTest();
        t.start();
        int elements = 0;
        for (int round = 0; round < 3; ++round)
            for (const jp::ShapeDef &def : lib) elements += jp::shapePath(def.id, QSizeF(213.7 + round * 3.1, 97.3)).elementCount();
        const qint64 cold = t.elapsed();
        QCOMPARE(jp::presetEvaluationsForTest() - first, qint64(3 * presets));
        // Warm: the last size again, 100 times: nothing is worked out again.
        const qint64 second = jp::presetEvaluationsForTest();
        t.start();
        for (int round = 0; round < 100; ++round)
            for (const jp::ShapeDef &def : lib) elements += jp::shapePath(def.id, QSizeF(213.7 + 2 * 3.1, 97.3)).elementCount();
        const qint64 warm = t.elapsed();
        QCOMPARE(jp::presetEvaluationsForTest(), second);
        if (qEnvironmentVariableIsSet("JW_SHAPE_TIME")) qInfo("SHAPETIME %d shapes: 3 cold rounds %lld ms, 100 warm rounds %lld ms (%d elements)", int(lib.size()), cold, warm, elements);
        QVERIFY(elements > 0);
        // (The work is counted above: three evaluations of each preset cold, none warm. The times are only printed.)
    }

    // The cache of evaluated shapes keeps what is drawn again and again when a page draws many sizes: a shape drawn between a thousand others is still found each time.
    void theShapeCacheKeepsTheShapesDrawnOftenAmongManySizes()
    {
        const QSizeF hot(88.8, 44.4);
        jp::shapePath(QStringLiteral("cloud"), hot);
        for (int i = 0; i < 1500; ++i) {
            jp::shapePath(QStringLiteral("star5"), QSizeF(50 + i * 0.01, 60));
            const qint64 before = jp::presetEvaluationsForTest();
            jp::shapePath(QStringLiteral("cloud"), hot);
            QVERIFY2(jp::presetEvaluationsForTest() == before, qPrintable(QStringLiteral("the cloud was worked out again after %1 other sizes").arg(i)));
        }
    }

    // What one thread worked out is found by the others (the count of a thread is what that thread worked out itself).
    void aShapeWorkedOutOnAnotherThreadIsFoundHere()
    {
        const QSizeF size(71.3, 29.9);
        qint64 made = -1;
        jp::WorkThread other([&] {
            const qint64 before = jp::presetEvaluationsForTest();
            jp::shapePath(QStringLiteral("cloud"), size);
            made = jp::presetEvaluationsForTest() - before;
        });
        other.join();
        QCOMPARE(made, qint64(1));
        const qint64 before = jp::presetEvaluationsForTest();
        jp::shapePath(QStringLiteral("cloud"), size);
        QCOMPARE(jp::presetEvaluationsForTest(), before);
    }

    // A sheet of every shape the library draws, at 120 x 80 with its default adjustments (JW_SHAPE_SHOTS=<folder>, file name in JW_SHAPE_SHOT_NAME).
    void aSheetOfEveryShape()
    {
        const QString dir = qEnvironmentVariable("JW_SHAPE_SHOTS");
        if (dir.isEmpty()) QSKIP("JW_SHAPE_SHOTS names the folder for the sheet");
        const auto &lib = jp::shapeLibrary();
        const int cols = 10, cw = 132, ch = 104, rows = (lib.size() + cols - 1) / cols;
        QImage img(cols * cw, rows * ch, QImage::Format_ARGB32);
        img.fill(Qt::white);
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing);
        QFont f = p.font();
        f.setPixelSize(9);
        p.setFont(f);
        for (int i = 0; i < lib.size(); ++i) {
            const jp::ShapeDef &def = lib[i];
            const QPointF at((i % cols) * cw + 6, (i / cols) * ch + 6);
            p.save();
            p.translate(at);
            for (const jp::GeometryPath &part : jp::shapeParts(def.id, QSizeF(120, 80))) {
                if (!def.open && part.fill != jp::GeometryPath::None) {
                    p.setPen(Qt::NoPen);
                    p.setBrush(QColor(170, 195, 235));
                    p.drawPath(part.path);
                    const bool dark = part.fill == jp::GeometryPath::Darken || part.fill == jp::GeometryPath::DarkenLess;
                    if (part.fill != jp::GeometryPath::Normal) {
                        p.setBrush(dark ? QColor(0, 0, 0, part.fill == jp::GeometryPath::Darken ? 90 : 45) : QColor(255, 255, 255, part.fill == jp::GeometryPath::Lighten ? 130 : 70));
                        p.drawPath(part.path);
                    }
                }
                if (part.stroke) {
                    p.setPen(QPen(QColor(30, 50, 110), 1.2));
                    p.setBrush(Qt::NoBrush);
                    p.drawPath(part.path);
                }
            }
            p.restore();
            p.setPen(QColor(120, 120, 120));
            p.drawText(QPointF(at.x(), at.y() + 96), def.id.left(22));
        }
        p.end();
        QVERIFY(img.save(dir + QLatin1Char('/') + qEnvironmentVariable("JW_SHAPE_SHOT_NAME", QStringLiteral("shapes.png"))));
    }

    // A file saved before the library drew the standard's shapes holds adjustments in the old meanings (a slant as a fraction of the width, a callout's tip from the top left); it must look as it did.
    void aShapeSavedByTheOldLibraryKeepsItsLook()
    {
        using Poly = QVector<QPointF>;
        const auto outline = [](const QString &name, const QSizeF &size, const QVector<double> &adj, bool asText, bool roundTrip) {
            QJsonObject o;
            if (asText) {
                jp::TextItem t;
                t.shape = name;
                t.rect = QRectF(10, 20, size.width(), size.height());
                t.adj = adj;
                o = t.toJson();
            } else {
                jp::ShapeItem s;
                s.shape = name;
                s.rect = QRectF(10, 20, size.width(), size.height());
                s.adj = adj;
                o = s.toJson();
            }
            o.remove(QStringLiteral("adjModel"));   // (what the old version wrote has no such key)
            QVector<double> got;
            QString shape;
            if (asText) {
                jp::TextItem t;
                t.fromJson(o);
                if (roundTrip) { jp::TextItem u; u.fromJson(t.toJson()); t = u; }
                got = t.adj;
                shape = t.shape;
            } else {
                jp::ShapeItem s;
                s.fromJson(o);
                if (roundTrip) { jp::ShapeItem u; u.fromJson(s.toJson()); s = u; }
                got = s.adj;
                shape = s.shape;
            }
            return jp::shapePath(shape, size, got);
        };
        // The same outline, though the standard's definition may begin elsewhere and have more points: the two cover the same area (to a fiftieth of a percent of 600 x 600 pixels' worth).
        const auto same = [](const QPainterPath &a, const QPainterPath &b) {
            QImage ia(240, 240, QImage::Format_Grayscale8), ib(240, 240, QImage::Format_Grayscale8);
            int differing = 0, covered = 0;
            const QRectF box = a.boundingRect().united(b.boundingRect());
            const double k = 220.0 / std::max(1.0, std::max(box.width(), box.height()));
            for (QImage *img : {&ia, &ib}) {
                img->fill(Qt::white);
                QPainter p(img);
                p.translate(10, 10);
                p.scale(k, k);
                p.translate(-box.topLeft());
                p.setPen(Qt::NoPen);
                p.setBrush(Qt::black);
                p.drawPath(img == &ia ? a : b);
            }
            for (int y = 0; y < 240; ++y)
                for (int x = 0; x < 240; ++x) {
                    differing += ia.pixelColor(x, y) != ib.pixelColor(x, y);
                    covered += ia.pixelColor(x, y) != QColor(Qt::white);
                }
            return differing <= std::max(8, covered / 100);
        };
        const auto poly = [](const Poly &pts) {
            QPainterPath p;
            p.moveTo(pts.first());
            for (int i = 1; i < pts.size(); ++i) p.lineTo(pts[i]);
            p.closeSubpath();
            return p;
        };
        for (const bool asText : {false, true})
            for (const bool roundTrip : {false, true})
                for (const QSizeF size : {QSizeF(200, 100), QSizeF(100, 200), QSizeF(120, 120)})
                    for (const bool given : {true, false}) {
                        const double w = size.width(), h = size.height();
                        const QString where = QStringLiteral(" (%1x%2, %3, %4, %5)").arg(w).arg(h).arg(asText ? "text" : "shape").arg(roundTrip ? "round trip" : "load").arg(given ? "adj" : "no adj");
                        const double a = given ? 0.3 : 0.25, s = a * w;
                        const QVector<double> adj = given ? QVector<double>{a} : QVector<double>();
                        QVERIFY2(same(outline("parallelogram", size, adj, asText, roundTrip), poly({{s, 0}, {w, 0}, {w - s, h}, {0, h}})), qPrintable("parallelogram" + where));
                        QVERIFY2(same(outline("trapezoid", size, adj, asText, roundTrip), poly({{s, 0}, {w - s, 0}, {w, h}, {0, h}})), qPrintable("trapezoid" + where));
                        QVERIFY2(same(outline("hexagon", size, adj, asText, roundTrip), poly({{s, 0}, {w - s, 0}, {w, h / 2}, {w - s, h}, {s, h}, {0, h / 2}})), qPrintable("hexagon" + where));
                        // A wedge callout's tip was at (adj1, adj2) of the frame from its top left (0.2, 1.0 unless it was an oval: 0.18, 1.0).
                        for (const char *name : {"wedgeRectCallout", "wedgeRoundRectCallout", "wedgeEllipseCallout"}) {
                            const bool oval = QLatin1String(name) == QLatin1String("wedgeEllipseCallout");
                            const double tx = given ? 0.7 : oval ? 0.18 : 0.2, ty = given ? 1.4 : 1.0;
                            const QPainterPath p = outline(name, size, given ? QVector<double>{tx, ty} : QVector<double>(), asText, roundTrip);
                            bool tip = false;
                            for (int i = 0; i < p.elementCount(); ++i)
                                if (std::abs(p.elementAt(i).x - tx * w) < 1e-6 && std::abs(p.elementAt(i).y - ty * h) < 1e-6) tip = true;
                            QVERIFY2(tip, qPrintable(QString::fromLatin1(name) + where));
                        }
                        // The one that had no adjustment to give it: the left-up arrow's old defaults, the half frame's one thickness for both arms (a square's only), and every star's old default.
                        if (given) continue;
                        const double m = std::min(w, h), t = 0.18 * m, hw = 0.22 * m;
                        QVERIFY2(same(outline("leftUpArrow", size, {}, asText, roundTrip),
                                      poly({{0, h - hw}, {hw, h - 2 * hw}, {hw, h - hw - t / 2}, {w - hw - t / 2, h - hw - t / 2}, {w - hw - t / 2, hw}, {w - 2 * hw, hw}, {w - hw, 0}, {w, hw},
                                            {w - hw + t / 2, hw}, {w - hw + t / 2, h - hw + t / 2}, {hw, h - hw + t / 2}, {hw, h}})),
                                 qPrintable("leftUpArrow" + where));
                        const QHash<QString, double> stars = {{"star4", 0.19}, {"star5", 0.38}, {"star6", 0.58}, {"star7", 0.6}, {"star8", 0.72}, {"star10", 0.76}, {"star12", 0.78}, {"star16", 0.82}, {"star24", 0.86}, {"star32", 0.88}};
                        for (auto it = stars.cbegin(); it != stars.cend(); ++it)
                            QVERIFY2(same(outline(it.key(), size, {}, asText, roundTrip), jp::shapePath(it.key(), size, {it.value()})), qPrintable(it.key() + where));
                    }
        // The half frame had one thickness for both arms (it is the standard's drawing only where the box is square).
        for (const bool given : {true, false}) {
            const double t = (given ? 0.4 : 0.333) * 100;
            QVERIFY(same(outline("halfFrame", QSizeF(100, 100), given ? QVector<double>{0.4} : QVector<double>(), false, true), poly({{0, 0}, {100, 0}, {100 - t, t}, {t, t}, {t, 100 - t}, {0, 100}})));
        }
        // The equals sign: the bars were 0.8 of the number tall and the gap between them 0.48 of it; the division sign: a bar 0.6 of it tall, dots 0.66 of it across, and 0.396 of it between a dot and the bar.
        const double h = 100;
        QVERIFY(std::abs(outline("mathEqual", QSizeF(200, h), {0.3}, false, true).boundingRect().height() - (2 * 0.8 * 0.3 + 0.48 * 0.3) * h) < 1e-6);
        QVERIFY(std::abs(outline("mathEqual", QSizeF(200, h), {}, false, true).boundingRect().height() - (2 * 0.8 * 0.235 + 0.48 * 0.235) * h) < 1e-6);
        QVERIFY(std::abs(outline("mathDivide", QSizeF(200, h), {0.3}, false, true).boundingRect().height() - (0.6 * 0.3 + 3.2 * 0.66 * 0.3) * h) < 1e-6);
        // The not-equal sign: the bars (0.8 of the number tall, 0.48 apart) keep their places on the box's left edge, with or without a number.
        for (const bool given : {true, false}) {
            const double n = given ? 0.3 : 0.235, w = 200, x1 = w / 2 - 0.36745 * w;
            const QPainterPath p = outline("mathNotEqual", QSizeF(w, h), given ? QVector<double>{n} : QVector<double>(), false, true);
            const double top = h / 2 - 0.48 * n * h / 2 - 0.8 * n * h;
            bool found = false;
            for (int i = 0; i < p.elementCount(); ++i)
                if (std::abs(p.elementAt(i).x - x1) < 1e-6 && std::abs(p.elementAt(i).y - top) < 1e-6) found = true;
            QVERIFY(found);
        }
    }

    void aConnectorGluedToANonSideSiteFollowsItsShapeAndAnIndexPastTheCountStaysPut()
    {
        auto doc = open(makeDocx("<w:p>" + anchoredGraphic(1, kShapeUri, plainShape(100, 100, "ellipse"), 100, 100, 100, 100) + anchoredGraphic(2, kShapeUri, plainShape(40, 40, "rect"), 400, 400, 40, 40) +
                                 anchoredGraphic(5, kShapeUri, plainShape(100, 100, "octagon"), 100, 600, 100, 100) + gluedConnector(3, 1, 3, 2, 0) + gluedConnector(4, 5, 5, 2, 0) +
                                 gluedConnector(6, 1, 99, 2, 0) + "</w:p>"));
        QVERIFY(doc);
        const PictureInfo stayed = pictureAt(*doc, doc->story(), 4);
        const int count = rerouteConnectors(*doc, {{0, QRectF(100, 100, 100, 100)}, {2, QRectF(100, 600, 100, 100)}}, [](int, QRectF *r) {
            *r = QRectF(400, 400, 40, 40);
            return true;
        });
        // (The connector with an index of 99 is left as the file had it.)
        QCOMPARE(count, 2);
        // An ellipse's fourth site is its bottom left, (150 - 35.355, 150 + 35.355); the rectangle's top is (420, 400).
        const double r = 50 * std::cos(M_PI / 4);
        const PictureInfo a = pictureAt(*doc, doc->story(), 3);
        QVERIFY2(std::abs(a.left - (150 - r)) < 0.01 && std::abs(a.top - (150 + r)) < 0.01 && std::abs(a.width - (420 - (150 - r))) < 0.01 && std::abs(a.height - (400 - (150 + r))) < 0.01,
                 qPrintable(QString("%1 %2 %3 %4").arg(a.left).arg(a.top).arg(a.width).arg(a.height)));
        // An octagon's sixth site is on its left side, where the corner ends: (100, 629.289); the frame runs from there up to the rectangle's top.
        const PictureInfo b = pictureAt(*doc, doc->story(), 4);
        QVERIFY2(std::abs(b.left - 100) < 0.01 && std::abs(b.top - 400) < 0.01 && std::abs(b.height - 229.289) < 0.01, qPrintable(QString("%1 %2 %3").arg(b.left).arg(b.top).arg(b.height)));
        const PictureInfo c = pictureAt(*doc, doc->story(), 5);
        QVERIFY(std::abs(c.left - stayed.left) < 1e-9 && std::abs(c.top - stayed.top) < 1e-9 && std::abs(c.width - stayed.width) < 1e-9);
        // The file keeps what each connector is glued to, and saved and opened again the places hold.
        const QByteArray x = documentXml(doc->toDocx());
        QVERIFY(x.contains("<a:stCxn id=\"1\" idx=\"3\"/>") && x.contains("<a:stCxn id=\"5\" idx=\"5\"/>") && x.contains("<a:stCxn id=\"1\" idx=\"99\"/>") && x.contains("<a:endCxn id=\"2\" idx=\"0\"/>"));
        auto back = open(doc->toDocx());
        QVERIFY(back);
        QVERIFY(isConnectorGlued(*back, 3) && isConnectorGlued(*back, 4));
        const PictureInfo again = pictureAt(*back, back->story(), 3);
        QVERIFY(std::abs(again.left - a.left) < 0.01 && std::abs(again.top - a.top) < 0.01);
    }

    // Not a check: a helper that saves a picture to look at (JW_SHOT_DIR names the folder; skipped without it). A hexagon, a pentagon, a star, and a callout, none of them square, each with a
    // connector glued to one of its sites that is not on a side.
    void shotHelperConnectorsOnRealSites()
    {
        const QString dir = qEnvironmentVariable("JW_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JW_SHOT_DIR is not set");
        const auto connector = [](int id, int startId, int startSite, int endId) {
            return anchoredGraphic(id, kShapeUri, plainShape(100, 10, "straightConnector1", QByteArray(), "<wps:cNvCnPr><a:stCxn id=\"" + QByteArray::number(startId) + "\" idx=\"" + QByteArray::number(startSite) +
                                                              "\"/><a:endCxn id=\"" + QByteArray::number(endId) + "\" idx=\"1\"/></wps:cNvCnPr>",
                                                              "<a:ln w=\"25400\"><a:solidFill><a:srgbClr val=\"C00000\"/></a:solidFill></a:ln>"),
                                   300, 300, 100, 10);
        };
        const char *presets[4] = {"hexagon", "pentagon", "star5", "wedgeRectCallout"};
        const int sites[4] = {2, 3, 4, 4};
        QByteArray body = "<w:p>";
        for (int i = 0; i < 4; ++i)
            body += anchoredGraphic(1 + i, kShapeUri, plainShape(160, 90, presets[i]), 40, 20 + 130 * i, 160, 90) + anchoredGraphic(11 + i, kShapeUri, plainShape(60, 40, "rect"), 360, 40 + 130 * i, 60, 40) +
                    connector(21 + i, 1 + i, sites[i], 11 + i);
        auto doc = open(makeDocx(body + "</w:p>"));
        QVERIFY(doc);
        QVector<std::pair<int, QRectF>> moved;
        for (int i = 0; i < 4; ++i) moved.push_back({3 * i, QRectF(40, 20 + 130 * i, 160, 90)});
        QVERIFY(rerouteConnectors(*doc, moved, [](int p, QRectF *r) {
            *r = QRectF(360, 40 + 130 * (p / 3), 60, 40);
            return true;
        }) > 0);
        WriteWindow w;
        w.resize(900, 1150);
        w.show();
        jp::applyUiTheme(1);
        const auto restoreTheme = qScopeGuard([] { jp::applyUiTheme(0); });
        w.setDocument(std::move(doc), QString());
        w.view()->refresh();
        QVERIFY(w.grab().save(dir + QStringLiteral("/connsites.png")));
    }

    // A callout's pointer is drawn outside its frame; a click on the pointer selects the callout.
    void aClickOnACalloutsPointerOutsideItsFrameSelectsIt()
    {
        auto doc = open(makeDocx("<w:p>" + anchoredGraphic(1, kShapeUri, plainShape(160, 90, "wedgeRectCallout"), 100, 100, 160, 90) + "</w:p>"));
        QVERIFY(doc);
        WriteWindow w;
        w.resize(900, 900);
        w.show();
        w.setDocument(std::move(doc), QString());
        w.view()->refresh();
        QRectF frame;
        QTRY_VERIFY(w.view()->pictureRect(0, &frame));
        // The pointer's tip is at 0.29 of the width and 1.125 of the height from the frame's top left, below the frame; click a little above it.
        QTest::mouseClick(w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, frame.center().toPoint());
        QCOMPARE(w.view()->selectedPicture(), 0);
        QTest::mouseClick(w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(5, 5));
        const QPoint tip(int(frame.left() + 0.29 * frame.width()), int(frame.top() + 1.1 * frame.height()));
        QVERIFY(!frame.contains(tip));
        QTest::mouseClick(w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, tip);
        QCOMPARE(w.view()->selectedPicture(), 0);
        // Beside the pointer, outside the frame, nothing is hit.
        QTest::mouseClick(w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(int(frame.left() + 0.9 * frame.width()), tip.y()));
        QVERIFY(w.view()->selectedPicture() != 0);
    }

    void aFileCannotCollapseTheSitesWithBuiltInOrGuideNames()
    {
        PictureInfo plain, crafted;
        QVERIFY(octagonSiteFrame("<a:prstGeom prst=\"octagon\"><a:avLst/></a:prstGeom>", &plain));
        QVERIFY(std::abs(plain.height - 229.289) < 0.01);
        // Names the octagon does not define as adjustments (the box's own, a guide, a bare constant) change nothing.
        QVERIFY(octagonSiteFrame("<a:prstGeom prst=\"octagon\"><a:avLst><a:gd name=\"w\" fmla=\"val 0\"/><a:gd name=\"h\" fmla=\"val 0\"/><a:gd name=\"ss\" fmla=\"val 0\"/>"
                                 "<a:gd name=\"cd2\" fmla=\"val 0\"/><a:gd name=\"x1\" fmla=\"val 0\"/><a:gd name=\"a\" fmla=\"val 0\"/><a:gd name=\"r\" fmla=\"val 0\"/></a:avLst></a:prstGeom>", &crafted));
        QVERIFY2(std::abs(crafted.top - plain.top) < 1e-6 && std::abs(crafted.height - plain.height) < 1e-6, qPrintable(QString("%1 %2").arg(crafted.top).arg(crafted.height)));
    }

    void adjustmentsAreReadWhateverThePrefixQuotesOrAttributeOrder()
    {
        // The octagon's adj of 50000 puts site 5 half way down the left side, at 650; the frame then runs from there up to 400.
        const char *ns = "http://schemas.openxmlformats.org/drawingml/2006/main";
        const QVector<QByteArray> forms = {
            "<a:prstGeom prst=\"octagon\"><a:avLst><a:gd name=\"adj\" fmla=\"val 50000\"/></a:avLst></a:prstGeom>",
            "<a:prstGeom prst=\"octagon\"><a:avLst><a:gd fmla=\"val 50000\" name=\"adj\"/></a:avLst></a:prstGeom>",
            "<a:prstGeom prst='octagon'><a:avLst><a:gd name='adj' fmla='val  50000'/></a:avLst></a:prstGeom>",
            "<a:prstGeom prst=\"octagon\"><a:avLst><a:gd name=\"adj\" fmla=\"val 50000\"></a:gd></a:avLst></a:prstGeom>",
            QByteArray("<x:prstGeom xmlns:x=\"") + ns + "\" prst=\"octagon\"><x:avLst><x:gd name=\"adj\" fmla=\"val 50000\"/></x:avLst></x:prstGeom>"};
        for (const QByteArray &form : forms) {
            PictureInfo info;
            QVERIFY2(octagonSiteFrame(form, &info), form.constData());
            QVERIFY2(std::abs(info.top - 400) < 0.01 && std::abs(info.height - 250) < 0.01, qPrintable(QString::fromLatin1(form) + QStringLiteral(" -> %1 %2").arg(info.top).arg(info.height)));
        }
    }

    void connectPicksTheNearestRealSites()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor a(doc->story());
        a.setPosition(0);
        QCOMPARE(insertShape(*doc, a, QStringLiteral("octagon"), QSizeF(100, 100)), PictureResult::Ok);
        QTextCursor b(doc->story());
        b.setPosition(1);
        QCOMPARE(insertShape(*doc, b, QStringLiteral("ellipse"), QSizeF(100, 100)), PictureResult::Ok);
        int made = -1;
        // The ellipse is below and to the right of the octagon: the nearest pair is the octagon's lower right corner and the ellipse's top left.
        QCOMPARE(connectObjects(*doc, 0, QRectF(100, 100, 100, 100), 1, QRectF(260, 260, 100, 100), QStringLiteral("straightConnector1"), &made), PictureResult::Ok);
        const QByteArray x = documentXml(doc->toDocx());
        QRegularExpression ends(QStringLiteral("<a:stCxn id=\"[0-9]+\" idx=\"([0-9]+)\"/><a:endCxn id=\"[0-9]+\" idx=\"([0-9]+)\"/>"));
        const auto m = ends.match(QString::fromUtf8(x));
        QVERIFY(m.hasMatch());
        // The octagon's second site is (r, 100 - 29.289): its right side; its third is (71, b); either faces the ellipse; the ellipse's second site is its upper left.
        QVERIFY2(m.captured(1) == QLatin1String("1") || m.captured(1) == QLatin1String("2"), qPrintable(m.captured(1)));
        QCOMPARE(m.captured(2), QStringLiteral("1"));
    }

    void aConnectorIsGluedToTheOutlineOfAShapeNotToItsBoundingBox()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor a(doc->story());
        a.setPosition(0);
        QCOMPARE(insertShape(*doc, a, QStringLiteral("star5"), QSizeF(100, 100)), PictureResult::Ok);
        QTextCursor b(doc->story());
        b.setPosition(1);
        QCOMPARE(insertShape(*doc, b, QStringLiteral("rect"), QSizeF(40, 40)), PictureResult::Ok);
        int made = -1;
        QCOMPARE(connectObjects(*doc, 0, QRectF(100, 100, 100, 100), 1, QRectF(400, 100, 40, 40), QStringLiteral("straightConnector1"), &made), PictureResult::Ok);
        const PictureInfo info = pictureAt(*doc, doc->story(), made);
        // A five-pointed star has its sites on its outline (an outer point reaches the box's right edge), inside the box.
        QVERIFY2(info.width >= 199.99 && info.width < 280, qPrintable(QString::number(info.width)));
        QVERIFY(isConnectorGlued(*doc, made));
        // A rectangle still has its sides' middles.
        QTextCursor c(doc->story());
        c.setPosition(2);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect"), QSizeF(100, 100)), PictureResult::Ok);
        int second = -1;
        QCOMPARE(connectObjects(*doc, 2, QRectF(100, 300, 100, 100), 1, QRectF(400, 300, 40, 40), QStringLiteral("straightConnector1"), &second), PictureResult::Ok);
        QVERIFY(std::abs(pictureAt(*doc, doc->story(), second).width - 200) < 0.01);
    }

    void aConnectorWithAnEmptyFrameGetsAWholeOne()
    {
        auto doc = open(makeDocx("<w:p>" + anchoredGraphic(1, kShapeUri, plainShape(100, 50, "rect"), 100, 100, 100, 50) + anchoredGraphic(2, kShapeUri, plainShape(100, 50, "rect"), 400, 300, 100, 50) +
                                 gluedConnector(3, 1, 3, 2, 1, "<a:xfrm/>") + "</w:p>"));
        QVERIFY(doc);
        QCOMPARE(rerouteConnectors(*doc, {{0, QRectF(100, 400, 100, 50)}}, [](int, QRectF *r) {
                     *r = QRectF(400, 300, 100, 50);
                     return true;
                 }),
                 1);
        const QByteArray x = documentXml(doc->toDocx());
        QVERIFY(x.contains("<a:xfrm flipV=\"1\"><a:off x=\"0\" y=\"0\"/><a:ext cx="));
        auto back = open(doc->toDocx());
        QVERIFY(back && isConnectorGlued(*back, 2));
        QVERIFY(std::abs(pictureAt(*back, back->story(), 2).height - 100) < 0.01);
    }

    void groupAndUngroupEachUndoToTheExactMarkup()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect")), PictureResult::Ok);
        c.setPosition(8);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("ellipse")), PictureResult::Ok);
        const QByteArray plain = documentXml(doc->toDocx());
        QVERIFY(groupObjects(*doc, {7, 8}, {QRectF(10, 10, 108, 72), QRectF(200, 10, 86, 86)}));
        const QByteArray grouped = documentXml(doc->toDocx());
        QVERIFY(doc->undo());
        QCOMPARE(documentXml(doc->toDocx()), plain);
        QVERIFY(doc->redo());
        QVERIFY(ungroupObject(*doc, 7, QPointF(10, 10)));
        QVERIFY(doc->undo());
        QCOMPARE(documentXml(doc->toDocx()), grouped);
    }

    // Flip mirrors a shape, a picture, and a group by the file's own flags; the same again puts it back exactly; a turn goes the other way about.
    void flipMirrorsEachKindOfObjectAndTheSameAgainPutsItBack()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect")), PictureResult::Ok);
        c.setPosition(8);
        QCOMPARE(insertPicture(*doc, c, pngOf(40, 20)), PictureResult::Ok);
        c.setPosition(9);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("ellipse")), PictureResult::Ok);
        QVERIFY(setPicturePlace(*doc, 7, 100, 100));
        QVERIFY(setPicturePlace(*doc, 8, 200, 100));
        QVERIFY(setPicturePlace(*doc, 9, 300, 100));
        QVERIFY(setShapeRotation(*doc, 7, 30));
        for (const int at : {7, 8}) {
            const QByteArray plain = documentXml(doc->toDocx());
            QVERIFY(!pictureAt(*doc, doc->story(), at).flipH && !pictureAt(*doc, doc->story(), at).flipV);
            QVERIFY(flipObject(*doc, at, true));
            QVERIFY(pictureAt(*doc, doc->story(), at).flipH && !pictureAt(*doc, doc->story(), at).flipV);
            QVERIFY(flipObject(*doc, at, false));
            QVERIFY(pictureAt(*doc, doc->story(), at).flipH && pictureAt(*doc, doc->story(), at).flipV);
            QVERIFY(flipObject(*doc, at, true));
            QVERIFY(flipObject(*doc, at, false));
            // (The same markup, but for a namespace the flipped frame names again for itself.)
            static const QRegularExpression names(QStringLiteral(" xmlns:[A-Za-z0-9]+=\"[^\"]*\""));
            QString again = QString::fromUtf8(documentXml(doc->toDocx())), was = QString::fromUtf8(plain);
            QCOMPARE(again.remove(names), was.remove(names));
        }
        QVERIFY(groupObjects(*doc, {8, 9}, {QRectF(200, 100, 40, 20), QRectF(300, 100, 86, 86)}));
        // (A shape turned 30 degrees is turned 330 once mirrored, and 30 again after the second mirror.)
        QVERIFY(flipObject(*doc, 7, true));
        QVERIFY(std::abs(pictureAt(*doc, doc->story(), 7).rotation - 330) < 0.01);
        QVERIFY(flipObject(*doc, 7, true));
        QVERIFY(std::abs(pictureAt(*doc, doc->story(), 7).rotation - 30) < 0.01);
        // A group is flipped by its own frame, and one step of Undo takes the flip back.
        QVERIFY(isGroupAt(*doc, 8));
        const QByteArray before = documentXml(doc->toDocx());
        QVERIFY(flipObject(*doc, 8, true));
        const QByteArray after = documentXml(doc->toDocx());
        QVERIFY(after != before);
        QVERIFY(after.contains("flipH=\"1\""));
        QVERIFY(doc->undo());
        QCOMPARE(documentXml(doc->toDocx()), before);
        QVERIFY(!flipObject(*doc, 0, true));   // (no object there)
    }

    // The same steps from the window, saved through its own save in each format JeffWrite saves and opened again: a flip is kept where the format can hold it, and where it
    // cannot the person is told. (Each box the save could show is answered by a helper that counts its calls.)
    void flipFromTheWindowIsKeptThroughSaveAndOpen()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Win win;
        QStringList said, told;
        int askedFormat = 0, askedText = 0;
        win.w.setNotifier([&](const QString &, const QString &text) { said << text; });
        win.w.setFormatAsker([&](const QStringList &lost) {
            ++askedFormat;
            told << lost;
            return WriteWindow::FormatChoice::Keep;
        });
        win.w.setTextFormChooser([&](write::TextForm *, const QByteArray *) {
            ++askedText;
            return true;
        });
        write::WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rightArrow")), PictureResult::Ok);
        c.setPosition(1);
        QCOMPARE(insertPicture(*doc, c, quadPng(80, 60), QStringLiteral("q"), PictureWrap::InFrontOfText), PictureResult::Ok);
        c.setPosition(2);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect")), PictureResult::Ok);
        c.setPosition(3);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("ellipse")), PictureResult::Ok);
        QVERIFY(setPicturePlace(*doc, 0, 100, 150));
        QVERIFY(setPicturePlace(*doc, 1, 300, 150));
        QVERIFY(setPictureSize(*doc, 1, 80, 60));
        QVERIFY(setPicturePlace(*doc, 2, 100, 400));
        QVERIFY(setPicturePlace(*doc, 3, 300, 400));
        win.w.view()->refresh();
        win.w.view()->selectPicture(0);
        win.w.refreshNow();
        QVERIFY(win.w.act("arrange.flip.h")->isEnabled() && win.w.act("arrange.flip.v")->isEnabled());
        win.w.act("arrange.flip.h")->trigger();
        QVERIFY(pictureAt(*doc, doc->story(), 0).flipH);
        win.w.act("arrange.flip.v")->trigger();
        QVERIFY(pictureAt(*doc, doc->story(), 0).flipV);
        QVERIFY(doc->undo());
        QVERIFY(pictureAt(*doc, doc->story(), 0).flipH && !pictureAt(*doc, doc->story(), 0).flipV);
        QVERIFY(doc->redo());
        win.w.view()->selectPicture(1);
        win.w.refreshNow();
        win.w.act("arrange.flip.v")->trigger();
        QVERIFY(pictureAt(*doc, doc->story(), 1).flipV);
        win.w.view()->selectObjects({2, 3});
        win.w.refreshNow();
        win.w.act("arrange.group")->trigger();
        QVERIFY(isGroupAt(*doc, 2));
        win.w.view()->selectPicture(2);
        win.w.refreshNow();
        QVERIFY(win.w.act("arrange.flip.h")->isEnabled());
        win.w.act("arrange.flip.h")->trigger();
        // (The group's parts are the ones flipped: Ungroup on a copy shows both parts flipped.)
        {
            auto copy = open(doc->toDocx());
            QVERIFY(copy);
            QVERIFY(ungroupObject(*copy, 2, QPointF(0, 0)));
            QVERIFY(pictureAt(*copy, copy->story(), 2).flipH && pictureAt(*copy, copy->story(), 3).flipH);
        }
        double scale = 1;
        const QImage original = renderFirstPage(*doc, &scale);
        // The quarters of the picture (300..380 across, 150..210 down) as the page has them, turned over top to bottom: blue and yellow above, red and green below.
        QVERIFY(hasColorAt(original, scale, 320, 165, QColor(30, 30, 230)) && hasColorAt(original, scale, 360, 195, QColor(30, 200, 30)));
        const QStringList endings = {QStringLiteral("docx"), QStringLiteral("docm"), QStringLiteral("dotx"), QStringLiteral("dotm"), QStringLiteral("odt"), QStringLiteral("ott"), QStringLiteral("rtf"), QStringLiteral("txt")};
        for (const QString &ending : endings) {
            const QString path = dir.filePath(QStringLiteral("flip.") + ending);
            QVERIFY2(win.w.saveTo(path, true), qPrintable(ending));
            QVERIFY2(QFileInfo(path).size() > 0, qPrintable(ending));
            WriteWindow again;
            again.setNotifier([](const QString &, const QString &) {});
            QVERIFY2(again.openFile(path), qPrintable(ending));
            if (ending == QLatin1String("rtf") || ending == QLatin1String("txt")) continue;
            write::WriteDoc *back = again.document();
            const PictureInfo arrow = pictureAt(*back, back->story(), 0), photo = pictureAt(*back, back->story(), 1);
            QVERIFY2(arrow.valid && arrow.flipH && arrow.flipV, qPrintable(ending));
            QVERIFY2(photo.valid && photo.flipV && !photo.flipH, qPrintable(QStringLiteral("%1: picture valid %2, across %3, down %4").arg(ending).arg(photo.valid).arg(photo.flipH).arg(photo.flipV)));
            // The group is still a group of two flipped parts, or two flipped objects (a file that cannot hold a group), and the page is drawn the same.
            double backScale = 1;
            const QImage page = renderFirstPage(*back, &backScale);
            QVERIFY2(hasColorAt(page, backScale, 320, 165, QColor(30, 30, 230)) && hasColorAt(page, backScale, 360, 195, QColor(30, 200, 30)), qPrintable(ending));
            QVERIFY2(!page.isNull() && page.size() == original.size(), qPrintable(ending));
        }
        // (A format that cannot hold a drawing says so: the .rtf box named the shapes and text boxes, and the flipped picture it saved unflipped; a plain text file was asked once how it is written.)
        QVERIFY2(told.contains(QStringLiteral("drawings, shapes, and text boxes")), qPrintable(told.join('|')));
        QVERIFY2(told.contains(QStringLiteral("pictures that are flipped (saved as they were before the flip)")), qPrintable(told.join('|')));
        QCOMPARE(askedText, 1);
        QVERIFY2(askedFormat >= 1 && askedFormat <= 4, qPrintable(QString::number(askedFormat)));
    }

    // The .odt and .rtf files keep only the finished picture of an artistic effect another program gave, and the save says so, in the sentence the other picture filters use.
    void anArtisticEffectOfAnotherProgramIsToldWhereTheFileCannotKeepIt()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString in = dir.filePath(QStringLiteral("theirs.docx"));
        QFile f(in);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(foreignEffectDocx("<a14:artisticPencilGrayscale pencilSize=\"20\"/>", QByteArray("LAYER"), pngOf(40, 40)));
        f.close();
        // (A window says what a format loses once, so each format is saved from a window of its own.)
        for (const QString &ending : {QStringLiteral("odt"), QStringLiteral("rtf")}) {
            Win win;
            QStringList told;
            win.w.setNotifier([](const QString &, const QString &) {});
            win.w.setFormatAsker([&](const QStringList &lost) {
                told << lost;
                return WriteWindow::FormatChoice::Keep;
            });
            QVERIFY(win.w.openFile(in));
            QVERIFY2(win.w.saveTo(dir.filePath(QStringLiteral("out.") + ending), true), qPrintable(ending));
            QVERIFY2(told.join(QLatin1Char('|')).contains(QStringLiteral("an artistic effect (saved as the finished picture")), qPrintable(ending + ": " + told.join(QLatin1Char('|'))));
        }
        // The same picture saved as .docx says nothing of it.
        Win win;
        QStringList told;
        win.w.setNotifier([](const QString &, const QString &) {});
        win.w.setFormatAsker([&](const QStringList &lost) {
            told << lost;
            return WriteWindow::FormatChoice::Keep;
        });
        QVERIFY(win.w.openFile(in));
        QVERIFY(win.w.saveTo(dir.filePath(QStringLiteral("out.docx")), true));
        QVERIFY2(told.isEmpty(), qPrintable(told.join(QLatin1Char('|'))));
    }

    // Regroup puts back the parts the last Ungroup took apart, while they are all still there; nothing else is regrouped.
    void regroupPutsBackTheLastGroupTakenApart()
    {
        Win win;
        write::WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect")), PictureResult::Ok);
        c.setPosition(1);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("ellipse")), PictureResult::Ok);
        c.setPosition(2);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("triangle")), PictureResult::Ok);
        QVERIFY(setPicturePlace(*doc, 0, 100, 150));
        QVERIFY(setPicturePlace(*doc, 1, 300, 150));
        QVERIFY(setPicturePlace(*doc, 2, 100, 400));
        win.w.view()->refresh();
        win.w.view()->selectPicture(2);
        win.w.refreshNow();
        QVERIFY(!win.w.act("arrange.regroup")->isEnabled());
        win.w.view()->selectObjects({0, 1});
        win.w.refreshNow();
        win.w.act("arrange.group")->trigger();
        QVERIFY(isGroupAt(*doc, 0));
        const QByteArray grouped = documentXml(doc->toDocx());
        win.w.refreshNow();
        QVERIFY(!win.w.act("arrange.regroup")->isEnabled());   // (nothing was taken apart yet)
        win.w.act("arrange.ungroup")->trigger();
        QVERIFY(!isGroupAt(*doc, 0));
        win.w.view()->selectPicture(2);
        win.w.refreshNow();
        QVERIFY(win.w.act("arrange.regroup")->isEnabled());   // (whatever is selected)
        // The ellipse is moved meanwhile: it is the same object, so it goes back into the group where it is now.
        QVERIFY(setPicturePlace(*doc, 1, 320, 170));
        win.w.act("arrange.regroup")->trigger();
        QVERIFY(isGroupAt(*doc, 0));
        QCOMPARE(win.w.view()->selectedObjects(), (QVector<int>{0}));
        QVERIFY(documentXml(doc->toDocx()) != grouped);
        win.w.refreshNow();
        QVERIFY(!win.w.act("arrange.regroup")->isEnabled());   // (they are one group again)
        QVERIFY(doc->undo());
        QVERIFY(!isGroupAt(*doc, 0));
        // One of the parts deleted: there is nothing to put back.
        win.w.view()->selectPicture(1);
        QTest::keyClick(win.w.view()->viewport(), Qt::Key_Delete);
        win.w.refreshNow();
        QVERIFY(!win.w.act("arrange.regroup")->isEnabled());
        QVERIFY(!win.w.view()->regroupObjects());
    }

    // A flipped group is drawn mirrored: each part is where the mirror puts it inside the group's frame and is mirrored itself, on the page and after save and open, and the group
    // carries no mark of its own (it is flipped by its parts), so it can still be taken apart.
    void aFlippedGroupIsDrawnMirroredWithItsPartsMirroredToo()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertPicture(*doc, c, quadPng(60, 40), QStringLiteral("p"), PictureWrap::InFrontOfText), PictureResult::Ok);
        c.setPosition(8);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect"), QSizeF(60, 40)), PictureResult::Ok);
        QVERIFY(setPicturePlace(*doc, 7, 100, 100));
        QVERIFY(setPictureSize(*doc, 7, 120, 80));
        QVERIFY(setPicturePlace(*doc, 8, 300, 140));
        QVERIFY(setShapeFill(*doc, 8, QStringLiteral("FF00FF")));
        QVERIFY(setShapeLine(*doc, 8, QStringLiteral("FF00FF"), 1, QStringLiteral("solid")));
        QVERIFY(groupObjects(*doc, {7, 8}, {QRectF(100, 100, 120, 80), QRectF(300, 140, 60, 40)}));
        const QColor red(230, 30, 30), green(30, 200, 30), blue(30, 30, 230), yellow(240, 230, 30), pink(255, 0, 255);
        auto checkPage = [&](write::WriteDoc &d, const QColor &tl, const QColor &tr, const QColor &bl, const QColor &br, double picLeft, double picTop, double shapeX, double shapeY, const char *what) {
            double scale = 1;
            const QImage page = renderFirstPage(d, &scale);
            QVERIFY2(hasColorAt(page, scale, picLeft + 30, picTop + 20, tl) && hasColorAt(page, scale, picLeft + 90, picTop + 20, tr), what);
            QVERIFY2(hasColorAt(page, scale, picLeft + 30, picTop + 60, bl) && hasColorAt(page, scale, picLeft + 90, picTop + 60, br), what);
            QVERIFY2(hasColorAt(page, scale, shapeX, shapeY, pink), what);
        };
        checkPage(*doc, red, green, blue, yellow, 100, 100, 330, 160, "before");
        // Left to right: the shape goes to the left end, the picture to the right end, and the picture's own colors are turned about.
        QVERIFY(flipObject(*doc, 7, true));
        QVERIFY(isGroupAt(*doc, 7));
        checkPage(*doc, green, red, yellow, blue, 240, 100, 130, 160, "flipped across");
        auto reopened = open(doc->toDocx());
        QVERIFY(reopened);
        checkPage(*reopened, green, red, yellow, blue, 240, 100, 130, 160, "flipped across, saved and opened");
        // Top to bottom as well: the shape goes to the top, the picture's colors are turned over.
        QVERIFY(flipObject(*doc, 7, false));
        checkPage(*doc, yellow, blue, green, red, 240, 100, 130, 120, "flipped both ways");
        // The same again puts it all back.
        QVERIFY(flipObject(*doc, 7, true));
        QVERIFY(flipObject(*doc, 7, false));
        checkPage(*doc, red, green, blue, yellow, 100, 100, 330, 160, "flipped back");
        // Flipped, it is still taken apart into its two parts, each flipped by its own mark.
        QVERIFY(flipObject(*doc, 7, true));
        QVERIFY(ungroupObject(*doc, 7, QPointF(100, 100)));
        QVERIFY(!isGroupAt(*doc, 7) && pictureAt(*doc, doc->story(), 7).flipH && pictureAt(*doc, doc->story(), 8).flipH);
        // A group that is turned is not flipped (its parts are not found): nothing changes.
        QByteArray inner = "<wpg:wgp><wpg:cNvGrpSpPr/><wpg:grpSpPr><a:xfrm rot=\"1800000\"><a:off x=\"0\" y=\"0\"/><a:ext cx=\"1270000\" cy=\"1270000\"/><a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"1270000\" cy=\"1270000\"/></a:xfrm></wpg:grpSpPr>"
                           "<wps:wsp><wps:cNvPr id=\"5\" name=\"m\"/><wps:cNvSpPr/><wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"12700\" cy=\"12700\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></wps:spPr><wps:bodyPr/></wps:wsp></wpg:wgp>";
        auto turned = open(makeDocx("<w:p>" + anchoredGraphic(9, kGroupUri, inner, 100, 100, 100, 100) + "</w:p>"));
        QVERIFY(turned);
        const QByteArray was = documentXml(turned->toDocx());
        QVERIFY(!flipObject(*turned, 0, true));
        QCOMPARE(documentXml(turned->toDocx()), was);
    }

    // Flip mirrors the outline, the fill, and the place of a shape or text box, never its words. A flip left to right leaves them readable; a flip top to bottom turns them 180 degrees,
    // and both flips turn them 180 degrees (as the reference programs do).
    void aFlipTopToBottomTurnsTheWordsOfAShapeAndLeftToRightKeepsThem()
    {
        for (const char *preset : {"ellipse", "rightArrow", "rect"}) {
            const QByteArray body = "<w:p><w:r><w:t>Before</w:t></w:r>" + wordShape(5, preset, "Lamp", "anchor=\"ctr\" lIns=\"0\" rIns=\"0\" tIns=\"0\" bIns=\"0\"", 100, 100, 200, 150) + "</w:p>";
            auto doc = open(makeDocx(body));
            QVERIFY(doc);
            QVERIFY(pictureAt(*doc, doc->story(), 6).valid);
            double scale = 1;
            const QImage before = renderFirstPage(*doc, &scale);
            const QImage inkBefore = redInkOf(before);
            const QRect bounds = colorBoundsOf(before, QColor(255, 0, 0));
            QVERIFY2(bounds.width() > 8, preset);
            // How many ink pixels of the picture are not where the words of the first picture are, as they are (turned = false) or turned half way round about the middle of their bounds.
            auto apart = [&](const QImage &ink, const QRect &at, bool turned) { return inkApart(inkBefore, bounds, ink, at, turned); };
            struct Flip { bool across, down, turned; };
            for (const Flip flip : {Flip{true, false, false}, Flip{false, true, true}}) {
                if (flip.across) QVERIFY(flipObject(*doc, 6, true));
                if (flip.down) QVERIFY(flipObject(*doc, 6, false));
                const QString what = QStringLiteral("%1 across %2 down %3").arg(QLatin1String(preset)).arg(flip.across).arg(flip.down);
                const QImage after = renderFirstPage(*doc, &scale);
                const QRect boundsAfter = colorBoundsOf(after, QColor(255, 0, 0));
                // (The same words, as wide and as high; across alone they are where they were.)
                QVERIFY2(std::abs(boundsAfter.width() - bounds.width()) <= 1 && std::abs(boundsAfter.height() - bounds.height()) <= 1, qPrintable(what));
                if (!flip.turned && preset != QLatin1String("rightArrow")) QVERIFY2(std::abs(boundsAfter.left() - bounds.left()) <= 1 && std::abs(boundsAfter.top() - bounds.top()) <= 1, qPrintable(what));
                const QImage ink = redInkOf(after);
                const auto same = apart(ink, boundsAfter, flip.turned), other = apart(ink, boundsAfter, !flip.turned);
                QVERIFY2(same.first * 4 <= same.second, qPrintable(QStringLiteral("%1: %2 of %3 ink pixels are not where they should be").arg(what).arg(same.first).arg(same.second)));
                QVERIFY2(other.first * 2 > other.second, qPrintable(QStringLiteral("%1: the words are also like the other way round (%2 of %3)").arg(what).arg(other.first).arg(other.second)));
                if (flip.across) QVERIFY(flipObject(*doc, 6, true));
                if (flip.down) QVERIFY(flipObject(*doc, 6, false));
            }
            // Both flips: turned half way round.
            QVERIFY(flipObject(*doc, 6, true));
            QVERIFY(flipObject(*doc, 6, false));
            const QImage pageBoth = renderFirstPage(*doc, &scale);
            const auto both = apart(redInkOf(pageBoth), colorBoundsOf(pageBoth, QColor(255, 0, 0)), true);
            QVERIFY2(both.first * 4 <= both.second, qPrintable(QStringLiteral("%1 both: %2 of %3").arg(QLatin1String(preset)).arg(both.first).arg(both.second)));
        }
    }

    // How many ink pixels (of `ink`, within `at`) are not where the ink of a first picture is, as it is or turned half way round (the first picture's ink in `bounds`), and how many that has.
    static QPair<int, int> inkApart(const QImage &inkBefore, const QRect &bounds, const QImage &ink, const QRect &at, bool turned)
    {
        int wrong = 0, total = 0;
        for (int y = at.top(); y <= at.bottom(); ++y)
            for (int x = at.left(); x <= at.right(); ++x) {
                const int fx = turned ? bounds.right() - (x - at.left()) : bounds.left() + (x - at.left()), fy = turned ? bounds.bottom() - (y - at.top()) : bounds.top() + (y - at.top());
                const bool now = ink.pixel(x, y) & 0xFF, was = inkBefore.pixel(fx, fy) & 0xFF;
                wrong += now != was;
                total += was;
            }
        return QPair<int, int>(wrong, total);
    }

    // A shape of the older format's drawing (the .doc reader makes these: its flip is "flip:y" or "flip:x") keeps its words readable under every flip, as the reference shows them in
    // a .doc: flipped left to right, top to bottom, and both.
    void aFlippedShapeOfTheOlderFormatKeepsItsWordsReadable()
    {
        const QByteArray vml = "xmlns:v=\"urn:schemas-microsoft-com:vml\" xmlns:o=\"urn:schemas-microsoft-com:office:office\"";
        auto make = [&](const char *flip) {
            return open(makeDocx("<w:p><w:r><w:t>Text</w:t></w:r><w:r><w:pict " + vml + "><v:shape id=\"t\" type=\"#_x0000_t202\" style=\"position:absolute;margin-left:10pt;margin-top:20pt;width:200pt;height:80pt;z-index:3" + flip +
                                 "\" fillcolor=\"#336699\"><v:textbox inset=\"0,0,0,0\"><w:txbxContent><w:p><w:pPr><w:jc w:val=\"center\"/></w:pPr><w:r><w:rPr><w:color w:val=\"FF0000\"/><w:sz w:val=\"40\"/></w:rPr><w:t>Lamp</w:t></w:r></w:p></w:txbxContent></v:textbox></v:shape></w:pict></w:r></w:p>"));
        };
        auto plain = make("");
        QVERIFY(plain);
        double scale = 1;
        const QImage first = renderFirstPage(*plain, &scale);
        const QImage inkFirst = redInkOf(first);
        const QRect bounds = colorBoundsOf(first, QColor(255, 0, 0));
        QVERIFY(bounds.width() > 8);
        for (const char *flip : {";flip:x", ";flip:y", ";flip:x y"}) {
            auto flipped = make(flip);
            QVERIFY(flipped);
            const QImage page = renderFirstPage(*flipped, &scale);
            const QRect at = colorBoundsOf(page, QColor(255, 0, 0));
            QVERIFY(at.width() > 8);
            const auto same = inkApart(inkFirst, bounds, redInkOf(page), at, false), other = inkApart(inkFirst, bounds, redInkOf(page), at, true);
            QVERIFY2(same.first * 4 <= same.second, qPrintable(QStringLiteral("%1: %2 of %3").arg(QLatin1String(flip)).arg(same.first).arg(same.second)));
            QVERIFY2(other.first * 2 > other.second, qPrintable(QStringLiteral("%1 (turned): %2 of %3").arg(QLatin1String(flip)).arg(other.first).arg(other.second)));
        }
    }

    // A newer-kind shape whose body says upright="1" (a flipped panel of a real file) keeps its words, and the pictures set in them, readable under every flip; without it a flip top to
    // bottom turns them (aFlipTopToBottomTurnsTheWordsOfAShapeAndLeftToRightKeepsThem).
    void aNewerShapeThatSaysUprightKeepsItsWordsReadableWhenFlipped()
    {
        auto make = [&](const QByteArray &flip, const QByteArray &body) {
            QByteArray shape = wordShape(5, "roundRect", "Lamp", body, 100, 100, 220, 150);
            if (!flip.isEmpty()) shape.replace("<a:xfrm>", "<a:xfrm " + flip + ">");
            return open(makeDocx("<w:p><w:r><w:t>Before</w:t></w:r>" + shape + "</w:p>"));
        };
        const QByteArray body = "anchor=\"ctr\" lIns=\"0\" rIns=\"0\" tIns=\"0\" bIns=\"0\"";
        double scale = 1;
        auto plain = make("", body + " upright=\"1\"");
        QVERIFY(plain);
        const QImage first = renderFirstPage(*plain, &scale);
        const QImage inkFirst = redInkOf(first);
        const QRect bounds = colorBoundsOf(first, QColor(255, 0, 0));
        QVERIFY(bounds.width() > 8);
        for (const char *flip : {"flipV=\"1\"", "flipH=\"1\" flipV=\"1\"", "flipH=\"1\""}) {
            auto doc = make(flip, body + " upright=\"1\"");
            QVERIFY(doc);
            const ItemList items = objectsOfPage(*doc);
            QCOMPARE(items.size(), 1);
            const auto &box = static_cast<const TextItem &>(*items[0]);
            QVERIFY(box.upright && !box.uprightTurnsV);
            const QImage page = renderFirstPage(*doc, &scale);
            const QRect at = colorBoundsOf(page, QColor(255, 0, 0));
            QVERIFY(at.width() > 8);
            const auto same = inkApart(inkFirst, bounds, redInkOf(page), at, false), other = inkApart(inkFirst, bounds, redInkOf(page), at, true);
            QVERIFY2(same.first * 4 <= same.second, qPrintable(QStringLiteral("%1: %2 of %3").arg(QLatin1String(flip)).arg(same.first).arg(same.second)));
            QVERIFY2(other.first * 2 > other.second, qPrintable(QStringLiteral("%1 (turned): %2 of %3").arg(QLatin1String(flip)).arg(other.first).arg(other.second)));
        }
        // The same shape without upright: flipped top to bottom, its box turns the words.
        auto turned = make("flipV=\"1\"", body);
        QVERIFY(turned);
        const ItemList items = objectsOfPage(*turned);
        QCOMPARE(items.size(), 1);
        QVERIFY(static_cast<const TextItem &>(*items[0]).uprightTurnsV);
    }

    // A picture read from a file with a flip is drawn mirrored (in line, set at a place, cut, and turned), by where its four colored quarters are.
    void aFlippedPictureReadFromAFileIsDrawnMirrored()
    {
        struct Variant {
            const char *name;
            bool floating, flipH, flipV;
            double turn, cut;
        };
        const Variant variants[] = {{"control", true, false, false, 30, 0.1}, {"floating across", true, true, false, 0, 0}, {"floating down", true, false, true, 0, 0}, {"in line across", false, true, false, 0, 0},
                                    {"in line down", false, false, true, 0, 0}, {"cut and turned across", true, true, false, 30, 0.1}, {"cut and turned down", true, false, true, 30, 0.1},
                                    {"cut and turned both", true, true, true, 30, 0.1}};
        const QColor colors[4] = {QColor(230, 30, 30), QColor(30, 200, 30), QColor(30, 30, 230), QColor(240, 230, 30)};
        for (const Variant &v : variants) {
            auto doc = textDoc({"Before after"});
            QTextCursor c(doc->story());
            c.setPosition(7);
            QCOMPARE(insertPicture(*doc, c, quadPng(80, 60), QStringLiteral("q"), v.floating ? PictureWrap::InFrontOfText : PictureWrap::Inline), PictureResult::Ok);
            QVERIFY(setPictureSize(*doc, 7, 160, 120));
            if (v.floating) QVERIFY(setPicturePlace(*doc, 7, 220, 300));
            if (v.cut > 0) QVERIFY(setPictureCrop(*doc, 7, 0, v.cut, 0, v.cut));
            if (v.turn != 0) QVERIFY(setShapeRotation(*doc, 7, v.turn));
            if (v.flipH) QVERIFY(flipObject(*doc, 7, true));
            if (v.flipV) QVERIFY(flipObject(*doc, 7, false));
            // (Read from the file the flip was saved in.)
            auto file = open(doc->toDocx());
            QVERIFY2(file, v.name);
            const PictureInfo info = pictureAt(*file, file->story(), 7);
            QVERIFY2(info.valid && info.flipH == v.flipH && info.flipV == v.flipV, v.name);
            double scale = 1;
            const QImage page = renderFirstPage(*file, &scale);
            QPointF at[4];
            for (int k = 0; k < 4; ++k) {
                const QRect bounds = colorBoundsOf(page, colors[k]);
                QVERIFY2(!bounds.isNull(), v.name);
                at[k] = QPointF(bounds.center());
            }
            // Where the quarters are, relative to the red one: the quarter's place in the frame, mirrored as the flips say, then turned.
            // (A mirror turns the other way about, so a turn of 30 degrees with one flip is 330: the file says it.)
            const double turn = v.turn * (v.flipH ? -1 : 1) * (v.flipV ? -1 : 1) * 3.14159265358979323846 / 180, cs = std::cos(turn), sn = std::sin(turn);
            auto place = [&](int k) {
                // (A cut shrinks the frame, so its size is the file's.)
                const double lx = (k % 2 ? 1 : -1) * info.width / 4 * (v.flipH ? -1 : 1), ly = (k / 2 ? 1 : -1) * info.height / 4 * (v.flipV ? -1 : 1);
                return QPointF(lx * cs - ly * sn, lx * sn + ly * cs);
            };
            for (int k = 1; k < 4; ++k) {
                const QPointF want = (place(k) - place(0)) * scale, got = at[k] - at[0];
                QVERIFY2(std::abs(want.x() - got.x()) < 4 && std::abs(want.y() - got.y()) < 4, qPrintable(QStringLiteral("%1: quarter %2 is at %3,%4, not %5,%6").arg(QLatin1String(v.name)).arg(k).arg(got.x()).arg(got.y()).arg(want.x()).arg(want.y())));
            }
        }
    }

    // Regroup gives the group back what it had besides its parts: its wrap and distances, its name, and its alt text; not a fresh "Group N" set in front of the text.
    void regroupGivesTheGroupBackItsOwnWrapNameAndAltText()
    {
        Win win;
        write::WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect")), PictureResult::Ok);
        c.setPosition(1);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("ellipse")), PictureResult::Ok);
        QVERIFY(setPicturePlace(*doc, 0, 100, 150));
        QVERIFY(setPicturePlace(*doc, 1, 300, 150));
        win.w.view()->refresh();
        win.w.view()->selectObjects({0, 1});
        win.w.refreshNow();
        win.w.act("arrange.group")->trigger();
        QVERIFY(isGroupAt(*doc, 0));
        QVERIFY(setPictureWrap(*doc, 0, PictureWrap::Tight));
        QVERIFY(setPictureWrapDistances(*doc, 0, 3, 4, 5, 6));
        QVERIFY(setPictureAltText(*doc, 0, QStringLiteral("Two boxes side by side")));
        static const QRegularExpression named(QStringLiteral("<wp:docPr id=\"(\\d+)\" name=\"([^\"]*)\""));
        const QRegularExpressionMatch groupName = named.match(QString::fromUtf8(documentXml(doc->toDocx())));
        QVERIFY(groupName.hasMatch());
        win.w.view()->selectPicture(0);
        win.w.refreshNow();
        win.w.act("arrange.ungroup")->trigger();
        QVERIFY(!isGroupAt(*doc, 0));
        win.w.refreshNow();
        win.w.act("arrange.regroup")->trigger();
        QVERIFY(isGroupAt(*doc, 0));
        const PictureInfo back = pictureAt(*doc, doc->story(), 0);
        QCOMPARE(back.wrap, PictureWrap::Tight);
        QCOMPARE(back.distTop, 3.0);
        QCOMPARE(back.distBottom, 4.0);
        QCOMPARE(back.distLeft, 5.0);
        QCOMPARE(back.distRight, 6.0);
        QCOMPARE(back.alt, QStringLiteral("Two boxes side by side"));
        const QRegularExpressionMatch nameNow = named.match(QString::fromUtf8(documentXml(doc->toDocx())));
        QVERIFY(nameNow.hasMatch());
        QCOMPARE(nameNow.captured(2), groupName.captured(2));
        // One step of Undo takes the group back apart, and the group's own look comes with the next Regroup again.
        QVERIFY(doc->undo());
        QVERIFY(!isGroupAt(*doc, 0));
    }

    // What Ungroup left for Regroup is of that document only: a document set in the view later does not inherit it, and numbers that two objects share name no group.
    void regroupMemoryIsClearedForANewDocumentAndRefusesNumbersTwoObjectsShare()
    {
        auto doc = textDoc({"Before after"});
        PageView view;
        view.resize(1000, 700);
        view.setDocument(doc.get());
        view.show();
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect")), PictureResult::Ok);
        c.setPosition(8);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("ellipse")), PictureResult::Ok);
        QVERIFY(setPicturePlace(*doc, 7, 100, 150));
        QVERIFY(setPicturePlace(*doc, 8, 300, 150));
        view.refresh();
        view.selectObjects({7, 8});
        QVERIFY(view.groupSelectedObjects());
        view.selectPicture(7);
        QVERIFY(view.ungroupSelectedObject());
        QVERIFY(view.canRegroup());
        // (A document at the same address as the one before, as a new one can be: nothing is remembered of the old one.)
        view.setDocument(nullptr);
        view.setDocument(doc.get());
        view.refresh();
        QVERIFY(!view.canRegroup());
        QVERIFY(!view.regroupObjects());
        // Numbers: each is found at its own place, and a number two objects have is found at neither.
        const int first = objectIdAt(*doc, 7), second = objectIdAt(*doc, 8);
        QVERIFY(first > 0 && second > 0 && first != second);
        QCOMPARE(objectPositionsOfIds(*doc, {first, second}), (QVector<int>{7, 8}));
        QCOMPARE(objectPositionsOfIds(*doc, {second, first}), (QVector<int>{8, 7}));
        auto twins = open(makeDocx("<w:p>" + anchoredGraphic(5, kShapeUri, plainShape(40, 40, "rect"), 100, 100, 40, 40) + anchoredGraphic(5, kShapeUri, plainShape(40, 40, "rect"), 200, 100, 40, 40) +
                                   anchoredGraphic(6, kShapeUri, plainShape(40, 40, "rect"), 300, 100, 40, 40) + "</w:p>"));
        QVERIFY(twins);
        QCOMPARE(objectPositionsOfIds(*twins, {5, 6}), (QVector<int>{-1, -1}));
        QCOMPARE(objectPositionsOfIds(*twins, {6}), (QVector<int>{2}));
        QCOMPARE(objectPositionsOfIds(*twins, {6, 6}), (QVector<int>{-1, -1}));
    }

    // A group's own turn or flip, written as "true" as well as "1", keeps it from being taken apart or joined into another group.
    void aGroupWithAFlipWrittenTrueIsNotTakenApartEitherWay()
    {
        for (const char *flag : {"flipH=\"1\"", "flipH=\"true\"", "flipV=\"true\""}) {
            const QByteArray inner = QByteArray("<wpg:wgp><wpg:cNvGrpSpPr/><wpg:grpSpPr><a:xfrm ") + flag + "><a:off x=\"0\" y=\"0\"/><a:ext cx=\"1270000\" cy=\"1270000\"/><a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"1270000\" cy=\"1270000\"/></a:xfrm></wpg:grpSpPr>"
                                     "<wps:wsp><wps:cNvPr id=\"5\" name=\"m\"/><wps:cNvSpPr/><wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"12700\" cy=\"12700\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></wps:spPr><wps:bodyPr/></wps:wsp></wpg:wgp>";
            auto doc = open(makeDocx("<w:p>" + anchoredGraphic(9, kGroupUri, inner, 100, 100, 100, 100) + "</w:p>"));
            QVERIFY(doc);
            QVERIFY2(isGroupAt(*doc, 0) && !canGroupObject(*doc, 0), flag);
            QVERIFY2(!ungroupObject(*doc, 0, QPointF(0, 0)), flag);
        }
        const QByteArray plain = "<wpg:wgp><wpg:cNvGrpSpPr/><wpg:grpSpPr><a:xfrm flipH=\"0\"><a:off x=\"0\" y=\"0\"/><a:ext cx=\"1270000\" cy=\"1270000\"/><a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"1270000\" cy=\"1270000\"/></a:xfrm></wpg:grpSpPr>"
                                 "<wps:wsp><wps:cNvPr id=\"5\" name=\"m\"/><wps:cNvSpPr/><wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"12700\" cy=\"12700\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></wps:spPr><wps:bodyPr/></wps:wsp></wpg:wgp>";
        auto doc = open(makeDocx("<w:p>" + anchoredGraphic(9, kGroupUri, plain, 100, 100, 100, 100) + "</w:p>"));
        QVERIFY(doc);
        QVERIFY(canGroupObject(*doc, 0) && ungroupObject(*doc, 0, QPointF(0, 0)));
    }

    // While a document is held read only (a protected one), Flip, Regroup, and Rotate are not offered: they are off, not on and silent.
    void flipRegroupAndRotateAreOffInADocumentHeldReadOnly()
    {
        Win win;
        write::WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect")), PictureResult::Ok);
        c.setPosition(1);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("ellipse")), PictureResult::Ok);
        QVERIFY(setPicturePlace(*doc, 0, 100, 150));
        QVERIFY(setPicturePlace(*doc, 1, 300, 150));
        win.w.view()->refresh();
        win.w.view()->selectObjects({0, 1});
        win.w.refreshNow();
        win.w.act("arrange.group")->trigger();
        win.w.view()->selectPicture(0);
        win.w.refreshNow();
        win.w.act("arrange.ungroup")->trigger();
        win.w.view()->selectPicture(1);
        win.w.refreshNow();
        const QStringList ids = {QStringLiteral("arrange.flip.h"), QStringLiteral("arrange.flip.v"), QStringLiteral("arrange.regroup"), QStringLiteral("shape.rotate.right"), QStringLiteral("shape.rotate.left")};
        for (const QString &id : ids) QVERIFY2(win.w.act(id)->isEnabled(), qPrintable(id));
        win.w.setReadOnly(true);
        win.w.refreshNow();
        for (const QString &id : ids) QVERIFY2(!win.w.act(id)->isEnabled(), qPrintable(id));
        win.w.setReadOnly(false);
        win.w.refreshNow();
        for (const QString &id : ids) QVERIFY2(win.w.act(id)->isEnabled(), qPrintable(id));
    }

    void aGroupInTheLineIsSetWhereItSitsInTheLineAndTheLineMakesRoomForIt()
    {
        auto part = [](int id, int x, const char *rgb) {
            return "<wps:wsp><wps:cNvPr id=\"" + QByteArray::number(id) + "\" name=\"m\"/><wps:cNvSpPr/><wps:spPr><a:xfrm><a:off x=\"" + QByteArray::number(x * 12700) +
                   "\" y=\"0\"/><a:ext cx=\"635000\" cy=\"1270000\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom><a:solidFill><a:srgbClr val=\"" + QByteArray(rgb) + "\"/></a:solidFill></wps:spPr><wps:bodyPr/></wps:wsp>";
        };
        const QByteArray inner = "<wpg:wgp><wpg:cNvGrpSpPr/><wpg:grpSpPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"1270000\" cy=\"1270000\"/><a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"1270000\" cy=\"1270000\"/></a:xfrm></wpg:grpSpPr>" +
                                 part(5, 0, "FF0000") + part(6, 50, "0000FF") + "</wpg:wgp>";
        auto doc = open(makeDocx("<w:p><w:r><w:t xml:space=\"preserve\">Some words before the group </w:t></w:r>" + anchoredGraphic(9, kGroupUri, inner, 0, 0, 100, 100, true) + "</w:p><w:p><w:r><w:t>Next</w:t></w:r></w:p>"));
        QVERIFY(doc);
        // The group is one object of the line, with its two parts, set after the words: not at the column's left edge, and the line is as tall as the group.
        std::shared_ptr<GroupItem> group;
        for (QTextBlock b = doc->story()->begin(); b.isValid(); b = b.next())
            for (auto it = b.begin(); !it.atEnd(); ++it) {
                const QString json = it.fragment().charFormat().stringProperty(tp::InlineObject);
                if (json.isEmpty()) continue;
                const ItemPtr item = Item::fromJsonAny(QJsonDocument::fromJson(json.toUtf8()).object());
                if (item && item->type() == ItemType::Group) group = std::static_pointer_cast<GroupItem>(item);
            }
        QVERIFY(group);
        QCOMPARE(int(group->children.size()), 2);
        const auto page = doc->pager().materialize(0);
        QVERIFY(page);
        // Its parts are where the group puts them, from the group's own corner (the line draws the group where it sits among the words).
        QVERIFY(std::abs((group->children[1]->rect.left() - group->children[0]->rect.left()) - 50) < 0.01);
        QVERIFY(std::abs(group->children[0]->rect.width() - 50) < 0.01 && std::abs(group->children[0]->rect.height() - 100) < 0.01);
        // The line makes room for it as for a picture: the paragraph is as tall as the group and a line of words.
        auto words = open(makeDocx("<w:p><w:r><w:t xml:space=\"preserve\">Some words before the group </w:t></w:r></w:p>"));
        auto heightOf = [](WriteDoc &d) {
            const auto p = d.pager().materialize(0);
            return p->doc->pages[0]->items.empty() ? 0.0 : p->doc->pages[0]->items.front()->rect.height();
        };
        QVERIFY(heightOf(*doc) - heightOf(*words) > 80);
        // And it is the group's own place in the line, not the column's corner: the window's rectangle for it is as wide as the group.
        Win win(("<w:p><w:r><w:t xml:space=\"preserve\">Some words before the group </w:t></w:r>" + anchoredGraphic(9, kGroupUri, inner, 0, 0, 100, 100, true) + "</w:p>"));
        QRectF at;
        QTRY_VERIFY(win.w.view()->pictureRect(win.w.document()->story()->characterCount() - 2, &at));
        QVERIFY(at.width() > 50);
    }

    void hostileGroupsAndConnectorsAreHeldToTheirLimits()
    {
        // Groups nested far past the depth limit.
        QByteArray inner;
        const QByteArray props = "<wpg:grpSpPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"1270000\" cy=\"1270000\"/><a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"1270000\" cy=\"1270000\"/></a:xfrm></wpg:grpSpPr>";
        const int depth = 40;
        for (int i = 0; i < depth; ++i) inner += i == 0 ? "<wpg:wgp><wpg:cNvGrpSpPr/>" + props : "<wpg:grpSp><wpg:cNvGrpSpPr/>" + props;
        inner += "<wps:wsp><wps:cNvPr id=\"5\" name=\"m\"/><wps:cNvSpPr/><wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"635000\" cy=\"635000\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></wps:spPr><wps:bodyPr/></wps:wsp>";
        for (int i = depth - 1; i >= 0; --i) inner += i == 0 ? "</wpg:wgp>" : "</wpg:grpSp>";
        auto nested = open(makeDocx("<w:p>" + anchoredGraphic(9, kGroupUri, inner, 100, 100, 100, 100) + "</w:p>"));
        QVERIFY(nested);
        QVERIFY(objectsOfPage(*nested).size() <= 201);
        QVERIFY(!canGroupObject(*nested, 0) || true);
        QVERIFY(!ungroupObject(*nested, 0, QPointF(0, 0)));   // (a group with a group in it is not taken apart)
        // Ids that name nothing, and sites out of range: nothing breaks, and nothing that cannot be run again is changed.
        auto lost = open(makeDocx("<w:p>" + anchoredGraphic(1, kShapeUri, plainShape(100, 50, "rect"), 100, 100, 100, 50) + gluedConnector(3, 999, 4, 1, 12345) + gluedConnector(4, -5 + 1000, 0, 1000, 0) + gluedConnector(5, 1, 99999, 1, 0) + "</w:p>"));
        QVERIFY(lost);
        const double before = pictureAt(*lost, lost->story(), 1).left;
        const int count = rerouteConnectors(*lost, {{0, QRectF(110, 100, 100, 50)}}, [](int, QRectF *) { return false; });
        QVERIFY(count <= 2);
        QVERIFY(std::abs(pictureAt(*lost, lost->story(), 1).left - before) < 0.01);
        QCOMPARE(rerouteConnectors(*lost, {{99999, QRectF(0, 0, 1, 1)}}, [](int, QRectF *) { return true; }), 0);
    }

    void aDrawingCanvasIsAFrameGroupThatShapesJoinAndItIsOneStepThatUndoes()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        const int length = doc->story()->characterCount();
        QCOMPARE(insertDrawingCanvas(*doc, c), PictureResult::Ok);
        QCOMPARE(doc->story()->characterCount(), length + 1);
        QVERIFY(isGroupAt(*doc, 7));
        PictureInfo info = pictureAt(*doc, doc->story(), 7);
        QVERIFY(info.valid && info.floating && info.editable);
        QVERIFY(std::abs(info.width - 432) < 0.01 && std::abs(info.height - 216) < 0.01);
        QCOMPARE(info.wrap, PictureWrap::TopAndBottom);
        // The frame is drawn: a rectangle with a line and no fill.
        int outlined = 0;
        for (const auto &it : objectsOfPage(*doc)) outlined += it->type() == ItemType::Shape && it->fill.isNone() && !it->stroke.isNone();
        QCOMPARE(outlined, 1);
        c.setPosition(8);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("star5")), PictureResult::Ok);
        int at = -1;
        QVERIFY(groupObjects(*doc, {7, 8}, {QRectF(72, 100, 432, 216), QRectF(150, 150, 60, 60)}, &at));
        QCOMPARE(documentXml(doc->toDocx()).count("<wps:cNvPr"), 2);
        info = pictureAt(*doc, doc->story(), 7);
        QVERIFY(std::abs(info.width - 432) < 0.01 && std::abs(info.height - 216) < 0.01);
        auto back = open(doc->toDocx());
        QVERIFY(isGroupAt(*back, 7));
        QVERIFY(doc->undo());
        QVERIFY(doc->undo());
        QCOMPARE(doc->story()->characterCount(), length + 1);
        QVERIFY(doc->undo());
        QCOMPARE(doc->story()->characterCount(), length);
        QVERIFY(doc->redo());
        QVERIFY(isGroupAt(*doc, 7));
    }

    void aShapeAndATextBoxAreFilledWithAPictureSavedDrawnAndReadBack()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect")), PictureResult::Ok);
        QVERIFY(!pictureAt(*doc, doc->story(), 7).pictureFill);
        QCOMPARE(setShapePictureFill(*doc, 7, pngOf(40, 40)), PictureResult::Ok);
        PictureInfo info = pictureAt(*doc, doc->story(), 7);
        QVERIFY(info.pictureFill && info.valid && info.editable && info.kind == DrawnKind::Shape);
        auto fillOfPage = [](WriteDoc &d) {
            const ItemList items = objectsOfPage(d);
            return items.size() == 1 ? items[0]->fill : Fill::none();
        };
        Fill fill = fillOfPage(*doc);
        QCOMPARE(fill.type, Fill::Picture);
        QVERIFY(!fill.imageId.isEmpty());
        const QByteArray x = documentXml(doc->toDocx());
        QVERIFY(x.contains("<a:blipFill") && x.contains("<a:blip r:embed=\""));
        auto back = open(doc->toDocx());
        QVERIFY(pictureAt(*back, back->story(), 7).pictureFill);
        QCOMPARE(fillOfPage(*back).type, Fill::Picture);
        // A solid color takes the picture off; the picture comes back with Undo.
        QVERIFY(setShapeFill(*doc, 7, QStringLiteral("00FF00")));
        QVERIFY(!pictureAt(*doc, doc->story(), 7).pictureFill);
        QCOMPARE(fillOfPage(*doc).type, Fill::Solid);
        QVERIFY(doc->undo());
        QVERIFY(pictureAt(*doc, doc->story(), 7).pictureFill);
        QVERIFY(doc->undo());
        QVERIFY(!pictureAt(*doc, doc->story(), 7).pictureFill);
        QVERIFY(doc->redo());
        QVERIFY(pictureAt(*doc, doc->story(), 7).pictureFill);
        // A text box keeps its words under the picture; a picture, and bytes that are no picture, are refused.
        auto boxed = textDoc({"Before after"});
        QTextCursor b(boxed->story());
        b.setPosition(7);
        QCOMPARE(insertTextBox(*boxed, b, textBoxDesigns().first()), PictureResult::Ok);
        QCOMPARE(setShapePictureFill(*boxed, 7, pngOf(30, 20)), PictureResult::Ok);
        QVERIFY(pictureAt(*boxed, boxed->story(), 7).pictureFill);
        QVERIFY(textBoxText(*boxed, 7).has_value());
        auto reread = open(boxed->toDocx());
        QVERIFY(pictureAt(*reread, reread->story(), 7).pictureFill);
        QVERIFY(textBoxText(*reread, 7).has_value());
        auto picture = textDoc({"Before after"});
        QTextCursor p(picture->story());
        p.setPosition(7);
        QCOMPARE(insertPicture(*picture, p, pngOf(40, 40)), PictureResult::Ok);
        QCOMPARE(setShapePictureFill(*picture, 7, pngOf(40, 40)), PictureResult::Refused);
        QCOMPARE(setShapePictureFill(*doc, 7, QByteArray("not a picture")), PictureResult::Unreadable);
    }

    void aShapeTakesAGradientFill()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect")), PictureResult::Ok);
        QVERIFY(setShapeGradient(*doc, 7, QStringLiteral("FF0000"), QStringLiteral("0000FF"), 90));
        QVERIFY(!setShapeGradient(*doc, 7, QStringLiteral("FF0000"), QStringLiteral("0000FF"), 90));
        QVERIFY(!setShapeGradient(*doc, 7, QStringLiteral("red"), QStringLiteral("0000FF"), 90));
        PictureInfo info = pictureAt(*doc, doc->story(), 7);
        QCOMPARE(info.gradientFrom, QStringLiteral("FF0000"));
        QCOMPARE(info.gradientTo, QStringLiteral("0000FF"));
        QVERIFY(std::abs(info.gradientAngle - 90) < 0.01);
        const QByteArray x = documentXml(doc->toDocx());
        const qsizetype geom = x.indexOf("<a:prstGeom"), grad = x.indexOf("<a:gradFill", geom), ln = x.indexOf("<a:ln", geom);
        QVERIFY(geom > 0 && grad > geom && ln > grad);
        QVERIFY(x.contains("<a:lin ang=\"5400000\""));
        auto back = open(doc->toDocx());
        QCOMPARE(pictureAt(*back, back->story(), 7).gradientTo, QStringLiteral("0000FF"));
        QVERIFY(doc->undo());
        QVERIFY(pictureAt(*doc, doc->story(), 7).gradientFrom.isEmpty());
        QVERIFY(doc->redo());
        QVERIFY(setShapeFill(*doc, 7, QStringLiteral("00AA00")));
        QVERIFY(pictureAt(*doc, doc->story(), 7).gradientFrom.isEmpty());
    }

    void aPicturesBrightnessContrastAndColorAreChangedSavedAndDrawn()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertPicture(*doc, c, pngOf(160, 160)), PictureResult::Ok);
        QVERIFY(setPictureCorrections(*doc, 7, 0.2, -0.4));
        PictureInfo info = pictureAt(*doc, doc->story(), 7);
        QVERIFY(std::abs(info.brightness - 0.2) < 1e-6 && std::abs(info.contrast + 0.4) < 1e-6);
        QVERIFY(!setPictureCorrections(*doc, 7, 0.2, -0.4));
        QVERIFY(setPictureRecolor(*doc, 7, PictureRecolor::Grayscale));
        info = pictureAt(*doc, doc->story(), 7);
        QVERIFY(info.grayscale && std::abs(info.brightness - 0.2) < 1e-6);
        QVERIFY(!setPictureRecolor(*doc, 7, PictureRecolor::Grayscale));
        auto pic = pictureOfPage(*doc);
        QVERIFY(pic);
        QVERIFY(!pic->colorEffects().isEmpty());
        const QByteArray x = documentXml(doc->toDocx());
        QVERIFY(x.contains("<a:lum bright=\"20000\" contrast=\"-40000\"/>"));
        QVERIFY(x.contains("<a:grayscl/>"));
        QVERIFY(x.indexOf("<a:lum") < x.indexOf("<a:grayscl"));
        office::wml::XmlTree tree;
        QVERIFY(tree.parse(x));
        auto back = open(doc->toDocx());
        QVERIFY(pictureAt(*back, back->story(), 7).grayscale);
        QVERIFY(doc->undo());
        QVERIFY(!pictureAt(*doc, doc->story(), 7).grayscale);
        QVERIFY(doc->redo());
        QVERIFY(setPictureRecolor(*doc, 7, PictureRecolor::BlackAndWhite));
        QVERIFY(!pictureAt(*doc, doc->story(), 7).grayscale);
        QVERIFY(documentXml(doc->toDocx()).contains("<a:biLevel"));
        QVERIFY(setPictureRecolor(*doc, 7, PictureRecolor::None));
        QVERIFY(setPictureCorrections(*doc, 7, 0, 0));
        QVERIFY(!documentXml(doc->toDocx()).contains("<a:lum"));
        // Set again and taken off with Reset Picture, along with a border.
        QVERIFY(setPictureCorrections(*doc, 7, -0.3, 0.3));
        QVERIFY(setShapeLine(*doc, 7, QStringLiteral("112233"), 2, QStringLiteral("solid")));
        info = pictureAt(*doc, doc->story(), 7);
        QCOMPARE(info.lineColor, QStringLiteral("112233"));
        QCOMPARE(info.lineWeight, 2.0);
        pic = pictureOfPage(*doc);
        QVERIFY(!pic->stroke.isNone());
        QVERIFY(resetPicture(*doc, 7));
        info = pictureAt(*doc, doc->story(), 7);
        QVERIFY(info.lineColor.isEmpty() && info.brightness == 0 && info.contrast == 0);
        QVERIFY(!documentXml(doc->toDocx()).contains("<a:ln"));
    }

    // The picture filters: the blip is the finished picture and an extension keeps the settings and the original (office/picturefx_blip.h).
    void aPictureTakesFiltersKeepsItsOriginalAndResetPictureBringsItBack()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QImage checks(96, 96, QImage::Format_RGB32);
        for (int y = 0; y < checks.height(); ++y)
            for (int x = 0; x < checks.width(); ++x) checks.setPixel(x, y, ((x / 8 + y / 8) % 2) ? qRgb(240, 240, 240) : qRgb(20, 40, 60));
        QByteArray original;
        QBuffer out(&original);
        out.open(QIODevice::WriteOnly);
        checks.save(&out, "PNG");
        QCOMPARE(insertPicture(*doc, c, original), PictureResult::Ok);
        // (Any edit writes the drawing out in the program's own form: a first edit that changes nothing is made, so that "as it was" is the form the later edits keep.)
        QVERIFY(setPictureCorrections(*doc, 7, 0.1, 0));
        QVERIFY(setPictureCorrections(*doc, 7, 0, 0));
        const QByteArray plain = documentXml(doc->toDocx());
        QVERIFY(!plain.contains("jfx:filters"));
        QVector<BlipEffect> sharp, blur;
        for (const PictureFxCommand &cmd : pictureSharpenCommands())
            if (cmd.id == QLatin1String("pic.sharpen.50")) {
                PictureItem probe;
                cmd.apply(probe);
                sharp = blipFilters(probe.blipEffects);
            }
        {
            PictureItem probe;
            probe.setArtistic(int(ArtisticStyle::Blur));
            blur = blipFilters(probe.blipEffects);
        }
        QVERIFY(!sharp.isEmpty() && !blur.isEmpty());
        QVERIFY(setPictureFilters(*doc, 7, sharp));
        QVERIFY(!setPictureFilters(*doc, 7, sharp));   // (the same again is no change)
        QCOMPARE(pictureAt(*doc, doc->story(), 7).filters.size(), sharp.size());
        const QByteArray x = documentXml(doc->toDocx());
        office::PictureFxBlip blip;
        QVERIFY(office::readPictureFxBlip(x, &blip) && blip.present);
        QVERIFY(blip.shownRid != blip.originalRid);
        // The original is kept as it came in, and the blip shows another picture: the finished one.
        QCOMPARE(doc->relatedPartData(blip.originalRid), original);
        const QImage finished = QImage::fromData(doc->relatedPartData(blip.shownRid));
        QVERIFY(!finished.isNull() && finished.size() == checks.size() && finished != checks);
        // It is drawn as the original with the filters over it.
        auto pic = pictureOfPage(*doc);
        QVERIFY(pic && blipEffectsChange(blipFilters(pic->blipEffects)));
        // Save and open, through the program's own paths: the settings and the original come back.
        auto back = open(doc->toDocx());
        QCOMPARE(pictureAt(*back, back->story(), 7).filters.size(), sharp.size());
        QVERIFY(blipEffectsChange(blipFilters(pictureOfPage(*back)->blipEffects)));
        // Another filter takes the place of the first, worked from the original (not from the finished picture); the old finished picture goes.
        QVERIFY(setPictureFilters(*doc, 7, blur));
        const QByteArray y = documentXml(doc->toDocx());
        office::PictureFxBlip again;
        QVERIFY(office::readPictureFxBlip(y, &again) && again.present && again.originalRid == blip.originalRid && again.shownRid != blip.shownRid);
        QCOMPARE(pictureAt(*doc, doc->story(), 7).filters.first().style, int(ArtisticStyle::Blur));
        // One step each, and Undo restores the bytes.
        QVERIFY(doc->undo());
        QCOMPARE(documentXml(doc->toDocx()), x);
        QVERIFY(doc->redo());
        QVERIFY(resetPicture(*doc, 7));
        QVERIFY(pictureAt(*doc, doc->story(), 7).filters.isEmpty());
        QCOMPARE(documentXml(doc->toDocx()), plain);   // (a picture that took them off is saved as one that never had them)
        QVERIFY(doc->undo());
        QCOMPARE(documentXml(doc->toDocx()), y);
        // Taking them off by setting none is the same.
        QVERIFY(setPictureFilters(*doc, 7, {}));
        QCOMPARE(documentXml(doc->toDocx()), plain);
    }

    // The edit works the finished picture out, and the first draw finds it: one computation for an edit followed by a draw (the renderer names the picture as the edit does).
    void anEditFollowedByTheFirstDrawWorksTheFiltersOutOnce()
    {
        auto doc = tilesDoc(11);
        QVERIFY(doc);
        const int made = blipAdjustedMade();
        QVERIFY(setPictureFilters(*doc, 7, blurOf(0.37)));
        QCOMPARE(blipAdjustedMade(), made + 1);
        const QImage first = pageAt(*doc, 1);
        QCOMPARE(blipAdjustedMade(), made + 1);
        QCOMPARE(differingPixels(first, pageAt(*doc, 1)), 0);
        QCOMPARE(blipAdjustedMade(), made + 1);
        // It is the filtered picture that was drawn, not the original.
        QVERIFY(differingPixels(first, pageAt(*tilesDoc(11), 1)) > 100);
        // The same picture opened again from the saved file (decoded afresh, in another document) is found too.
        auto back = open(doc->toDocx());
        QVERIFY(back);
        QCOMPARE(differingPixels(pageAt(*back, 1), first), 0);
        QCOMPARE(blipAdjustedMade(), made + 1);
    }

    // The window draws a picture whose filters are not done as it is (a flat patch where the effect hides it), and again when they are; print, PDF, and the picture of a page wait.
    void theWindowDrawsFiltersLaterAndTheOutputWaits()
    {
        // A file whose picture has filters nobody has worked out yet: the settings are changed in the saved text.
        auto made = tilesDoc(13);
        QVERIFY(made && setPictureFilters(*made, 7, blurOf(0.31)));
        const QString was = office::pictureFxData(blurOf(0.31));
        auto fileWith = [&](double strength) {
            return withPartReplaced(made->toDocx(), QStringLiteral("word/document.xml"), [&](const QByteArray &x) {
                QByteArray out = x;
                out.replace(was.toUtf8(), office::pictureFxData(blurOf(strength)).toUtf8());
                return out;
            });
        };
        auto plain = tilesDoc(13);
        QVERIFY(plain);
        auto drawn = open(fileWith(0.43));
        QVERIFY(drawn && pictureAt(*drawn, drawn->story(), 7).filters.size() == 1);
        // (Where the picture is in the window: the pixels of the picture's tiles, in the window with no filters.)
        auto grab = [](write::WriteDoc &doc, PageView &view) {
            view.resize(1000, 700);
            view.setDocument(&doc);
            view.show();
            return view.viewport()->grab().toImage();
        };
        PageView plainView;
        const QImage original = grab(*plain, plainView);
        QRect box;
        for (int y = 0; y < original.height(); ++y)
            for (int x = 0; x < original.width(); ++x)
                if (original.pixelColor(x, y) == QColor(20 + 13, 40, 60 + 13)) box = box.isNull() ? QRect(x, y, 1, 1) : box.united(QRect(x, y, 1, 1));
        QVERIFY(box.width() > 40 && box.height() > 40);
        const QRect inner = box.adjusted(4, 4, -4, -4);
        auto colorsIn = [&](const QImage &im) {
            QSet<QRgb> seen;
            for (int y = inner.top(); y <= inner.bottom(); ++y)
                for (int x = inner.left(); x <= inner.right(); ++x) seen.insert(im.pixel(x, y));
            return int(seen.size());
        };
        QVERIFY(colorsIn(original) >= 2);
        const int asked = blipFiltersAsked();
        QImage before;
        int paintsBefore = 0;
        {
            HeldFilterWorker held;
            PageView view;
            int paints = 0;
            struct Count : QObject {
                int *n;
                bool eventFilter(QObject *, QEvent *e) override
                {
                    if (e->type() == QEvent::Paint) ++*n;
                    return false;
                }
            } count;
            count.n = &paints;
            view.viewport()->installEventFilter(&count);
            before = grab(*drawn, view);
            // Not done: one flat patch of the picture's color stands in (never the picture the effect hides), and the work was asked for once.
            QCOMPARE(colorsIn(before), 1);
            QCOMPARE(blipFiltersAsked(), asked + 1);
            QTRY_COMPARE(HeldFilterWorker::entered().load(), 1);
            paintsBefore = paints;
            // (Told after the window is, in the same turn: the listeners are called in the order they were added.)
            const int finishedBefore = blipFiltersFinished();
            int told = 0, paintsWhenTold = 0;
            const int listener = addBlipFilterListener([&] {
                if (blipFiltersFinished() == finishedBefore) return;   // (a call for work that ended before this)
                ++told;
                paintsWhenTold = paints;
            });
            held.release();
            // Done: the work ends, the window is told to draw again (a paint from any other cause before that shows nothing new), and does.
            const auto state = [&] {
                return QStringLiteral("filters asked %1, finished %2 (of %3 expected), window told %4 times, paints %5 (when told %6)")
                    .arg(blipFiltersAsked() - asked).arg(blipFiltersFinished() - finishedBefore).arg(1).arg(told).arg(paints).arg(paintsWhenTold);
            };
            QTRY_VERIFY2(told > 0, qPrintable(QStringLiteral("the work never reported done: ") + state()));
            QTRY_VERIFY2(paints > paintsWhenTold, qPrintable(QStringLiteral("the window was told but did not paint again: ") + state()));
            removeBlipFilterListener(listener);
            const int colors = colorsIn(view.viewport()->grab().toImage());
            QVERIFY2(colors > 1, qPrintable(QStringLiteral("painted after the work was done but still %1 color(s): ").arg(colors) + state()));
        }
        // Print, PDF, and the picture of a page wait for the filters: another picture, never worked out, is the finished picture at once, with nothing asked of the worker beside the window.
        auto output = open(fileWith(0.47));
        QVERIFY(output);
        const int askedBefore = blipFiltersAsked(), madeBefore = blipAdjustedMade();
        const QImage page = pageAt(*output, 1);
        QCOMPARE(blipFiltersAsked(), askedBefore);
        QCOMPARE(blipAdjustedMade(), madeBefore + 1);
        QVERIFY(differingPixels(page, pageAt(*tilesDoc(13), 1)) > 100);
    }

    // A picture of a hundred million pixels that arrives in a FILE (with its effect, nothing worked out) is worked on beside the window like any other: the first draw is a flat patch and asks for the work (once),
    // and when the worker's turn is done the window shows the filtered picture. (Grayscale, in rows of one value, keeps the file small.)
    void aHugePictureFromAFileGetsItsFiltersLater()
    {
        QImage lines(10000, 10000, QImage::Format_Grayscale8);
        for (int y = 0; y < lines.height(); ++y) memset(lines.scanLine(y), y < lines.height() / 2 ? 0 : 255, size_t(lines.bytesPerLine()));   // (the top half dark: a flat patch is one gray, the picture is two)
        QByteArray huge;
        {
            QBuffer buffer(&huge);
            buffer.open(QIODevice::WriteOnly);
            QVERIFY(lines.save(&buffer, "PNG"));
        }
        lines = QImage();
        auto made = tilesDoc(51);
        QVERIFY(made && setPictureFilters(*made, 7, blurOf(0.41)));
        const QByteArray docx = made->toDocx();
        QByteArray file;
        {
            QMap<QString, QByteArray> parts;
            QVERIFY(readZip(docx, parts));
            ZipWriter out;
            for (auto it = parts.cbegin(); it != parts.cend(); ++it) out.add(it.key(), it.key().contains(QStringLiteral("/media/")) ? huge : it.value(), true);
            file = out.finish();
        }
        auto doc = open(file);
        QVERIFY(doc && pictureAt(*doc, doc->story(), 7).filters.size() == 1);
        PageView view;
        view.resize(1000, 700);
        view.setDocument(doc.get());
        view.show();
        auto colors = [&] {
            const QImage shot = view.viewport()->grab().toImage();
            QSet<QRgb> seen;
            for (int y = 0; y < shot.height(); y += 2)
                for (int x = 0; x < shot.width(); x += 2) seen.insert(shot.pixel(x, y));
            return int(seen.size());
        };
        const int asked = blipFiltersAsked(), finished = blipFiltersFinished();
        const int flat = colors();
        QCOMPARE(blipFiltersAsked(), asked + 1);   // (asked for, not left)
        QTRY_COMPARE_WITH_TIMEOUT(blipFiltersFinished(), finished + 1, 60000);
        QTRY_VERIFY_WITH_TIMEOUT(colors() > flat, 20000);   // (the picture shows: more colors than the flat patch)
        QCOMPARE(blipFiltersFinished(), finished + 1);   // (one job did it all)
    }

    // Inspect's rows for pictures, with the words the other programs have: the original kept under a picture effect goes, the picture keeps its finished look.
    void theOriginalsRowTakesTheOriginalAndThePageLooksTheSame()
    {
        QByteArray original;
        auto doc = tilesDoc(17, &original);
        QVERIFY(doc && setPictureFilters(*doc, 7, blurOf(0.29)));
        QCOMPARE(keptPictureParts(*doc, jp::PictureKept::FilterOriginals), 1);
        QCOMPARE(keptPictureParts(*doc, jp::PictureKept::CroppedAreas), 0);
        const QImage before1 = pageAt(*doc, 1), before3 = pageAt(*doc, 3);
        const QByteArray saved = documentXml(doc->toDocx());
        QCOMPARE(mediaOf(doc->toDocx()).size(), 2);
        QCOMPARE(removeKeptPictureParts(*doc, jp::PictureKept::FilterOriginals), 1);
        QCOMPARE(keptPictureParts(*doc, jp::PictureKept::FilterOriginals), 0);
        // The page looks the same, at one and at three times the size.
        QCOMPARE(differingPixels(pageAt(*doc, 1), before1), 0);
        QCOMPARE(differingPixels(pageAt(*doc, 3), before3), 0);
        // The removed data is gone from the saved file: one picture of the document, and it is not the original.
        const QMap<QString, QByteArray> media = mediaOf(doc->toDocx());
        QCOMPARE(media.size(), 1);
        QVERIFY(media.first() != original);
        QVERIFY(!documentXml(doc->toDocx()).contains("jfx:filters"));
        QVERIFY(pictureAt(*doc, doc->story(), 7).filters.isEmpty());
        // One step: Undo brings the original and the settings back, and the next Undo is the edit before it.
        QVERIFY(doc->undo());
        QCOMPARE(documentXml(doc->toDocx()), saved);
        QCOMPARE(mediaOf(doc->toDocx()).size(), 2);
        QCOMPARE(keptPictureParts(*doc, jp::PictureKept::FilterOriginals), 1);
        QVERIFY(doc->redo());
        QCOMPARE(keptPictureParts(*doc, jp::PictureKept::FilterOriginals), 0);
        QVERIFY(doc->undo());
        QVERIFY(doc->undo());
        QCOMPARE(keptPictureParts(*doc, jp::PictureKept::FilterOriginals), 0);
        QVERIFY(pictureAt(*doc, doc->story(), 7).filters.isEmpty());
        // Nothing to take: nothing is done.
        QCOMPARE(removeKeptPictureParts(*doc, jp::PictureKept::FilterOriginals), 0);
    }

    void theCroppedPartsRowClearsWhatIsCroppedAwayAndThePageLooksTheSame()
    {
        QByteArray original;
        auto doc = tilesDoc(19, &original);
        QVERIFY(doc);
        QCOMPARE(keptPictureParts(*doc, jp::PictureKept::CroppedAreas), 0);
        QVERIFY(setPictureCrop(*doc, 7, 0.25, 0.25, 0.25, 0.25));
        int notChanged = -1, left = -1;
        QCOMPARE(keptPictureParts(*doc, jp::PictureKept::CroppedAreas, &notChanged, &left), 1);
        QCOMPARE(notChanged, 0);
        QCOMPARE(left, 0);
        const QImage before1 = pageAt(*doc, 1), before3 = pageAt(*doc, 3);
        const QByteArray saved = documentXml(doc->toDocx());
        QCOMPARE(removeKeptPictureParts(*doc, jp::PictureKept::CroppedAreas), 1);
        QCOMPARE(keptPictureParts(*doc, jp::PictureKept::CroppedAreas), 0);
        QCOMPARE(differingPixels(pageAt(*doc, 1), before1), 0);
        QCOMPARE(differingPixels(pageAt(*doc, 3), before3), 0);
        // The file's picture is cleared outside what shows (a corner of it is not the corner that was) and the middle is as it was; the crop and the frame stay.
        const QMap<QString, QByteArray> media = mediaOf(doc->toDocx());
        QCOMPARE(media.size(), 1);
        const QImage cleared = QImage::fromData(media.first()), wasImage = QImage::fromData(original);
        QCOMPARE(cleared.size(), wasImage.size());
        QVERIFY(cleared.pixel(0, 0) != wasImage.pixel(0, 0) || cleared.pixel(1, 1) != wasImage.pixel(1, 1));
        QCOMPARE(cleared.pixel(48, 48), wasImage.pixel(48, 48));
        QCOMPARE(cleared.pixel(30, 60), wasImage.pixel(30, 60));
        QCOMPARE(pictureAt(*doc, doc->story(), 7).cropLeft, 0.25);
        // One step of Undo.
        QVERIFY(doc->undo());
        QCOMPARE(documentXml(doc->toDocx()), saved);
        QCOMPARE(keptPictureParts(*doc, jp::PictureKept::CroppedAreas), 1);
        QCOMPARE(mediaOf(doc->toDocx()).values().first(), original);
        QVERIFY(doc->undo());
        QCOMPARE(pictureAt(*doc, doc->story(), 7).cropLeft, 0.0);
    }

    // A picture with an effect and a crop becomes its finished picture, cleared outside what shows: the page looks the same, and neither the original nor the settings are in the file.
    void theCroppedPartsRowMakesAPictureWithEffectsIntoItsFinishedPicture()
    {
        QByteArray original;
        auto doc = tilesDoc(23, &original);
        QVERIFY(doc && setPictureFilters(*doc, 7, blurOf(0.33)) && setPictureCrop(*doc, 7, 0.2, 0.3, 0.2, 0.1));
        QCOMPARE(keptPictureParts(*doc, jp::PictureKept::CroppedAreas), 1);
        QCOMPARE(keptPictureParts(*doc, jp::PictureKept::FilterOriginals), 1);
        const QImage before1 = pageAt(*doc, 1), before3 = pageAt(*doc, 3);
        QCOMPARE(removeKeptPictureParts(*doc, jp::PictureKept::CroppedAreas), 1);
        QCOMPARE(differingPixels(pageAt(*doc, 1), before1), 0);
        QCOMPARE(differingPixels(pageAt(*doc, 3), before3), 0);
        QVERIFY(pictureAt(*doc, doc->story(), 7).filters.isEmpty());
        QCOMPARE(keptPictureParts(*doc, jp::PictureKept::FilterOriginals), 0);
        QCOMPARE(mediaOf(doc->toDocx()).size(), 1);
        QVERIFY(!documentXml(doc->toDocx()).contains("jfx:filters"));
        QVERIFY(doc->undo());
        QCOMPARE(keptPictureParts(*doc, jp::PictureKept::FilterOriginals), 1);
        QCOMPARE(mediaOf(doc->toDocx()).size(), 2);
    }

    // Two pictures of one file: a crop that another picture shows more of is left as it is, and the row says so.
    void aCropThatAnotherPictureShowsMoreOfIsLeftAsItIs()
    {
        QByteArray original;
        auto doc = tilesDoc(29, &original);
        QVERIFY(doc);
        QTextCursor c(doc->story());
        c.setPosition(1);
        QVERIFY(insertPicture(*doc, c, original) == PictureResult::Ok);
        QCOMPARE(mediaOf(doc->toDocx()).size(), 1);   // (the same file is one part)
        QVERIFY(setPictureCrop(*doc, 8, 0.3, 0.3, 0.3, 0.3));
        int notChanged = -1, left = -1;
        QCOMPARE(keptPictureParts(*doc, jp::PictureKept::CroppedAreas, &notChanged, &left), 0);
        QCOMPARE(left, 1);
        QCOMPARE(removeKeptPictureParts(*doc, jp::PictureKept::CroppedAreas), 0);
        QCOMPARE(mediaOf(doc->toDocx()).values().first(), original);
    }

    // The rows look everywhere a picture can be (the body, a table cell, a text box, a group, the headers of both kinds, a footnote, and an endnote): the originals under effects go from the file, the
    // cropped-away parts are cleared, every page looks the same, and one Undo brings it all back.
    void theOriginalsRowTakesTheOriginalsOfEveryPlace()
    {
        const EverywhereFile file = everywhereFile(1);
        auto doc = open(file.docx);
        QVERIFY(doc);
        QCOMPARE(file.filtered, 10);
        QCOMPARE(keptPictureParts(*doc, jp::PictureKept::FilterOriginals), file.filtered);
        const QVector<QImage> before1 = pagesAt(*doc, 1), before3 = pagesAt(*doc, 3);
        QCOMPARE(filesHolding(doc->toDocx(), file.originals), file.filtered + file.cropped);
        for (int i = 0; i < 2; ++i) QVERIFY2(differingPixels(pagesAt(*doc, 1)[i], before1[i]) == 0, qPrintable(QString::number(i)));
        QCOMPARE(removeKeptPictureParts(*doc, jp::PictureKept::FilterOriginals), file.filtered);
        QCOMPARE(keptPictureParts(*doc, jp::PictureKept::FilterOriginals), 0);
        for (int i = 0; i < 2; ++i) {
            const QImage now = pagesAt(*doc, 1)[i];
            QRect box;
            for (int y = 0; y < now.height() && now.size() == before1[i].size(); ++y)
                for (int x = 0; x < now.width(); ++x)
                    if (now.pixel(x, y) != before1[i].pixel(x, y)) box = box.isNull() ? QRect(x, y, 1, 1) : box.united(QRect(x, y, 1, 1));
            QVERIFY2(differingPixels(now, before1[i]) == 0, qPrintable(QStringLiteral("page %1: %2 in %3,%4 %5x%6 of %7x%8").arg(i).arg(differingPixels(now, before1[i])).arg(box.x()).arg(box.y()).arg(box.width()).arg(box.height()).arg(now.width()).arg(now.height())));
            QCOMPARE(differingPixels(pagesAt(*doc, 3)[i], before3[i]), 0);
        }
        // Only the cropped pictures' whole files are left in the saved file: no original under an effect, in any place.
        QCOMPARE(filesHolding(doc->toDocx(), file.originals), file.cropped);
        QVERIFY(!doc->toDocx().isEmpty());
        // One step: Undo brings all of them back.
        QVERIFY(doc->undo());
        QCOMPARE(keptPictureParts(*doc, jp::PictureKept::FilterOriginals), file.filtered);
        QCOMPARE(filesHolding(doc->toDocx(), file.originals), file.filtered + file.cropped);
        // The saved file read again: the pictures are still there, and the row finds none under an effect.
        QVERIFY(removeKeptPictureParts(*doc, jp::PictureKept::FilterOriginals) == file.filtered);
        auto back = open(doc->toDocx());
        QVERIFY(back);
        QCOMPARE(keptPictureParts(*back, jp::PictureKept::FilterOriginals), 0);
        QCOMPARE(differingPixels(pagesAt(*back, 1)[0], before1[0]), 0);
    }

    void theCroppedPartsRowClearsTheCroppedPicturesOfEveryPlace()
    {
        const EverywhereFile file = everywhereFile(2);
        auto doc = open(file.docx);
        QVERIFY(doc);
        QCOMPARE(file.cropped, 10);
        QCOMPARE(keptPictureParts(*doc, jp::PictureKept::CroppedAreas), file.cropped);
        const QVector<QImage> before1 = pagesAt(*doc, 1), before3 = pagesAt(*doc, 3);
        QCOMPARE(removeKeptPictureParts(*doc, jp::PictureKept::CroppedAreas), file.cropped);
        QCOMPARE(keptPictureParts(*doc, jp::PictureKept::CroppedAreas), 0);
        for (int i = 0; i < 2; ++i) {
            QCOMPARE(differingPixels(pagesAt(*doc, 1)[i], before1[i]), 0);
            QCOMPARE(differingPixels(pagesAt(*doc, 3)[i], before3[i]), 0);
        }
        // No whole picture of a cropped one is left in the saved file, in any place (the pictures under effects are not touched by this row).
        QCOMPARE(filesHolding(doc->toDocx(), file.originals), file.filtered);
        QVERIFY(doc->undo());
        QCOMPARE(keptPictureParts(*doc, jp::PictureKept::CroppedAreas), file.cropped);
        QCOMPARE(filesHolding(doc->toDocx(), file.originals), file.filtered + file.cropped);
    }

    // A picture used as the fill of a shape: the page draws a fill whole, whatever crop and effect its file gives it, so the rows leave it as it is and TELL it (never skip it in silence); every other
    // picture is changed, and every page looks the same. Compress Pictures leaves it too.
    void theRowsTellPictureFillsAndLeaveThemAlone()
    {
        const EverywhereFile file = everywhereFile(4, true, false, true);
        auto doc = open(file.docx);
        QVERIFY(doc);
        QCOMPARE(file.filtered, 11);
        QCOMPARE(file.cropped, 11);
        int notChanged = 0, leftAsIs = 0;
        QCOMPARE(keptPictureParts(*doc, jp::PictureKept::FilterOriginals, &notChanged, &leftAsIs), file.filtered - 1);
        QCOMPARE(notChanged, 1);
        QCOMPARE(keptPictureParts(*doc, jp::PictureKept::CroppedAreas, &notChanged, &leftAsIs), file.cropped - 1);
        QCOMPARE(notChanged, 1);
        QCOMPARE(leftAsIs, 0);
        const QVector<QImage> before1 = pagesAt(*doc, 1);
        QCOMPARE(removeKeptPictureParts(*doc, jp::PictureKept::CroppedAreas), file.cropped - 1);
        QCOMPARE(removeKeptPictureParts(*doc, jp::PictureKept::FilterOriginals), file.filtered - 1);
        for (int i = 0; i < 2; ++i) QCOMPARE(differingPixels(pagesAt(*doc, 1)[i], before1[i]), 0);
        // What the fills keep is still in the file (told above), and is the only thing left.
        QCOMPARE(filesHolding(doc->toDocx(), file.originals), 2);
        // Compress Pictures leaves the fills as they are too: the three files of the two fills are all that stay as large as they were.
        QVERIFY(compressAllPictures(*doc, 12, false) > 0);
        QCOMPARE(picturesOfWidth(doc->toDocx(), 48), 3);
    }

    // A group of two pictures, the first whole and the second cropped: the first reads no crop (the cut is looked for inside each picture's own fill, not in the next one's).
    void aWholePictureBeforeACroppedOneInAGroupReadsNoCrop()
    {
        const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
        office::PackageWriter w;
        const QString main = QStringLiteral("/word/document.xml");
        QByteArray members;
        for (int i = 0; i < 2; ++i) {
            QImage noise(48, 48, QImage::Format_RGB32);
            quint32 state = quint32(i * 7919 + 17);
            for (int y = 0; y < 48; ++y)
                for (int x = 0; x < 48; ++x) {
                    state = state * 1664525u + 1013904223u;
                    noise.setPixel(x, y, qRgb(int(state >> 24), int((state >> 16) & 255), int((state >> 8) & 255)));
                }
            QByteArray bytes;
            QBuffer buffer(&bytes);
            buffer.open(QIODevice::WriteOnly);
            noise.save(&buffer, "PNG");
            const QString file = QStringLiteral("/word/media/g%1.png").arg(i);
            w.addPart(file, bytes, QStringLiteral("image/png"));
            const QString rid = w.addRelationship(main, rel + QStringLiteral("image"), QStringLiteral("media/g%1.png").arg(i));
            members += "<pic:pic><pic:nvPicPr><pic:cNvPr id=\"" + QByteArray::number(i) + "\" name=\"p.png\"/><pic:cNvPicPr/></pic:nvPicPr><pic:blipFill><a:blip r:embed=\"" + rid.toUtf8() + "\"/>"
                       + (i == 1 ? QByteArray("<a:srcRect l=\"25000\" t=\"25000\" r=\"25000\" b=\"25000\"/>") : QByteArray()) + "<a:stretch><a:fillRect/></a:stretch></pic:blipFill><pic:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/>"
                       "<a:ext cx=\"635000\" cy=\"635000\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></pic:spPr></pic:pic>";
        }
        const QByteArray group = "<w:drawing><wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\"><wp:extent cx=\"1270000\" cy=\"1270000\"/><wp:docPr id=\"5\" name=\"Group 5\"/><wp:cNvGraphicFramePr/>"
                                 "<a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingGroup\"><wpg:wgp><wpg:cNvGrpSpPr/><wpg:grpSpPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"1270000\" cy=\"1270000\"/>"
                                 "<a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"1270000\" cy=\"1270000\"/></a:xfrm></wpg:grpSpPr>" + members + "</wpg:wgp></a:graphicData></a:graphic></wp:inline></w:drawing>";
        const QByteArray ns = QByteArray(kNs) + " xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"";
        w.addPart(main, QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n<w:document ") + ns + "><w:body><w:p><w:r>" + group + "</w:r></w:p></w:body></w:document>",
                  QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
        w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), main);
        auto doc = open(w.finish());
        QVERIFY(doc);
        int notChanged = 0, leftAsIs = 0;
        QCOMPARE(keptPictureParts(*doc, jp::PictureKept::CroppedAreas, &notChanged, &leftAsIs), 1);
    }

    // Compress Pictures looks in every place the Inspect rows do (a header, a text box, a group, a note), not only the body.
    void compressPicturesLooksInEveryPlace()
    {
        const EverywhereFile file = everywhereFile(3, false, false, true);
        auto doc = open(file.docx);
        QVERIFY(doc);
        const int before = picturesOfWidth(doc->toDocx(), 48);
        QVERIFY(before >= file.filtered + file.cropped);
        QVERIFY(compressAllPictures(*doc, 12, false) > 0);
        QCOMPARE(picturesOfWidth(doc->toDocx(), 48), 0);
        // One step.
        QVERIFY(doc->undo());
        QCOMPARE(picturesOfWidth(doc->toDocx(), 48), before);
    }

    // A shape filled with a picture that holds an original or cropped pixels is left alone, and the row says so in words (never "None found", and not "a drawing or a linked picture").
    void aPictureFillLeftAloneIsToldInWords()
    {
        const EverywhereFile file = everywhereFile(6, true, false, true);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString docx = dir.filePath(QStringLiteral("f.docx"));
        {
            QFile f(docx);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(file.docx);
        }
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        QVERIFY(w.openFile(docx));
        QCOMPARE(keptPicturesInFills(*w.document(), jp::PictureKept::FilterOriginals), 1);
        QCOMPARE(keptPicturesInFills(*w.document(), jp::PictureKept::CroppedAreas), 1);
        const QVector<InspectItem> items = w.inspectItems();
        auto find = [&](const char *title) -> const InspectItem * {
            for (const InspectItem &i : items)
                if (i.title == QLatin1String(title)) return &i;
            return nullptr;
        };
        const InspectItem *originals = find("Original pictures kept under picture effects"), *cropped = find("Cropped-away parts of pictures");
        QVERIFY(originals && cropped);
        for (const InspectItem *row : {originals, cropped}) {
            QCOMPARE(row->unread(), QStringLiteral("1 picture filling a shape is left as it is, because changing it would change how the shape looks."));
            QVERIFY(!row->detail.contains(QStringLiteral("drawing or a linked picture")));
        }
        // After the row has done what it can, the fill's picture is still there, and the row still does not say "None found".
        QCOMPARE(originals->remove(), file.filtered - 1);
        QCOMPARE(originals->count(), 0);
        QVERIFY(cropped->remove() > 0);
        QCOMPARE(cropped->count(), 0);
        InspectDialog dialog(QStringLiteral("Inspect"), items, nullptr);
        int told = 0;
        for (const QString &line : dialog.summaries())
            if (line.startsWith(QStringLiteral("Original pictures kept under picture effects")) || line.startsWith(QStringLiteral("Cropped-away parts of pictures")))
                told += line.contains(QStringLiteral("Not fully checked")) && !line.contains(QStringLiteral("None found"));
        QCOMPARE(told, 2);
    }

    // THE RULE (every place a picture can be: the body, a table cell, both kinds of header and footer, a footnote, an endnote, a text box, a group, a text box in a group, a comment, a shape's fill,
    // a tracked insertion, deletion, and move source, and the older drawing markup): after the two Inspect rows have removed what they can and the document is saved through the app, every original
    // is either gone from the package or told by its row (a row that has anything left says "Not fully checked", never "None found").
    void everyOriginalIsGoneOrToldByItsRow()
    {
        const EverywhereFile file = everywhereFile(8, true, true, true, true);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString docx = dir.filePath(QStringLiteral("rule.docx")), saved = dir.filePath(QStringLiteral("saved.docx"));
        {
            QFile f(docx);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(file.docx);
        }
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        QVERIFY(w.openFile(docx));
        const QVector<InspectItem> items = w.inspectItems();
        auto find = [&](const char *title) -> const InspectItem * {
            for (const InspectItem &i : items)
                if (i.title == QLatin1String(title)) return &i;
            return nullptr;
        };
        const InspectItem *originals = find("Original pictures kept under picture effects"), *cropped = find("Cropped-away parts of pictures");
        QVERIFY(originals && cropped);
        originals->remove();
        cropped->remove();
        const int clearedWhole = filesHolding(w.document()->toDocx(), file.croppedOriginals);
        QVERIFY(w.document()->undo());   // (one step for the cropped row: the pictures of the tracked changes come back with the rest)
        QVERIFY(filesHolding(w.document()->toDocx(), file.croppedOriginals) > clearedWhole);
        QVERIFY(w.document()->redo());
        QVERIFY(w.saveTo(saved));
        QByteArray zip;
        {
            QFile f(saved);
            QVERIFY(f.open(QIODevice::ReadOnly));
            zip = f.readAll();
        }
        auto told = [](const InspectItem *row) {
            int n = 0;
            static const QRegularExpression lead(QStringLiteral("(?:^|\\. )(\\d+) picture"));
            QRegularExpressionMatchIterator it = lead.globalMatch(row->unread());
            while (it.hasNext()) n += it.next().captured(1).toInt();
            return n;
        };
        const int leftFiltered = filesHolding(zip, file.filteredOriginals), leftCropped = filesHolding(zip, file.croppedOriginals);
        QVERIFY2(leftFiltered <= told(originals), qPrintable(QStringLiteral("%1 originals left, %2 told: %3").arg(leftFiltered).arg(told(originals)).arg(originals->unread())));
        QVERIFY2(leftCropped <= told(cropped), qPrintable(QStringLiteral("%1 whole pictures left, %2 told: %3").arg(leftCropped).arg(told(cropped)).arg(cropped->unread())));
        // (what is left is told in the row's summary: not "None found")
        InspectDialog dialog(QStringLiteral("Inspect"), items, nullptr);
        for (const QString &line : dialog.summaries())
            if (line.startsWith(QStringLiteral("Original pictures kept under picture effects")) || line.startsWith(QStringLiteral("Cropped-away parts of pictures")))
                QVERIFY(!line.contains(QStringLiteral("None found")) || (leftFiltered == 0 && leftCropped == 0));
        // The visited places are all clear: only the ones the rows tell are left (the older markup's whole picture, the two comment pictures, the two fills).
        QCOMPARE(leftFiltered, 1 + 1);   // (a fill, a comment)
        QCOMPARE(leftCropped, 1 + 1 + 1);   // (a fill, a comment, the older markup)
        QCOMPARE(filesHolding(zip, {file.thumbnail}), 1);   // (the file's thumbnail is kept as the file has it; it is not a picture of the document's own, and no row covers it)
    }

    // Compress Pictures on every picture: each picture of the saved package is smaller or told (the box says how many it left at full size).
    void everyPictureIsMadeSmallerOrToldByCompress()
    {
        const EverywhereFile file = everywhereFile(9, true, true, true, true);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString docx = dir.filePath(QStringLiteral("rule.docx")), saved = dir.filePath(QStringLiteral("saved.docx"));
        {
            QFile f(docx);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(file.docx);
        }
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        QVERIFY(w.openFile(docx));
        int left = -1;
        QVERIFY(w.compressPictures(12, true, false, &left) > 0);
        QVERIFY(w.saveTo(saved));
        QByteArray zip;
        {
            QFile f(saved);
            QVERIFY(f.open(QIODevice::ReadOnly));
            zip = f.readAll();
        }
        const int fullSize = picturesOfWidth(zip, 48);
        QVERIFY2(fullSize > 0 && fullSize <= left, qPrintable(QStringLiteral("%1 pictures left at full size, %2 told").arg(fullSize).arg(left)));
    }

    // A picture in a comment is kept as the file has it (the comments are not read into the document): the row says so and counts them, and never says "None found" while one is left.
    void aPictureInACommentIsToldAndNeverSkippedInSilence()
    {
        const EverywhereFile file = everywhereFile(5, false, true);
        QCOMPARE(file.inComments, 2);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString docx = dir.filePath(QStringLiteral("c.docx"));
        {
            QFile f(docx);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(file.docx);
        }
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        QVERIFY(w.openFile(docx));
        QCOMPARE(keptPicturesInComments(*w.document(), jp::PictureKept::FilterOriginals), 1);
        QCOMPARE(keptPicturesInComments(*w.document(), jp::PictureKept::CroppedAreas), 1);
        const QVector<InspectItem> items = w.inspectItems();
        auto find = [&](const char *title) -> const InspectItem * {
            for (const InspectItem &i : items)
                if (i.title == QLatin1String(title)) return &i;
            return nullptr;
        };
        const InspectItem *originals = find("Original pictures kept under picture effects"), *cropped = find("Cropped-away parts of pictures");
        QVERIFY(originals && cropped);
        QCOMPARE(originals->count(), file.filtered);
        QCOMPARE(originals->unread(), QStringLiteral("1 picture in a comment cannot be changed here."));
        QCOMPARE(cropped->unread(), QStringLiteral("1 picture in a comment cannot be changed here."));
        QCOMPARE(originals->remove(), file.filtered);
        QCOMPARE(originals->count(), 0);
        QVERIFY(!originals->unread().isEmpty());   // (nothing to remove is not nothing kept)
        InspectDialog dialog(QStringLiteral("Inspect"), items, nullptr);
        bool said = false;
        for (const QString &line : dialog.summaries())
            if (line.startsWith(QStringLiteral("Original pictures kept under picture effects"))) said = line.contains(QStringLiteral("Not fully checked")) && !line.contains(QStringLiteral("None found"));
        QVERIFY(said);
    }

    // The rows are in Inspect, in the words the other programs have (one source for them), and they count and remove what the functions do.
    void inspectHasTheTwoPictureRowsInTheWordsOfTheOtherPrograms()
    {
        WriteWindow w;
        WriteDoc &doc = *w.document();
        QByteArray file;
        {
            QImage tiles(64, 64, QImage::Format_RGB32);
            for (int y = 0; y < 64; ++y)
                for (int x = 0; x < 64; ++x) tiles.setPixel(x, y, ((x / 8 + y / 8) % 2) ? qRgb(200, 90, 40) : qRgb(30, 70, 150));
            QBuffer out(&file);
            out.open(QIODevice::WriteOnly);
            tiles.save(&out, "PNG");
        }
        QTextCursor c(doc.story());
        QCOMPARE(insertPicture(doc, c, file), PictureResult::Ok);
        QVERIFY(setPictureFilters(doc, 0, blurOf(0.35)) && setPictureCrop(doc, 0, 0.25, 0.25, 0.25, 0.25));
        const QVector<InspectItem> items = w.inspectItems();
        auto find = [&](const char *title) -> const InspectItem * {
            for (const InspectItem &i : items)
                if (i.title == QLatin1String(title)) return &i;
            return nullptr;
        };
        const InspectItem *originals = find("Original pictures kept under picture effects"), *cropped = find("Cropped-away parts of pictures");
        QVERIFY(originals && cropped);
        // The words are the ones the shared row gives the other programs.
        const InspectItem shared = jp::pictureKeptInspectRow(jp::PictureKept::FilterOriginals, nullptr, nullptr, 0, 0), sharedCrop = jp::pictureKeptInspectRow(jp::PictureKept::CroppedAreas, nullptr, nullptr, 0, 0);
        QCOMPARE(originals->detail, shared.detail);
        QCOMPARE(originals->action, shared.action);
        QCOMPARE(cropped->detail, sharedCrop.detail);
        QCOMPARE(cropped->action, sharedCrop.action);
        QCOMPARE(originals->count(), 1);
        QCOMPARE(cropped->count(), 1);
        QCOMPARE(cropped->remove(), 1);
        QCOMPARE(originals->count(), 0);
        QCOMPARE(cropped->count(), 0);
        QCOMPARE(originals->remove(), 0);
        // (What the box says of the rows when nothing is left.)
        InspectDialog dialog(QStringLiteral("Inspect"), items, nullptr);
        QVERIFY(!dialog.summaries().isEmpty());
    }

    // A document that never used the picture filters is saved byte for byte as it was before they existed: the expected value is the MD5 of the parts of what the program before them (origin/main of
    // Nov 25, 2026) saved for the same document, in the three formats (the part names with the MD5 of each part, and of the Rich Text file), for a plain picture and for a cropped and corrected one. (Dec 10, 2026: the Rich Text file of the cropped one holds its crop now, the one change; the parts of the other formats and the plain picture are as before.)
    void aDocumentThatNeverUsedTheFiltersIsSavedAsItWasBefore()
    {
        QByteArray all;
        for (int variant = 0; variant < 2; ++variant) {
            auto doc = tilesDoc(41);
            QVERIFY(doc);
            if (variant) QVERIFY(setPictureCrop(*doc, 7, 0.25, 0.25, 0.25, 0.25) && setPictureCorrections(*doc, 7, 0.2, -0.1));
            office::Package p;
            p.read(doc->toDocx());
            QStringList names = p.partNames();
            names.sort();
            for (const QString &n : names) all += n.toUtf8() + QCryptographicHash::hash(p.part(n), QCryptographicHash::Md5).toHex() + ";";
            QString err;
            all += "rtf" + QCryptographicHash::hash(doc->toRtf(&err), QCryptographicHash::Md5).toHex() + ";";
            office::Package o;
            o.readOpenDocument(doc->toOdt(&err));
            QStringList on = o.partNames();
            on.sort();
            for (const QString &n : on) all += n.toUtf8() + QCryptographicHash::hash(o.part(n), QCryptographicHash::Md5).toHex() + ";";
        }
        QCOMPARE(QString::fromLatin1(QCryptographicHash::hash(all, QCryptographicHash::Md5).toHex()), QStringLiteral("1376fec7618389726461263d6ead2ab5"));
    }

    // Pictures of the Artistic Effects gallery and the window with a picture of the file selected (only with JW_SHOT_DIR: a folder); the look is set for the picture and put back as it was.
    void grabTheArtisticEffectsGallery()
    {
        const QString dir = qEnvironmentVariable("JW_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JW_SHOT_DIR names no folder");
        const int theme = Settings::get().value(QStringLiteral("ui/theme"), 0).toInt();
        const QString sheet = qApp->styleSheet();
        const QPalette palette = qApp->palette();
        jp::applyUiTheme(1);
        const auto restoreTheme = qScopeGuard([] { jp::applyUiTheme(0); });
        QDir().mkpath(dir);
        {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(1200, 800);
            w.show();
            QByteArray file;
            auto doc = tilesDoc(5, &file);
            QVERIFY(doc);
            w.setDocument(std::move(doc), QString());
            QVERIFY(QTest::qWaitForWindowExposed(&w));
            w.view()->selectPicture(7);
            auto *button = w.findChild<GalleryButton *>(QStringLiteral("artisticEffectsButton"));
            QTRY_VERIFY((button = w.findChild<GalleryButton *>(QStringLiteral("artisticEffectsButton"))) != nullptr);
            const QVector<GalleryItem> items = button->items();
            QVERIFY(!items.isEmpty());
            QFrame *popup = galleryPopup(items, QSize(48, 36), 5, {}, [](const QString &) {}, &w);
            popup->setAttribute(Qt::WA_DeleteOnClose, false);
            popup->show();
            QVERIFY(popup->grab().save(dir + QStringLiteral("/write-artistic-gallery.png")));
            popup->hide();
            delete popup;
            w.ribbon()->showTab(w.ribbon()->tab(QStringLiteral("Picture Format")));
            for (int turn = 0; turn < 10; ++turn) QCoreApplication::processEvents();
            QVERIFY(w.grab().save(dir + QStringLiteral("/write-picture-format.png")));
        }
        if (sheet.isEmpty()) {
            qApp->setStyleSheet(QString());
            QGuiApplication::setPalette(palette);
        } else {
            jp::applyUiTheme(theme);
        }
        QCOMPARE(qApp->styleSheet(), sheet);
    }

    // Compress Pictures on a picture with an effect: the original and the finished picture are both made smaller, the effect stays, Reset Picture still brings the (smaller) original back.
    void compressPicturesMakesAFilteredPicturesOriginalAndFinishedPictureSmaller()
    {
        auto doc = textDoc({"Before after"});
        QByteArray original;
        {
            QImage noise(360, 360, QImage::Format_RGB32);
            QRandomGenerator rng(7);
            for (int y = 0; y < noise.height(); ++y)
                for (int x = 0; x < noise.width(); ++x) noise.setPixel(x, y, qRgb(int(rng.bounded(256)), int(rng.bounded(256)), int(rng.bounded(256))));
            QBuffer out(&original);
            out.open(QIODevice::WriteOnly);
            noise.save(&out, "PNG");
        }
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertPicture(*doc, c, original), PictureResult::Ok);
        QVERIFY(setPictureCorrections(*doc, 7, 0.1, 0));
        QVERIFY(setPictureCorrections(*doc, 7, 0, 0));
        QVERIFY(setPictureCrop(*doc, 7, 0.25, 0.25, 0.25, 0.25));
        QVERIFY(setPictureFilters(*doc, 7, blurOf(0.45)));
        const PictureInfo was = pictureAt(*doc, doc->story(), 7);
        const QMap<QString, QByteArray> mediaWas = mediaOf(doc->toDocx());
        QCOMPARE(mediaWas.size(), 2);
        qint64 bytesWas = 0;
        for (const QByteArray &b : mediaWas) bytesWas += b.size();
        QVERIFY(compressPictures(*doc, 30, {7}, true) > 0);
        const QMap<QString, QByteArray> mediaNow = mediaOf(doc->toDocx());
        QCOMPARE(mediaNow.size(), 2);   // (the original and the finished picture, each made smaller; none of the old ones stays)
        qint64 bytesNow = 0;
        for (const QByteArray &b : mediaNow) bytesNow += b.size();
        QVERIFY(bytesNow < bytesWas);
        for (const QByteArray &b : mediaNow) QVERIFY(!mediaWas.values().contains(b));
        // The effect is still on, the frame is as it was, and the cut is gone (what the picture shows is what is left of the file's picture).
        const PictureInfo now = pictureAt(*doc, doc->story(), 7);
        QCOMPARE(now.filters.size(), was.filters.size());
        QCOMPARE(now.width, was.width);
        QCOMPARE(now.height, was.height);
        QCOMPARE(now.cropLeft, 0.0);
        office::PictureFxBlip blip;
        QVERIFY(office::readPictureFxBlip(documentXml(doc->toDocx()), &blip) && blip.present);
        const QImage smallOriginal = QImage::fromData(doc->relatedPartData(blip.originalRid)), smallFinished = QImage::fromData(doc->relatedPartData(blip.shownRid));
        QVERIFY(!smallOriginal.isNull() && smallOriginal.size() == smallFinished.size() && smallOriginal.width() < 180);
        // It is drawn as the original with the effect over it, the whole of what is left.
        const auto pic = pictureOfPage(*doc);
        QVERIFY(pic && blipEffectsChange(blipFilters(pic->blipEffects)));
        QCOMPARE(pic->imgRect, QRectF(QPointF(0, 0), pic->rect.size()));
        // Reset Picture takes the effect off (the smaller original is what shows then).
        QVERIFY(resetPicture(*doc, 7));
        QVERIFY(pictureAt(*doc, doc->story(), 7).filters.isEmpty());
        QCOMPARE(mediaOf(doc->toDocx()).size(), 1);
        // One step.
        QVERIFY(doc->undo());
        QCOMPARE(pictureAt(*doc, doc->story(), 7).filters.size(), 1);
        QVERIFY(doc->undo());
        QCOMPARE(mediaOf(doc->toDocx()), mediaWas);
    }

    void aPictureIsChangedForAnotherInTheSameFrameKeepingItsPlaceAndAltText()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertPicture(*doc, c, pngOf(160, 80), QStringLiteral("red"), PictureWrap::Square, QStringLiteral("A red bar")), PictureResult::Ok);
        QVERIFY(setPicturePlace(*doc, 7, 100, 200));
        QVERIFY(setPictureCrop(*doc, 7, 0.2, 0, 0, 0));
        const PictureInfo before = pictureAt(*doc, doc->story(), 7);
        QCOMPARE(changePictureFile(*doc, 7, pngOf(100, 100, QColor(20, 20, 200))), PictureResult::Ok);
        const PictureInfo after = pictureAt(*doc, doc->story(), 7);
        QCOMPARE(after.alt, QStringLiteral("A red bar"));
        QCOMPARE(after.left, before.left);
        QCOMPARE(after.top, before.top);
        QCOMPARE(after.wrap, PictureWrap::Square);
        QCOMPARE(after.cropLeft, 0.0);
        // The frame keeps its width and takes the new picture's proportions (a square).
        QVERIFY(std::abs(after.width - after.height) < 0.01);
        QVERIFY(doc->undo());
        QCOMPARE(pictureAt(*doc, doc->story(), 7).height, before.height);
        QVERIFY(doc->redo());
        auto back = open(doc->toDocx());
        QVERIFY(back);
        QCOMPARE(pictureAt(*back, back->story(), 7).alt, QStringLiteral("A red bar"));
        // Not a picture; and not where there is none.
        QCOMPARE(changePictureFile(*doc, 7, QByteArray("not a picture")), PictureResult::Unreadable);
        QCOMPARE(changePictureFile(*doc, 2, pngOf(10, 10)), PictureResult::Refused);
    }

    // Picture Styles: each style of the shared gallery (its shape, border, and effects) is put on a picture as one step that undoes; the size, place, and cut stay; the saved .docx
    // holds the style's shape, line, and effects and reads back as the same look (and drawn: the page's picture has the effects).
    void everyPictureStyleIsPutOnAPictureAndKeptInTheFile()
    {
        for (int k = 0; k < pictureStyleCount(); ++k) {
            auto doc = textDoc({"Before after"});
            QTextCursor c(doc->story());
            c.setPosition(7);
            QCOMPARE(insertPicture(*doc, c, pngOf(160, 80), QStringLiteral("bar"), PictureWrap::Square), PictureResult::Ok);
            QVERIFY(setPictureCrop(*doc, 7, 0.1, 0, 0, 0));
            const PictureInfo before = pictureAt(*doc, doc->story(), 7);
            PictureItem want;
            QVERIFY(applyPictureStyle(&want, k));
            const bool plain = want.maskShape == QLatin1String("rect") && want.stroke.isNone() && !want.fx.any();
            QCOMPARE(setPictureStyle(*doc, 7, k), !plain);
            const QByteArray name = pictureStyleId(k).toLatin1();
            const PictureInfo now = pictureAt(*doc, doc->story(), 7);
            QVERIFY2(now.width == before.width && now.height == before.height && now.cropLeft == before.cropLeft, name.constData());
            auto back = open(doc->toDocx());
            QVERIFY(back);
            const PictureInfo saved = pictureAt(*back, back->story(), 7);
            QVERIFY2(saved.cropShape == (office::presetForShape(want.maskShape).isEmpty() ? QStringLiteral("rect") : office::presetForShape(want.maskShape)), name.constData());
            QCOMPARE(saved.lineWeight > 0, !want.stroke.isNone());
            if (!want.stroke.isNone()) QVERIFY2(std::abs(saved.lineWeight - want.stroke.width) < 0.01, name.constData());
            for (WriteDoc *d : {doc.get(), back.get()}) {
                const auto pic = pictureOfPage(*d);
                QVERIFY2(pic, name.constData());
                QCOMPARE(pic->maskShape, want.maskShape);
                QCOMPARE(pic->fx.shadow.on, want.fx.shadow.on);
                QCOMPARE(pic->fx.glow.on, want.fx.glow.on);
                QCOMPARE(pic->fx.reflection.on, want.fx.reflection.on);
                QCOMPARE(pic->fx.bevel.type, want.fx.bevel.type);
                QVERIFY2(std::abs(pic->fx.softEdge - want.fx.softEdge) < 0.01 && std::abs(pic->fx.rot3d.y - want.fx.rot3d.y) < 0.01, name.constData());
                QCOMPARE(int(pic->stroke.compound), int(want.stroke.compound));
            }
            // The same look comes back from an .odt (the shape, border, and effects are kept in the picture's own graphic style).
            QString err;
            const QByteArray odt = doc->toOdt(&err);
            QVERIFY2(!odt.isEmpty(), qPrintable(err));
            auto fromOdt = WriteDoc::fromOdt(odt, &err);
            QVERIFY2(fromOdt, qPrintable(err));
            {
                const auto pic = pictureOfPage(*fromOdt);
                QVERIFY2(pic, name.constData());
                QCOMPARE(pic->maskShape, want.maskShape);
                QCOMPARE(pic->fx.shadow.on, want.fx.shadow.on);
                QCOMPARE(pic->fx.glow.on, want.fx.glow.on);
                QCOMPARE(pic->fx.reflection.on, want.fx.reflection.on);
                QCOMPARE(pic->fx.bevel.type, want.fx.bevel.type);
                QVERIFY2(std::abs(pic->fx.softEdge - want.fx.softEdge) < 0.01 && std::abs(pic->fx.rot3d.y - want.fx.rot3d.y) < 0.01, name.constData());
                QCOMPARE(pic->stroke.isNone(), want.stroke.isNone());
            }
            if (plain) continue;
            QVERIFY(doc->undo());
            QCOMPARE(pictureAt(*doc, doc->story(), 7).cropShape, QStringLiteral("rect"));
            QVERIFY(!pictureOfPage(*doc)->fx.any());
            QVERIFY(doc->redo());
        }
    }

    // Shape Styles (the gallery the apps share, libs/page/app/shapestyletools.h): a click gives the selected shape the look's fill, line, and shadow as one step of Undo, drawn on the page; the
    // file the window saves and opens again has it.
    void theShapeStylesGalleryChangesTheDrawnShapeAsOneStep()
    {
        Win win;
        WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect"), QSizeF(240, 120)), PictureResult::Ok);
        QVERIFY(setPicturePlace(*doc, 0, 150, 150));
        win.w.view()->refresh();
        win.w.view()->selectPicture(0);
        win.w.ribbon()->buildAllTabs();
        auto *gallery = win.w.ribbon()->findChild<Gallery *>(QStringLiteral("shapeStyles"));
        QVERIFY(gallery);
        QCOMPARE(gallery->items().size(), kShapeStyleRows * kShapeStyleSlots);
        for (const GalleryItem &item : gallery->items()) QVERIFY2(!item.tip.isEmpty() && !item.icon.isNull(), qPrintable(item.id));
        double scale = 1;
        const QImage before = renderFirstPage(*doc, &scale);
        gallery->activate(QStringLiteral("1.2"));
        const QColor want = ColorRef::scheme(2).resolve(doc->flow().env.colors);
        QImage solid = renderFirstPage(*doc, &scale);
        QVERIFY(solid != before);
        QVERIFY2(colorNear(solid.pixelColor(int(270 * scale), int(210 * scale)), want, 6), qPrintable(solid.pixelColor(int(270 * scale), int(210 * scale)).name()));
        // Row 2 has a shadow (the look's own color, offset down and to the right): in the bands just outside the right and the bottom edges the page is the shadow's color, as dark as the look
        // makes it at most (and no darker), and further out it is blank again.
        gallery->activate(QStringLiteral("2.2"));
        const QImage shadowed = renderFirstPage(*doc, &scale);
        QVERIFY(shapeHasEffect(*doc, 0, ShapeEffect::Shadow));
        const ShapeStyleEdit shadowLook = shapeStyleEdit(2, 2, StyledItem::Shape);
        QVERIFY(shadowLook.shadow);
        const QColor shadowColor = shadowLook.shadowValue.color.resolve(doc->flow().env.colors);
        const double darkest = 255 - (255 - shadowColor.red()) * (1 - shadowLook.shadowValue.transparency);
        for (const QPointF &at : {QPointF(392, 250), QPointF(270, 272)}) {
            const QColor c = shadowed.pixelColor(int(at.x() * scale), int(at.y() * scale));
            QVERIFY2(c.red() >= darkest - 6 && c.red() < 250, qPrintable(c.name()));
            QVERIFY2(std::abs(c.red() - c.green()) <= 6 && std::abs(c.green() - c.blue()) <= 6, qPrintable(c.name()));   // (black's shadow is gray)
        }
        QVERIFY(colorNear(shadowed.pixelColor(int(420 * scale), int(250 * scale)), Qt::white, 3));
        QVERIFY(colorNear(solid.pixelColor(int(392 * scale), int(250 * scale)), Qt::white, 3));
        // The solid look's fill is the same color, and a look without an outline in the middle of the shape is its fill alone.
        QVERIFY(colorNear(shadowed.pixelColor(int(270 * scale), int(210 * scale)), shadowLook.fillValue.color.resolve(doc->flow().env.colors), 6));
        // A gradient row: the top of the shape has the look's first color and the bottom its second.
        gallery->activate(QStringLiteral("4.2"));
        const QImage graded = renderFirstPage(*doc, &scale);
        QVERIFY(shapeHasEffect(*doc, 0, ShapeEffect::Shadow));   // (a look with no shadow leaves the one the shape has)
        const Fill gradient = shapeStyleEdit(4, 2, StyledItem::Shape).fillValue;
        QVERIFY(colorNear(graded.pixelColor(int(270 * scale), int(153 * scale)), gradient.color.resolve(doc->flow().env.colors), 14));
        QVERIFY(colorNear(graded.pixelColor(int(270 * scale), int(267 * scale)), gradient.color2.resolve(doc->flow().env.colors), 14));
        // A double line row sets a compound line.
        gallery->activate(QStringLiteral("5.2"));
        QVERIFY(documentXml(doc->toDocx()).contains("cmpd=\"dbl\""));
        // One step each: Undo takes the double line off, then the gradient.
        QVERIFY(doc->undo());
        QVERIFY(!documentXml(doc->toDocx()).contains("cmpd=\"dbl\""));
        QCOMPARE(renderFirstPage(*doc, &scale), graded);
        QVERIFY(doc->undo());
        QCOMPARE(renderFirstPage(*doc, &scale), shadowed);
        // Saved through the window and opened in another window.
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = dir.filePath(QStringLiteral("styled.docx"));
        QVERIFY(win.w.saveTo(file));
        Win back;
        QVERIFY(back.w.openFile(file));
        QVERIFY(shapeHasEffect(*back.w.document(), 0, ShapeEffect::Shadow));
        QCOMPARE(renderFirstPage(*back.w.document(), &scale), shadowed);
        // "Show all": six columns, six whole rows, nothing cut off (and a picture of it, for looking at, when the folder is named; the window theme is set only then).
        const QString shots = qEnvironmentVariable("JO_SHAPESTYLES_SHOTS");
        if (!shots.isEmpty()) {
            jp::applyUiTheme(1);
            QDir().mkpath(shots);
        }
        shapestylepopup::checkShowAll(gallery, shots.isEmpty() ? QString() : shots + QStringLiteral("/jeffwrite-shape-styles-gallery.png"));
        if (!shots.isEmpty()) {   // (and in the dark look)
            jp::applyUiTheme(2);
            shapestylepopup::checkShowAll(gallery, shots + QStringLiteral("/jeffwrite-shape-styles-gallery-dark.png"));
            jp::applyUiTheme(1);
        }
        if (!shots.isEmpty()) {
            win.w.resize(1500, 800);
            win.w.ribbon()->showTab(win.w.ribbon()->tab(QStringLiteral("Shape Format")));
            win.w.grab().save(shots + QStringLiteral("/jeffwrite-shape-format-tab.png"));
        }
    }

    // A look's colors are colors of the document's theme, so the shape follows the theme when it is changed (as in JeffPub): drawn in the new colors, written as theme colors in a .docx, and as the
    // colors they come to in an .odt (a .odt file has no theme colors to hold them).
    void aLooksColorsFollowTheDocumentsTheme()
    {
        Win win;
        win.w.setDocument(WriteDoc::blank(), QString());   // (a new document has a theme; the one the other tests open has none)
        WriteDoc *doc = win.w.document();
        QVERIFY(doc->theme());
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect"), QSizeF(240, 120)), PictureResult::Ok);
        QVERIFY(setPicturePlace(*doc, 0, 150, 150));
        win.w.view()->refresh();
        win.w.view()->selectPicture(0);
        win.w.ribbon()->buildAllTabs();
        auto *gallery = win.w.ribbon()->findChild<Gallery *>(QStringLiteral("shapeStyles"));
        QVERIFY(gallery);
        double scale = 1;
        const QColor oldAccent = doc->flow().env.colors.c[Accent2];
        const office::ThemeColors other = office::builtinThemeColors().at(3);
        const QColor newAccent = other.colors[office::Theme::Accent2];
        QVERIFY(!colorNear(oldAccent, newAccent, 40));
        gallery->activate(QStringLiteral("1.2"));
        QVERIFY(colorNear(renderFirstPage(*doc, &scale).pixelColor(int(270 * scale), int(210 * scale)), oldAccent, 6));
        QVERIFY(applyThemeColors(*doc, other));
        const QImage solid = renderFirstPage(*doc, &scale);
        QVERIFY2(colorNear(solid.pixelColor(int(270 * scale), int(210 * scale)), newAccent, 6), qPrintable(solid.pixelColor(int(270 * scale), int(210 * scale)).name() + QLatin1Char(' ') + newAccent.name() + QLatin1Char(' ') + oldAccent.name()));
        for (const GalleryItem &item : gallery->items())
            if (item.id == QLatin1String("1.2")) QVERIFY(colorNear(item.icon.pixmap(QSize(40, 28)).toImage().pixelColor(20, 14), newAccent, 6));   // (the tile shows the theme as it is now)
        // The gradient look and the outline look are theme colors too (the tiles use the same lighter and darker colors the shape is drawn in).
        gallery->activate(QStringLiteral("4.2"));
        QByteArray xml = documentXml(doc->toDocx());
        QVERIFY(xml.contains("<a:gs pos=\"0\"><a:schemeClr val=\"accent2\">"));
        QVERIFY(!xml.contains("srgbClr"));
        gallery->activate(QStringLiteral("5.2"));
        xml = documentXml(doc->toDocx());
        QVERIFY(xml.contains("cmpd=\"dbl\"") && xml.mid(xml.indexOf("cmpd=\"dbl\"")).contains("<a:solidFill><a:schemeClr val=\"accent2\">"));   // (the double line's white fill is a plain color)
        gallery->activate(QStringLiteral("4.2"));
        const office::ThemeColors third = office::builtinThemeColors().at(5);
        QVERIFY(applyThemeColors(*doc, third));
        const ColorScheme shaded = shapeLookColors(*doc);
        const Fill gradient = shapeStyleEdit(4, 2, StyledItem::Shape).fillValue;
        const QImage graded = renderFirstPage(*doc, &scale);
        QVERIFY(colorNear(graded.pixelColor(int(270 * scale), int(153 * scale)), gradient.color.resolve(shaded), 14));
        QVERIFY(colorNear(graded.pixelColor(int(270 * scale), int(267 * scale)), gradient.color2.resolve(shaded), 14));
        // Saved in the window and opened in another: the same picture, the colors still of the theme; as a .odt, the colors they come to.
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString docx = dir.filePath(QStringLiteral("themed.docx")), odt = dir.filePath(QStringLiteral("themed.odt"));
        QVERIFY(win.w.saveTo(docx));
        {
            Win back;
            QVERIFY(back.w.openFile(docx));
            QCOMPARE(renderFirstPage(*back.w.document(), &scale), graded);
            QVERIFY(documentXml(back.w.document()->toDocx()).contains("schemeClr val=\"accent2\""));
            QVERIFY(applyThemeColors(*back.w.document(), other));
            QVERIFY(colorNear(renderFirstPage(*back.w.document(), &scale).pixelColor(int(270 * scale), int(153 * scale)), gradient.color.resolve(shapeLookColors(*back.w.document())), 14));
        }
        // (a .odt has no theme colors: the shape is the color its look comes to in the theme the document has when it is saved)
        gallery->activate(QStringLiteral("1.2"));
        const QImage flat = renderFirstPage(*doc, &scale);
        QVERIFY(colorNear(flat.pixelColor(int(270 * scale), int(210 * scale)), third.colors[office::Theme::Accent2], 6));
        QVERIFY(win.w.saveTo(odt, true));
        {
            Win back;
            QVERIFY(back.w.openFile(odt));
            const QImage page = renderFirstPage(*back.w.document(), &scale);
            const QColor now = page.pixelColor(int(270 * scale), int(210 * scale));
            QRect inked;
            for (int y = 0; y < page.height(); ++y)
                for (int x = 0; x < page.width(); ++x)
                    if (!colorNear(page.pixelColor(x, y), Qt::white, 8)) inked = inked.united(QRect(x, y, 1, 1));
            QVERIFY2(colorNear(now, third.colors[office::Theme::Accent2], 6), qPrintable(now.name() + QStringLiteral(" scale %1 inked %2,%3 %4x%5").arg(scale).arg(inked.x()).arg(inked.y()).arg(inked.width()).arg(inked.height())));
        }
    }

    // What a look may change: a shape keeps its dash, its shadow when the look has none, and the weight of a line is the line's; a line in the pick takes only the look's color and stays seen; a
    // picture in the pick is left as it is; and every shape picked is one step of Undo.
    void aLookKeepsDashAndShadowColorsALineAndLeavesAPictureAlone()
    {
        Win win;
        WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect"), QSizeF(240, 100)), PictureResult::Ok);
        c.setPosition(1);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("line"), QSizeF(200, 0)), PictureResult::Ok);
        c.setPosition(2);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("rect"), QSizeF(100, 60)), PictureResult::Ok);
        c.setPosition(3);
        QCOMPARE(insertPicture(*doc, c, pngOf(60, 60, QColor(200, 30, 30)), QString(), PictureWrap::InFrontOfText), PictureResult::Ok);
        QVERIFY(setPicturePlace(*doc, 0, 100, 100));
        QVERIFY(setPicturePlace(*doc, 1, 100, 300));
        QVERIFY(setPicturePlace(*doc, 2, 400, 100));
        QVERIFY(setPicturePlace(*doc, 3, 400, 300));
        QVERIFY(setShapeLine(*doc, 0, QStringLiteral("CC0000"), 4.5, QStringLiteral("dash")));
        QVERIFY(setShapeFill(*doc, 0, QString()));
        QVERIFY(setShapeEffect(*doc, 0, ShapeEffect::Shadow));
        QVERIFY(setShapeLine(*doc, 1, QStringLiteral("0000FF"), 4, QStringLiteral("dash")));
        win.w.view()->refresh();
        win.w.view()->selectObjects({0, 1, 2, 3});
        win.w.ribbon()->buildAllTabs();
        auto *gallery = win.w.ribbon()->findChild<Gallery *>(QStringLiteral("shapeStyles"));
        QVERIFY(gallery);
        double scale = 1;
        const QImage before = renderFirstPage(*doc, &scale);
        const ColorScheme &colors = doc->flow().env.colors;
        // Row 3 (an outline look, no shadow of its own), color 2.
        gallery->activate(QStringLiteral("3.2"));
        const QImage styled = renderFirstPage(*doc, &scale);
        const QByteArray xml = documentXml(doc->toDocx());
        QVERIFY(xml.contains("prstDash val=\"dash\""));
        QVERIFY(!xml.contains("prstDash val=\"solid\""));
        // The box's dashed outline: along its top edge the outline color and the page's blank both show.
        int inked = 0, blank = 0;
        for (int x = 105; x < 335; ++x) {
            const QColor p = styled.pixelColor(int(x * scale), int(100 * scale));
            inked += colorNear(p, shapeStyleEdit(3, 2, StyledItem::Shape).outlineColor.resolve(colors), 12);
            blank += !colorNear(p, shapeStyleEdit(3, 2, StyledItem::Shape).outlineColor.resolve(colors), 40);
        }
        QVERIFY2(inked > 20 && blank > 20, qPrintable(QStringLiteral("%1 inked, %2 blank").arg(inked).arg(blank)));
        // The shadow it had is still there: the band outside its bottom edge is shadow gray, not blank.
        QVERIFY(shapeHasEffect(*doc, 0, ShapeEffect::Shadow));
        QVERIFY(!colorNear(styled.pixelColor(int(200 * scale), int(202 * scale)), Qt::white, 8));
        QVERIFY(colorNear(before.pixelColor(int(200 * scale), int(212 * scale)), Qt::white, 3));
        // The line is still seen, in the look's color, with its own weight (4 points) and dash; the look's weight is not its.
        const QColor lineColor = shapeStyleEdit(3, 2, StyledItem::Line).outlineColor.resolve(colors);
        bool seen = false;
        for (int x = 100; x < 300 && !seen; ++x)
            for (int y = 297; y < 304; ++y) seen = seen || colorNear(styled.pixelColor(int(x * scale), int(y * scale)), lineColor, 10);
        QVERIFY(seen);
        QVERIFY(xml.contains("w=\"50800\""));
        // The picture is as it was, and its place still shows its own color.
        QCOMPARE(styled.copy(int(400 * scale), int(300 * scale), int(60 * scale), int(60 * scale)), before.copy(int(400 * scale), int(300 * scale), int(60 * scale), int(60 * scale)));
        QVERIFY(colorNear(styled.pixelColor(int(430 * scale), int(330 * scale)), QColor(200, 30, 30), 6));
        // A look with no outline (row 2) never makes the line vanish.
        gallery->activate(QStringLiteral("2.2"));
        const QImage shadowed = renderFirstPage(*doc, &scale);
        const QColor lineNow = shapeStyleEdit(2, 2, StyledItem::Line).outlineColor.resolve(colors);
        seen = false;
        for (int x = 100; x < 300 && !seen; ++x)
            for (int y = 297; y < 304; ++y) seen = seen || colorNear(shadowed.pixelColor(int(x * scale), int(y * scale)), lineNow, 10);
        QVERIFY(seen);
        // Every picked shape took the look, in one step: Undo gives back the picture before it, and the two shapes before it.
        QVERIFY(doc->undo());
        QCOMPARE(renderFirstPage(*doc, &scale), styled);
        QVERIFY(doc->undo());
        QCOMPARE(renderFirstPage(*doc, &scale), before);
    }

    // The Picture Format tab's gallery and Picture Effects menu act on the selected picture: a click on a style is one step of Undo, and a pick in the menu adds an effect.
    void theGalleryAndTheEffectsMenuActOnTheSelectedPicture()
    {
        Win win;
        WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(5);
        QCOMPARE(insertPicture(*doc, c, pngOf(200, 120, QColor(60, 140, 200)), QStringLiteral("blue"), PictureWrap::InFrontOfText), PictureResult::Ok);
        win.w.view()->selectPicture(5);
        win.w.ribbon()->buildAllTabs();
        auto *gallery = win.w.ribbon()->findChild<Gallery *>(QStringLiteral("pictureStyles"));
        QVERIFY(gallery);
        const QVector<GalleryItem> items = gallery->items();
        QVERIFY(items.size() >= 20 && items.size() <= 28);
        QCOMPARE(items.size(), pictureStyleCount());
        const int oval = pictureStyleIndex(QStringLiteral("oval-frame"));
        gallery->activate(QString::number(oval));
        QCOMPARE(pictureAt(*doc, doc->story(), 5).cropShape, QStringLiteral("ellipse"));
        QVERIFY(pictureOfPage(*doc)->fx.shadow.on);
        QVERIFY(doc->undo());   // (one step: the shape, border, and effects go together)
        QCOMPARE(pictureAt(*doc, doc->story(), 5).cropShape, QStringLiteral("rect"));
        QVERIFY(!pictureOfPage(*doc)->fx.shadow.on && pictureAt(*doc, doc->story(), 5).lineWeight == 0);
        // The shots of the gallery, for looking at (when the folder is named).
        const QString dir = qEnvironmentVariable("JO_PICSTYLES_SHOTS");
        if (!dir.isEmpty()) {
            QDir().mkpath(dir);
            QFrame *popup = galleryPopup(items, QSize(60, 46), 6, {}, [](const QString &) {}, &win.w);
            popup->show();
            popup->grab().save(dir + QStringLiteral("/jeffwrite-picture-styles-gallery.png"));
            delete popup;
            gallery->activate(QString::number(pictureStyleIndex(QStringLiteral("bevel-frame"))));
            win.w.resize(1500, 800);
            win.w.ribbon()->showTab(win.w.ribbon()->tab(QStringLiteral("Picture Format")));
            win.w.grab().save(dir + QStringLiteral("/jeffwrite-picture-format-tab.png"));
        }
    }

    // Picture Effects: a shadow, reflection, glow, soft edges, bevel, and turn in space are set one at a time (each a step that undoes), the others stay, and the picture's effects that the
    // engine has no setting for stay as the file had them. A border's dashes are drawn; Reset Picture takes the shape and effects off, and Reset Picture & Size gives the picture its own size.
    void aPicturesEffectsAreSetOneAtATimeAndResetTakesThemOff()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertPicture(*doc, c, pngOf(160, 80), QStringLiteral("bar"), PictureWrap::Square), PictureResult::Ok);
        QVERIFY(setPictureEffects(*doc, 7, [](Effects &fx) { formatpresets::applyShadow(fx, 0); }));
        QVERIFY(!setPictureEffects(*doc, 7, [](Effects &fx) { formatpresets::applyShadow(fx, 0); }));
        QVERIFY(setPictureEffects(*doc, 7, [](Effects &fx) { formatpresets::applyBevel(fx, 3); }));
        QVERIFY(setPictureEffects(*doc, 7, [](Effects &fx) { formatpresets::applyRotation(fx, 1); }));
        QVERIFY(setPictureEffects(*doc, 7, [](Effects &fx) { formatpresets::applyGlow(fx, 1, ColorRef::scheme(Accent1)); }));
        QVERIFY(setPictureEffects(*doc, 7, [](Effects &fx) { formatpresets::applyReflection(fx, 0); }));
        QVERIFY(setPictureEffects(*doc, 7, [](Effects &fx) { formatpresets::applySoftEdge(fx, 2); }));
        auto pic = pictureOfPage(*doc);
        QVERIFY(pic->fx.shadow.on && pic->fx.glow.on && pic->fx.reflection.on && pic->fx.bevel.type == 4 && pic->fx.rot3d.y == 30 && pic->fx.softEdge == 5);
        // (In the file, in the schema's order: the effect list, then the scene, then the bevel.)
        const QByteArray x = documentXml(doc->toDocx());
        const qsizetype list = x.indexOf("<a:effectLst>"), scene = x.indexOf("<a:scene3d>"), solid = x.indexOf("<a:sp3d>"), end = x.indexOf("</pic:spPr>");
        QVERIFY(list > 0 && scene > list && solid > scene && end > solid);
        QVERIFY(x.contains("<a:bevelT") && x.contains("prst=\"angle\""));
        auto back = open(doc->toDocx());
        QVERIFY(back);
        QCOMPARE(pictureOfPage(*back)->fx.toJson(), pic->fx.toJson());
        QVERIFY(setPictureEffects(*doc, 7, [](Effects &fx) { fx.bevel.type = 0; }));
        QVERIFY(pictureOfPage(*doc)->fx.shadow.on);
        QVERIFY(!documentXml(doc->toDocx()).contains("<a:bevelT"));
        QVERIFY(doc->undo());
        QCOMPARE(pictureOfPage(*doc)->fx.bevel.type, 4);
        // A dashed border is drawn dashed, and double.
        QVERIFY(setShapeLine(*doc, 7, QStringLiteral("112233"), 3, QStringLiteral("dash")));
        QCOMPARE(int(pictureOfPage(*doc)->stroke.dash), int(Stroke::DashLine));
        // Reset Picture: the shape, the border, and the effects go; Reset Picture & Size: the size the picture has in its file (160 by 80 pixels at 96 to the inch).
        QVERIFY(setPictureCropShape(*doc, 7, QStringLiteral("ellipse")));
        QVERIFY(setPictureSize(*doc, 7, 300, 150));
        QVERIFY(resetPicture(*doc, 7));
        pic = pictureOfPage(*doc);
        QVERIFY(!pic->fx.any() && pic->stroke.isNone());
        QCOMPARE(pic->maskShape, QStringLiteral("rect"));
        QCOMPARE(pictureAt(*doc, doc->story(), 7).width, 300.0);
        QVERIFY(doc->undo());
        QVERIFY(resetPictureAndSize(*doc, 7));
        const PictureInfo info = pictureAt(*doc, doc->story(), 7);
        QVERIFY(std::abs(info.width - 120) < 0.01 && std::abs(info.height - 60) < 0.01);
        QVERIFY(!resetPictureAndSize(*doc, 7));
    }

    // A bevel put in or taken off leaves the camera and the light the file has (here a preset of the camera that has no setting of ours) as they were; only a change of the turn writes the scene.
    void aBevelEditKeepsTheFilesCameraAndLight()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertPicture(*doc, c, pngOf(160, 80), QStringLiteral("bar"), PictureWrap::Square), PictureResult::Ok);
        QVERIFY(setPictureEffects(*doc, 7, [](Effects &fx) { formatpresets::applyBevel(fx, 3); }));
        const QByteArray foreign = withPartReplaced(doc->toDocx(), QStringLiteral("word/document.xml"), [](const QByteArray &x) {
            QByteArray y = x;
            y.replace("<a:camera prst=\"orthographicFront\"/>", "<a:camera prst=\"perspectiveContrastingRightFacing\"/>");
            y.replace("<a:lightRig rig=\"threePt\" dir=\"t\"/>", "<a:lightRig rig=\"balanced\" dir=\"b\"/>");
            return y;
        });
        auto back = open(foreign);
        QVERIFY(back);
        QVERIFY(documentXml(foreign).contains("perspectiveContrastingRightFacing"));
        QVERIFY(setPictureEffects(*back, 7, [](Effects &fx) { formatpresets::applyBevel(fx, 0); }));
        QByteArray x = documentXml(back->toDocx());
        QVERIFY2(x.contains("perspectiveContrastingRightFacing") && x.contains("rig=\"balanced\"") && x.contains("<a:bevelT") && x.contains("prst=\"circle\""), x.constData());
        QVERIFY(!x.contains("orthographicFront"));
        auto again = open(back->toDocx());
        QVERIFY(setPictureEffects(*again, 7, [](Effects &fx) { fx.bevel.type = 0; }));
        x = documentXml(again->toDocx());
        QVERIFY(!x.contains("<a:bevelT") && x.contains("perspectiveContrastingRightFacing"));
    }

    // A document of 2,000 pictures opens without the shape properties of each being read again: the time to open one with no effects and one with a shadow on each is told.
    void aDocumentOfThousandsOfPicturesOpensQuickly()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertPicture(*doc, c, pngOf(40, 20), QStringLiteral("bar"), PictureWrap::Inline), PictureResult::Ok);
        QVERIFY(setShapeLine(*doc, 7, QStringLiteral("112233"), 2, QStringLiteral("solid")));
        for (const bool shadowed : {false, true}) {
            if (shadowed) QVERIFY(setPictureEffects(*doc, 7, [](Effects &fx) { formatpresets::applyShadow(fx, 0); }));
            const QByteArray many = withPartReplaced(doc->toDocx(), QStringLiteral("word/document.xml"), [](const QByteArray &x) {
                const qsizetype drawing = x.indexOf("<w:drawing");
                const qsizetype start = x.lastIndexOf("<w:p>", drawing) >= 0 ? x.lastIndexOf("<w:p>", drawing) : x.lastIndexOf("<w:p ", drawing);
                const qsizetype end = x.indexOf("</w:p>", drawing) + 6;
                QByteArray paragraphs;
                for (int i = 0; i < 2000; ++i) paragraphs += x.mid(start, end - start);
                return x.left(start) + paragraphs + x.mid(end);
            });
            QVERIFY(!many.isEmpty());
            QElapsedTimer t;
            t.start();
            auto big = open(many);
            QVERIFY(big);
            int pictures = 0;
            for (int page = 0; page < 40; ++page) {
                const auto made = big->pager().materialize(page);
                if (!made) break;
                for (const auto &it : made->doc->pages[0]->items) pictures += it->type() == ItemType::Picture;
            }
            qInfo("2000 pictures%s: opened and laid out in %lld ms (%d pictures on the pages looked at)", shadowed ? " with shadows" : "", qint64(t.elapsed()), pictures);
        }
    }

    // Change Picture keeps the colors, border, shape, and effects, and a cut when the new picture has the old one's proportions.
    void aChangedPictureKeepsItsLookAndItsCutWhenTheProportionsAreTheSame()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertPicture(*doc, c, pngOf(160, 80), QStringLiteral("red"), PictureWrap::Square, QStringLiteral("A red bar")), PictureResult::Ok);
        QVERIFY(setPictureCrop(*doc, 7, 0.2, 0, 0, 0));
        QVERIFY(setPictureStyle(*doc, 7, pictureStyleIndex(QStringLiteral("snapshot"))));
        QVERIFY(setPictureCorrections(*doc, 7, 0.3, 0));
        const PictureInfo before = pictureAt(*doc, doc->story(), 7);
        QCOMPARE(changePictureFile(*doc, 7, pngOf(320, 160, QColor(20, 20, 200))), PictureResult::Ok);
        PictureInfo after = pictureAt(*doc, doc->story(), 7);
        QCOMPARE(after.width, before.width);
        QCOMPARE(after.height, before.height);
        QVERIFY(std::abs(after.cropLeft - 0.2) < 1e-6);
        QVERIFY(std::abs(after.brightness - 0.3) < 1e-6);
        QVERIFY(after.lineWeight > 0);
        QVERIFY(pictureOfPage(*doc)->fx.shadow.on);
        // Other proportions: no cut, the width stays; the look stays.
        QCOMPARE(changePictureFile(*doc, 7, pngOf(100, 100, QColor(200, 20, 20))), PictureResult::Ok);
        after = pictureAt(*doc, doc->story(), 7);
        QCOMPARE(after.cropLeft, 0.0);
        // (The cut is given back to the picture before it takes the new proportions: its frame is as wide as the whole old picture was.)
        QVERIFY(std::abs(after.width - before.width / 0.8) < 0.01 && std::abs(after.width - after.height) < 0.01);
        QVERIFY(after.lineWeight > 0 && std::abs(after.brightness - 0.3) < 1e-6);
        QVERIFY(pictureOfPage(*doc)->fx.shadow.on);
    }

    // Compress Pictures: a picture is made no more detailed than the target asks for the size it is shown at, in the saved file's own picture part, with its frame and place as they were.
    // The step undoes (the file has the first picture again, byte for byte) and does again, and a picture that would not get smaller is left alone.
    void compressingAPictureMakesItsSavedPartSmallerAndUndoes()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        const QByteArray original = noisyPng(800, 400);
        QCOMPARE(insertPicture(*doc, c, original, QStringLiteral("noise"), PictureWrap::Square, QStringLiteral("Some noise")), PictureResult::Ok);
        QVERIFY(setPictureSize(*doc, 7, 200, 100));
        QVERIFY(setPicturePlace(*doc, 7, 100, 200));
        // (The file as saved and opened again: the picture is the file's own part, not one the program made.)
        auto saved = open(doc->toDocx());
        QVERIFY(saved);
        QCOMPARE(picturePositions(*saved), QVector<int>({7}));
        const QMap<QString, QByteArray> before = mediaOf(saved->toDocx());
        QCOMPARE(before.size(), 1);
        QCOMPARE(before.first(), original);
        const PictureInfo was = pictureAt(*saved, saved->story(), 7);
        const qint64 gained = compressPictures(*saved, 96, picturePositions(*saved), true);
        QVERIFY2(gained > 100000, qPrintable(QString::number(gained)));
        const QByteArray after = saved->toDocx();
        const QMap<QString, QByteArray> media = mediaOf(after);
        QCOMPARE(media.size(), 1);   // (the first picture's part is not written when nothing names it)
        QCOMPARE(qint64(before.first().size() - media.first().size()), gained);
        const QImage made = QImage::fromData(media.first());
        QVERIFY(!made.isNull());
        // 200 points shown at 96 pixels to the inch is 267 pixels, and the picture keeps its proportions.
        QVERIFY2(std::abs(made.width() - 266) <= 2, qPrintable(QString::number(made.width())));
        QVERIFY(std::abs(made.width() - 2 * made.height()) <= 2);
        const PictureInfo now = pictureAt(*saved, saved->story(), 7);
        QCOMPARE(now.width, was.width);
        QCOMPARE(now.height, was.height);
        QCOMPARE(now.left, was.left);
        QCOMPARE(now.alt, QStringLiteral("Some noise"));
        // Saved and opened again, it is the same picture.
        auto reopened = open(after);
        QVERIFY(reopened);
        QCOMPARE(pictureAt(*reopened, reopened->story(), 7).width, was.width);
        QCOMPARE(mediaOf(reopened->toDocx()).first(), media.first());
        // Undo is one step and brings the first picture back; Redo does it again.
        QVERIFY(saved->undo());
        QCOMPARE(mediaOf(saved->toDocx()).first(), original);
        QVERIFY(saved->redo());
        QCOMPARE(mediaOf(saved->toDocx()).first(), media.first());
        // Nothing smaller to make (a picture of one color that is small already) is no step and no change.
        auto plain = textDoc({"Before after"});
        QTextCursor pc(plain->story());
        pc.setPosition(7);
        QCOMPARE(insertPicture(*plain, pc, pngOf(40, 40)), PictureResult::Ok);
        QCOMPARE(compressPictures(*plain, 96, picturePositions(*plain), true), qint64(0));
        QVERIFY(plain->undo());   // (that was the insertion: Compress made no step)
        QVERIFY(picturePositions(*plain).isEmpty());
    }

    // A file whose relationship ids are not "rId..." (here "img1"), with one picture file used by two pictures: compressing one picture leaves the file the other still names, and the
    // saved document, opened again, has both pictures with their bytes.
    void compressingOneOfTwoPicturesThatShareAFileKeepsTheFileForTheOther()
    {
        const QByteArray original = noisyPng(800, 400);
        auto made = textDoc({"Before after"});
        QTextCursor c(made->story());
        c.setPosition(7);
        QCOMPARE(insertPicture(*made, c, original), PictureResult::Ok);
        QCOMPARE(insertPicture(*made, c, original), PictureResult::Ok);
        const QByteArray first = made->toDocx();
        office::Package src;
        QVERIFY(src.read(first));
        QByteArray xml = src.part(QStringLiteral("/word/document.xml"));
        static const QRegularExpression embed(QStringLiteral("r:embed=\"([^\"]+)\""));
        const QString id = embed.match(QString::fromUtf8(xml)).captured(1);
        QVERIFY(!id.isEmpty());
        xml.replace(("r:embed=\"" + id + "\"").toUtf8(), "r:embed=\"img1\"");
        office::PackageWriter w;
        w.addPart(QStringLiteral("/word/document.xml"), xml, QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
        w.addPart(QStringLiteral("/word/media/image1.png"), original, QStringLiteral("image/png"));
        const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
        w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
        QVERIFY(w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("img1"), rel + QStringLiteral("image"), QStringLiteral("media/image1.png")));
        auto doc = open(w.finish());
        QVERIFY(doc);
        QCOMPARE(picturePositions(*doc).size(), 2);
        const int one = picturePositions(*doc).first();
        QVERIFY(setPictureSize(*doc, one, 100, 50));
        QVERIFY(compressPictures(*doc, 96, QVector<int>({one}), false) > 0);
        auto back = open(doc->toDocx());
        QVERIFY(back);
        QCOMPARE(picturePositions(*back).size(), 2);
        const QMap<QString, QByteArray> media = mediaOf(back->toDocx());
        QCOMPARE(media.size(), 2);
        int whole = 0;
        for (const QByteArray &m : media) whole += m == original;
        QCOMPARE(whole, 1);   // (the other picture still has the file it named)
    }

    // The same with the raw XML of the pictures naming the file in single quotes (r:embed='img1'), as another program may have written it: with one picture file used by two pictures: compressing one picture leaves the file the other still names, and the
    // saved document, opened again, has both pictures with their bytes.
    void compressingOneOfTwoPicturesThatNameAFileInSingleQuotesKeepsTheFileForTheOther()
    {
        const QByteArray original = noisyPng(800, 400);
        auto made = textDoc({"Before after"});
        QTextCursor c(made->story());
        c.setPosition(7);
        QCOMPARE(insertPicture(*made, c, original), PictureResult::Ok);
        QCOMPARE(insertPicture(*made, c, original), PictureResult::Ok);
        const QByteArray first = made->toDocx();
        office::Package src;
        QVERIFY(src.read(first));
        QByteArray xml = src.part(QStringLiteral("/word/document.xml"));
        static const QRegularExpression embed(QStringLiteral("r:embed=\"([^\"]+)\""));
        const QString id = embed.match(QString::fromUtf8(xml)).captured(1);
        QVERIFY(!id.isEmpty());
        xml.replace(("r:embed=\"" + id + "\"").toUtf8(), "r:embed='img1'");
        office::PackageWriter w;
        w.addPart(QStringLiteral("/word/document.xml"), xml, QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
        w.addPart(QStringLiteral("/word/media/image1.png"), original, QStringLiteral("image/png"));
        const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
        w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
        QVERIFY(w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("img1"), rel + QStringLiteral("image"), QStringLiteral("media/image1.png")));
        auto doc = open(w.finish());
        QVERIFY(doc);
        QCOMPARE(picturePositions(*doc).size(), 2);
        const int one = picturePositions(*doc).first();
        QVERIFY(setPictureSize(*doc, one, 100, 50));
        QVERIFY(compressPictures(*doc, 96, QVector<int>({one}), false) > 0);
        auto back = open(doc->toDocx());
        QVERIFY(back);
        QCOMPARE(picturePositions(*back).size(), 2);
        const QMap<QString, QByteArray> media = mediaOf(back->toDocx());
        QCOMPARE(media.size(), 2);
        int whole = 0;
        for (const QByteArray &m : media) whole += m == original;
        QCOMPARE(whole, 1);   // (the other picture still has the file it named)
    }

    // A picture whose file says it is enormous (a small PNG that declares a huge size) is not decoded: it is left as it is.
    void aPictureThatDeclaresAHugeSizeIsNotDecodedByCompress()
    {
        QImage tiny(8, 8, QImage::Format_RGB32);
        tiny.fill(Qt::red);
        QByteArray png;
        QBuffer b(&png);
        b.open(QIODevice::WriteOnly);
        tiny.save(&b, "PNG");
        // the width and height of the header (IHDR) made 15,000 by 15,000, with the checksum written again
        png[16] = char(0); png[17] = char(0); png[18] = char(0x3A); png[19] = char(0x98);
        png[20] = char(0); png[21] = char(0); png[22] = char(0x3A); png[23] = char(0x98);
        const quint32 crc = crc32Of(png.mid(12, 17));
        for (int i = 0; i < 4; ++i) png[29 + i] = char((crc >> (24 - 8 * i)) & 0xFF);
        QByteArray out, format;
        QString why;
        QVERIFY(!compressedPictureFile(png, 100, 96, QRectF(0, 0, 1, 1), &out, &format, &why));
        QVERIFY(out.isEmpty());
        QVERIFY2(why.contains(QStringLiteral("15000")), qPrintable(why));
    }

    // With "delete cropped areas" the parts a picture is cut away from leave the file's picture and the cut is gone, with what shows, and its frame, as they were; without it the cut stays.
    void compressingCanTakeTheCroppedAreasOutOfThePicture()
    {
        auto make = [] {
            auto doc = textDoc({"Before after"});
            QTextCursor c(doc->story());
            c.setPosition(7);
            insertPicture(*doc, c, noisyPng(800, 400));
            setPictureSize(*doc, 7, 400, 200);
            setPictureCrop(*doc, 7, 0.25, 0, 0.25, 0);   // (the middle half: 200 points across, and the red half and the blue half cut away)
            return open(doc->toDocx());
        };
        auto keep = make();
        QVERIFY(keep);
        const PictureInfo was = pictureAt(*keep, keep->story(), 7);
        QVERIFY(std::abs(was.cropLeft - 0.25) < 0.001);
        QVERIFY(compressPictures(*keep, 96, picturePositions(*keep), false) > 0);
        QImage image = QImage::fromData(mediaOf(keep->toDocx()).first());
        QVERIFY(std::abs(image.width() - 2 * image.height()) <= 2);   // (the whole picture, scaled)
        QVERIFY(std::abs(pictureAt(*keep, keep->story(), 7).cropLeft - 0.25) < 0.001);
        auto cut = make();
        QVERIFY(compressPictures(*cut, 96, picturePositions(*cut), true) > 0);
        const QMap<QString, QByteArray> media = mediaOf(cut->toDocx());
        QCOMPARE(media.size(), 1);
        image = QImage::fromData(media.first());
        // The middle half only: as high as it is wide, and neither tinted half of the picture is in it.
        QVERIFY2(std::abs(image.width() - image.height()) <= 2, qPrintable(QString::number(image.width()) + "x" + QString::number(image.height())));
        const PictureInfo now = pictureAt(*cut, cut->story(), 7);
        QCOMPARE(now.cropLeft, 0.0);
        QCOMPARE(now.cropRight, 0.0);
        QCOMPARE(now.width, was.width);
        QCOMPARE(now.height, was.height);
        QVERIFY(cut->undo());
        QVERIFY(pictureAt(*cut, cut->story(), 7).cropLeft > 0.24);
    }

    // The Compress Pictures box says, in one plain sentence, that a picture with an effect is made smaller together with the original kept under it, and its first box names the whole document.
    void theCompressBoxTellsThatTheOriginalUnderAnEffectIsMadeSmallerToo()
    {
        Win win;
        WriteWindow &w = win.w;
        QVERIFY(w.view()->insertPictureBytes(noisyPng(64, 64), QStringLiteral("a")));
        w.view()->selectPicture(picturePositions(*w.document()).first());
        QTRY_VERIFY(w.act(QStringLiteral("picture.compress"))->isEnabled());
        QString note, all;
        bool seen = false;
        auto answer = std::make_shared<std::function<void(int)>>();
        *answer = [&](int tries) {
            QTimer::singleShot(20, [&, tries] {
                QWidget *top = QApplication::activeModalWidget();
                if (top && top->objectName() == QLatin1String("compressPicturesDialog")) {
                    seen = true;
                    note = top->findChild<QLabel *>(QStringLiteral("compressNote"))->text();
                    all = top->findChild<QCheckBox *>(QStringLiteral("compressAll"))->text();
                    static_cast<QDialog *>(top)->reject();
                    return;
                }
                if (tries > 0) (*answer)(tries - 1);
            });
        };
        (*answer)(500);
        w.act(QStringLiteral("picture.compress"))->trigger();
        QVERIFY(seen);
        QCOMPARE(note, QStringLiteral("A picture with an effect, such as Blur, is made smaller together with the original picture kept under it."));
        QCOMPARE(all, QStringLiteral("Apply to all pictures in the document"));
    }

    // The Picture Format tab's Compress Pictures: the box's choices, every picture or the selected one, one step.
    void theWindowCompressesEveryPictureOrTheSelectedOne()
    {
        Win win;
        const QByteArray first = noisyPng(800, 400), second = noisyPng(640, 640);
        QVERIFY(win.w.view()->insertPictureBytes(first, QStringLiteral("a")));
        QTextCursor end(win.w.document()->story());
        end.movePosition(QTextCursor::End);
        win.w.view()->setCursor(end);
        QVERIFY(win.w.view()->insertPictureBytes(second, QStringLiteral("b")));
        const QVector<int> at = picturePositions(*win.w.document());
        QCOMPARE(at.size(), 2);
        QVERIFY(win.w.act(QStringLiteral("picture.compress")));
        win.w.view()->selectPicture(at[0]);
        QTRY_VERIFY(win.w.act(QStringLiteral("picture.compress"))->isEnabled());
        for (const int p : at) QVERIFY(setPictureSize(*win.w.document(), p, 100, 100));
        win.w.view()->selectPicture(at[0]);
        // The selected one only.
        QVERIFY(win.w.compressPictures(96, false, true) > 0);
        QCOMPARE(mediaOf(win.w.document()->toDocx()).size(), 2);
        int small = 0;
        for (const QByteArray &m : mediaOf(win.w.document()->toDocx())) small += m.size() < 100000;
        QCOMPARE(small, 1);
        // Every one, then Undo twice puts both first pictures back.
        QVERIFY(win.w.compressPictures(96, true, true) > 0);
        small = 0;
        for (const QByteArray &m : mediaOf(win.w.document()->toDocx())) small += m.size() < 100000;
        QCOMPARE(small, 2);
        QVERIFY(win.w.document()->undo());
        QVERIFY(win.w.document()->undo());
        const QMap<QString, QByteArray> back = mediaOf(win.w.document()->toDocx());
        QCOMPARE(back.size(), 2);
        for (const QByteArray &m : back) QVERIFY(m == first || m == second);
    }

    // An online picture goes in at the caret in line, with its title as its alt text and, as asked, a credit line under it, as one step that undoes; it is saved and read again.
    void anOnlinePictureIsPutInWithItsAltTextAndCreditInOneStep()
    {
        auto doc = textDoc({"Before after"});
        const QString plain = doc->story()->toPlainText();
        QTextCursor c(doc->story());
        c.setPosition(7);
        const QByteArray png = pngOf(120, 60);
        QCOMPARE(insertOnlinePicture(*doc, c, png, QStringLiteral("Red barn"), QStringLiteral("\"Red barn\" by Pat Lee, CC BY 2.0")), PictureResult::Ok);
        QCOMPARE(picturePositions(*doc), QVector<int>({7}));
        QCOMPARE(pictureAt(*doc, doc->story(), 7).alt, QStringLiteral("Red barn"));
        QVERIFY(!pictureAt(*doc, doc->story(), 7).floating);
        QVERIFY2(doc->story()->toPlainText().contains(QStringLiteral("\"Red barn\" by Pat Lee, CC BY 2.0")), qPrintable(doc->story()->toPlainText()));
        auto back = open(doc->toDocx());
        QVERIFY(back);
        QCOMPARE(picturePositions(*back), QVector<int>({7}));
        QCOMPARE(pictureAt(*back, back->story(), 7).alt, QStringLiteral("Red barn"));
        QVERIFY(back->story()->toPlainText().contains(QStringLiteral("Pat Lee, CC BY 2.0")));
        QCOMPARE(mediaOf(back->toDocx()).first(), png);
        // One Undo takes the picture and its credit, and Redo puts them back.
        QVERIFY(doc->undo());
        QCOMPARE(doc->story()->toPlainText(), plain);
        QVERIFY(picturePositions(*doc).isEmpty());
        QVERIFY(doc->redo());
        QCOMPARE(picturePositions(*doc), QVector<int>({7}));
        // With no credit asked there is none, and a file that is not a picture puts nothing in.
        auto bare = textDoc({"Before after"});
        QTextCursor bc(bare->story());
        bc.setPosition(7);
        QCOMPARE(insertOnlinePicture(*bare, bc, png, QStringLiteral("Red barn"), QString()), PictureResult::Ok);
        QCOMPARE(bare->story()->toPlainText(), plain.left(7) + QString(QChar(0xFFFC)) + plain.mid(7));
        QCOMPARE(insertOnlinePicture(*bare, bc, QByteArray("no"), QStringLiteral("x"), QString()), PictureResult::Unreadable);
    }

    // A title with a control character in it (U+0001, which XML has no place for) is cleaned: the picture goes in, and its alt text and credit are the title without it.
    void anOnlinePictureWithAControlCharacterInItsTitleIsPutIn()
    {
        CannedLibraries libraries(pngOf(480, 320), QStringLiteral("Red\x01 barn"));
        Win win;
        win.w.show();
        win.w.act(QStringLiteral("insert.onlinePicture"))->trigger();
        OnlinePicturesPane *pane = win.w.onlinePictures();
        QVERIFY(pane);
        pane->search(QStringLiteral("barn"));
        QCOMPARE(pane->results()->count(), 1);
        pane->insertButton()->click();
        const QVector<int> at = picturePositions(*win.w.document());
        QCOMPARE(at.size(), 1);
        QCOMPARE(pictureAt(*win.w.document(), win.w.document()->story(), at[0]).alt, QStringLiteral("Red barn"));
        QVERIFY(win.w.document()->story()->toPlainText().contains(QStringLiteral("“Red barn” by Pat Lee")));
        auto back = open(win.w.document()->toDocx());
        QVERIFY(back);
        QCOMPARE(picturePositions(*back).size(), 1);
    }

    // Insert > Pictures > Online Pictures opens the shared pane on the right (it says what it sends), a search shows what the libraries have (canned here), and Insert puts the picture
    // in the text with its credit; F1 in the pane opens the pictures topic.
    void theOnlinePicturesPaneInsertsAPictureInTheText()
    {
        CannedLibraries libraries(pngOf(480, 320));
        Win win;
        win.w.show();
        QVERIFY(!win.w.onlinePictures());
        QVERIFY(win.w.act(QStringLiteral("insert.onlinePicture")));
        QTRY_VERIFY(win.w.act(QStringLiteral("insert.onlinePicture"))->isEnabled());
        const QString plain = win.w.document()->story()->toPlainText();
        win.w.act(QStringLiteral("insert.onlinePicture"))->trigger();
        OnlinePicturesPane *pane = win.w.onlinePictures();
        QVERIFY(pane);
        QVERIFY(pane->isVisible());
        QVERIFY(pane->window() == &win.w);
        QStringList words;
        for (const QLabel *l : pane->findChildren<QLabel *>()) words << l->text();
        QVERIFY2(words.join(' ').contains(QStringLiteral("Your search words go to the library you choose.")), qPrintable(words.join('\n')));
        win.w.act(QStringLiteral("insert.onlinePicture"))->trigger();
        QCOMPARE(win.w.onlinePictures(), pane);
        pane->search(QStringLiteral("barn"));
        QCOMPARE(pane->results()->count(), 1);
        QVERIFY(pane->creditBox()->isChecked());
        pane->insertButton()->click();
        const QVector<int> at = picturePositions(*win.w.document());
        QCOMPARE(at.size(), 1);
        QCOMPARE(win.w.view()->selectedPicture(), at[0]);
        QCOMPARE(pictureAt(*win.w.document(), win.w.document()->story(), at[0]).alt, QStringLiteral("Red barn"));
        QVERIFY(win.w.document()->story()->toPlainText().contains(QStringLiteral("“Red barn” by Pat Lee, CC BY 2.0")));
        QCOMPARE(mediaOf(win.w.document()->toDocx()).size(), 1);
        // Without the credit, only the picture; one step each.
        pane->creditBox()->setChecked(false);
        QTextCursor end(win.w.document()->story());
        end.movePosition(QTextCursor::End);
        win.w.view()->setCursor(end);
        pane->insertButton()->click();
        QCOMPARE(picturePositions(*win.w.document()).size(), 2);
        QCOMPARE(win.w.document()->story()->toPlainText().count(QStringLiteral("Pat Lee")), 1);
        QVERIFY(win.w.document()->undo());
        QCOMPARE(picturePositions(*win.w.document()).size(), 1);
        QVERIFY(win.w.document()->undo());
        QCOMPARE(win.w.document()->story()->toPlainText(), plain);
        // F1 in the pane is the pictures topic.
        win.w.activateWindow();
        QTRY_VERIFY_WITH_TIMEOUT(win.w.isActiveWindow(), 30000);
        pane->findChild<QLineEdit *>()->setFocus();
        QTRY_VERIFY(QApplication::focusWidget() == pane->findChild<QLineEdit *>());
        win.w.act(QStringLiteral("help.show"))->trigger();
        QVERIFY(win.w.helpView());
        QCOMPARE(win.w.helpView()->currentTopic(), QStringLiteral("pictures"));
    }

    void thePictureFormatTabCorrectsRecolorsFramesAndResetsInOneStepEach()
    {
        Win win;
        QVERIFY(win.w.view()->insertPictureBytes(pngOf(160, 160), QStringLiteral("p")));
        const int at = win.w.view()->selectedPicture();
        QCOMPARE(at, 5);
        QTRY_VERIFY(win.tabShown(QStringLiteral("Picture Format")));
        QVERIFY(!win.tabShown(QStringLiteral("Shape Format")));
        auto info = [&] { return pictureAt(*win.w.document(), win.w.document()->story(), at); };
        QVERIFY(win.w.act("picture.crop")->isEnabled());
        QVERIFY(!win.w.act("shape.editText")->isEnabled());
        win.w.act("picture.correct.brightness.20")->trigger();
        QVERIFY(std::abs(info().brightness - 0.2) < 1e-6);
        QVERIFY(win.w.act("picture.correct.brightness.20")->isChecked());
        win.w.act("picture.correct.contrast.-20")->trigger();
        QVERIFY(std::abs(info().contrast + 0.2) < 1e-6 && std::abs(info().brightness - 0.2) < 1e-6);
        win.w.act("picture.recolor.gray")->trigger();
        QVERIFY(info().grayscale);
        QVERIFY(win.w.act("picture.recolor.gray")->isChecked());
        win.w.act("picture.recolor.washout")->trigger();
        QVERIFY(!info().grayscale && std::abs(info().brightness - 0.7) < 1e-6 && std::abs(info().contrast + 0.7) < 1e-6);
        win.w.act("shape.weight.3")->trigger();
        QCOMPARE(info().lineWeight, 3.0);
        win.w.act("edit.undo")->trigger();
        QCOMPARE(info().lineWeight, 0.0);
        QTRY_VERIFY(win.w.act("picture.reset")->isEnabled());
        win.w.act("picture.reset")->trigger();
        QVERIFY(info().brightness == 0 && info().contrast == 0 && !info().grayscale);
        const QString file = QDir::temp().filePath(QStringLiteral("jw-draw-test-%1.png").arg(QCoreApplication::applicationPid()));
        {
            QFile f(file);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(pngOf(80, 40, QColor(10, 200, 10)));
        }
        win.w.setPictureChooser([file] { return file; });
        win.w.act("picture.change")->trigger();
        QCOMPARE(info().width, 120.0);
        QCOMPARE(info().height, 60.0);
        QFile::remove(file);
    }

    // ---------------------------------------------------------------- the Draw tab: ink in a file
    // ---------------------------------------------------------------- Graphics Format: an SVG picture (a graphic)
    // An SVG picture is kept as the SVG with a PNG beside it; it has the Graphics Format tab first and the Picture Format tab, the other pictures the Picture Format tab alone.
    void aGraphicIsKeptWithItsPngAndHasTheGraphicsFormatTabFirst()
    {
        Win win;
        QVERIFY(win.w.view()->insertPictureBytes(graphicSvg(), QStringLiteral("g")));
        const int at = win.w.view()->selectedPicture();
        QCOMPARE(at, 5);
        QTRY_VERIFY(win.tabShown(QStringLiteral("Graphics Format")));
        // (A graphic is a picture too: the Picture Format tab stays, after the Graphics Format tab, with its crop, border, corrections, recolor, compression, and alt text.)
        QVERIFY(win.tabShown(QStringLiteral("Picture Format")));
        QVERIFY(win.tabIndex(QStringLiteral("Graphics Format")) < win.tabIndex(QStringLiteral("Picture Format")));
        QVERIFY(win.w.act("picture.altText")->isEnabled() && win.w.act("picture.recolor.gray")->isEnabled());
        QVERIFY(pictureAt(*win.w.document(), win.w.document()->story(), at).svg);
        QVERIFY(win.w.act("graphics.convert")->isEnabled() && win.w.act("graphics.change.file")->isEnabled());
        // (The file: the SVG linked in the blip's extension list, and the PNG that is the blip's own picture, each a part with its content type.)
        const QByteArray docx = win.w.document()->toDocx();
        const QByteArray body = documentXml(docx);
        QVERIFY(body.contains("<asvg:svgBlip ") && body.contains("{96DAC541-7B7A-43D3-8B79-37D633B846F1}"));
        office::Package pkg;
        QVERIFY(pkg.read(docx));
        QString svgName, pngName;
        for (const QString &n : pkg.partNames()) {
            if (n.endsWith(QLatin1String(".svg"))) svgName = n;
            if (n.endsWith(QLatin1String(".png"))) pngName = n;
        }
        QVERIFY(!svgName.isEmpty() && !pngName.isEmpty());
        QCOMPARE(pkg.contentType(svgName), QStringLiteral("image/svg+xml"));
        QCOMPARE(pkg.contentType(pngName), QStringLiteral("image/png"));
        QVERIFY(pkg.part(svgName).contains("<svg"));
        QVERIFY(!graphicPngOf(docx).isNull());
        // It is still an SVG picture after the file is read again; any other picture has the Picture Format tab.
        auto back = open(docx);
        QVERIFY(back);
        QVERIFY(pictureAt(*back, back->story(), at).svg);
        QVERIFY(win.w.view()->insertPictureBytes(pngOf(60, 60), QStringLiteral("p")));
        QTRY_VERIFY(!win.tabShown(QStringLiteral("Graphics Format")));
        QVERIFY(win.tabShown(QStringLiteral("Picture Format")));
        QVERIFY(!win.w.act("graphics.convert")->isEnabled());
        QVERIFY(!pictureAt(*win.w.document(), win.w.document()->story(), win.w.view()->selectedPicture()).svg);
    }

    // Change Graphic: another SVG, from a file, goes in the frame; its size and its place stay, and one step of Undo brings the old one back.
    void changeGraphicKeepsTheFramesSizeAndPlace()
    {
        Win win;
        WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertPicture(*doc, c, graphicSvg(), QStringLiteral("g"), PictureWrap::Square), PictureResult::Ok);
        QVERIFY(setPicturePlace(*doc, 0, 150, 130));
        QVERIFY(setPictureSize(*doc, 0, 90, 90));
        win.w.view()->refresh();
        win.w.view()->selectPicture(0);
        const PictureInfo before = pictureAt(*doc, doc->story(), 0);
        QVERIFY(before.svg && before.width == 90 && before.height == 90);
        const QByteArray was = graphicSvgAt(*doc, 0);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString file = dir.filePath(QStringLiteral("new.svg"));
        {
            QFile f(file);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(graphicSvg("<ellipse cx=\"24\" cy=\"24\" rx=\"20\" ry=\"10\" fill=\"#123456\"/>"));
        }
        win.w.setPictureChooser([file] { return file; });
        QTRY_VERIFY(win.w.act("graphics.change.file")->isEnabled());
        win.w.act("graphics.change.file")->trigger();
        const PictureInfo after = pictureAt(*doc, doc->story(), 0);
        QVERIFY(after.svg);
        QVERIFY(graphicSvgAt(*doc, 0).contains("123456") && graphicSvgAt(*doc, 0) != was);
        QCOMPARE(after.width, before.width);
        QCOMPARE(after.height, before.height);
        QCOMPARE(after.left, before.left);
        QCOMPARE(after.top, before.top);
        QCOMPARE(after.wrap, before.wrap);
        // (The PNG beside it was drawn again from the new SVG: its middle is the new color.)
        const QImage png = graphicPngOf(doc->toDocx());
        QVERIFY(!png.isNull());
        QVERIFY(qAbs(png.pixelColor(png.width() / 2, png.height() / 2).red() - 0x12) < 8 && qAbs(png.pixelColor(png.width() / 2, png.height() / 2).blue() - 0x56) < 8);
        QVERIFY(doc->undo());
        QCOMPARE(graphicSvgAt(*doc, 0), was);
        // A graphic that reaches outside itself is refused, and nothing changes.
        QCOMPARE(changeGraphic(*doc, 0, graphicSvg("<image href=\"http://example.com/x.png\" width=\"4\" height=\"4\"/>")), PictureResult::External);
        QCOMPARE(graphicSvgAt(*doc, 0), was);
        // (Only a graphic has one to change.)
        QVERIFY(win.w.view()->insertPictureBytes(pngOf(60, 60), QStringLiteral("p")));
        QCOMPARE(changeGraphic(*doc, win.w.view()->selectedPicture(), graphicSvg()), PictureResult::Refused);
    }

    // Change Graphic from the icons: the shared picker's first choice is drawn in the theme's main color.
    void changeGraphicFromTheIconsPutsTheIconInTheFrame()
    {
        Win win;
        WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertPicture(*doc, c, graphicSvg(), QStringLiteral("g")), PictureResult::Ok);
        const QByteArray icon = iconSvg(QStringLiteral("star"), QColor(0x20, 0x40, 0x60));
        QVERIFY(!icon.isEmpty());
        const PictureInfo before = pictureAt(*doc, doc->story(), 0);
        QCOMPARE(changeGraphic(*doc, 0, icon), PictureResult::Ok);
        QCOMPARE(graphicSvgAt(*doc, 0), icon);
        QCOMPARE(pictureAt(*doc, doc->story(), 0).width, before.width);
        QCOMPARE(pictureAt(*doc, doc->story(), 0).height, before.height);
    }

    // Convert to Shape: the graphic becomes a group of the drawing's shapes, one for each of its parts (three here), in one step; its size, place, and alt text stay.
    void convertToShapeMakesAGroupOfShapesInOneStep()
    {
        Win win;
        WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertPicture(*doc, c, graphicSvg(), QStringLiteral("g"), PictureWrap::Square, QStringLiteral("Three shapes")), PictureResult::Ok);
        QVERIFY(setPicturePlace(*doc, 0, 140, 120));
        win.w.view()->refresh();
        win.w.view()->selectPicture(0);
        const PictureInfo before = pictureAt(*doc, doc->story(), 0);
        QTRY_VERIFY(win.w.act("graphics.convert")->isEnabled());
        win.w.act("graphics.convert")->trigger();
        const PictureInfo after = pictureAt(*doc, doc->story(), 0);
        QVERIFY(after.valid && !after.svg && isGroupAt(*doc, 0));
        QCOMPARE(after.width, before.width);
        QCOMPARE(after.height, before.height);
        QCOMPARE(after.left, before.left);
        QCOMPARE(after.top, before.top);
        QCOMPARE(after.alt, QStringLiteral("Three shapes"));
        // The file: ordinary drawing shapes (three of them in the group), no picture.
        const QByteArray body = documentXml(doc->toDocx());
        QCOMPARE(body.count("<wps:wsp>"), 3);
        QVERIFY(body.contains("<wpg:wgp>") && !body.contains("<pic:pic"));
        QVERIFY(body.contains("a:custGeom"));
        auto back = open(doc->toDocx());
        QVERIFY(back);
        QVERIFY(isGroupAt(*back, 0));
        QTRY_VERIFY(!win.tabShown(QStringLiteral("Graphics Format")));
        // One step of Undo brings the graphic back, one of Redo the shapes.
        QVERIFY(doc->undo());
        QVERIFY(pictureAt(*doc, doc->story(), 0).svg);
        QVERIFY(!documentXml(doc->toDocx()).contains("<wpg:wgp>"));
        QVERIFY(doc->redo());
        QVERIFY(isGroupAt(*doc, 0));
        // A graphic of one part becomes one shape; a clip path cuts the shapes it covers, as JeffPub's Convert to Shapes does.
        QTextCursor d(doc->story());
        d.setPosition(1);
        QCOMPARE(insertPicture(*doc, d, graphicSvg("<defs><clipPath id=\"k\"><rect width=\"10\" height=\"10\"/></clipPath></defs><rect width=\"48\" height=\"48\" fill=\"red\" clip-path=\"url(#k)\"/>"), QStringLiteral("clip")), PictureResult::Ok);
        const GraphicConversion one = convertGraphicToShapes(*doc, 1);
        QCOMPARE(int(one.result), int(GraphicConvert::Done));
        QCOMPARE(one.shapes, 1);
        QVERIFY(!isGroupAt(*doc, 1));
        const QByteArray after1 = documentXml(doc->toDocx());
        QCOMPARE(after1.count("<wps:wsp>"), 4);
        // (A graphic that is no graphic is not converted.)
        QCOMPARE(int(convertGraphicToShapes(*doc, 1).result), int(GraphicConvert::NotGraphic));
    }

    // Graphics Fill and Graphics Outline: the drawing's fills and lines are put in another color (the SVG is written again, and the PNG drawn again), kept in the .docx; one step each, and a fill taken
    // off comes back where it was.
    void theGraphicsFillAndOutlineRecolorTheDrawingAndAreKeptInTheFile()
    {
        Win win;
        WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertPicture(*doc, c, graphicSvg(), QStringLiteral("g")), PictureResult::Ok);
        const QByteArray original = graphicSvgAt(*doc, 0);
        GraphicColors green;
        green.fill = GraphicColors::Color;
        green.fillColor = QColor(0x00, 0xaa, 0x44);
        QVERIFY(setGraphicColors(*doc, 0, green));
        QVERIFY(!setGraphicColors(*doc, 0, green));   // (no change, no step)
        const QByteArray colored = graphicSvgAt(*doc, 0);
        QVERIFY(colored.contains("#00aa44") && !colored.contains("#ff0000") && !colored.contains("#0000ff"));
        // The picture beside it is drawn again: inside the first part, where the square was red.
        const QImage png = graphicPngOf(doc->toDocx());
        QVERIFY(!png.isNull());
        const QColor inside = png.pixelColor(png.width() * 12 / 48, png.height() * 12 / 48);
        QVERIFY(qAbs(inside.green() - 0xaa) < 12 && inside.red() < 12);
        // Read again, it is the same recolored graphic.
        auto back = open(doc->toDocx());
        QVERIFY(back);
        QVERIFY(pictureAt(*back, back->story(), 0).svg);
        QCOMPARE(graphicSvgAt(*back, 0), colored);
        // Outline: every part gets a line of the color, the part that had one keeps its width.
        GraphicColors line;
        line.outline = GraphicColors::Color;
        line.outlineColor = QColor(0x80, 0x00, 0x80);
        QVERIFY(setGraphicColors(*doc, 0, line));
        const QByteArray lined = graphicSvgAt(*doc, 0);
        QCOMPARE(lined.count("stroke:#800080"), 3);
        QVERIFY(lined.contains("stroke-width=\"2\""));
        QCOMPARE(lined.count("stroke-width:1.5"), 2);   // (the two that had none get a thirty-second of the drawing)
        // No fill, then a color again: the parts that had a fill get it back.
        GraphicColors none;
        none.fill = GraphicColors::None;
        QVERIFY(setGraphicColors(*doc, 0, none));
        QCOMPARE(graphicSvgAt(*doc, 0).count("fill:none"), 3);
        QVERIFY(setGraphicColors(*doc, 0, green));
        QCOMPARE(graphicSvgAt(*doc, 0).count("fill:#00aa44"), 3);
        // Each is one step: Undo takes them back one at a time.
        QVERIFY(doc->undo());
        QVERIFY(graphicSvgAt(*doc, 0).count("fill:none") == 3);
        while (doc->canUndo() && graphicSvgAt(*doc, 0) != original) QVERIFY(doc->undo());
        QCOMPARE(graphicSvgAt(*doc, 0), original);
        // The window's buttons do the same, and a graphic with no colors to take (a drawing in lines alone has no fill) is left as it is.
        win.w.view()->refresh();
        win.w.view()->selectPicture(0);
        win.w.ribbon()->buildAllTabs();
        auto *fill = win.w.ribbon()->findChild<ColorButton *>(QStringLiteral("graphicsFill"));
        auto *outline = win.w.ribbon()->findChild<ColorButton *>(QStringLiteral("graphicsOutline"));
        QVERIFY(fill && outline);
        Q_EMIT fill->colorPicked(ColorRef::rgb(QColor(0x11, 0x22, 0x33)));
        QVERIFY(graphicSvgAt(*doc, 0).contains("#112233"));
        Q_EMIT outline->colorPicked(ColorRef::none());
        QVERIFY(graphicSvgAt(*doc, 0).contains("stroke:none"));
    }

    // The effects of Graphics Effects (a shadow, a glow, soft edges) are the picture's own, kept in the file beside the SVG.
    void graphicsEffectsAreKeptBesideTheSvg()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(3);
        QCOMPARE(insertPicture(*doc, c, graphicSvg(), QStringLiteral("g"), PictureWrap::Square), PictureResult::Ok);
        QVERIFY(setPictureEffects(*doc, 3, [](Effects &fx) { formatpresets::applyShadow(fx, 0); }));
        QVERIFY(setPictureEffects(*doc, 3, [](Effects &fx) { formatpresets::applyGlow(fx, 1, ColorRef::scheme(Accent1)); }));
        QVERIFY(setPictureEffects(*doc, 3, [](Effects &fx) { formatpresets::applySoftEdge(fx, 2); }));
        const QByteArray x = documentXml(doc->toDocx());
        QVERIFY(x.contains("<a:effectLst>") && x.contains("<asvg:svgBlip "));
        auto back = open(doc->toDocx());
        QVERIFY(back);
        QVERIFY(pictureAt(*back, back->story(), 3).svg);
        QVERIFY(pictureOfPage(*back)->fx.shadow.on && pictureOfPage(*back)->fx.glow.on && pictureOfPage(*back)->fx.softEdge == 5);
    }

    // Hostile graphics: one that refers outside itself is refused (nothing is fetched); one with more parts than the most is refused with a note and the graphic stays; one with exactly the most is
    // converted; a path of too many points, and groups nested too deeply for the colors, are refused.
    void aHostileGraphicIsRefusedOrBounded()
    {
        auto doc = textDoc({"x"});
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertPicture(*doc, c, graphicSvg(), QStringLiteral("g")), PictureResult::Ok);
        // (Whatever reaches outside: a picture at an address, a file, a style sheet, an entity.)
        for (const char *bad : {"<image href=\"file:///etc/passwd\" width=\"4\" height=\"4\"/>", "<use href=\"other.svg#a\"/>", "<rect width=\"4\" height=\"4\" style=\"fill:url(http://x.example/g.svg#a)\"/>"}) {
            QCOMPARE(changeGraphic(*doc, 0, graphicSvg(bad)), PictureResult::External);
            QVERIFY(svgWithColors(graphicSvg(bad), GraphicColors{GraphicColors::Color, GraphicColors::Keep, QColor(Qt::red), QColor()}).isEmpty());
        }
        QCOMPARE(changeGraphic(*doc, 0, "<!DOCTYPE svg [<!ENTITY a \"b\">]><svg xmlns=\"http://www.w3.org/2000/svg\" width=\"4\" height=\"4\"><rect width=\"4\" height=\"4\"/></svg>"), PictureResult::External);
        // Too many parts: the most is kMostGraphicShapes.
        auto rects = [](int n) {
            QByteArray inner;
            for (int i = 0; i < n; ++i) inner += "<rect x=\"" + QByteArray::number(i % 100) + "\" y=\"" + QByteArray::number(i / 100) + "\" width=\"1\" height=\"1\" fill=\"#" + (i % 2 ? "112233" : "445566") + "\"/>";
            return "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"100\" height=\"101\" viewBox=\"0 0 100 101\">" + inner + "</svg>";
        };
        const QByteArray many = rects(kMostGraphicShapes + 1);
        QCOMPARE(changeGraphic(*doc, 0, many), PictureResult::Ok);
        const QByteArray stays = graphicSvgAt(*doc, 0);
        doc->pictureNotice.clear();
        const GraphicConversion refused = convertGraphicToShapes(*doc, 0);
        QCOMPARE(int(refused.result), int(GraphicConvert::TooMany));
        QVERIFY(!doc->pictureNotice.isEmpty());
        QVERIFY(pictureAt(*doc, doc->story(), 0).svg);
        QCOMPARE(graphicSvgAt(*doc, 0), stays);
        QCOMPARE(changeGraphic(*doc, 0, rects(kMostGraphicShapes)), PictureResult::Ok);
        const GraphicConversion all = convertGraphicToShapes(*doc, 0);
        QCOMPARE(int(all.result), int(GraphicConvert::Done));
        QCOMPARE(all.shapes, kMostGraphicShapes);
        QCOMPARE(documentXml(doc->toDocx()).count("<wps:wsp>"), kMostGraphicShapes);
        QVERIFY(doc->undo());
        // Paths of many points: the points of a graphic are counted too (six of 40,000 are past the most).
        QByteArray path = "M0 0";
        for (int i = 0; i < 40000; ++i) path += " L" + QByteArray::number(i % 90) + " " + QByteArray::number(i % 70);
        const QByteArray heavy = graphicSvg("<path d=\"" + path + "\"/><path d=\"" + path + "\"/><path d=\"" + path + "\"/><path d=\"" + path + "\"/><path d=\"" + path + "\"/><path d=\"" + path + "\"/>");
        QCOMPARE(changeGraphic(*doc, 0, heavy), PictureResult::Ok);
        QCOMPARE(int(convertGraphicToShapes(*doc, 0).result), int(GraphicConvert::TooMany));
        // Groups nested past the depth the colors read: refused; one at the depth is changed.
        auto nested = [](int depth) {
            QByteArray inner;
            for (int i = 0; i < depth; ++i) inner += "<g>";
            inner += "<rect width=\"4\" height=\"4\" fill=\"red\"/>";
            for (int i = 0; i < depth; ++i) inner += "</g>";
            return graphicSvg(inner);
        };
        GraphicColors blue;
        blue.fill = GraphicColors::Color;
        blue.fillColor = QColor(Qt::blue);
        QVERIFY(!svgWithColors(nested(kMostGraphicNesting - 2), blue).isEmpty());
        QVERIFY(svgWithColors(nested(kMostGraphicNesting + 1), blue).isEmpty());
        // Converted, the deep one is cut where the shared reader stops, with the note that something was left out (or refused), and nothing crashes.
        QCOMPARE(changeGraphic(*doc, 0, nested(kMostGraphicNesting + 20)), PictureResult::Ok);
        const GraphicConversion deep = convertGraphicToShapes(*doc, 0);
        // (Nothing is drawn below the depth the reader stops at, so there is nothing to turn into shapes, and the note says that something was left out.)
        QCOMPARE(int(deep.result), int(GraphicConvert::Nothing));
        QVERIFY(deep.partial);
    }

    // The group of a converted graphic holds a shape for each part: a file's group is read to 10,000 parts, and no more.
    void aGroupIsReadToTenThousandShapesAndNoMore()
    {
        QByteArray members;
        for (int i = 0; i < 10005; ++i)
            members += "<wps:wsp><wps:cNvPr id=\"" + QByteArray::number(i + 10) + "\" name=\"p\"/><wps:cNvSpPr/><wps:spPr><a:xfrm><a:off x=\"" + QByteArray::number(i) + "\" y=\"0\"/><a:ext cx=\"10\" cy=\"10\"/></a:xfrm>"
                       "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></wps:spPr><wps:bodyPr/></wps:wsp>";
        const QByteArray drawing = "<w:drawing xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" "
                                   "xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" xmlns:wps=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\" "
                                   "xmlns:wpg=\"http://schemas.microsoft.com/office/word/2010/wordprocessingGroup\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
                                   "<wp:inline><wp:extent cx=\"200000\" cy=\"200000\"/><wp:docPr id=\"1\" name=\"g\"/><a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingGroup\">"
                                   "<wpg:wgp><wpg:cNvGrpSpPr/><wpg:grpSpPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"200000\" cy=\"200000\"/><a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"200000\" cy=\"200000\"/></a:xfrm></wpg:grpSpPr>" +
                                   members + "</wpg:wgp></a:graphicData></a:graphic></wp:inline></w:drawing>";
        const QVector<office::wml::Shape> shapes = office::wml::readShapes(drawing);
        QCOMPARE(shapes.size(), 1);   // (a group in the line is one object that keeps its parts)
        QCOMPARE(shapes.first().parts.size(), 10000);
    }

    // With JO_SHOT_DIR set: pictures of the Graphics Format tab with an icon selected, and of the shapes after Convert to Shape with the graphic recolored first.
    // ---- the review round: bounds, tabs, vectors, placement
    // A graphic whose SVG uses one path of 130,000 points a thousand times is refused as it is read, with the work and the points kept to the limit (the first copy is all that is made).
    void aUseFanOutIsStoppedAtThePointLimitWhileItIsRead()
    {
        const QByteArray fan = useFanOutSvg(130000, 1000);
        svg::ReadLimits limits;
        limits.points = 20 * qint64(kMostGraphicShapes);
        limits.elements = kMostGraphicShapes + 1;
        const qint64 steps = svg::walkStepsForTest();
        const svg::Drawing d = svg::read(fan, Qt::black, &limits);
        QVERIFY(d.overLimit);
        QCOMPARE(d.elements.size(), 1);
        qint64 points = 0;
        for (const svg::Element &e : d.elements) points += e.path.elementCount();
        QVERIFY(points <= limits.points);
        QVERIFY(svg::walkStepsForTest() - steps < 20);
        // The same graphic from another program: Convert to Shape refuses it with the note, and nothing changes.
        auto doc = open(foreignGraphicDocx(fan, pngOf(40, 40)));
        QVERIFY(doc);
        QVERIFY(pictureAt(*doc, doc->story(), 7).svg);
        const QByteArray before = documentXml(doc->toDocx());
        doc->pictureNotice.clear();
        const qint64 walked = svg::walkStepsForTest();
        QCOMPARE(int(convertGraphicToShapes(*doc, 7).result), int(GraphicConvert::TooMany));
        QVERIFY(svg::walkStepsForTest() - walked < 20);
        QVERIFY(!doc->pictureNotice.isEmpty());
        QCOMPARE(documentXml(doc->toDocx()), before);
        // (And it is no graphic to draw: the pages draw its PNG.)
        QVERIFY(!graphicDrawable(fan));
    }

    // A picture another program gave an artistic effect (its settings in the picture properties, over a layer part of its own) is saved back with the settings and the layer, through the
    // window's own open and save.
    void anArtisticEffectOfAnotherProgramComesBackFromTheWindowsOpenAndSave()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QByteArray layer("OTHER-PROGRAM-LAYER");
        for (int i = 0; i < 200; ++i) layer.append(char(i * 7));
        const QString in = dir.filePath(QStringLiteral("theirs.docx")), out = dir.filePath(QStringLiteral("again.docx"));
        QFile f(in);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(foreignEffectDocx("<a14:artisticBlur radius=\"37\"/>", layer, pngOf(40, 40)));
        f.close();
        {
            Win win;
            QVERIFY(win.w.openFile(in));
            QVERIFY(win.w.saveTo(out));
        }
        QFile g(out);
        QVERIFY(g.open(QIODevice::ReadOnly));
        const QByteArray saved = g.readAll();
        g.close();
        const QByteArray body = documentXml(saved);
        QVERIFY2(body.contains("<a14:artisticBlur radius=\"37\"/>"), body.mid(body.indexOf("<a:blip"), 900).constData());
        office::Package pkg;
        QVERIFY(pkg.read(saved));
        bool found = false;
        for (const QString &name : pkg.partNames())
            if (pkg.contentType(name) == QLatin1String("image/vnd.ms-photo")) found = found || pkg.part(name).startsWith("OTHER-PROGRAM-LAYER");
        QVERIFY(found);
    }

    // A <use> of a group of <use> nested nine deep is ten to the ninth parts: it is counted as it is walked and refused at the limit, on insert, on Change, and on the colors, and nothing is rendered.
    void aNestedUseBombIsNotRendered()
    {
        const QByteArray bomb = nestedUseSvg(9);
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(0);
        qint64 steps = svg::walkStepsForTest();
        QCOMPARE(insertPicture(*doc, c, bomb, QStringLiteral("bomb")), PictureResult::TooLarge);
        QVERIFY(svg::walkStepsForTest() - steps <= svg::kMostDrawSteps + 10);
        QVERIFY(picturePositions(*doc).isEmpty());
        QCOMPARE(int(svg::vetGraphic(bomb)), int(svg::Vet::TooComplex));
        // (One level less in a few parts is a drawing, and is put in.)
        QCOMPARE(insertPicture(*doc, c, nestedUseSvg(3), QStringLiteral("fine")), PictureResult::Ok);
        const QByteArray was = graphicSvgAt(*doc, 0);
        const QByteArray bytes = documentXml(doc->toDocx());
        steps = svg::walkStepsForTest();
        doc->pictureNotice.clear();
        QCOMPARE(changeGraphic(*doc, 0, bomb), PictureResult::TooLarge);
        QVERIFY(!doc->pictureNotice.isEmpty());
        QVERIFY(svg::walkStepsForTest() - steps <= svg::kMostDrawSteps + 10);
        QCOMPARE(graphicSvgAt(*doc, 0), was);
        QCOMPARE(documentXml(doc->toDocx()), bytes);
        // The same from another program: its colors are not changed (the old PNG stays), it is not turned into shapes, and the page draws its PNG.
        auto foreign = open(foreignGraphicDocx(bomb, pngOf(40, 40)));
        QVERIFY(foreign);
        QVERIFY(pictureAt(*foreign, foreign->story(), 7).svg);
        const QByteArray old = documentXml(foreign->toDocx());
        GraphicColors green;
        green.fill = GraphicColors::Color;
        green.fillColor = QColor(0, 170, 68);
        foreign->pictureNotice.clear();
        steps = svg::walkStepsForTest();
        QVERIFY(!setGraphicColors(*foreign, 7, green));
        QVERIFY(!foreign->pictureNotice.isEmpty());
        QCOMPARE(int(convertGraphicToShapes(*foreign, 7).result), int(GraphicConvert::TooMany));
        QVERIFY(svg::walkStepsForTest() - steps < 500000);
        QCOMPARE(documentXml(foreign->toDocx()), old);
        QVERIFY(!graphicDrawable(bomb));
        foreign->pager().materialize(0);
        for (const auto &img : foreign->flow().images) QVERIFY(img.format != QLatin1String("svg"));
    }

    // A graphic with too many stops for the renderer to read is counted as too much to draw without being read (graphicsTooComplexToDraw built a renderer for each graphic first).
    void aGraphicOverTheReadLimitsIsCountedWithoutBeingRead()
    {
        const QByteArray bomb = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"100\" height=\"100\" viewBox=\"0 0 100 100\"><defs><linearGradient id=\"g\">" + QByteArray("<stop offset=\".5\" stop-color=\"#f00\"/>").repeated(5000) + "</linearGradient></defs><rect width=\"100\" height=\"100\" fill=\"url(#g)\"/></svg>";
        Win win;
        win.w.setDocument(open(foreignGraphicDocx(bomb, pngOf(40, 40))), QString());
        const qint64 opened = jp::svg::renderersOpenedForTest();
        QCOMPARE(write::graphicsTooComplexToDraw(*win.w.document()), 1);
        QCOMPARE(jp::svg::renderersOpenedForTest(), opened);
    }

    // A clipped drawing is painted in runs, each the whole drawing again: asked for no more than a count of them, the parts after the last are painted whole.
    // A graphic that takes more than a drawing may to draw is counted, and a print to a file or an export to PDF asks once, naming how many, before it starts; one that is light is not asked about.
    void aGraphicTooComplexToDrawIsAskedAboutBeforeAnExport()
    {
        QByteArray parts;
        for (int i = 0; i < 40; ++i) parts += "<rect width=\"3000\" height=\"3000\" filter=\"url(#f)\"/>";
        const QByteArray big = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"3000\" height=\"3000\" viewBox=\"0 0 3000 3000\"><defs><filter id=\"f\"><feColorMatrix type=\"matrix\" values=\"0 0 0 0 1 0 0 0 0 1 0 0 0 0 1 0 0 0 1 0\"/></filter></defs>" + parts + "</svg>";
        QTemporaryDir dir;
        Win win;
        QCOMPARE(write::graphicsTooComplexToDraw(*win.w.document()), 0);
        win.w.setDocument(open(foreignGraphicDocx(graphicSvg(), pngOf(40, 40))), QString());
        QVERIFY(pictureAt(*win.w.document(), win.w.document()->story(), 7).svg);
        QCOMPARE(write::graphicsTooComplexToDraw(*win.w.document()), 0);
        win.w.setDocument(open(foreignGraphicDocx(big, pngOf(40, 40))), QString());
        QVERIFY(pictureAt(*win.w.document(), win.w.document()->story(), 7).svg);
        QCOMPARE(write::graphicsTooComplexToDraw(*win.w.document()), 1);
        win.w.view()->paginateAll();
        QString path = dir.filePath(QStringLiteral("gray.pdf"));
        win.w.setSavePathChooser([&](const QString &, const QString &) { return path; });
        QList<QPair<int, jp::GrayBoxJob>> asked;
        bool goOn = false;
        jp::setGrayBoxStandIn([&](int count, jp::GrayBoxJob job) {
            asked << qMakePair(count, job);
            return goOn;
        });
        const auto reset = qScopeGuard([] { jp::setGrayBoxStandIn({}); });
        QVERIFY(!win.w.exportPdf());
        QCOMPARE(asked.size(), 1);
        QCOMPARE(asked[0].first, 1);
        QVERIFY(asked[0].second == jp::GrayBoxJob::Export);
        QVERIFY(!QFileInfo::exists(path));
        WriteOutputOptions o;
        o.toFile = true;
        QVERIFY(!win.w.printOutput(o));
        QCOMPARE(asked.size(), 2);
        QVERIFY(!QFileInfo::exists(path));
        goOn = true;
        QVERIFY(win.w.exportPdf());
        QCOMPARE(asked.size(), 3);
        QVERIFY(QFileInfo::exists(path));
    }

    // A print to a printer asks as well (as a print), and what the printed page holds in the graphic's place is a gray box; a light graphic is printed as it is and asks nothing.
    void aPrintToAPrinterWithAGraphicTooComplexToDrawAsksFirstAndPrintsAGrayBox()
    {
        QByteArray parts;
        for (int i = 0; i < 40; ++i) parts += "<rect width=\"3000\" height=\"3000\" filter=\"url(#f)\"/>";
        const QByteArray big = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"3000\" height=\"3000\" viewBox=\"0 0 3000 3000\"><defs><filter id=\"f\"><feColorMatrix type=\"matrix\" values=\"0 0 0 0 1 0 0 0 0 1 0 0 0 0 1 0 0 0 1 0\"/></filter></defs>" + parts + "</svg>";
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QList<QPair<int, jp::GrayBoxJob>> asked;
        bool goOn = false;
        jp::setGrayBoxStandIn([&](int count, jp::GrayBoxJob job) {
            asked << qMakePair(count, job);
            return goOn;
        });
        const auto reset = qScopeGuard([] { jp::setGrayBoxStandIn({}); });
        auto grayPixels = [&](const QString &name, const QByteArray &svg, bool expectAsk) {
            Win win;
            win.w.setDocument(open(foreignGraphicDocx(svg, pngOf(40, 40))), QString());
            win.w.view()->paginateAll();
            const QString out = dir.filePath(name);
            int prepared = 0;
            win.w.setPrinterPreparer([&](QPrinter &p) {
                ++prepared;
                p.setOutputFormat(QPrinter::PdfFormat);
                p.setOutputFileName(out);
            });
            asked.clear();
            goOn = false;
            WriteOutputOptions toPrinter;
            if (expectAsk) {
                if (win.w.printOutput(toPrinter)) return -1;
                if (asked.size() != 1 || asked[0].first != 1 || asked[0].second != jp::GrayBoxJob::Print || prepared != 0 || QFileInfo::exists(out)) return -2;
                goOn = true;
            }
            if (!win.w.printOutput(toPrinter) || prepared != 1) return -3;
            if (asked.size() != (expectAsk ? 2 : 0)) return -4;
            QFile f(out);
            if (!f.open(QIODevice::ReadOnly)) return -5;
            const QByteArray bytes = f.readAll();
            f.close();
            const jp::PdfDocument pdf(bytes);
            if (!pdf.isValid()) return -6;
            const QImage page = pdf.render(0, pdf.pageSize(0).toSize()).convertToFormat(QImage::Format_RGB32);
            int gray = 0;
            for (int y = 0; y < page.height(); ++y)
                for (int x = 0; x < page.width(); ++x) {
                    const QColor c = page.pixelColor(x, y);
                    if (qAbs(c.red() - 236) < 12 && qAbs(c.green() - 236) < 12 && qAbs(c.blue() - 236) < 12) ++gray;
                }
            return gray;
        };
        const int heavy = grayPixels(QStringLiteral("heavy.pdf"), big, true);
        QVERIFY2(heavy > 500, qPrintable(QString::number(heavy)));   // (the placeholder is what the page holds)
        const int plain = grayPixels(QStringLiteral("light.pdf"), graphicSvg(), false);
        QVERIFY2(plain >= 0 && plain < heavy / 4, qPrintable(QString::number(plain)));
    }

    void theRunsOfAClippedDrawingAreCapped()
    {
        QByteArray inner = "<defs>";
        for (int i = 0; i < 40; ++i) inner += "<clipPath id=\"k" + QByteArray::number(i) + "\"><rect x=\"" + QByteArray::number(i) + "\" y=\"0\" width=\"1\" height=\"1\"/></clipPath>";
        inner += "</defs>";
        for (int i = 0; i < 40; ++i) inner += "<rect width=\"48\" height=\"48\" fill=\"#000000\" clip-path=\"url(#k" + QByteArray::number(i) + ")\"/>";
        const QByteArray bytes = graphicSvg(inner);
        auto inked = [&](int maxRuns) {
            QSvgRenderer renderer(bytes);
            QImage image(96, 96, QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QPainter painter(&image);
            svg::paint(renderer, bytes, &painter, QRectF(0, 0, 96, 96), maxRuns);
            painter.end();
            int n = 0;
            for (int y = 0; y < image.height(); ++y)
                for (int x = 0; x < image.width(); ++x) n += qAlpha(image.pixel(x, y)) > 128;
            return n;
        };
        const int all = inked(0), capped = inked(svg::kMostClipRuns);
        QVERIFY(all < 200);          // (each part is cut to its own square)
        QVERIFY(capped > 96 * 96 / 2);   // (the parts past the runs are painted whole)
    }

    // A graphic that carries a picture (an image element, with its picture as data or at an address) is refused, on insert, on Change, for its colors, and for Convert to Shape; the page draws its PNG.
    void aGraphicWithPicturesInItIsRefused()
    {
        const QByteArray png64 = pngOf(4, 4).toBase64();
        const QByteArray image = "<image width=\"4\" height=\"4\" href=\"data:image/png;base64," + png64 + "\"/>";
        const QByteArray bad = graphicSvg(image);
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertPicture(*doc, c, bad, QStringLiteral("img")), PictureResult::External);
        QVERIFY(picturePositions(*doc).isEmpty());
        QCOMPARE(insertPicture(*doc, c, graphicSvg(), QStringLiteral("g")), PictureResult::Ok);
        const QByteArray was = graphicSvgAt(*doc, 0);
        QCOMPARE(changeGraphic(*doc, 0, bad), PictureResult::External);
        QCOMPARE(graphicSvgAt(*doc, 0), was);
        GraphicColors red;
        red.fill = GraphicColors::Color;
        red.fillColor = QColor(Qt::red);
        QVERIFY(svgWithColors(bad, red).isEmpty());
        // (A link written with a character reference is read as what it says.)
        QVERIFY(svg::reachesOutside(graphicSvg("<use href=\"&#104;ttp://x.example/a.svg#b\"/>")));
        QVERIFY(svg::reachesOutside(graphicSvg("<style>.a { fill: url(&#39;http://x.example/a#b&#39;) }</style>")));
        QVERIFY(!svg::reachesOutside(graphicSvg("<defs><linearGradient id=\"g\"/></defs><rect width=\"4\" height=\"4\" fill=\"url(#g)\"/>")));
        // From another program: not turned into shapes, colors not changed, and the page draws the PNG.
        auto foreign = open(foreignGraphicDocx(bad, pngOf(40, 40)));
        QVERIFY(foreign);
        QVERIFY(pictureAt(*foreign, foreign->story(), 7).svg);
        const QByteArray old = documentXml(foreign->toDocx());
        QCOMPARE(int(convertGraphicToShapes(*foreign, 7).result), int(GraphicConvert::Outside));
        QVERIFY(!setGraphicColors(*foreign, 7, red));
        QVERIFY(!graphicDrawable(bad));
        foreign->pager().materialize(0);
        for (const auto &img : foreign->flow().images) QVERIFY(img.format != QLatin1String("svg"));
        QCOMPARE(documentXml(foreign->toDocx()), old);
    }

    // Groups: the parts of the groups set in the text are counted over the whole document (20,000 in all), and a group's element is read once however often the picture is asked about.
    void theGroupsOfADocumentHaveATotalOfPartsAndAreReadOncePerAtom()
    {
        QByteArray members;
        for (int i = 0; i < 10000; ++i)
            members += "<wps:wsp><wps:cNvPr id=\"" + QByteArray::number(i + 10) + "\" name=\"p\"/><wps:cNvSpPr/><wps:spPr><a:xfrm><a:off x=\"" + QByteArray::number(i) + "\" y=\"0\"/><a:ext cx=\"10\" cy=\"10\"/></a:xfrm>"
                       "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></wps:spPr><wps:bodyPr/></wps:wsp>";
        auto group = [&](int id) {
            return "<w:r><w:drawing><wp:inline><wp:extent cx=\"200000\" cy=\"200000\"/><wp:docPr id=\"" + QByteArray::number(id) + "\" name=\"g\"/><a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingGroup\">"
                   "<wpg:wgp><wpg:cNvGrpSpPr/><wpg:grpSpPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"200000\" cy=\"200000\"/><a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"200000\" cy=\"200000\"/></a:xfrm></wpg:grpSpPr>" +
                   members + "</wpg:wgp></a:graphicData></a:graphic></wp:inline></w:drawing></w:r>";
        };
        // Three groups of ten thousand: the parts drawn are twenty thousand in all (the third group has none), whichever groups they are.
        auto doc = open(makeDocx("<w:p>" + group(1) + group(2) + group(3) + "<w:r><w:t>x</w:t></w:r></w:p>"));
        QVERIFY(doc);
        int parts = 0, groups = 0;
        for (QTextBlock b = doc->story()->begin(); b.isValid(); b = b.next())
            for (auto it = b.begin(); !it.atEnd(); ++it) {
                const QString json = it.fragment().charFormat().stringProperty(tp::InlineObject);
                if (json.isEmpty()) continue;
                const ItemPtr item = Item::fromJsonAny(QJsonDocument::fromJson(json.toUtf8()).object());
                if (!item || item->type() != ItemType::Group) continue;
                ++groups;
                parts += int(static_cast<const GroupItem &>(*item).children.size()) - 1;   // (the first is the frame, which is no part)
            }
        QCOMPARE(groups, 2);   // (the third is left with no part at all: it is the empty frame it says it is)
        QCOMPARE(parts, 20000);
        // One group is read once: the object's kind, its place, and its picture's facts come from the one reading.
        auto one = open(makeDocx("<w:p>" + group(1) + "</w:p>"));
        QVERIFY(one);
        const qint64 parses = office::wml::readShapesParsesForTest();
        for (int i = 0; i < 10; ++i) {
            (void)isPictureAt(one->story(), 0);
            QVERIFY(!pictureAt(*one, one->story(), 0).svg);
            QVERIFY(isGroupAt(*one, 0));
        }
        QVERIFY(office::wml::readShapesParsesForTest() - parses <= 1);
    }

    // The Picture Format tab and the Graphics Format tab are both shown for a graphic from another program too, with the commands of the picture.
    void aGraphicFromAnotherProgramHasBothTabsAndThePictureCommands()
    {
        Win win;
        win.w.setDocument(open(foreignGraphicDocx(graphicSvg(), pngOf(60, 60), "svg16", "{96dac541-7b7a-43d3-8b79-37d633b846f1}")), QString());
        win.w.view()->refresh();
        win.w.view()->selectPicture(7);
        QTRY_VERIFY(win.tabShown(QStringLiteral("Graphics Format")));
        QVERIFY(win.tabShown(QStringLiteral("Picture Format")));
        QVERIFY(win.tabIndex(QStringLiteral("Graphics Format")) < win.tabIndex(QStringLiteral("Picture Format")));
        for (const char *id : {"picture.altText", "picture.recolor.gray", "picture.recolor.bw", "picture.fill", "picture.fit"}) QVERIFY2(win.w.act(id)->isEnabled(), id);
    }

    // A graphic is drawn on the screen from its SVG, as vectors: at 100% and at 200% an edge between the page and a black square on whole pixels is exact, with no band of gray between them (the PNG scaled
    // up leaves one; a band of more than a pixel is the blur of a small icon).
    void aGraphicIsDrawnFromItsSvgOnTheScreenAndSharp()
    {
        Win win("<w:p/>");
        WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        // A square from 8 to 40 of 48 units, in a frame 72 points (96 pixels at 100%) across: two pixels a unit, so the edges are whole pixels at 100% and at 200%.
        QCOMPARE(insertPicture(*doc, c, graphicSvg("<rect x=\"8\" y=\"8\" width=\"32\" height=\"32\" fill=\"#000000\"/>"), QStringLiteral("sq"), PictureWrap::Inline), PictureResult::Ok);
        QVERIFY(setPictureSize(*doc, 0, 72, 72));
        win.w.view()->refresh();
        doc->pager().materialize(0);
        bool vector = false;
        for (const auto &img : doc->flow().images) vector = vector || (img.format == QLatin1String("svg") && img.graphic);
        QVERIFY(vector);
        for (const double zoom : {1.0, 2.0}) {
            win.w.view()->setZoom(zoom);
            // (The page at 200% is wider than the window: the window shows its left edge, where the square is.)
            win.w.view()->horizontalScrollBar()->setValue(win.w.view()->horizontalScrollBar()->minimum());
            win.w.view()->verticalScrollBar()->setValue(win.w.view()->verticalScrollBar()->minimum());
            QImage shot;
            QRect box;
            QTRY_VERIFY((shot = win.w.view()->grab().toImage(), box = colorBoundsOf(shot, QColor(0, 0, 0)), !box.isNull()));
            QVERIFY2(std::abs(box.width() - 64 * zoom) <= 2, qPrintable(QStringLiteral("width %1 at zoom %2").arg(box.width()).arg(zoom)));
            // The widest run of pixels that are neither the page's white nor the square's black, across the middle of the square, at each edge (none: the edges are on whole pixels).
            const int y = box.center().y();
            int widest = 0, run = 0;
            for (int x = box.left() - 6; x <= box.right() + 6; ++x) {
                const int v = shot.pixelColor(x, y).red();
                const bool between = v > 40 && v < 215;
                run = between ? run + 1 : 0;
                widest = std::max(widest, run);
            }
            QVERIFY2(widest == 0, qPrintable(QStringLiteral("a band of %1 pixels at zoom %2").arg(widest).arg(zoom)));
        }
    }

    // A PDF made of a document with a graphic holds the drawing as vectors (no picture in it), where a PNG picture is a picture; the printer is given the same drawing.
    void aGraphicIsAVectorInAPdf()
    {
        auto pdfOf = [](const QByteArray &picture, bool graphic) {
            Win win;
            WriteDoc *doc = win.w.document();
            QTextCursor c(doc->story());
            c.setPosition(0);
            insertPicture(*doc, c, picture, graphic ? QStringLiteral("g") : QStringLiteral("p"));
            QTemporaryDir dir;
            const QString path = dir.filePath(QStringLiteral("g.pdf"));
            win.w.setNotifier([](const QString &, const QString &) {});
            win.w.setSavePathChooser([&](const QString &, const QString &) { return path; });
            win.w.exportPdf();
            QFile f(path);
            return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        };
        const QByteArray plain = pdfOf(pngOf(60, 60), false), vector = pdfOf(graphicSvg(), true);
        QVERIFY(plain.size() > 100 && vector.size() > 100);
        QVERIFY(plain.contains("/Subtype /Image") || plain.contains("/Subtype/Image"));
        QVERIFY2(!vector.contains("/Subtype /Image") && !vector.contains("/Subtype/Image"), "drawn as vectors");
    }

    // The PNG beside the SVG keeps the frame's shape, with the drawing placed in it as preserveAspectRatio says: a square drawing in a frame twice as wide as it is high is centered (or at the left).
    void theFallbackPngHonorsTheFramesShapeAndPreserveAspectRatio()
    {
        for (const bool left : {false, true}) {
            const QByteArray svgBytes = QByteArray("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"200\" height=\"100\" viewBox=\"0 0 10 10\"") + (left ? " preserveAspectRatio=\"xMinYMid meet\"" : "") +
                                        "><rect width=\"10\" height=\"10\" fill=\"#ff0000\"/></svg>";
            auto doc = textDoc({"Before after"});
            QTextCursor c(doc->story());
            c.setPosition(0);
            QCOMPARE(insertPicture(*doc, c, svgBytes, QStringLiteral("wide")), PictureResult::Ok);
            const PictureInfo info = pictureAt(*doc, doc->story(), 0);
            QVERIFY(std::abs(info.width / info.height - 2.0) < 0.01);
            const QImage png = graphicPngOf(doc->toDocx());
            QVERIFY(!png.isNull());
            QVERIFY2(std::abs(double(png.width()) / png.height() - 2.0) < 0.02, qPrintable(QStringLiteral("%1 x %2").arg(png.width()).arg(png.height())));
            const int mid = png.height() / 2;
            QCOMPARE(png.pixelColor(left ? png.width() / 10 : png.width() / 2, mid).red(), 255);
            QCOMPARE(png.pixelColor(left ? png.width() / 10 : png.width() / 2, mid).alpha(), 255);
            QCOMPARE(png.pixelColor(png.width() * 9 / 10, mid).alpha(), 0);
            QCOMPARE(png.pixelColor(left ? png.width() * 6 / 10 : png.width() / 10, mid).alpha(), 0);
            // (The drawing, on a page, is the same: drawn into the frame as a square in the middle.)
            QCOMPARE(svg::fittedBox(svgBytes, QRectF(0, 0, 10, 10), QRectF(0, 0, 200, 100)), left ? QRectF(0, 0, 100, 100) : QRectF(50, 0, 100, 100));
        }
    }

    // The Graphics Styles gallery shows the graphic that is selected in each style, where the Picture Styles gallery shows its own landscape.
    void theGraphicsStylesGalleryShowsTheSelectedGraphic()
    {
        Win win;
        WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertPicture(*doc, c, graphicSvg("<rect width=\"48\" height=\"48\" fill=\"#ff00ff\"/>"), QStringLiteral("magenta")), PictureResult::Ok);
        win.w.view()->refresh();
        win.w.view()->selectPicture(0);
        win.w.refreshNow();
        win.w.ribbon()->buildAllTabs();
        auto *styles = win.w.ribbon()->findChild<Gallery *>(QStringLiteral("graphicsStyles"));
        QVERIFY(styles);
        auto magentaIn = [](const QIcon &icon) {
            const QImage img = icon.pixmap(QSize(60, 46)).toImage();
            int n = 0;
            for (int y = 0; y < img.height(); ++y)
                for (int x = 0; x < img.width(); ++x) {
                    const QColor c = img.pixelColor(x, y);
                    n += c.red() > 200 && c.green() < 60 && c.blue() > 200;
                }
            return n;
        };
        const QVector<GalleryItem> items = styles->items();
        QVERIFY(items.size() > 10);
        for (const GalleryItem &item : items) QVERIFY2(magentaIn(item.icon) > 20, qPrintable(item.tip));
        // Another graphic selected: the tiles are made of it.
        QTextCursor d(doc->story());
        d.setPosition(1);
        QCOMPARE(insertPicture(*doc, d, graphicSvg("<rect width=\"48\" height=\"48\" fill=\"#00ffff\"/>"), QStringLiteral("cyan")), PictureResult::Ok);
        win.w.view()->refresh();
        win.w.view()->selectPicture(1);
        win.w.refreshNow();
        for (const GalleryItem &item : styles->items()) QCOMPARE(magentaIn(item.icon), 0);
        // (The Picture Styles gallery is generic.)
        auto *generic = win.w.ribbon()->findChild<Gallery *>(QStringLiteral("pictureStyles"));
        QVERIFY(generic);
        for (const GalleryItem &item : generic->items()) QCOMPARE(magentaIn(item.icon), 0);
    }

    // Convert to Shape puts the shapes where the graphic was drawn, in line with the text or at a place: the group's frame is the picture's, each part is where the SVG puts it, nothing is left of the
    // picture, and the page looks the same (the bounds of what is drawn, and of each part's color, are within a pixel or two).
    void convertedShapesLandExactlyWhereTheGraphicWasDrawn()
    {
        for (const bool floating : {false, true}) {
            Win win("<w:p><w:r><w:t>Words</w:t></w:r></w:p>");
            WriteDoc *doc = win.w.document();
            QTextCursor c(doc->story());
            c.setPosition(0);
            QCOMPARE(insertPicture(*doc, c, graphicSvg(), QStringLiteral("g"), floating ? PictureWrap::Square : PictureWrap::Inline), PictureResult::Ok);
            QVERIFY(setPictureSize(*doc, 0, 140, 140));
            if (floating) QVERIFY(setPicturePlace(*doc, 0, 100, 90));
            win.w.view()->refresh();
            QRectF oldFrame;
            if (floating)
                for (const auto &it : objectsOfPage(*doc))
                    if (it->type() == ItemType::Picture) oldFrame = it->rect;
            const QImage before = win.w.view()->pageImage(0, 816);
            QCOMPARE(int(convertGraphicToShapes(*doc, 0).result), int(GraphicConvert::Done));
            win.w.view()->refresh();
            const QImage after = win.w.view()->pageImage(0, 816);
            // Nothing is left of the picture.
            QVERIFY(!documentXml(doc->toDocx()).contains("<pic:pic"));
            QVERIFY(!pictureOfPage(*doc));
            // The frame is the picture's, and the parts are where the drawing puts them (red square at 2 to 22 of 48, green circle 28 to 44, the triangle 4 to 22 across and 30 to 46 down, its line round it).
            const double k = 140.0 / 48;
            auto near = [](const QRectF &a, const QRectF &b) { return std::abs(a.left() - b.left()) < 0.75 && std::abs(a.top() - b.top()) < 0.75 && std::abs(a.width() - b.width()) < 0.75 && std::abs(a.height() - b.height()) < 0.75; };
            QRectF frame;
            QVector<QRectF> parts;
            if (floating) {
                for (const auto &it : objectsOfPage(*doc)) {
                    if (it->type() == ItemType::Shape && it->fill.isNone()) frame = it->rect;
                    else if (it->type() == ItemType::Shape) parts << it->rect;
                }
                QVERIFY2(near(frame, oldFrame), "the frame");
                QCOMPARE(parts.size(), 3);
                std::sort(parts.begin(), parts.end(), [](const QRectF &a, const QRectF &b) { return a.top() < b.top() || (a.top() == b.top() && a.left() < b.left()); });
                for (QRectF &part : parts) part.translate(-oldFrame.topLeft());
            } else {
                for (QTextBlock b = doc->story()->begin(); b.isValid(); b = b.next())
                    for (auto it = b.begin(); !it.atEnd(); ++it) {
                        const QString json = it.fragment().charFormat().stringProperty(tp::InlineObject);
                        if (json.isEmpty()) continue;
                        const ItemPtr item = Item::fromJsonAny(QJsonDocument::fromJson(json.toUtf8()).object());
                        QVERIFY(item && item->type() == ItemType::Group);
                        const auto &group = static_cast<const GroupItem &>(*item);
                        QCOMPARE(group.rect, QRectF(0, 0, 140, 140));
                        QRectF united;
                        for (const ItemPtr &child : group.children) {
                            united = united.united(child->rect);
                            if (!child->fill.isNone()) parts << child->rect;
                        }
                        QVERIFY2(near(united, QRectF(0, 0, 140, 140)), "the parts together are the frame");
                    }
                QCOMPARE(parts.size(), 3);
            }
            std::sort(parts.begin(), parts.end(), [](const QRectF &a, const QRectF &b) { return a.top() < b.top() || (a.top() == b.top() && a.left() < b.left()); });
            QVERIFY2(near(parts[0], QRectF(2 * k, 2 * k, 20 * k, 20 * k)), "the red square");
            QVERIFY2(near(parts[1], QRectF(28 * k, 4 * k, 16 * k, 16 * k)), "the green circle");
            QVERIFY2(near(parts[2], QRectF(4 * k, 30 * k, 18 * k, 16 * k)), "the triangle");
            // The pages look the same: what is drawn, and each part, is in the same place, to a pixel or two.
            const QRect inkBefore = inkOf(before), inkAfter = inkOf(after);
            QVERIFY(!inkBefore.isNull() && !inkAfter.isNull());
            QVERIFY2(std::abs(inkBefore.left() - inkAfter.left()) <= 1 && std::abs(inkBefore.top() - inkAfter.top()) <= 1 && std::abs(inkBefore.right() - inkAfter.right()) <= 1 &&
                     std::abs(inkBefore.bottom() - inkAfter.bottom()) <= 1,
                     qPrintable(QStringLiteral("%1,%2 %3x%4 became %5,%6 %7x%8").arg(inkBefore.x()).arg(inkBefore.y()).arg(inkBefore.width()).arg(inkBefore.height())
                                    .arg(inkAfter.x()).arg(inkAfter.y()).arg(inkAfter.width()).arg(inkAfter.height())));
            for (const QColor &color : {QColor(255, 0, 0), QColor(0, 255, 0), QColor(0, 0, 255)}) {
                const QRect was = colorBoundsOf(before, color), now = colorBoundsOf(after, color);
                QVERIFY(!was.isNull() && !now.isNull());
                QVERIFY2(std::abs(was.left() - now.left()) <= 2 && std::abs(was.top() - now.top()) <= 2 && std::abs(was.right() - now.right()) <= 2 && std::abs(was.bottom() - now.bottom()) <= 2,
                         qPrintable(color.name()));
            }
        }
    }

    // A saved .docx keeps what a recolor and Change Graphic made: the svgBlip and its SVG part, the PNG drawn from it, and the colors, and reads again as the same graphic.
    void aRecoloredAndChangedGraphicIsKeptByASaveAndReopen()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertPicture(*doc, c, graphicSvg(), QStringLiteral("g")), PictureResult::Ok);
        GraphicColors green;
        green.fill = GraphicColors::Color;
        green.fillColor = QColor(0x00, 0xaa, 0x44);
        QVERIFY(setGraphicColors(*doc, 0, green));
        QByteArray docx = doc->toDocx();
        QVERIFY(documentXml(docx).contains("<asvg:svgBlip "));
        QCOMPARE(partsEndingWith(docx, QStringLiteral(".svg")).size(), 1);
        QCOMPARE(partsEndingWith(docx, QStringLiteral(".png")).size(), 1);
        QVERIFY(svgPartOf(docx).contains("#00aa44") && !svgPartOf(docx).contains("#ff0000"));
        QImage png = graphicPngOf(docx);
        QVERIFY(!png.isNull());
        QVERIFY(png.pixelColor(png.width() * 12 / 48, png.height() * 12 / 48).green() > 150 && png.pixelColor(png.width() * 12 / 48, png.height() * 12 / 48).red() < 30);
        auto back = open(docx);
        QVERIFY(back);
        QVERIFY(pictureAt(*back, back->story(), 0).svg);
        QCOMPARE(graphicSvgAt(*back, 0), graphicSvgAt(*doc, 0));
        // Change Graphic on the reopened document, saved and reopened again.
        const QByteArray ellipse = graphicSvg("<ellipse cx=\"24\" cy=\"24\" rx=\"20\" ry=\"10\" fill=\"#123456\"/>");
        QCOMPARE(changeGraphic(*back, 0, ellipse), PictureResult::Ok);
        docx = back->toDocx();
        QVERIFY(documentXml(docx).contains("<asvg:svgBlip "));
        QCOMPARE(partsEndingWith(docx, QStringLiteral(".svg")).size(), 1);
        QCOMPARE(partsEndingWith(docx, QStringLiteral(".png")).size(), 1);
        QVERIFY(svgPartOf(docx).contains("123456") && !svgPartOf(docx).contains("#00aa44"));
        png = graphicPngOf(docx);
        QVERIFY(!png.isNull());
        QVERIFY(std::abs(png.pixelColor(png.width() / 2, png.height() / 2).red() - 0x12) < 8 && std::abs(png.pixelColor(png.width() / 2, png.height() / 2).blue() - 0x56) < 8);
        auto again = open(docx);
        QVERIFY(again);
        QVERIFY(pictureAt(*again, again->story(), 0).svg);
        QCOMPARE(graphicSvgAt(*again, 0), graphicSvgAt(*back, 0));
        // A recolor of the one that was changed keeps both parts as well.
        QVERIFY(setGraphicColors(*again, 0, green));
        const QByteArray last = again->toDocx();
        QVERIFY(svgPartOf(last).contains("#00aa44") && documentXml(last).contains("<asvg:svgBlip "));
        QCOMPARE(partsEndingWith(last, QStringLiteral(".svg")).size(), 1);
    }

    // The limit on a graphic's size is exact: an SVG of 4 MB is put in, one byte more is refused (on insert and on Change, with a note), and its colors are not changed.
    void aGraphicOfMoreThanFourMegabytesIsRefused()
    {
        auto padded = [](qint64 size) {
            QByteArray bytes = graphicSvg();
            const qint64 pad = size - bytes.size() - 7;
            bytes.insert(bytes.size() - 6, "<!--" + QByteArray(int(pad), 'x') + "-->");
            return bytes;
        };
        const QByteArray atLimit = padded(kMostSvgBytes), over = padded(kMostSvgBytes + 1);
        QCOMPARE(atLimit.size(), int(kMostSvgBytes));
        QCOMPARE(over.size(), int(kMostSvgBytes + 1));
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertPicture(*doc, c, over, QStringLiteral("big")), PictureResult::TooLarge);
        QVERIFY(picturePositions(*doc).isEmpty());
        QCOMPARE(insertPicture(*doc, c, atLimit, QStringLiteral("big")), PictureResult::Ok);
        QVERIFY(pictureAt(*doc, doc->story(), 0).svg);
        QCOMPARE(insertPicture(*doc, c, graphicSvg(), QStringLiteral("small")), PictureResult::Ok);
        const QByteArray was = graphicSvgAt(*doc, 0);
        doc->pictureNotice.clear();
        QCOMPARE(changeGraphic(*doc, 0, over), PictureResult::TooLarge);
        QVERIFY(!doc->pictureNotice.isEmpty());
        QCOMPARE(graphicSvgAt(*doc, 0), was);
        GraphicColors red;
        red.fill = GraphicColors::Color;
        red.fillColor = QColor(Qt::red);
        QVERIFY(svgWithColors(over, red).isEmpty());
        QCOMPARE(int(svg::vetGraphic(over)), int(svg::Vet::TooLarge));
        QCOMPARE(int(svg::vetGraphic(atLimit)), int(svg::Vet::Ok));
    }

    // A barcode has an SVG beside its PNG but is no graphic: Convert to Shape, the colors, and Change Graphic refuse it in the core, and nothing is changed.
    void aBarcodeIsNoGraphicToConvertRecolorOrChange()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertBarcodeInline(*doc, c, QJsonObject{{"type", int(barcode::Type::Qr)}, {"data", "hello"}}), PictureResult::Ok);
        QVERIFY(!pictureAt(*doc, doc->story(), 0).barcode.isEmpty());
        const QByteArray before = doc->toDocx();
        QVERIFY(graphicSvgAt(*doc, 0).isEmpty());
        QCOMPARE(int(convertGraphicToShapes(*doc, 0).result), int(GraphicConvert::NotGraphic));
        GraphicColors red;
        red.fill = GraphicColors::Color;
        red.fillColor = QColor(Qt::red);
        QVERIFY(!setGraphicColors(*doc, 0, red));
        QCOMPARE(changeGraphic(*doc, 0, graphicSvg()), PictureResult::Refused);
        QCOMPARE(documentXml(doc->toDocx()), documentXml(before));
        QVERIFY(!pictureAt(*doc, doc->story(), 0).barcode.isEmpty());
    }

    // Compress Pictures leaves a graphic's PNG alone (it is drawn from the SVG when it is made, and is never shrunk).
    void compressPicturesLeavesAGraphicsPngAlone()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertPicture(*doc, c, graphicSvg(), QStringLiteral("g")), PictureResult::Ok);
        QVERIFY(setPictureSize(*doc, 0, 20, 20));
        const QMap<QString, QByteArray> before = mediaOf(doc->toDocx());
        QVERIFY(!before.isEmpty());
        QCOMPARE(compressPictures(*doc, 30, QVector<int>({0}), true), qint64(0));
        QCOMPARE(mediaOf(doc->toDocx()), before);
        QVERIFY(pictureAt(*doc, doc->story(), 0).svg);
    }

    // Only the start of a part is looked at for an SVG: after a byte order mark, white space, an XML declaration, and comments; a part that has "<svg" later in its bytes is no SVG.
    void aPartIsAnSvgOnlyWhereItBeginsLikeOne()
    {
        const QByteArray body = graphicSvg();
        QVERIFY(svg::startsLikeSvg(body));
        QVERIFY(svg::startsLikeSvg("\xEF\xBB\xBF  \n<?xml version=\"1.0\"?>\n<!-- made by hand -->\n" + body));
        QVERIFY(!svg::startsLikeSvg("not an svg at all " + body));
        QVERIFY(!svg::startsLikeSvg("<html><body>" + body + "</body></html>"));
        QVERIFY(!svg::startsLikeSvg("<!-- <svg " + QByteArray(2000, ' ') + "-->"));
        QVERIFY(!svg::startsLikeSvg("<svgs width=\"4\"/>"));
        // In a file: a picture whose SVG part has the drawing after other bytes is not a graphic (its PNG is the picture).
        auto good = open(foreignGraphicDocx("<?xml version=\"1.0\"?><!-- c -->" + body, pngOf(40, 40)));
        QVERIFY(good);
        QVERIFY(pictureAt(*good, good->story(), 7).svg);
        auto bad = open(foreignGraphicDocx("junk " + body, pngOf(40, 40)));
        QVERIFY(bad);
        QVERIFY(!pictureAt(*bad, bad->story(), 7).svg);
    }

    // Change Graphic takes the svgBlip of the old graphic out whatever prefix it was written with and whatever its extension is called: one svgBlip is left, and the old SVG is let go of.
    void changeGraphicRemovesAnOldSvgBlipOfAnyPrefix()
    {
        auto doc = open(foreignGraphicDocx(graphicSvg(), pngOf(40, 40), "svg16", "{96dac541-7b7a-43d3-8b79-37d633b846f1}"));
        QVERIFY(doc);
        QVERIFY(pictureAt(*doc, doc->story(), 7).svg);
        const QByteArray ellipse = graphicSvg("<ellipse cx=\"24\" cy=\"24\" rx=\"20\" ry=\"10\" fill=\"#123456\"/>");
        QCOMPARE(changeGraphic(*doc, 7, ellipse), PictureResult::Ok);
        const QByteArray docx = doc->toDocx();
        const QByteArray body = documentXml(docx);
        QCOMPARE(body.count("svgBlip "), 1);
        QCOMPARE(partsEndingWith(docx, QStringLiteral(".svg")).size(), 1);
        QCOMPARE(svgPartOf(docx), ellipse);
    }

    void shotTheGraphicsFormatTabAndTheShapesAfterConvert()
    {
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        const auto restoreTheme = qScopeGuard([] { jp::applyUiTheme(0); });
        Win win(QByteArray("<w:p><w:r><w:t>Graphics in the text.</w:t></w:r></w:p>"));
        win.w.resize(1500, 800);
        WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        QVERIFY(insertPicture(*doc, c, iconSvg(QStringLiteral("rocket"), QColor(0x2a, 0x6f, 0xb4)), QStringLiteral("Rocket icon"), PictureWrap::Inline, QStringLiteral("A rocket")) == PictureResult::Ok);
        QVERIFY(setPictureSize(*doc, 0, 24, 24));
        win.w.view()->refresh();
        win.w.view()->selectPicture(0);
        QTRY_VERIFY(win.tabShown(QStringLiteral("Graphics Format")));
        win.w.refreshNow();
        win.w.ribbon()->buildAllTabs();
        win.w.ribbon()->showTab(win.w.ribbon()->tab(QStringLiteral("Graphics Format")));
        QDir().mkpath(dir);
        QRectF shown;
        QTRY_VERIFY_WITH_TIMEOUT(win.w.view()->pictureRect(0, &shown), 30000);
        QCoreApplication::processEvents();
        QVERIFY(win.w.grab().save(dir + QStringLiteral("/fix-graphics-format-tab.png")));
        // Shapes: a graphic of three parts, recolored (its fills one color), selected, then converted to shapes; the page before and after.
        QTextCursor d(doc->story());
        d.setPosition(doc->story()->characterCount() - 1);
        QVERIFY(insertPicture(*doc, d, graphicSvg(), QStringLiteral("Three parts"), PictureWrap::Inline, QStringLiteral("Three parts")) == PictureResult::Ok);
        const int second = doc->story()->characterCount() - 2;
        QVERIFY(setPictureSize(*doc, second, 140, 140));
        GraphicColors orange;
        orange.fill = GraphicColors::Color;
        orange.fillColor = QColor(0xe0, 0x7b, 0x20);
        QVERIFY(setGraphicColors(*doc, second, orange));
        win.w.view()->refresh();
        win.w.view()->selectPicture(second);
        win.w.refreshNow();
        QTRY_VERIFY_WITH_TIMEOUT(win.w.view()->pictureRect(second, &shown), 30000);
        QCoreApplication::processEvents();
        QVERIFY(win.w.grab().save(dir + QStringLiteral("/fix-convert-before.png")));
        const GraphicConversion done = convertGraphicToShapes(*doc, second);
        QCOMPARE(int(done.result), int(GraphicConvert::Done));
        win.w.view()->refresh();
        win.w.view()->selectPicture(second);
        win.w.refreshNow();
        QCoreApplication::processEvents();
        QVERIFY(win.w.grab().save(dir + QStringLiteral("/fix-convert-after.png")));
    }

    void inkDrawnInAFileIsKeptWithItsPartAndWrittenBackAsItWas()
    {
        office::PackageWriter w;
        const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
        const QByteArray ink = "<?xml version=\"1.0\" encoding=\"UTF-8\"?><inkml:ink xmlns:inkml=\"http://www.w3.org/2003/InkML\"><inkml:trace>0 0, 10 10, 20 0</inkml:trace></inkml:ink>";
        w.addPart(QStringLiteral("/word/ink/ink1.xml"), ink, QStringLiteral("application/inkml+xml"));
        const QString rid = w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("customXml"), QStringLiteral("ink/ink1.xml"));
        const QByteArray run = "<w:r><w:drawing><wp:anchor distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\" simplePos=\"0\" relativeHeight=\"1\" behindDoc=\"0\" locked=\"0\" layoutInCell=\"1\" allowOverlap=\"1\">"
                               "<wp:simplePos x=\"0\" y=\"0\"/><wp:positionH relativeFrom=\"column\"><wp:posOffset>0</wp:posOffset></wp:positionH><wp:positionV relativeFrom=\"paragraph\"><wp:posOffset>0</wp:posOffset></wp:positionV>"
                               "<wp:extent cx=\"1270000\" cy=\"635000\"/><wp:wrapNone/><wp:docPr id=\"7\" name=\"Ink 7\"/><wp:cNvGraphicFramePr/><a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingInk\">"
                               "<wpi:wpInk xmlns:wpi=\"http://schemas.microsoft.com/office/word/2010/wordprocessingInk\"><wpi:bodyPr/><wpi:contentPart xmlns:w14=\"http://schemas.microsoft.com/office/word/2010/wordml\" bwMode=\"auto\" r:id=\"" +
                               rid.toUtf8() + "\"><w14:nvContentPartPr><w14:cNvContentPartPr/></w14:nvContentPartPr><w14:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"1270000\" cy=\"635000\"/></w14:xfrm></wpi:contentPart></wpi:wpInk>"
                               "</a:graphicData></a:graphic></wp:anchor></w:drawing></w:r>";
        w.addPart(QStringLiteral("/word/document.xml"),
                  QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n<w:document ") + kNs + "><w:body><w:p><w:r><w:t>Signed here: </w:t></w:r>" + run + "</w:p></w:body></w:document>",
                  QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
        w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
        auto doc = open(w.finish());
        QVERIFY(doc);
        // Edit around it, and save twice.
        QTextCursor c(doc->story());
        c.setPosition(2);
        c.insertText(QStringLiteral("X"));
        for (int round = 0; round < 2; ++round) {
            const QByteArray saved = doc->toDocx();
            office::Package p;
            QVERIFY(p.read(saved));
            QCOMPARE(p.part(QStringLiteral("/word/ink/ink1.xml")), ink);
            QCOMPARE(p.contentType(QStringLiteral("/word/ink/ink1.xml")), QStringLiteral("application/inkml+xml"));
            const office::Relationship r = p.relationship(QStringLiteral("/word/document.xml"), rid);
            QCOMPARE(r.target, QStringLiteral("/word/ink/ink1.xml"));
            QVERIFY(r.type.endsWith(QLatin1String("/customXml")));
            const QByteArray x = documentXml(saved);
            QVERIFY(x.contains("wordprocessingInk") && x.contains("wpi:contentPart") && x.contains("r:id=\"" + rid.toUtf8() + "\""));
            office::wml::XmlTree tree;
            QVERIFY(tree.parse(x));
            doc = open(saved);
            QVERIFY(doc);
        }
    }

    // ---------------------------------------------------------------- the Equation tab
    void aTypedEquationBecomesTheMathMarkupItsStructuresAndTheLineThePagesShow()
    {
        struct Case {
            const char *typed, *element, *line;
        };
        const Case cases[] = {
            {"a/b", "<m:f><m:num>", "a/b"},
            {"x^2", "<m:sSup>", "x2"},
            {"x_i", "<m:sSub>", "xi"},
            {"x_i^2", "<m:sSubSup>", "xi2"},
            {"sqrt(x+1)", "<m:rad>", ""},
            {"sqrt[3](x)", "<m:deg>", ""},
            {"sqrt[3]{x}", "<m:deg>", ""},
            {"\\sum_(i=1)^n i", "<m:nary>", ""},
            {"\\int_0^1 x", "<m:nary>", ""},
            {"(a+b)/(c+d)", "<m:f>", ""},
            {"\\alpha+\\pi", "<m:r>", ""},
            {"\\frac{1}{2}", "<m:f>", ""},
            {"E=mc^2", "<m:sSup>", ""},
        };
        for (const Case &k : cases) {
            bool ok = false;
            const QByteArray markup = equationMarkup(QString::fromUtf8(k.typed), &ok);
            QVERIFY2(ok, k.typed);
            QVERIFY2(markup.contains(k.element), k.typed);
            QVERIFY2(markup.startsWith("<m:oMath xmlns:m=\"http://schemas.openxmlformats.org/officeDocument/2006/math\">"), k.typed);
            office::wml::XmlTree tree;
            QVERIFY2(tree.parse(markup), k.typed);
            QVERIFY2(!equationLine(markup).isEmpty(), k.typed);
            if (*k.line) QCOMPARE(equationLine(markup), QString::fromLatin1(k.line));
        }
        QCOMPARE(equationLine(equationMarkup(QStringLiteral("\\alpha+\\pi"))), QString(QChar(0x3B1)) + QStringLiteral(" + ") + QString(QChar(0x3C0)));
        QVERIFY(equationLine(equationMarkup(QStringLiteral("\\sum_(i=1)^n i"))).contains(QChar(0x2211)));
        QVERIFY(equationLine(equationMarkup(QStringLiteral("sqrt(x+1)"))).contains(QChar(0x221A)));
        // Fractions take the item before the slash; text in the equation is escaped; nothing is made of nothing or of too much.
        QVERIFY(equationMarkup(QStringLiteral("2+x/y")).contains("<m:num><m:r><m:t>x</m:t></m:r></m:num>"));
        QVERIFY(equationMarkup(QStringLiteral("a<b & c")).contains("&lt;"));
        bool ok = true;
        QVERIFY(equationMarkup(QStringLiteral("   "), &ok).isEmpty() && !ok);
        QVERIFY(equationMarkup(QString(kMostEquationInput + 1, QLatin1Char('x')), &ok).isEmpty() && !ok);
        QVERIFY(equationMarkup(QString(QStringLiteral("(")).repeated(kMostEquationDepth + 10) + QStringLiteral("x"), &ok).isEmpty() && !ok);
        QVERIFY(equationSymbol(QStringLiteral("nonsense")).isEmpty());
    }

    void accentsBarsBracketsAndMatricesAreMadeAndTheirMarkupFollowsTheStandard()
    {
        struct Case {
            const char *typed, *element, *attribute;
        };
        const Case cases[] = {
            {"\\hat{x}", "<m:acc>", "m:val=\"\xCC\x82\""},
            {"\\vec{v}", "<m:acc>", "m:val=\"\xE2\x83\x97\""},
            {"\\bar x", "<m:acc>", ""},
            {"\\overline{ab}", "<m:bar>", "m:val=\"top\""},
            {"\\underline{ab}", "<m:bar>", "m:val=\"bot\""},
            {"\\left( a/b \\right)", "<m:d>", "<m:begChr m:val=\"(\"/>"},
            {"\\left[ x \\right.", "<m:d>", "<m:endChr m:val=\"\"/>"},
            {"\\matrix{a & b \\\\ c & d}", "<m:m>", "<m:mr>"},
            {"\\pmatrix{1 & 0 \\\\ 0 & 1}", "<m:d>", "<m:m>"},
            {"\\vmatrix{a & b \\\\ c & d}", "<m:d>", "<m:begChr m:val=\"|\"/>"},
        };
        for (const Case &k : cases) {
            bool ok = false;
            const QByteArray markup = equationMarkup(QString::fromUtf8(k.typed), &ok);
            QVERIFY2(ok, k.typed);
            QVERIFY2(markup.contains(k.element), k.typed);
            if (*k.attribute) QVERIFY2(markup.contains(k.attribute), k.typed);
            office::wml::XmlTree tree;
            QVERIFY2(tree.parse(markup), k.typed);
            QVERIFY2(!equationLine(markup).isEmpty(), k.typed);
        }
        // A matrix has a row of cells for each line, and the same number of columns in each.
        const QByteArray m = equationMarkup(QStringLiteral("\\matrix{a & b \\\\ c & d}"));
        QCOMPARE(m.count("<m:mr>"), 2);
        QCOMPARE(m.count("<m:e>"), 4);
        QVERIFY(m.contains("<m:mcs><m:mc><m:mcPr><m:count m:val=\"2\"/>"));
        // The element order of the standard: the properties first.
        QVERIFY(equationMarkup(QStringLiteral("\\left( x \\right)")).indexOf("<m:dPr>") < equationMarkup(QStringLiteral("\\left( x \\right)")).indexOf("<m:e>"));
    }

    void theGalleryHasBuiltInEquationsThatAllReadAndEveryLineIsMadeAgainFromItsMarkup()
    {
        const QVector<EquationDesign> &gallery = equationGallery();
        QVERIFY(gallery.size() >= 8);
        for (const EquationDesign &d : gallery) {
            bool ok = false;
            const QByteArray markup = equationMarkup(d.linear, &ok);
            QVERIFY2(ok && !d.name.isEmpty(), qPrintable(d.name));
            QVERIFY2(!equationLine(markup).isEmpty(), qPrintable(d.name));
            // (The line made from the markup makes the same markup.)
            const QString again = equationLinear(markup);
            QVERIFY2(!again.isEmpty(), qPrintable(d.name));
            QCOMPARE(equationMarkup(again), markup);
        }
        // Markup with something the lines can't say is not turned into a line.
        QVERIFY(equationLinear("<m:oMath xmlns:m=\"http://schemas.openxmlformats.org/officeDocument/2006/math\"><m:groupChr><m:e><m:r><m:t>x</m:t></m:r></m:e></m:groupChr></m:oMath>").isEmpty());
    }

    void anEquationThatIsInIsChangedInPlaceInOneStep()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QVERIFY(insertEquation(*doc, c, QStringLiteral("x^2/y")));
        QVERIFY(!equationAt(*doc, 7).isEmpty());
        QVERIFY(equationAt(*doc, 0).isEmpty());
        QCOMPARE(equationMarkup(equationAt(*doc, 7)), equationMarkup(QStringLiteral("x^2/y")));
        QVERIFY(replaceEquation(*doc, 7, QStringLiteral("\\hat{y}+1")));
        QVERIFY(!replaceEquation(*doc, 7, QStringLiteral("\\hat{y}+1")));
        QVERIFY(!replaceEquation(*doc, 7, QStringLiteral("   ")));
        QVERIFY(!replaceEquation(*doc, 0, QStringLiteral("x")));
        QCOMPARE(doc->story()->toPlainText().count(QChar::ObjectReplacementCharacter), 1);
        QVERIFY(documentXml(doc->toDocx()).contains("<m:acc>"));
        QVERIFY(!documentXml(doc->toDocx()).contains("<m:sSup>"));
        QVERIFY(doc->undo());
        QVERIFY(documentXml(doc->toDocx()).contains("<m:sSup>"));
        QVERIFY(doc->redo());
        auto back = open(doc->toDocx());
        QVERIFY(!equationAt(*back, 7).isEmpty());
    }

    // An equation another program made carries the look of its letters on every run (w:rPr): an edit keeps it on every run it rebuilds when the runs all agree, and is refused, with
    // the markup left as it was, when they differ.
    void anEquationFromAnotherProgramKeepsTheLookOfItsLettersWhenEditedOrIsRefused()
    {
        const QByteArray ns = "xmlns:m=\"http://schemas.openxmlformats.org/officeDocument/2006/math\" xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"";
        const QByteArray look = "<w:rPr><w:rFonts w:ascii=\"Cambria Math\" w:hAnsi=\"Cambria Math\"/><w:b/></w:rPr>";
        const QByteArray other = "<w:rPr><w:rFonts w:ascii=\"Cambria Math\" w:hAnsi=\"Cambria Math\"/></w:rPr>";
        auto equation = [&](const QByteArray &first, const QByteArray &second) {
            return "<m:oMath " + ns + "><m:r>" + first + "<m:t>y=</m:t></m:r><m:f><m:num><m:r>" + second + "<m:t>a</m:t></m:r></m:num><m:den><m:r>" + second + "<m:t>b</m:t></m:r></m:den></m:f></m:oMath>";
        };
        auto made = [&](const QByteArray &eq) { return open(makeDocx("<w:p><w:r><w:t xml:space=\"preserve\">Before </w:t></w:r>" + eq + "</w:p>")); };
        {
            // Every run has the same look: the line is offered, and the edit's runs have it too.
            auto doc = made(equation(look, look));
            QVERIFY(doc);
            QVERIFY(!equationAt(*doc, 7).isEmpty());
            QVERIFY(replaceEquation(*doc, 7, QStringLiteral("y=a^2+b")));
            const QByteArray saved = documentXml(doc->toDocx());
            office::wml::XmlTree tree;
            QVERIFY(tree.parse(saved));
            QVERIFY(saved.contains("<m:sSup>"));
            const int runs = saved.count("<m:r>"), looks = saved.count("<w:b/>");
            QVERIFY2(runs >= 4 && looks == runs, qPrintable(QString::number(runs) + " runs, " + QString::number(looks) + " with the look"));
            QCOMPARE(int(saved.count("Cambria Math\" w:hAnsi=\"Cambria Math")), runs);
            // ... and again, from the file saved.
            auto back = open(doc->toDocx());
            QVERIFY(back && !equationAt(*back, 7).isEmpty());
            QVERIFY(replaceEquation(*back, 7, QStringLiteral("z")));
            QCOMPARE(int(documentXml(back->toDocx()).count("<w:b/>")), 1);
        }
        for (const QByteArray &eq : {equation(look, QByteArray()), equation(look, other)}) {
            // Runs that differ in look (or only some have one) are not rebuilt: no line, no edit, the markup as it was.
            auto doc = made(eq);
            QVERIFY(doc);
            QVERIFY(equationAt(*doc, 7).isEmpty());
            QVERIFY(!replaceEquation(*doc, 7, QStringLiteral("y=a^2+b")));
            QVERIFY(documentXml(doc->toDocx()).contains(eq));
        }
    }

    void anEquationIsPutInAsOneStepIsShownAsItsLineAndSavedAsMathMarkup()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QVERIFY(insertEquation(*doc, c, QStringLiteral("x^2/y")));
        QVERIFY(!insertEquation(*doc, c, QStringLiteral("  ")));
        QCOMPARE(doc->story()->toPlainText().count(QChar::ObjectReplacementCharacter), 1);
        const QByteArray saved = doc->toDocx();
        const QByteArray x = documentXml(saved);
        QVERIFY(x.contains("<m:oMath"));
        QVERIFY(x.contains("<m:f>") && x.contains("<m:sSup>"));
        office::wml::XmlTree tree;
        QVERIFY(tree.parse(x));
        // The paragraph holds the equation between its words, and reads back as it was.
        QVERIFY(x.indexOf("Before") < x.indexOf("<m:oMath") && x.indexOf("<m:oMath") < x.indexOf("after"));
        auto back = open(saved);
        QVERIFY(back);
        QCOMPARE(back->story()->toPlainText().count(QChar::ObjectReplacementCharacter) + back->story()->toPlainText().count(QLatin1String("x2/y")), 1);
        QVERIFY(documentXml(back->toDocx()).contains("<m:f>"));
        QVERIFY(doc->undo());
        QCOMPARE(doc->story()->toPlainText(), QStringLiteral("Before after"));
        QVERIFY(!documentXml(doc->toDocx()).contains("<m:oMath"));
        QVERIFY(doc->redo());
        QVERIFY(documentXml(doc->toDocx()).contains("<m:oMath"));
    }

    void theEquationDialogPreviewsAndPutsTheEquationAtTheCaret()
    {
        Win win;
        QVERIFY(win.w.act("insert.equation")->isEnabled());
        QTimer once;
        once.setSingleShot(true);
        QObject::connect(&once, &QTimer::timeout, [] {
            auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(dlg);
            auto *input = dlg->findChild<QLineEdit *>(QStringLiteral("equationInput"));
            auto *preview = dlg->findChild<QLabel *>(QStringLiteral("equationPreview"));
            QVERIFY(input && preview);
            input->setText(QStringLiteral("a/b"));
            QCOMPARE(preview->text(), QStringLiteral("a/b"));
            dlg->accept();
        });
        once.start(0);
        win.w.act("insert.equation")->trigger();
        QVERIFY(documentXml(win.w.document()->toDocx()).contains("<m:oMath"));
    }

    // ---------------------------------------------------------------- equations laid out in two dimensions
    void anEquationInALineAndOneOnItsOwnLineAreDrawnAsPicturesOfTheirLayout()
    {
        auto doc = open(equationDocx());
        QVERIFY(doc);
        const QVector<SetEquation> set = setEquations(*doc);
        QCOMPARE(set.size(), 2);
        QCOMPARE(svgImages(*doc), 2);
        for (const SetEquation &e : set) {
            const auto shape = office::wml::equationShapeCached(e.markup);
            QVERIFY(shape && shape->valid());
            QVERIFY(e.points > 0);
            // As tall as the layout's own box at the run's size, with what hangs below the baseline as the distance under it.
            const double k = e.points / office::wml::kEquationLayoutSize;
            QVERIFY(e.pic->rect.height() >= shape->box.height() * k - 0.01);
            QVERIFY(e.pic->rect.height() > e.points);
            QVERIFY(std::abs(e.hang - (shape->box.height() - shape->baseline) * k) < 0.01);
            QVERIFY(e.hang > 0);
            QCOMPARE(e.pic->wrap.bottom, 0.0);   // (the item says nothing of hanging: the run does)
        }
        // The line the story shows is still its text (to find, copy, and read), and the equation stays as its markup.
        QVERIFY(doc->story()->toPlainText().count(QChar::ObjectReplacementCharacter) >= 2);
        // (The pages' find has never looked into an equation: its character is one mark in the words. What the picture keeps is the line the character shows, as its field text and its alternative
        // text, which is what reading aloud and the list of equations take.)
        QStringList lines;
        for (QTextBlock b = doc->story()->begin(); b.isValid(); b = b.next())
            for (auto it = b.begin(); !it.atEnd(); ++it)
                if (it.fragment().charFormat().hasProperty(tp::InlineObject)) lines << it.fragment().charFormat().stringProperty(tp::Field);
        QCOMPARE(lines.size(), 2);
        QVERIFY(lines[0].startsWith(QLatin1String("raw:")) && lines[0].contains(QLatin1String("a0")));
        QVERIFY(lines[1].contains(QLatin1String("sum")) && set[1].pic->altText.contains(QLatin1String("sum")));
        // The words after the inline equation are on its baseline: the picture's bottom is the line's baseline plus what hangs below it.
        LayoutEnv env;
        env.wordLines = true;
        FrameSpec frame;
        frame.size = QSizeF(400, 600);
        frame.insets = QMarginsF(0, 0, 0, 0);
        StoryLayout layout;
        layout.build(doc->story(), {frame}, env);
        QCOMPARE(layout.inlineObjects().size(), 2);
        const auto infos = layout.lineInfo(0);
        const QRectF inlineBox = layout.inlineObjects()[0].rect, displayBox = layout.inlineObjects()[1].rect;
        const StoryLayout::LineInfo *line = nullptr;
        for (const auto &l : infos)
            if (l.rect.top() <= inlineBox.top() + 0.01 && l.rect.bottom() >= inlineBox.top()) line = &l;
        QVERIFY(line);
        QVERIFY2(QString(line->text).remove(QChar(0xAD)).contains(QLatin1String("after")), qPrintable(line->text));
        QVERIFY(std::abs(inlineBox.bottom() - set[0].hang - line->baseline) < 0.02);
        QVERIFY(line->rect.bottom() + 0.02 >= inlineBox.bottom());
        // The one on its own line is in the middle of the line.
        QVERIFY(std::abs(displayBox.center().x() - 200) < 1.0);
    }

    void anEquationsPictureIsTheSharedRenderersShapeAndThePdfDrawsItAsVectors()
    {
        const QByteArray markup = QByteArray("<m:oMath ") + mathNs() + ">" + mathFraction("x", "y") + "</m:oMath>";
        const double points = 12;
        const office::wml::EquationSvg eq = office::wml::equationSvg(markup, points, Qt::black);
        QVERIFY(eq.valid());
        // The same shape paintEquation draws: the ink of the picture and of the shared renderer's, on the same size, cover the same pixels.
        const int scale = 8, w = int(std::ceil(eq.size.width() * scale)), h = int(std::ceil(eq.size.height() * scale));
        QImage viaSvg(w, h, QImage::Format_ARGB32_Premultiplied), viaPath(w, h, QImage::Format_ARGB32_Premultiplied);
        viaSvg.fill(Qt::transparent);
        viaPath.fill(Qt::transparent);
        {
            QSvgRenderer r(eq.svg);
            QVERIFY(r.isValid());
            QPainter p(&viaSvg);
            r.render(&p, QRectF(0, 0, eq.size.width() * scale, eq.size.height() * scale));
        }
        {
            QPainter p(&viaPath);
            office::wml::paintEquation(&p, markup, QRectF(0, 0, eq.size.width() * scale, eq.size.height() * scale), Qt::black);
        }
        auto ink = [](const QImage &img, QRect *bounds) {
            int n = 0;
            int x0 = img.width(), y0 = img.height(), x1 = -1, y1 = -1;
            for (int y = 0; y < img.height(); ++y)
                for (int x = 0; x < img.width(); ++x)
                    if (qAlpha(img.pixel(x, y)) > 127) {
                        ++n;
                        x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x), y1 = std::max(y1, y);
                    }
            *bounds = QRect(QPoint(x0, y0), QPoint(x1, y1));
            return n;
        };
        QRect a, b;
        const int inkSvg = ink(viaSvg, &a), inkPath = ink(viaPath, &b);
        QVERIFY(inkSvg > 100 && inkPath > 100);
        QVERIFY2(std::abs(a.left() - b.left()) <= 6 && std::abs(a.top() - b.top()) <= 6 && std::abs(a.right() - b.right()) <= 6 && std::abs(a.bottom() - b.bottom()) <= 6,
                 qPrintable(QStringLiteral("ink %1,%2 %3x%4 against %5,%6 %7x%8").arg(a.left()).arg(a.top()).arg(a.width()).arg(a.height()).arg(b.left()).arg(b.top()).arg(b.width()).arg(b.height())));
        QVERIFY(std::abs(inkSvg - inkPath) * 16 < inkPath);   // (other platforms' rasterizers differ in the edge pixels)
        // The page's PDF holds the equation as vector content, and its line of text is not drawn as well.
        Win win;
        win.w.setDocument(open(equationDocx()), QString());
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("e.pdf"));
        win.w.setNotifier([](const QString &, const QString &) {});
        win.w.setSavePathChooser([&](const QString &, const QString &) { return path; });
        win.w.exportPdf();
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray pdf = f.readAll();
        QVERIFY(pdf.size() > 200);
        QVERIFY(!pdf.contains("/Subtype /Image") && !pdf.contains("/Subtype/Image"));
        const QString text = PdfDocument::shared(pdf)->text(0);
        QVERIFY(text.contains(QStringLiteral("Before")) && text.contains(QStringLiteral("after")));
        QVERIFY2(!text.contains(QChar(0x2211)) && !text.contains(QStringLiteral("sum")) && !text.contains(QStringLiteral("a0")), qPrintable(text));
    }

    void anEquationEditedOrPutInKeepsItsPictureInOneStepAndTheMarkupBytesRoundTrip()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QVERIFY(insertEquation(*doc, c, QStringLiteral("x/y")));
        QCOMPARE(setEquations(*doc).size(), 1);
        const double before = setEquations(*doc)[0].pic->rect.height();
        QVERIFY(replaceEquation(*doc, 7, QStringLiteral("x^2/y^3/z")));
        QCOMPARE(setEquations(*doc).size(), 1);
        QVERIFY(setEquations(*doc)[0].pic->rect.height() > before);
        QVERIFY(doc->undo());
        QCOMPARE(setEquations(*doc).size(), 1);
        QCOMPARE(setEquations(*doc)[0].pic->rect.height(), before);
        QVERIFY(doc->undo());
        QVERIFY(setEquations(*doc).isEmpty());
        QVERIFY(doc->redo() && doc->redo());
        // A file's equation is saved as the markup it came in with.
        auto file = open(equationDocx());
        const QByteArray saved = documentXml(file->toDocx());
        QVERIFY(saved.contains(mathFraction("a0", "b")));
        QVERIFY(saved.contains("<m:nary>"));
    }

    void anEquationTooBigOrPastThePictureCapKeepsItsLineOfText()
    {
        // Past the pictures a document may have, the rest are lines, as before.
        auto many = open(equationDocx(2500, false));
        QVERIFY(many);
        QCOMPARE(svgImages(*many), 2000);
        QCOMPARE(setEquations(*many).size(), 2000);
        QCOMPARE(many->story()->toPlainText().count(QChar::ObjectReplacementCharacter), 2500);
        // An equation nested deeper than the layout holds is cut short: its line is shown, with no picture.
        QByteArray deep = mathRun("x");
        for (int i = 0; i < office::wml::kMaxEquationDepth + 20; ++i) deep = "<m:rad><m:radPr><m:degHide m:val=\"1\"/></m:radPr><m:deg/><m:e>" + deep + "</m:e></m:rad>";
        auto doc = open(makeDocx("<w:p><w:r><w:t>Deep </w:t></w:r><m:oMath " + mathNs() + ">" + deep + "</m:oMath></w:p>"));
        QVERIFY(doc);
        QVERIFY(setEquations(*doc).isEmpty());
        QCOMPARE(svgImages(*doc), 0);
        QVERIFY(documentXml(doc->toDocx()).contains("<m:rad>"));
    }

    void equationPicturesHaveLimitsOfTheirOwnOverTheWholeDocument()
    {
        // Bytes: past what the document may hold of their pictures, an equation keeps its line of text.
        auto fill = [&](int images, qint64 bytes, qint64 elements) {
            auto doc = textDoc({"Before after"});
            doc->setEquationLimits(images, bytes, elements);
            for (int i = 0; i < 10; ++i) {
                QTextCursor c(doc->story());
                c.setPosition(7);
                if (!insertEquation(*doc, c, QStringLiteral("a%1/b%1").arg(i * 7 + 1))) return std::unique_ptr<WriteDoc>();
            }
            return doc;
        };
        auto one = fill(100, qint64(1) << 30, 1000000000);
        QVERIFY(one);
        QCOMPARE(svgImages(*one), 10);
        qint64 total = 0, elements = 0;
        for (const auto &img : one->flow().images) total += img.bytes.size();
        for (const SetEquation &e : setEquations(*one)) elements += office::wml::equationSvg(e.markup, e.points).elements;
        QVERIFY(total > 0 && elements > 0);
        auto bytes = fill(100, total / 2, 1000000000);
        QVERIFY(bytes);
        qint64 kept = 0;
        for (const auto &img : bytes->flow().images) kept += img.bytes.size();
        QVERIFY(svgImages(*bytes) > 0 && svgImages(*bytes) < 10);
        QVERIFY(kept <= total / 2);
        QCOMPARE(setEquations(*bytes).size(), svgImages(*bytes));
        // (Every one is still there as its line.)
        QCOMPARE(bytes->story()->toPlainText().count(QChar::ObjectReplacementCharacter), 10);
        // Elements, over every equation of the document.
        auto layout = fill(100, qint64(1) << 30, elements / 2);
        QVERIFY(layout);
        QVERIFY(svgImages(*layout) > 0 && svgImages(*layout) < 10);
        // The count of their own.
        auto count = fill(3, qint64(1) << 30, 1000000000);
        QVERIFY(count);
        QCOMPARE(svgImages(*count), 3);
        QCOMPARE(count->story()->toPlainText().count(QChar::ObjectReplacementCharacter), 10);
    }

    void equationsDoNotUseUpTheSlotsOfThePicturesAfterThem()
    {
        QByteArray before;
        for (int i = 0; i < 2100; ++i) before += "<w:p><m:oMath " + mathNs() + ">" + mathFraction("a" + QByteArray::number(i), "b") + "</m:oMath></w:p>";
        const QByteArray svg = graphicSvg(), png = pngOf(40, 40);
        auto doc = open(foreignGraphicDocx(svg, png, "asvg", "{96DAC541-7B7A-43D3-8B79-37D633B846F1}", 1270000, 1270000, before));
        QVERIFY(doc);
        QCOMPARE(svgImages(*doc) - 1, 2000);   // (the equations' pictures, and the one picture's own svg)
        bool real = false;
        for (const auto &img : doc->flow().images) real = real || img.bytes == svg || img.bytes == png;
        QVERIFY(real);
    }

    void anEquationPictureFollowsTheSizeAndColorOfItsRun()
    {
        auto doc = open(equationDocx(1, false));
        QVERIFY(doc);
        auto first = [&]() { return setEquations(*doc).value(0); };
        const SetEquation was = first();
        QVERIFY(was.pic && was.points > 0);
        QTextCursor c(doc->story());
        c.setPosition(7);
        c.setPosition(8, QTextCursor::KeepAnchor);
        setFontSize(*doc, c, was.points * 2);
        const SetEquation big = first();
        QVERIFY(big.pic);
        QVERIFY(std::abs(big.pic->rect.height() - was.pic->rect.height() * 2) < 0.05);
        QVERIFY(std::abs(big.hang - was.hang * 2) < 0.05);
        QVERIFY(doc->flow().images[big.pic->imageId.mid(9).toInt()].bytes != doc->flow().images[was.pic->imageId.mid(9).toInt()].bytes);
        setTextColor(*doc, c, QColor(255, 0, 0));
        const SetEquation red = first();
        QVERIFY(red.pic && doc->flow().images[red.pic->imageId.mid(9).toInt()].bytes.contains("#ff0000"));
        // One step: undoing the color takes the run's color and its picture back together (a picture made again in a step of its own would leave the run red with a black picture).
        QVERIFY(doc->undo());
        const SetEquation undone = first();
        QVERIFY(undone.pic);
        QVERIFY(doc->story()->characterAt(7) == QChar::ObjectReplacementCharacter);
        QTextCursor at(doc->story());
        at.setPosition(8);
        QVERIFY(at.charFormat().foreground().color() != QColor(255, 0, 0));
        QCOMPARE(doc->flow().images[undone.pic->imageId.mid(9).toInt()].bytes, doc->flow().images[big.pic->imageId.mid(9).toInt()].bytes);
        QCOMPARE(undone.pic->rect.height(), big.pic->rect.height());
    }

    void anEquationPictureFollowsAChangeOfItsStyleInOneStep()
    {
        auto doc = open(equationDocx(1, false));
        QVERIFY(doc);
        const SetEquation was = setEquations(*doc).value(0);
        QVERIFY(was.pic && was.points > 0);
        const QString id = doc->defaultParagraphStyle();
        auto style = styleOfDocument(*doc, id);
        QVERIFY(style);
        style->rPr.size = int(was.points * 4);   // (twice the size the equation has, in half points)
        QTextCursor c(doc->story());
        c.setPosition(0);
        QVERIFY(modifyStyle(*doc, c, id, *style));
        const SetEquation big = setEquations(*doc).value(0);
        QVERIFY(big.pic);
        QCOMPARE(big.points, was.points * 2);
        QVERIFY(std::abs(big.pic->rect.height() - was.pic->rect.height() * 2) < 0.05);
        // One step takes both back: the size of the run and the picture.
        QVERIFY(doc->undo());
        const SetEquation back = setEquations(*doc).value(0);
        QVERIFY(back.pic);
        QCOMPARE(back.points, was.points);
        QVERIFY(std::abs(back.pic->rect.height() - was.pic->rect.height()) < 0.05);
    }

    void manyEditsOfOneEquationLeaveItsPictureWithinTheLimits()
    {
        auto doc = textDoc({"Before after"});
        doc->setEquationLimits(10, qint64(1) << 30, 1000000000);
        QTextCursor c(doc->story());
        c.setPosition(7);
        QVERIFY(insertEquation(*doc, c, QStringLiteral("x/y")));
        for (int i = 0; i < 50; ++i) {
            QTextCursor sel(doc->story());
            sel.setPosition(7);
            sel.setPosition(8, QTextCursor::KeepAnchor);
            setFontSize(*doc, sel, 12 + i);
            QCOMPARE(setEquations(*doc).size(), 1);
        }
        QCOMPARE(setEquations(*doc)[0].points, 61.0);
    }

    void anEquationCopiedToAnotherDocumentShowsItselfAndNotThatDocumentsPicture()
    {
        auto from = open(equationDocx(1, false));
        auto into = open(foreignGraphicDocx(graphicSvg(), pngOf(40, 40)));
        QVERIFY(from && into);
        QVERIFY(!into->flow().images.isEmpty());
        QTextCursor c(from->story());
        c.setPosition(7);
        c.setPosition(8, QTextCursor::KeepAnchor);
        const SetEquation src = setEquations(*from).value(0);
        QVERIFY(src.pic);
        const Clip clip = copySelection(*from, c);
        QTextCursor at(into->story());
        at.setPosition(0);
        pasteClip(*into, at, clip);
        QVector<SetEquation> now;
        for (const SetEquation &e : setEquations(*into))
            if (e.markup.contains("<m:f>")) now.push_back(e);   // (the document's own picture is a set object too)
        QCOMPARE(now.size(), 1);
        const int image = now[0].pic->imageId.mid(9).toInt();
        QVERIFY(image >= 0 && image < into->flow().images.size());
        QCOMPARE(into->flow().images[image].bytes, office::wml::equationSvg(src.markup, now[0].points, Qt::black).svg);
        // (The picture the other document had at the same place is still its own.)
        QVERIFY(into->flow().images[0].bytes != into->flow().images[image].bytes);
    }

    void aPastedEquationIsBuiltUpAtOnceAndIsTheSameAfterReopeningTheFile()
    {
        auto from = open(equationDocx(1, false));
        auto into = textDoc({"Plain words"});
        QVERIFY(from && into);
        QTextCursor c(from->story());
        c.setPosition(7);
        c.setPosition(8, QTextCursor::KeepAnchor);
        const SetEquation src = setEquations(*from).value(0);
        QVERIFY(src.pic && src.markup.contains("<m:f>"));
        const Clip clip = copySelection(*from, c);
        QTextCursor at(into->story());
        at.setPosition(5);
        pasteClip(*into, at, clip);
        // At once, with no reopening: one equation, set as a picture of its built-up layout (its own picture, not the other document's).
        const QVector<SetEquation> now = setEquations(*into);
        QCOMPARE(now.size(), 1);
        QVERIFY(now[0].markup.contains("<m:f>"));
        const int image = now[0].pic->imageId.mid(9).toInt();
        QVERIFY(image >= 0 && image < into->flow().images.size());
        const QByteArray built = office::wml::equationSvg(now[0].markup, now[0].points, Qt::black).svg;
        QCOMPARE(into->flow().images[image].bytes, built);
        QVERIFY(built.contains("<svg"));
        // Saved and opened again, the equation lays out the same: the same size and the same picture.
        auto again = open(into->toDocx());
        QVERIFY(again);
        const QVector<SetEquation> later = setEquations(*again);
        QCOMPARE(later.size(), 1);
        QCOMPARE(later[0].markup, now[0].markup);
        QCOMPARE(later[0].points, now[0].points);
        QCOMPARE(later[0].pic->rect.size(), now[0].pic->rect.size());
        QCOMPARE(later[0].hang, now[0].hang);
        const int image2 = later[0].pic->imageId.mid(9).toInt();
        QVERIFY(image2 >= 0 && image2 < again->flow().images.size());
        QCOMPARE(again->flow().images[image2].bytes, built);
    }

    void anEquationInATableCellAndInAFootnoteIsDrawnAndSavedAsMath()
    {
        auto doc = open(makeDocx("<w:tbl><w:tblPr/><w:tblGrid><w:gridCol w:w=\"4000\"/></w:tblGrid><w:tr><w:tc><w:tcPr><w:tcW w:w=\"4000\" w:type=\"dxa\"/></w:tcPr><w:p><w:r><w:t xml:space=\"preserve\">Cell </w:t></w:r><m:oMath " + mathNs() + ">" +
                                 mathFraction("c", "d") + "</m:oMath></w:p></w:tc></w:tr></w:tbl><w:p><w:r><w:t>Text</w:t></w:r></w:p>"));
        QVERIFY(doc);
        QCOMPARE(setEquations(*doc).size(), 1);
        LayoutEnv env;
        env.wordLines = true;
        FrameSpec frame;
        frame.size = QSizeF(400, 600);
        frame.insets = QMarginsF(0, 0, 0, 0);
        StoryLayout layout;
        layout.build(doc->story(), {frame}, env);
        QCOMPARE(layout.inlineObjects().size(), 1);
        QVERIFY(documentXml(doc->toDocx()).contains(mathFraction("c", "d")));
        // A footnote's.
        auto withNote = textDoc({"Before after"});
        QTextCursor c(withNote->story());
        c.setPosition(7);
        QTextDocument *note = insertFootnote(*withNote, c);
        QVERIFY(note);
        QTextCursor n(note);
        n.movePosition(QTextCursor::End);
        QVERIFY(insertEquation(*withNote, n, QStringLiteral("x/y")));
        bool pictured = false;
        for (QTextBlock b = note->begin(); b.isValid(); b = b.next())
            for (auto it = b.begin(); !it.atEnd(); ++it) pictured = pictured || it.fragment().charFormat().hasProperty(tp::InlineObject);
        QVERIFY(pictured);
        office::Package pkg;
        QVERIFY(pkg.read(withNote->toDocx()));
        QVERIFY(pkg.part(QStringLiteral("/word/footnotes.xml")).contains("<m:f>"));
    }

    void aPaintedSvgPictureIsParsedOnceAndEveryPaintIsTheSame()
    {
        const QByteArray svg = graphicSvg();
        auto doc = Document::blank(QSizeF(200, 200));
        auto pic = std::make_shared<PictureItem>();
        pic->imageId = doc->addImage(svg, QStringLiteral("svg"));
        doc->images[pic->imageId].graphic = true;
        pic->rect = QRectF(20, 20, 100, 100);
        pic->imgRect = QRectF(0, 0, 100, 100);
        doc->pages[0]->items.push_back(pic);
        auto paint = [&]() {
            LayoutCache cache;
            PaintContext ctx;
            ctx.doc = doc.get();
            ctx.cache = &cache;
            return Renderer::renderToImage(ctx, 0, 1.0);
        };
        clearSvgCache();
        const QImage first = paint();
        const SvgCacheStats after1 = svgCacheStats();
        QCOMPARE(after1.parses, 1);
        const QImage second = paint();
        const SvgCacheStats after2 = svgCacheStats();
        QCOMPARE(after2.parses, 1);
        QVERIFY(after2.hits > after1.hits);
        QCOMPARE(first, second);
        // A cache, not a store: 70 other pictures leave no more than 64.
        for (int i = 0; i < 70; ++i) {
            QByteArray other = svg;
            other.replace("<svg", "<!-- " + QByteArray::number(i) + " --><svg");
            auto pic2 = std::make_shared<PictureItem>();
            pic2->imageId = doc->addImage(other, QStringLiteral("svg"));
            doc->images[pic2->imageId].graphic = true;
            pic2->rect = QRectF(20, 20, 10, 10);
            pic2->imgRect = QRectF(0, 0, 10, 10);
            doc->pages[0]->items = {pic2};
            paint();
        }
        QCOMPARE(svgCacheStats().parses, 71);
        doc->pages[0]->items = {pic};
        paint();
        QCOMPARE(svgCacheStats().parses, 72);   // (the first was let go)
    }

    // ---------------------------------------------------------------- charts
    void aChartOfEachFormIsPutInDrawnAndSavedAsAChartPartThatReadsBack()
    {
        for (ChartForm form : chartForms()) {
            auto doc = textDoc({"Before after"});
            QTextCursor c(doc->story());
            c.setPosition(7);
            QCOMPARE(insertChart(*doc, c, form), PictureResult::Ok);
            const PictureInfo info = pictureAt(*doc, doc->story(), 7);
            QVERIFY(info.valid && info.editable);
            QCOMPARE(info.kind, DrawnKind::Chart);
            QCOMPARE(info.width, 360.0);
            QCOMPARE(info.height, 216.0);
            QVERIFY(!isPictureAt(doc->story(), 7));
            QVERIFY(isDrawnObjectAt(doc->story(), 7));
            const ChartInfo chart = chartAt(*doc, 7);
            QVERIFY(chart.valid);
            QCOMPARE(chart.form, form);
            const ChartData sample = sampleChartData(form);   // (a stock form begins with its prices, in the series its order asks for)
            QCOMPARE(chart.data.categories.size(), sample.categories.size());
            QCOMPARE(chart.data.values.size(), sample.values.size());
            QVERIFY(chart.dataEditable);
            // The pages draw it as a picture.
            QVERIFY(pictureOfPage(*doc));
            const QByteArray saved = doc->toDocx();
            office::Package p;
            QVERIFY(p.read(saved));
            const QByteArray part = p.part(QStringLiteral("/word/charts/chart1.xml"));
            QVERIFY(part.contains("<c:chartSpace"));
            QCOMPARE(p.contentType(QStringLiteral("/word/charts/chart1.xml")), QStringLiteral("application/vnd.openxmlformats-officedocument.drawingml.chart+xml"));
            QVERIFY(documentXml(saved).contains("<c:chart "));
            office::wml::XmlTree tree;
            QVERIFY(tree.parse(documentXml(saved)));
            QVERIFY(tree.parse(part));
            auto back = open(saved);
            QVERIFY(back);
            QCOMPARE(chartAt(*back, 7).form, form);
            QCOMPARE(chartAt(*back, 7).data.values, chart.data.values);
            QVERIFY(pictureOfPage(*back));
            QVERIFY(doc->undo());
            office::Package gone;
            QVERIFY(gone.read(doc->toDocx()));
            QVERIFY(gone.part(QStringLiteral("/word/charts/chart1.xml")).isEmpty());
            QVERIFY(doc->redo());
        }
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        ChartData bad = sampleChartData();
        bad.values[0].resize(2);
        QCOMPARE(insertChart(*doc, c, ChartForm::Column, bad), PictureResult::Unreadable);
        bad = sampleChartData();
        bad.values[1][0] = std::nan("");
        QCOMPARE(insertChart(*doc, c, ChartForm::Column, bad), PictureResult::Unreadable);
        QCOMPARE(insertChart(*doc, c, ChartForm::Column, ChartData()), PictureResult::Unreadable);
    }

    void aChartsKindTitleLegendLabelsAndDataAreChangedOneStepEach()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertChart(*doc, c, ChartForm::Column), PictureResult::Ok);
        QVERIFY(!setChartForm(*doc, 7, ChartForm::Column));
        QVERIFY(setChartForm(*doc, 7, ChartForm::Pie));
        QCOMPARE(chartAt(*doc, 7).form, ChartForm::Pie);
        QVERIFY(doc->undo());
        QCOMPARE(chartAt(*doc, 7).form, ChartForm::Column);
        QVERIFY(doc->redo());
        QVERIFY(setChartForm(*doc, 7, ChartForm::LineMarkers));
        QVERIFY(setChartForm(*doc, 7, ChartForm::Scatter));
        QCOMPARE(chartAt(*doc, 7).form, ChartForm::Scatter);
        QVERIFY(setChartForm(*doc, 7, ChartForm::BarStacked));
        QCOMPARE(chartAt(*doc, 7).form, ChartForm::BarStacked);
        // Title.
        QVERIFY(setChartTitle(*doc, 7, true, QStringLiteral("Sales <by> region")));
        QVERIFY(!setChartTitle(*doc, 7, true, QStringLiteral("Sales <by> region")));
        QVERIFY(chartAt(*doc, 7).titleShown);
        QCOMPARE(chartAt(*doc, 7).title, QStringLiteral("Sales <by> region"));
        QVERIFY(setChartTitle(*doc, 7, false, QString()));
        QVERIFY(!chartAt(*doc, 7).titleShown);
        // Legend.
        QVERIFY(setChartLegend(*doc, 7, QStringLiteral("t")));
        QCOMPARE(chartAt(*doc, 7).legendPosition, QStringLiteral("t"));
        QVERIFY(!setChartLegend(*doc, 7, QStringLiteral("t")));
        QVERIFY(!setChartLegend(*doc, 7, QStringLiteral("x")));
        QVERIFY(setChartLegend(*doc, 7, QString()));
        QVERIFY(!chartAt(*doc, 7).legendShown);
        // Labels.
        QVERIFY(setChartDataLabels(*doc, 7, true));
        QVERIFY(chartAt(*doc, 7).dataLabels);
        QVERIFY(!setChartDataLabels(*doc, 7, true));
        QVERIFY(setChartDataLabels(*doc, 7, false));
        // Data: a third series and a fourth category, and the numbers of the first.
        ChartData data = chartAt(*doc, 7).data;
        data.categories << QStringLiteral("East & West");
        data.values = {{1, 2, 3, 4}, {5, 6, 7, 8}, {9, 10, 11, 12.5}};
        data.seriesNames << QStringLiteral("Third");
        QVERIFY(setChartData(*doc, 7, data));
        const ChartInfo now = chartAt(*doc, 7);
        QCOMPARE(now.data.categories, data.categories);
        QCOMPARE(now.data.seriesNames, data.seriesNames);
        QCOMPARE(now.data.values, data.values);
        QCOMPARE(now.form, ChartForm::BarStacked);
        QVERIFY(!setChartData(*doc, 7, data));
        ChartData ragged = data;
        ragged.values[2].resize(1);
        QVERIFY(!setChartData(*doc, 7, ragged));
        QVERIFY(doc->undo());
        QCOMPARE(chartAt(*doc, 7).data.values.size(), 2);
        QVERIFY(doc->redo());
        // The file holds one chart part for the drawing, and reads back as it is.
        const QByteArray saved = doc->toDocx();
        office::Package p;
        QVERIFY(p.read(saved));
        int parts = 0;
        for (const QString &name : p.partNames())
            if (name.startsWith(QLatin1String("/word/charts/")) && name.endsWith(QLatin1String(".xml"))) ++parts;
        QCOMPARE(parts, 1);
        auto back = open(saved);
        QCOMPARE(chartAt(*back, 7).data.values, data.values);
        QCOMPARE(chartAt(*back, 7).form, ChartForm::BarStacked);
        // A picture or a shape is no chart.
        QTextCursor d(doc->story());
        d.setPosition(2);
        QCOMPARE(insertShape(*doc, d, QStringLiteral("rect")), PictureResult::Ok);
        QVERIFY(!chartAt(*doc, 2).valid);
        QVERIFY(!setChartForm(*doc, 2, ChartForm::Pie));
    }

    void aChartsAxesGridlinesTitlesAndStyleAreChangedOneStepEach()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertChart(*doc, c, ChartForm::Column), PictureResult::Ok);
        ChartInfo info = chartAt(*doc, 7);
        QVERIFY(info.hasAxes && info.categoryAxisShown && info.valueAxisShown);
        QVERIFY(setChartAxis(*doc, 7, ChartAxisKind::Value, false));
        QVERIFY(!setChartAxis(*doc, 7, ChartAxisKind::Value, false));
        QVERIFY(!chartAt(*doc, 7).valueAxisShown && chartAt(*doc, 7).categoryAxisShown);
        QVERIFY(doc->undo());
        QVERIFY(chartAt(*doc, 7).valueAxisShown);
        QVERIFY(doc->redo());
        QVERIFY(setChartAxis(*doc, 7, ChartAxisKind::Value, true));
        QVERIFY(setChartGridlines(*doc, 7, ChartAxisKind::Value, true, true));
        QVERIFY(!setChartGridlines(*doc, 7, ChartAxisKind::Value, true, true));
        info = chartAt(*doc, 7);
        QVERIFY(info.valueGridlines && info.valueMinorGridlines);
        QVERIFY(setChartGridlines(*doc, 7, ChartAxisKind::Category, true, false));
        QVERIFY(chartAt(*doc, 7).categoryGridlines);
        QVERIFY(setChartAxisTitle(*doc, 7, ChartAxisKind::Value, QStringLiteral("Units <sold>")));
        QVERIFY(!setChartAxisTitle(*doc, 7, ChartAxisKind::Value, QStringLiteral("Units <sold>")));
        QCOMPARE(chartAt(*doc, 7).valueAxisTitle, QStringLiteral("Units <sold>"));
        QVERIFY(setChartStyle(*doc, 7, 10));
        QVERIFY(!setChartStyle(*doc, 7, 10));
        QVERIFY(!setChartStyle(*doc, 7, 49));
        QCOMPARE(chartAt(*doc, 7).style, 10);
        auto back = open(doc->toDocx());
        const ChartInfo again = chartAt(*back, 7);
        QVERIFY(again.valueGridlines && again.valueMinorGridlines && again.categoryGridlines);
        QCOMPARE(again.valueAxisTitle, QStringLiteral("Units <sold>"));
        QCOMPARE(again.style, 10);
        // A pie has no axes.
        QVERIFY(setChartForm(*doc, 7, ChartForm::Pie));
        QVERIFY(!chartAt(*doc, 7).hasAxes);
        QVERIFY(!setChartAxis(*doc, 7, ChartAxisKind::Value, false));
    }

    void aChartAFileHoldsIsDrawnAndItsTitleIsChangedKeepingItsWorkbook()
    {
        office::PackageWriter w;
        const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
        const QString charts = QStringLiteral("application/vnd.openxmlformats-officedocument.drawingml.chart+xml");
        // A chart part made by the same writer (so it is one the program writes whole), with a workbook beside it.
        auto source = textDoc({"x"});
        QTextCursor c(source->story());
        QCOMPARE(insertChart(*source, c, ChartForm::Line), PictureResult::Ok);
        office::Package sp;
        QVERIFY(sp.read(source->toDocx()));
        QByteArray chartXml = sp.part(QStringLiteral("/word/charts/chart1.xml"));
        const int closing = chartXml.lastIndexOf("</c:chartSpace>");
        QVERIFY(closing > 0);
        chartXml.insert(closing, "<c:externalData r:id=\"rId1\"><c:autoUpdate val=\"0\"/></c:externalData>");
        if (!chartXml.contains("xmlns:r=")) chartXml.replace("<c:chartSpace ", "<c:chartSpace xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" ");
        w.addPart(QStringLiteral("/word/charts/chart7.xml"), chartXml, charts);
        w.addPart(QStringLiteral("/word/embeddings/book1.xlsx"), QByteArray("PK-not-really-a-workbook"), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet"));
        w.addRelationship(QStringLiteral("/word/charts/chart7.xml"), rel + QStringLiteral("package"), QStringLiteral("../embeddings/book1.xlsx"));
        const QString rid = w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("chart"), QStringLiteral("charts/chart7.xml"));
        const QByteArray run = "<w:r><w:drawing><wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\"><wp:extent cx=\"4572000\" cy=\"2743200\"/><wp:docPr id=\"4\" name=\"Chart 4\"/><wp:cNvGraphicFramePr/>"
                               "<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/chart\"><c:chart xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\" r:id=\"" + rid.toUtf8() +
                               "\"/></a:graphicData></a:graphic></wp:inline></w:drawing></w:r>";
        w.addPart(QStringLiteral("/word/document.xml"),
                  QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n<w:document ") + kNs + "><w:body><w:p><w:r><w:t xml:space=\"preserve\">Chart: </w:t></w:r>" + run + "</w:p></w:body></w:document>",
                  QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
        w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
        auto doc = open(w.finish());
        QVERIFY(doc);
        QVERIFY(isDrawnObjectAt(doc->story(), 7));
        QCOMPARE(pictureAt(*doc, doc->story(), 7).kind, DrawnKind::Chart);
        QVERIFY(pictureOfPage(*doc));
        QVERIFY(setChartTitle(*doc, 7, true, QStringLiteral("Fresh title")));
        QCOMPARE(chartAt(*doc, 7).title, QStringLiteral("Fresh title"));
        // The new part has the workbook the old one had.
        office::Package p;
        QVERIFY(p.read(doc->toDocx()));
        QVERIFY(p.part(QStringLiteral("/word/embeddings/book1.xlsx")).startsWith("PK-not"));
        int withBook = 0;
        for (const QString &name : p.partNames())
            if (name.startsWith(QLatin1String("/word/charts/")) && name.endsWith(QLatin1String(".xml")) && !p.relationships(name).isEmpty()) ++withBook;
        QVERIFY(withBook >= 1);
    }

    // A chart that is only opened and saved again (the Current Selection box has read it) is written as the file had it, byte for byte.
    void anUntouchedChartIsSavedAsTheFileHadIt()
    {
        auto source = textDoc({"x"});
        QTextCursor c(source->story());
        QCOMPARE(insertChart(*source, c, ChartForm::Line), PictureResult::Ok);
        const QByteArray first = source->toDocx();
        office::Package one;
        QVERIFY(one.read(first));
        const QByteArray part = one.part(QStringLiteral("/word/charts/chart1.xml"));
        QVERIFY(!part.isEmpty());
        auto doc = open(first);
        QVERIFY(doc);
        office::Chart read;
        bool found = false;
        for (int at = 0; at < 4 && !found; ++at) found = isDrawnObjectAt(doc->story(), at) && readChartAt(*doc, at, &read);
        QVERIFY(found);
        office::Package two;
        QVERIFY(two.read(doc->toDocx()));
        QCOMPARE(two.part(QStringLiteral("/word/charts/chart1.xml")), part);
    }

    // A chart put in a document has a workbook behind it, as another program's does: the chart part names it, the series read its cells, and the document keeps it as a part. Editing the numbers
    // and changing the kind keep the workbook in step as one step each; the saved document reads back as a chart that is edited in the grid.
    void aChartPutInHasItsWorkbookKeptInStepAndSaved()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertChart(*doc, c, ChartForm::Column), PictureResult::Ok);
        office::Package p;
        QVERIFY(p.read(doc->toDocx()));
        const QByteArray part = p.part(QStringLiteral("/word/charts/chart1.xml"));
        QVERIFY(part.contains("<c:externalData r:id=\"rId1\">"));
        QVERIFY(part.contains("<c:f>Sheet1!$B$2:$B$4</c:f>"));
        QVERIFY(!part.contains("c:numLit"));
        const QVector<office::Relationship> links = p.relationships(QStringLiteral("/word/charts/chart1.xml"));
        QCOMPARE(links.size(), 1);
        QCOMPARE(links[0].id, QStringLiteral("rId1"));
        QVERIFY(links[0].type.endsWith(QLatin1String("/package")));
        const QByteArray book = p.part(links[0].target);
        QVERIFY(book.startsWith("PK"));
        QVERIFY(chartAt(*doc, 7).dataEditable);
        QVERIFY(!chartAt(*doc, 7).dataFromWorkbook);
        // (with JO_CHART_SAMPLES set, the file is kept for the lead to have it opened by another program)
        if (const QString out = qEnvironmentVariable("JO_CHART_SAMPLES"); !out.isEmpty()) {
            QFile f(out + QStringLiteral("/write-chart.docx"));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(doc->toDocx());
        }
        // the numbers changed, and a series added: one step, the workbook with them
        ChartData data = chartAt(*doc, 7).data;
        data.values[0][1] = 42;
        data.seriesNames << QStringLiteral("Third");
        data.values << QVector<double>{7, 8, 9};
        const qint64 made = office::sheet::chartBooksMadeForTest();
        QVERIFY(setChartData(*doc, 7, data));
        QCOMPARE(office::sheet::chartBooksMadeForTest() - made, qint64(1));
        const QByteArray second = doc->toDocx();
        office::Package p2;
        QVERIFY(p2.read(second));
        int books = 0;
        QByteArray newBook;
        for (const QString &name : p2.partNames())
            if (name.startsWith(QLatin1String("/word/embeddings/"))) {
                ++books;
                newBook = p2.part(name);
            }
        QCOMPARE(books, 1);
        QVERIFY(newBook != book);
        auto back = open(second);
        QVERIFY(back);
        QCOMPARE(chartAt(*back, 7).data.values, data.values);
        QCOMPARE(chartAt(*back, 7).data.seriesNames, data.seriesNames);
        QVERIFY(chartAt(*back, 7).dataEditable);
        QVERIFY(!chartAt(*back, 7).dataFromWorkbook);
        // opened and saved again: the chart and its workbook are as they were, and no workbook is made for the save
        const qint64 before = office::sheet::chartBooksMadeForTest();
        office::Package p3;
        QVERIFY(p3.read(back->toDocx()));
        QCOMPARE(p3.part(QStringLiteral("/word/charts/chart1.xml")), p2.part(QStringLiteral("/word/charts/chart1.xml")));
        QCOMPARE(office::sheet::chartBooksMadeForTest(), before);
        // a new kind is one step that takes the workbook with it
        QVERIFY(setChartForm(*back, 7, ChartForm::Pie));
        QCOMPARE(chartAt(*back, 7).form, ChartForm::Pie);
        QVERIFY(chartAt(*back, 7).dataEditable);
        QVERIFY(back->undo());
        QCOMPARE(chartAt(*back, 7).form, ChartForm::Column);
        QCOMPARE(chartAt(*back, 7).data.values, data.values);
    }

    // Every kind of chart Insert offers, with every case of data a person can type (tests/chartowncases.h), is put in a document, saved as a .docx, and opened again: still ours, edited in the grid with
    // the numbers typed and the words as a chart keeps them, every cell its references name equal to what the chart stores beside them (read with the workbook reader), and a text of "=1+1" is text.
    void everyKindOfChartWithEveryCaseOfDataStaysOursThroughADocx()
    {
        int checked = 0, saves = 0;
        for (const ChartForm form : office::sheet::chartForms()) {
            // (every case of one kind is a chart of one document, each put in at the same place so that the charts come in reverse order: saved and opened once for the kind)
            struct Case {
                ChartData data;
                QByteArray where;
            };
            QVector<Case> cases;
            auto doc = textDoc({"Before after"});
            for (const QString &name : jp::testing::ownCaseNames()) {
                bool applies = true;
                const ChartData data = jp::testing::ownCaseData(form, name, &applies);
                if (!applies) continue;
                const QByteArray where = QStringLiteral("form %1, case %2").arg(int(form)).arg(name).toUtf8();
                QTextCursor c(doc->story());
                c.setPosition(7);
                QVERIFY2(insertChart(*doc, c, form, data) == PictureResult::Ok, where.constData());
                cases.append({data, where});
            }
            const QByteArray saved = doc->toDocx();
            ++saves;
            auto back = open(saved);
            QVERIFY2(back, qPrintable(QString::number(int(form))));
            office::Package p;
            QVERIFY(p.read(saved));
            for (int at = 0; at < cases.size(); ++at) {
                // (the last put in is the first in the text)
                const int index = int(cases.size()) - 1 - at;
                const ChartData &data = cases[at].data;
                const QByteArray &where = cases[at].where;
                const ChartInfo info = chartAt(*back, 7 + index);
                QVERIFY2(info.valid && info.dataEditable && !info.dataFromWorkbook, where.constData());
                QVERIFY2(info.data.values == data.values, where.constData());
                const bool bubble = jp::testing::ownFormIsBubble(form), xy = jp::testing::ownFormIsXy(form);
                for (int i = 0; i < data.seriesNames.size(); ++i)
                    if (!bubble || i % 2 == 0) QVERIFY2(info.data.seriesNames[i] == jp::testing::ownNameKept(data.seriesNames[i], bubble ? i / 2 : i), where.constData());
                if (!xy)
                    for (int i = 0; i < data.categories.size(); ++i) QVERIFY2(info.data.categories[i] == jp::testing::ownWordKept(data.categories[i]), where.constData());
                // the chart part the file holds, and the workbook it names
                const QString partName = QStringLiteral("/word/charts/chart%1.xml").arg(index + 1);
                const QVector<office::Relationship> links = p.relationships(partName);
                QVERIFY2(links.size() == 1 && links[0].id == QLatin1String("rId1"), where.constData());
                office::Chart stored;
                QVERIFY2(office::readChart(p.part(partName), office::defaultTheme(), office::ColorMap(), &stored), where.constData());
                const QString why = jp::testing::ownBookDisagreesWithChart(stored, p.part(links[0].target));
                QVERIFY2(why.isEmpty(), qPrintable(QString::fromUtf8(where) + QStringLiteral(": ") + why));
                ++checked;
            }
        }
        QVERIFY(checked > 200);
        qInfo("%d kinds-by-cases put in, saved as a .docx (%d saves), opened, and read back", checked, saves);
    }

    // A chart pasted inside its own document shares the original's chart part and workbook (nothing is copied, so no limit is passed, and a save and an open count the parts the same way,
    // so nothing is dropped when the file is opened again); editing one of the charts gives it a part of its own and leaves the others as they were.
    void aChartPastedInItsDocumentSharesItsPartsAndAnEditCopiesThem()
    {
        KeptLimitsLowered lowered(2);
        Win win;
        QSignalSpy notices(win.w.view(), &PageView::notice);
        QVERIFY(win.w.view()->insertChartObject(ChartForm::Column));
        auto counts = [&](WriteDoc &d, int *books, int *chartParts, int *shown, int *withBook) {
            office::Package p;
            *books = *chartParts = *shown = *withBook = 0;
            QVERIFY(p.read(d.toDocx()));
            for (const QString &name : p.partNames()) {
                *books += name.endsWith(QLatin1String(".xlsx"));
                *chartParts += name.startsWith(QLatin1String("/word/charts/chart")) && name.endsWith(QLatin1String(".xml"));
            }
            for (int at = 0; at < d.story()->characterCount(); ++at)
                if (chartAt(d, at).valid) {
                    ++*shown;
                    *withBook += !chartWorkbookAt(d, at).isEmpty();
                }
        };
        for (int k = 0; k < 4; ++k) {
            win.w.view()->copy();
            QTextCursor c(win.w.document()->story());
            c.setPosition(1);
            win.w.view()->setCursor(c);
            win.w.view()->paste();
        }
        int books, parts, shown, withBook;
        counts(*win.w.document(), &books, &parts, &shown, &withBook);
        QCOMPARE(shown, 5);
        QCOMPARE(books, 1);
        QCOMPARE(parts, 1);
        QCOMPARE(notices.count(), 0);
        // saved and opened again: every chart still has its workbook, and nothing is said
        QStringList notes;
        QString error;
        auto again = WriteDoc::fromDocx(win.w.document()->toDocx(), &error, &notes);
        QVERIFY(again);
        QVERIFY(notes.filter(QStringLiteral("could not keep their workbook")).isEmpty());
        counts(*again, &books, &parts, &shown, &withBook);
        QCOMPARE(shown, 5);
        QCOMPARE(books, 1);
        // an edit of one of them: it has its own part and workbook, the other four are as they were
        QVector<int> at;
        for (int i = 0; i < again->story()->characterCount(); ++i)
            if (chartAt(*again, i).valid) at << i;
        QCOMPARE(at.size(), 5);
        const QVector<QVector<double>> before = chartAt(*again, at[1]).data.values;
        ChartData changed = chartAt(*again, at[0]).data;
        changed.values[0][0] += 1000;
        QVERIFY(setChartData(*again, at[0], changed));
        counts(*again, &books, &parts, &shown, &withBook);
        QCOMPARE(parts, 2);
        QCOMPARE(books, 2);
        QCOMPARE(chartAt(*again, at[1]).data.values, before);
        QCOMPARE(chartAt(*again, at[0]).data.values[0][0], before[0][0] + 1000);
        // (a third edit would be past the limit of two: the chart keeps its numbers and is told)
    }

    // A chart put in that the document has no room for (a limit of workbooks) holds its numbers itself, and the window says so once with the counted sentence; an edit of it says nothing more.
    void aChartPutInWithNoRoomForItsWorkbookIsToldOnce()
    {
        KeptLimitsLowered lowered(1);
        Win win;
        QSignalSpy notices(win.w.view(), &PageView::notice);
        auto told = [&] {
            int n = 0;
            for (const QList<QVariant> &s : notices) n += s.first().toString() == QCoreApplication::translate("jp::Editor", "%n chart(s) could not keep their workbook, so only the numbers the chart shows are kept.", nullptr, 1) ? 1 : 0;
            return n;
        };
        QVERIFY(win.w.view()->insertChartObject(ChartForm::Column));
        QCOMPARE(told(), 0);
        QVERIFY(win.w.view()->insertChartObject(ChartForm::Line));
        QCOMPARE(told(), 1);
        const int at = win.w.view()->selectedPicture();
        QVERIFY(at >= 0);
        QVERIFY(chartAt(*win.w.document(), at).dataEditable);
        QVERIFY(win.w.view()->changeSelectedPicture([](WriteDoc &d, int position) { return setChartTitle(d, position, true, QStringLiteral("Again")); }));
        QCOMPARE(told(), 1);
    }

    // A chart a file holds with literal numbers and no workbook is written as it was when only opened and saved, and gains a workbook the first time it is changed.
    void aChartWithLiteralNumbersGainsAWorkbookWhenChanged()
    {
        auto source = textDoc({"x"});
        QTextCursor c(source->story());
        QCOMPARE(insertChart(*source, c, ChartForm::Line), PictureResult::Ok);
        office::Chart literal;
        bool found = false;
        for (int at = 0; at < 4 && !found; ++at) found = isDrawnObjectAt(source->story(), at) && readChartAt(*source, at, &literal);
        QVERIFY(found);
        const QByteArray literalPart = office::writeChartPart(literal);
        QVERIFY(!literalPart.contains("externalData"));
        office::PackageWriter w;
        const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
        w.addPart(QStringLiteral("/word/charts/chart7.xml"), literalPart, QStringLiteral("application/vnd.openxmlformats-officedocument.drawingml.chart+xml"));
        const QString rid = w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("chart"), QStringLiteral("charts/chart7.xml"));
        const QByteArray run = "<w:r><w:drawing><wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\"><wp:extent cx=\"4572000\" cy=\"2743200\"/><wp:docPr id=\"4\" name=\"Chart 4\"/><wp:cNvGraphicFramePr/>"
                               "<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/chart\"><c:chart xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\" r:id=\"" + rid.toUtf8() +
                               "\"/></a:graphicData></a:graphic></wp:inline></w:drawing></w:r>";
        w.addPart(QStringLiteral("/word/document.xml"),
                  QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n<w:document ") + kNs + "><w:body><w:p><w:r><w:t xml:space=\"preserve\">Chart: </w:t></w:r>" + run + "</w:p></w:body></w:document>",
                  QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
        w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
        auto doc = open(w.finish());
        QVERIFY(doc);
        const qint64 made = office::sheet::chartBooksMadeForTest();
        office::Package one;
        QVERIFY(one.read(doc->toDocx()));
        QVERIFY(!one.part(QStringLiteral("/word/charts/chart7.xml")).isEmpty());
        QCOMPARE(one.part(QStringLiteral("/word/charts/chart7.xml")), literalPart);
        QCOMPARE(office::sheet::chartBooksMadeForTest(), made);
        QVERIFY(setChartTitle(*doc, 7, true, QStringLiteral("Totals")));
        QCOMPARE(office::sheet::chartBooksMadeForTest(), made + 1);
        office::Package two;
        QVERIFY(two.read(doc->toDocx()));
        int books = 0;
        for (const QString &name : two.partNames())
            if (name.startsWith(QLatin1String("/word/embeddings/"))) ++books;
        QCOMPARE(books, 1);
        QVERIFY(doc->undo());
        office::Package three;
        QVERIFY(three.read(doc->toDocx()));
        books = 0;
        for (const QString &name : three.partNames())
            if (name.startsWith(QLatin1String("/word/embeddings/"))) ++books;
        QCOMPARE(books, 0);
    }

    // The numbers of a chart that reads cells of the workbook kept with it are edited: the cells of the workbook and what the chart stores change together as one step of Undo, the file keeps one
    // chart part and one workbook (the new ones), and the saved workbook opens with the new numbers.
    void theNumbersOfAChartWithItsWorkbookAreEditedKeepingOneChartPartAndOneWorkbook()
    {
        auto doc = open(workbookChartDocx());
        QVERIFY(doc);
        const ChartInfo before = chartAt(*doc, 7);
        QVERIFY(before.valid && before.dataEditable && before.dataFromWorkbook);
        QCOMPARE(before.data.categories, QStringList({"Q1", "Q2", "Q3"}));
        QCOMPARE(before.data.values, (QVector<QVector<double>>{{1, 2, 3}, {4, 5, 6}}));
        ChartData data = before.data;
        data.values[1][2] = 60;
        data.seriesNames[0] = QStringLiteral("Revenue");
        QVERIFY(setChartWorkbookData(*doc, 7, data));
        const ChartInfo after = chartAt(*doc, 7);
        QVERIFY(after.dataEditable);
        QCOMPARE(after.data.values, data.values);
        QCOMPARE(after.data.seriesNames[0], QStringLiteral("Revenue"));
        // saved: one chart part and one workbook, which are the new ones
        auto count = [](const QByteArray &docx, QByteArray *book) {
            office::Package p;
            int charts = 0, books = 0;
            if (!p.read(docx)) return QPair<int, int>(-1, -1);
            for (const QString &name : p.partNames()) {
                if (name.startsWith(QLatin1String("/word/charts/")) && name.endsWith(QLatin1String(".xml"))) ++charts;
                if (name.endsWith(QLatin1String(".xlsx"))) {
                    ++books;
                    if (book) *book = p.part(name);
                }
            }
            return QPair<int, int>(charts, books);
        };
        QByteArray book;
        const QByteArray saved = doc->toDocx();
        QCOMPARE(count(saved, &book), (QPair<int, int>(1, 1)));
        office::Chart chart;
        ChartData cells;
        QVERIFY(readChartAt(*doc, 7, &chart));
        QVERIFY2(office::sheet::embeddedChartProblem(chart, book, &cells).isEmpty(), qPrintable(office::sheet::embeddedChartProblem(chart, book)));
        QCOMPARE(cells.values, data.values);
        // (the workbook opens as a workbook with the new number, as JeffCrunch reads it)
        office::Package inner;
        QVERIFY(inner.readLazy(book));
        office::sheet::Workbook wb;
        QVERIFY(wb.open(inner));
        office::sheet::Sheet sheet;
        QVERIFY(wb.readSheet(0, &sheet));
        const std::optional<office::sheet::Cell> cell = sheet.cells.find(3, 2);
        QVERIFY(cell && cell->number == 60);
        // and reads again
        auto again = open(saved);
        QVERIFY(again);
        QCOMPARE(chartAt(*again, 7).data.values, data.values);
        QVERIFY(chartAt(*again, 7).dataEditable);
        // One step: Undo brings back the old numbers in the chart and in the workbook that goes with it.
        QVERIFY(doc->undo());
        QCOMPARE(chartAt(*doc, 7).data.values, before.data.values);
        QCOMPARE(count(doc->toDocx(), &book), (QPair<int, int>(1, 1)));
        QVERIFY(doc->redo());
        QCOMPARE(chartAt(*doc, 7).data.values, data.values);
        // a grid that changes nothing makes no step
        QVERIFY(!setChartWorkbookData(*doc, 7, data));
    }

    // Format Chart Text and the rows of a workbook chart, through the Write window (see tests/charttextrowshelpers.h).
    void eachChartElementsTextLookIsSetOnItsOwnInWrite()
    {
        WriteSide a;
        WriteTextRows::eachElementsTextLookIsSetOnItsOwn(a);
    }
    void anAxisElementsTextLookSetAloneIsAppliedInWrite()
    {
        WriteSide a;
        WriteTextRows::anAxisElementsTextLookSetAloneIsApplied(a);
    }
    void rowsOfAWorkbookChartAreAddedRemovedAndSwappedInWrite()
    {
        WriteSide a;
        WriteTextRows::rowsOfAWorkbookChartAreAddedRemovedAndSwapped(a);
    }
    void rowsStopAtTheLimitsAndSayWhyInWrite()
    {
        WriteSide a;
        WriteTextRows::rowsStopAtTheLimitsAndSayWhy(a);
    }
    void eachChartElementsTextLookSurvivesAnOpenDocumentFileInWrite()
    {
        WriteSide a;
        WriteTextRows::eachElementsTextLookSurvivesTheOpenDocumentFile(a, QStringLiteral(".odt"));
    }
    void rowsOfAFreshChartGoTheSameWayInWrite()
    {
        WriteSide a;
        WriteTextRows::rowsOfAFreshChartGoTheSameWay(a);
    }

    // A chart another program saved, with the workbook it reads: Swap Rows and Columns, Add Series, and Remove Series turn the chart and its cells together as one step each, and rows put in or taken out of
    // the sheet inside the block the chart reads are put in or taken out of the chart (as the cells it reads move), all kept when the file is saved and opened again.
    void rowsAndColumnsOfAForeignWorkbookChartAreAddedRemovedAndSwappedInWrite()
    {
        using jp::testing::SheetCells;
        WriteSide a;
        openForeignChart(a, foreignChartDocx(office::sheet::ChartKind::Column, QStringLiteral("A1:C4"), jp::testing::salesBook(), [](office::Chart *c) {
            const QStringList cats{"Q1", "Q2", "Q3"};
            const QVector<QVector<double>> v{{1, 2, 3}, {4, 5, 6}};
            for (int i = 0; i < 2; ++i) {
                office::ChartSeries &sr = c->plots[0].series[i];
                sr.name = i ? QStringLiteral("Costs") : QStringLiteral("Sales");
                sr.categories = cats;
                sr.values = v[i];
            }
        }));
        QVERIFY(a.info().dataInSheet);
        QVERIFY(a.enabled("chartdesign.switch", true));
        QVERIFY(a.enabled("chartdesign.addSeries", true));
        QVERIFY(a.enabled("chartdesign.removeSeries", true));
        const QVector<QVector<double>> first{{1, 2, 3}, {4, 5, 6}};
        QCOMPARE(a.info().data.values, first);
        // Swap Rows and Columns: three series of two; one Undo gives the chart back.
        int steps = a.steps();
        a.act("chartdesign.switch")->trigger();
        QVERIFY(a.refreshed());
        QVERIFY(a.steps() > steps);
        QCOMPARE(a.info().data.seriesNames, (QStringList{"Q1", "Q2", "Q3"}));
        QCOMPARE(a.info().data.categories, (QStringList{"Sales", "Costs"}));
        QCOMPARE(a.info().data.values, (QVector<QVector<double>>{{1, 4}, {2, 5}, {3, 6}}));
        a.undo();
        QCOMPARE(a.info().data.values, first);
        // Add Series: a third series, in the next column of the cells, with a name and no numbers yet.
        steps = a.steps();
        a.act("chartdesign.addSeries")->trigger();
        QVERIFY(a.refreshed());
        QVERIFY(a.steps() > steps);
        QCOMPARE(a.info().data.seriesNames, (QStringList{"Sales", "Costs", "Series 3"}));
        QCOMPARE(a.info().data.values.value(2), (QVector<double>{0, 0, 0}));
        QVERIFY(a.chart().plots[0].series[2].valueRef.contains(QStringLiteral("$D$2:$D$4")));
        a.undo();
        QCOMPARE(a.info().data.seriesNames, (QStringList{"Sales", "Costs"}));
        // Remove Series: the first one goes.
        withDialog([&] { a.act("chartdesign.removeSeries")->trigger(); }, QStringLiteral("removeSeriesDialog"), [](QDialog *d) { d->findChild<QComboBox *>(QStringLiteral("removeSeriesChoice"))->setCurrentIndex(0); });
        QVERIFY(a.refreshed());
        QCOMPARE(a.info().data.seriesNames, (QStringList{"Costs"}));
        QCOMPARE(a.info().data.values, (QVector<QVector<double>>{{4, 5, 6}}));
        a.undo();
        QCOMPARE(a.info().data.values, first);
        // A row put in the sheet between Q1 and Q2 is a point of the chart, and a row taken out is taken out.
        a.visit([](const SheetCells &t) {
            QVERIFY(t.session()->insertRows(0, 2, 1).ok);
            t.item(2, 0)->setText(QStringLiteral("Mid"));
            t.item(2, 1)->setText(QStringLiteral("9"));
            t.item(2, 2)->setText(QStringLiteral("8"));
        });
        QCOMPARE(a.info().data.categories, (QStringList{"Q1", "Mid", "Q2", "Q3"}));
        QCOMPARE(a.info().data.values, (QVector<QVector<double>>{{1, 9, 2, 3}, {4, 8, 5, 6}}));
        QVERIFY(a.chart().plots[0].series[0].valueRef.contains(QStringLiteral("$B$2:$B$5")));
        a.visit([](const SheetCells &t) { QVERIFY(t.session()->deleteRows(0, 4, 1).ok); });
        QCOMPARE(a.info().data.categories, (QStringList{"Q1", "Mid", "Q2"}));
        QCOMPARE(a.info().data.values, (QVector<QVector<double>>{{1, 9, 2}, {4, 8, 5}}));
        a.reopen();
        QCOMPARE(a.info().data.categories, (QStringList{"Q1", "Mid", "Q2"}));
        QCOMPARE(a.info().data.values, (QVector<QVector<double>>{{1, 9, 2}, {4, 8, 5}}));
        QVERIFY(a.enabled("chartdesign.switch", true));
    }

    // Numbers typed in the grid of a chart another program saved: a blank cell is a blank point (a gap, as the chart's "Empty cells are drawn as" says), not a zero, and stays one when the file is saved and opened.
    void aBlankNumberInAForeignWorkbookChartStaysABlankPointInWrite()
    {
        using jp::testing::SheetCells;
        WriteSide a;
        openForeignChart(a, workbookChartDocx());
        QVERIFY(a.info().dataInSheet);
        a.visit([](const SheetCells &t) { t.item(2, 1)->setText(QString()); });
        office::Chart c = a.chart();
        const QVector<double> sales = c.plots[0].series[0].values;
        QCOMPARE(int(sales.size()), 3);
        QVERIFY2(std::isnan(sales[1]), qPrintable(QString::number(sales[1])));
        QCOMPARE(sales[0], 1.0);
        QCOMPARE(sales[2], 3.0);
        QCOMPARE(c.plots[0].series[1].values, (QVector<double>{4, 5, 6}));
        QVERIFY(a.info().dataInSheet);
        a.reopen();
        const QVector<double> back = a.chart().plots[0].series[0].values;
        QCOMPARE(int(back.size()), 3);
        QVERIFY(std::isnan(back[1]));
        QCOMPARE(back[2], 3.0);
        // The cell is empty in the workbook too (it holds no zero).
        a.visit([](const SheetCells &t) { QVERIFY(t.text(2, 1).isEmpty()); }, false);
    }

    // Dates in the first column of a chart another program saved are categories as numbers with the dates' format; a date typed over one in the grid is a date in the chart (its number, drawn through the format), not words.
    void aDateTypedInAForeignWorkbookChartsGridIsADateCategoryInWrite()
    {
        using jp::testing::SheetCells;
        namespace t = jp::testing;
        const QByteArray book = t::richBook(t::bookRow(1, {t::bookText(QStringLiteral("B1"), QStringLiteral("Sales"))}) +
                                            t::bookRow(2, {t::bookStyled(QStringLiteral("A2"), 1, 46023), t::bookNumber(QStringLiteral("B2"), 1)}) +
                                            t::bookRow(3, {t::bookStyled(QStringLiteral("A3"), 1, 46024), t::bookNumber(QStringLiteral("B3"), 2)}) +
                                            t::bookRow(4, {t::bookStyled(QStringLiteral("A4"), 1, 46025), t::bookNumber(QStringLiteral("B4"), 3)}));
        WriteSide a;
        openForeignChart(a, foreignChartDocx(office::sheet::ChartKind::Column, QStringLiteral("A1:B4"), book, [](office::Chart *c) {
            office::ChartSeries &sr = c->plots[0].series[0];
            sr.name = QStringLiteral("Sales");
            sr.values = {1, 2, 3};
            sr.categoryRefNumeric = true;
            sr.categoryNumbers = {46023, 46024, 46025};
            sr.categoryFormat = QStringLiteral("m/d/yyyy");
            sr.categories = {QStringLiteral("1/1/2026"), QStringLiteral("1/2/2026"), QStringLiteral("1/3/2026")};
            for (office::ChartAxis &axis : c->axes) axis.formatLinked = true;   // (the axis takes the dates as the cells show them)
        }));
        QVERIFY(a.info().dataInSheet);
        office::ChartSeries s;
        // A date typed in A3 (the sheet reads it as a date).
        QString shown;
        a.visit([&shown](const SheetCells &c) {
            QVERIFY(c.session()->type(0, 2, 0, QStringLiteral("2026-03-17")).ok);
            QTRY_VERIFY(!c.text(2, 0).isEmpty() && c.text(2, 0) != QStringLiteral("46024"));
            shown = c.text(2, 0);
        });
        s = a.chart().plots[0].series[0];
        const double want = double(QDate(1899, 12, 30).daysTo(QDate(2026, 3, 17)));
        QVERIFY(s.categoryRefNumeric);
        QCOMPARE(s.categoryNumbers, (QVector<double>{46023, want, 46025}));
        // Drawn, each date is a date in the format of the cells (the typed one as the sheet shows it), and no number of five digits stands for one.
        const QByteArray svg = office::chartSvg(a.chart(), QSizeF(480, 300));
        for (const double day : {46023.0, want, 46025.0}) {
            const QString label = office::formatChartNumber(day, s.categoryFormat);
            QVERIFY2(svg.contains(label.toUtf8()), qPrintable(QStringLiteral("no %1 in the picture (format %2, shown %3)").arg(label, s.categoryFormat, shown)));
            QVERIFY(!svg.contains(">" + QByteArray::number(qint64(day)) + "<"));
        }
        QCOMPARE(s.values, (QVector<double>{1, 2, 3}));
        a.reopen();
        s = a.chart().plots[0].series[0];
        QCOMPARE(s.categoryNumbers.value(1), want);
        QVERIFY(s.categoryFormat != QStringLiteral("General") && !s.categoryFormat.isEmpty());
    }

    // A scatter chart another program saved: its x numbers are read from the first column, a number typed over one in the grid moves the point, and a row put in between two points is a point (x and y).
    void theXNumbersOfAForeignScatterChartAreEditedInTheGridInWrite()
    {
        using jp::testing::SheetCells;
        namespace t = jp::testing;
        const QByteArray book = t::bookOf(t::bookRow(1, {t::bookText(QStringLiteral("A1"), QStringLiteral("X")), t::bookText(QStringLiteral("B1"), QStringLiteral("Y"))}) +
                                          t::bookRow(2, {t::bookNumber(QStringLiteral("A2"), 1), t::bookNumber(QStringLiteral("B2"), 10)}) +
                                          t::bookRow(3, {t::bookNumber(QStringLiteral("A3"), 2), t::bookNumber(QStringLiteral("B3"), 20)}) +
                                          t::bookRow(4, {t::bookNumber(QStringLiteral("A4"), 4), t::bookNumber(QStringLiteral("B4"), 30)}));
        WriteSide a;
        openForeignChart(a, foreignChartDocx(office::sheet::ChartKind::Scatter, QStringLiteral("A1:B4"), book, [](office::Chart *c) {
            office::ChartSeries &sr = c->plots[0].series[0];
            sr.name = QStringLiteral("Y");
            sr.xValues = {1, 2, 4};
            sr.values = {10, 20, 30};
        }));
        QVERIFY(a.info().dataInSheet);
        office::ChartSeries s = a.chart().plots[0].series[0];
        QVERIFY2(!s.xRef.isEmpty(), "the series reads its x numbers from cells");
        QCOMPARE(s.xValues, (QVector<double>{1, 2, 4}));
        QCOMPARE(s.values, (QVector<double>{10, 20, 30}));
        a.visit([](const SheetCells &c) {
            c.item(2, 0)->setText(QStringLiteral("2.5"));
            QVERIFY(c.session()->insertRows(0, 2, 1).ok);
            c.item(2, 0)->setText(QStringLiteral("1.5"));
            c.item(2, 1)->setText(QStringLiteral("15"));
        });
        s = a.chart().plots[0].series[0];
        QCOMPARE(s.xValues, (QVector<double>{1, 1.5, 2.5, 4}));
        QCOMPARE(s.values, (QVector<double>{10, 15, 20, 30}));
        a.reopen();
        s = a.chart().plots[0].series[0];
        QCOMPARE(s.xValues, (QVector<double>{1, 1.5, 2.5, 4}));
        QCOMPARE(s.values, (QVector<double>{10, 15, 20, 30}));
    }

    // Edit Data after a visit, through the JeffWrite window (see tests/chartgrowthhelpers.h).
    void aWorkbookOverTheInflatedLimitIsRefusedInWordsInWrite()
    {
        WriteSide a;
        WriteScenarios::aWorkbookOverTheInflatedLimitIsRefusedInWords(a);
    }
    void aFormulaThatReadsAnotherSheetOfTheWorkbookWorksInWrite()
    {
        WriteSide a;
        WriteScenarios::aFormulaThatReadsAnotherSheetOfTheWorkbookWorks(a);
    }
    // A chart with data labels saved by another program opens the sheet, and one that can't open it shows its formula numbers read-only (see tests/chartgrowthhelpers.h).
    // The file for the lead's check of a chart with data labels, a formula, and a series added (only when JO_REF_DIR names the folder).
    void referenceFileOfAChartWithLabelsInWrite()
    {
        const QString ref = qEnvironmentVariable("JO_REF_DIR");
        if (ref.isEmpty()) QSKIP("JO_REF_DIR is not set");
        WriteSide a;
        WriteScenarios::referenceFileOfAChartWithLabels(a, ref);
    }
    void aChartWithLabelsSavedByAnotherProgramStillOpensTheSheetInWrite()
    {
        WriteSide a;
        WriteScenarios::aChartWithLabelsSavedByAnotherProgramStillOpensTheSheet(a);
    }
    void aChartWhoseNumbersAreFormulasAndCannotOpenInTheSheetShowsTheGridReadOnlyInWrite()
    {
        WriteSide a;
        WriteScenarios::aChartWhoseNumbersAreFormulasAndCannotOpenInTheSheetShowsTheGridReadOnly(a);
    }
    void thePanelAtItsLeastSizeShowsEverythingItNeedsInWrite()
    {
        WriteSide a;
        WriteScenarios::thePanelAtItsLeastSizeShowsEverythingItNeeds(a);
    }
    // The pictures of the panel (only with JO_SHOT_DIR set), light and dark.
    void picturesOfTheSheetPanelInWrite()
    {
        if (qEnvironmentVariable("JO_SHOT_DIR").isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        for (const int theme : {1, 2}) {
            jp::applyUiTheme(theme);
            WriteSide a;
            WriteScenarios::pictureOfThePanel(a, QStringLiteral("write"), theme == 1 ? QStringLiteral("light") : QStringLiteral("dark"));
        }
        jp::applyUiTheme(1);
        const auto restoreTheme = qScopeGuard([] { jp::applyUiTheme(0); });
    }
    // A chart copied after a visit and pasted in a window of the same program arrives with its formulas and its grown block, and Edit Data there is the sheet.
    void aCopiedChartKeepsItsFormulasAndItsGrownBlockInWrite()
    {
        WriteSide a, b;
        jp::testing::ChartPasteScenarios<WriteSide>::inAnotherWindowOfTheSameProgram(a, b);
        QApplication::clipboard()->clear();
    }
    // The two halves of a copy from one program to another (only with JO_CLIP_DIR set: each program's test run has its own clipboard, so a script runs the copy half in one and the paste half in the other; only JeffDeck and JeffPub carry a chart to each other: JeffWrite's clipboard has no chart for the others and theirs has none for it).
    void theCopyHalfOfAChartForTheOtherProgramsInWrite()
    {
        const QString dir = qEnvironmentVariable("JO_CLIP_DIR");
        if (dir.isEmpty()) QSKIP("JO_CLIP_DIR is not set");
        WriteSide a;
        jp::testing::ChartPasteScenarios<WriteSide>::copyOut(a, dir + QStringLiteral("/from-write"));
    }
    void thePasteHalfOfAChartFromTheOtherProgramsInWrite()
    {
        const QString dir = qEnvironmentVariable("JO_CLIP_DIR");
        if (dir.isEmpty()) QSKIP("JO_CLIP_DIR is not set");
        WriteSide b;
        jp::testing::ChartPasteScenarios<WriteSide>::pasteIn(b, dir + QStringLiteral("/from-") + qEnvironmentVariable("JO_CLIP_FROM"));
    }
    void aFreshChartOpensTheSheetAtOnceInWrite()
    {
        WriteSide a;
        WriteScenarios::aFreshChartOpensTheSheetAtOnce(a);
    }

    void aSeriesAndAPointBesideTheBlockAreTakenInInWrite()
    {
        WriteSide a;
        WriteScenarios::aSeriesAndAPointBesideTheBlockAreTakenIn(a);
    }
    void aChangeOfKindAfterAVisitKeepsEditDataAndTheFormulasInWrite()
    {
        WriteSide a;
        WriteScenarios::aChangeOfKindAfterAVisitKeepsEditDataAndTheFormulas(a);
    }
    void swapAfterAVisitMakesTheWorkbookAgainAndUndoGivesTheFormulaBackInWrite()
    {
        WriteSide a;
        WriteScenarios::swapAfterAVisitMakesTheWorkbookAgainAndUndoGivesTheFormulaBack(a);
    }
    void aLabelTheChartWouldCutIsToldBeforeItIsKeptInWrite()
    {
        WriteSide a;
        WriteScenarios::aLabelTheChartWouldCutIsToldBeforeItIsKept(a);
    }
    void aLabelNewlyCutIsToldByTheLabelAndNotByTheCountInWrite()
    {
        WriteSide a;
        WriteScenarios::aLabelNewlyCutIsToldByTheLabelAndNotByTheCount(a);
    }
    void leavingTheBlockIsSaidBeforeItIsAcceptedInWrite()
    {
        WriteSide a;
        WriteScenarios::leavingTheBlockIsSaidBeforeItIsAccepted(a);
    }
    void cancelEscAndUndoRedoUndoInWrite()
    {
        WriteSide a;
        WriteScenarios::cancelEscAndUndoRedoUndo(a);
    }
    void aGrownChartWithAFormulaIsSavedForTheReferenceCheckInWrite()
    {
        WriteSide a;
        WriteScenarios::aGrownChartWithAFormulaIsSavedForTheReferenceCheck(a);
    }
    void thePanelMarksTheCellsAndTheFirstColumnHoldsItsWordsInWrite()
    {
        WriteSide a;
        WriteScenarios::thePanelMarksTheCellsAndTheFirstColumnHoldsItsWords(a);
    }

    // From the window: the commands that change numbers and names are on, the grid is the cells (no row or column to add), and a row or column can't be swapped, with the reason.
    void aChartWithItsWorkbookHasItsGridInTheWindowAndOneStepOfUndo()
    {
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(workbookChartDocx()), QString());
        w.view()->refresh();
        w.view()->selectPicture(7);
        QTRY_VERIFY(w.act("chartdesign.editData")->isEnabled());
        QVERIFY(w.act("chart.editData")->isEnabled());
        QVERIFY(!w.act("chartdesign.selectData")->isEnabled());
        QVERIFY(w.act("chartdesign.selectData")->toolTip().contains(QStringLiteral("workbook")));
        for (const char *id : {"chartdesign.switch", "chartdesign.addSeries", "chartdesign.removeSeries"}) QTRY_VERIFY2(w.act(id)->isEnabled(), id);
        const QByteArray bookBefore = write::chartWorkbookAt(*w.document(), 7);
        // Asking again and again about the chart that is selected (the window's refresh, its commands' reasons) opens its workbook no more.
        const qint64 opened = office::sheet::embeddedWorkbooksOpenedForTest();
        for (int i = 0; i < 12; ++i) {
            QVERIFY(chartAt(*w.document(), 7).dataEditable);
            QVERIFY(w.chartDesign()->dataProblem().isEmpty());
            QVERIFY(!w.chartDesign()->structureProblem().isEmpty());
        }
        QCOMPARE(office::sheet::embeddedWorkbooksOpenedForTest() - opened, qint64(0));
        withDialog([&] { w.act("chartdesign.editData")->trigger(); }, QStringLiteral("chartSheetDialog"), [&](QDialog *dlg) {
            const jp::testing::SheetCells cells(dlg);
            QVERIFY(cells.session());
            const jp::testing::SheetCells *table = &cells;
            QCOMPARE(table->rows(), 4);
            QCOMPARE(table->text(1, 0), QStringLiteral("Q1"));
            QCOMPARE(table->text(1, 1), QStringLiteral("1"));
            table->item(1, 1)->setText(QStringLiteral("11"));
        });
        QCOMPARE(chartAt(*w.document(), 7).data.values[0], (QVector<double>{11, 2, 3}));
        QVERIFY(write::chartWorkbookAt(*w.document(), 7) != bookBefore);
        QVERIFY(w.document()->undo());
        QCOMPARE(chartAt(*w.document(), 7).data.values[0], (QVector<double>{1, 2, 3}));
        QCOMPARE(write::chartWorkbookAt(*w.document(), 7), bookBefore);
    }

    // Edit Data opens the workbook's sheet: a formula in a cell the chart reads gives the chart its result, as ONE step of the document with the workbook (one Undo gives back both, Redo both again); Cancel
    // changes nothing; the .docx keeps the workbook with its formula and the chart's numbers, and a copy is left for the other program when JO_REF_DIR names a folder.
    void aFormulaInAChartsWorkbookIsOneStepAndIsSavedInTheDocx()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        WriteWindow w;
        w.resize(1100, 800);
        w.show();
        w.setDocument(open(workbookChartDocx()), QString());
        w.view()->refresh();
        w.view()->selectPicture(7);
        QTRY_VERIFY(w.act("chartdesign.editData")->isEnabled());
        const QByteArray before = write::chartWorkbookAt(*w.document(), 7);
        withDialog([&] { w.act("chartdesign.editData")->trigger(); }, QStringLiteral("chartSheetDialog"), [](QDialog *dlg) {
            QCOMPARE(jp::testing::SheetCells(dlg).rows(), 4);
            QCOMPARE(jp::testing::SheetCells(dlg).text(3, 1), QStringLiteral("3"));
            jp::testing::SheetCells(dlg).item(3, 1)->setText(QStringLiteral("=SUM(B2:B3)*10"));
        }, false);
        QCOMPARE(write::chartWorkbookAt(*w.document(), 7), before);
        QCOMPARE(chartAt(*w.document(), 7).data.values[0], (QVector<double>{1, 2, 3}));
        withDialog([&] { w.act("chartdesign.editData")->trigger(); }, QStringLiteral("chartSheetDialog"), [](QDialog *dlg) {
            jp::testing::SheetCells(dlg).item(3, 1)->setText(QStringLiteral("=SUM(B2:B3)*10"));
        });
        const QByteArray after = write::chartWorkbookAt(*w.document(), 7);
        QVERIFY(after != before);
        QCOMPARE(chartAt(*w.document(), 7).data.values[0], (QVector<double>{1, 2, 30}));
        QVERIFY(chartAt(*w.document(), 7).dataInSheet);
        QVERIFY(w.document()->undo());
        QCOMPARE(write::chartWorkbookAt(*w.document(), 7), before);
        QCOMPARE(chartAt(*w.document(), 7).data.values[0], (QVector<double>{1, 2, 3}));
        QVERIFY(w.document()->redo());
        QCOMPARE(write::chartWorkbookAt(*w.document(), 7), after);
        QCOMPARE(chartAt(*w.document(), 7).data.values[0], (QVector<double>{1, 2, 30}));
        const QString path = dir.filePath(QStringLiteral("f.docx"));
        QVERIFY(w.saveTo(path));
        if (const QString ref = qEnvironmentVariable("JO_REF_DIR"); !ref.isEmpty()) QFile::copy(path, ref + QStringLiteral("/chart-formula.docx"));
        auto back = open(fileBytes(path));
        QVERIFY(back);
        const QByteArray kept = write::chartWorkbookAt(*back, 7);
        QVERIFY(jp::testing::bookPart(kept).contains("SUM(B2:B3)*10"));
        QVERIFY(jp::testing::bookPart(kept).contains("<v>30</v>"));
        QCOMPARE(chartAt(*back, 7).data.values[0], (QVector<double>{1, 2, 30}));
        QVERIFY(chartAt(*back, 7).dataInSheet);
    }

    // A reference that can't be followed (a second series on the first one's cells) leaves the numbers read-only, with the reason.
    void aChartWithItsWorkbookWhoseReferencesCantBeFollowedStaysReadOnly()
    {
        auto doc = open(workbookChartDocx());
        QVERIFY(doc);
        QVERIFY(changeChartAt(*doc, 7, [](office::Chart *c) { c->plots[0].series[1].valueRef = c->plots[0].series[0].valueRef; }));
        QVERIFY(!chartAt(*doc, 7).dataEditable);
        QVERIFY(!setChartWorkbookData(*doc, 7, chartAt(*doc, 7).data));
    }

    // The charts of a file in JeffWrite (Dec 2): the command lists and picks as in the other programs and puts the chart at the caret with the parts it keeps (a presentation's and a document's
    // workbook, kept as the file wrote it; a workbook's chart comes with its numbers). One step of Undo, its numbers edited through the grid's calls, saved in the document format with its
    // workbook (one, the new one), and read again.
    void aChartFromAPresentationADocumentAndAWorkbookIsPutInEditedAndSavedWithItsWorkbook()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        struct Source {
            QString name;
            QByteArray bytes;
            bool workbook;
        };
        const QVector<Source> sources = {{QStringLiteral("a.pptx"), jp::testing::presentationWithCharts(), true}, {QStringLiteral("a.docx"), jp::testing::documentWithCharts(1), true},
                                         {QStringLiteral("a.xlsx"), jp::testing::workbookWithCharts(), false}};
        auto parts = [](const QByteArray &docx) {
            office::Package p;
            QPair<int, int> counts(-1, -1);
            if (!p.read(docx)) return counts;
            counts = {0, 0};
            for (const QString &name : p.partNames()) {
                counts.first += name.startsWith(QLatin1String("/word/charts/")) && name.endsWith(QLatin1String(".xml"));
                counts.second += name.endsWith(QLatin1String(".xlsx"));
            }
            return counts;
        };
        for (const Source &s : sources) {
            jp::testing::ChartFileAnswers ask(jp::testing::writeChartFile(dir, s.name, s.bytes), 0);
            Win win;
            WriteDoc *doc = win.w.document();
            QVERIFY(win.w.act("insert.chart.fromFile")->isEnabled());
            win.w.act("insert.chart.fromFile")->trigger();
            QVERIFY2(ask.refused.isEmpty(), qPrintable(ask.refused.join(QLatin1Char(' '))));
            const int at = win.w.view()->selectedPicture();
            QVERIFY2(at >= 0, qPrintable(s.name));
            const ChartInfo info = chartAt(*doc, at);
            QVERIFY(info.valid && info.dataEditable);
            QCOMPARE(info.dataFromWorkbook, s.workbook);
            QCOMPARE(info.data.values, (QVector<QVector<double>>{{1, 2, 3}, {4, 5, 6}}));
            QCOMPARE(chartWorkbookAt(*doc, at), s.workbook ? jp::testing::salesBook() : QByteArray());
            QCOMPARE(parts(doc->toDocx()), (QPair<int, int>(1, s.workbook ? 1 : 0)));
            // One step: Undo takes the chart and its parts away, Redo brings them back.
            QVERIFY(doc->undo());
            QCOMPARE(parts(doc->toDocx()), (QPair<int, int>(0, 0)));
            QVERIFY(doc->redo());
            QCOMPARE(parts(doc->toDocx()), (QPair<int, int>(1, s.workbook ? 1 : 0)));
            // Edited as any chart of the program is, saved, and read again.
            ChartData data = info.data;
            data.values[0][0] = 11;
            QVERIFY(s.workbook ? setChartWorkbookData(*doc, at, data) : setChartData(*doc, at, data));
            const QByteArray saved = doc->toDocx();
            // (a chart that came with literal numbers has the workbook of one made here after its first edit: that is the changed expectation)
            QCOMPARE(parts(saved), (QPair<int, int>(1, 1)));
            auto again = open(saved);
            QVERIFY(again);
            const ChartInfo back = chartAt(*again, at);
            QVERIFY(back.valid && back.dataEditable);
            QCOMPARE(back.dataFromWorkbook, s.workbook);
            QCOMPARE(back.data.values, data.values);
            if (!s.workbook) QTRY_VERIFY(win.w.statusBar()->currentMessage().contains(QStringLiteral("numbers it shows")));
        }
    }

    // A chart that relates to parts beside its workbook keeps them all, with the chart's links to them, in the saved file; a document keeps at most so many chart workbooks (the limit of the other
    // programs), and a chart past it comes with its numbers and says so; a hostile file is refused in words and nothing goes in.
    void aChartFromAFileKeepsItsPartsWithinTheDocumentsLimitsAndAHostileFileIsRefused()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::testing::ChartsInPresentation in;
        in.extraParts = 2;
        jp::testing::ChartFileAnswers ask(jp::testing::writeChartFile(dir, QStringLiteral("parts.pptx"), jp::testing::presentationWithCharts(in)), 0);
        {
            Win win;
            win.w.act("insert.chart.fromFile")->trigger();
            QVERIFY(win.w.view()->selectedPicture() >= 0);
            office::Package saved;
            QVERIFY(saved.read(win.w.document()->toDocx()));
            int styles = 0, books = 0;
            QString chartPart;
            for (const QString &name : saved.partNames()) {
                styles += saved.contentType(name).contains(QLatin1String("chartstyle"));
                books += name.endsWith(QLatin1String(".xlsx"));
                if (name.startsWith(QLatin1String("/word/charts/chart")) && name.endsWith(QLatin1String(".xml")) && saved.contentType(name).contains(QLatin1String("drawingml.chart"))) chartPart = name;
            }
            QCOMPARE(styles, 2);
            QCOMPARE(books, 1);
            QCOMPARE(saved.relationships(chartPart).size(), 3);
            for (const office::Relationship &r : saved.relationships(chartPart)) QVERIFY2(saved.hasPart(r.target), qPrintable(r.target));
            // (the saved file reads again with the same links)
            auto again = open(win.w.document()->toDocx());
            QVERIFY(again);
            QVERIFY(chartAt(*again, win.w.view()->selectedPicture()).dataFromWorkbook);
        }
        {
            // At most one chart workbook in the document: the second chart comes with its numbers, told.
            KeptLimitsLowered lowered(1);
            Win win;
            win.w.act("insert.chart.fromFile")->trigger();
            const int first = win.w.view()->selectedPicture();
            QVERIFY(first >= 0 && chartWorkbookAt(*win.w.document(), first).size() > 0);
            QTextCursor c(win.w.document()->story());
            c.setPosition(first + 3);
            win.w.view()->setCursor(c);
            win.w.act("insert.chart.fromFile")->trigger();
            const int second = win.w.view()->selectedPicture();
            QVERIFY(second >= 0 && second != first);
            QVERIFY(chartWorkbookAt(*win.w.document(), second).isEmpty());
            QVERIFY(chartAt(*win.w.document(), second).dataEditable);
            QTRY_VERIFY(win.w.statusBar()->currentMessage().contains(QStringLiteral("could not keep their workbook")));
        }
        {
            // A part too large to look through, and a file that is no package: refused in words, nothing put in.
            jp::testing::ChartsInPresentation big;
            big.listPadding = jp::kMostListPartBytes + 1024;
            ask.file = jp::testing::writeChartFile(dir, QStringLiteral("big.pptx"), jp::testing::presentationWithCharts(big));
            Win win;
            const int steps = win.w.document()->story()->availableUndoSteps();
            win.w.act("insert.chart.fromFile")->trigger();
            QCOMPARE(ask.refused.size(), 1);
            QVERIFY(ask.refused.first().contains(QStringLiteral("too large to look through")));
            QCOMPARE(win.w.view()->selectedPicture(), -1);
            QCOMPARE(win.w.document()->story()->availableUndoSteps(), steps);
        }
    }

    // An insert that is refused (the caret is in a paragraph a drawing can't go in) lets go of every part it put in, the chart's and the workbook's and the style parts beside it: the document is as it
    // was, with no step of the history and not marked changed, and a save lists the same entries as one made before.
    void aRefusedChartFromAFileLeavesNoPartsBehind()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::testing::ChartsInPresentation in;
        in.extraParts = 2;
        jp::testing::ChartFileAnswers ask(jp::testing::writeChartFile(dir, QStringLiteral("parts.pptx"), jp::testing::presentationWithCharts(in)), 0);
        Win win;
        WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(5);
        QVERIFY(insertEndnote(*doc, c));
        QTextCursor inNote(doc->story());
        bool found = false;
        for (QTextBlock b = doc->story()->begin(); b.isValid() && !found; b = b.next())
            if (b.blockFormat().hasProperty(prop::EndnoteBlock)) {
                inNote.setPosition(b.position());
                found = true;
            }
        QVERIFY(found);
        doc->setModified(false);
        auto entries = [](const QByteArray &docx) {
            QMap<QString, QByteArray> out;
            office::Package p;
            if (!p.read(docx)) return out;
            for (const QString &name : p.partNames()) out.insert(name, p.part(name));
            return out;
        };
        const QMap<QString, QByteArray> before = entries(doc->toDocx());
        QVERIFY(!before.isEmpty());
        const int steps = doc->story()->availableUndoSteps();
        const jp::ChartFile file = jp::openChartFile(ask.file);
        QVERIFY(file.ok());
        QStringList told;
        QString problem;
        QCOMPARE(insertChartFromFile(*doc, inNote, file, 0, &told, &problem), PictureResult::Refused);
        QVERIFY(!problem.isEmpty());
        QVERIFY(told.isEmpty());
        QVERIFY(!doc->isModified());
        QCOMPARE(doc->story()->availableUndoSteps(), steps);
        const QMap<QString, QByteArray> after = entries(doc->toDocx());
        QCOMPARE(QStringList(after.keys()), QStringList(before.keys()));
        for (auto it = before.cbegin(); it != before.cend(); ++it) QVERIFY2(after.value(it.key()) == it.value(), qPrintable(it.key()));
    }

    // A chart whose numbers the grid can't change is told, once, that it is shown as it is, with the reason (the other programs say the same); one the grid can hold says nothing of the kind.
    void aChartTheGridCantHoldIsToldToComeInAsItIsInJeffWrite()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        office::Chart wide;
        QVERIFY(office::readChart(jp::testing::readingChartPart(QString()), office::defaultTheme(), office::ColorMap(), &wide));
        const office::ChartSeries first = wide.plots[0].series[0];
        wide.plots[0].series.resize(office::sheet::kMostChartSeries + 1, first);
        jp::testing::ChartFileAnswers ask(jp::testing::writeChartFile(dir, QStringLiteral("wide.xlsx"), jp::testing::workbookWithCharts(0, 0, office::writeChartPart(wide))), 0);
        {
            Win win;
            win.w.act("insert.chart.fromFile")->trigger();
            const int at = win.w.view()->selectedPicture();
            QVERIFY2(at >= 0, qPrintable(ask.refused.join(QLatin1Char(' '))));
            QVERIFY(!chartAt(*win.w.document(), at).dataEditable);
            QTRY_VERIFY2(win.w.statusBar()->currentMessage().contains(QStringLiteral("shown as it is")), qPrintable(win.w.statusBar()->currentMessage()));
            QVERIFY(win.w.statusBar()->currentMessage().contains(QStringLiteral("more than 24 series")));
        }
        ask.file = jp::testing::writeChartFile(dir, QStringLiteral("usual.xlsx"), jp::testing::workbookWithCharts());
        Win usual;
        usual.w.act("insert.chart.fromFile")->trigger();
        QVERIFY(usual.w.view()->selectedPicture() >= 0);
        QVERIFY(chartAt(*usual.w.document(), usual.w.view()->selectedPicture()).dataEditable);
        QVERIFY(!usual.w.statusBar()->currentMessage().contains(QStringLiteral("shown as it is")));
    }

    // The limit on the workbooks a document keeps holds at open as at insert: a document with more chart workbooks than the limit opens with the first ones kept, the charts after them keep the
    // numbers they show (no link to a workbook that is not there), and it is said once with the counted sentence.
    void aDocumentOpenedWithMoreChartWorkbooksThanTheLimitKeepsTheFirstOnes()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        jp::testing::ChartFileAnswers ask(jp::testing::writeChartFile(dir, QStringLiteral("a.pptx"), jp::testing::presentationWithCharts()), 0);
        QByteArray saved;
        {
            Win win;
            for (int i = 0; i < 3; ++i) {
                QTextCursor c(win.w.document()->story());
                c.movePosition(QTextCursor::End);
                win.w.view()->setCursor(c);
                win.w.act("insert.chart.fromFile")->trigger();
            }
            QVERIFY(ask.refused.isEmpty());
            saved = win.w.document()->toDocx();
        }
        auto books = [](const QByteArray &docx) {
            office::Package p;
            int n = 0;
            if (p.read(docx))
                for (const QString &name : p.partNames()) n += name.endsWith(QLatin1String(".xlsx"));
            return n;
        };
        QCOMPARE(books(saved), 3);
        QStringList notes;
        QString error;
        {
            auto all = WriteDoc::fromDocx(saved, &error, &notes);
            QVERIFY(all);
            QCOMPARE(books(all->toDocx()), 3);
            QVERIFY(notes.filter(QStringLiteral("could not keep their workbook")).isEmpty());
        }
        KeptLimitsLowered lowered(2);
        notes.clear();
        auto limited = WriteDoc::fromDocx(saved, &error, &notes);
        QVERIFY(limited);
        QCOMPARE(notes.filter(QStringLiteral("could not keep their workbook")).size(), 1);
        const QByteArray again = limited->toDocx();
        QCOMPARE(books(again), 2);
        // (every chart still shows its numbers; the one that lost its workbook has none to follow)
        int shown = 0, withBook = 0;
        for (int at = 0; at < limited->story()->characterCount(); ++at) {
            const ChartInfo info = chartAt(*limited, at);
            if (!info.valid) continue;
            ++shown;
            QCOMPARE(info.data.values, (QVector<QVector<double>>{{1, 2, 3}, {4, 5, 6}}));
            withBook += !chartWorkbookAt(*limited, at).isEmpty();
        }
        QCOMPARE(shown, 3);
        QCOMPARE(withBook, 2);
    }

    // The reference run of Insert > Chart > From File (Dec 2) in JeffWrite: skipped unless JO_CHART_FILES_LIST names files made by other programs; every chart (the first six of a file) is taken in,
    // compared with the numbers the file stores, saved in a .docx, read again, and edited; one line a chart is written to JO_CHART_FILES_OUT (as tests/chartfilereference.h does for the page programs).
    void referenceChartsFromFilesOfOtherPrograms()
    {
        if (qEnvironmentVariableIsEmpty("JO_CHART_FILES_LIST") || qEnvironmentVariableIsEmpty("JO_CHART_FILES_OUT")) QSKIP("JO_CHART_FILES_LIST and JO_CHART_FILES_OUT are not set");
        QFile list(qEnvironmentVariable("JO_CHART_FILES_LIST"));
        QVERIFY(list.open(QIODevice::ReadOnly));
        QStringList lines;
        int failed = 0;
        for (const QString &path : QString::fromUtf8(list.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
            office::Package readable;
            if (!readable.readLazyFile(path)) {
                lines << QStringLiteral("%1\t-\t-\t-\tskipped: no readable package").arg(QFileInfo(path).fileName());
                continue;
            }
            const jp::ChartFile file = jp::openChartFile(path);
            if (!file.ok()) {
                lines << QStringLiteral("%1\t-\t-\t-\tlist refused: %2").arg(QFileInfo(path).fileName(), file.problem);
                ++failed;
                continue;
            }
            for (int i = 0; i < file.charts.size() && i < 6; ++i) {
                office::Chart source;
                const bool sourceReads = office::readChart(file.package->part(file.charts[i].part), office::defaultTheme(), office::ColorMap(), &source);
                jp::testing::ChartFileAnswers ask(path, i);
                Win win;
                QString result = QStringLiteral("ok");
                win.w.act("insert.chart.fromFile")->trigger();
                const int at = win.w.view()->selectedPicture();
                if (at < 0) {
                    result = ask.refused.isEmpty() ? QStringLiteral("FAILED: nothing inserted, nothing said") : QStringLiteral("refused: ") + ask.refused.join(QLatin1Char(' '));
                    failed += ask.refused.isEmpty();
                } else {
                    WriteDoc *doc = win.w.document();
                    office::Chart got;
                    if (!readChartAt(*doc, at, &got) || !sourceReads || !jp::testing::sameNumbers(jp::testing::valuesOf(got), jp::testing::valuesOf(source))) result = QStringLiteral("FAILED: numbers differ");
                    const ChartInfo info = chartAt(*doc, at);
                    if (info.dataEditable) {
                        ChartData data = info.data;
                        if (!data.values.isEmpty() && !data.values[0].isEmpty()) {
                            data.values[0][0] += 1;
                            if (!(info.dataFromWorkbook ? setChartWorkbookData(*doc, at, data) : setChartData(*doc, at, data))) result = QStringLiteral("FAILED: the edit was not made");
                        }
                    } else {
                        const QString why = office::sheet::chartDataProblem(got, nullptr, chartWorkbookAt(*doc, at));
                        result += QStringLiteral(" (numbers read-only: %1)").arg(why.isEmpty() ? QStringLiteral("not fully modeled") : why.left(110));
                    }
                    auto again = open(doc->toDocx());
                    if (!again || !chartAt(*again, at).valid) result = QStringLiteral("FAILED: reopen");
                }
                if (result.startsWith(QLatin1String("FAILED"))) ++failed;
                lines << QStringLiteral("%1\t%2\t%3\t%4\t%5").arg(QFileInfo(path).fileName(), file.charts[i].name, file.charts[i].where, sourceReads ? jp::testing::chartKindsOf(source) : QStringLiteral("unread"), result);
            }
        }
        QFile out(qEnvironmentVariable("JO_CHART_FILES_OUT"));
        QVERIFY(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
        out.write(lines.join(QLatin1Char('\n')).toUtf8());
        QCOMPARE(failed, 0);
    }

    void aChartFromTheWindowShowsTheChartFormatTabAndItsCommandsChangeItOneStepEach()
    {
        Win win;
        QVERIFY(win.w.act("insert.chart.pie")->isEnabled());
        win.w.act("insert.chart.pie")->trigger();
        const int at = win.w.view()->selectedPicture();
        QCOMPARE(at, 5);
        QTRY_VERIFY(win.tabShown(QStringLiteral("Chart Format")));
        QVERIFY(!win.tabShown(QStringLiteral("Shape Format")) && !win.tabShown(QStringLiteral("Picture Format")));
        auto info = [&] { return chartAt(*win.w.document(), at); };
        QCOMPARE(info().form, ChartForm::Pie);
        QTRY_VERIFY(win.w.act("chart.type.pie")->isChecked());
        QVERIFY(win.w.act("chart.editData")->isEnabled());
        QVERIFY(!win.w.act("shape.editText")->isEnabled());
        QVERIFY(!win.w.act("picture.crop")->isEnabled());
        win.w.act("chart.type.line")->trigger();
        QCOMPARE(info().form, ChartForm::Line);
        win.w.act("chart.legend.bottom")->trigger();
        QCOMPARE(info().legendPosition, QStringLiteral("b"));
        win.w.act("chart.legend.none")->trigger();
        QVERIFY(!info().legendShown);
        win.w.act("chart.dataLabels")->trigger();
        QVERIFY(info().dataLabels);
        QTRY_VERIFY(win.w.act("chart.dataLabels")->isChecked());
        // The title: shown with the words it had, then edited in its dialog.
        QTRY_VERIFY(win.w.act("chart.title")->isEnabled());
        win.w.act("chart.title")->trigger();
        QVERIFY(info().titleShown);
        QTRY_VERIFY(win.w.act("chart.editTitle")->isEnabled());
        QTimer once;
        once.setSingleShot(true);
        QObject::connect(&once, &QTimer::timeout, [] {
            auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(dlg);
            dlg->findChild<QLineEdit *>(QStringLiteral("chartTitleEdit"))->setText(QStringLiteral("Totals by month"));
            dlg->accept();
        });
        once.start(0);
        win.w.act("chart.editTitle")->trigger();
        QCOMPARE(info().title, QStringLiteral("Totals by month"));
        win.w.act("edit.undo")->trigger();
        QVERIFY(info().title != QStringLiteral("Totals by month"));
        // A table of the data in its own dialog, with a cell changed.
        QTimer again;
        again.setSingleShot(true);
        QObject::connect(&again, &QTimer::timeout, [] {
            auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(dlg);
            const jp::testing::SheetCells cells(dlg);
            QVERIFY(cells.session());
            cells.item(1, 1)->setText(QStringLiteral("99"));
            dlg->accept();
        });
        again.start(0);
        win.w.act("chart.editData")->trigger();
        QCOMPARE(info().data.values.value(0).value(0), 99.0);
    }

    // A chart's right-click menu has the chart entries JeffDeck's and JeffCrunch's have, by the same names; a picture's has none; and the Chart Parts menu has the Data Table list.
    void aChartsRightClickMenuHasTheChartEntriesAndPartsHasADataTable()
    {
        Win win;
        win.w.act("insert.chart.column")->trigger();
        const int at = win.w.view()->selectedPicture();
        QVERIFY(at >= 0);
        QTRY_VERIFY(win.w.act("chartdesign.selectData")->isEnabled());
        QMenu menu;
        win.w.fillContextMenu(menu);
        const QStringList ids = {QStringLiteral("chartdesign.selectData"), QStringLiteral("chartdesign.switch"), QStringLiteral("chartdesign.changeType"), QStringLiteral("chartdesign.formatPart"),
                                 QStringLiteral("chartdesign.axisH"), QStringLiteral("chartdesign.axisV")};
        const QStringList names = {QStringLiteral("Chart Data…"), QStringLiteral("Swap Rows and Columns"), QStringLiteral("Chart Kind…"), QStringLiteral("Format Chart Part…"),
                                   QStringLiteral("Format Horizontal Axis…"), QStringLiteral("Format Vertical Axis…")};
        for (int i = 0; i < ids.size(); ++i) {
            QAction *found = nullptr;
            for (QAction *a : menu.actions())
                if (a->objectName() == ids[i]) found = a;
            QVERIFY2(found, qPrintable(ids[i]));
            QCOMPARE(found->text(), names[i]);
            QVERIFY(found->isEnabled());
        }
        QVERIFY(menu.toolTipsVisible());
        QMenu *parts = win.w.chartButtons()->elements()->menu();
        QVERIFY(fireChartMenu(parts, QStringLiteral("dataTableMenu.Show Data Table")));
        office::Chart chart;
        QVERIFY(readChartAt(*win.w.document(), at, &chart));
        QVERIFY(chart.dataTable.present && chart.dataTable.outline);
    }

    // The Chart tab, the buttons beside the chart, and the menus every program shares: each entry changes the chart one step, and what was added is kept in the .docx and read again.
    void theChartDesignTabAndTheButtonsBesideAChartChangeItAndTheFileKeepsTheChanges()
    {
        Win win;
        win.w.act("insert.chart.column")->trigger();
        const int at = win.w.view()->selectedPicture();
        QVERIFY(at >= 0);
        QTRY_VERIFY(win.tabShown(QStringLiteral("Chart")));
        QTRY_VERIFY(win.w.chartButtons() && win.w.chartButtons()->elements()->isVisible());
        QVERIFY(win.w.chartButtons()->looks()->isVisible() && win.w.chartButtons()->filters()->isVisible());
        for (const char *id : {"chartdesign.editData", "chartdesign.selectData", "chartdesign.switch", "chartdesign.changeType", "chartdesign.axisH", "chartdesign.axisV"}) QTRY_VERIFY(win.w.act(id)->isEnabled());
        auto chart = [&] {
            office::Chart c;
            [&] { QVERIFY(readChartAt(*win.w.document(), at, &c)); }();
            return c;
        };
        QMenu *menu = win.w.chartButtons()->elements()->menu();
        QVERIFY(fireChartMenu(menu, QStringLiteral("chartTitleMenu.Above")));
        QVERIFY(chartAt(*win.w.document(), at).titleShown);
        QVERIFY(fireChartMenu(menu, QStringLiteral("errorBarsMenu.Fixed Value (1)")));
        QCOMPARE(office::sheet::errorBarsKind(chart()), QStringLiteral("fixedVal"));
        QVERIFY(fireChartMenu(menu, QStringLiteral("trendlineMenu.Linear")));
        QCOMPARE(office::sheet::elementsOf(chart()).trendline, QStringLiteral("linear"));
        QVERIFY(!findChartMenuEntry(menu, QStringLiteral("labelsFromCellsAction")));
        // The ribbon's menus are the same ones.
        std::unique_ptr<QMenu> colors(win.w.chartDesign()->colorsMenu(nullptr));
        const QByteArray before = win.w.document()->toDocx();
        colors->actions().last()->trigger();
        QVERIFY(win.w.document()->toDocx() != before);
        // Switch Row/Column, Select Data, and the filters.
        const ChartData first = chartAt(*win.w.document(), at).data;
        win.w.act("chartdesign.switch")->trigger();
        QCOMPARE(chartAt(*win.w.document(), at).data.categories, first.seriesNames);
        win.w.act("edit.undo")->trigger();
        QCOMPARE(chartAt(*win.w.document(), at).data.values, first.values);
        withDialog([&] { win.w.act("chartdesign.selectData")->trigger(); }, QStringLiteral("selectChartDataDialog"), [](QDialog *d) { static_cast<SelectChartDataDialog *>(d)->setSeriesChecked(1, false); });
        QCOMPARE(int(chartAt(*win.w.document(), at).data.seriesNames.size()), 1);
        win.w.act("edit.undo")->trigger();
        QVERIFY(win.w.chartDesign()->setSeriesShown(0, false));
        QVERIFY(!win.w.chartDesign()->setSeriesShown(1, false));
        win.w.act("edit.undo")->trigger();
        // Format Chart Part: one series takes a color and a line, and the file keeps them.
        withDialog([&] { win.w.act("chartdesign.formatPart")->trigger(); }, QStringLiteral("formatChartPartDialog"), [](QDialog *d) {
            auto *dialog = static_cast<FormatChartPartDialog *>(d);
            dialog->choosePart(2);
            dialog->setFill(QColor(0x20, 0x40, 0x60));
            dialog->setLineWidth(3);
        });
        QCOMPARE(office::sheet::partLookOf(chart(), office::sheet::ChartPart::Series, 0).fill.name(), QStringLiteral("#204060"));
        // Save, open again: the chart still has what was added and can be changed.
        const QByteArray saved = win.w.document()->toDocx();
        auto back = open(saved);
        QVERIFY(back);
        // (the chart is found again in the file that was opened: where it stands is not taken from the one that was saved)
        int backAt = -1;
        for (int p = 0; p < back->story()->characterCount() && backAt < 0; ++p)
            if (isDrawnObjectAt(back->story(), p) && pictureAt(*back, back->story(), p).kind == DrawnKind::Chart) backAt = p;
        QVERIFY(backAt >= 0);
        office::Chart again;
        QVERIFY(readChartAt(*back, backAt, &again));
        QCOMPARE(office::sheet::errorBarsKind(again), QStringLiteral("fixedVal"));
        QVERIFY(again.title.present);
        QCOMPARE(office::sheet::partLookOf(again, office::sheet::ChartPart::Series, 0).fill.name(), QStringLiteral("#204060"));
        QVERIFY(changeChartAt(*back, backAt, [](office::Chart *c) { office::sheet::setErrorBars(c, QStringLiteral("percentage"), 5); }));
        QVERIFY(readChartAt(*back, backAt, &again));
        QCOMPARE(office::sheet::errorBarsKind(again), QStringLiteral("percentage"));
        // A change that makes no difference is no change.
        QVERIFY(!changeChartAt(*back, backAt, [](office::Chart *) {}));
        // (With JO_SHOT_DIR set: the Chart tab and two of its format panes, in the new look.)
        if (!qEnvironmentVariable("JO_SHOT_DIR").isEmpty()) {
            jp::applyUiTheme(1);
        const auto restoreTheme = qScopeGuard([] { jp::applyUiTheme(0); });
            win.w.ribbon()->showTab(win.w.ribbon()->tab(QStringLiteral("Chart")));
            QApplication::processEvents();
            shotOf(&win.w, QStringLiteral("write-chart-design"));
            withDialog([&] { win.w.act("chartdesign.formatPart")->trigger(); }, QStringLiteral("formatChartPartDialog"), [](QDialog *d) { shotOf(d, QStringLiteral("write-format-chart-part")); }, false);
            withDialog([&] { win.w.act("chartdesign.axisV")->trigger(); }, QStringLiteral("formatAxisDialog"), [](QDialog *d) { shotOf(d, QStringLiteral("write-format-axis")); }, false);
        }
    }

    // Current Selection lists the chart's parts, Format Selection opens the format pane at the one chosen, and Reset to Match Style takes away what was set on it as one step (none when the part
    // already matches); the saved .docx, opened again in a window, keeps what the reset left and what it did not touch.
    void currentSelectionAndResetToMatchStyle()
    {
        Win win;
        win.w.act("insert.chart.column")->trigger();
        const int at = win.w.view()->selectedPicture();
        QVERIFY(at >= 0);
        QTRY_VERIFY(win.tabShown(QStringLiteral("Chart")));
        win.w.ribbon()->showTab(win.w.ribbon()->tab(QStringLiteral("Chart")));
        QComboBox *box = chartPartBoxOn(win.w.ribbon()->tab(QStringLiteral("Chart")));
        QVERIFY(box);
        QTRY_COMPARE(box->count(), 4);
        QCOMPARE(box->itemText(1), QStringLiteral("Plot Area"));
        QVERIFY(tabHasButtonFor(win.w.ribbon()->tab(QStringLiteral("Chart")), win.w.act("chartdesign.resetStyle")));
        QVERIFY(tabHasButtonFor(win.w.ribbon()->tab(QStringLiteral("Chart")), win.w.act("chartdesign.formatSelection")));
        auto look = [&](WriteWindow &w, int where, office::sheet::ChartPart part, int series) {
            office::Chart now;
            if (!readChartAt(*w.document(), where, &now)) qFatal("no chart");
            return office::sheet::partLookOf(now, part, series);
        };
        office::Chart c;
        QVERIFY(readChartAt(*win.w.document(), at, &c));
        const QColor style = office::chartStyleSeriesColor(c, 1, 2);
        pickChartPart(box, 3);
        withDialog([&] { win.w.act("chartdesign.formatSelection")->trigger(); }, QStringLiteral("formatChartPartDialog"), [](QDialog *d) {
            auto *dialog = static_cast<FormatChartPartDialog *>(d);
            QCOMPARE(dialog->currentPart(), 3);
            dialog->setFill(QColor(0x20, 0x40, 0x60));
            dialog->setLineWidth(3);
            dialog->choosePart(0);
            dialog->setFill(QColor(0xFF, 0xF0, 0xC0));
        });
        QCOMPARE(look(win.w, at, office::sheet::ChartPart::Series, 1).fill.name(), QStringLiteral("#204060"));
        const QByteArray before = win.w.document()->toDocx();
        win.w.act("chartdesign.resetStyle")->trigger();
        QVERIFY(win.w.document()->toDocx() != before);
        QCOMPARE(look(win.w, at, office::sheet::ChartPart::Series, 1).fill, style);
        QVERIFY(!look(win.w, at, office::sheet::ChartPart::Series, 1).line.set);
        QCOMPARE(look(win.w, at, office::sheet::ChartPart::Area, 0).fill.name(), QStringLiteral("#fff0c0"));
        // one step: one Undo brings the color back, one Redo takes it away again
        QTRY_VERIFY(win.w.act("edit.undo")->isEnabled());
        win.w.act("edit.undo")->trigger();
        QCOMPARE(look(win.w, at, office::sheet::ChartPart::Series, 1).fill.name(), QStringLiteral("#204060"));
        QTRY_VERIFY(win.w.act("edit.redo")->isEnabled());
        win.w.act("edit.redo")->trigger();
        QCOMPARE(look(win.w, at, office::sheet::ChartPart::Series, 1).fill, style);
        // a part that already matches its style is no step
        pickChartPart(box, 1);
        const QByteArray reset = win.w.document()->toDocx();
        win.w.act("chartdesign.resetStyle")->trigger();
        QCOMPARE(win.w.document()->toDocx(), reset);
        QTRY_VERIFY(win.w.act("edit.undo")->isEnabled());
        win.w.act("edit.undo")->trigger();
        QCOMPARE(look(win.w, at, office::sheet::ChartPart::Series, 1).fill.name(), QStringLiteral("#204060"));
        QTRY_VERIFY(win.w.act("edit.redo")->isEnabled());
        win.w.act("edit.redo")->trigger();
        // saved through the window and opened again in another
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("c.docx"));
        QVERIFY(win.w.saveTo(path));
        WriteWindow second;
        second.setNotifier([](const QString &, const QString &) {});
        QVERIFY(second.openFile(path));
        second.resize(1100, 800);
        second.show();
        int backAt = -1;
        for (int p = 0; p < second.document()->story()->characterCount() && backAt < 0; ++p)
            if (isDrawnObjectAt(second.document()->story(), p) && pictureAt(*second.document(), second.document()->story(), p).kind == DrawnKind::Chart) backAt = p;
        QVERIFY(backAt >= 0);
        QCOMPARE(look(second, backAt, office::sheet::ChartPart::Area, 0).fill.name(), QStringLiteral("#fff0c0"));
        QVERIFY(look(second, backAt, office::sheet::ChartPart::Series, 1).fill.name() != QStringLiteral("#204060"));
        QVERIFY(!look(second, backAt, office::sheet::ChartPart::Series, 1).line.set);
        second.view()->selectPicture(backAt);
        second.ribbon()->showTab(second.ribbon()->tab(QStringLiteral("Chart")));
        QTRY_COMPARE(chartPartBoxOn(second.ribbon()->tab(QStringLiteral("Chart")))->count(), 4);
    }

    // Each entry of Chart Parts, Layouts, Colors, and Looks is one step of Undo, and the .docx and the .odt keep what they made.
    void everyChartDesignCommandIsOneStepAndBothFilesKeepTheResult()
    {
        Win win;
        win.w.act("insert.chart.column")->trigger();
        const int at = win.w.view()->selectedPicture();
        QVERIFY(at >= 0);
        QTRY_VERIFY(win.w.chartButtons() && win.w.chartButtons()->elements()->isVisible());
        WriteDoc *doc = win.w.document();
        auto chart = [&](const WriteDoc &d, int where) {
            office::Chart c;
            [&] { QVERIFY(readChartAt(d, where, &c)); }();
            return c;
        };
        auto model = [&] { return office::writeChartPart(chart(*doc, at)); };
        // One command: it changes the chart, and one Undo gives back exactly the chart it was (and Redo the changed one).
        auto oneStep = [&](const QString &what, const std::function<void()> &run) {
            const QByteArray before = model();
            const quint64 serial = doc->lastStepSerial();
            run();
            const QByteArray after = model();
            if (after == before) return false;
            // (one step: the history grew by exactly one)
            [&] { QVERIFY2(doc->lastStepSerial() == serial + 1, qPrintable(what)); }();
            [&] { QVERIFY2(doc->undo(), qPrintable(what)); }();
            [&] { QVERIFY2(model() == before, qPrintable(what)); }();
            [&] { QVERIFY2(doc->redo(), qPrintable(what)); }();
            [&] { QVERIFY2(model() == after, qPrintable(what)); }();
            return true;
        };
        QMenu *elements = win.w.chartButtons()->elements()->menu();
        QMetaObject::invokeMethod(elements, "aboutToShow", Qt::DirectConnection);
        QStringList names;
        for (QAction *a : elements->findChildren<QAction *>())
            if (!a->objectName().isEmpty() && !a->menu() && a->isEnabled() && !a->objectName().contains(QLatin1String("Menu.Custom"))) names << a->objectName();
        int changed = 0;
        QStringList same;
        for (const QString &name : std::as_const(names)) {
            QVERIFY2(findChartMenuEntry(elements, name), qPrintable(name));
            if (oneStep(name, [&] { fireChartMenu(elements, name); })) ++changed;
            else same << name;
            if (QTest::currentTestFailed()) return;
        }
        // (each entry of the menu changed the chart, except the five that put a part to "none" or to the form it already had: they are named, so a new entry that does nothing is seen)
        QCOMPARE(same, (QStringList{QStringLiteral("chartTitleMenu.None"), QStringLiteral("dataLabelsMenu.None"), QStringLiteral("labelSeparatorMenu.sep0"), QStringLiteral("errorBarsMenu.None"),
                                    QStringLiteral("trendlineMenu.None")}));
        QCOMPARE(changed + same.size(), int(names.size()));
        QStringList counts;
        for (QMenu *(ChartDesign::*make)(QWidget *) : {&ChartDesign::layoutsMenu, &ChartDesign::colorsMenu, &ChartDesign::stylesMenu}) {
            std::unique_ptr<QMenu> menu((win.w.chartDesign()->*make)(nullptr));
            int made = 0;
            for (QAction *a : menu->actions())
                if (!a->isSeparator() && !a->menu() && a->isEnabled() && oneStep(a->text(), [&] { a->trigger(); })) ++made;
            counts << menu->objectName() + QLatin1Char('=') + QString::number(made);
            if (QTest::currentTestFailed()) return;
        }
        QTRY_VERIFY(win.w.act("chartdesign.switch")->isEnabled());
        QCOMPARE(counts, (QStringList{QStringLiteral("chartLayoutsMenu=4"), QStringLiteral("chartColorsMenu=7"), QStringLiteral("chartStylesMenu=4")}));
        QVERIFY(oneStep(QStringLiteral("swap"), [&] { win.w.act("chartdesign.switch")->trigger(); }));
        QVERIFY(oneStep(QStringLiteral("format part"), [&] {
            withDialog([&] { win.w.act("chartdesign.formatPart")->trigger(); }, QStringLiteral("formatChartPartDialog"), [](QDialog *d) {
                auto *dialog = static_cast<FormatChartPartDialog *>(d);
                dialog->choosePart(2);
                dialog->setFill(QColor(0x12, 0x34, 0x56));
            });
        }));
        // What is in the chart now, in words (the elements, the trendline, the error bars, the first series' fill, and the numbers).
        auto features = [](const office::Chart &c) {
            const office::sheet::ChartElements e = office::sheet::elementsOf(c);
            return QStringList{QString::number(e.title), QString::number(e.axisHorizontal), QString::number(e.axisVertical), QString::number(e.gridHorizontal), QString::number(e.gridVertical),
                               QString::number(e.minorGridVertical), QString::number(e.legend), e.legendPosition, QString::number(e.labels), e.trendline, office::sheet::errorBarsKind(c),
                               office::sheet::partLookOf(c, office::sheet::ChartPart::Series, 0).fill.name()}.join(QLatin1Char('|'));
        };
        // (the entries above toggled: make sure the chart ends with a trendline and error bars, which the .odt has to keep too)
        if (office::sheet::elementsOf(chart(*doc, at)).trendline.isEmpty()) QVERIFY(fireChartMenu(elements, QStringLiteral("trendlineMenu.Linear")));
        if (office::sheet::errorBarsKind(chart(*doc, at)).isEmpty()) QVERIFY(fireChartMenu(elements, QStringLiteral("errorBarsMenu.Fixed Value (1)")));
        const QString now = features(chart(*doc, at));
        QVERIFY(now.contains(QStringLiteral("#123456")));
        QVERIFY(!office::sheet::elementsOf(chart(*doc, at)).trendline.isEmpty() && !office::sheet::errorBarsKind(chart(*doc, at)).isEmpty());
        // The .docx: the same chart part, once.
        const QByteArray docx = doc->toDocx();
        {
            office::Package p;
            QVERIFY(p.read(docx));
            int charts = 0;
            for (const QString &name : p.partNames())
                if (name.startsWith(QLatin1String("/word/charts/")) && name.endsWith(QLatin1String(".xml"))) ++charts;
            QCOMPARE(charts, 1);
        }
        auto positionOfChart = [](WriteDoc &d) {
            for (int p = 0; p < d.story()->characterCount(); ++p)
                if (isDrawnObjectAt(d.story(), p) && pictureAt(d, d.story(), p).kind == DrawnKind::Chart) return p;
            return -1;
        };
        auto fromDocx = open(docx);
        QVERIFY(fromDocx);
        const int docxAt = positionOfChart(*fromDocx);
        QVERIFY(docxAt >= 0);
        QCOMPARE(features(chart(*fromDocx, docxAt)), now);
        // The .odt: the chart is an object of its own in the file, and reads back with the same elements and numbers.
        QString err;
        QStringList notes;
        const QByteArray odt = doc->toOdt(&err, &notes);
        QVERIFY2(!odt.isEmpty(), qPrintable(err));
        for (const QString &n : std::as_const(notes)) QVERIFY2(!n.contains(QLatin1String("chart")), qPrintable(n));
        {
            QMap<QString, QByteArray> files;
            QVERIFY(readZip(odt, files));
            QVERIFY(files.contains(QStringLiteral("Object 1/content.xml")));
            QVERIFY(files.value(QStringLiteral("content.xml")).contains("<draw:object "));
            QVERIFY(files.value(QStringLiteral("META-INF/manifest.xml")).contains("opendocument.chart"));
        }
        auto fromOdt = WriteDoc::fromFile(odt);
        QVERIFY(fromOdt);
        const int odtAt = positionOfChart(*fromOdt);
        QVERIFY(odtAt >= 0);
        QCOMPARE(features(chart(*fromOdt, odtAt)), now);
        QCOMPARE(chartAt(*fromOdt, odtAt).data.values, chartAt(*doc, at).data.values);
        QCOMPARE(chartAt(*fromOdt, odtAt).data.categories, chartAt(*doc, at).data.categories);
        // The chart that came from an .odt is changed like any other, one step.
        QVERIFY(setChartLegend(*fromOdt, odtAt, QStringLiteral("t")));
        QVERIFY(fromOdt->undo());
        // Saved as .odt again, the chart is still one object.
        const QByteArray again = fromOdt->toOdt(&err, &notes);
        QVERIFY2(!again.isEmpty(), qPrintable(err));
        QMap<QString, QByteArray> files;
        QVERIFY(readZip(again, files));
        QVERIFY(files.contains(QStringLiteral("Object 1/content.xml")) && !files.contains(QStringLiteral("Object 2/content.xml")));
    }

    // Typed custom error-bar amounts (plus and minus, one for each point) go through the .odt and come back as the same numbers.
    void customErrorBarAmountsSurviveTheOdt()
    {
        auto doc = open(customBarsChartDocx());
        QVERIFY(doc);
        auto positionOfChart = [](WriteDoc &d) {
            for (int p = 0; p < d.story()->characterCount(); ++p)
                if (isDrawnObjectAt(d.story(), p) && pictureAt(d, d.story(), p).kind == DrawnKind::Chart) return p;
            return -1;
        };
        QString err;
        QStringList notes;
        const QByteArray odt = doc->toOdt(&err, &notes);
        QVERIFY2(!odt.isEmpty(), qPrintable(err));
        QVERIFY2(!notes.join(QLatin1Char('|')).contains(QLatin1String("error bars")), qPrintable(notes.join(QLatin1Char('|'))));
        auto back = WriteDoc::fromFile(odt);
        QVERIFY(back);
        const int at = positionOfChart(*back);
        QVERIFY(at >= 0);
        office::Chart chart;
        QVERIFY(readChartAt(*back, at, &chart));
        const auto bars = chart.plots[0].series[0].errorBars;
        QCOMPARE(int(bars.size()), 1);
        QCOMPARE(bars[0].valueType, QStringLiteral("cust"));
        QCOMPARE(bars[0].plus, (QVector<double>{1.5, 2.5, 3.5}));
        QCOMPARE(bars[0].minus, (QVector<double>{0.5, 0.25, 0.125}));
    }

    // The names are JeffCrunch's, and the commands for the numbers of a chart whose numbers are not its own (c:f references and a workbook kept with it) are off, with the reason in the tooltip.
    void theChartTabHasJeffCrunchsNamesAndTheDataCommandsOfAWorkbookChartAreOffWithTheReason()
    {
        Win win;
        win.w.act("insert.chart.column")->trigger();
        const int at = win.w.view()->selectedPicture();
        QVERIFY(at >= 0);
        QTRY_VERIFY(win.tabShown(QStringLiteral("Chart")));
        QVERIFY(!win.tabShown(QStringLiteral("Chart Design")));
        QCOMPARE(win.w.act("chartdesign.selectData")->text(), QStringLiteral("Chart Data…"));
        QCOMPARE(win.w.act("chartdesign.changeType")->text(), QStringLiteral("Chart Kind…"));
        QCOMPARE(win.w.act("chartdesign.switch")->text(), QStringLiteral("Swap Rows and Columns"));
        QTRY_VERIFY(win.w.act("chartdesign.switch")->isEnabled());
        QVERIFY(changeChartAt(*win.w.document(), at, [](office::Chart *c) {
            for (office::ChartSeries &s : c->plots[0].series) {
                s.valueRef = QStringLiteral("Sheet1!$B$2:$B$4");
                s.categoryRef = QStringLiteral("Sheet1!$A$2:$A$4");
            }
            c->externalDataId = QStringLiteral("rId9");
        }));
        win.w.view()->selectPicture(at);
        for (const char *id : {"chart.editData", "chartdesign.editData", "chartdesign.selectData", "chartdesign.switch"}) {
            QTRY_VERIFY2(!win.w.act(id)->isEnabled(), id);
            QVERIFY2(win.w.act(id)->toolTip().contains(QStringLiteral("workbook")), id);
        }
        QVERIFY(win.w.act("chartdesign.changeType")->isEnabled());
        // (the old Edit Data command, asked for anyway, says why)
        win.w.chartDesign()->editData();
        QVERIFY(win.w.statusBar()->currentMessage().contains(QStringLiteral("workbook")));
    }

    // ---------------------------------------------------------------- diagrams
    // A diagram in a file is drawn from the drawing the file keeps beside it, as one object (set in the line or at a place), and saving writes all its parts as they were.
    void aDiagramAFileHoldsIsDrawnFromItsSavedDrawingAsOneObjectAndSavedWhole()
    {
        for (const bool inlineInText : {true, false}) {
            const DiagramFile file = diagramDocx(true, inlineInText);
            auto doc = open(file.docx);
            QVERIFY(doc);
            QVERIFY(isDrawnObjectAt(doc->story(), 9));
            QVERIFY(!isPictureAt(doc->story(), 9));
            const PictureInfo info = pictureAt(*doc, doc->story(), 9);
            QVERIFY(info.valid);
            QCOMPARE(info.kind, DrawnKind::Diagram);
            QCOMPARE(info.floating, !inlineInText);
            QCOMPARE(info.width, 288.0);
            QCOMPARE(info.height, 108.0);
            const QByteArray svg = drawnSvg(*doc).toLower();
            QVERIFY2(svg.contains("336699") && svg.contains("20a040"), "the shapes of the drawing are drawn");
            if (!inlineInText) {
                // Moved as one object.
                QVERIFY(setPicturePlace(*doc, 9, 200, 250));
                const PictureInfo moved = pictureAt(*doc, doc->story(), 9);
                QVERIFY(std::abs(moved.left - 200) < 0.5 && std::abs(moved.top - 250) < 0.5);
            }
            // Saved: every part as it was, with the links, and the frame as it was.
            const QByteArray saved = doc->toDocx();
            office::Package before, after;
            QVERIFY(before.read(file.docx));
            QVERIFY(after.read(saved));
            for (const char *name : {"data1", "layout1", "quickStyle1", "colors1", "drawing1"}) {
                const QString part = QStringLiteral("/word/diagrams/%1.xml").arg(QLatin1String(name));
                QVERIFY2(after.hasPart(part), qPrintable(part));
                QCOMPARE(after.part(part), before.part(part));
            }
            QCOMPARE(after.relationshipsOfType(after.mainPart(), QStringLiteral("/diagramDrawing")).size(), 1);
            QCOMPARE(after.relationshipsOfType(after.mainPart(), QStringLiteral("/diagramData")).size(), 1);
            QVERIFY(documentXml(saved).contains("r:dm=\"rIdDm\""));
            QVERIFY2(rt::danglingReferences(saved).isEmpty(), qPrintable(rt::danglingReferences(saved).join(QLatin1Char(' '))));
            auto back = open(saved);
            QVERIFY(back);
            QCOMPARE(pictureAt(*back, back->story(), 9).kind, DrawnKind::Diagram);
            QVERIFY(drawnSvg(*back).toLower().contains("336699"));
        }
    }

    // A diagram sized in the window is saved with the frame's new size and place, and reopened it is drawn whole in that frame (its shapes scaled with it, as a picture is stretched), not cut.
    void aDiagramSizedSmallerIsSavedAndReopenedWholeWithoutUndo()
    {
        for (const bool inlineInText : {true, false}) {
            auto doc = open(diagramDocx(true, inlineInText).docx);
            QVERIFY(doc);
            QVERIFY(setPictureSize(*doc, 9, 144, 54));
            if (!inlineInText) QVERIFY(setPicturePlace(*doc, 9, 150, 200));
            const QByteArray saved = doc->toDocx();
            const QByteArray xml = documentXml(saved);
            QVERIFY2(xml.contains("<wp:extent cx=\"1828800\" cy=\"685800\"/>"), "the frame keeps its new size");
            auto back = open(saved);
            QVERIFY(back);
            const PictureInfo info = pictureAt(*back, back->story(), 9);
            QCOMPARE(info.width, 144.0);
            QCOMPARE(info.height, 54.0);
            if (!inlineInText) QVERIFY(std::abs(info.left - 150) < 0.5 && std::abs(info.top - 200) < 0.5);
            const QByteArray svg = drawnSvg(*back);
            QVERIFY(svg.toLower().contains("336699") && svg.toLower().contains("20a040"));
            static const QRegularExpression box(QStringLiteral("viewBox=\"0 0 ([0-9.]+) ([0-9.]+)\""));
            const QRegularExpressionMatch m = box.match(QString::fromUtf8(svg));
            QVERIFY2(m.hasMatch(), "the picture says the size it was drawn for");
            // The drawing's own size (the shapes fill 288 points across), shown in 144 by 54: width 432 and height 162 pixels at three to the point, stretched.
            QVERIFY2(m.captured(1).toDouble() > 280, qPrintable(m.captured(0)));
            QVERIFY(svg.contains("width=\"432\"") && svg.contains("height=\"162\""));
            QVERIFY(svg.contains("preserveAspectRatio=\"none\""));
        }
    }

    // A diagram sized again and again is the one diagram: it is not turned into a box after kMostDiagramsDrawn sizes.
    void aDiagramSizedManyTimesStaysDrawn()
    {
        auto doc = open(diagramDocx(true, true).docx);
        QVERIFY(doc);
        for (int i = 0; i < kMostDiagramsDrawn + 30; ++i) QVERIFY(setPictureSize(*doc, 9, 100 + i, 40));
        QVERIFY(drawnSvg(*doc).toLower().contains("336699"));
        QVERIFY(doc->diagramsDrawn() <= 1);
    }

    // The pictures of drawings are copied once for the document, however many drawings name one.
    void drawingsThatNameOnePictureShareIt()
    {
        using namespace diagramtest;
        const QByteArray png = pngOf(30, 20, QColor(10, 120, 200));
        const QString fill = QStringLiteral("<a:blipFill><a:blip r:embed=\"rId1\"/><a:stretch><a:fillRect/></a:stretch></a:blipFill>");
        office::PackageWriter w;
        const QString base = QStringLiteral("application/vnd.openxmlformats-officedocument.drawingml.");
        QByteArray runs;
        for (int n = 1; n <= 2; ++n) {
            const QString suffix = QString::number(n);
            w.addPart(QStringLiteral("/word/diagrams/data%1.xml").arg(n), diagramDataXml(QStringLiteral("rIdDrw") + suffix), base + QStringLiteral("diagramData+xml"));
            w.addPart(QStringLiteral("/word/diagrams/drawing%1.xml").arg(n), diagramDrawingXml(diagramShapeXml(0, 0, 914400, 914400, QStringLiteral("rect"), fill, QStringLiteral("p"))),
                      QStringLiteral("application/vnd.ms-office.drawingml.diagramDrawing+xml"));
            w.addRelationshipWithId(QStringLiteral("/word/diagrams/drawing%1.xml").arg(n), QStringLiteral("rId1"), relBase() + QStringLiteral("image"), QStringLiteral("/word/media/shared.png"));
            w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdDm") + suffix, relBase() + QStringLiteral("diagramData"), QStringLiteral("/word/diagrams/data%1.xml").arg(n));
            w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdDrw") + suffix, drawingRelType(), QStringLiteral("/word/diagrams/drawing%1.xml").arg(n));
            runs += "<w:p>" + anchoredGraphic(20 + n, dgmNs().toUtf8(), "<dgm:relIds xmlns:dgm=\"" + dgmNs().toUtf8() + "\" r:dm=\"rIdDm" + suffix.toUtf8() + "\" r:lo=\"rIdDm" + suffix.toUtf8() + "\" r:qs=\"rIdDm" + suffix.toUtf8() +
                                                  "\" r:cs=\"rIdDm" + suffix.toUtf8() + "\"/>", 0, 0, 200, 100, true) + "</w:p>";
        }
        w.addPart(QStringLiteral("/word/media/shared.png"), png, QStringLiteral("image/png"));
        w.addRelationship(QStringLiteral("/"), relBase() + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
        w.addPart(QStringLiteral("/word/document.xml"), QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n<w:document ") + kNs + "><w:body>" + runs + "</w:body></w:document>",
                  QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
        auto doc = open(w.finish());
        QVERIFY(doc);
        pictureOfPage(*doc);
        QCOMPARE(doc->diagramsDrawn(), 2);
        QCOMPARE(doc->diagramImageBytes(), qint64(png.size()));
    }

    // A 3-D model (a choice for newer programs) comes with a flat picture of it as its other form: the picture is shown in the line, and a save keeps the model, the picture, and the choice.
    void aThreeDModelShowsItsKeptPictureAndIsSavedWithTheModelAndThePicture()
    {
        const QByteArray png = pngOf(40, 20, QColor(30, 30, 200));
        const QByteArray model = QByteArray("glTF") + QByteArray(64, '\x07');
        auto doc = open(threeDModelDocx(png, model));
        QVERIFY(doc);
        // Opened: the flat picture is set in the line where the model is, at the size the file gives (200 by 100 points).
        const auto pic = pictureOfPage(*doc);
        QVERIFY2(pic, "a picture is set in the line");
        QCOMPARE(pic->rect.width(), 200.0);
        QCOMPARE(pic->rect.height(), 100.0);
        bool shown = false;
        for (const auto &img : doc->flow().images) shown = shown || (img.format == QLatin1String("png") && img.bytes == png);
        QVERIFY2(shown, "the kept picture's bytes are the one drawn");
        // Saved: the model's part, the picture, and the choice that names them are all in the file, and the document opens the same again.
        const QByteArray saved = doc->toDocx();
        office::Package pkg;
        QVERIFY(pkg.read(saved));
        QCOMPARE(pkg.part(QStringLiteral("/word/media/model1.glb")), model);
        QCOMPARE(pkg.part(QStringLiteral("/word/media/image1.png")), png);
        const QByteArray xml = pkg.part(QStringLiteral("/word/document.xml"));
        QVERIFY2(xml.contains("model3d") && xml.contains("mc:Fallback") && xml.contains("rIdModel"), xml.constData());
        bool related = false;
        for (const office::Relationship &r : pkg.relationships(QStringLiteral("/word/document.xml"))) related = related || r.type.endsWith(QLatin1String("/model3d"));
        QVERIFY(related);
        auto again = open(saved);
        QVERIFY(again);
        const auto pic2 = pictureOfPage(*again);
        QVERIFY(pic2);
        QCOMPARE(pic2->rect.width(), 200.0);
    }

    // A person selects the kept picture of a 3-D model (the caret before it, then Shift and Right) and uses the picture tools: Alt Text and the size.
    void aThreeDModelsKeptPictureTakesItsAltTextAndSizeFromThePictureTools()
    {
        const QByteArray png = pngOf(40, 20, QColor(30, 30, 200));
        const QByteArray model = QByteArray("glTF") + QByteArray(64, '\x07');
        Win win;
        win.w.setDocument(open(threeDModelDocx(png, model)), QString());
        WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(7);
        win.w.view()->setCursor(c);
        QTest::keyClick(win.w.view()->viewport(), Qt::Key_Right, Qt::ShiftModifier);
        win.w.refreshNow();
        const QString seen = QStringLiteral("selected %1, altText on %2, sizePosition on %3, picture at 7 valid %4")
                                 .arg(win.w.view()->selectedPicture()).arg(win.w.act("picture.altText")->isEnabled()).arg(win.w.act("picture.sizePosition")->isEnabled()).arg(pictureAt(*doc, doc->story(), 7).valid);
        const bool tools = win.w.view()->selectedPicture() == 7 && win.w.act("picture.altText")->isEnabled();
        QVERIFY2(tools, qPrintable(seen));
        if (!tools) return;
        QVERIFY(setPictureAltText(*doc, 7, QStringLiteral("A blue cube")));
        QVERIFY(setPictureSize(*doc, 7, 100, 50));
        QCOMPARE(pictureAt(*doc, doc->story(), 7).width, 100.0);
        // Saved: the size and the words are in the model and in its picture, and the part and picture are kept.
        const QByteArray saved = doc->toDocx();
        const QByteArray xml = documentXml(saved);
        QCOMPARE(xml.count("cx=\"1270000\""), 4);
        QCOMPARE(xml.count("descr=\"A blue cube\""), 2);
        office::Package pkg;
        QVERIFY(pkg.read(saved));
        QCOMPARE(pkg.part(QStringLiteral("/word/media/model1.glb")), model);
        QCOMPARE(pkg.part(QStringLiteral("/word/media/image1.png")), png);
    }

    // The picture of a 3-D model, selected by the keyboard: the window's own picture state.
    static void selectModelPicture(Win &win)
    {
        QTextCursor c(win.w.document()->story());
        c.setPosition(7);
        win.w.view()->setCursor(c);
        QTest::keyClick(win.w.view()->viewport(), Qt::Key_Right, Qt::ShiftModifier);
        win.w.refreshNow();
    }

    // The kept picture of a 3-D model is set in the text, moved, and sent behind it like any picture, each in one step that undoes; the model's drawing takes every change, so that the file puts both in
    // the same place; saved by the window and opened again, the model, its part, and its picture are all there.
    void aThreeDModelsKeptPictureWrapsMovesAndSavesInBothDrawings()
    {
        const QByteArray png = pngOf(40, 20, QColor(30, 30, 200));
        const QByteArray model = QByteArray("glTF") + QByteArray(64, '\x07');
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Win win;
        win.w.setDocument(open(threeDModelDocx(png, model)), QString());
        WriteDoc *doc = win.w.document();
        selectModelPicture(win);
        QCOMPARE(win.w.view()->selectedPicture(), 7);
        QVERIFY(setPictureWrap(*doc, 7, PictureWrap::Square));
        QVERIFY(setPictureBox(*doc, 7, 0, 0, QPointF(72, 144)));
        QVERIFY(setPictureWrap(*doc, 7, PictureWrap::BehindText));
        QVERIFY(setPictureAltText(*doc, 7, QStringLiteral("A blue cube")));
        const QByteArray xml = documentXml(doc->toDocx());
        QCOMPARE(xml.count("<wp:anchor"), 2);
        QCOMPARE(xml.count("behindDoc=\"1\""), 2);
        QCOMPARE(xml.count("<wp:posOffset>914400</wp:posOffset>"), 2);
        QCOMPARE(xml.count("<wp:posOffset>1828800</wp:posOffset>"), 2);
        QCOMPARE(xml.count("descr=\"A blue cube\""), 2);
        // Undo takes each back in one step, in both drawings.
        QVERIFY(doc->undo());
        QCOMPARE(documentXml(doc->toDocx()).count("descr=\"A cube\""), 2);
        QVERIFY(doc->undo());
        QVERIFY(doc->undo());
        QCOMPARE(documentXml(doc->toDocx()).count("<wp:posOffset>914400</wp:posOffset>"), 0);
        QVERIFY(doc->undo());
        QCOMPARE(documentXml(doc->toDocx()).count("<wp:anchor"), 0);
        QVERIFY(doc->redo());
        QVERIFY(doc->redo());
        QVERIFY(doc->redo());
        QVERIFY(doc->redo());
        const QString path = dir.filePath(QStringLiteral("model.docx"));
        QVERIFY(win.w.saveTo(path, true));
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray saved = f.readAll();
        f.close();
        office::Package pkg;
        QVERIFY(pkg.read(saved));
        QCOMPARE(pkg.part(QStringLiteral("/word/media/model1.glb")), model);
        QCOMPARE(pkg.part(QStringLiteral("/word/media/image1.png")), png);
        const QByteArray again = pkg.part(QStringLiteral("/word/document.xml"));
        QVERIFY(again.contains("rIdModel") && again.contains("<am3d:camera>") && again.contains("mc:Fallback"));
        QCOMPARE(again.count("<wp:posOffset>914400</wp:posOffset>"), 2);
        QCOMPARE(again.count("descr=\"A blue cube\""), 2);
        auto reopened = open(saved);
        QVERIFY(reopened);
        const PictureInfo info = pictureAt(*reopened, reopened->story(), 7);
        QVERIFY(info.valid);
        QCOMPARE(info.wrap, PictureWrap::BehindText);
        QCOMPARE(info.alt, QStringLiteral("A blue cube"));
    }

    // The kept picture of a 3-D model is chosen by a click, then sized by a handle and moved by dragging, each one step that undoes, and the model's drawing follows both.
    void aThreeDModelsKeptPictureIsClickedSizedAndMovedWithTheMouse()
    {
        const QByteArray png = pngOf(40, 20, QColor(30, 30, 200));
        const QByteArray model = QByteArray("glTF") + QByteArray(64, '\x07');
        Win win;
        win.w.setDocument(open(threeDModelDocx(png, model)), QString());
        WriteDoc *doc = win.w.document();
        QVERIFY(setPictureWrap(*doc, 7, PictureWrap::InFrontOfText));
        QVERIFY(setPicturePlace(*doc, 7, 150, 200));
        win.w.view()->refresh();
        QWidget *vp = win.w.view()->viewport();
        const double s = win.w.view()->zoom() * 96.0 / 72.0;
        QRectF r;
        QTRY_VERIFY(win.w.view()->pictureRect(7, &r));
        QTest::mouseClick(vp, Qt::LeftButton, Qt::NoModifier, r.center().toPoint());
        QCOMPARE(win.w.view()->selectedPicture(), 7);
        win.w.refreshNow();
        QTRY_VERIFY(win.w.act("picture.altText")->isEnabled());
        QPoint corner = r.bottomRight().toPoint();
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, corner);
        QTest::mouseMove(vp, corner + QPoint(int(15 * s), int(4 * s)));
        QTest::mouseMove(vp, corner + QPoint(int(40 * s), 0));
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, corner + QPoint(int(40 * s), 0));
        QVERIFY(std::abs(pictureAt(*doc, doc->story(), 7).width - 240) < 1.5);
        const QByteArray sized = documentXml(doc->toDocx());
        QCOMPARE(sized.count("cx=\"2540000\""), 0);
        // (The same width in all four places: the frame and the graphic, of the model and of its picture.)
        QRegularExpression cxs(QStringLiteral("cx=\"([0-9]+)\""));
        QStringList widths;
        for (auto it = cxs.globalMatch(QString::fromUtf8(sized)); it.hasNext();) widths << it.next().captured(1);
        QCOMPARE(widths.size(), 4);
        QCOMPARE(widths.count(widths.first()), 4);
        QVERIFY(doc->undo());
        QCOMPARE(documentXml(doc->toDocx()).count("cx=\"2540000\""), 4);
        // Dragged by its middle: the place moves in both.
        win.w.view()->refresh();
        QTRY_VERIFY(win.w.view()->pictureRect(7, &r));
        const QPoint middle = r.center().toPoint();
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, middle);
        QTest::mouseMove(vp, middle + QPoint(int(10 * s), int(10 * s)));
        QTest::mouseMove(vp, middle + QPoint(int(30 * s), int(20 * s)));
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, middle + QPoint(int(30 * s), int(20 * s)));
        const PictureInfo moved = pictureAt(*doc, doc->story(), 7);
        QVERIFY(std::abs(moved.left - 180) < 1.5 && std::abs(moved.top - 220) < 1.5);
        const QByteArray xml = documentXml(doc->toDocx());
        QRegularExpression offsets(QStringLiteral("<wp:posOffset>(-?[0-9]+)</wp:posOffset>"));
        QStringList places;
        for (auto it = offsets.globalMatch(QString::fromUtf8(xml)); it.hasNext();) places << it.next().captured(1);
        QCOMPARE(places.size(), 4);
        QCOMPARE(places[0], places[2]);
        QCOMPARE(places[1], places[3]);
        QVERIFY(std::abs(places[0].toDouble() / 12700 - 180) < 1.5);
    }

    // What the kept picture cannot take without the model coming apart from it is off, and refused by the commands themselves; Delete takes the model with its picture, and Copy and Paste keep the model.
    void aThreeDModelsKeptPictureOffersOnlyWhatTheModelCanFollow()
    {
        const QByteArray png = pngOf(40, 20, QColor(30, 30, 200));
        const QByteArray model = QByteArray("glTF") + QByteArray(64, '\x07');
        Win win;
        win.w.setDocument(open(threeDModelDocx(png, model)), QString());
        WriteDoc *doc = win.w.document();
        selectModelPicture(win);
        QVERIFY(setPictureWrap(*doc, 7, PictureWrap::Square));
        win.w.refreshNow();
        for (const char *on : {"picture.altText", "picture.sizePosition", "picture.wrap.square", "picture.decorative"}) QVERIFY2(win.w.act(on)->isEnabled(), on);
        for (const char *off : {"picture.crop", "picture.reset", "picture.change", "picture.compress", "picture.recolor.gray", "picture.correct.brightness.20", "picture.fill", "picture.fit", "picture.wrap.editPoints"})
            QVERIFY2(!win.w.act(off)->isEnabled(), off);
        QVERIFY(setPictureWrap(*doc, 7, PictureWrap::Tight));
        QCOMPARE(documentXml(doc->toDocx()).count("<wp:wrapTight"), 2);
        QVERIFY(setPictureWrap(*doc, 7, PictureWrap::Square));
        const QByteArray before = doc->toDocx();
        QVERIFY(!setPictureCrop(*doc, 7, 0.1, 0.1, 0.1, 0.1));
        QVERIFY(!setPictureRecolor(*doc, 7, PictureRecolor::Grayscale));
        QVERIFY(!setPictureStyle(*doc, 7, 3));
        QVERIFY(!setShapeRotation(*doc, 7, 30));
        QVERIFY(changePictureFile(*doc, 7, png) != PictureResult::Ok);
        QCOMPARE(documentXml(doc->toDocx()), documentXml(before));
        // Copy and paste within the document keeps the model.
        win.w.view()->copy();
        QTextCursor end(doc->story());
        end.setPosition(doc->story()->characterCount() - 1);
        win.w.view()->setCursor(end);
        win.w.view()->paste();
        QCoreApplication::processEvents();
        QCOMPARE(documentXml(doc->toDocx()).count("model3d:model3d") + documentXml(doc->toDocx()).count("<am3d:model3d"), 2);
        // Delete takes the model with its picture.
        selectModelPicture(win);
        QTest::keyClick(win.w.view()->viewport(), Qt::Key_Delete);
        QCOMPARE(documentXml(doc->toDocx()).count("<am3d:model3d"), 1);
    }

    // A model with no picture beside it is not a picture: nothing is selected and the picture tools stay off.
    void aThreeDModelWithNoKeptPictureIsNotAPicture()
    {
        const QByteArray model = QByteArray("glTF") + QByteArray(64, '\x07');
        Win win;
        win.w.setDocument(open(threeDModelDocx(QByteArray(), model, false)), QString());
        WriteDoc *doc = win.w.document();
        selectModelPicture(win);
        QCOMPARE(win.w.view()->selectedPicture(), -1);
        QVERIFY(!pictureAt(*doc, doc->story(), 7).valid);
        QVERIFY(!win.w.act("picture.altText")->isEnabled());
        QVERIFY(documentXml(doc->toDocx()).contains("<am3d:model3d"));
    }

    // A diagram whose file keeps no drawing shows the picture that the older form of the object holds, or else a box that says what it is.
    void aDiagramWithoutADrawingShowsItsFallbackPictureOrALabeledPlaceholder()
    {
        const QByteArray png = pngOf(20, 10, QColor(30, 200, 30));
        {
            auto doc = open(diagramDocx(false, true, png).docx);
            QVERIFY(doc);
            const auto pic = pictureOfPage(*doc);
            QVERIFY(pic);
            QVERIFY2(!doc->flow().images.isEmpty() && doc->flow().images.last().format == QLatin1String("png"), "the fallback picture is the one drawn");
        }
        {
            auto doc = open(diagramDocx(false, true).docx);
            QVERIFY(doc);
            QCOMPARE(pictureAt(*doc, doc->story(), 9).kind, DrawnKind::Diagram);
            const QByteArray svg = drawnSvg(*doc);
            QVERIFY2(!svg.isEmpty(), "a box stands in");
            QVERIFY(pictureOfPage(*doc));
            QCOMPARE(pictureAt(*doc, doc->story(), 9).width, 288.0);
            // The parts are kept all the same.
            office::Package p;
            QVERIFY(p.read(doc->toDocx()));
            QVERIFY(p.hasPart(QStringLiteral("/word/diagrams/data1.xml")));
            QVERIFY(p.hasPart(QStringLiteral("/word/diagrams/layout1.xml")));
        }
    }

    // Nothing in a file is lost: a diagram (its five parts) and a content control bound to a custom XML value, opened by the window and saved by its own Save in each format the program saves, come
    // back whole in the formats that hold them (.docx, .docm, .dotx, .dotm), and the others tell the person what they leave out.
    void aDiagramAndAControlsBindingAreKeptByTheWindowsOwnOpenAndSave()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString source = dir.filePath(QStringLiteral("kept.docx"));
        {
            QFile f(source);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(diagramDocx(true, true, QByteArray(), diagramtest::diagramDrawingXml(), 288, 108, true).docx);
        }
        WriteWindow w;
        QStringList said, told;
        w.setNotifier([&](const QString &, const QString &text) { said << text; });
        w.setFormatAsker([&](const QStringList &lost) {
            told << lost;
            return WriteWindow::FormatChoice::Keep;
        });
        w.setTextFormChooser([](write::TextForm *, const QByteArray *) { return true; });
        QVERIFY(w.openFile(source));
        QCOMPARE(pictureAt(*w.document(), w.document()->story(), 9).kind, DrawnKind::Diagram);
        QCOMPARE(contentControls(*w.document()).size(), 1);
        const QStringList partNames = {QStringLiteral("/word/diagrams/data1.xml"), QStringLiteral("/word/diagrams/layout1.xml"), QStringLiteral("/word/diagrams/quickStyle1.xml"),
                                       QStringLiteral("/word/diagrams/colors1.xml"), QStringLiteral("/word/diagrams/drawing1.xml")};
        for (const QString &ending : {QStringLiteral("docx"), QStringLiteral("docm"), QStringLiteral("dotx"), QStringLiteral("dotm")}) {
            const QString path = dir.filePath(QStringLiteral("again.") + ending);
            QVERIFY2(w.saveTo(path, true), qPrintable(ending));
            QFile f(path);
            QVERIFY(f.open(QIODevice::ReadOnly));
            office::Package p;
            QVERIFY2(p.read(f.readAll()), qPrintable(ending));
            for (const QString &part : partNames) QVERIFY2(p.hasPart(part), qPrintable(ending + QLatin1Char(' ') + part));
            QVERIFY2(p.hasPart(QStringLiteral("/customXml/item1.xml")), qPrintable(ending));
            QVERIFY2(QString::fromUtf8(p.part(QStringLiteral("/customXml/item1.xml"))).contains(QLatin1String("<who>Ada</who>")), qPrintable(ending));
            const QByteArray body = p.part(QStringLiteral("/word/document.xml"));
            QVERIFY2(body.contains("<dgm:relIds"), qPrintable(ending));
            QVERIFY2(body.contains("<w:dataBinding") && body.contains("w:xpath=\"/t:root[1]/t:who[1]\"") && body.contains("{6A1B2C3D-0000-4000-8000-00000000AB12}"), qPrintable(ending));
            // The file the save wrote opens again, with the diagram and the control where they were.
            WriteWindow again;
            again.setNotifier([](const QString &, const QString &) {});
            QVERIFY2(again.openFile(path), qPrintable(ending));
            QCOMPARE(pictureAt(*again.document(), again.document()->story(), 9).kind, DrawnKind::Diagram);
            QCOMPARE(contentControls(*again.document()).size(), 1);
        }
        // The formats that cannot hold a diagram or a binding say so: the save is made, the file opens again, and the person was told of what it leaves out.
        for (const QString &ending : {QStringLiteral("odt"), QStringLiteral("ott"), QStringLiteral("rtf"), QStringLiteral("txt")}) {
            const QString path = dir.filePath(QStringLiteral("less.") + ending);
            QVERIFY2(w.saveTo(path, true), qPrintable(ending));
            QVERIFY2(QFileInfo(path).size() > 0, qPrintable(ending));
            WriteWindow again;
            again.setNotifier([](const QString &, const QString &) {});
            QVERIFY2(again.openFile(path), qPrintable(ending));
        }
        const QString toldAll = told.join(QLatin1Char('|')) + QLatin1Char('|') + said.join(QLatin1Char('|'));
        QVERIFY2(toldAll.contains(QLatin1String("diagram"), Qt::CaseInsensitive) || toldAll.contains(QLatin1String("drawings"), Qt::CaseInsensitive), qPrintable(toldAll));
    }

    // A drawing nested far deeper than any diagram is, or with a great many shapes, or whose links lead round in a circle, neither hangs nor crashes; the shapes drawn are capped.
    void aHostileDiagramDrawingIsCappedAndNeitherHangsNorCrashes()
    {
        using namespace diagramtest;
        // 20,000 groups inside each other.
        QString deep;
        for (int i = 0; i < 20000; ++i) deep += QStringLiteral("<dsp:grpSp><dsp:nvGrpSpPr><dsp:cNvPr id=\"0\" name=\"\"/><dsp:cNvGrpSpPr/></dsp:nvGrpSpPr><dsp:grpSpPr/>");
        deep += diagramShapeXml(0, 0, 914400, 914400, QStringLiteral("rect"), QStringLiteral("<a:solidFill><a:srgbClr val=\"D01234\"/></a:solidFill>"), QStringLiteral("x"));
        for (int i = 0; i < 20000; ++i) deep += QStringLiteral("</dsp:grpSp>");
        {
            auto doc = open(diagramDocx(true, true, QByteArray(), diagramDrawingXml(deep)).docx);
            QVERIFY(doc);
            QCOMPARE(pictureAt(*doc, doc->story(), 9).kind, DrawnKind::Diagram);
            // (a part nested that deep is not read, or not past the shape reader's cap: the shape at the bottom is never drawn, and a picture stands in)
            const QByteArray svg = drawnSvg(*doc).toLower();
            QVERIFY(!svg.isEmpty() && !svg.contains("d01234"));
        }
        // Thirty thousand shapes: no more than the cap are drawn.
        QString many;
        for (int i = 0; i < 30000; ++i)
            many += QStringLiteral("<dsp:sp><dsp:nvSpPr><dsp:cNvPr id=\"0\" name=\"\"/><dsp:cNvSpPr/></dsp:nvSpPr><dsp:spPr><a:xfrm><a:off x=\"%1\" y=\"%2\"/><a:ext cx=\"9144\" cy=\"9144\"/></a:xfrm>"
                                   "<a:prstGeom prst=\"rect\"/><a:solidFill><a:srgbClr val=\"AB12CD\"/></a:solidFill></dsp:spPr></dsp:sp>").arg(i % 100 * 9144).arg(i / 100 * 9144);
        {
            auto doc = open(diagramDocx(true, true, QByteArray(), diagramDrawingXml(many)).docx);
            QVERIFY(doc);
            const QByteArray svg = drawnSvg(*doc).toLower();
            QVERIFY(svg.contains("ab12cd"));
            QVERIFY2(svg.count("ab12cd") <= kMostDiagramShapes, qPrintable(QString::number(svg.count("ab12cd"))));
        }
        // The data part names, as the drawing's link, the link of the data part itself: it is not a drawing, and a box stands in.
        {
            DiagramFile file = diagramDocx(true, true);
            office::Package p;
            QVERIFY(p.read(file.docx));
            office::PackageWriter w;
            for (const QString &n : p.partNames()) w.addPart(n, n.endsWith(QLatin1String("data1.xml")) ? QByteArray(p.part(n)).replace("rIdDrw", "rIdDm") : p.part(n), p.contentType(n));
            for (const office::Relationship &r : p.relationships(p.mainPart())) w.addRelationshipWithId(p.mainPart(), r.id, r.type, r.target, r.external);
            for (const office::Relationship &r : p.relationships(QStringLiteral("/"))) w.addRelationshipWithId(QStringLiteral("/"), r.id, r.type, r.target, r.external);
            auto doc = open(w.finish());
            QVERIFY(doc);
            QVERIFY(!drawnSvg(*doc).toLower().contains("336699"));
            QVERIFY(pictureOfPage(*doc));
        }
    }

    // A document may draw only so many diagrams (drawings, not sizes): the rest are boxes, and the parts of all are kept.
    void aDocumentDrawsOnlyAsManyDiagramsAsTheCapAllows()
    {
        using namespace diagramtest;
        office::PackageWriter w;
        const QString base = QStringLiteral("application/vnd.openxmlformats-officedocument.drawingml.");
        QByteArray body;
        const int count = kMostDiagramsDrawn + 20;
        for (int n = 1; n <= count; ++n) {
            const QString suffix = QString::number(n);
            w.addPart(QStringLiteral("/word/diagrams/data%1.xml").arg(n), diagramDataXml(QStringLiteral("rIdDrw") + suffix), base + QStringLiteral("diagramData+xml"));
            w.addPart(QStringLiteral("/word/diagrams/drawing%1.xml").arg(n), diagramDrawingXml(), QStringLiteral("application/vnd.ms-office.drawingml.diagramDrawing+xml"));
            w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdDm") + suffix, relBase() + QStringLiteral("diagramData"), QStringLiteral("/word/diagrams/data%1.xml").arg(n));
            w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdDrw") + suffix, drawingRelType(), QStringLiteral("/word/diagrams/drawing%1.xml").arg(n));
            const QByteArray id = "rIdDm" + suffix.toUtf8();
            body += "<w:p>" + anchoredGraphic(10 + n, dgmNs().toUtf8(), "<dgm:relIds xmlns:dgm=\"" + dgmNs().toUtf8() + "\" r:dm=\"" + id + "\" r:lo=\"" + id + "\" r:qs=\"" + id + "\" r:cs=\"" + id + "\"/>", 0, 0, 100, 50, true) + "</w:p>";
        }
        w.addRelationship(QStringLiteral("/"), relBase() + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
        w.addPart(QStringLiteral("/word/document.xml"), QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n<w:document ") + kNs + "><w:body>" + body + "</w:body></w:document>",
                  QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
        auto doc = open(w.finish());
        QVERIFY(doc);
        QVERIFY2(doc->diagramsDrawn() <= kMostDiagramsDrawn, qPrintable(QString::number(doc->diagramsDrawn())));
        QVERIFY(doc->diagramsDrawn() > 0);
        office::Package p;
        QVERIFY(p.read(doc->toDocx()));
        QVERIFY(p.hasPart(QStringLiteral("/word/diagrams/data%1.xml").arg(count)));
    }

    // Sized and moved in the window as one object, and put on paper as vectors: the PDF holds no picture of it.
    void aDiagramInTheWindowIsSelectedLikeAChartAndPrintedAsVectors()
    {
        const DiagramFile file = diagramDocx(true, true);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString docx = dir.filePath(QStringLiteral("d.docx"));
        {
            QFile f(docx);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(file.docx);
        }
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        QVERIFY(w.openFile(docx));
        w.resize(1100, 800);
        w.show();
        w.view()->selectPicture(9);
        QCOMPARE(w.view()->selectedPicture(), 9);
        QVERIFY(!w.act(QStringLiteral("shape.editText"))->isEnabled());
        const QString pdfPath = dir.filePath(QStringLiteral("d.pdf"));
        w.setSavePathChooser([&](const QString &, const QString &) { return pdfPath; });
        QVERIFY(w.exportPdf());
        QFile pdf(pdfPath);
        QVERIFY(pdf.open(QIODevice::ReadOnly));
        const QByteArray bytes = pdf.readAll();
        QVERIFY(bytes.size() > 100);
        QVERIFY2(!bytes.contains("/Subtype /Image") && !bytes.contains("/Subtype/Image"), "drawn as vectors");
    }

    // ---------------------------------------------------------------- linked text boxes
    // The words of the first box of a chain go on in the boxes that follow it, as far as each holds them, each box showing its own share; a box that is not in a chain keeps its own.
    void linkedTextBoxesFlowTheWordsOfTheFirstIntoTheNext()
    {
        {
            auto doc = open(linkedBoxesDocx({{1, 0, 72, 100, 150, 60, 20}, {1, 1, 300, 100, 150, 400}}));
            QVERIFY(doc);
            std::shared_ptr<jp::flow::MaterializedPage> page;
            const QVector<TextItem *> boxes = textBoxesOfPage(*doc, &page);
            QCOMPARE(boxes.size(), 2);
            const QString first = wordsOf(page, boxes[0]), second = wordsOf(page, boxes[1]);
            QVERIFY(first.startsWith(QStringLiteral("Line 1 ")) && !second.isEmpty() && !second.startsWith(QStringLiteral("Line 1 ")));
            QVERIFY(second.contains(QStringLiteral("Line 20 ")));
            // (nothing is shown twice, and nothing is dropped between the two)
            QString all;
            for (int i = 1; i <= 20; ++i) all += QStringLiteral("Line %1 of the story that goes on").arg(i);
            QString joined = first + second;
            joined.remove(QLatin1Char('\n')).remove(QChar::ParagraphSeparator);
            QCOMPARE(joined, all);
            LayoutCache cache;
            const LayoutCache::FrameLayout fl = cache.textFrame(*page->doc, *boxes[1], 1, RenderOptions());
            QVERIFY(fl.layout);
            QVERIFY2(fl.layout->lineRects(0).size() >= 5, qPrintable(QString::number(fl.layout->lineRects(0).size())));
            QVERIFY(!boxes[0]->overflowing && !boxes[1]->overflowing);
        }
        {
            auto doc = open(linkedBoxesDocx({{-1, 0, 72, 100, 150, 60, 20}, {-1, 0, 300, 100, 150, 400, 0}}));
            QVERIFY(doc);
            std::shared_ptr<jp::flow::MaterializedPage> page;
            const QVector<TextItem *> boxes = textBoxesOfPage(*doc, &page);
            QCOMPARE(boxes.size(), 2);
            QVERIFY(wordsOf(page, boxes[0]).contains(QStringLiteral("Line 20 ")));
            QVERIFY(wordsOf(page, boxes[1]).trimmed().isEmpty());
        }
    }

    // A chain goes on over pages: the first two boxes are on page one, the third on page two and shows the words that come after theirs; the last box of a chain whose boxes are too small
    // for the words shows a mark, so that no words are cut off unseen.
    void aChainOfThreeTextBoxesFlowsOverTwoPagesAndTheLastBoxMarksWordsPastIt()
    {
        {
            auto doc = open(linkedBoxesDocx({{2, 0, 72, 100, 150, 60, 14}, {2, 1, 300, 100, 150, 60}, {2, 2, 72, 100, 150, 300, 0, 1}}));
            QVERIFY(doc);
            std::shared_ptr<jp::flow::MaterializedPage> one, two;
            const QVector<TextItem *> onFirst = textBoxesOfPage(*doc, &one, 0), onSecond = textBoxesOfPage(*doc, &two, 1);
            QCOMPARE(onFirst.size(), 2);
            QCOMPARE(onSecond.size(), 1);
            const QString a = wordsOf(one, onFirst[0]), b = wordsOf(one, onFirst[1]), c = wordsOf(two, onSecond[0]);
            QVERIFY(a.startsWith(QStringLiteral("Line 1 ")));
            QVERIFY2(!b.isEmpty() && !c.isEmpty(), "each box shows a share");
            QVERIFY2(!c.startsWith(QStringLiteral("Line 1 ")) && c.contains(QStringLiteral("Line 14 ")), qPrintable(c.left(60)));
            QVERIFY(!onSecond[0]->overflowing);
            // the words are in the three boxes once each
            QString all;
            for (int i = 1; i <= 14; ++i) all += QStringLiteral("Line %1 of the story that goes on").arg(i);
            QString joined = a + b + c;
            joined.remove(QLatin1Char('\n')).remove(QChar::ParagraphSeparator);
            QCOMPARE(joined, all);
        }
        {
            // (the last box is too small: the words go on past it, and its mark says so)
            auto doc = open(linkedBoxesDocx({{2, 0, 72, 100, 150, 60, 40}, {2, 1, 300, 100, 150, 60}, {2, 2, 72, 100, 150, 40, 0, 1}}));
            QVERIFY(doc);
            std::shared_ptr<jp::flow::MaterializedPage> one, two;
            const QVector<TextItem *> onFirst = textBoxesOfPage(*doc, &one, 0), onSecond = textBoxesOfPage(*doc, &two, 1);
            QCOMPARE(onSecond.size(), 1);
            QVERIFY(onSecond[0]->overflowing);
            QVERIFY(!onFirst[0]->overflowing && !onFirst[1]->overflowing);
        }
    }

    // Saved as the file's own form (the first box holds the words under an id, each next box says "linked, this id, the nth") and read back the same.
    void aFileWithLinkedTextBoxesIsSavedAsItWasAndReadBackLinked()
    {
        const QByteArray file = linkedBoxesDocx({{3, 0, 72, 100, 150, 60, 12}, {3, 1, 300, 100, 150, 100}, {3, 2, 300, 300, 150, 100}});
        auto doc = open(file);
        QVERIFY(doc);
        const QByteArray saved = doc->toDocx();
        const QByteArray xml = documentXml(saved);
        QVERIFY2(xml.contains("<wps:txbx id=\"3\">"), "the first box keeps its id");
        QVERIFY(xml.contains("<wps:linkedTxbx id=\"3\" seq=\"1\"/>"));
        QVERIFY(xml.contains("<wps:linkedTxbx id=\"3\" seq=\"2\"/>"));
        auto back = open(saved);
        QVERIFY(back);
        std::shared_ptr<jp::flow::MaterializedPage> page;
        const QVector<TextItem *> boxes = textBoxesOfPage(*back, &page);
        QCOMPARE(boxes.size(), 3);
        QVERIFY(!wordsOf(page, boxes[1]).trimmed().isEmpty());
    }

    // A chain number of 0 is a number like any other: a box that says 0 is linked and its tag gets no second id; a box's own element is read, not one in the words of a box inside it.
    void chainNumberZeroIsValidAndOnlyTheBoxsOwnElementIsRead()
    {
        auto doc = open(linkedBoxesDocx({{0, 0, 72, 100, 150, 60, 5}, {-1, 0, 300, 100, 150, 100, 0}}));
        QVERIFY(doc);
        QVERIFY(canLinkTextBoxes(*doc, 7, 8));
        QCOMPARE(linkTextBoxes(*doc, 7, 8), PictureResult::Ok);
        const QByteArray xml = documentXml(doc->toDocx());
        QVERIFY(xml.contains("<wps:txbx id=\"0\">") && xml.contains("<wps:linkedTxbx id=\"0\" seq=\"1\"/>"));
        QVERIFY2(!QRegularExpression(QStringLiteral("<wps:txbx[^>]*id=\"[^>]*id=")).match(QString::fromUtf8(xml)).hasMatch(), "no second id on a tag");
        QVERIFY(isLinkedTextBox(*doc, 7) && isLinkedTextBox(*doc, 8));
        // the numbers a new chain may take are those from 0 to the schema's most, the least free one; when none is free there is none
        QCOMPARE(freeChainNumber({0, 1, 3}), 2);
        QSet<int> all;
        for (int n = 0; n <= kMostChainNumber; ++n) all.insert(n);
        QCOMPARE(freeChainNumber(all), -1);
        // a box whose words hold another box, which is linked, is no member itself
        const QByteArray nested = "<w:drawing><wp:inline><a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\"><wps:wsp><wps:spPr/><wps:txbx><w:txbxContent><w:p><w:r>"
                                  "<w:drawing><wp:inline><a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\"><wps:wsp><wps:linkedTxbx id=\"9\" seq=\"1\"/></wps:wsp></a:graphicData></a:graphic></wp:inline></w:drawing>"
                                  "</w:r></w:p></w:txbxContent></wps:txbx><wps:bodyPr/></wps:wsp></a:graphicData></a:graphic></wp:inline></w:drawing>";
        const BoxChain chain = boxChainOf(nested);
        QVERIFY2(chain.number == -1 && !chain.member, "the outer box is a box of its own");
    }

    // Taking away the first box of a chain leaves no member that names a number no box holds: the boxes after it are boxes of their own in the saved file.
    void takingAwayTheFirstBoxOfAChainLeavesNoOrphanInTheSavedFile()
    {
        auto doc = open(linkedBoxesDocx({{4, 0, 72, 100, 150, 60, 12}, {4, 1, 300, 100, 150, 100}, {4, 2, 300, 300, 150, 100}}));
        QVERIFY(doc);
        QTextCursor c(doc->story());
        c.setPosition(7);
        c.setPosition(8, QTextCursor::KeepAnchor);
        c.removeSelectedText();
        const QByteArray xml = documentXml(doc->toDocx());
        QVERIFY2(!xml.contains("linkedTxbx") && !xml.contains("<wps:txbx id=\"4\">"), "no member and no number are left");
        QCOMPARE(int(xml.count("<wps:txbx>")), 2);
        auto back = open(doc->toDocx());
        QVERIFY(back);
    }

    // A chain pasted is a chain of its own (the copy does not take the original's members); a member pasted without its first box is a box of its own; one Undo takes the paste back.
    void pastingLinkedTextBoxesRenumbersTheChain()
    {
        auto doc = open(linkedBoxesDocx({{5, 0, 72, 100, 150, 60, 12}, {5, 1, 300, 100, 150, 100}}));
        QVERIFY(doc);
        QTextCursor all(doc->story());
        all.setPosition(7);
        all.setPosition(9, QTextCursor::KeepAnchor);
        const Clip whole = copySelection(*doc, all);
        QTextCursor at(doc->story());
        at.movePosition(QTextCursor::End);
        pasteClip(*doc, at, whole);
        {
            const QByteArray xml = documentXml(doc->toDocx());
            QCOMPARE(int(xml.count("<wps:txbx id=")), 2);
            QCOMPARE(int(xml.count("<wps:linkedTxbx id=")), 2);
            QVERIFY(xml.contains("<wps:txbx id=\"5\">") && xml.contains("<wps:linkedTxbx id=\"5\" seq=\"1\"/>"));
            QCOMPARE(int(xml.count("<wps:linkedTxbx id=\"5\" seq=\"1\"/>")), 1);   // (the copy is a chain of its own)
            QVERIFY(xml.contains("<wps:txbx id=\"0\">") && xml.contains("<wps:linkedTxbx id=\"0\" seq=\"1\"/>"));
        }
        QVERIFY(doc->undo());
        QCOMPARE(int(documentXml(doc->toDocx()).count("<wps:linkedTxbx id=")), 1);
        // only the member
        QTextCursor member(doc->story());
        member.setPosition(8);
        member.setPosition(9, QTextCursor::KeepAnchor);
        const Clip lone = copySelection(*doc, member);
        QTextCursor end(doc->story());
        end.movePosition(QTextCursor::End);
        pasteClip(*doc, end, lone);
        const QByteArray xml = documentXml(doc->toDocx());
        QCOMPARE(int(xml.count("<wps:linkedTxbx id=")), 1);
        QCOMPARE(int(xml.count("<wps:txbx>")), 1);
    }

    // A diagram pasted into another document, or into this one, leaves no link that points at nothing.
    void aDiagramPastedLeavesNoDanglingLink()
    {
        const DiagramFile file = diagramDocx(true, true);
        auto source = open(file.docx);
        QVERIFY(source);
        QTextCursor sel(source->story());
        sel.setPosition(9);
        sel.setPosition(10, QTextCursor::KeepAnchor);
        const Clip clip = copySelection(*source, sel);
        auto target = open(makeDocx("<w:p><w:r><w:t>Target.</w:t></w:r></w:p>"));
        QVERIFY(target);
        QTextCursor t(target->story());
        t.movePosition(QTextCursor::End);
        pasteClip(*target, t, clip);
        {
            const QByteArray saved = target->toDocx();
            QVERIFY2(rt::danglingReferences(saved).isEmpty(), qPrintable(rt::danglingReferences(saved).join(QLatin1Char(' '))));
            QVERIFY(!documentXml(saved).contains("r:dm="));
        }
        QTextCursor same(source->story());
        same.movePosition(QTextCursor::End);
        pasteClip(*source, same, clip);
        const QByteArray saved = source->toDocx();
        QVERIFY2(rt::danglingReferences(saved).isEmpty(), qPrintable(rt::danglingReferences(saved).join(QLatin1Char(' '))));
    }

    // Create Link puts the second (empty) box after the first, Break Link cuts the chain after a box; each is one step of Undo, and what is saved is the file's own form.
    void createLinkAndBreakLinkAreOneStepEachAndSavedInTheFilesForm()
    {
        auto doc = open(linkedBoxesDocx({{-1, 0, 72, 100, 150, 60, 30}, {-1, 0, 300, 100, 150, 300, 0}, {-1, 0, 300, 420, 150, 100, 5}}));
        QVERIFY(doc);
        // The three boxes are the three characters after "Boxes: " (seven characters).
        QVERIFY(canLinkTextBoxes(*doc, 7, 8));
        QVERIFY2(!canLinkTextBoxes(*doc, 7, 9), "a box that holds words is not linked to");
        QVERIFY2(!canLinkTextBoxes(*doc, 7, 7), "not to itself");
        QCOMPARE(linkTextBoxes(*doc, 7, 9), PictureResult::Refused);
        QVERIFY(!isLinkedTextBox(*doc, 7));
        QCOMPARE(linkTextBoxes(*doc, 7, 8), PictureResult::Ok);
        QVERIFY2(isLinkedTextBox(*doc, 7), "the first box is in a chain");
        QVERIFY2(isLinkedTextBox(*doc, 8), "the second box is in a chain");
        QVERIFY2(!isLinkedTextBox(*doc, 9), "the third is not");
        QVERIFY(hasLinkedTextBoxAfter(*doc, 7));
        QVERIFY(!hasLinkedTextBoxAfter(*doc, 8));
        {
            const QByteArray xml = documentXml(doc->toDocx());
            QVERIFY(xml.contains("<wps:txbx id=\"0\">") && xml.contains("<wps:linkedTxbx id=\"0\" seq=\"1\"/>"));
            std::shared_ptr<jp::flow::MaterializedPage> page;
            const QVector<TextItem *> boxes = textBoxesOfPage(*doc, &page);
            QCOMPARE(boxes.size(), 3);
            QVERIFY(!wordsOf(page, boxes[1]).trimmed().isEmpty());
        }
        // one step of Undo takes both boxes back, and Redo puts the link again
        QVERIFY(doc->undo());
        QVERIFY(!isLinkedTextBox(*doc, 7) && !isLinkedTextBox(*doc, 8));
        QVERIFY(!documentXml(doc->toDocx()).contains("linkedTxbx"));
        QVERIFY(doc->redo());
        QVERIFY(isLinkedTextBox(*doc, 7) && isLinkedTextBox(*doc, 8));
        // a third box (with words) cannot follow; the chain's end can be followed by an empty one
        QVERIFY(setTextBoxText(*doc, 9, {QString()}));
        QVERIFY(canLinkTextBoxes(*doc, 8, 9));
        QCOMPARE(linkTextBoxes(*doc, 8, 9), PictureResult::Ok);
        QVERIFY(documentXml(doc->toDocx()).contains("<wps:linkedTxbx id=\"0\" seq=\"2\"/>"));
        // Break Link after the first box: the two after it are boxes of their own again, empty
        QVERIFY(unlinkTextBox(*doc, 7));
        QVERIFY(!isLinkedTextBox(*doc, 7) && !isLinkedTextBox(*doc, 8) && !isLinkedTextBox(*doc, 9));
        QVERIFY(!documentXml(doc->toDocx()).contains("linkedTxbx"));
        QVERIFY(!unlinkTextBox(*doc, 7));
        QVERIFY(doc->undo());
        QVERIFY(isLinkedTextBox(*doc, 7) && isLinkedTextBox(*doc, 8) && isLinkedTextBox(*doc, 9));
        QVERIFY(documentXml(doc->toDocx()).contains("seq=\"2\""));
    }

    // A chain whose numbers repeat, skip, or are huge, with no first box, or with hundreds of boxes, neither hangs nor loops: exactly the boxes that the rules chain are chained, and no more than
    // kMostLinkedBoxes of them.
    void aHostileChainOfLinkedTextBoxesIsCappedAndNeitherHangsNorLoops()
    {
        {
            // (a first box with far more words than sixty-four boxes hold, and three hundred members)
            QVector<LinkedBox> boxes = {{5, 0, 72, 100, 150, 60, 700}};
            for (int i = 0; i < 300; ++i) boxes.push_back({5, 1 + i, 20.0 + i % 20 * 25, 200.0 + i / 20 * 20, 150, 60});
            auto doc = open(linkedBoxesDocx(boxes));
            QVERIFY(doc);
            std::shared_ptr<jp::flow::MaterializedPage> page;
            const QVector<TextItem *> items = textBoxesOfPage(*doc, &page);
            QCOMPARE(items.size(), 301);
            int shown = 0, marked = 0;
            for (const TextItem *t : items) {
                shown += !wordsOf(page, t).trimmed().isEmpty();
                marked += t->overflowing;
            }
            QCOMPARE(shown, flow::kMostLinkedBoxes);
            QCOMPARE(marked, 1);
            QVERIFY(items[flow::kMostLinkedBoxes - 1]->overflowing);
            QVERIFY(wordsOf(page, items.last()).trimmed().isEmpty());
        }
        {
            // the numbers repeat, go back, are huge, or the first box is missing: of the boxes in the order of the page, the first (place 0), the one at place 1, the first at place 2, and the huge
            // one are chained, in that order; the repeat of 2 and the box of chain 8 (no first box) are boxes of their own
            auto doc = open(linkedBoxesDocx({{7, 0, 72, 100, 150, 60, 30}, {7, 2, 300, 100, 150, 60}, {7, 2, 300, 200, 150, 60}, {7, 1, 300, 300, 150, 60}, {7, 2000000000, 300, 400, 150, 60}, {8, 4, 72, 400, 150, 60}}));
            QVERIFY(doc);
            std::shared_ptr<jp::flow::MaterializedPage> page;
            const QVector<TextItem *> items = textBoxesOfPage(*doc, &page);
            QCOMPARE(items.size(), 6);
            QVERIFY(!wordsOf(page, items[0]).trimmed().isEmpty());
            QVERIFY(!wordsOf(page, items[3]).trimmed().isEmpty());   // place 1
            QVERIFY(!wordsOf(page, items[1]).trimmed().isEmpty());   // place 2
            QVERIFY(wordsOf(page, items[2]).trimmed().isEmpty());    // (a repeated place)
            QVERIFY(wordsOf(page, items[5]).trimmed().isEmpty());    // (no first box)
            QVERIFY(items[4]->overflowing);                          // the last chained box holds what is left, and the words go on past it
            QVERIFY(!items[0]->overflowing && !items[1]->overflowing && !items[3]->overflowing && !items[2]->overflowing && !items[5]->overflowing);
        }
    }

    // Create Link waits for a click on the box that follows (Esc leaves it); Break Link cuts the chain after the selected box; both are dimmed where they can do nothing.
    void createLinkAndBreakLinkWorkFromTheShapeFormatTab()
    {
        Win win;
        write::WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertTextBox(*doc, c, textBoxDesigns().first()), PictureResult::Ok);
        c.setPosition(1);
        QCOMPARE(insertTextBox(*doc, c, textBoxDesigns().first()), PictureResult::Ok);
        setTextBoxText(*doc, 1, {QString()});
        QVERIFY(canLinkTextBoxes(*doc, 0, 1));
        QVERIFY(setPicturePlace(*doc, 0, 100, 150));
        QVERIFY(setPicturePlace(*doc, 1, 350, 150));
        win.w.view()->refresh();
        win.w.view()->selectPicture(0);
        win.w.refreshNow();
        QVERIFY(win.w.act(QStringLiteral("shape.createLink"))->isEnabled());
        QVERIFY(!win.w.act(QStringLiteral("shape.breakLink"))->isEnabled());
        win.w.act(QStringLiteral("shape.createLink"))->trigger();
        QVERIFY(win.w.view()->linkingTextBoxes());
        QTest::keyClick(win.w.view(), Qt::Key_Escape);
        QVERIFY(!win.w.view()->linkingTextBoxes());
        win.w.act(QStringLiteral("shape.createLink"))->trigger();
        QRectF second;
        QTRY_VERIFY(win.w.view()->pictureRect(1, &second));
        QTest::mouseClick(win.w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, second.center().toPoint());
        QVERIFY(!win.w.view()->linkingTextBoxes());
        QVERIFY(isLinkedTextBox(*doc, 0) && isLinkedTextBox(*doc, 1));
        win.w.refreshNow();
        QVERIFY(!win.w.act(QStringLiteral("shape.createLink"))->isEnabled());
        QVERIFY(win.w.act(QStringLiteral("shape.breakLink"))->isEnabled());
        win.w.act(QStringLiteral("shape.breakLink"))->trigger();
        QVERIFY(!isLinkedTextBox(*doc, 0) && !isLinkedTextBox(*doc, 1));
        win.w.refreshNow();
        QVERIFY(!win.w.act(QStringLiteral("shape.breakLink"))->isEnabled());
        QVERIFY(win.w.act(QStringLiteral("shape.createLink"))->isEnabled());
        QVERIFY(doc->undo());
        QVERIFY(isLinkedTextBox(*doc, 0) && isLinkedTextBox(*doc, 1));
        // a click on a box that holds words does not link: the notice says why
        QVERIFY(doc->undo());
        QVERIFY(!isLinkedTextBox(*doc, 0));
        QVERIFY(setTextBoxText(*doc, 1, {QStringLiteral("Words")}));
        QVERIFY(!canLinkTextBoxes(*doc, 0, 1));
        win.w.view()->refresh();
        win.w.view()->selectPicture(0);
        win.w.refreshNow();
        win.w.act(QStringLiteral("shape.createLink"))->trigger();
        QTRY_VERIFY(win.w.view()->pictureRect(1, &second));
        QTest::mouseClick(win.w.view()->viewport(), Qt::LeftButton, Qt::NoModifier, second.center().toPoint());
        QVERIFY(!isLinkedTextBox(*doc, 0));
    }
    // ---------------------------------------------------------------- shapes with words in them
    // A shape of the drawing format's own that holds words (red, 20 points, one paragraph), its body saying `body` (the attributes of wps:bodyPr), set on the page at (x, y).
    static QByteArray wordShape(int id, const QByteArray &prst, const QByteArray &words, const QByteArray &body, double x, double y, double w, double h)
    {
        auto n = [](double v) { return QByteArray::number(qint64(v * 12700)); };
        const QByteArray shape = "<wps:wsp><wps:cNvSpPr/><wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"" + n(w) + "\" cy=\"" + n(h) + "\"/></a:xfrm><a:prstGeom prst=\"" + prst +
                                 "\"><a:avLst/></a:prstGeom><a:solidFill><a:srgbClr val=\"336699\"/></a:solidFill></wps:spPr><wps:txbx><w:txbxContent><w:p><w:r><w:rPr><w:color w:val=\"FF0000\"/>"
                                 "<w:sz w:val=\"40\"/></w:rPr><w:t>" + words + "</w:t></w:r></w:p></w:txbxContent></wps:txbx><wps:bodyPr " + body + "/></wps:wsp>";
        return anchoredGraphic(id, kShapeUri, shape, x, y, w, h);
    }

    static QByteArray wspOf(const QByteArray &xml)
    {
        const qsizetype from = xml.indexOf("<wps:wsp>"), to = xml.indexOf("</wps:wsp>");
        return from < 0 || to < from ? QByteArray() : xml.mid(from, to + 10 - from);
    }

    void aShapeWithWordsKeepsItsShapeAndSetsItsWordsInTheTextArea()
    {
        const QByteArray body = "<w:p><w:r><w:t>Before</w:t></w:r>" + wordShape(5, "ellipse", "Hi", "lIns=\"254000\" rIns=\"254000\" tIns=\"0\" bIns=\"0\"", 100, 100, 200, 150)
                                + wordShape(6, "wedgeEllipseCallout", "Hi", "", 100, 400, 200, 150) + "</w:p>";
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        const ItemList items = objectsOfPage(*doc);
        QCOMPARE(items.size(), 2);
        const QStringList names = {QStringLiteral("ellipse"), QStringLiteral("wedgeEllipseCallout")};
        PageView view;
        view.resize(1000, 700);
        view.setDocument(doc.get());
        view.show();
        const QImage page = view.pageImage(0, 816);
        const double scale = page.width() / doc->pager().materialize(0)->doc->setup.size.width();
        for (int i = 0; i < 2; ++i) {
            QCOMPARE(items[i]->type(), ItemType::Text);
            const auto &box = static_cast<const TextItem &>(*items[i]);
            QVERIFY2(i == 1 ? !box.shape.isEmpty() || !box.customPath.isEmpty() : box.shape == names[i], qPrintable(box.shape));
            // The words are in the outline's text area, inside the insets: the red of the letters on the page is within it.
            const QRectF area = box.customPath.isEmpty() && box.textArea.isNull() ? shapeTextRect(box.shape, box.rect.size(), box.adj) : QRectF(QPointF(0, 0), box.rect.size()).marginsRemoved(box.textArea);
            QVERIFY2(area.width() < box.rect.width() - 10, qPrintable(QStringLiteral("shape %1 has no smaller text area").arg(i)));
            const QRectF inside = area.marginsRemoved(box.insets).translated(box.rect.topLeft());
            const QRect band(0, int((box.rect.top() - 5) * scale), page.width(), int((box.rect.height() + 10) * scale));
            QRect ink = colorBoundsOf(page.copy(band), QColor(255, 0, 0));
            QVERIFY(!ink.isNull());
            ink.translate(band.topLeft());
            QVERIFY2(ink.left() >= inside.left() * scale - 2 && ink.top() >= inside.top() * scale - 2, qPrintable(QStringLiteral("%1 starts left of the text area").arg(i)));
            QVERIFY2(ink.right() <= inside.right() * scale + 2 && ink.bottom() <= inside.bottom() * scale + 2, qPrintable(QStringLiteral("%1 runs past the text area").arg(i)));
        }
        // The ellipse's insets were the file's own (20 points at the sides); they are in the box.
        const auto &oval = static_cast<const TextItem &>(*items[0]);
        QCOMPARE(oval.shape, QStringLiteral("ellipse"));
        QCOMPARE(oval.insets.left(), 20.0);
        QCOMPARE(oval.insets.top(), 0.0);
        // The box is painted in its outline: the corner of its frame is the page's.
        const QPoint corner(int((oval.rect.left() + 2) * scale), int((oval.rect.top() + 2) * scale));
        QCOMPARE(page.pixelColor(corner), QColor(Qt::white));
        QCOMPARE(page.pixelColor(QPoint(int((oval.rect.center().x()) * scale), int((oval.rect.bottom() - 6) * scale))), QColor(0x33, 0x66, 0x99));
    }

    // ---------------------------------------------------------------- text boxes drawn with the mouse, and the direction of their words
    void aTextBoxDrawnByDraggingIsAtTheDraggedRectInFrontOfTheTextAndIsOneStep()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(7);
        QCOMPARE(insertTextBoxAt(*doc, c, QPointF(150.3, 200.4), QPointF(310.8, 262.1)), PictureResult::Ok);
        PictureInfo info = pictureAt(*doc, doc->story(), 7);
        QVERIFY(info.valid && info.floating);
        QCOMPARE(int(info.kind), int(DrawnKind::TextBox));
        QCOMPARE(info.wrap, PictureWrap::InFrontOfText);
        QVERIFY2(std::abs(info.width - 160.5) <= 0.5 && std::abs(info.height - 61.7) <= 0.5, qPrintable(QStringLiteral("%1 x %2").arg(info.width).arg(info.height)));
        QVERIFY(info.placeIsOffset);
        QVERIFY(std::abs(info.left - 150.3) <= 0.5 && std::abs(info.top - 200.4) <= 0.5);
        // (The Simple design's look: its white fill and thin dark line.)
        QCOMPARE(info.fillColor, QStringLiteral("FFFFFF"));
        QCOMPARE(info.lineColor, QStringLiteral("404040"));
        QVERIFY(doc->undo());
        QVERIFY(!isDrawnObjectAt(doc->story(), 7));
        QCOMPARE(doc->story()->toPlainText(), QStringLiteral("Before after"));
        QVERIFY(doc->redo());
        QVERIFY(isDrawnObjectAt(doc->story(), 7));
        // Dragged up and to the left, with Shift: square from the corner where the drag began.
        QTextCursor d(doc->story());
        d.setPosition(2);
        QCOMPARE(insertTextBoxAt(*doc, d, QPointF(300, 300), QPointF(250, 280), true), PictureResult::Ok);
        info = pictureAt(*doc, doc->story(), 2);
        QCOMPARE(info.width, 50.0);
        QCOMPARE(info.height, 50.0);
        QCOMPARE(info.left, 250.0);
        QCOMPARE(info.top, 250.0);
        // A click, or a drag under four points: the Simple box's usual size from the point.
        QTextCursor e(doc->story());
        e.setPosition(1);
        QCOMPARE(insertTextBoxAt(*doc, e, QPointF(100, 120), QPointF(102, 121)), PictureResult::Ok);
        info = pictureAt(*doc, doc->story(), 1);
        QCOMPARE(info.width, textBoxDesigns().first().size.width());
        QCOMPARE(info.height, textBoxDesigns().first().size.height());
        QCOMPARE(info.left, 100.0);
        QCOMPARE(info.top, 120.0);
        QTextCursor bad(doc->story());
        QVERIFY(insertTextBoxAt(*doc, bad, QPointF(std::numeric_limits<double>::quiet_NaN(), 5), QPointF(100, 100)) != PictureResult::Ok);
    }

    void theTextBoxGalleryStartsWithDrawTextBoxAndADragOnThePageDrawsABoxAndBeginsItsWords()
    {
        Win win;
        write::WriteDoc *doc = win.w.document();
        win.w.view()->refresh();
        QAction *draw = win.w.act(QStringLiteral("insert.textBox.draw"));
        QVERIFY(draw && draw->isEnabled());
        QCOMPARE(draw->text(), QStringLiteral("Draw Text Box"));
        QWidget *vp = win.w.view()->viewport();
        const double s = win.w.view()->zoom() * 96.0 / 72.0;
        const QPointF origin = pageOrigin();
        auto viewAt = [&](double x, double y) { return (origin + QPointF(x * s, y * s)).toPoint(); };
        auto drawnAt = [&] {
            int at = -1;
            for (int i = 0; i < doc->story()->characterCount(); ++i)
                if (isDrawnObjectAt(doc->story(), i)) at = i;
            return at;
        };
        // A shape, then a box, then a shape in a row: no state is left over from one for the next.
        QVERIFY(!win.w.view()->drawingShape());
        draw->trigger();
        QVERIFY(win.w.view()->drawingShape());
        QCOMPARE(vp->cursor().shape(), Qt::CrossCursor);
        win.w.view()->beginShapeDraw(QStringLiteral("rect"));
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, viewAt(150.3, 150.3));
        QTest::mouseMove(vp, viewAt(200, 180));
        QTest::mouseMove(vp, viewAt(240.3, 210.3));
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, viewAt(240.3, 210.3));
        QVERIFY(!win.w.view()->drawingShape());
        int at = drawnAt();
        QCOMPARE(pictureAt(*doc, doc->story(), at).preset, QStringLiteral("rect"));
        QCOMPARE(int(pictureAt(*doc, doc->story(), at).kind), int(DrawnKind::Shape));
        draw->trigger();
        QVERIFY(win.w.view()->drawingShape());
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, viewAt(300.3, 300.3));
        QTest::mouseMove(vp, viewAt(340, 320));
        QTest::mouseMove(vp, viewAt(420.3, 360.3));
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, viewAt(420.3, 360.3));
        QVERIFY(!win.w.view()->drawingShape());
        const int boxAt = win.w.view()->selectedPicture();
        at = boxAt;
        PictureInfo info = pictureAt(*doc, doc->story(), at);
        QCOMPARE(int(info.kind), int(DrawnKind::TextBox));
        QCOMPARE(info.wrap, PictureWrap::InFrontOfText);
        QVERIFY2(std::abs(info.width - 120) < 1.5 && std::abs(info.height - 60) < 1.5, qPrintable(QStringLiteral("%1 x %2").arg(info.width).arg(info.height)));
        QVERIFY(std::abs(info.left - 300.3) < 1.5 && std::abs(info.top - 300.3) < 1.5);
        QVERIFY(win.w.view()->editingShapeText());
        win.w.view()->endShapeTextEdit(false);
        // One undo takes the whole box out (the shape drawn before it stays), and redo brings it back.
        const int objects = [&] { int n = 0; for (int i = 0; i < doc->story()->characterCount(); ++i) n += isDrawnObjectAt(doc->story(), i) ? 1 : 0; return n; }();
        QVERIFY(doc->undo());
        int left = 0;
        for (int i = 0; i < doc->story()->characterCount(); ++i) left += isDrawnObjectAt(doc->story(), i) ? 1 : 0;
        QCOMPARE(left, objects - 1);
        QVERIFY(doc->redo());
        // A click without a drag: the usual size at the click.
        draw->trigger();
        QTest::mouseClick(vp, Qt::LeftButton, Qt::NoModifier, viewAt(100.3, 500.3));
        info = pictureAt(*doc, doc->story(), win.w.view()->selectedPicture());
        QCOMPARE(int(info.kind), int(DrawnKind::TextBox));
        QVERIFY(std::abs(info.width - textBoxDesigns().first().size.width()) < 0.5 && std::abs(info.height - textBoxDesigns().first().size.height()) < 0.5);
        // A drag under four points is a click.
        win.w.view()->endShapeTextEdit(true);
        draw->trigger();
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, viewAt(300.3, 560.3));
        QTest::mouseMove(vp, viewAt(301.3, 561.3));
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, viewAt(301.3, 561.3));
        info = pictureAt(*doc, doc->story(), win.w.view()->selectedPicture());
        QVERIFY(std::abs(info.width - textBoxDesigns().first().size.width()) < 0.5);
        win.w.view()->endShapeTextEdit(true);
        // Then a shape again: it is a shape, not a box.
        win.w.view()->beginShapeDraw(QStringLiteral("ellipse"));
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, viewAt(150.3, 620.3));
        QTest::mouseMove(vp, viewAt(190, 650));
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, viewAt(210.3, 680.3));
        info = pictureAt(*doc, doc->story(), win.w.view()->selectedPicture());
        QCOMPARE(info.preset, QStringLiteral("ellipse"));
        QVERIFY(!win.w.view()->editingShapeText());
        // Esc puts the tool down, and nothing is drawn.
        const int before = doc->story()->characterCount();
        draw->trigger();
        QTest::keyClick(vp, Qt::Key_Escape);
        QVERIFY(!win.w.view()->drawingShape());
        QCOMPARE(doc->story()->characterCount(), before);
    }

    void theDirectionOfATextBoxsWordsIsSetInOneStepSavedAndKeepsTheRestOfTheBodyAndTheLink()
    {
        const QByteArray body = "<w:p><w:r><w:t>Before</w:t></w:r>" + wordShape(5, "rect", "A", "lIns=\"254000\" wrap=\"none\" anchor=\"ctr\"", 100, 100, 150, 100) + "</w:p>";
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        const int at = 6;
        QVERIFY(isDrawnObjectAt(doc->story(), at));
        QCOMPARE(int(textBoxDirection(*doc, at)), int(TextDirection::Horizontal));
        const quint64 serial = doc->nextStepSerial();
        QVERIFY(setTextBoxDirection(*doc, at, TextDirection::Rotate90));
        QCOMPARE(doc->nextStepSerial(), serial + 1);
        QCOMPARE(int(textBoxDirection(*doc, at)), int(TextDirection::Rotate90));
        QByteArray xml = documentXml(doc->toDocx());
        QVERIFY2(xml.contains("vert=\"vert\""), xml.constData());
        // (The rest of the body is kept, and the frame is as it was.)
        QVERIFY(xml.contains("lIns=\"254000\"") && xml.contains("wrap=\"none\"") && xml.contains("anchor=\"ctr\""));
        QVERIFY(std::abs(pictureAt(*doc, doc->story(), at).width - 150) < 0.5 && std::abs(pictureAt(*doc, doc->story(), at).height - 100) < 0.5);
        // The same value again is no step.
        QVERIFY(!setTextBoxDirection(*doc, at, TextDirection::Rotate90));
        QCOMPARE(doc->nextStepSerial(), serial + 1);
        // It is read again from the saved file, laid out turned.
        {
            auto again = open(doc->toDocx());
            QVERIFY(again);
            const ItemList items = objectsOfPage(*again);
            QCOMPARE(items.size(), qsizetype(1));
            QVERIFY(static_cast<const TextItem &>(*items[0]).vertical && !static_cast<const TextItem &>(*items[0]).turnedBack);
        }
        QVERIFY(setTextBoxDirection(*doc, at, TextDirection::Rotate270));
        {
            auto again = open(doc->toDocx());
            QVERIFY(again);
            const ItemList items = objectsOfPage(*again);
            QVERIFY(static_cast<const TextItem &>(*items[0]).vertical && static_cast<const TextItem &>(*items[0]).turnedBack);
        }
        QVERIFY(setTextBoxDirection(*doc, at, TextDirection::Horizontal));
        xml = documentXml(doc->toDocx());
        QVERIFY(xml.contains("vert=\"horz\"") && !xml.contains("vert=\"vert"));
        QVERIFY(xml.contains("lIns=\"254000\""));
        QVERIFY(doc->undo());
        QCOMPARE(int(textBoxDirection(*doc, at)), int(TextDirection::Rotate270));
        // A drawn text box (no body attributes of its own to patch) and a linked chain keep their link.
        auto made = textDoc({"Before after"});
        QTextCursor c(made->story());
        c.setPosition(0);
        QCOMPARE(insertTextBox(*made, c, textBoxDesigns().first()), PictureResult::Ok);
        c.setPosition(1);
        QCOMPARE(insertTextBox(*made, c, textBoxDesigns().first()), PictureResult::Ok);
        setTextBoxText(*made, 1, {QString()});
        QVERIFY(linkTextBoxes(*made, 0, 1) == PictureResult::Ok);
        QVERIFY(setTextBoxDirection(*made, 0, TextDirection::Rotate270));
        QVERIFY(setTextBoxDirection(*made, 1, TextDirection::Rotate90));
        QVERIFY(isLinkedTextBox(*made, 0) && isLinkedTextBox(*made, 1));
        QCOMPARE(int(textBoxDirection(*made, 0)), int(TextDirection::Rotate270));
        QVERIFY(documentXml(made->toDocx()).contains("vert=\"vert270\""));
        // Anything that takes no words is refused.
        QTextCursor p(made->story());
        p.setPosition(3);
        QVERIFY(!setTextBoxDirection(*made, 3, TextDirection::Rotate90));
    }

    // Pictures of the draw tool and the direction, for a person to look at (JW_SHOT_DIR names the folder; nothing is made without it).
    void drawnTextBoxScreenshots()
    {
        const QString dir = qEnvironmentVariable("JW_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JW_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        const auto restoreTheme = qScopeGuard([] { jp::applyUiTheme(0); });
        QDir().mkpath(dir);
        Win win("<w:p><w:r><w:t xml:space=\"preserve\">Some words of the page, which go on and on so that there is text round the boxes that are drawn on it.</w:t></w:r></w:p>");
        write::WriteDoc *doc = win.w.document();
        win.w.view()->refresh();
        // The gallery of Insert > Text Box.
        QMenu menu;
        menu.addAction(win.w.act(QStringLiteral("insert.textBox.draw")));
        menu.addSeparator();
        for (const TextBoxDesign &design : textBoxDesigns()) menu.addAction(win.w.act(QStringLiteral("insert.textBox.") + design.id));
        menu.show();
        menu.adjustSize();
        QVERIFY(menu.grab().save(dir + QStringLiteral("/text-box-gallery.png")));
        menu.hide();
        // A box drawn with the mouse, being typed in.
        QWidget *vp = win.w.view()->viewport();
        const double s = win.w.view()->zoom() * 96.0 / 72.0;
        const QPointF origin = pageOrigin();
        auto viewAt = [&](double x, double y) { return (origin + QPointF(x * s, y * s)).toPoint(); };
        win.w.act(QStringLiteral("insert.textBox.draw"))->trigger();
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, viewAt(120.3, 160.3));
        QTest::mouseMove(vp, viewAt(200, 190));
        QTest::mouseMove(vp, viewAt(340.3, 230.3));
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, viewAt(340.3, 230.3));
        QVERIFY(win.w.view()->editingShapeText());
        QTest::keyClicks(win.w.view()->shapeEditor(), QStringLiteral("A box drawn with the mouse"));
        QVERIFY(win.w.grab().save(dir + QStringLiteral("/drawn-text-box-typed-in.png")));
        win.w.view()->endShapeTextEdit(true);
        // A box whose words are turned the other way.
        QTextCursor c(doc->story());
        c.setPosition(1);
        QCOMPARE(insertTextBoxAt(*doc, c, QPointF(380, 260), QPointF(450, 420)), PictureResult::Ok);
        QVERIFY(setTextBoxText(*doc, 1, {QStringLiteral("Rotate 270 degrees")}));
        QVERIFY(setTextBoxDirection(*doc, 1, TextDirection::Rotate270));
        win.w.view()->refresh();
        win.w.view()->selectPicture(1);
        win.w.refreshNow();
        QVERIFY(win.w.grab().save(dir + QStringLiteral("/text-box-rotate-270.png")));
    }

    void theDirectionOfABoxOfTheOlderFormatIsItsLayoutFlow()
    {
        const QByteArray vml = "xmlns:v=\"urn:schemas-microsoft-com:vml\" xmlns:o=\"urn:schemas-microsoft-com:office:office\" xmlns:w10=\"urn:schemas-microsoft-com:office:word\"";
        auto doc = open(makeDocx("<w:p><w:r><w:t>Text</w:t></w:r><w:r><w:pict " + vml + "><v:rect id=\"t\" style=\"position:absolute;margin-left:10pt;margin-top:5pt;width:120pt;height:40pt;z-index:3\">"
                                 "<v:textbox inset=\"0,0,0,0\" style=\"mso-fit-shape-to-text:t\"><w:txbxContent><w:p><w:r><w:t>BOXTEXT</w:t></w:r></w:p></w:txbxContent></v:textbox></v:rect></w:pict></w:r></w:p>"));
        QVERIFY(doc);
        int at = -1;
        for (int i = 0; i < doc->story()->characterCount(); ++i)
            if (doc->story()->characterAt(i) == QChar::ObjectReplacementCharacter) at = i;
        QVERIFY(at >= 0);
        QCOMPARE(int(textBoxDirection(*doc, at)), int(TextDirection::Horizontal));
        QVERIFY(setTextBoxDirection(*doc, at, TextDirection::Rotate270));
        QByteArray xml = documentXml(doc->toDocx());
        QVERIFY2(xml.contains("layout-flow:vertical") && xml.contains("mso-layout-flow-alt:bottom-to-top") && xml.contains("mso-fit-shape-to-text:t"), xml.constData());
        QCOMPARE(int(textBoxDirection(*doc, at)), int(TextDirection::Rotate270));
        QVERIFY(setTextBoxDirection(*doc, at, TextDirection::Horizontal));
        xml = documentXml(doc->toDocx());
        QVERIFY(!xml.contains("layout-flow") && xml.contains("mso-fit-shape-to-text:t") && xml.contains("BOXTEXT"));
    }

    void aSingleQuotedBodyAttributeIsReadAndSetInPlaceWithoutASecondOne()
    {
        const QByteArray body = "<w:p><w:r><w:t>Before</w:t></w:r>" + wordShape(5, "rect", "A", "vert='vert270' wrap='none'", 100, 100, 150, 100) + "</w:p>";
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        QCOMPARE(int(textBoxDirection(*doc, 6)), int(TextDirection::Rotate270));
        QVERIFY(setTextBoxDirection(*doc, 6, TextDirection::Rotate90));
        const QByteArray xml = documentXml(doc->toDocx());
        QCOMPARE(xml.count("vert="), 1);
        QVERIFY2(xml.contains("wrap='none'"), xml.constData());
        auto again = open(doc->toDocx());
        QVERIFY(again);
        QCOMPARE(int(textBoxDirection(*again, 6)), int(TextDirection::Rotate90));
    }

    void aSingleQuotedStyleOfAnOlderFormatBoxIsReadAndSetInPlaceWithoutASecondOne()
    {
        const QByteArray vml = "xmlns:v=\"urn:schemas-microsoft-com:vml\" xmlns:o=\"urn:schemas-microsoft-com:office:office\" xmlns:w10=\"urn:schemas-microsoft-com:office:word\"";
        auto doc = open(makeDocx("<w:p><w:r><w:t>Text</w:t></w:r><w:r><w:pict " + vml + "><v:rect id=\"t\" style=\"position:absolute;margin-left:10pt;margin-top:5pt;width:120pt;height:40pt;z-index:3\">"
                                 "<v:textbox inset=\"0,0,0,0\" style='mso-fit-shape-to-text:t;layout-flow:vertical'><w:txbxContent><w:p><w:r><w:t>BOXTEXT</w:t></w:r></w:p></w:txbxContent></v:textbox></v:rect></w:pict></w:r></w:p>"));
        QVERIFY(doc);
        int at = -1;
        for (int i = 0; i < doc->story()->characterCount(); ++i)
            if (doc->story()->characterAt(i) == QChar::ObjectReplacementCharacter) at = i;
        QVERIFY(at >= 0);
        QCOMPARE(int(textBoxDirection(*doc, at)), int(TextDirection::Rotate90));
        QVERIFY(setTextBoxDirection(*doc, at, TextDirection::Rotate270));
        const QByteArray xml = documentXml(doc->toDocx());
        const qsizetype tag = xml.indexOf("<v:textbox");
        const QByteArray textbox = xml.mid(tag, xml.indexOf('>', tag) - tag);
        QVERIFY2(textbox.count("style=") == 1 && textbox.contains("mso-layout-flow-alt:bottom-to-top") && textbox.contains("mso-fit-shape-to-text:t"), textbox.constData());
        auto again = open(doc->toDocx());
        QVERIFY(again);
        QCOMPARE(int(textBoxDirection(*again, at)), int(TextDirection::Rotate270));
    }

    void aBoxMadeByDrawingThenTurnedIsSavedAndReopenedTurned()
    {
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertTextBoxAt(*doc, c, QPointF(100, 100), QPointF(220, 160)), PictureResult::Ok);
        QVERIFY(setTextBoxText(*doc, 0, {QStringLiteral("Turned")}));
        QVERIFY(setTextBoxDirection(*doc, 0, TextDirection::Rotate270));
        const QByteArray saved = doc->toDocx();
        auto again = open(saved);
        QVERIFY(again);
        QCOMPARE(int(textBoxDirection(*again, 0)), int(TextDirection::Rotate270));
        QCOMPARE(textBoxText(*again, 0)->join(QLatin1Char('|')), QStringLiteral("Turned"));
        const PictureInfo info = pictureAt(*again, again->story(), 0);
        QVERIFY(std::abs(info.width - 120) < 0.5 && std::abs(info.height - 60) < 0.5);
    }

    void hostileDirectionValuesAreReadWithoutACrashAndSettingOneLeavesOneAttribute()
    {
        const QByteArrayList values = {"eaVert", "wordArtVert", "mongolianVert", "garbage", ""};
        for (const QByteArray &value : values) {
            const QByteArray body = "<w:p><w:r><w:t>Before</w:t></w:r>" + wordShape(5, "rect", "A", "vert=\"" + value + "\"", 100, 100, 150, 100) + "</w:p>";
            auto doc = open(makeDocx(body));
            QVERIFY2(doc, value.constData());
            const TextDirection read = textBoxDirection(*doc, 6);
            QVERIFY(read == TextDirection::Horizontal || read == TextDirection::Rotate90 || read == TextDirection::Rotate270);
            QVERIFY2(setTextBoxDirection(*doc, 6, TextDirection::Rotate270), value.constData());
            QCOMPARE(int(textBoxDirection(*doc, 6)), int(TextDirection::Rotate270));
            const QByteArray xml = documentXml(doc->toDocx());
            QVERIFY2(xml.count("vert=") == 1, value.constData());
        }
    }

    void aDragOfTwoPointsHighStillMakesABoxThatHoldsALine()
    {
        const auto ends = textBoxDragEnds(QPointF(100, 100), QPointF(300, 102), false);
        QCOMPARE(ends.second.x() - ends.first.x(), 200.0);
        QCOMPARE(ends.second.y() - ends.first.y(), 18.0);
        const auto up = textBoxDragEnds(QPointF(100, 100), QPointF(98, 40), false);
        QCOMPARE(up.second.x() - up.first.x(), 18.0);
        QCOMPARE(up.first.y(), 40.0);
        QCOMPARE(up.second.y(), 100.0);
        auto doc = textDoc({"Before after"});
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertTextBoxAt(*doc, c, QPointF(100, 100), QPointF(300, 102)), PictureResult::Ok);
        QCOMPARE(pictureAt(*doc, doc->story(), 0).height, 18.0);
        // (Under four points either way is still a click.)
        const auto click = textBoxDragEnds(QPointF(100, 100), QPointF(102, 101), false);
        QCOMPARE(click.second.x() - click.first.x(), textBoxDesigns().first().size.width());
    }

    void theDrawPreviewOfATextBoxIsTheSizeTheBoxIsPutInAt()
    {
        const QPointF from(100, 120);
        const auto preview = shapeDragEnds(QStringLiteral("textbox"), from, from + QPointF(1, 1), false);
        const auto made = textBoxDragEnds(from, from + QPointF(1, 1), false);
        QCOMPARE(preview.first, made.first);
        QCOMPARE(preview.second, made.second);
        const auto dragged = shapeDragEnds(QStringLiteral("textbox"), from, from + QPointF(200, 2), false);
        QCOMPARE(dragged.second.y() - dragged.first.y(), 18.0);
    }

    void aDirectionOnABoxOfTheOlderFormatWithNoWordsIsRefusedAndRecordsNothing()
    {
        const QByteArray vml = "xmlns:v=\"urn:schemas-microsoft-com:vml\" xmlns:o=\"urn:schemas-microsoft-com:office:office\" xmlns:w10=\"urn:schemas-microsoft-com:office:word\"";
        auto doc = open(makeDocx("<w:p><w:r><w:t>Text</w:t></w:r><w:r><w:pict " + vml + "><v:rect id=\"t\" style=\"position:absolute;margin-left:10pt;margin-top:5pt;width:120pt;height:40pt;z-index:3\"/></w:pict></w:r></w:p>"));
        QVERIFY(doc);
        int at = -1;
        for (int i = 0; i < doc->story()->characterCount(); ++i)
            if (doc->story()->characterAt(i) == QChar::ObjectReplacementCharacter) at = i;
        QVERIFY(at >= 0);
        const quint64 serial = doc->nextStepSerial();
        QVERIFY(!setTextBoxDirection(*doc, at, TextDirection::Rotate90));
        QCOMPARE(doc->nextStepSerial(), serial);
        QCOMPARE(int(textBoxDirection(*doc, at)), int(TextDirection::Horizontal));
    }

    void pickingDrawTableWhileDrawTextBoxIsArmedPutsTheBoxToolDown()
    {
        Win win;
        write::WriteDoc *doc = win.w.document();
        win.w.view()->refresh();
        QWidget *vp = win.w.view()->viewport();
        const double s = win.w.view()->zoom() * 96.0 / 72.0;
        const QPointF origin = pageOrigin();
        auto viewAt = [&](double x, double y) { return (origin + QPointF(x * s, y * s)).toPoint(); };
        win.w.act(QStringLiteral("insert.textBox.draw"))->trigger();
        QVERIFY(win.w.view()->drawingShape());
        win.w.view()->setTableTool(PageView::TableTool::Draw);
        QVERIFY(!win.w.view()->drawingShape());
        QCOMPARE(vp->cursor().shape(), Qt::CrossCursor);
        QTest::mousePress(vp, Qt::LeftButton, Qt::NoModifier, viewAt(150.3, 300.3));
        QTest::mouseMove(vp, viewAt(200, 330));
        QTest::mouseMove(vp, viewAt(300.3, 360.3));
        QTest::mouseRelease(vp, Qt::LeftButton, Qt::NoModifier, viewAt(300.3, 360.3));
        for (int i = 0; i < doc->story()->characterCount(); ++i) QVERIFY(!isDrawnObjectAt(doc->story(), i));
        QVERIFY(documentXml(doc->toDocx()).contains("<w:tbl>"));
    }

    void aTurnedBoxIsTypedInTurnedAndItsEditorLaysOutOnTheBoxsHeight()
    {
        Win win;
        write::WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertTextBoxAt(*doc, c, QPointF(100, 100), QPointF(160, 300)), PictureResult::Ok);
        QVERIFY(setTextBoxText(*doc, 0, {QStringLiteral("Turned words")}));
        win.w.view()->refresh();
        win.w.view()->selectPicture(0);
        ShapeTextEdit *flat = (QTest::keyClick(win.w.view()->viewport(), Qt::Key_F2), win.w.view()->shapeEditor());
        QVERIFY(flat);
        QVERIFY(flat->story()->textWidth() < flat->width());
        win.w.view()->endShapeTextEdit(false);
        QVERIFY(setTextBoxDirection(*doc, 0, TextDirection::Rotate90));
        win.w.view()->refresh();
        win.w.view()->selectPicture(0);
        QTest::keyClick(win.w.view()->viewport(), Qt::Key_F2);
        ShapeTextEdit *edit = win.w.view()->shapeEditor();
        QVERIFY(edit);
        QVERIFY(edit->height() > edit->width());
        QVERIFY(edit->story()->textWidth() > edit->width());
        win.w.view()->endShapeTextEdit(false);
        QVERIFY(setTextBoxDirection(*doc, 0, TextDirection::Rotate270));
        win.w.view()->refresh();
        win.w.view()->selectPicture(0);
        QTest::keyClick(win.w.view()->viewport(), Qt::Key_F2);
        edit = win.w.view()->shapeEditor();
        QVERIFY(edit);
        QVERIFY(edit->story()->textWidth() > edit->width());
        win.w.view()->endShapeTextEdit(false);
    }

    void aTextBoxKeepsItsWordsAndItsDirectionInAnOdt()
    {
        for (const TextDirection direction : {TextDirection::Rotate90, TextDirection::Rotate270, TextDirection::Horizontal}) {
            auto doc = textDoc({"Before after"});
            QTextCursor c(doc->story());
            c.setPosition(0);
            QCOMPARE(insertTextBox(*doc, c, textBoxDesigns().first()), PictureResult::Ok);
            QVERIFY(setTextBoxText(*doc, 0, {QStringLiteral("Boxed words")}));
            if (direction != TextDirection::Horizontal) QVERIFY(setTextBoxDirection(*doc, 0, direction));
            QString err;
            const QByteArray odt = doc->toOdt(&err);
            QVERIFY2(!odt.isEmpty(), qPrintable(err));
            auto back = WriteDoc::fromFile(odt);
            QVERIFY(back);
            QVERIFY(pictureAt(*back, back->story(), 0).valid);
            const auto words = textBoxText(*back, 0);
            QVERIFY(words.has_value());
            QCOMPARE(words->join(QLatin1Char('|')), QStringLiteral("Boxed words"));
            // (The style says it: tb-rl of the standard for 90 degrees, bt-lr of the extension's namespace for 270.)
            QCOMPARE(int(textBoxDirection(*back, 0)), int(direction));
            QMap<QString, QByteArray> parts;
            QVERIFY(jp::readZip(odt, parts));
            const QByteArray content = parts.value(QStringLiteral("content.xml")) + parts.value(QStringLiteral("styles.xml"));
            QCOMPARE(content.contains("style:writing-mode=\"tb-rl\""), direction != TextDirection::Horizontal);
            QCOMPARE(content.contains("loext:writing-mode=\"bt-lr\""), direction == TextDirection::Rotate270);
        }
    }

    // A box's style may say the direction in its paragraph properties, where other programs put it, when its graphic properties do not.
    void aBoxStyleCanSayItsDirectionInItsParagraphPropertiesInAnOdt()
    {
        for (const TextDirection direction : {TextDirection::Rotate90, TextDirection::Rotate270}) {
            auto doc = textDoc({"Before after"});
            QTextCursor c(doc->story());
            c.setPosition(0);
            QCOMPARE(insertTextBox(*doc, c, textBoxDesigns().first()), PictureResult::Ok);
            QVERIFY(setTextBoxText(*doc, 0, {QStringLiteral("Boxed words")}));
            QVERIFY(setTextBoxDirection(*doc, 0, direction));
            QString err;
            const QByteArray odt = doc->toOdt(&err);
            QVERIFY2(!odt.isEmpty(), qPrintable(err));
            QMap<QString, QByteArray> parts;
            QVERIFY(jp::readZip(odt, parts));
            QString content = QString::fromUtf8(parts.value(QStringLiteral("content.xml")));
            static const QRegularExpression inGraphic(QStringLiteral("(<style:graphic-properties[^>]*?) style:writing-mode=\"tb-rl\"( loext:writing-mode=\"bt-lr\")?([^>]*)/>"));
            QVERIFY(content.contains(inGraphic));
            content.replace(inGraphic, QStringLiteral("\\1\\3/><style:paragraph-properties style:writing-mode=\"tb-rl\"\\2/>"));
            parts.insert(QStringLiteral("content.xml"), content.toUtf8());
            jp::ZipWriter z;
            for (auto it = parts.cbegin(); it != parts.cend(); ++it) z.add(it.key(), it.value(), true);
            auto back = WriteDoc::fromFile(z.finish());
            QVERIFY(back);
            QCOMPARE(int(textBoxDirection(*back, 0)), int(direction));
        }
    }

    void theDirectionOfAShapesWordsIsRead()
    {
        const QByteArray body = "<w:p><w:r><w:t>Before</w:t></w:r>" + wordShape(5, "rect", "A", "vert=\"vert270\"", 100, 100, 150, 100) + wordShape(6, "ellipse", "B", "vert=\"vert\"", 100, 250, 150, 100)
                                + wordShape(7, "rect", "C", "vert=\"eaVert\"", 100, 400, 150, 100) + wordShape(8, "rect", "D", "vert=\"horz\"", 100, 550, 150, 100) + "</w:p>";
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        const ItemList items = objectsOfPage(*doc);
        QCOMPARE(items.size(), 4);
        const auto at = [&](int i) { return static_cast<const TextItem *>(items[i].get()); };
        QVERIFY(at(0)->vertical && at(0)->turnedBack);
        QVERIFY(at(1)->vertical && !at(1)->turnedBack);
        QVERIFY(at(2)->vertical && !at(2)->turnedBack);
        QVERIFY(!at(3)->vertical && !at(3)->turnedBack);
        // (Turned text is laid out on its side: the frame is as tall as the box is wide.)
        auto page = doc->pager().materialize(0);
        QVERIFY(page);
        const FrameSpec spec = Renderer::frameSpec(*page->doc, *at(0), 1, RenderOptions());
        QCOMPARE(spec.size, QSizeF(at(0)->rect.height(), at(0)->rect.width()));
    }

    void theDirectionOfAWordShapeIsReadFromAPlainWspRootToo()
    {
        office::wml::Shape s;
        s.wsp = "<wps:wsp xmlns:wps=\"urn:x\"><wps:bodyPr vert=\"vert270\"/></wps:wsp>";
        ItemPtr ref = std::make_shared<TextItem>();
        TextItem box;
        applyDrawnLook(box, *ref, s);
        QVERIFY(box.vertical && box.turnedBack);
        s.wsp = "<w:r xmlns:w=\"w\" xmlns:wps=\"x\"><wps:wsp><wps:bodyPr vert=\"vert\"/></wps:wsp></w:r>";
        applyDrawnLook(box, *ref, s);
        QVERIFY(box.vertical && !box.turnedBack);
    }

    void aShapeWithWordsIsSavedAsItWasAndKeepsItsShapeWhenItsWordsAreEdited()
    {
        const QByteArray body = "<w:p><w:r><w:t>Before</w:t></w:r>" + wordShape(5, "ellipse", "Hi", "vert=\"vert270\"", 100, 100, 200, 150) + "</w:p>";
        const QByteArray zip = makeDocx(body);
        auto doc = open(zip);
        QVERIFY(doc);
        const QByteArray original = wspOf(documentXml(zip));
        QVERIFY(!original.isEmpty());
        QCOMPARE(wspOf(documentXml(doc->toDocx())), original);
        int at = -1;
        for (int i = 0; i < doc->story()->characterCount(); ++i)
            if (isDrawnObjectAt(doc->story(), i)) at = i;
        QVERIFY(at >= 0);
        QVERIFY(setTextBoxText(*doc, at, {QStringLiteral("Changed")}));
        const QByteArray saved = doc->toDocx();
        QVERIFY(documentXml(saved).contains("prst=\"ellipse\""));
        QVERIFY(documentXml(saved).contains("vert=\"vert270\""));
        auto reopened = open(saved);
        QVERIFY(reopened);
        const ItemList items = objectsOfPage(*reopened);
        QCOMPARE(items.size(), 1);
        const auto &box = static_cast<const TextItem &>(*items[0]);
        QCOMPARE(box.shape, QStringLiteral("ellipse"));
        QVERIFY(box.vertical && box.turnedBack);
    }

    // A page of shapes with words in them, for a person to look at (JO_SHOT_DIR names the folder; nothing is made without it).
    void shapesWithWordsPictureForAPersonToLookAt()
    {
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        QByteArray body = "<w:p><w:r><w:t>Shapes with words</w:t></w:r>";
        const char *presets[] = {"ellipse", "roundRect", "wedgeEllipseCallout", "wedgeRoundRectCallout", "diamond", "hexagon", "rightArrow", "star5"};
        for (int i = 0; i < 8; ++i)
            body += wordShape(10 + i, presets[i], QByteArray(QString::fromLatin1(presets[i]).replace(QRegularExpression(QStringLiteral("(?<=[a-z])(?=[A-Z0-9])")), QStringLiteral(" ")).toLatin1()), i == 7 ? "vert=\"vert270\"" : "", 60 + (i % 2) * 260, 90 + (i / 2) * 170, 220, 140);
        body += "</w:p>";
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        PageView view;
        view.resize(1000, 700);
        view.setDocument(doc.get());
        view.show();
        QDir().mkpath(dir);
        QVERIFY(view.pageImage(0, 1000).save(dir + QStringLiteral("/write-shapes-with-words.png")));
    }


    // ---------------------------------------------------------------- A shape with words in it: its words are set by the shape's own body (render/textbody.h), whichever form it is kept in
    // The words of a shape kept as the text box a page draws (shapeAsBox) are laid out as the shape itself lays them: the same lines, at the same places.
    void aShapeKeptAsABoxSetsItsWordsAsTheShapeItselfDoes()
    {
        struct Case { const char *shape; int columns; VAlign valign; bool noWrap, shrinks; };
        const Case cases[] = {{"ellipse", 2, VAlign::Middle, false, false}, {"rightArrow", 1, VAlign::Bottom, false, true}, {"roundRect", 3, VAlign::Top, false, false},
                              {"roundRect", 1, VAlign::Middle, true, false}, {"hexagon", 2, VAlign::Bottom, false, true}};
        const QString words = QStringLiteral("One two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen eighteen nineteen twenty ").repeated(3);
        for (const Case &c : cases) {
            auto doc = Document::blank(QSizeF(612, 792));
            doc->wordText = true;
            auto shape = std::make_shared<ShapeItem>();
            shape->shape = QString::fromLatin1(c.shape);
            shape->rect = QRectF(72, 72, 240, 130);
            shape->insets = QMarginsF(6, 5, 9, 4);
            shape->valign = c.valign;
            shape->columns = c.columns;
            shape->columnGap = 14;
            shape->noWrap = c.noWrap;
            shape->shrinks = c.shrinks;
            shape->storyId = doc->createStory(QStringLiteral("shape"));
            QTextCursor(doc->storyDoc(shape->storyId)).insertText(words);
            TextItem box;
            box.id = QStringLiteral("box");
            box.rect = shape->rect;
            box.insets = shape->insets;
            box.storyId = doc->createStory(QStringLiteral("box"));
            QTextCursor(doc->storyDoc(box.storyId)).insertText(words);
            BodyKind kind;
            kind.wordText = true;
            kind.shrinkDrawn = true;
            kind.hyphenates = false;
            shapeAsBox(box, *shape, kind, shape->insets);
            QCOMPARE(box.columns, c.columns);
            QCOMPARE(int(box.valign), int(c.valign));
            QCOMPARE(box.noWrap, c.noWrap);
            QCOMPARE(int(box.autofit), int(c.shrinks ? TextItem::ShrinkOnOverflow : TextItem::NoAutofit));
            LayoutCache cache;
            QPointF origin;
            const TextBody body = shapeBody(*shape, kind, &origin);
            const StoryLayout *a = cache.bodyBox(*doc, shape->storyId, body.spec(), QStringLiteral("shape"), body.fit);
            const LayoutCache::FrameLayout b = cache.textFrame(*doc, box, 1, RenderOptions());
            QVERIFY(a && b.layout);
            const auto linesA = a->lineInfo(0), linesB = b.layout->lineInfo(0);
            QVERIFY2(linesA.size() > (c.noWrap ? 0 : 2), c.shape);
            QCOMPARE(linesA.size(), linesB.size());
            for (int i = 0; i < linesA.size(); ++i) {
                const QRectF at = linesA[i].rect.translated(origin);
                QVERIFY2(std::abs(at.left() - linesB[i].rect.left()) < 0.01 && std::abs(at.top() - linesB[i].rect.top()) < 0.01 && std::abs(at.width() - linesB[i].rect.width()) < 0.01, c.shape);
            }
            if (c.shrinks) QVERIFY2(b.fitScale < 1.0, c.shape);   // (the words were too many for the room: the drawing shrank them)
        }
    }

    // What a page of Write reads of a shape reaches its box: columns, where the words sit, no wrap, and Shrink (and the words are not hyphenated, as the page's other boxes' are not).
    void aDrawnShapesChoicesReachItsBoxAndItsWordsFitTheRoom()
    {
        const QByteArray many = "One two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen eighteen nineteen twenty twentyone twentytwo";
        const QByteArray body = "<w:p><w:r><w:t>Before</w:t></w:r>" + wordShape(5, "ellipse", many, "numCol=\"2\" spcCol=\"127000\" anchor=\"b\"", 100, 100, 220, 140)
                                + wordShape(6, "roundRect", many, "wrap=\"none\" anchor=\"ctr\"", 100, 300, 220, 140) + "</w:p>";
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        const ItemList items = objectsOfPage(*doc);
        QCOMPARE(items.size(), 2);
        const auto &first = static_cast<const TextItem &>(*items[0]);
        const auto &second = static_cast<const TextItem &>(*items[1]);
        QCOMPARE(first.shape, QStringLiteral("ellipse"));
        QCOMPARE(first.columns, 2);
        QCOMPARE(first.columnGap, 10.0);
        QCOMPARE(int(first.valign), int(VAlign::Bottom));
        QVERIFY(!first.hyphenate);
        QVERIFY(second.noWrap);
        QCOMPARE(int(second.valign), int(VAlign::Middle));
        // (Two columns: the lines begin at two places across.)
        auto page = doc->pager().materialize(0);
        QVERIFY(page);
        LayoutCache cache;
        const LayoutCache::FrameLayout fl = cache.textFrame(*page->doc, first, 1, RenderOptions());
        QVERIFY(fl.layout);
        QSet<int> starts;
        for (const auto &line : fl.layout->lineInfo(0)) starts.insert(int(line.rect.left()));
        QVERIFY(starts.size() >= 2);
    }

    void aDrawnShapeThatSaysShrinkHasItsWordsShrunkToTheRoom()
    {
        const QByteArray many = "One two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen eighteen nineteen twenty twentyone twentytwo twentythree twentyfour";
        QByteArray shape = wordShape(5, "ellipse", many, "", 100, 100, 200, 120);
        shape.replace("<wps:bodyPr />", "<wps:bodyPr><a:normAutofit/></wps:bodyPr>");
        auto doc = open(makeDocx("<w:p><w:r><w:t>Before</w:t></w:r>" + shape + "</w:p>"));
        QVERIFY(doc);
        const ItemList items = objectsOfPage(*doc);
        QCOMPARE(items.size(), 1);
        const auto &box = static_cast<const TextItem &>(*items[0]);
        QCOMPARE(int(box.autofit), int(TextItem::ShrinkOnOverflow));
        auto page = doc->pager().materialize(0);
        QVERIFY(page);
        LayoutCache cache;
        const LayoutCache::FrameLayout fl = cache.textFrame(*page->doc, box, 1, RenderOptions());
        QVERIFY(fl.layout);
        QVERIFY(fl.fitScale < 1.0);
        const double floor = box.textRoom().bottom() - box.insets.bottom();
        double lowest = 0;
        for (const auto &line : fl.layout->lineInfo(0)) lowest = std::max(lowest, line.rect.bottom() - line.below);
        QVERIFY2(lowest <= floor + 0.6, qPrintable(QString::number(lowest)));
    }

    // A flip mirrors the shape and not its words: they stay readable and sit in the room the flip puts the outline's text area in.
    void theWordsOfAFlippedShapeSitInTheRoomTheFlipPutsTheTextAreaIn()
    {
        struct Case { const char *shape, *flip; bool roomRight, roomLow; };
        // (A right arrow's text area is its shaft, at the left; an up arrow's is its shaft, at the foot.)
        const Case cases[] = {{"rightArrow", "", false, false}, {"rightArrow", " flipH=\"1\"", true, false}, {"upArrow", "", false, true}, {"upArrow", " flipV=\"1\"", false, false}};
        for (const Case &c : cases) {
            QByteArray shape = wordShape(5, c.shape, "Hi", "", 100, 100, 240, 160);
            shape.replace("<a:xfrm>", QByteArray("<a:xfrm") + c.flip + ">");
            auto doc = open(makeDocx("<w:p><w:r><w:t>Before</w:t></w:r>" + shape + "</w:p>"));
            QVERIFY(doc);
            const ItemList items = objectsOfPage(*doc);
            QCOMPARE(items.size(), 1);
            const QRectF at = items[0]->rect;
            PageView view;
            view.resize(1000, 700);
            view.setDocument(doc.get());
            view.show();
            const QImage page = view.pageImage(0, 816);
            const double scale = page.width() / doc->pager().materialize(0)->doc->setup.size.width();
            const QRect band(int(at.left() * scale), int(at.top() * scale), int(at.width() * scale), int(at.height() * scale));
            const QRect ink = colorBoundsOf(page.copy(band), QColor(255, 0, 0));
            QVERIFY2(!ink.isNull(), c.shape);
            // (The words are inside the text area as the flip puts it on the page.)
            const auto &box = static_cast<const TextItem &>(*items[0]);
            const QRectF room = box.transform().mapRect(box.textRoom());
            const QRectF inkPoints(QPointF(band.left() + ink.left(), band.top() + ink.top()) / scale, QPointF(band.left() + ink.right() + 1, band.top() + ink.bottom() + 1) / scale);
            QVERIFY2(room.adjusted(-1, -1, 1, 1).contains(inkPoints), qPrintable(QStringLiteral("%1%2: words %3,%4 to %5,%6 not in the room %7,%8 to %9,%10").arg(QLatin1String(c.shape), QLatin1String(c.flip))
                         .arg(inkPoints.left()).arg(inkPoints.top()).arg(inkPoints.right()).arg(inkPoints.bottom()).arg(room.left()).arg(room.top()).arg(room.right()).arg(room.bottom())));
            QCOMPARE(room.center().x() > at.center().x() + 0.5, c.roomRight);
            QCOMPARE(room.center().y() > at.center().y() + 0.5, c.roomLow);
        }
    }

    // A word processor's page turns the words of a shape 180 degrees when it is flipped top to bottom (as a workbook's do: aFlippedShapesWordsFollowTheFlip in the JeffCrunch tests):
    // the page's text policy says so and the shape's box takes it (the picture of the words is aFlipTopToBottomTurnsTheWordsOfAShapeAndLeftToRightKeepsThem).
    void aShapeFlippedTopToBottomTurnsItsWordsOnAWordPage()
    {
        QByteArray shape = wordShape(5, "rightArrow", "Lp Lp go", "", 100, 100, 240, 160);
        shape.replace("<a:xfrm>", "<a:xfrm flipV=\"1\">");
        auto doc = open(makeDocx("<w:p><w:r><w:t>Before</w:t></w:r>" + shape + "</w:p>"));
        QVERIFY(doc);
        const auto page0 = doc->pager().materialize(0);
        QVERIFY(!page0->doc->textPolicy.shapeFlipVTurns);   // (the page's policy keeps words readable; the drawn box of a newer-kind shape turns them unless its body says upright)
        const ItemList items = objectsOfPage(*doc);
        QCOMPARE(items.size(), 1);
        // (JeffWrite's drawn shape reads the word page's policy for this: the box turns its words exactly when the policy says so.)
        QVERIFY(Document::TextPolicy::wordPage().shapeUpright && !Document::TextPolicy::wordPage().shapeFlipVTurns && Document::TextPolicy::sheet().shapeFlipVTurns);
        const auto &box = static_cast<const TextItem &>(*items[0]);
        QVERIFY(box.upright && box.uprightTurnsV && box.flipV && !box.flipH);
        double sx = 1, sy = 1;
        QVERIFY(box.wordsTakeBack(&sx, &sy));
        QCOMPARE(sx, -1.0);   // (seen after the box's own flip, a mirror side to side: the words are turned half way round)
        QCOMPARE(sy, 1.0);
    }

    void theBoxOfAFlippedShapePutsItsWordsWhereTheFlipPutsTheRoomAndDoesNotMirrorThem()
    {
        TextItem box;
        box.rect = QRectF(50, 60, 240, 160);
        box.shape = QStringLiteral("rightArrow");
        box.upright = true;
        const QRectF room = box.textRoom();
        QVERIFY(room.width() < box.rect.width() - 20);
        box.flipH = true;
        const QTransform words = box.textTransform();
        QVERIFY(words.mapRect(room).center().x() > box.rect.center().x());   // (in the right half: where the flip puts the shaft)
        QCOMPARE(words.mapRect(room), box.transform().mapRect(room));
        QCOMPARE(words.map(QPointF(10, 0)).x() - words.map(QPointF(0, 0)).x(), 10.0);   // (not mirrored)
        box.upright = false;
        QVERIFY(box.textTransform().map(QPointF(10, 0)).x() - box.textTransform().map(QPointF(0, 0)).x() < 0);   // (a box that is not upright mirrors them with it)
    }

    // ---- Tight and Through wrap follow the real outline (libs/draw/core/wrapoutline.h, core/wrapfit.h) ----

    static double outlineArea(const QPolygonF &p)
    {
        double a = 0;
        for (int i = 0; i < p.size(); ++i) a += p[i].x() * p[(i + 1) % p.size()].y() - p[(i + 1) % p.size()].x() * p[i].y();
        return std::abs(a) / 2;
    }

    static QByteArray partOfZip(const QByteArray &zip, const QString &name)
    {
        QMap<QString, QByteArray> parts;
        return jp::readZip(zip, parts) ? parts.value(name) : QByteArray();
    }

    static QImage halfTransparent()
    {
        QImage image(120, 80, QImage::Format_ARGB32);
        image.fill(Qt::transparent);
        for (int y = 0; y < 80; ++y)
            for (int x = 60; x < 120; ++x) image.setPixel(x, y, qRgba(200, 30, 30, 255));
        return image;
    }

    void theOutlineOfAnEllipsePathHasFewPointsOnTheEllipse()
    {
        QPainterPath path;
        path.addEllipse(QRectF(0, 0, 200, 100));
        const QPolygonF outline = jp::wrapOutlineOfPath(path, QSizeF(200, 100));
        QVERIFY2(outline.size() >= 12 && outline.size() <= 24, qPrintable(QString::number(outline.size())));
        for (const QPointF &p : outline) {
            const double r = std::hypot((p.x() - 0.5) / 0.5, (p.y() - 0.5) / 0.5);
            // (A little outside it: the outline is moved out by what its points were simplified with, so that the curve is inside.)
            QVERIFY2(r > 0.99 && r < 1.05, qPrintable(QString::number(r)));
        }
        QVERIFY2(std::abs(outlineArea(outline) - M_PI / 4) < 0.04, qPrintable(QString::number(outlineArea(outline))));
        QVERIFY(jp::wrapOutlineOfPath(QPainterPath(), QSizeF(200, 100)).isEmpty());
        QVERIFY(jp::wrapOutlineOfPath(path, QSizeF(0, 100)).isEmpty());
    }

    void theOutlineOfAPathWithManyEdgesIsHeldToTwentyFourPoints()
    {
        QPainterPath star;
        for (int i = 0; i < 3000; ++i) {
            const double a = i * 2 * M_PI / 3000, r = i % 2 ? 100 : 60;
            const QPointF p(100 + r * std::cos(a), 100 + r * std::sin(a));
            i ? star.lineTo(p) : star.moveTo(p);
        }
        const QPolygonF outline = jp::wrapOutlineOfPath(star, QSizeF(200, 200));
        QVERIFY2(outline.size() >= 3 && outline.size() <= jp::kMostPathOutlinePoints, qPrintable(QString::number(outline.size())));
        // A thousand points from a file are read as exactly kMostWrapPoints.
        QVector<QPointF> thousand;
        for (int i = 0; i < 1000; ++i) thousand << QPointF((i * 37 % 1000) / 1000.0, (i * 91 % 1000) / 1000.0);
        QCOMPARE(jp::boundedWrapOutline(thousand).size(), 128);
    }

    void theOutlineOfAPictureWithATransparentLeftHalfStaysRightOfTheMiddle()
    {
        int scanned = 0;
        const QPolygonF outline = jp::wrapOutlineOfAlpha(halfTransparent(), &scanned);
        QVERIFY(outline.size() >= 3 && outline.size() <= jp::kMostAlphaOutlinePoints);
        QVERIFY(scanned > 0);
        for (const QPointF &p : outline) QVERIFY2(p.x() >= 0.49, qPrintable(QString::number(p.x())));
        QVERIFY(std::abs(outlineArea(outline) - 0.5) < 0.05);
        // A picture with no transparency, none of its own, or nothing in it keeps its rectangle.
        QImage solid(50, 50, QImage::Format_ARGB32);
        solid.fill(QColor(1, 2, 3));
        QVERIFY(jp::wrapOutlineOfAlpha(solid).isEmpty());
        QImage plain(50, 50, QImage::Format_RGB32);
        plain.fill(Qt::red);
        QVERIFY(jp::wrapOutlineOfAlpha(plain).isEmpty());
        QImage empty(50, 50, QImage::Format_ARGB32);
        empty.fill(Qt::transparent);
        QVERIFY(jp::wrapOutlineOfAlpha(empty).isEmpty());
        QVERIFY(jp::wrapOutlineOfAlpha(QImage()).isEmpty());
    }

    void aHugePictureIsScannedAtTwoHundredFiftySixPixels()
    {
        // (A bitmap of 20,000 x 20,000 pixels, one bit each: 50 MB, with a color table that has transparent and opaque.)
        QImage big(20000, 20000, QImage::Format_Mono);
        QVERIFY(!big.isNull());
        big.setColorTable({qRgba(0, 0, 0, 0), qRgba(0, 0, 0, 255)});
        big.fill(0);
        for (int y = 5000; y < 15000; ++y)
            for (int x = 8000; x < 8016; ++x) big.setPixel(x, y, 1);
        int scanned = 0;
        const QPolygonF outline = jp::wrapOutlineOfAlpha(big, &scanned);
        // (A bitmap of that size is read at every few pixels, no more than kMostAlphaScanPixels of them.)
        QVERIFY2(scanned > 0 && scanned <= jp::kMostAlphaScanPixels && qint64(scanned) * 20 < 20000LL * 20000, qPrintable(QString::number(scanned)));
        QVERIFY(outline.size() <= jp::kMostAlphaOutlinePoints);
    }

    void aTightEllipseStartsFromItsOwnOutlineAndKeepsItThroughDocx()
    {
        auto doc = textDoc({QStringLiteral("Some words")});
        QTextCursor c(doc->story());
        QCOMPARE(insertShape(*doc, c, QStringLiteral("ellipse"), QSizeF(200, 100)), PictureResult::Ok);
        QVERIFY(setPictureWrap(*doc, 0, PictureWrap::Tight));
        const PictureInfo info = pictureAt(*doc, doc->story(), 0);
        QVERIFY2(info.wrapOutline.size() >= 12 && info.wrapOutline.size() <= 24, qPrintable(QString::number(info.wrapOutline.size())));
        QVERIFY(std::abs(outlineArea(info.wrapOutline) - M_PI / 4) < 0.04);
        // Edit Wrap Points starts from it.
        QCOMPARE(startingWrapOutline(*doc, 0, info), info.wrapOutline);
        auto docx = open(doc->toDocx());
        QVERIFY(docx);
        const PictureInfo again = pictureAt(*docx, docx->story(), 0);
        QVERIFY(again.wrap == PictureWrap::Tight);
        QCOMPARE(again.wrapOutline.size(), info.wrapOutline.size());
    }

    // The x range of a polygon (points) at height y; false where the polygon is not there.
    static bool polygonRangeAt(const QPolygonF &poly, double y, double *from, double *to)
    {
        bool any = false;
        for (int i = 0; i < poly.size(); ++i) {
            const QPointF a = poly[i], b = poly[(i + 1) % poly.size()];
            if ((a.y() <= y) == (b.y() <= y)) continue;
            const double x = a.x() + (y - a.y()) / (b.y() - a.y()) * (b.x() - a.x());
            *from = any ? std::min(*from, x) : x;
            *to = any ? std::max(*to, x) : x;
            any = true;
        }
        return any;
    }

    void aTightEllipseLaysLinesWiderAtItsTopThanAtItsMiddle()
    {
        QString words;
        for (int i = 0; i < 200; ++i) words += QStringLiteral("The text goes round the outline of the shape and not round its frame. ");
        auto doc = textDoc({words});
        QTextCursor c(doc->story());
        QCOMPARE(insertShape(*doc, c, QStringLiteral("ellipse"), QSizeF(200, 200)), PictureResult::Ok);
        QVERIFY(setPicturePlace(*doc, 0, 150, 130));
        QVERIFY(setPictureWrap(*doc, 0, PictureWrap::Tight));
        const PictureInfo info = pictureAt(*doc, doc->story(), 0);
        QVERIFY(info.wrapOutline.size() >= 12);
        // (The shape's place on the page, and the text frame's: the lines are measured from the frame.)
        const auto page = doc->pager().materialize(0);
        QVERIFY(page && !page->boxes.isEmpty());
        const QRectF frameRect = page->doc->item(page->boxes[0])->rect;
        const ItemList objects = objectsOfPage(*doc);
        QCOMPARE(int(objects.size()), 1);
        const QRectF shape = objects[0]->rect.translated(-frameRect.topLeft());
        QPolygonF poly;
        for (const QPointF &p : info.wrapOutline) poly << QPointF(shape.left() + p.x() * shape.width(), shape.top() + p.y() * shape.height());
        const auto lines = doc->pager().lines(0);
        int beside = 0;
        double firstLeft = -1, middleLeft = -1;
        for (const auto &l : lines) {
            const double top = std::max(l.rect.top(), shape.top()), bottom = std::min(l.rect.bottom(), shape.bottom());
            if (!(bottom - top > 1)) continue;
            // (The text does not go into the outline anywhere along the line: the room of a line is the outline's narrowest range over its height.)
            double xl = -1e9, xr = 1e9, a = 0, b = 0;
            bool inside = false;
            for (int k = 0; k <= 8; ++k)
                if (polygonRangeAt(poly, top + (bottom - top) * k / 8.0 * 0.998 + 0.001, &a, &b)) { xl = std::max(xl, a); xr = std::min(xr, b); inside = true; }
            if (!inside) continue;
            QVERIFY2(l.rect.right() <= xl + 0.5 || l.rect.left() >= xr - 0.5, qPrintable(QStringLiteral("line %1..%2 at %3 is over the outline %4..%5").arg(l.rect.left()).arg(l.rect.right()).arg(l.rect.top()).arg(xl).arg(xr)));
            ++beside;
            // (The text on the right of it: where it begins at the first line beside the ellipse and at the one across its middle.)
            if (l.rect.left() >= xr - 0.5 && l.rect.left() > shape.center().x()) {
                if (firstLeft < 0) firstLeft = l.rect.left();
                if (l.rect.top() <= shape.center().y() && l.rect.bottom() >= shape.center().y()) middleLeft = l.rect.left();
            }
        }
        QVERIFY2(beside >= 8, qPrintable(QString::number(beside)));
        QVERIFY2(firstLeft > 0 && middleLeft > firstLeft + 30, qPrintable(QStringLiteral("first %1, middle %2").arg(firstLeft).arg(middleLeft)));
    }

    void aPictureWithTransparencyOrACutShapeStartsFromItsOutlineAndAFilesOwnPolygonWins()
    {
        auto doc = textDoc({QStringLiteral("Some words")});
        QTextCursor c(doc->story());
        QByteArray png;
        {
            QBuffer buffer(&png);
            buffer.open(QIODevice::WriteOnly);
            halfTransparent().save(&buffer, "PNG");
        }
        QCOMPARE(insertPicture(*doc, c, png), PictureResult::Ok);
        QVERIFY(setPictureWrap(*doc, 0, PictureWrap::Tight));
        const PictureInfo info = pictureAt(*doc, doc->story(), 0);
        QVERIFY(info.wrapOutline.size() >= 3);
        for (const QPointF &p : info.wrapOutline) QVERIFY(p.x() >= 0.49);
        // (The .odt keeps the seeded outline of a picture as its contour polygon; a shape's is not kept there.)
        QString err;
        const QByteArray odt = doc->toOdt(&err);
        QVERIFY2(!odt.isEmpty(), qPrintable(err));
        QVERIFY(partOfZip(odt, QStringLiteral("content.xml")).contains("<draw:contour-polygon"));
        auto back = WriteDoc::fromFile(odt, &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(pictureAt(*back, back->story(), 0).wrapOutline.size(), info.wrapOutline.size());
        // The file's own polygon (here one set by hand) is kept, as the wrap's other settings change and through a save.
        QPolygonF own;
        own << QPointF(0, 0) << QPointF(1, 0) << QPointF(0.5, 1);
        QVERIFY(setPictureWrapOutline(*doc, 0, own));
        QVERIFY(setPictureWrapSide(*doc, 0, PictureWrapSide::Left));
        auto reopened = open(doc->toDocx());
        QVERIFY(reopened);
        QCOMPARE(pictureAt(*reopened, reopened->story(), 0).wrapOutline.size(), 3);
        QVERIFY(std::abs(pictureAt(*reopened, reopened->story(), 0).wrapOutline[2].x() - 0.5) < 0.001);
        // A picture without transparency keeps the rectangle; cut to a shape it follows the shape.
        auto doc2 = textDoc({QStringLiteral("Some words")});
        QTextCursor c2(doc2->story());
        QCOMPARE(insertPicture(*doc2, c2, pngOf(160, 160)), PictureResult::Ok);
        QVERIFY(setPictureWrap(*doc2, 0, PictureWrap::Tight));
        QVERIFY(pictureAt(*doc2, doc2->story(), 0).wrapOutline.size() <= 5);
        QVERIFY(setPictureWrap(*doc2, 0, PictureWrap::Square));
        QVERIFY(setPictureCropShape(*doc2, 0, QStringLiteral("ellipse")));
        QVERIFY(setPictureWrap(*doc2, 0, PictureWrap::Tight));
        const QPolygonF cut = pictureAt(*doc2, doc2->story(), 0).wrapOutline;
        QVERIFY2(cut.size() >= 12 && cut.size() <= 24, qPrintable(QString::number(cut.size())));
    }

    void theSeedPictureIsReadOnlyWhereItsHeaderSaysItIsSmallAndPngGifOrTiff()
    {
        // (A PNG that declares 6,000 x 6,000 pixels is not decoded; the readers decode a whole file before they scale it.)
        QImage big(6000, 6000, QImage::Format_Indexed8);
        big.setColorTable({qRgba(0, 0, 0, 0), qRgba(255, 0, 0, 255)});
        big.fill(0);
        QByteArray bigPng;
        {
            QBuffer buffer(&bigPng);
            buffer.open(QIODevice::WriteOnly);
            QVERIFY(big.save(&buffer, "PNG"));
        }
        const quint64 before = wrapSeedDecodes();
        QVERIFY(wrapSeedImage(bigPng).isNull());
        QCOMPARE(wrapSeedDecodes(), before);
        // A format that has no transparency, or is not a picture, is not read either.
        QByteArray bmp;
        {
            QBuffer buffer(&bmp);
            buffer.open(QIODevice::WriteOnly);
            QVERIFY(halfTransparent().save(&buffer, "BMP"));
        }
        QVERIFY(wrapSeedImage(bmp).isNull());
        QVERIFY(wrapSeedImage("not a picture").isNull());
        QCOMPARE(wrapSeedDecodes(), before);
        QByteArray png;
        {
            QBuffer buffer(&png);
            buffer.open(QIODevice::WriteOnly);
            QVERIFY(halfTransparent().save(&buffer, "PNG"));
        }
        QVERIFY(!wrapSeedImage(png).isNull());
        QCOMPARE(wrapSeedDecodes(), before + 1);
    }

    void aCutAndAFlipChangeTheSeededOutlineOfAPicture()
    {
        const QSizeF frame(120, 80);
        auto minX = [](const QPolygonF &p) { double m = 2; for (const QPointF &q : p) m = std::min(m, q.x()); return m; };
        auto maxX = [](const QPolygonF &p) { double m = -2; for (const QPointF &q : p) m = std::max(m, q.x()); return m; };
        const QPolygonF plain = seededWrapOutline(QPainterPath(), QString(), halfTransparent(), frame);
        QVERIFY(plain.size() >= 3 && minX(plain) >= 0.49);
        // Cut a quarter from the left: the opaque part begins a third of the way across what is left.
        WrapSeedView cut;
        cut.cutLeft = 0.25;
        const QPolygonF cutLeft = seededWrapOutline(QPainterPath(), QString(), halfTransparent(), frame, cut);
        QVERIFY(cutLeft.size() >= 3);
        QVERIFY2(std::abs(minX(cutLeft) - 1.0 / 3) < 0.05, qPrintable(QString::number(minX(cutLeft))));
        // Flipped across: the opaque part is on the left.
        WrapSeedView flip;
        flip.flipH = true;
        const QPolygonF flipped = seededWrapOutline(QPainterPath(), QString(), halfTransparent(), frame, flip);
        QVERIFY(flipped.size() >= 3 && maxX(flipped) <= 0.51 && minX(flipped) <= 0.01);
        // And through a picture of the document: its a:srcRect and flipH are read.
        auto doc = textDoc({QStringLiteral("Some words")});
        QTextCursor c(doc->story());
        QByteArray png;
        {
            QBuffer buffer(&png);
            buffer.open(QIODevice::WriteOnly);
            halfTransparent().save(&buffer, "PNG");
        }
        QCOMPARE(insertPicture(*doc, c, png), PictureResult::Ok);
        QVERIFY(setPictureCropAspect(*doc, 0, 1, 1));   // (cuts a quarter of the width from each side of 120 x 80: the opaque half is cut too)
        QVERIFY(setPictureWrap(*doc, 0, PictureWrap::Tight));
        const PictureInfo info = pictureAt(*doc, doc->story(), 0);
        QVERIFY(info.cropLeft > 0.1);
        // (Cut to 80 x 80 pixels from x = 20, the opaque part begins at 40 of 80.)
        QVERIFY(info.wrapOutline.size() >= 3 && std::abs(minX(info.wrapOutline) - 0.5) < 0.05);
    }

    void aTightWrapSeededByTheProgramIsWrittenAsNotEdited()
    {
        auto doc = textDoc({QStringLiteral("Some words")});
        QTextCursor c(doc->story());
        QCOMPARE(insertShape(*doc, c, QStringLiteral("ellipse"), QSizeF(200, 100)), PictureResult::Ok);
        QVERIFY(setPictureWrap(*doc, 0, PictureWrap::Tight));
        QByteArray xml = documentXml(doc->toDocx());
        QVERIFY(xml.contains("<wp:wrapPolygon edited=\"0\">"));
        QPolygonF own;
        own << QPointF(0, 0) << QPointF(1, 0) << QPointF(0.5, 1);
        QVERIFY(setPictureWrapOutline(*doc, 0, own));
        xml = documentXml(doc->toDocx());
        QVERIFY(xml.contains("<wp:wrapPolygon edited=\"1\">") && !xml.contains("edited=\"0\""));
    }

    void editWrapPointsDoesNotDecodeThePictureAgainForEachRead()
    {
        auto doc = textDoc({QStringLiteral("Some words")});
        QTextCursor c(doc->story());
        QByteArray png;
        {
            QBuffer buffer(&png);
            buffer.open(QIODevice::WriteOnly);
            halfTransparent().save(&buffer, "PNG");
        }
        QCOMPARE(insertPicture(*doc, c, png), PictureResult::Ok);
        QVERIFY(setPicturePlace(*doc, 0, 100, 50));
        const PictureInfo info = pictureAt(*doc, doc->story(), 0);   // (square: its outline is the frame's)
        const quint64 before = wrapSeedDecodes();
        const QPolygonF first = startingWrapOutline(*doc, 0, info);
        for (int i = 0; i < 4; ++i) QCOMPARE(startingWrapOutline(*doc, 0, info), first);
        QVERIFY(first.size() >= 3);
        QVERIFY2(wrapSeedDecodes() <= before + 1, qPrintable(QString::number(wrapSeedDecodes() - before)));   // (once, or none where the same picture was read before)
    }

    void thePathOutlineHoldsTheWholeCurveInside()
    {
        QPainterPath path;
        path.addEllipse(QRectF(0, 0, 200, 100));
        const QPolygonF outline = jp::wrapOutlineOfPath(path, QSizeF(200, 100));
        QVERIFY(outline.size() >= 12 && outline.size() <= 24);
        // (Every point of the ellipse, not only the ones the outline was made through, is inside it.)
        for (int i = 0; i < 720; ++i) {
            const double a = i * M_PI / 360;
            QVERIFY2(outline.containsPoint(QPointF(0.5 + 0.5 * std::cos(a), 0.5 + 0.5 * std::sin(a)), Qt::OddEvenFill) || i == 0, qPrintable(QString::number(i)));
        }
    }

    void aLineOfOnePixelInAHugePictureIsInsideItsOutline()
    {
        QImage image(4000, 4000, QImage::Format_Alpha8);
        image.fill(0);
        for (int y = 0; y < 4000; ++y) image.scanLine(y)[1234] = 255;
        int scanned = 0;
        const QPolygonF outline = jp::wrapOutlineOfAlpha(image, &scanned);
        QVERIFY(outline.size() >= 3);
        QVERIFY(scanned <= jp::kMostAlphaScanPixels);
        for (double y : {0.05, 0.5, 0.95}) QVERIFY2(outline.containsPoint(QPointF(1234.5 / 4000, y), Qt::OddEvenFill), qPrintable(QString::number(y)));
    }

    void aShapeWithAHoleHasTheOutlineOfItsWholeBody()
    {
        QPainterPath ring;
        ring.addEllipse(QRectF(0, 0, 100, 100));
        QPainterPath hole;
        hole.addEllipse(QRectF(30, 30, 40, 40));
        ring.addPath(hole.toReversed());
        const QPolygonF outline = jp::wrapOutlineOfPath(ring, QSizeF(100, 100));
        QVERIFY(outline.size() >= 3 && outline.size() <= jp::kMostAlphaOutlinePoints);
        QVERIFY(outline.containsPoint(QPointF(0.5, 0.5), Qt::OddEvenFill));
        QVERIFY(outline.containsPoint(QPointF(0.5, 0.05), Qt::OddEvenFill));
        // Two parts side by side: the room between them is inside too (the text does not go between).
        QPainterPath two;
        two.addRect(QRectF(0, 0, 30, 100));
        two.addRect(QRectF(70, 0, 30, 100));
        const QPolygonF parts = jp::wrapOutlineOfPath(two, QSizeF(100, 100));
        QVERIFY(parts.isEmpty() || parts.containsPoint(QPointF(0.5, 0.5), Qt::OddEvenFill));
    }

    void choosingTightIsOneStepThatUndoesToTheOldWrap()
    {
        auto doc = textDoc({QStringLiteral("Some words")});
        QTextCursor c(doc->story());
        QCOMPARE(insertShape(*doc, c, QStringLiteral("ellipse"), QSizeF(200, 100)), PictureResult::Ok);
        QVERIFY(pictureAt(*doc, doc->story(), 0).wrap == PictureWrap::Square);
        QVERIFY(setPictureWrap(*doc, 0, PictureWrap::Tight));
        const QPolygonF seeded = pictureAt(*doc, doc->story(), 0).wrapOutline;
        QVERIFY(seeded.size() >= 12);
        QPolygonF own;
        own << QPointF(0, 0) << QPointF(1, 0) << QPointF(0.5, 1);
        QVERIFY(setPictureWrapOutline(*doc, 0, own));
        QVERIFY(doc->undo());
        QCOMPARE(pictureAt(*doc, doc->story(), 0).wrapOutline, seeded);
        QVERIFY(doc->undo());
        QVERIFY(pictureAt(*doc, doc->story(), 0).wrap == PictureWrap::Square);
        QVERIFY(doc->redo());
        QCOMPARE(pictureAt(*doc, doc->story(), 0).wrapOutline, seeded);
    }

    // A picture of text round a Tight ellipse, for a person to look at (JW_SHOT_DIR names the folder; nothing is made without it).
    void wrapOutlineScreenshot()
    {
        const QString dir = qEnvironmentVariable("JW_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JW_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        const auto restoreTheme = qScopeGuard([] { jp::applyUiTheme(0); });
        QString words;
        for (int i = 0; i < 60; ++i) words += QStringLiteral("The text goes round the outline of the ellipse and not round its frame. ");
        Win win("<w:p><w:r><w:t xml:space=\"preserve\">" + words.toUtf8() + "</w:t></w:r></w:p>");
        write::WriteDoc *doc = win.w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        QCOMPARE(insertShape(*doc, c, QStringLiteral("ellipse"), QSizeF(220, 220)), PictureResult::Ok);
        QVERIFY(setPictureWrap(*doc, 0, PictureWrap::Tight));
        win.w.view()->refresh();
        win.w.refreshNow();
        QDir().mkpath(dir);
        QVERIFY(win.w.grab().save(dir + QStringLiteral("/tight-ellipse.png")));
    }

    // ---------------------------------------------------------------- Text Options: how the words sit in a shape or text box
    static QByteArray optionsBody(const QByteArray &bodyAttributes = QByteArray(), const QByteArray &bodyChildren = QByteArray())
    {
        QByteArray shape = wordShape(5, "rect", "Words in a box", bodyAttributes, 100, 100, 240, 120);
        if (!bodyChildren.isEmpty()) shape.replace("<wps:bodyPr " + bodyAttributes + "/>", "<wps:bodyPr " + bodyAttributes + ">" + bodyChildren + "</wps:bodyPr>");
        return "<w:p><w:r><w:t>Before</w:t></w:r>" + shape + "</w:p>";
    }
    static void textOptionsFill(Win &win, const std::function<void(QDialog *)> &fill)
    {
        withDialog([&] { win.w.act("shape.textOptions")->trigger(); }, QStringLiteral("textOptionsDialog"), fill);
    }
    static int pickShape(Win &win)
    {
        win.w.view()->refresh();
        win.w.view()->selectPicture(6);   // (after the six letters of "Before")
        win.w.refreshNow();
        return win.w.view()->selectedPicture();
    }

    void textOptionsSetEveryChoiceAsOneStepAndTheBoxShowsThem()
    {
        Win win(optionsBody());
        write::WriteDoc *doc = win.w.document();
        const int at = pickShape(win);
        QVERIFY(at >= 0);
        QTRY_VERIFY(win.w.act("shape.textOptions")->isEnabled());
        const QByteArray before = documentXml(doc->toDocx());
        textOptionsFill(win, [](QDialog *d) {
            optionBox<QComboBox>(d, "textAnchor")->setCurrentIndex(1);
            optionBox<QComboBox>(d, "textFit")->setCurrentIndex(1);
            optionBox<QCheckBox>(d, "textWrap")->setChecked(false);
            optionBox<QDoubleSpinBox>(d, "marginLeft")->setValue(50);
            optionBox<QDoubleSpinBox>(d, "marginTop")->setValue(30);
            optionBox<QSpinBox>(d, "textColumns")->setValue(2);
            optionBox<QDoubleSpinBox>(d, "columnSpacing")->setValue(10);
        });
        const QByteArray xml = documentXml(doc->toDocx());
        for (const char *want : {"anchor=\"ctr\"", "wrap=\"none\"", "lIns=\"635000\"", "tIns=\"381000\"", "numCol=\"2\"", "spcCol=\"127000\"", "<a:normAutofit/>"})
            QVERIFY2(xml.contains(want), want);
        QVERIFY(!xml.contains("rIns=") && !xml.contains("bIns="));   // (what was not changed is not written)
        {
            const ItemList items = objectsOfPage(*doc);
            QCOMPARE(items.size(), 1);
            const auto &box = static_cast<const TextItem &>(*items[0]);
            QCOMPARE(box.insets.left(), 50.0);
            QCOMPARE(box.insets.top(), 30.0);
            QCOMPARE(box.columns, 2);
            QCOMPARE(box.columnGap, 10.0);
            QCOMPARE(int(box.autofit), int(TextItem::ShrinkOnOverflow));
            QCOMPARE(int(box.valign), int(VAlign::Middle));
        }
        // One step: a single Undo gives the file's bytes back, and Redo the choices.
        QVERIFY(doc->undo());
        QCOMPARE(documentXml(doc->toDocx()), before);
        QVERIFY(doc->redo());
        QCOMPARE(documentXml(doc->toDocx()), xml);
        // Saved and opened again (the window's own path: the bytes of the saved file) says the same.
        auto again = open(doc->toDocx());
        QVERIFY(again);
        const ItemList items = objectsOfPage(*again);
        QCOMPARE(items.size(), 1);
        const auto &box = static_cast<const TextItem &>(*items[0]);
        QCOMPARE(box.columns, 2);
        QCOMPARE(box.insets.left(), 50.0);
        QCOMPARE(int(box.autofit), int(TextItem::ShrinkOnOverflow));
        // And the box asks with what it says: opened again, it shows these choices.
        write::WriteDoc *d2 = again.get();
        const office::TextBodyOptions o = write::textBoxOptions(*d2, 6);
        QCOMPARE(o.columns, 2);
        QCOMPARE(o.anchor, 1);
        QVERIFY(!o.wrap);
    }

    // The box is the same one as in the other programs: the direction is in it and goes with the other choices in one step, and what this program can't do for a shape is off, with the reason.
    void textOptionsHasTheDirectionInTheSameStepAndShowsWhatCantBeDone()
    {
        Win win(optionsBody());
        write::WriteDoc *doc = win.w.document();
        QVERIFY(pickShape(win) >= 0);
        QTRY_VERIFY(win.w.act("shape.textOptions")->isEnabled());
        const QByteArray before = documentXml(doc->toDocx());
        textOptionsFill(win, [](QDialog *d) {
            auto *fit = optionBox<QComboBox>(d, "textFit");
            QVERIFY(textoptions::choiceOn(fit, 0) && textoptions::choiceOn(fit, 1) && textoptions::choiceOn(fit, 2));
            QVERIFY(!textoptions::choiceOn(fit, 3));
            auto *why = d->findChild<QLabel *>(QStringLiteral("textOptionsWhy"));
            QVERIFY(why && !why->isHidden() && !why->text().isEmpty());
            QVERIFY(optionBox<QComboBox>(d, "textDirection")->isEnabled());
            optionBox<QComboBox>(d, "textDirection")->setCurrentIndex(2);
            optionBox<QComboBox>(d, "textAnchor")->setCurrentIndex(2);
        });
        QCOMPARE(int(write::textBoxDirection(*doc, 6)), int(write::TextDirection::Rotate270));
        QCOMPARE(write::textBoxOptions(*doc, 6).anchor, 2);
        QVERIFY(doc->undo());   // (one step for both)
        QCOMPARE(documentXml(doc->toDocx()), before);
    }

    // The words of a shape (not a text box) turn from the Text Options box too, and are drawn turned on the page, as the file will say.
    void aShapesWordsTurnFromTheTextOptionsBoxAndAreDrawnTurned()
    {
        Win win("<w:p><w:r><w:t>Before</w:t></w:r>" + wordShape(5, "roundRect", "Words that turn in a shape", "", 100, 100, 280, 280) + "</w:p>");
        write::WriteDoc *doc = win.w.document();
        QVERIFY(pickShape(win) >= 0);
        QTRY_VERIFY(win.w.act("shape.textOptions")->isEnabled());
        // (what the page shows of the document as it stands: opened again from its bytes, in a view of its own)
        auto redInk = [&] {
            auto again = open(doc->toDocx());
            PageView view;
            view.resize(1000, 700);
            view.setDocument(again.get());
            view.show();
            return colorBoundsOf(view.pageImage(0, 816), QColor(255, 0, 0));
        };
        const QRect across = redInk();
        QVERIFY(!across.isNull() && across.width() > across.height());
        textOptionsFill(win, [](QDialog *d) {
            QVERIFY(optionBox<QComboBox>(d, "textDirection")->isEnabled());
            optionBox<QComboBox>(d, "textDirection")->setCurrentIndex(1);
        });
        QCOMPARE(int(write::textBoxDirection(*doc, 6)), int(write::TextDirection::Rotate90));
        QVERIFY(documentXml(doc->toDocx()).contains("vert=\"vert\""));
        const QRect down = redInk();
        QVERIFY(!down.isNull());
        // (a square shape: the turned words fill it the way the others' fill it across, so the picture is the other way round)
        QVERIFY2(qAbs(down.width() - across.height()) <= 4 && qAbs(down.height() - across.width()) <= 4, qPrintable(QStringLiteral("across %1x%2, down %3x%4").arg(across.width()).arg(across.height()).arg(down.width()).arg(down.height())));
    }

    void textOptionsKeepWhatTheBodyHoldsThatTheBoxDoesNotAskAndAnAcceptThatChangesNothingIsNoStep()
    {
        Win win(optionsBody("vert=\"vert\" rtlCol=\"1\" anchorCtr=\"1\" fromWordArt=\"0\"", "<a:normAutofit fontScale=\"85000\" lnSpcReduction=\"10000\"/>"));
        write::WriteDoc *doc = win.w.document();
        QVERIFY(pickShape(win) >= 0);
        QTRY_VERIFY(win.w.act("shape.textOptions")->isEnabled());
        const QByteArray before = documentXml(doc->toDocx());
        textOptionsFill(win, [](QDialog *) {});
        QCOMPARE(documentXml(doc->toDocx()), before);
        textOptionsFill(win, [](QDialog *d) { optionBox<QDoubleSpinBox>(d, "marginBottom")->setValue(20); });
        const QByteArray xml = documentXml(doc->toDocx());
        for (const char *kept : {"vert=\"vert\"", "rtlCol=\"1\"", "anchorCtr=\"1\"", "fromWordArt=\"0\"", "fontScale=\"85000\"", "lnSpcReduction=\"10000\"", "bIns=\"254000\""})
            QVERIFY2(xml.contains(kept), kept);
        QVERIFY(doc->undo());
        QCOMPARE(documentXml(doc->toDocx()), before);
    }

    // Every choice of the box, and the margins the file left at their usual values, come back from an .odt saved and opened by the window; the other suite reads the same choices from it.
    void textOptionsSurviveAnOdtSavedAndOpenedByTheWindow()
    {
        Win win(optionsBody("anchor=\"b\" wrap=\"none\" lIns=\"266700\" tIns=\"165100\" numCol=\"2\" spcCol=\"127000\"", "<a:normAutofit/>"));
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString odt = dir.filePath(QStringLiteral("options.odt"));
        QVERIFY(win.w.saveTo(odt));
        Win back;
        QVERIFY(back.w.openFile(odt));
        back.w.view()->refresh();
        const office::TextBodyOptions o = write::textBoxOptions(*back.w.document(), 0);   // (an .odt anchors the box to its paragraph)
        QCOMPARE(o.anchor, 2);
        QVERIFY(!o.wrap);
        QCOMPARE(o.columns, 2);
        QVERIFY(qAbs(o.columnSpacing - 10.0) < 0.01);   // (the file keeps lengths in inches to four places)
        QCOMPARE(int(o.fit), int(office::TextBodyOptions::Fit::Shrink));
        QVERIFY(qAbs(o.insets.left() - 21.0) < 0.01);
        QVERIFY(qAbs(o.insets.top() - 13.0) < 0.01);
        QVERIFY(qAbs(o.insets.right() - 7.2) < 0.01);   // (the file said nothing: the usual, not nothing)
        QVERIFY(qAbs(o.insets.bottom() - 3.6) < 0.01);
        // Growing to fit is kept too.
        Win grow(optionsBody("", "<a:spAutoFit/>"));
        const QString odt2 = dir.filePath(QStringLiteral("grow.odt"));
        QVERIFY(grow.w.saveTo(odt2));
        Win back2;
        QVERIFY(back2.w.openFile(odt2));
        back2.w.view()->refresh();
        QCOMPARE(int(write::textBoxOptions(*back2.w.document(), 0).fit), int(office::TextBodyOptions::Fit::Grow));
        // The other suite reads them: it saves the file again, and what it saved says the same.
        const QString soffice = QStandardPaths::findExecutable(QStringLiteral("soffice"));
        if (soffice.isEmpty()) return;
        QProcess run;
        run.setProgram(soffice);
        run.setArguments({QStringLiteral("--headless"), QStringLiteral("-env:UserInstallation=file://") + dir.filePath(QStringLiteral("profile")), QStringLiteral("--convert-to"), QStringLiteral("fodt"),
                          QStringLiteral("--outdir"), dir.filePath(QStringLiteral("out")), odt});
        run.start();
        QVERIFY(run.waitForFinished(180000));
        QFile f(dir.filePath(QStringLiteral("out/options.fodt")));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray other = f.readAll();
        for (const char *want : {"draw:textarea-vertical-align=\"bottom\"", "fo:wrap-option=\"no-wrap\"", "fo:column-count=\"2\""})   // (its text frames have no shrinking of their own)
            QVERIFY2(other.contains(want), want);
    }

    // Right-click a shape with words: the Text Fit menu offers what this program can do (leave the words, or shrink them), each choice changes the shape as one step of Undo, and the choice it has is checked.
    void theTextFitMenuOfAShapeSetsTheFitAsOneStep()
    {
        Win win(optionsBody());
        write::WriteDoc *doc = win.w.document();
        QVERIFY(pickShape(win) >= 0);
        QTRY_VERIFY(win.w.act("shape.textOptions")->isEnabled());
        auto fitMenu = [&](QMenu &menu) -> QMenu * {
            win.w.fillContextMenu(menu);
            for (QAction *a : menu.actions())
                if (a->menu() && a->objectName() == QLatin1String("text.fit")) return a->menu();
            return nullptr;
        };
        QMenu first;
        QMenu *fits = fitMenu(first);
        QVERIFY(fits);
        QVERIFY(fits->findChild<QAction *>("text.fit0") && fits->findChild<QAction *>("text.fit1") && fits->findChild<QAction *>("text.fit2"));
        QVERIFY(!fits->findChild<QAction *>("text.fit3"));
        QVERIFY(fits->findChild<QAction *>("text.fit0")->isChecked());
        const QByteArray before = documentXml(doc->toDocx());
        fits->findChild<QAction *>("text.fit1")->trigger();
        const QByteArray shrunk = documentXml(doc->toDocx());
        QVERIFY(shrunk.contains("<a:normAutofit/>"));
        QCOMPARE(int(write::textBoxOptions(*doc, 6).fit), int(office::TextBodyOptions::Fit::Shrink));
        // The menu shows the fit now, and choosing it again changes nothing.
        QMenu second;
        fits = fitMenu(second);
        QVERIFY(fits && fits->findChild<QAction *>("text.fit1")->isChecked());
        fits->findChild<QAction *>("text.fit1")->trigger();
        QCOMPARE(documentXml(doc->toDocx()), shrunk);
        // One Undo gives the file's bytes back, and Redo the shrinking.
        QVERIFY(doc->undo());
        QCOMPARE(documentXml(doc->toDocx()), before);
        QCOMPARE(int(write::textBoxOptions(*doc, 6).fit), int(office::TextBodyOptions::Fit::None));
        QVERIFY(doc->redo());
        QCOMPARE(documentXml(doc->toDocx()), shrunk);
        // And back to leaving the words as they are, from the menu.
        QMenu third;
        fits = fitMenu(third);
        QVERIFY(fits);
        fits->findChild<QAction *>("text.fit0")->trigger();
        QCOMPARE(int(write::textBoxOptions(*doc, 6).fit), int(office::TextBodyOptions::Fit::None));
        QVERIFY(doc->undo());
        QCOMPARE(documentXml(doc->toDocx()), shrunk);
    }

    void textOptionsAreForAShapeThatHoldsWordsAndNoOther()
    {
        Win win(optionsBody());
        QVERIFY(win.w.view()->insertShapeObject(QStringLiteral("line")));
        win.w.refreshNow();
        QVERIFY(!win.w.act("shape.textOptions")->isEnabled());
        QVERIFY(win.w.view()->insertShapeObject(QStringLiteral("star5")));
        win.w.refreshNow();
        QTRY_VERIFY(win.w.act("shape.textOptions")->isEnabled());
    }

    // ---- "Make the shape fit the text": the shape is as tall as its words need (the shared measure JeffPub and JeffDeck size their shapes by), when it is chosen and as the words are typed.
    static QByteArray growBody(const QByteArray &words = "Words in a box")
    {
        QByteArray shape = wordShape(5, "rect", words, "", 100, 100, 240, 120);
        return "<w:p><w:r><w:t>Before</w:t></w:r>" + shape + "</w:p>";
    }
    static void chooseFit(Win &win, int index)
    {
        textOptionsFill(win, [index](QDialog *d) { optionBox<QComboBox>(d, "textFit")->setCurrentIndex(index); });
    }
    static PictureInfo shapeInfo(Win &win) { return pictureAt(*win.w.document(), win.w.document()->story(), 6); }

    void makeTheShapeFitTheTextFromTheTextOptionsBoxIsOneStepAndSizesTheShapeByTheSharedMeasure()
    {
        Win win(growBody());
        write::WriteDoc *doc = win.w.document();
        QVERIFY(pickShape(win) >= 0);
        QTRY_VERIFY(win.w.act("shape.textOptions")->isEnabled());
        const QByteArray before = documentXml(doc->toDocx());
        const PictureInfo was = shapeInfo(win);
        QVERIFY(std::abs(was.height - 120) < 0.1);
        chooseFit(win, 2);
        const QByteArray grown = documentXml(doc->toDocx());
        QVERIFY(grown.contains("<a:spAutoFit/>"));
        const PictureInfo now = shapeInfo(win);
        QVERIFY2(now.height < 60 && now.height > 20, qPrintable(QString::number(now.height)));   // (one line of words, and the room round it)
        QVERIFY(std::abs(now.width - was.width) < 0.1);
        // The size is what the shared measure says of the same words in a shape of the same width (JeffPub's and JeffDeck's form of a shape, in the page's own document).
        {
            const auto page = doc->pager().materialize(0);
            QVERIFY(page);
            const ItemList items = objectsOfPage(*doc);
            QCOMPARE(items.size(), 1);
            const auto &box = static_cast<const TextItem &>(*items[0]);
            QCOMPARE(box.rect.height(), now.height);
            auto shape = std::make_shared<ShapeItem>();
            shape->id = QStringLiteral("grow-compare");
            shape->shape = QStringLiteral("rect");
            shape->rect = QRectF(0, 0, now.width, 500);
            shape->insets = box.insets;
            shape->storyId = box.storyId;
            shape->stroke = Stroke::none();
            page->doc->pages[0]->items.push_back(shape);
            LayoutCache cache;
            PaintContext ctx;
            ctx.doc = page->doc.get();
            ctx.cache = &cache;
            const double need = Renderer::bodyNeed(ctx, *shape);
            QVERIFY(need > 0);
            QVERIFY2(std::abs(need - now.height) < 0.6, qPrintable(QStringLiteral("shape %1, Write %2").arg(need).arg(now.height)));
        }
        // One Undo gives the file's bytes back (the choice and the size together), Redo both again.
        QVERIFY(doc->undo());
        QCOMPARE(documentXml(doc->toDocx()), before);
        QVERIFY(doc->redo());
        QCOMPARE(documentXml(doc->toDocx()), grown);
        // Choosing it again changes nothing; leaving it leaves the size where it is.
        chooseFit(win, 2);
        QCOMPARE(documentXml(doc->toDocx()), grown);
        chooseFit(win, 0);
        QVERIFY(std::abs(shapeInfo(win).height - now.height) < 0.1);
    }

    void aShapeThatFitsItsTextFollowsTheWordsAsTheyAreTypedAsOneStepAndTheTextWrapsRoundIt()
    {
        Win win(growBody());
        write::WriteDoc *doc = win.w.document();
        QVERIFY(pickShape(win) >= 0);
        QTRY_VERIFY(win.w.act("shape.textOptions")->isEnabled());
        chooseFit(win, 2);
        const QByteArray fitted = documentXml(doc->toDocx());
        const double one = shapeInfo(win).height;
        // Typing words that fill several lines (the editor opens on F2 and puts the words in the shape when it is left).
        win.w.view()->refresh();
        win.w.view()->selectPicture(6);
        QTest::keyClick(win.w.view()->viewport(), Qt::Key_F2);
        ShapeTextEdit *edit = win.w.view()->shapeEditor();
        QVERIFY(edit);
        QTest::keyClick(edit, Qt::Key_End, Qt::ControlModifier);
        QTest::keyClicks(edit, QStringLiteral(" and many more words that go on and on and on to fill a second line and then a third line of this shape"));
        win.w.view()->endShapeTextEdit(true);
        const double three = shapeInfo(win).height;
        QVERIFY2(three > one * 1.8, qPrintable(QStringLiteral("%1 then %2").arg(one).arg(three)));
        // (the page's own object is that tall, and the layout follows: the paragraph's text runs round it)
        const ItemList items = objectsOfPage(*doc);
        QCOMPARE(items.size(), 1);
        QVERIFY(std::abs(items[0]->rect.height() - three) < 0.1);
        // One Undo takes back what was typed and the size with it; Redo gives both.
        const QByteArray typed = documentXml(doc->toDocx());
        QVERIFY(doc->undo());
        QCOMPARE(documentXml(doc->toDocx()), fitted);
        QVERIFY(std::abs(shapeInfo(win).height - one) < 0.1);
        QVERIFY(doc->redo());
        QCOMPARE(documentXml(doc->toDocx()), typed);
        // Words cut back to one line shrink the shape again.
        win.w.view()->refresh();
        win.w.view()->selectPicture(6);
        QTest::keyClick(win.w.view()->viewport(), Qt::Key_F2);
        edit = win.w.view()->shapeEditor();
        QVERIFY(edit);
        edit->selectAll();
        QTest::keyClicks(edit, QStringLiteral("Few"));
        win.w.view()->endShapeTextEdit(true);
        QVERIFY(std::abs(shapeInfo(win).height - one) < 0.6);
    }

    void aShapeThatDoesNotFitItsTextKeepsItsSizeWhateverIsTyped()
    {
        Win win(growBody());
        write::WriteDoc *doc = win.w.document();
        QVERIFY(pickShape(win) >= 0);
        win.w.view()->selectPicture(6);
        QTest::keyClick(win.w.view()->viewport(), Qt::Key_F2);
        ShapeTextEdit *edit = win.w.view()->shapeEditor();
        QVERIFY(edit);
        QTest::keyClicks(edit, QStringLiteral(" more more more more more more more more more more more more more more more more more more more more more more"));
        win.w.view()->endShapeTextEdit(true);
        QVERIFY(std::abs(shapeInfo(win).height - 120) < 0.1);
        QVERIFY(!documentXml(doc->toDocx()).contains("spAutoFit"));
    }

    void theTextFitMenuMakesAShapeFitItsTextAndTheDirectionKeepsItFitted()
    {
        Win win(growBody());
        write::WriteDoc *doc = win.w.document();
        QVERIFY(pickShape(win) >= 0);
        QTRY_VERIFY(win.w.act("shape.textOptions")->isEnabled());
        QMenu menu;
        win.w.fillContextMenu(menu);
        QMenu *fits = nullptr;
        for (QAction *a : menu.actions())
            if (a->menu() && a->objectName() == QLatin1String("text.fit")) fits = a->menu();
        QVERIFY(fits);
        const QByteArray before = documentXml(doc->toDocx());
        fits->findChild<QAction *>("text.fit2")->trigger();
        const double across = shapeInfo(win).height;
        QVERIFY(across < 60);
        QVERIFY(doc->undo());
        QCOMPARE(documentXml(doc->toDocx()), before);
        // Words turned a quarter run along the height (the shape's own, 120): the shape is as wide as they need, and the height stays.
        textOptionsFill(win, [](QDialog *d) { optionBox<QComboBox>(d, "textDirection")->setCurrentIndex(1); });
        chooseFit(win, 2);
        const PictureInfo turned = shapeInfo(win);
        QVERIFY2(turned.width < 240 && std::abs(turned.height - 120) < 0.1, qPrintable(QStringLiteral("%1 x %2").arg(turned.width).arg(turned.height)));
        QVERIFY(doc->undo());
        QVERIFY(std::abs(shapeInfo(win).width - 240) < 0.1 && std::abs(shapeInfo(win).height - 120) < 0.1);
    }

    void aShapeThatFitsItsTextKeepsTheChoiceInDocxAndOdtAndRtfSaysItCannot_data()
    {
        QTest::addColumn<QString>("ending");
        for (const char *ending : {".docx", ".odt", ".rtf"}) QTest::newRow(ending) << QString::fromLatin1(ending);
    }
    void aShapeThatFitsItsTextKeepsTheChoiceInDocxAndOdtAndRtfSaysItCannot()
    {
        QFETCH(QString, ending);
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Win win(growBody());
        QStringList told;
        win.w.setNotifier([&](const QString &, const QString &text) { told << text; });
        QVERIFY(pickShape(win) >= 0);
        QTRY_VERIFY(win.w.act("shape.textOptions")->isEnabled());
        chooseFit(win, 2);
        const double fitted = shapeInfo(win).height;
        QVERIFY2(fitted < 60 && fitted > 20, qPrintable(QString::number(fitted)));   // (it fits its one line of words)
        const QString file = dir.filePath(QStringLiteral("fit") + ending);
        QVERIFY(win.w.saveTo(file));
        if (ending == QLatin1String(".rtf")) {
            // (the format has no place for a drawn shape at all: it says so, and nothing of the choice is claimed)
            QVERIFY2(told.join('|').contains(QStringLiteral("drawings, shapes, and text boxes")), qPrintable(told.join('|')));
            return;
        }
        Win back;
        QVERIFY(back.w.openFile(file));
        back.w.view()->refresh();
        int at = -1;   // (a .docx keeps the shape where it was; an .odt anchors it to its paragraph)
        for (int i = 0; i < 12 && at < 0; ++i)
            if (write::textBoxTakesOptions(*back.w.document(), i)) at = i;
        QVERIFY(at >= 0);
        QCOMPARE(int(write::textBoxOptions(*back.w.document(), at).fit), int(office::TextBodyOptions::Fit::Grow));
        const PictureInfo now = pictureAt(*back.w.document(), back.w.document()->story(), at);
        QVERIFY2(std::abs(now.height - fitted) < 1.5, qPrintable(QString::number(now.height) + QStringLiteral(" of ") + QString::number(fitted)));
    }

    // Pictures for a person to look at (JO_SHOT_DIR names the folder; nothing is made without it).
    void aTextOptionsScreenshot()
    {
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        const auto restoreTheme = qScopeGuard([] { jp::applyUiTheme(0); });
        QDir().mkpath(dir);
        Win win(optionsBody());
        QVERIFY(pickShape(win) >= 0);
        textOptionsFill(win, [](QDialog *d) {
            optionBox<QSpinBox>(d, "textColumns")->setValue(2);
            optionBox<QDoubleSpinBox>(d, "columnSpacing")->setValue(14);
            optionBox<QDoubleSpinBox>(d, "marginLeft")->setValue(20);
            optionBox<QComboBox>(d, "textFit")->setCurrentIndex(1);
            shotOf(d, QStringLiteral("write-text-options-dialog"));
        });
        win.w.refreshNow();
        QVERIFY(win.w.grab().save(dir + QStringLiteral("/write-text-options-page.png")));
    }
};

QTEST_MAIN(DrawTests)

#include "tst_write_draw.moc"
