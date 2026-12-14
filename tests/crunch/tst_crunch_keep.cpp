// What a save keeps (the keep-on-save audit of the beta): every part of a workbook that JeffCrunch does not edit is written back as it was, byte for byte, and the sheet that was edited
// keeps all that is not a cell. Each kind of part is tried in a workbook made here, with a cell edited elsewhere; a macro project is kept as a macro project is.
#include "../heldtext.h"
#include "app/textimportdialog.h"
#include "app/trust.h"
#include "app/theme.h"
#include "app/settings.h"
#include "sheet/datasource.h"
#include "findbooks.h"
#include "app/crunchinfo.h"
#include "app/crunchwindow.h"
#include "sheet/externalbooks.h"
#include "app/connectionspane.h"
#include "app/editlinksdialog.h"
#include "app/infopage.h"
#include "app/otherformats.h"
#include "sheetedit/loader.h"
#include "core/appinfo.h"
#include "core/fonts.h"
#include "editwindow.h"
#include "readshown.h"
#include "io/cfb.h"
#include "office/macroparts.h"
#include "office/package.h"
#include "../privacyhooks.h"
#include "../macrocopies.h"
#include "../readonlybarchecks.h"
#include "app/versionstore.h"
#include "app/packandgo.h"
#include "app/recovery.h"
#include "core/dataform.h"
#include "core/sheetcontrols.h"
#include "core/sheetobjects.h"
#include "sheet/sheetreader.h"
#include "io/zip.h"
#include "io/zipindex.h"
#include "savedok.h"
#include "testrunner.h"

#include <QBuffer>
#include <QLabel>
#include <QMessageBox>
#include <QTimer>
#include <QScopeGuard>
#include <QTcpServer>
#include <QTcpSocket>
#include <QDir>
#include <QPushButton>
#include <QTableWidget>
#include <QElapsedTimer>
#include <QtEndian>
#include <QImage>
#include <QRegularExpression>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QUrl>
#include <QThread>
#include <QtTest>

#include <cstring>
#include <functional>

using namespace jp;
using namespace crunchtest;

namespace {

using Parts = QMap<QString, QByteArray>;

const QString kRel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");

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

void addDefault(Parts &p, const QString &extension, const QString &contentType)
{
    QByteArray &types = p[QStringLiteral("[Content_Types].xml")];
    if (types.contains(QStringLiteral("Extension=\"%1\"").arg(extension).toUtf8())) return;
    types.insert(types.indexOf("<Override"), QStringLiteral("<Default Extension=\"%1\" ContentType=\"%2\"/>").arg(extension, contentType).toUtf8());
}

// A relationship in the relationships part of `owner` (made if there is none): the type is the end of the URI (or the whole of it), the target as the owner names it.
void relate(Parts &p, const QString &relsPart, const QString &id, const QString &type, const QString &target, bool external = false)
{
    QByteArray &rels = p[relsPart];
    if (rels.isEmpty()) rels = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"></Relationships>";
    const QString full = type.startsWith(QLatin1String("http")) ? type : kRel + type;
    rels.replace("</Relationships>", QStringLiteral("<Relationship Id=\"%1\" Type=\"%2\" Target=\"%3\"%4/></Relationships>").arg(id, full, target, external ? QStringLiteral(" TargetMode=\"External\"") : QString()).toUtf8());
}

const QString kSheet = QStringLiteral("xl/worksheets/sheet1.xml");
const QString kSheetRels = QStringLiteral("xl/worksheets/_rels/sheet1.xml.rels");
const QString kBookRels = QStringLiteral("xl/_rels/workbook.xml.rels");

// The sheet part with something put in before its closing tag (after the sheet's data and what an ordinary sheet has there).
void intoSheet(Parts &p, const QByteArray &xml) { p[kSheet].replace("</worksheet>", xml + "</worksheet>"); }

QByteArray tinyPng()
{
    QImage image(4, 4, QImage::Format_RGB32);
    image.fill(Qt::red);
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return bytes;
}

QByteArray pivotBook()
{
    return repack(editBook(), [](Parts &p) {
        // the cache: its definition, its records, and the table that shows it on cells F1:G4
        addType(p, QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml"), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.pivotCacheDefinition+xml"));
        addType(p, QStringLiteral("xl/pivotCache/pivotCacheRecords1.xml"), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.pivotCacheRecords+xml"));
        addType(p, QStringLiteral("xl/pivotTables/pivotTable1.xml"), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.pivotTable+xml"));
        p[QStringLiteral("xl/pivotCache/pivotCacheDefinition1.xml")] =
            "<pivotCacheDefinition xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" r:id=\"rId1\" recordCount=\"2\">"
            "<cacheSource type=\"worksheet\"><worksheetSource ref=\"A1:A2\" sheet=\"Sheet1\"/></cacheSource><cacheFields count=\"1\"><cacheField name=\"Amount\" numFmtId=\"0\"><sharedItems containsSemiMixedTypes=\"0\" "
            "containsString=\"0\" containsNumber=\"1\" containsInteger=\"1\" minValue=\"1\" maxValue=\"10\"/></cacheField></cacheFields></pivotCacheDefinition>";
        p[QStringLiteral("xl/pivotCache/pivotCacheRecords1.xml")] = "<pivotCacheRecords xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" count=\"2\"><r><n v=\"1\"/></r><r><n v=\"10\"/></r></pivotCacheRecords>";
        relate(p, QStringLiteral("xl/pivotCache/_rels/pivotCacheDefinition1.xml.rels"), QStringLiteral("rId1"), QStringLiteral("pivotCacheRecords"), QStringLiteral("pivotCacheRecords1.xml"));
        p[QStringLiteral("xl/pivotTables/pivotTable1.xml")] =
            "<pivotTableDefinition xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" name=\"PivotTable1\" cacheId=\"1\" dataCaption=\"Values\">"
            "<location ref=\"F1:G4\" firstHeaderRow=\"1\" firstDataRow=\"1\" firstDataCol=\"1\"/><pivotFields count=\"1\"><pivotField dataField=\"1\" showAll=\"0\"/></pivotFields>"
            "<dataFields count=\"1\"><dataField name=\"Sum of Amount\" fld=\"0\" baseField=\"0\" baseItem=\"0\"/></dataFields></pivotTableDefinition>";
        relate(p, QStringLiteral("xl/pivotTables/_rels/pivotTable1.xml.rels"), QStringLiteral("rId1"), QStringLiteral("pivotCacheDefinition"), QStringLiteral("../pivotCache/pivotCacheDefinition1.xml"));
        relate(p, kSheetRels, QStringLiteral("rIdPv"), QStringLiteral("pivotTable"), QStringLiteral("../pivotTables/pivotTable1.xml"));
        relate(p, kBookRels, QStringLiteral("rIdPc"), QStringLiteral("pivotCacheDefinition"), QStringLiteral("pivotCache/pivotCacheDefinition1.xml"));
        p[QStringLiteral("xl/workbook.xml")].replace("</workbook>", "<pivotCaches><pivotCache cacheId=\"1\" r:id=\"rIdPc\"/></pivotCaches></workbook>");
        // (the cells the table shows are in the sheet as the file saved them)
        p[kSheet].replace("</row></sheetData>", "<c r=\"F1\" t=\"inlineStr\"><is><t>Sum of Amount</t></is></c><c r=\"G1\"><v>11</v></c></row></sheetData>");
    });
}

QByteArray formControlBook()
{
    return repack(editBook(), [](Parts &p) {
        addDefault(p, QStringLiteral("vml"), QStringLiteral("application/vnd.openxmlformats-officedocument.vmlDrawing"));
        addType(p, QStringLiteral("xl/ctrlProps/ctrlProp1.xml"), QStringLiteral("application/vnd.ms-excel.controlproperties+xml"));
        p[QStringLiteral("xl/ctrlProps/ctrlProp1.xml")] = "<formControlPr xmlns=\"http://schemas.microsoft.com/office/spreadsheetml/2009/9/main\" objectType=\"CheckBox\" fmlaLink=\"$A$3\" lockText=\"1\"/>";
        p[QStringLiteral("xl/drawings/vmlDrawing1.vml")] =
            "<xml xmlns:v=\"urn:schemas-microsoft-com:vml\" xmlns:o=\"urn:schemas-microsoft-com:office:office\" xmlns:x=\"urn:schemas-microsoft-com:office:excel\"><v:shape id=\"_x0000_s1025\" type=\"#_x0000_t201\" "
            "style=\"position:absolute;margin-left:100pt;margin-top:20pt;width:60pt;height:20pt\"><x:ClientData ObjectType=\"Checkbox\"><x:FmlaLink>$A$3</x:FmlaLink></x:ClientData></v:shape></xml>";
        relate(p, kSheetRels, QStringLiteral("rIdVml"), QStringLiteral("vmlDrawing"), QStringLiteral("../drawings/vmlDrawing1.vml"));
        relate(p, kSheetRels, QStringLiteral("rIdCtl"), QStringLiteral("ctrlProp"), QStringLiteral("../ctrlProps/ctrlProp1.xml"));
        intoSheet(p, "<legacyDrawing r:id=\"rIdVml\"/><controls><mc:AlternateContent xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\"><mc:Choice Requires=\"x14\">"
                     "<control shapeId=\"1025\" r:id=\"rIdCtl\" name=\"Check Box 1\"><controlPr defaultSize=\"0\" autoFill=\"0\" linked=\"1\"><anchor moveWithCells=\"1\"><from><xdr:col xmlns:xdr=\"http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing\">5</xdr:col>"
                     "</from></anchor></controlPr></control></mc:Choice></mc:AlternateContent></controls>");
    });
}

QByteArray externalLinkBook()
{
    return repack(editBook(), [](Parts &p) {
        addType(p, QStringLiteral("xl/externalLinks/externalLink1.xml"), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.externalLink+xml"));
        p[QStringLiteral("xl/externalLinks/externalLink1.xml")] =
            "<externalLink xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"><externalBook r:id=\"rId1\"><sheetNames>"
            "<sheetName val=\"Prices\"/></sheetNames><sheetDataSet><sheetData sheetId=\"0\"><row r=\"1\"><cell r=\"A1\"><v>42</v></cell></row></sheetData></sheetDataSet></externalBook></externalLink>";
        relate(p, QStringLiteral("xl/externalLinks/_rels/externalLink1.xml.rels"), QStringLiteral("rId1"), QStringLiteral("externalLinkPath"), QStringLiteral("file:///C:/data/prices.xlsx"), true);
        relate(p, kBookRels, QStringLiteral("rIdEx"), QStringLiteral("externalLink"), QStringLiteral("externalLinks/externalLink1.xml"));
        p[QStringLiteral("xl/workbook.xml")].replace("</sheets>", "</sheets><externalReferences><externalReference r:id=\"rIdEx\"/></externalReferences>");
        p[kSheet].replace("</row></sheetData>", "</row><row r=\"5\"><c r=\"A5\"><f>[1]Prices!A1*2</f><v>84</v></c></row></sheetData>");
    });
}

QByteArray drawingBook()
{
    return repack(editBook(), [](Parts &p) {
        addDefault(p, QStringLiteral("png"), QStringLiteral("image/png"));
        addType(p, QStringLiteral("xl/drawings/drawing1.xml"), QStringLiteral("application/vnd.openxmlformats-officedocument.drawing+xml"));
        p[QStringLiteral("xl/media/image1.png")] = tinyPng();
        p[QStringLiteral("xl/drawings/drawing1.xml")] =
            "<xdr:wsDr xmlns:xdr=\"http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
            "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"><xdr:twoCellAnchor><xdr:from><xdr:col>5</xdr:col><xdr:colOff>0</xdr:colOff><xdr:row>5</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:from>"
            "<xdr:to><xdr:col>7</xdr:col><xdr:colOff>0</xdr:colOff><xdr:row>9</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:to><xdr:pic><xdr:nvPicPr><xdr:cNvPr id=\"2\" name=\"Picture 1\" descr=\"a red square\"/><xdr:cNvPicPr/></xdr:nvPicPr>"
            "<xdr:blipFill><a:blip r:embed=\"rId1\"/><a:stretch><a:fillRect/></a:stretch></xdr:blipFill><xdr:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"10\" cy=\"10\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></xdr:spPr></xdr:pic><xdr:clientData/></xdr:twoCellAnchor></xdr:wsDr>";
        relate(p, QStringLiteral("xl/drawings/_rels/drawing1.xml.rels"), QStringLiteral("rId1"), QStringLiteral("image"), QStringLiteral("../media/image1.png"));
        relate(p, kSheetRels, QStringLiteral("rIdDr"), QStringLiteral("drawing"), QStringLiteral("../drawings/drawing1.xml"));
        intoSheet(p, "<drawing r:id=\"rIdDr\"/>");
    });
}

QByteArray commentBook()
{
    return repack(editBook(), [](Parts &p) {
        addDefault(p, QStringLiteral("vml"), QStringLiteral("application/vnd.openxmlformats-officedocument.vmlDrawing"));
        addType(p, QStringLiteral("xl/comments1.xml"), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.comments+xml"));
        p[QStringLiteral("xl/comments1.xml")] = "<comments xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><authors><author>Pat</author></authors><commentList><comment ref=\"C1\" authorId=\"0\">"
                                                "<text><r><rPr><b/><sz val=\"9\"/></rPr><t>Pat:</t></r><r><t xml:space=\"preserve\"> check this</t></r></text></comment></commentList></comments>";
        p[QStringLiteral("xl/drawings/vmlDrawing1.vml")] =
            "<xml xmlns:v=\"urn:schemas-microsoft-com:vml\" xmlns:o=\"urn:schemas-microsoft-com:office:office\" xmlns:x=\"urn:schemas-microsoft-com:office:excel\"><v:shape id=\"_x0000_s1025\" type=\"#_x0000_t202\" "
            "style=\"position:absolute;margin-left:80pt;margin-top:5pt;width:100pt;height:40pt;visibility:hidden\"><x:ClientData ObjectType=\"Note\"><x:Row>0</x:Row><x:Column>2</x:Column></x:ClientData></v:shape></xml>";
        relate(p, kSheetRels, QStringLiteral("rIdCm"), QStringLiteral("comments"), QStringLiteral("../comments1.xml"));
        relate(p, kSheetRels, QStringLiteral("rIdVm"), QStringLiteral("vmlDrawing"), QStringLiteral("../drawings/vmlDrawing1.vml"));
        intoSheet(p, "<legacyDrawing r:id=\"rIdVm\"/>");
    });
}

QByteArray outlineBook()
{
    return repack(editBook(), [](Parts &p) {
        // rows 2 and 3 are a collapsed group below row 1's summary row; the columns have a group too
        QByteArray &s = p[kSheet];
        s.replace("<sheetData>", "<sheetPr><outlinePr summaryBelow=\"0\"/></sheetPr><sheetFormatPr defaultRowHeight=\"15\" outlineLevelRow=\"1\" outlineLevelCol=\"1\"/><cols><col min=\"5\" max=\"6\" width=\"9\" outlineLevel=\"1\" "
                              "hidden=\"1\" customWidth=\"1\"/><col min=\"7\" max=\"7\" width=\"9\" collapsed=\"1\"/></cols><sheetData>");
        s.replace("<row r=\"1\">", "<row r=\"1\" collapsed=\"1\">");
        s.replace("<row r=\"2\">", "<row r=\"2\" outlineLevel=\"1\" hidden=\"1\">");
        s.replace("<row r=\"3\">", "<row r=\"3\" outlineLevel=\"1\" hidden=\"1\">");
    });
}

QByteArray otherPartsBook()
{
    return repack(editBook(), [](Parts &p) {
        addDefault(p, QStringLiteral("bin"), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.printerSettings"));
        addType(p, QStringLiteral("customXml/item1.xml"), QStringLiteral("application/xml"));
        addType(p, QStringLiteral("customXml/itemProps1.xml"), QStringLiteral("application/vnd.openxmlformats-officedocument.customXmlProperties+xml"));
        addType(p, QStringLiteral("docProps/custom.xml"), QStringLiteral("application/vnd.openxmlformats-officedocument.custom-properties+xml"));
        addType(p, QStringLiteral("xl/persons/person.xml"), QStringLiteral("application/vnd.ms-excel.person+xml"));
        p[QStringLiteral("customXml/item1.xml")] = "<root xmlns=\"urn:keep\"><a>1</a></root>";
        p[QStringLiteral("customXml/itemProps1.xml")] = "<ds:datastoreItem xmlns:ds=\"http://schemas.openxmlformats.org/officeDocument/2006/customXml\" ds:itemID=\"{11111111-2222-3333-4444-555555555555}\"/>";
        relate(p, QStringLiteral("customXml/_rels/item1.xml.rels"), QStringLiteral("rId1"), QStringLiteral("customXmlProps"), QStringLiteral("itemProps1.xml"));
        relate(p, kBookRels, QStringLiteral("rIdCx"), QStringLiteral("customXml"), QStringLiteral("../customXml/item1.xml"));
        p[QStringLiteral("docProps/custom.xml")] = "<Properties xmlns=\"http://schemas.openxmlformats.org/officeDocument/2006/custom-properties\"><property fmtid=\"{D5CDD505-2E9C-101B-9397-08002B2CF9AE}\" pid=\"2\" name=\"Mine\"><lpwstr>kept</lpwstr></property></Properties>";
        relate(p, QStringLiteral("_rels/.rels"), QStringLiteral("rIdCp"), QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/custom-properties"), QStringLiteral("docProps/custom.xml"));
        p[QStringLiteral("xl/persons/person.xml")] = "<personList xmlns=\"http://schemas.microsoft.com/office/spreadsheetml/2018/threadedcomments\"/>";
        relate(p, kBookRels, QStringLiteral("rIdPe"), QStringLiteral("http://schemas.microsoft.com/office/2017/10/relationships/person"), QStringLiteral("persons/person.xml"));
        p[QStringLiteral("xl/printerSettings/printerSettings1.bin")] = QByteArray("\x01\x02PRINTER\x00\x03 settings that no program here reads", 40);
        relate(p, kSheetRels, QStringLiteral("rIdPs"), QStringLiteral("printerSettings"), QStringLiteral("../printerSettings/printerSettings1.bin"));
        // the sheet carries extension lists, an alternate-content element, and page setup that name the printer settings
        intoSheet(p, "<pageSetup orientation=\"landscape\" r:id=\"rIdPs\"/><extLst><ext uri=\"{05C60535-1F16-4fd2-B633-F4F36F0B64E0}\" xmlns:x14=\"http://schemas.microsoft.com/office/spreadsheetml/2009/9/main\">"
                     "<x14:sparklineGroups xmlns:xm=\"http://schemas.microsoft.com/office/excel/2006/main\"><x14:sparklineGroup><x14:colorSeries rgb=\"FF376092\"/><x14:sparklines><x14:sparkline><xm:f>Sheet1!A1:A3</xm:f>"
                     "<xm:sqref>E1</xm:sqref></x14:sparkline></x14:sparklines></x14:sparklineGroup></x14:sparklineGroups></ext></extLst>");
    });
}

QByteArray macroBookOf(const QString &mainType, bool signedProject)
{
    return repack(editBook(), [&](Parts &p) {
        p[QStringLiteral("[Content_Types].xml")].replace("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml", mainType.toUtf8());
        addType(p, QStringLiteral("xl/vbaProject.bin"), QStringLiteral("application/vnd.ms-office.vbaProject"));
        p[QStringLiteral("xl/vbaProject.bin")] = QByteArray("\xD0\xCF\x11\xE0 not a compound file, only bytes that must come back as they went \x00\x01\x02\xFF", 60);
        relate(p, kBookRels, QStringLiteral("rIdVba"), QStringLiteral("http://schemas.microsoft.com/office/2006/relationships/vbaProject"), QStringLiteral("vbaProject.bin"));
        if (signedProject) {
            addType(p, QStringLiteral("xl/vbaProjectSignature.bin"), QStringLiteral("application/vnd.ms-office.vbaProjectSignature"));
            p[QStringLiteral("xl/vbaProjectSignature.bin")] = QByteArray("signature bytes \x00\x10\x20 of the project", 32);
            relate(p, QStringLiteral("xl/_rels/vbaProject.bin.rels"), QStringLiteral("rId1"), QStringLiteral("http://schemas.microsoft.com/office/2006/relationships/vbaProjectSignature"), QStringLiteral("vbaProjectSignature.bin"));
        }
        // (the project's code is in a part of its own that a sheet's code names; a custom ribbon is another)
        addType(p, QStringLiteral("customUI/customUI14.xml"), QStringLiteral("application/xml"));
        p[QStringLiteral("customUI/customUI14.xml")] = "<customUI xmlns=\"http://schemas.microsoft.com/office/2009/07/customui\"><ribbon/></customUI>";
        relate(p, QStringLiteral("_rels/.rels"), QStringLiteral("rIdUi"), QStringLiteral("http://schemas.microsoft.com/office/2007/relationships/ui/extensibility"), QStringLiteral("customUI/customUI14.xml"));
    });
}

// A sheet's XML with every cell taken out: what is left is the rows, columns, merges, outlines, and the rest that a cell edit has no business with. A row's spans, the height of a row that has none
// of its own, and the sheet's dimension are what a cell edit may legitimately change.
QByteArray skeleton(const QByteArray &xml)
{
    static const QRegularExpression cell(QStringLiteral("<c(?=[\\s/>])[^>]*?/>|<c(?=[\\s/>])[^>]*>.*?</c>"), QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression volatileParts(QStringLiteral("( spans=\"[^\"]*\")|(<dimension ref=\"[^\"]*\"/>)"));
    QString text = QString::fromUtf8(xml);
    text.remove(cell);
    text.remove(volatileParts);
    // (a row that has no height of its own may be given the height its text needs, which is how a row with a height nobody chose is written)
    static const QRegularExpression rowTag(QStringLiteral("<row [^>]*>"));
    static const QRegularExpression autoHeight(QStringLiteral(" ht=\"[^\"]*\""));
    QString out;
    qsizetype last = 0;
    for (auto m = rowTag.globalMatch(text); m.hasNext();) {
        const auto match = m.next();
        QString tag = match.captured(0);
        if (!tag.contains(QLatin1String("customHeight"))) tag.remove(autoHeight);
        out += text.mid(last, match.capturedStart() - last) + tag;
        last = match.capturedEnd();
    }
    text = out + text.mid(last);
    return text.toUtf8();
}

} // namespace

// The workbook with a link to prices.xlsx beside it (its sheet "Sheet1"), and formulas that do more than read a cell: A5 doubles one, A6 sums three, A7 reads A6, and B7 adds B1 to the sum.
static QByteArray moreLinkBook(const QString &target = QStringLiteral("prices.xlsx"))
{
    return repack(externalLinkBook(), [&target](Parts &p) {
        p[QStringLiteral("xl/externalLinks/externalLink1.xml")].replace("<sheetName val=\"Prices\"/>", "<sheetName val=\"Sheet1\"/>");
        p[QStringLiteral("xl/externalLinks/_rels/externalLink1.xml.rels")].replace("file:///C:/data/prices.xlsx", target.toUtf8());
        p[kSheet].replace("[1]Prices!A1*2", "[1]Sheet1!A1*2");
        p[kSheet].replace("</row></sheetData>", "</row><row r=\"6\"><c r=\"A6\"><f>SUM([1]Sheet1!A1:A3)</f><v>6</v></c></row><row r=\"7\"><c r=\"A7\"><f>A6+1</f><v>7</v></c>"
                                                "<c r=\"B7\"><f>SUM([1]Sheet1!A1:A3)+B1</f><v>8</v></c></row></sheetData>");
    });
}

// A server on this computer that counts every connection made to it: a workbook link that names it, and is never fetched, leaves the count at zero.
struct WebWatch {
    QTcpServer server;
    int connections = 0;
    bool start()
    {
        if (!server.listen(QHostAddress::LocalHost)) return false;
        QObject::connect(&server, &QTcpServer::newConnection, &server, [this] {
            while (QTcpSocket *s = server.nextPendingConnection()) {
                ++connections;
                s->deleteLater();
            }
        });
        // (the server works: one connection of our own is counted, then the count is put back)
        QTcpSocket probe;
        probe.connectToHost(QHostAddress::LocalHost, server.serverPort());
        // (each wait is for the event itself, not for a count of turns; 30 s is the ceiling for a broken machine, not a speed requirement)
        const bool connected = probe.waitForConnected(30000);
        const bool arrived = connected && (connections > 0 || server.waitForNewConnection(30000));
        const bool counted = arrived && connections == 1;
        probe.abort();
        settle();
        connections = 0;
        return counted;
    }
    // The last look before "no connection was made": what is already pending is delivered, then the listener is asked for one more for a short bounded time (a connection the product made is
    // already in the listener's queue, and that call counts it; a quiet listener costs the whole 200 ms, once per test).
    void drain()
    {
        settle();
        while (server.waitForNewConnection(200)) {
        }
        settle();
    }
    static void settle()
    {
        for (int i = 0; i < 40; ++i) QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
    }
    // Every way a link can name this server on the web (and the forms of a share that Windows serves over the web).
    QStringList addresses() const
    {
        const QString host = QStringLiteral("127.0.0.1:%1").arg(server.serverPort());
        const QString port = QString::number(server.serverPort());
        return {QStringLiteral("http://") + host + QStringLiteral("/prices.xlsx"),
                QStringLiteral("https://") + host + QStringLiteral("/prices.xlsx"),
                QStringLiteral("HTTP://") + host + QStringLiteral("/prices.xlsx"),
                QStringLiteral("ftp://") + host + QStringLiteral("/prices.xlsx"),
                QStringLiteral("ftps://") + host + QStringLiteral("/prices.xlsx"),
                QStringLiteral("sftp://") + host + QStringLiteral("/prices.xlsx"),
                QStringLiteral("ws://") + host + QStringLiteral("/prices.xlsx"),
                QStringLiteral("wss://") + host + QStringLiteral("/prices.xlsx"),
                QStringLiteral("dav://") + host + QStringLiteral("/prices.xlsx"),
                QStringLiteral("webdav://") + host + QStringLiteral("/prices.xlsx"),
                QStringLiteral("gopher://") + host + QStringLiteral("/prices.xlsx"),
                QStringLiteral("\\\\127.0.0.1@SSL@") + port + QStringLiteral("\\share\\prices.xlsx"),
                QStringLiteral("\\\\127.0.0.1@") + port + QStringLiteral("\\DavWWWRoot\\prices.xlsx"),
                QStringLiteral("file://127.0.0.1@SSL@") + port + QStringLiteral("/share/prices.xlsx"),
                QStringLiteral("\\\\\\127.0.0.1@SSL@") + port + QStringLiteral("\\s\\prices.xlsx"),
                QStringLiteral("file:////127.0.0.1@SSL@") + port + QStringLiteral("/s/prices.xlsx"),
                QStringLiteral("file://///127.0.0.1@SSL@") + port + QStringLiteral("/s/prices.xlsx"),
                QStringLiteral("file:////////127.0.0.1@SSL@") + port + QStringLiteral("/s/prices.xlsx"),
                QStringLiteral("FILE://///127.0.0.1@") + port + QStringLiteral("/s/prices.xlsx"),
                QStringLiteral("file:///%5C%5C127.0.0.1@SSL@") + port + QStringLiteral("/s/prices.xlsx")};
    }
};

// A workbook opened in a window of its own with the question answered as told: what was asked, the files shown, and what was read (the values of A6: 6 stored, 24 once prices.xlsx is read).
// What a typed name cost: the counts of the acts that must be zero before a person has said yes, as one text so that a failure shows which count it was. `looks` are the looks at a file a person typed the
// name of (one, to show them where it is, for a file on this computer), `reads` the files opened, `remote` the opens of a name on the web or another computer, `connections` what a local counting
// server was asked, and `asked` how many questions were put.
QString actCounts(crunch::EditSession *s, int asked, WebWatch *web = nullptr)
{
    if (web) web->drain();
    jp::office::sheet::ExternalBooks *links = s->externals();
    return QStringLiteral("asked=%1 looks=%2 touches=%3 reads=%4 remote=%5 connections=%6")
        .arg(asked)
        .arg(links->fileLookUps())
        .arg(links->fileTouches())
        .arg(links->fileReads())
        .arg(links->remoteOpens())
        .arg(web ? web->connections : 0);
}

struct LinkRun {
    Window win;
    int asked = 0;
    QStringList paths;
    QString words;
    LinkRun(const QString &path, bool answer)
    {
        win.w.setGetDataTrustAsker([this, answer](const QStringList &p, const QString &w) {
            ++asked;
            paths = p;
            words = w;
            return answer;
        });
        opened = win.open(path);
        QTRY_VERIFY_WITH_TIMEOUT(!win.w.isCalculating(), 20000);
        for (int i = 0; i < 5; ++i) QCoreApplication::processEvents();
    }
    bool opened = false;
    QString a6()
    {
        const std::optional<grid::Cell> cell = win.w.view()->sheet().cellAt(5, 0);
        return cell ? win.w.view()->sheet().textOf(5, 0, *cell) : QString();
    }
    int touches() { return win.w.session()->externals()->fileTouches(); }
};
struct SentBook {
    Folder folder;
    QString path;
    SentBook()
    {
        folder.write(QStringLiteral("prices.xlsx"), bookOfSheets({{"A1=7", "A2=8", "A3=9"}}));
        path = folder.write(QStringLiteral("links.xlsx"), moreLinkBook());
    }
};
struct ApprovalsReset {
    ApprovalsReset() { trust::forgetApprovals(); }
    ~ApprovalsReset()
    {
        trust::forgetApprovals();
        trust::setLinkedFiles(trust::Choice::Ask);
    }
};

// A workbook with one query on a JSON file, saved: copyOfFile() makes another file of it each time, so that several windows can have it open.
struct QueryBook {
    EditWindow e;
    QString file;
    bool make()
    {
        if (!e.open(bookOfSheets({{"A9=1"}}))) return false;
        e.win.w.session()->setLocale(QLocale(QLocale::English, QLocale::UnitedStates));
        if (!e.settle()) return false;
        file = e.folder.write(QStringLiteral("rows.json"), "[{\"a\":1,\"b\":\"x\"},{\"a\":2,\"b\":\"y\"}]");
        e.win.w.setGetDataTrustAsker([](const QStringList &, const QString &) { return true; });
        e.win.w.setGetDataAsker([this](jp::GetDataRequest *r) {
            r->conn.kind = QStringLiteral("json");
            r->conn.path = file;
            r->place = QStringLiteral("A1");
            return true;
        });
        e.win.w.act(QStringLiteral("data.fromFile"))->trigger();
        if (!e.settle()) return false;
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        return e.win.w.save() && (!saved.isEmpty() ? saved.last().value(1).toBool() : savedOk(saved)) && e.settle();
    }
    // A copy of the saved workbook whose query names `path` instead, as written in the file.
    QString withPath(const QString &name, const QString &path)
    {
        QFile f(e.path);
        if (!f.open(QIODevice::ReadOnly)) return QString();
        const QByteArray enc = path.toUtf8().toPercentEncoding();
        bool changed = false;
        const QByteArray bytes = repack(f.readAll(), [&](Parts &p) {
            for (auto it = p.begin(); it != p.end(); ++it) {
                if (!it.key().contains(QLatin1String("tables/table")) || it.key().contains(QLatin1String("_rels"))) continue;
                QString xml = QString::fromUtf8(it.value());
                const QRegularExpression at(QStringLiteral("path=[^&\"]*"));
                if (!at.match(xml).hasMatch()) continue;
                xml.replace(at, QStringLiteral("path=") + QString::fromLatin1(enc));
                it.value() = xml.toUtf8();
                changed = true;
            }
        });
        return changed ? e.folder.write(name, bytes) : QString();
    }
};
// A window on a copy of a query workbook, counting the questions and the reads.
struct QueryWindow {
    EditWindow w;
    int asked = 0;
    bool answer = true;
    std::atomic<int> reads{0};
    bool open(const QString &path)
    {
        w.win.w.setGetDataTrustAsker([this](const QStringList &, const QString &) {
            ++asked;
            return answer;
        });
        w.win.w.setGetDataHold([this](const std::atomic<bool> &) { ++reads; });
        return w.win.open(path) && w.settle();
    }
    void refresh()
    {
        w.select(QStringLiteral("A2"));
        w.win.w.act(QStringLiteral("data.refresh"))->trigger();
        w.settle();
    }
};

// ---- the file read is the file shown: the readers of a file a workbook names, one function each for what the person does (see readshown.h)
static QByteArray jsonRows(int n)
{
    QByteArray out = "[";
    for (int i = 0; i < n; ++i) out += QByteArray(i ? "," : "") + "{\"a\":" + QByteArray::number(i + 1) + ",\"b\":\"v\"}";
    return out + "]";
}

// The links of a workbook, read as it opens (the question is answered yes), or by Update in Edit Links.
static std::unique_ptr<ShownReader> linksReader(bool onOpen)
{
    struct S {
        Window win;
        std::function<void()> atAsk;
        QString book, note;
        QString dir;
    };
    auto s = std::make_shared<S>();
    auto r = std::make_unique<ShownReader>();
    r->asks = onOpen;
    r->x = bookOfSheets({{"A1=7", "A2=8", "A3=9"}});
    r->y = bookOfSheets({{"A1=20", "A2=20", "A3=20"}});
    auto openBook = [s] {
        const bool ok = s->win.open(s->book);
        for (int i = 0; i < 5; ++i) QCoreApplication::processEvents();
        return ok;
    };
    r->open = [s, onOpen, openBook](Place &p) {
        s->dir = p.folder.dir.path();
        s->book = p.folder.write(QStringLiteral("links.xlsx"), moreLinkBook(p.relative()));
        S *held = s.get();   // (not the shared pointer: the window keeps this function, and the window is in S)
        s->win.w.setGetDataTrustAsker([held, onOpen](const QStringList &, const QString &) {
            if (!onOpen) return false;   // (opened without reading: Update is the person's own action)
            if (held->atAsk) held->atAsk();
            return true;
        });
        return onOpen ? true : openBook();
    };
    r->onAsk = [s](const std::function<void()> &hook) { s->atAsk = hook; };
    r->run = [s, onOpen, openBook] {
        if (onOpen) {
            openBook();
            QTRY_VERIFY_WITH_TIMEOUT(!s->win.w.isCalculating(), 20000);
            for (int i = 0; i < 5; ++i) QCoreApplication::processEvents();
            return;
        }
        EditLinksDialog d(s->win.w.session(), s->dir);
        d.updateRow(0);
        s->note = d.note();
        for (int i = 0; i < 5; ++i) QCoreApplication::processEvents();
    };
    r->seen = [s] {
        const std::optional<grid::Cell> cell = s->win.w.view()->sheet().cellAt(5, 0);
        const QString a6 = cell ? s->win.w.view()->sheet().textOf(5, 0, *cell) : QString();
        return a6 == QLatin1String("24") ? QStringLiteral("x") : a6 == QLatin1String("60") ? QStringLiteral("y") : QStringLiteral("none");
    };
    r->said = [s] { return s->win.w.statusText() + s->note + s->win.told.join(QLatin1Char('\n')); };
    r->steps = [s] { return s->win.w.undoStack()->count(); };
    return r;
}

// A table made from a JSON file by Get Data, read again by Refresh, Refresh All, or the Refresh of the Queries & Connections list.
static std::unique_ptr<ShownReader> queryReader(int how)
{
    struct S {
        QueryBook q;
        std::unique_ptr<QueryWindow> w;
        std::function<void()> atAsk;
        int rows0 = 0;
    };
    auto s = std::make_shared<S>();
    auto r = std::make_unique<ShownReader>();
    r->x = jsonRows(3);
    r->y = jsonRows(4);
    r->open = [s](Place &p) {
        if (!s->q.make()) return false;
        const QString copy = s->q.withPath(QStringLiteral("copy.xlsx"), p.path());
        if (copy.isEmpty()) return false;
        s->w = std::make_unique<QueryWindow>();
        if (!s->w->open(copy)) return false;
        S *held = s.get();   // (not the shared pointer: the window keeps this function, and the window is in S)
        s->w->w.win.w.setGetDataTrustAsker([held](const QStringList &, const QString &) {
            if (held->atAsk) held->atAsk();
            return true;
        });
        s->rows0 = int(s->w->w.win.w.session()->workbook()->tables().first().row2);
        return true;
    };
    r->onAsk = [s](const std::function<void()> &hook) { s->atAsk = hook; };
    r->run = [s, how] {
        CrunchWindow &w = s->w->w.win.w;
        s->w->w.select(QStringLiteral("A2"));
        if (how == 2) {
            w.setConnectionsAsker([](jp::ConnectionsPane *pane) { Q_EMIT pane->refreshRequested(QVector<int>{0}, false); });
            w.act(QStringLiteral("data.connections"))->trigger();
        } else {
            w.act(how == 1 ? QStringLiteral("data.refreshAll") : QStringLiteral("data.refresh"))->trigger();
        }
        s->w->w.settle();
    };
    r->seen = [s] {
        const int rows = int(s->w->w.win.w.session()->workbook()->tables().first().row2) - s->rows0;
        return rows == 1 ? QStringLiteral("x") : rows == 2 ? QStringLiteral("y") : QStringLiteral("none");
    };
    r->said = [s] { return s->w->w.win.w.statusText() + s->w->w.win.told.join(QLatin1Char('\n')); };
    r->steps = [s] { return s->w->w.win.w.undoStack()->count(); };
    return r;
}


class CrunchKeepTests : public QObject {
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

    // The file read is the file shown (links as a workbook opens, Update in Edit Links, Refresh, Refresh All, and the Refresh of the Queries list): a link re-pointed while the question is up, a plain file
    // that a link replaced before the read, and a file read through a link or from a name with other letters in it. Another file at the same name is the same place: the person approved a place, not
    // what was in it, so it is read.
    void theFileReadIsTheFileShown_data()
    {
        QTest::addColumn<int>("reader");
        QTest::addColumn<QString>("what");
        QTest::addColumn<bool>("folderLink");
        const char *readers[] = {"linksOnOpen", "editLinksUpdate", "refresh", "refreshAll", "queriesList"};
        for (int i = 0; i < 5; ++i)
            for (const char *what : {"repointed", "linkSwap", "plainSwap", "ordinary", "viaLink", "nonascii"})
                for (const bool folder : {false, true}) QTest::addRow("%s %s %s", readers[i], what, folder ? "folder" : "file") << i << QString::fromLatin1(what) << folder;
    }
    void theFileReadIsTheFileShown()
    {
        QFETCH(int, reader);
        QFETCH(QString, what);
        QFETCH(bool, folderLink);
        const ApprovalsReset reset;
        const bool links = reader < 2;
        const QString msg = runShownCases([&](Place &) { return links ? linksReader(reader == 0) : queryReader(reader - 2); }, links ? QStringLiteral(".xlsx") : QStringLiteral(".json"), folderLink, what);
        if (msg.startsWith(QLatin1String("SKIP:"))) QSKIP(qPrintable(msg));
        QVERIFY2(msg.isEmpty(), qPrintable(msg));
    }

    // A pivot table with its cache definition and records is written back as it was, and a cell edited beside it changes nothing of them.
    void aPivotTableAndItsCacheSurviveAnEditElsewhere() { keepsWhatItDoesNotEdit(pivotBook(), QStringLiteral("D1"), QStringLiteral("5")); }

    // Form controls (the check box's properties, the drawing that places it, and the sheet's `controls` list) are written back as they were.
    void formControlsSurviveAnEditElsewhere() { keepsWhatItDoesNotEdit(formControlBook(), QStringLiteral("D1"), QStringLiteral("5")); }

    // The parts of a link to another workbook (the cached values and where it points) are written back as they were, and so is the formula that reads them.
    void anExternalLinkSurvivesAnEditElsewhere() { keepsWhatItDoesNotEdit(externalLinkBook(), QStringLiteral("D1"), QStringLiteral("5")); }

    // A link to a workbook that is there beside this one is not read when the file opens, nor when the sheet is calculated again: the cell shows the value the file stored until the
    // person asks for Update Values.
    void anExternalLinkIsNotUpdatedUntilAsked()
    {
        EditWindow e;
        const QByteArray source = repack(editBook(), [](Parts &p) {
            p[QStringLiteral("xl/workbook.xml")].replace("name=\"Sheet1\"", "name=\"Prices\"");
            p[kSheet].replace("<c r=\"A1\"><v>1</v></c>", "<c r=\"A1\"><v>1000</v></c>");
        });
        const QString sourcePath = e.folder.write(QStringLiteral("prices.xlsx"), source);
        const QByteArray book = repack(externalLinkBook(), [](Parts &p) {
            p[QStringLiteral("xl/externalLinks/_rels/externalLink1.xml.rels")].replace("file:///C:/data/prices.xlsx", "prices.xlsx");
            p[kSheet].replace("<f>[1]Prices!A1*2</f><v>84</v>", "<f>[1]Prices!A1</f><v>42</v>");
        });
        QVERIFY(e.open(book, QStringLiteral("links.xlsx")));
        QVERIFY(e.settle());
        QCOMPARE(e.shownAt(QStringLiteral("A5")), QStringLiteral("42"));
        // another edit calculates what depends on it; the link keeps what the file stored
        e.select(QStringLiteral("A1"));
        e.enter(QStringLiteral("3"));
        QVERIFY(e.settle());
        QCOMPARE(e.shownAt(QStringLiteral("B1")), QStringLiteral("6"));
        QCOMPARE(e.shownAt(QStringLiteral("A5")), QStringLiteral("42"));
        // asked for, it reads the source
        crunch::EditSession::ExternalUpdate done;
        QVERIFY(e.win.w.session()->updateExternalValues(1, sourcePath, &done).ok);
        QVERIFY(e.settle());
        QCOMPARE(e.shownAt(QStringLiteral("A5")), QStringLiteral("1000"));
    }

    // Update Values works out every formula that reads the source (a sum, arithmetic, a sum that other formulas read), not only a plain reference; Undo takes them back to the stored values; a save keeps
    // the cells that were read in the link's part, so that the file reopened without the source shows the values, and an edit there works the formula out from those stored values.
    void updateValuesWorksOutEveryFormulaThatReadsTheSource()
    {
        EditWindow e;
        const QString source = e.folder.write(QStringLiteral("prices.xlsx"), bookOfSheets({{"A1=7", "A2=8", "A3=9"}}));
        QVERIFY(e.open(moreLinkBook(), QStringLiteral("links.xlsx")));
        QVERIFY(e.settle());
        QCOMPARE(e.shownAt(QStringLiteral("A5")), QStringLiteral("84"));
        QCOMPARE(e.shownAt(QStringLiteral("A7")), QStringLiteral("7"));
        crunch::EditSession *s = e.win.w.session();
        crunch::EditSession::ExternalUpdate done;
        QVERIFY(s->updateExternalValues(1, source, &done).ok);
        QCOMPARE(done.updated, 3);
        QCOMPARE(done.kept, 0);
        QVERIFY(e.settle());
        QCOMPARE(e.shownAt(QStringLiteral("A5")), QStringLiteral("14"));
        QCOMPARE(e.shownAt(QStringLiteral("A6")), QStringLiteral("24"));
        QCOMPARE(e.shownAt(QStringLiteral("A7")), QStringLiteral("25"));
        QCOMPARE(e.shownAt(QStringLiteral("B7")), QStringLiteral("26"));
        // one step of Undo takes the cells back to what the file stored
        s->undoStack()->undo();
        QVERIFY(e.settle());
        QCOMPARE(e.shownAt(QStringLiteral("A5")), QStringLiteral("84"));
        QCOMPARE(e.shownAt(QStringLiteral("A6")), QStringLiteral("6"));
        QCOMPARE(e.shownAt(QStringLiteral("A7")), QStringLiteral("7"));
        QCOMPARE(e.shownAt(QStringLiteral("B7")), QStringLiteral("8"));
        s->undoStack()->redo();
        QVERIFY(e.settle());
        QCOMPARE(e.shownAt(QStringLiteral("B7")), QStringLiteral("26"));
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        QFile f(e.path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray bytes = f.readAll();
        f.close();
        Parts now;
        readZip(bytes, now);
        const QByteArray part = now.value(QStringLiteral("xl/externalLinks/externalLink1.xml"));
        QVERIFY2(part.contains("<v>7</v>") && part.contains("<v>8</v>") && part.contains("<v>9</v>") && !part.contains("<v>42</v>"), part.constData());
        // reopened with no source beside it: the stored values show, and a change of what a formula reads here works it out from them
        EditWindow again;
        QVERIFY(again.open(bytes, QStringLiteral("links2.xlsx")));
        QVERIFY(again.settle());
        QCOMPARE(again.shownAt(QStringLiteral("A6")), QStringLiteral("24"));
        QCOMPARE(again.shownAt(QStringLiteral("B7")), QStringLiteral("26"));
        again.select(QStringLiteral("B1"));
        again.enter(QStringLiteral("5"));
        QVERIFY(again.settle());
        QCOMPARE(again.shownAt(QStringLiteral("B7")), QStringLiteral("29"));
        QCOMPARE(again.shownAt(QStringLiteral("A6")), QStringLiteral("24"));
    }

    // What happens to the links when the file opens: the file's "update" is only a question (a file can't make the program read others), "never" leaves the stored values, and the default asks; a "no"
    // leaves the values, a "yes" updates. Nothing is read or asked about before the answer (a path on a network would be reached by that), and only the person's own choice updates without asking.
    void theStartupChoiceDecidesWhatHappensWhenTheFileOpens()
    {
        auto opened = [](const char *mode, bool answer, int *asked, int *touched, QString *shown) {
            EditWindow e;
            e.win.linksAnswer = answer;
            *touched = -1;
            e.win.onLinksAsked = [&] { *touched = e.win.w.session()->externals()->fileTouches(); };
            e.folder.write(QStringLiteral("prices.xlsx"), bookOfSheets({{"A1=7", "A2=8", "A3=9"}}));
            QByteArray book = moreLinkBook();
            if (mode) book = repack(book, [&](Parts &p) { p[QStringLiteral("xl/workbook.xml")].replace("<sheets>", QByteArray("<workbookPr updateLinks=\"") + mode + "\"/><sheets>"); });
            const bool ok = e.open(book, QStringLiteral("links.xlsx")) && e.settle();
            QCoreApplication::processEvents();
            QCoreApplication::processEvents();
            if (ok && (mode == nullptr || std::strcmp(mode, "never") != 0)) QTRY_COMPARE_WITH_TIMEOUT(e.win.linksAsked, 1, 10000);
            if (ok && answer && (mode == nullptr || std::strcmp(mode, "never") != 0)) QTRY_COMPARE_WITH_TIMEOUT(e.shownAt(QStringLiteral("A6")), QStringLiteral("24"), 10000);
            e.settle();
            *asked = e.win.linksAsked;
            *shown = ok ? e.shownAt(QStringLiteral("A6")) : QStringLiteral("not opened");
        };
        int asked = -1, touched = -1;
        QString shown;
        opened("always", false, &asked, &touched, &shown);
        QCOMPARE(shown, QStringLiteral("6"));
        QCOMPARE(asked, 1);
        QCOMPARE(touched, 0);
        opened("always", true, &asked, &touched, &shown);
        QCOMPARE(shown, QStringLiteral("24"));
        QCOMPARE(asked, 1);
        opened("never", true, &asked, &touched, &shown);
        QCOMPARE(shown, QStringLiteral("6"));
        QCOMPARE(asked, 0);
        opened(nullptr, false, &asked, &touched, &shown);
        QCOMPARE(shown, QStringLiteral("6"));
        QCOMPARE(asked, 1);
        QCOMPARE(touched, 0);
        opened(nullptr, true, &asked, &touched, &shown);
        QCOMPARE(shown, QStringLiteral("24"));
        QCOMPARE(touched, 0);
        // the file's "update" is a question; the person's own choice made here is the one that updates without asking
        EditWindow e;
        QVERIFY(e.open(repack(moreLinkBook(), [](Parts &p) { p[QStringLiteral("xl/workbook.xml")].replace("<sheets>", "<workbookPr updateLinks=\"always\"/><sheets>"); }), QStringLiteral("links.xlsx")));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        QCOMPARE(int(s->updateLinksMode()), int(crunch::EditSession::UpdateLinks::Always));   // (written back as it is)
        QCOMPARE(int(s->openingChoice()), int(crunch::EditSession::UpdateLinks::Ask));
        QVERIFY(s->setUpdateLinksMode(crunch::EditSession::UpdateLinks::Never).ok);
        QCOMPARE(int(s->openingChoice()), int(crunch::EditSession::UpdateLinks::Never));
        QVERIFY(s->setUpdateLinksMode(crunch::EditSession::UpdateLinks::Always).ok);
        QCOMPARE(int(s->openingChoice()), int(crunch::EditSession::UpdateLinks::Always));
    }

    // The choice made for the Startup prompt in Edit Links is one step of Undo, is saved in the file (workbookPr updateLinks), and is what the file asks for when it is opened again.
    void theStartupChoiceIsSavedInTheFile()
    {
        EditWindow e;
        QVERIFY(e.open(moreLinkBook(), QStringLiteral("links.xlsx")));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        QCOMPARE(int(s->updateLinksMode()), int(crunch::EditSession::UpdateLinks::Ask));
        {
            EditLinksDialog d(s, e.folder.dir.path());
            QCOMPARE(d.startupChoice()->currentData().toInt(), int(crunch::EditSession::UpdateLinks::Ask));
            d.startupChoice()->setCurrentIndex(d.startupChoice()->findData(int(crunch::EditSession::UpdateLinks::Never)));
            QMetaObject::invokeMethod(d.startupChoice(), "activated", Q_ARG(int, d.startupChoice()->currentIndex()));
        }
        QCOMPARE(int(s->updateLinksMode()), int(crunch::EditSession::UpdateLinks::Never));
        QCOMPARE(s->undoStack()->undoText(), QStringLiteral("Startup prompt"));
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        QFile f(e.path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray bytes = f.readAll();
        f.close();
        Parts now;
        readZip(bytes, now);
        QVERIFY2(now.value(QStringLiteral("xl/workbook.xml")).contains("updateLinks=\"never\""), now.value(QStringLiteral("xl/workbook.xml")).constData());
        EditWindow again;
        QVERIFY(again.open(bytes, QStringLiteral("links2.xlsx")));
        QVERIFY(again.settle());
        QCOMPARE(int(again.win.w.session()->updateLinksMode()), int(crunch::EditSession::UpdateLinks::Never));
        s->undoStack()->undo();
        QCOMPARE(int(s->updateLinksMode()), int(crunch::EditSession::UpdateLinks::Ask));
    }

    // Edit Links says for each source whether it is there (OK), not found, or newer than the values were read; and the status follows a source that is written later.
    void editLinksShowsTheStatusOfEachSource()
    {
        EditWindow e;
        const QString source = e.folder.write(QStringLiteral("prices.xlsx"), bookOfSheets({{"A1=7"}}));
        QVERIFY(e.open(moreLinkBook(), QStringLiteral("links.xlsx")));
        QVERIFY(e.settle());
        EditLinksDialog d(e.win.w.session(), e.folder.dir.path());
        QVERIFY2(d.table()->item(0, 2)->text().startsWith(QLatin1String("OK")), qPrintable(d.table()->item(0, 2)->text()));
        {
            QFile f(source);
            QVERIFY(f.open(QIODevice::ReadWrite));
            QVERIFY(f.setFileTime(QDateTime::currentDateTime().addSecs(3600), QFileDevice::FileModificationTime));
        }
        d.checkStatus();
        QVERIFY2(d.table()->item(0, 2)->text().startsWith(QLatin1String("Newer")), qPrintable(d.table()->item(0, 2)->text()));
        QVERIFY(QFile::remove(source));
        d.checkStatus();
        QVERIFY2(d.table()->item(0, 2)->text().startsWith(QLatin1String("Not found")), qPrintable(d.table()->item(0, 2)->text()));
    }

    // A formula typed with the name of another open workbook reads it through a link made then (quoted or not), the link is shared by the formulas that name the same workbook, and the saved file has the
    // link's part with the cells read, so that it opens with the values and the link in Edit Links.
    void typingTheNameOfAnOpenWorkbookMakesALink()
    {
        EditWindow other;
        QVERIFY(other.open(editBook(), QStringLiteral("other.xlsx")));
        QVERIFY(other.settle());
        EditWindow e;
        QVERIFY(e.open(editBook(), QStringLiteral("main.xlsx")));
        QVERIFY(e.settle());
        QCOMPARE(int(e.win.w.session()->externalLinkSources().size()), 0);
        e.select(QStringLiteral("F1"));
        e.enter(QStringLiteral("='[other.xlsx]Sheet1'!A1*10"));
        QVERIFY(e.settle());
        QTRY_COMPARE(e.valueAt(QStringLiteral("F1")), QStringLiteral("n:10"));
        e.select(QStringLiteral("F2"));
        e.enter(QStringLiteral("=SUM([other.xlsx]Sheet1!A1:A3)"));
        QVERIFY(e.settle());
        QTRY_COMPARE(e.valueAt(QStringLiteral("F2")), QStringLiteral("n:11.25"));
        QCOMPARE(e.win.w.session()->editText(0, 0, 5), QStringLiteral("=[1]Sheet1!A1*10"));
        QCOMPARE(e.win.w.session()->editText(0, 1, 5), QStringLiteral("=SUM([1]Sheet1!A1:A3)"));
        // a name that no open workbook has is not a link
        e.select(QStringLiteral("F3"));
        e.enter(QStringLiteral("=[nobody.xlsx]Sheet1!A1"));
        QVERIFY(e.win.w.session()->editText(0, 2, 5) != QStringLiteral("=[1]Sheet1!A1"));
        e.key(Qt::Key_Escape);
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        QFile f(e.path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray bytes = f.readAll();
        f.close();
        Parts now;
        readZip(bytes, now);
        const QByteArray part = now.value(QStringLiteral("xl/externalLinks/externalLink1.xml"));
        QVERIFY2(part.contains("<v>10</v>") && part.contains("<v>0.25</v>") && part.contains("Sheet1"), part.constData());
        QVERIFY(now.value(QStringLiteral("xl/externalLinks/_rels/externalLink1.xml.rels")).contains("other.xlsx"));
        QVERIFY(now.value(QStringLiteral("xl/workbook.xml")).contains("externalReference"));
        // opened again (the other workbook stays open): the link is there, with the values
        EditWindow again;
        QVERIFY(again.open(bytes, QStringLiteral("main2.xlsx")));
        QVERIFY(again.settle());
        QCOMPARE(int(again.win.w.session()->externalLinkSources().size()), 1);
        QCOMPARE(again.valueAt(QStringLiteral("F1")), QStringLiteral("n:10"));
        QCOMPARE(again.valueAt(QStringLiteral("F2")), QStringLiteral("n:11.25"));
    }

    // A link for a typed name is made when the entry is committed, not when it is checked or previewed; undoing the entry leaves no link that nothing reads, so a save writes no part for it.
    void aTypedLinkIsMadeOnCommitAndGoneWithTheUndoneEntry()
    {
        EditWindow other;
        QVERIFY(other.open(editBook(), QStringLiteral("other.xlsx")));
        QVERIFY(other.settle());
        EditWindow e;
        QVERIFY(e.open(editBook(), QStringLiteral("main.xlsx")));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        // checking an entry (a preview, a replace) does not make the link
        QCOMPARE(s->linkTypedReferences(QStringLiteral("=[other.xlsx]Sheet1!A1")), QStringLiteral("=[other.xlsx]Sheet1!A1"));
        QCOMPARE(s->externals()->count(), 0);
        e.select(QStringLiteral("F1"));
        e.enter(QStringLiteral("=[other.xlsx]Sheet1!A1*10"));
        QVERIFY(e.settle());
        QCOMPARE(s->externals()->count(), 1);
        QTRY_COMPARE(e.valueAt(QStringLiteral("F1")), QStringLiteral("n:10"));
        QCOMPARE(int(s->newExternalLinksForSave().size()), 1);
        s->undoStack()->undo();
        QVERIFY(e.settle());
        QCOMPARE(int(s->newExternalLinksForSave().size()), 0);
        QCOMPARE(int(s->externalLinkSources().size()), 0);
        e.select(QStringLiteral("F4"));
        e.enter(QStringLiteral("5"));   // (something to save)
        QVERIFY(e.settle());
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        QFile f(e.path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        Parts now;
        readZip(f.readAll(), now);
        QVERIFY(!now.contains(QStringLiteral("xl/externalLinks/externalLink1.xml")));
        QVERIFY(!now.value(QStringLiteral("xl/workbook.xml")).contains("externalReference"));
    }

    // A formula typed with the name of a workbook that is NOT open (`=[prices.xlsx]Sheet1!A1*10`, the file beside this workbook): nothing is read until the person has seen the whole path and said yes; a yes
    // makes the link (read from that one place), a no enters nothing and says why; the question is asked once for an entry, not at all for a check, and not again in this window for the same file.
    void typingTheNameOfAClosedWorkbookAsksFirst()
    {
        struct Reset {
            ~Reset() { trust::forgetApprovals(); }
        } reset;
        trust::forgetApprovals();
        EditWindow e;
        const QString prices = e.folder.write(QStringLiteral("prices.xlsx"), bookOfSheets({{"A1=7", "A2=8", "A3=9"}}));
        QVERIFY(e.open(editBook(), QStringLiteral("main.xlsx")));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        int asked = 0;
        bool answer = false;
        QStringList shown;
        e.win.w.setGetDataTrustAsker([&](const QStringList &paths, const QString &) {
            ++asked;
            shown = paths;
            return answer;
        });
        // a check or a preview asks nothing and touches nothing
        QCOMPARE(s->linkTypedReferences(QStringLiteral("=[prices.xlsx]Sheet1!A1")), QStringLiteral("=[prices.xlsx]Sheet1!A1"));
        QCOMPARE(asked, 0);
        // a no: nothing entered, nothing read, and the person is told
        e.select(QStringLiteral("F1"));
        e.enter(QStringLiteral("=[prices.xlsx]Sheet1!A1*10"));
        // (the acts first: one question, one look to show where the file is, and no file opened; then the words)
        QCOMPARE(actCounts(s, asked), QStringLiteral("asked=1 looks=1 touches=1 reads=0 remote=0 connections=0"));
        QCOMPARE(s->externals()->count(), 0);
        QCOMPARE(s->editText(0, 0, 5), QString());
        QCOMPARE(int(shown.size()), 1);
        QCOMPARE(QFileInfo(shown.first()).fileName(), QStringLiteral("prices.xlsx"));
        QCOMPARE(QFileInfo(shown.first()).absolutePath(), QFileInfo(jp::approvedPlaceOf(prices)).absolutePath());
        QVERIFY2(!e.win.told.isEmpty() && e.win.told.last().contains(QLatin1String("did not allow it")), qPrintable(e.win.told.join(QLatin1Char('|'))));
        e.key(Qt::Key_Escape);
        // a yes: the link, read from that place
        answer = true;
        e.select(QStringLiteral("F1"));
        e.enter(QStringLiteral("=[prices.xlsx]Sheet1!A1*10+[prices.xlsx]Sheet1!A2"));
        QVERIFY(e.settle());
        QCOMPARE(asked, 2);   // (once for the entry, though the name is typed twice)
        QTRY_COMPARE(e.valueAt(QStringLiteral("F1")), QStringLiteral("n:78"));
        QCOMPARE(s->editText(0, 0, 5), QStringLiteral("=[1]Sheet1!A1*10+[1]Sheet1!A2"));
        QCOMPARE(s->externals()->count(), 1);
        QVERIFY(s->externals()->live(1));
        // the same file again in this window: no new question, the same link
        e.select(QStringLiteral("F2"));
        e.enter(QStringLiteral("=SUM([prices.xlsx]Sheet1!A1:A3)"));
        QVERIFY(e.settle());
        QCOMPARE(asked, 2);
        QTRY_COMPARE(e.valueAt(QStringLiteral("F2")), QStringLiteral("n:24"));
        QCOMPARE(s->externals()->count(), 1);
        // saved and opened again: the link and its values are in the file, and the open asks (and reads nothing on a no)
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        QFile f(e.path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray bytes = f.readAll();
        f.close();
        Parts now;
        readZip(bytes, now);
        QVERIFY(now.value(QStringLiteral("xl/externalLinks/_rels/externalLink1.xml.rels")).contains("prices.xlsx"));
        QVERIFY(now.value(QStringLiteral("xl/externalLinks/externalLink1.xml")).contains("<v>7</v>"));
    }

    // The words a typed name that is not read gives: a workbook never saved, one that is not beside this one, a folder in the name; each is told in plain words, asks nothing, and enters nothing.
    void aTypedNameThatCannotBeReadIsToldAndAsksNothing()
    {
        EditWindow e;
        QVERIFY(e.open(editBook(), QStringLiteral("main.xlsx")));
        QVERIFY(e.settle());
        int asked = 0;
        e.win.w.setGetDataTrustAsker([&](const QStringList &, const QString &) {
            ++asked;
            return true;
        });
        const std::vector<std::pair<QString, QString>> cases = {{QStringLiteral("=[missing.xlsx]Sheet1!A1"), QStringLiteral("can't be found")},
                                                                {QStringLiteral("='[../x.xlsx]Sheet1'!A1"), QStringLiteral("can't be found")}};
        int n = 0;
        for (const auto &[text, words] : cases) {
            e.win.told.clear();
            e.select(QStringLiteral("F1"));
            e.enter(text);
            QVERIFY2(!e.win.told.isEmpty() && e.win.told.last().contains(words), qPrintable(text + QStringLiteral(": ") + e.win.told.join(QLatin1Char('|'))));
            QVERIFY(e.win.told.last().contains(QLatin1String("Nothing was entered")));
            QCOMPARE(e.win.w.session()->externals()->count(), 0);
            e.key(Qt::Key_Escape);
            ++n;
        }
        QCOMPARE(asked, 0);
        QCOMPARE(n, 2);
        // a workbook that was never saved has no folder to look in
        EditWindow blank;
        QVERIFY(blank.openBlank());
        blank.win.w.setGetDataTrustAsker([&](const QStringList &, const QString &) {
            ++asked;
            return true;
        });
        blank.select(QStringLiteral("A1"));
        blank.enter(QStringLiteral("=[prices.xlsx]Sheet1!A1"));
        QVERIFY2(!blank.win.told.isEmpty() && blank.win.told.last().contains(QLatin1String("Save this workbook first")), qPrintable(blank.win.told.join(QLatin1Char('|'))));
        QCOMPARE(asked, 0);
    }

    // A folder in the typed name (`='sub/[prices.xlsx]Sheet1'!A1`, or the whole path): the file there is asked about by its full path and read after a yes. A web address is never fetched and asks nothing
    // (no connection is made), and a name on another computer is refused in words, asking nothing and touching nothing.
    void aTypedNameWithAFolderAsksForThatFileAndTheWebIsNeverFetched()
    {
        struct Reset {
            ~Reset() { trust::forgetApprovals(); }
        } reset;
        trust::forgetApprovals();
        WebWatch web;
        QVERIFY(web.start());
        EditWindow e;
        QVERIFY(QDir(e.folder.dir.path()).mkpath(QStringLiteral("sub")));
        const QString prices = e.folder.write(QStringLiteral("sub/prices.xlsx"), bookOfSheets({{"A1=7", "A2=8", "A3=9"}}));
        QVERIFY(!prices.isEmpty());
        QVERIFY(e.open(editBook(), QStringLiteral("main.xlsx")));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        int asked = 0;
        QStringList shown;
        e.win.w.setGetDataTrustAsker([&](const QStringList &paths, const QString &) {
            ++asked;
            shown = paths;
            return true;
        });
        // the refusals ask nothing and read nothing: the counts of the acts come first, the words after them
        const QString port = QString::number(web.server.serverPort());
        auto counted = [](int looks) { return QStringLiteral("asked=0 looks=%1 touches=%1 reads=0 remote=0 connections=0").arg(looks); };
        struct Refused {
            QString text, words;
            int looks;   // (the looks at a file on this computer that the refusal took: none for a name that is not looked up at all)
        };
        const QString longName = QString(5000, QLatin1Char('x')) + QStringLiteral(".xlsx");
        const std::vector<Refused> refused = {
            {QStringLiteral("='http://127.0.0.1:") + port + QStringLiteral("/[prices.xlsx]Sheet1'!A1"), QStringLiteral("web address"), 0},
            {QStringLiteral("='\\\\host\\share\\[prices.xlsx]Sheet1'!A1"), QStringLiteral("on another computer"), 0},
            {QStringLiteral("='//host/share/[prices.xlsx]Sheet1'!A1"), QStringLiteral("on another computer"), 0},
            {QStringLiteral("='\\\\?\\UNC\\host\\share\\[prices.xlsx]Sheet1'!A1"), QStringLiteral("on another computer"), 0},
            {QStringLiteral("='\\\\?\\C:\\x\\[prices.xlsx]Sheet1'!A1"), QStringLiteral("a name this program does not read"), 0},
            {QStringLiteral("=[CON.xlsx]Sheet1!A1"), QStringLiteral("a name this program does not read"), 0},
            {QStringLiteral("='sub/[nothing.xlsx]Sheet1'!A1"), QStringLiteral("can't be found"), 1}};
        int lookedFor = 0;
        for (const Refused &r : refused) {
            e.win.told.clear();
            e.select(QStringLiteral("F1"));
            e.enter(r.text);
            lookedFor += r.looks;
            QCOMPARE(actCounts(s, asked, &web), counted(lookedFor));
            QVERIFY2(!e.win.told.isEmpty() && e.win.told.last().contains(r.words) && e.win.told.last().contains(QLatin1String("Nothing was entered")), qPrintable(r.text + QStringLiteral(": ") + e.win.told.join(QLatin1Char('|'))));
            e.key(Qt::Key_Escape);
        }
        QCOMPARE(s->externals()->count(), 0);
        // a name of thousands of characters is cut in the middle in the words, and the whole of it is never put in them
        e.win.told.clear();
        e.select(QStringLiteral("F1"));
        e.enter(QStringLiteral("=[") + longName + QStringLiteral("]Sheet1!A1"));
        QVERIFY2(!e.win.told.isEmpty(), "the long name was not answered");
        QVERIFY2(e.win.told.last().size() < 400 && e.win.told.last().contains(QLatin1String("...")), qPrintable(QString::number(e.win.told.last().size())));
        QVERIFY(!e.win.told.last().contains(QString(100, QLatin1Char('x'))));
        e.key(Qt::Key_Escape);
        QCOMPARE(asked, 0);
        // a folder beside this workbook, and then the whole path
        e.select(QStringLiteral("F1"));
        e.enter(QStringLiteral("='sub/[prices.xlsx]Sheet1'!A1*10"));
        QVERIFY(e.settle());
        QCOMPARE(asked, 1);
        QCOMPARE(QFileInfo(shown.first()).canonicalFilePath(), QFileInfo(prices).canonicalFilePath());
        QTRY_COMPARE(e.valueAt(QStringLiteral("F1")), QStringLiteral("n:70"));
        QCOMPARE(s->editText(0, 0, 5), QStringLiteral("=[1]Sheet1!A1*10"));
        e.select(QStringLiteral("F2"));
        e.enter(QStringLiteral("=SUM('") + prices.left(prices.lastIndexOf(QLatin1Char('/')) + 1) + QStringLiteral("[prices.xlsx]Sheet1'!A1:A3)"));
        QVERIFY(e.settle());
        QCOMPARE(asked, 1);   // (the same file: kept for this window)
        QTRY_COMPARE(e.valueAt(QStringLiteral("F2")), QStringLiteral("n:24"));
        QCOMPARE(s->externals()->count(), 1);
    }

    // Pictures of the window for the report (only when JC_SHOT_DIR names a folder): the question for a workbook that is not open, and the sheet after a yes.
    void picturesOfTheTypedClosedWorkbook()
    {
        const QString shotDir = QString::fromLocal8Bit(qgetenv("JC_SHOT_DIR"));
        if (shotDir.isEmpty()) QSKIP("set JC_SHOT_DIR to take the pictures");
        jp::applyUiTheme(1);
        struct Restore {
            ~Restore()
            {
                jp::applyUiTheme(0);
                trust::forgetApprovals();
            }
        } restore;
        trust::forgetApprovals();
        EditWindow e;
        e.folder.write(QStringLiteral("prices.xlsx"), bookOfSheets({{"A1=7", "A2=8", "A3=9"}}));
        QVERIFY(e.open(editBook(), QStringLiteral("main.xlsx")));
        QVERIFY(e.settle());
        e.win.w.show();
        e.win.w.resize(1000, 640);
        QVERIFY(QTest::qWaitForWindowExposed(&e.win.w));
        bool grabbed = false;
        QTimer look;
        look.setInterval(20);
        connect(&look, &QTimer::timeout, &look, [&] {
            for (QWidget *top : QApplication::topLevelWidgets())
                if (top->objectName() == QLatin1String("trustBox") && top->isVisible() && !grabbed) {
                    grabbed = top->grab().save(shotDir + QStringLiteral("/typed-closed-workbook-question.png"));
                    if (auto *box = qobject_cast<QDialog *>(top)) box->reject();
                }
        });
        look.start();
        e.win.w.setGetDataTrustAsker(nullptr);   // (the real box)
        e.select(QStringLiteral("F1"));
        e.enter(QStringLiteral("=[prices.xlsx]Sheet1!A1*10"));   // (the real question box: closed by the timer, so this is a no)
        look.stop();
        QVERIFY(grabbed);
        QVERIFY(e.win.w.grab().save(shotDir + QStringLiteral("/typed-closed-workbook-refused.png")));
        e.key(Qt::Key_Escape);
        e.win.w.setGetDataTrustAsker([](const QStringList &, const QString &) { return true; });
        e.select(QStringLiteral("F1"));
        e.enter(QStringLiteral("=[prices.xlsx]Sheet1!A1*10"));
        QVERIFY(e.settle());
        QTRY_COMPARE(e.valueAt(QStringLiteral("F1")), QStringLiteral("n:70"));
        QVERIFY(e.win.w.grab().save(shotDir + QStringLiteral("/typed-closed-workbook-after-yes.png")));
        // the file the window saves (for the other suite to open)
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        QFile::remove(shotDir + QStringLiteral("/main-with-link.xlsx"));
        QVERIFY(QFile::copy(e.path, shotDir + QStringLiteral("/main-with-link.xlsx")));
        QVERIFY(QFile::copy(e.folder.dir.filePath(QStringLiteral("prices.xlsx")), shotDir + QStringLiteral("/prices.xlsx")) || QFileInfo::exists(shotDir + QStringLiteral("/prices.xlsx")));
    }

    // A copy kept for recovery is opened as unsaved work: it asks about no file its links name and reads none (the stored values show), whatever "update" the file or Options says; the status bar
    // says why.
    // (The same file opened the ordinary way does ask and read: theStartupChoiceDecidesWhatHappensWhenTheFileOpens.)
    void aRecoveredCopyReadsNoLinkedFile()
    {
        struct Reset {
            ~Reset()
            {
                trust::setLinkedFiles(trust::Choice::Ask);
                recovery::setRoot(QString());
            }
        } reset;
        QTemporaryDir root;
        QVERIFY(root.isValid());
        recovery::setRoot(root.path());
        recovery::setCopySuffix(QStringLiteral(".xlsx"));
        for (const trust::Choice choice : {trust::Choice::Ask, trust::Choice::Yes}) {
            trust::setLinkedFiles(choice);
            EditWindow o;
            const QString prices = o.folder.write(QStringLiteral("prices.xlsx"), bookOfSheets({{"A1=7", "A2=8", "A3=9"}}));
            QVERIFY(o.open(moreLinkBook(prices), QStringLiteral("links.xlsx")));
            QVERIFY(o.settle());
            o.select(QStringLiteral("F1"));
            o.enter(QStringLiteral("5"));
            QVERIFY(o.settle());
            QSignalSpy written(&o.win.w, &CrunchWindow::recoveryWritten);
            o.win.w.autoRecover();
            QTRY_VERIFY_WITH_TIMEOUT(written.count() > 0, 60000);
            jp::recovery::Recovered found;
            found.file = o.win.w.recoveryCopy();
            found.source = o.path;
            found.title = QStringLiteral("links");
            found.saved = QDateTime::currentDateTime();
            Window host;
            host.linksAnswer = true;   // (a yes is waiting: a question would be answered yes)
            QVERIFY(host.w.newBlank());
            QSignalSpy loaded(&host.w, &CrunchWindow::loadFinished);
            QString err;
            QVERIFY2(host.w.openRecovered(found, &err), qPrintable(err));
            QTRY_VERIFY_WITH_TIMEOUT(loaded.count() > 0, 60000);
            QTRY_VERIFY_WITH_TIMEOUT(!host.w.isCalculating(), 20000);
            // (the links of an opened file are looked at once its calculation is done: wait until that has happened, whatever it did, and count the acts before the words of the status bar)
            QTRY_VERIFY2_WITH_TIMEOUT(host.w.statusText().contains(QLatin1String("recovered copy")) || host.linksAsked > 0 || host.w.session()->externals()->fileTouches() > 0 || host.w.statusText().contains(QLatin1String("Links")), qPrintable(host.w.statusText()), 10000);
            QCOMPARE(actCounts(host.w.session(), host.linksAsked), QStringLiteral("asked=0 looks=0 touches=0 reads=0 remote=0 connections=0"));
            QVERIFY2(host.w.statusText().contains(QLatin1String("recovered copy")), qPrintable(host.w.statusText()));
            const std::optional<grid::Cell> cell = host.w.view()->sheet().cellAt(5, 0);
            QVERIFY(cell.has_value());
            QCOMPARE(host.w.view()->sheet().textOf(5, 0, *cell), QStringLiteral("6"));
            if (const QString shotDir = QString::fromLocal8Bit(qgetenv("JC_SHOT_DIR")); !shotDir.isEmpty() && choice == trust::Choice::Yes) {
                jp::applyUiTheme(1);
                host.w.show();
                host.w.resize(1000, 640);
                QVERIFY(QTest::qWaitForWindowExposed(&host.w));
                QVERIFY(host.w.grab().save(shotDir + QStringLiteral("/recovered-copy-links-not-read.png")));
                jp::applyUiTheme(0);
            }
            host.w.setAsker([](const QString &, const QString &) { return CrunchWindow::Answer::Discard; });
            o.win.w.setAsker([](const QString &, const QString &) { return CrunchWindow::Answer::Discard; });
        }
    }
    // Only a person's own typing may raise the question about a workbook that is not open: the cell entry and the data form. Every other route that puts text in a cell (a scenario's values, a form
    // control, a fix, a choice in a list, a word of the thesaurus) is refused, whatever else was said yes to before: no question, no look at a file, nothing opened, no connection.
    void aClosedWorkbookNamedByFileContentIsRefusedOnEveryOtherRoute_data()
    {
        QTest::addColumn<QString>("route");
        QTest::newRow("scenario shown") << QStringLiteral("scenario");
        QTest::newRow("form control") << QStringLiteral("control");
        QTest::newRow("fix, list choice, thesaurus, summary") << QStringLiteral("direct");
    }
    void aClosedWorkbookNamedByFileContentIsRefusedOnEveryOtherRoute()
    {
        ApprovalsReset reset;
        WebWatch web;
        QVERIFY(web.start());
        EditWindow e;
        const QString prices = e.folder.write(QStringLiteral("prices.xlsx"), bookOfSheets({{"A1=7", "A2=8", "A3=9"}}));
        QVERIFY(!prices.isEmpty());
        QVERIFY(e.open(bookOfSheets({{"A1=Name", "B1=Qty", "A2=Ann", "B2=5", "A3=Bo", "B3=6"}}), QStringLiteral("main.xlsx")));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        int asked = 0;
        QStringList shown;
        e.win.w.setGetDataTrustAsker([&](const QStringList &paths, const QString &) {
            ++asked;
            shown = paths;
            return true;   // (a yes is always waiting: a question would be answered yes)
        });
        const QString formula = QStringLiteral("=[prices.xlsx]Sheet1!A1*10");
        const QString none = QStringLiteral("asked=0 looks=0 touches=0 reads=0 remote=0 connections=0");
        int scenarios = 0;
        auto cellF1IsEmpty = [&] { return s->editText(0, 0, 5).isEmpty(); };
        // each route, the acts counted first and the words after
        QFETCH(QString, route);
        auto routes = [&](const QString &counts) {
            if (route == QLatin1String("scenario")) {
                // the Scenario Manager: a scenario's value is typed into the cell when it is shown
                QVERIFY(e.win.w.addScenario(QStringLiteral("Link%1").arg(++scenarios), QStringLiteral("F1"), QString(), {formula}));
                const bool scenarioShown = e.win.w.showScenario(int(s->scenariosOf(0).list.size()) - 1);
                QCOMPARE(actCounts(s, asked, &web), counts);
                QVERIFY(!scenarioShown);
            } else if (route == QLatin1String("control")) {
                // a form control that sets a cell
                crunch::ControlOperation op;
                op.setsCell = true;
                op.cellSheet = 0;
                op.row = 0;
                op.col = 5;
                op.text = formula;
                Q_EMIT e.win.w.objects()->controls()->operated(op);
                QVERIFY(e.settle());
                QCOMPARE(actCounts(s, asked, &web), counts);
            } else {
                // the other callers of the same call (the fix of Error Checking, a choice in a list, a word of the thesaurus, the values Goal Seek and the Summary try)
                const crunch::EditSession::Outcome o = s->type(0, 0, 5, formula, false);
                QCOMPARE(actCounts(s, asked, &web), counts);
                QVERIFY(!o.ok);
                QVERIFY2(o.problem.contains(QLatin1String("yourself")) && o.problem.contains(QLatin1String("Nothing was entered")), qPrintable(o.problem));
            }
            QVERIFY(cellF1IsEmpty());
            QCOMPARE(s->externals()->count(), counts == none ? 0 : 1);
        };
        routes(none);
        // a yes given at the ordinary entry: that one file, once
        e.select(QStringLiteral("F2"));
        e.enter(formula);
        QVERIFY(e.settle());
        QCOMPARE(asked, 1);
        QCOMPARE(QFileInfo(shown.first()).fileName(), QStringLiteral("prices.xlsx"));
        QTRY_COMPARE(e.valueAt(QStringLiteral("F2")), QStringLiteral("n:70"));
        const QString afterYes = actCounts(s, asked, &web);
        QVERIFY2(afterYes.startsWith(QLatin1String("asked=1 looks=1 touches=")) && afterYes.contains(QLatin1String(" reads=1 remote=0 connections=0")), qPrintable(afterYes));
        // ... and it is no wider on the other routes: they still ask nothing and look at nothing, though the file was said yes to for this window
        routes(afterYes);
        // ... nor wider at the entry: another file is asked about again, by its own path, and a no reads nothing of it
        e.folder.write(QStringLiteral("other.xlsx"), bookOfSheets({{"A1=1"}}));
        e.win.w.setGetDataTrustAsker([&](const QStringList &paths, const QString &) {
            ++asked;
            shown = paths;
            return false;
        });
        e.select(QStringLiteral("F3"));
        e.enter(QStringLiteral("=[other.xlsx]Sheet1!A1"));
        QCOMPARE(asked, 2);
        QCOMPARE(QFileInfo(shown.first()).fileName(), QStringLiteral("other.xlsx"));
        QCOMPARE(s->externals()->fileReads(), 1);
        QCOMPARE(s->externals()->count(), 1);
        e.key(Qt::Key_Escape);
    }

    // The data form is a person's own typing: a name of a workbook that is not open asks, and reads nothing before a yes; the yes is for that one file.
    void theDataFormAsksLikeTheEntryDoes()
    {
        ApprovalsReset reset;
        EditWindow e;
        e.folder.write(QStringLiteral("prices.xlsx"), bookOfSheets({{"A1=7", "A2=8", "A3=9"}}));
        QVERIFY(e.open(bookOfSheets({{"A1=Name", "B1=Qty", "A2=Ann", "B2=5", "A3=Bo", "B3=6"}}), QStringLiteral("main.xlsx")));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        int asked = 0;
        bool answer = false;
        QStringList shown;
        e.win.w.setGetDataTrustAsker([&](const QStringList &paths, const QString &) {
            ++asked;
            shown = paths;
            return answer;
        });
        crunch::DataForm f;
        QString why;
        QVERIFY2(f.open(s, 0, 1, 1, &why), qPrintable(why));
        // a no: nothing opened, nothing changed
        crunch::EditSession::Outcome o = f.change(0, {QStringLiteral("Ann"), QStringLiteral("=[prices.xlsx]Sheet1!A1*10")});
        QCOMPARE(actCounts(s, asked), QStringLiteral("asked=1 looks=1 touches=1 reads=0 remote=0 connections=0"));
        QVERIFY(!o.ok);
        QCOMPARE(s->editText(0, 1, 1), QStringLiteral("5"));
        QCOMPARE(QFileInfo(shown.first()).fileName(), QStringLiteral("prices.xlsx"));
        // a yes: the link, from that one place
        answer = true;
        o = f.change(0, {QStringLiteral("Ann"), QStringLiteral("=[prices.xlsx]Sheet1!A1*10")});
        QVERIFY2(o.ok, qPrintable(o.problem));
        QCOMPARE(asked, 2);
        QCOMPARE(s->externals()->fileReads(), 1);
        QCOMPARE(s->editText(0, 1, 1), QStringLiteral("=[1]Sheet1!A1*10"));
    }

    // What a typed workbook name is, told from its text alone (nothing is looked at): the forms of a drive letter, a mapped drive, a share, a device path, a long-path prefix, and slashes of both kinds mixed.
    // A mapped network drive (Z:\x) cannot be told from a local drive by its name, so it is a file on this computer to this function: it is looked at once, to show the person where it is, and read after a
    // yes like a local file (the question shows the path the system gives for it). The Windows run of the landing executes the Windows-only lines.
    void aTypedWorkbookNameIsClassifiedFromItsTextAlone()
    {
        using jp::office::sheet::classifyTypedBookName;
        using Kind = jp::office::sheet::TypedBookName::Kind;
        const QString base = QDir::cleanPath(QDir::tempPath());
        struct Case {
            QString name;
            Kind kind;
        };
        const std::vector<Case> cases = {
            {QString(), Kind::Nothing},
            {QStringLiteral("   "), Kind::Nothing},
            // the web, in every form that reaches it
            {QStringLiteral("http://127.0.0.1:1/x.xlsx"), Kind::Web},
            {QStringLiteral("HTTPS://example.invalid/x.xlsx"), Kind::Web},
            {QStringLiteral("ftp://example.invalid/x.xlsx"), Kind::Web},
            {QStringLiteral("\\\\host@SSL\\share\\x.xlsx"), Kind::Web},
            {QStringLiteral("\\\\host\\DavWWWRoot\\x.xlsx"), Kind::Web},
            // another computer: a share, with the slashes either way and mixed, a file: address with a host, the long form of a share
            {QStringLiteral("\\\\host\\share\\x.xlsx"), Kind::OtherComputer},
            {QStringLiteral("//host/share/x.xlsx"), Kind::OtherComputer},
            {QStringLiteral("\\\\host/share\\x.xlsx"), Kind::OtherComputer},
            {QStringLiteral("/\\host/share/x.xlsx"), Kind::OtherComputer},
            {QStringLiteral("\\/host\\share/x.xlsx"), Kind::OtherComputer},
            {QStringLiteral("file://host/share/x.xlsx"), Kind::OtherComputer},
            {QStringLiteral("\\\\?\\UNC\\host\\share\\x.xlsx"), Kind::OtherComputer},
            {QStringLiteral("//?/UNC/host/share/x.xlsx"), Kind::OtherComputer},
            // a name this program does not read: a long-path or device prefix (also of a drive), and a device name
            {QStringLiteral("\\\\?\\C:\\x\\b.xlsx"), Kind::NotRead},
            {QStringLiteral("\\\\.\\C:\\x\\b.xlsx"), Kind::NotRead},
            {QStringLiteral("//?/C:/x/b.xlsx"), Kind::NotRead},
            {QStringLiteral("\\\\.\\PhysicalDrive0"), Kind::NotRead},
            {QStringLiteral("CON.xlsx"), Kind::NotRead},
            {QStringLiteral("sub/NUL.xlsx"), Kind::NotRead},
            {QStringLiteral("sub\\com1.xlsx"), Kind::NotRead},
            {QStringLiteral("C:\\x\\LPT3.xlsx"), Kind::NotRead},
            // files on this computer, by name: a drive letter with either slash or both, a mapped drive (not told from a local one), a folder from the workbook's, and a bare name
            {QStringLiteral("C:\\x\\b.xlsx"), Kind::Local},
            {QStringLiteral("C:/x/b.xlsx"), Kind::Local},
            {QStringLiteral("c:\\x/y\\b.xlsx"), Kind::Local},
            {QStringLiteral("Z:\\share\\b.xlsx"), Kind::Local},
            {QStringLiteral("file:///C:/x/b.xlsx"), Kind::Local},
            {QStringLiteral("sub\\b.xlsx"), Kind::Local},
            {QStringLiteral("sub/b.xlsx"), Kind::Local},
            {QStringLiteral("..\\b.xlsx"), Kind::Local},
            {QStringLiteral("b.xlsx"), Kind::Local}};
        for (const Case &c : cases) {
            const jp::office::sheet::TypedBookName got = classifyTypedBookName(c.name, base);
            QVERIFY2(got.kind == c.kind, qPrintable(QStringLiteral("%1: kind %2, wanted %3").arg(c.name).arg(int(got.kind)).arg(int(c.kind))));
            QVERIFY2((got.kind == Kind::Local) == !got.path.isEmpty(), qPrintable(c.name));
        }
        // the path of a name beside the workbook is in its folder; a drive letter is a whole path only where there are drive letters
        QCOMPARE(classifyTypedBookName(QStringLiteral("b.xlsx"), base).path, QDir(base).filePath(QStringLiteral("b.xlsx")));
        QCOMPARE(classifyTypedBookName(QStringLiteral("sub\\b.xlsx"), base).kind, Kind::Local);
#ifdef Q_OS_WIN
        QCOMPARE(QDir::fromNativeSeparators(classifyTypedBookName(QStringLiteral("C:\\x/y\\b.xlsx"), base).path), QStringLiteral("C:/x/y/b.xlsx"));
        QCOMPARE(QDir::fromNativeSeparators(classifyTypedBookName(QStringLiteral("Z:\\share\\b.xlsx"), base).path), QStringLiteral("Z:/share/b.xlsx"));
        QCOMPARE(classifyTypedBookName(QStringLiteral("x.xlsx:stream"), base).kind, Kind::NotRead);
#else
        // (here "C:\x\b.xlsx" is a plain name with odd characters, found beside the workbook)
        QVERIFY(classifyTypedBookName(QStringLiteral("C:\\x\\b.xlsx"), base).path.startsWith(base));
#endif
        // nothing is looked at: the classification of a name does not count as a touch of any file (a look is made by lookUpFile, and counted)
        jp::office::sheet::ExternalBooks links;
        QCOMPARE(links.fileTouches(), 0);
        QVERIFY(links.lookUpFile(QDir(base).filePath(QStringLiteral("no-such-workbook-1f3a.xlsx"))).isEmpty());
        QCOMPARE(links.fileLookUps(), 1);
    }
    void probeUntouchedNotModified()
    {
        for (const bool answer : {false, true}) {
            SentBook sent;
            LinkRun r(sent.path, answer);
            qInfo("PROBE untouched answer=%d: asked=%d modified=%d a6=%s touches=%d", answer, r.asked, r.win.w.isModified(), qPrintable(r.a6()), r.touches());
        }
    }

    // After a save that added a link part, Edit Links lists the link and Update Values works on it, and a second save writes one part (not two) with the values.
    void aLinkMadeByTypingIsAfterTheSaveAnOrdinaryLink()
    {
        EditWindow other;
        const QString otherPath = other.folder.write(QStringLiteral("other.xlsx"), editBook());
        QVERIFY(other.win.open(otherPath));
        QVERIFY(other.settle());
        EditWindow e;
        QVERIFY(e.open(editBook(), QStringLiteral("main.xlsx")));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        e.select(QStringLiteral("F1"));
        e.enter(QStringLiteral("=SUM([other.xlsx]Sheet1!A1:A3)"));
        QVERIFY(e.settle());
        QTRY_COMPARE(e.valueAt(QStringLiteral("F1")), QStringLiteral("n:11.25"));
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        QCOMPARE(int(s->externalLinkSources().size()), 1);
        crunch::EditSession::ExternalUpdate done;
        QVERIFY(s->updateExternalValues(1, otherPath, &done).ok);
        QCOMPARE(done.updated, 1);
        QVERIFY(e.settle());
        QSignalSpy saved2(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved2), "the second save failed");
        QFile f(e.path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        Parts now;
        readZip(f.readAll(), now);
        int parts = 0;
        for (auto it = now.begin(); it != now.end(); ++it)
            if (it.key().startsWith(QLatin1String("xl/externalLinks/externalLink")) && it.key().endsWith(QLatin1String(".xml"))) ++parts;
        QCOMPARE(parts, 1);
        QCOMPARE(now.value(QStringLiteral("xl/workbook.xml")).count("<externalReference "), 1);
    }

    // Options > Security decides for a file whose Startup prompt the person has not set: "Update them" updates without asking, "Never" leaves the stored values, and "Ask" is what it always was.
    // A file that says "never" is left alone whatever is chosen, and a source on another computer is not touched, however loose the choice.
    void theTrustCenterChoiceDecidesWhenTheFileHasNoChoiceOfItsOwn()
    {
        struct Reset {
            ~Reset()
            {
                trust::setLinkedFiles(trust::Choice::Ask);
                trust::setOutsideStandIn({});
                trust::setOutsideFilesReadOnly(true);
            }
        } reset;
        auto opened = [](trust::Choice choice, const char *mode, bool network, int *asked, int *touches, QString *shown) {
            trust::setLinkedFiles(choice);
            EditWindow e;
            e.win.linksAnswer = true;
            e.folder.write(QStringLiteral("prices.xlsx"), bookOfSheets({{"A1=7", "A2=8", "A3=9"}}));
            QByteArray book = moreLinkBook();
            if (mode) book = repack(book, [&](Parts &p) { p[QStringLiteral("xl/workbook.xml")].replace("<sheets>", QByteArray("<workbookPr updateLinks=\"") + mode + "\"/><sheets>"); });
            if (network) book = repack(book, [](Parts &p) { p[QStringLiteral("xl/externalLinks/_rels/externalLink1.xml.rels")].replace("prices.xlsx", "\\\\host\\share\\prices.xlsx"); });
            const bool ok = e.open(book, QStringLiteral("links.xlsx")) && e.settle();
            QCoreApplication::processEvents();
            QCoreApplication::processEvents();
            const bool fileNever = mode && std::strcmp(mode, "never") == 0;
            if (ok && !network && choice != trust::Choice::Never && !fileNever) QTRY_COMPARE_WITH_TIMEOUT(e.win.linksAsked, 1, 10000);
            if (ok && !network && choice != trust::Choice::Never && !fileNever) QTRY_COMPARE_WITH_TIMEOUT(e.shownAt(QStringLiteral("A6")), QStringLiteral("24"), 10000);
            e.settle();
            *asked = e.win.linksAsked;
            *touches = ok ? e.win.w.session()->externals()->fileTouches() : -1;
            *shown = ok ? e.shownAt(QStringLiteral("A6")) : QStringLiteral("not opened");
        };
        int asked = -1, touches = -1;
        QString shown;
        opened(trust::Choice::Ask, nullptr, false, &asked, &touches, &shown);   // (as it always was: asked, and the answer here is yes)
        QCOMPARE(asked, 1);
        QCOMPARE(shown, QStringLiteral("24"));
        opened(trust::Choice::Yes, nullptr, false, &asked, &touches, &shown);   // (a workbook this person has not approved for that file is asked about, whatever is chosen: see the remembered approvals tests)
        QCOMPARE(asked, 1);
        QCOMPARE(shown, QStringLiteral("24"));
        opened(trust::Choice::Never, nullptr, false, &asked, &touches, &shown);
        QCOMPARE(asked, 0);
        QCOMPARE(shown, QStringLiteral("6"));
        opened(trust::Choice::Yes, "never", false, &asked, &touches, &shown);   // (the file's own "never" holds)
        QCOMPARE(asked, 0);
        QCOMPARE(shown, QStringLiteral("6"));
        opened(trust::Choice::Yes, nullptr, true, &asked, &touches, &shown);   // (another computer: never read)
        QCOMPARE(asked, 0);
        QCOMPARE(touches, 0);
        QCOMPARE(shown, QStringLiteral("6"));
        // (a device name is never opened either, at the loosest choice)
        {
            trust::setLinkedFiles(trust::Choice::Yes);
            EditWindow e;
            e.folder.write(QStringLiteral("prices.xlsx"), bookOfSheets({{"A1=7", "A2=8", "A3=9"}}));
            const QByteArray book = repack(moreLinkBook(), [](Parts &p) { p[QStringLiteral("xl/externalLinks/_rels/externalLink1.xml.rels")].replace("prices.xlsx", "CON.xlsx"); });
            QVERIFY(e.open(book, QStringLiteral("links.xlsx")));
            QVERIFY(e.settle());
            QCoreApplication::processEvents();
            QVERIFY(e.settle());
            QCOMPARE(e.win.w.session()->externals()->fileTouches(), 0);
            QCOMPARE(e.shownAt(QStringLiteral("A6")), QStringLiteral("6"));
            const std::vector<crunch::EditSession::ExternalSource> sources = e.win.w.session()->externalLinkSources(false);
            QCOMPARE(int(sources.size()), 1);
            QVERIFY(sources[0].network);   // (held back like a file on another computer)
        }
    }

    // Options > Security "Update them" updates without asking only for a workbook and a file this person has already approved together: a workbook sent by someone is asked about, and Don't Read reads nothing.
    void updateThemStillAsksForAWorkbookThatWasNeverApproved()
    {
        const ApprovalsReset reset;
        trust::setLinkedFiles(trust::Choice::Yes);
        SentBook sent;
        LinkRun r(sent.path, false);
        QVERIFY(r.opened);
        QCOMPARE(r.asked, 1);
        QCOMPARE(r.paths, QStringList{QFileInfo(sent.folder.dir.filePath(QStringLiteral("prices.xlsx"))).canonicalFilePath()});   // (the whole path, as it will be opened)
        QCOMPARE(r.a6(), QStringLiteral("6"));
        QCOMPARE(r.touches(), 0);
        QCOMPARE(trust::approvalCount(), 0);   // (a no remembers nothing)
    }

    // A yes is remembered for the pair: opened again with "Update them" nothing is asked and the file is read; with "Ask me first" the box shows every time, and a yes there keeps the one pair.
    void anApprovalIsRememberedForUpdateThemAndAskMeFirstKeepsAsking()
    {
        const ApprovalsReset reset;
        trust::setLinkedFiles(trust::Choice::Yes);
        SentBook sent;
        {
            LinkRun first(sent.path, true);
            QCOMPARE(first.asked, 1);
            QTRY_COMPARE_WITH_TIMEOUT(first.a6(), QStringLiteral("24"), 10000);
        }
        QCOMPARE(trust::approvalCount(), 1);
        {
            LinkRun again(sent.path, false);   // (a no is waiting here: a question would be answered no)
            QTRY_COMPARE_WITH_TIMEOUT(again.a6(), QStringLiteral("24"), 10000);
            QCOMPARE(again.asked, 0);
        }
        trust::setLinkedFiles(trust::Choice::Ask);
        for (int time = 0; time < 2; ++time) {
            LinkRun asks(sent.path, time == 1);
            QCOMPARE(asks.asked, 1);
            if (time == 1) QTRY_COMPARE_WITH_TIMEOUT(asks.a6(), QStringLiteral("24"), 10000);
            else QCOMPARE(asks.a6(), QStringLiteral("6"));
        }
        QCOMPARE(trust::approvalCount(), 1);
        trust::setLinkedFiles(trust::Choice::Yes);
        trust::forgetApprovals();   // (Forget All: the next open asks again)
        LinkRun forgotten(sent.path, false);
        QCOMPARE(forgotten.asked, 1);
        QCOMPARE(forgotten.a6(), QStringLiteral("6"));
    }

    // A pair that an earlier version kept, under its own names for the workbook and the file (the toolkit's canonical names), still counts for an ordinary local file: no new question. A pair kept for another file
    // does not count for this one.
    void anApprovalKeptUnderTheEarlierNamesStillCounts()
    {
        const ApprovalsReset reset;
        trust::setLinkedFiles(trust::Choice::Yes);
        SentBook sent;
        const QString earlierBook = QFileInfo(sent.path).canonicalFilePath();
        const QString earlierFile = QFileInfo(sent.folder.dir.filePath(QStringLiteral("prices.xlsx"))).canonicalFilePath();
        trust::rememberRead(earlierBook, earlierFile);
        {
            LinkRun r(sent.path, false);   // (a no is waiting here: a question would be answered no)
            QCOMPARE(r.asked, 0);
            QTRY_COMPARE_WITH_TIMEOUT(r.a6(), QStringLiteral("24"), 10000);
        }
        trust::forgetApprovals();
        sent.folder.write(QStringLiteral("other.xlsx"), bookOfSheets({{"A1=1"}}));
        trust::rememberRead(earlierBook, QFileInfo(sent.folder.dir.filePath(QStringLiteral("other.xlsx"))).canonicalFilePath());
        LinkRun other(sent.path, false);
        QCOMPARE(other.asked, 1);
        QCOMPARE(other.a6(), QStringLiteral("6"));
    }

    // The approval is for this workbook at this place: moved or renamed it asks again.
    void aMovedOrRenamedWorkbookAsksAgain()
    {
        const ApprovalsReset reset;
        trust::setLinkedFiles(trust::Choice::Yes);
        SentBook sent;
        {
            LinkRun first(sent.path, true);
            QCOMPARE(first.asked, 1);
        }
        const QString renamed = sent.folder.write(QStringLiteral("renamed.xlsx"), moreLinkBook());
        LinkRun r(renamed, false);
        QCOMPARE(r.asked, 1);
        QCOMPARE(r.a6(), QStringLiteral("6"));
        LinkRun same(sent.path, false);   // (the one that was approved still reads)
        QTRY_COMPARE_WITH_TIMEOUT(same.a6(), QStringLiteral("24"), 10000);
        QCOMPARE(same.asked, 0);
    }

    // The approval is for the file that was named: the same workbook edited to name another file asks about that one.
    void aWorkbookEditedToNameAnotherFileAsksForIt()
    {
        const ApprovalsReset reset;
        trust::setLinkedFiles(trust::Choice::Yes);
        SentBook sent;
        {
            LinkRun first(sent.path, true);
            QCOMPARE(first.asked, 1);
        }
        sent.folder.write(QStringLiteral("secret.xlsx"), bookOfSheets({{"A1=100", "A2=200", "A3=300"}}));
        sent.folder.write(QStringLiteral("links.xlsx"), repack(moreLinkBook(), [](Parts &p) { p[QStringLiteral("xl/externalLinks/_rels/externalLink1.xml.rels")].replace("prices.xlsx", "secret.xlsx"); }));
        {
            LinkRun r(sent.path, false);
            QCOMPARE(r.asked, 1);
            QCOMPARE(r.paths.size(), 1);
            QVERIFY2(r.paths.first().endsWith(QLatin1String("secret.xlsx")), qPrintable(r.paths.first()));
            QCOMPARE(r.a6(), QStringLiteral("6"));
            QCOMPARE(r.touches(), 0);
        }
        LinkRun yes(sent.path, true);   // (and a yes for it reads it)
        QTRY_COMPARE_WITH_TIMEOUT(yes.a6(), QStringLiteral("600"), 10000);
    }

    // The approval is for the file as the system names it: a file that is replaced by a link to another file has another name, so it asks again.
    void aFileReplacedByALinkToAnotherFileAsksAgain()
    {
        const ApprovalsReset reset;
        trust::setLinkedFiles(trust::Choice::Yes);
        SentBook sent;
        {
            LinkRun first(sent.path, true);
            QCOMPARE(first.asked, 1);
        }
        const QString elsewhere = sent.folder.write(QStringLiteral("elsewhere.xlsx"), bookOfSheets({{"A1=1", "A2=2", "A3=3"}}));
        const QString named = sent.folder.dir.filePath(QStringLiteral("prices.xlsx"));
        QVERIFY(QFile::remove(named));
        if (!filelinks::makeLink(elsewhere, named, false)) QSKIP("this system can't make a symbolic link here");
        if (QFileInfo(named).canonicalFilePath() != QFileInfo(elsewhere).canonicalFilePath()) QSKIP("this system does not follow the link");
        LinkRun r(sent.path, false);
        QCOMPARE(r.asked, 1);
        QCOMPARE(r.paths, QStringList{QFileInfo(elsewhere).canonicalFilePath()});
        QCOMPARE(r.a6(), QStringLiteral("6"));
        QCOMPARE(r.touches(), 0);
    }

    // "Never update them" reads nothing and shows nothing, whatever was approved before.
    void neverReadsNothingAndShowsNothing()
    {
        const ApprovalsReset reset;
        trust::setLinkedFiles(trust::Choice::Yes);
        SentBook sent;
        {
            LinkRun first(sent.path, true);
            QCOMPARE(first.asked, 1);
        }
        trust::setLinkedFiles(trust::Choice::Never);
        LinkRun r(sent.path, true);
        QCOMPARE(r.asked, 0);
        QCOMPARE(r.a6(), QStringLiteral("6"));
        QCOMPARE(r.touches(), 0);
    }

    // The store holds at most kMostApprovals pairs and drops the one used longest ago, and a window still asks, remembers, and reads at the limit.
    void theStoreAtItsLimitDropsTheOldestAndStillWorks()
    {
        const ApprovalsReset reset;
        trust::setLinkedFiles(trust::Choice::Yes);
        for (int i = 0; i < trust::kMostApprovals; ++i) trust::rememberRead(QStringLiteral("/b/%1").arg(i), QStringLiteral("/f/%1").arg(i));
        QCOMPARE(trust::approvalCount(), trust::kMostApprovals);
        QVERIFY(trust::readApproved(QStringLiteral("/b/0"), QStringLiteral("/f/0")));   // (used now, so it is the newest)
        SentBook sent;
        {
            LinkRun first(sent.path, true);
            QCOMPARE(first.asked, 1);
        }
        QCOMPARE(trust::approvalCount(), trust::kMostApprovals);
        QVERIFY(!trust::readApproved(QStringLiteral("/b/1"), QStringLiteral("/f/1")));   // (the one used longest ago went)
        QVERIFY(trust::readApproved(QStringLiteral("/b/0"), QStringLiteral("/f/0")));
        LinkRun again(sent.path, false);
        QTRY_COMPARE_WITH_TIMEOUT(again.a6(), QStringLiteral("24"), 10000);
        QCOMPARE(again.asked, 0);
    }

    // Forget All (Options > Security) is heard by every open window: each asks again, though it was told yes a moment before.
    void forgetAllMakesEveryOpenWindowAskAgain()
    {
        const ApprovalsReset reset;
        QueryBook book;
        QVERIFY(book.make());
        QueryWindow one, two;
        QVERIFY(one.open(book.e.copyOfFile()));
        QVERIFY(two.open(book.e.copyOfFile()));
        one.refresh();
        two.refresh();
        QCOMPARE(one.asked, 1);
        QCOMPARE(two.asked, 1);
        one.refresh();   // (the yes is kept in the window: no second question)
        two.refresh();
        QCOMPARE(one.asked, 1);
        QCOMPARE(two.asked, 1);
        QCOMPARE(int(one.reads), 2);
        trust::forgetApprovals();
        one.refresh();
        two.refresh();
        QCOMPARE(one.asked, 2);
        QCOMPARE(two.asked, 2);
        QCOMPARE(int(one.reads), 3);
        QCOMPARE(int(two.reads), 3);
        one.refresh();
        QCOMPARE(one.asked, 2);   // (and a new yes is kept again)
    }

    // "Ask me first" asks each time a workbook is opened and once for a file after that; "Never update them" reads and asks nothing at open, a Refresh the person clicks asks, and after a yes the same file is not asked about again in that window.
    void askFirstAndNeverKeepAYesForTheWindowOnly()
    {
        QueryBook book;
        QVERIFY(book.make());
        for (const trust::Choice choice : {trust::Choice::Ask, trust::Choice::Never}) {
            const ApprovalsReset reset;
            trust::setLinkedFiles(choice);
            {
                QueryWindow w;
                QVERIFY(w.open(book.e.copyOfFile()));
                QCOMPARE(w.asked, 0);   // (opening reads and asks nothing for a query)
                QCOMPARE(int(w.reads), 0);
                w.refresh();
                QCOMPARE(w.asked, 1);
                QCOMPARE(int(w.reads), 1);
                w.refresh();
                w.refresh();
                QCOMPARE(w.asked, 1);
                QCOMPARE(int(w.reads), 3);
            }
            QueryWindow again;   // (a window opened later has no yes: it asks once more)
            QVERIFY(again.open(book.e.copyOfFile()));
            QCOMPARE(again.asked, 0);
            again.refresh();
            QCOMPARE(again.asked, 1);
        }
    }

    // A query whose path is empty, only spaces, ".", or a folder is never read and never approved: no question is put, nothing is remembered, and nothing is kept for the window.
    void aQueryWithNoFileIsNeverReadOrApproved()
    {
        const ApprovalsReset reset;
        QCOMPARE(office::sheet::dataReadablePath(QString()), QString());
        QCOMPARE(office::sheet::dataReadablePath(QStringLiteral("   ")), QString());
        QCOMPARE(office::sheet::dataReadablePath(QStringLiteral(".")), QString());
        QVERIFY(!trust::readApproved(QString(), QStringLiteral("/f")));
        trust::rememberRead(QString(), QStringLiteral("/f"));
        trust::rememberRead(QStringLiteral("/b"), QString());
        trust::rememberRead(QStringLiteral("  "), QStringLiteral("/f"));
        QCOMPARE(trust::approvalCount(), 0);
        for (const trust::Choice choice : {trust::Choice::Ask, trust::Choice::Yes}) {
            trust::setLinkedFiles(choice);
            QueryBook book;
            QVERIFY(book.make());
            int n = 0;
            for (const QString &path : {QString(), QStringLiteral("   "), QStringLiteral("."), book.e.folder.dir.path()}) {
                const QString copy = book.withPath(QStringLiteral("odd%1.xlsx").arg(++n), path);
                QVERIFY(!copy.isEmpty());
                QueryWindow w;
                QVERIFY(w.open(copy));
                w.refresh();
                QVERIFY2(w.asked == 0, qPrintable(QStringLiteral("asked for: ") + path));
                QCOMPARE(int(w.reads), 0);
                QCOMPARE(trust::approvalCount(), 0);
            }
        }
    }

    // Nothing in a workbook can add an approval or change the option: a property named like the settings, a defined name, and a part with the store's own text change neither, and the box still shows.
    void aWorkbooksOwnContentCannotApproveItsFiles()
    {
        const ApprovalsReset reset;
        trust::setLinkedFiles(trust::Choice::Yes);
        Folder folder;
        folder.write(QStringLiteral("prices.xlsx"), bookOfSheets({{"A1=7", "A2=8", "A3=9"}}));
        const QString path = folder.dir.filePath(QStringLiteral("links.xlsx"));
        const QString file = QFileInfo(folder.dir.filePath(QStringLiteral("prices.xlsx"))).canonicalFilePath();
        trust::rememberRead(office::sheet::dataReadablePath(path), file);   // (this person's real entry and key, copied into the workbook as a sender could never do)
        const QString entry = Settings::get().value(QStringLiteral("trust/approvals")).toStringList().value(0);
        const QString key = Settings::get().value(QStringLiteral("trust/approvalKey")).toString();
        QVERIFY(!entry.isEmpty() && !key.isEmpty());
        trust::forgetApprovals();
        const QString option = QStringLiteral("trust/linkedFiles/") + appInfo().fileName;
        const QByteArray book = repack(moreLinkBook(), [&](Parts &p) {
            addType(p, QStringLiteral("docProps/custom.xml"), QStringLiteral("application/vnd.openxmlformats-officedocument.custom-properties+xml"));
            p[QStringLiteral("docProps/custom.xml")] = "<Properties xmlns=\"http://schemas.openxmlformats.org/officeDocument/2006/custom-properties\"><property fmtid=\"{D5CDD505-2E9C-101B-9397-08002B2CF9AE}\" pid=\"2\" name=\"trust/approvals\"><lpwstr>"
                + entry.toUtf8() + "</lpwstr></property><property fmtid=\"{D5CDD505-2E9C-101B-9397-08002B2CF9AE}\" pid=\"3\" name=\"" + option.toUtf8() + "\"><lpwstr>yes</lpwstr></property></Properties>";
            relate(p, QStringLiteral("_rels/.rels"), QStringLiteral("rIdCp"), QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/custom-properties"), QStringLiteral("docProps/custom.xml"));
            p[QStringLiteral("xl/workbook.xml")].replace("</externalReferences>", "</externalReferences><definedNames><definedName name=\"trust_approvals\">Prices!$A$1</definedName></definedNames>");
            addType(p, QStringLiteral("customXml/item1.xml"), QStringLiteral("application/xml"));
            p[QStringLiteral("customXml/item1.xml")] = "<store><trust-approvals>" + entry.toUtf8() + "</trust-approvals><trust-approvalKey>" + key.toUtf8() + "</trust-approvalKey><trust-linkedFiles>yes</trust-linkedFiles></store>";
        });
        QVERIFY(!folder.write(QStringLiteral("links.xlsx"), book).isEmpty());
        for (const trust::Choice choice : {trust::Choice::Yes, trust::Choice::Ask}) {
            trust::setLinkedFiles(choice);
            LinkRun r(path, false);
            QVERIFY(r.opened);
            QCOMPARE(r.asked, 1);   // (the box still shows)
            QCOMPARE(r.a6(), QStringLiteral("6"));
            QCOMPARE(r.touches(), 0);
            QCOMPARE(trust::approvalCount(), 0);
            QVERIFY(Settings::get().value(QStringLiteral("trust/approvals")).toStringList().isEmpty());
            QCOMPARE(Settings::get().value(QStringLiteral("trust/approvalKey")).toString(), key);
            QCOMPARE(trust::linkedFiles(), choice);
            QCOMPARE(Settings::get().value(option).toString(), choice == trust::Choice::Yes ? QStringLiteral("yes") : QStringLiteral("ask"));
        }
    }

    // A workbook from the internet or another computer opens for reading first, unless Options > Security says to open it as any other.
    void aWorkbookFromOutsideOpensForReadingFirst()
    {
        struct Reset {
            ~Reset()
            {
                trust::setOutsideStandIn({});
                trust::setOutsideFilesReadOnly(true);
            }
        } reset;
        EditWindow first;
        const QString path = first.folder.write(QStringLiteral("down.xlsx"), moreLinkBook());
        trust::setOutsideStandIn([&](const QString &p) { return p == path; });
        QVERIFY(first.win.open(path));
        QVERIFY(first.win.w.isReadOnly());
        trust::setOutsideFilesReadOnly(false);
        EditWindow second;
        const QString again = second.folder.write(QStringLiteral("down.xlsx"), moreLinkBook());
        trust::setOutsideStandIn([&](const QString &p) { return p == again; });
        QVERIFY(second.win.open(again));
        QVERIFY(!second.win.w.isReadOnly());
    }

    // A downloaded file of plain text (.csv, .tsv, .txt) opens for changes with no bar; a downloaded workbook is still held, and so is one with a text name, since a file is read by what is in it.
    void aDownloadedFileOfPlainTextOpensForChanges()
    {
        struct Reset {
            ~Reset() { trust::setOutsideStandIn({}); }
        } reset;
        trust::setOutsideStandIn([](const QString &) { return true; });   // (everything here was downloaded)
        const QByteArray text = "Title\n=1+1,b\n3,4\n";
        for (const QString &name : {QStringLiteral("a.csv"), QStringLiteral("b.tsv"), QStringLiteral("c.txt"), QStringLiteral("D.CSV")}) {
            EditWindow w;
            QVERIFY2(w.win.open(w.folder.write(name, text)), qPrintable(name));
            QVERIFY2(!w.win.w.isReadOnly(), qPrintable(name));
            QVERIFY2(!readonlybar::barOf(&w.win.w), qPrintable(name));
        }
        for (const QString &name : {QStringLiteral("book.xlsx"), QStringLiteral("renamed.csv"), QStringLiteral("renamed.txt")}) {
            EditWindow w;
            QVERIFY2(w.win.open(w.folder.write(name, moreLinkBook())), qPrintable(name));
            QVERIFY2(w.win.w.isReadOnly(), qPrintable(name));
            readonlybar::checkBarSays(&w.win.w, AppWindow::ReadOnlyWhy::Outside, true);
        }
    }

    // A downloaded file that this program does not read as delimited text is held back whatever it is called: the reader decides, so a package, an old workbook stream, a flat spreadsheet, rich text, or markup
    // behind a text beginning (or a mark, or blank space) keeps the hold under every one of the three names.
    void aDownloadedFileThatIsNotReadAsTextIsHeldWhateverItIsCalled()
    {
        struct Reset {
            ~Reset() { trust::setOutsideStandIn({}); }
        } reset;
        trust::setOutsideStandIn([](const QString &) { return true; });   // (everything here was downloaded)
        for (const heldtext::Case &c : heldtext::notPlainText(moreLinkBook()))
            for (const QString &name : heldtext::names()) {
                const QByteArray label = (c.what + QStringLiteral(" named ") + name).toUtf8();
                EditWindow w;
                QSignalSpy loaded(&w.win.w, &CrunchWindow::loadFinished);
                QVERIFY2(w.win.w.openFile(w.folder.write(name, c.bytes)), label.constData());
                QVERIFY2(w.win.w.isReadOnly(), label.constData());
                QVERIFY2(readonlybar::barOf(&w.win.w), label.constData());
                QTRY_VERIFY2_WITH_TIMEOUT(loaded.count() > 0, label.constData(), 60000);
            }
    }

    // Text of values or words, as a downloaded .csv, .tsv, or .txt in any of the codings, opens for changes with no bar: it is the reader of text that read it.
    void aDownloadedTextFileOpensForChangesInEveryCoding()
    {
        struct Reset {
            ~Reset() { trust::setOutsideStandIn({}); }
        } reset;
        trust::setOutsideStandIn([](const QString &) { return true; });
        for (const heldtext::Case &c : heldtext::plainTexts())
            for (const QString &name : heldtext::names()) {
                const QByteArray label = (c.what + QStringLiteral(" named ") + name).toUtf8();
                EditWindow w;
                QVERIFY2(w.open(c.bytes, name), label.constData());
                QVERIFY2(!w.win.w.isReadOnly(), label.constData());
                QVERIFY2(!readonlybar::barOf(&w.win.w), label.constData());
                QVERIFY2(w.shownAt(QStringLiteral("A1")).startsWith(QStringLiteral("name")), label.constData());
            }
    }

    // A person who ticks Read formulas for a downloaded text file asks for its formulas to act: that file is held. The tick is for that file only: the next file's window starts with it off, and opens for changes.
    void aDownloadedTextFileIsHeldWhenReadFormulasIsTicked()
    {
        struct Reset {
            ~Reset() { trust::setOutsideStandIn({}); }
        } reset;
        trust::setOutsideStandIn([](const QString &) { return true; });
        for (const bool ticked : {true, false, false}) {
            EditWindow w;
            w.win.w.setPromptForText(true);
            w.win.w.anchorHooks().textImportAsker = [ticked](TextImportRequest *r) {
                if (ticked) r->choices.readFormulas = true;
                return true;
            };
            QVERIFY(w.open("f,g\n=1+1,1\n", QStringLiteral("f.csv")));
            QCOMPARE(w.win.w.isReadOnly(), ticked);
            QCOMPARE(bool(readonlybar::barOf(&w.win.w)), ticked);
            QCOMPARE(w.shownAt(QStringLiteral("A2")), ticked ? QStringLiteral("2") : QStringLiteral("=1+1"));
        }
    }

    // The bar of a workbook held back has Enable Editing: that file only, for the session.
    void enableEditingOpensThatWorkbookForChangesAndOnlyThatOne()
    {
        struct Reset {
            ~Reset() { trust::setOutsideStandIn({}); }
        } reset;
        EditWindow first;
        const QString a = first.folder.write(QStringLiteral("a.xlsx"), moreLinkBook()), b = first.folder.write(QStringLiteral("b.xlsx"), moreLinkBook());
        trust::setOutsideStandIn([&](const QString &p) { return p == a || p == b; });
        QVERIFY(first.win.open(a));
        QVERIFY(first.win.w.isReadOnly());
        auto *enable = first.win.w.findChild<QPushButton *>(QStringLiteral("enableEditing"));
        QVERIFY2(enable, "the held-back bar has no Enable Editing button");
        enable->click();
        QVERIFY(!first.win.w.isReadOnly());
        QTRY_VERIFY(!first.win.w.findChild<QWidget *>(QStringLiteral("heldBackBar")));
        // (a file open in a window is brought forward, not opened again: what is asked is how it would open)
        QVERIFY(trust::editingAllowed(a));
        QCOMPARE(trust::openHowFor(a, OpenHow::Normal), OpenHow::Normal);
        QCOMPARE(trust::openHowFor(b, OpenHow::Normal), OpenHow::ReadOnly);
    }

    // A workbook open for reading only has a bar across the top that says why, with Save a Copy; a workbook that is not has none; the bar goes when the workbook can be changed.
    void aWorkbookOpenForReadingOnlyHasABarThatSaysWhy()
    {
        struct Reset {
            ~Reset() { trust::setOutsideStandIn({}); }
        } reset;
        using Why = AppWindow::ReadOnlyWhy;
        readonlybar::checkSentencesAreOwn();
        EditWindow plain;
        const QString p = plain.folder.write(QStringLiteral("plain.xlsx"), moreLinkBook());
        QVERIFY(plain.win.open(p));
        QVERIFY(!plain.win.w.isReadOnly());
        QVERIFY(!readonlybar::barOf(&plain.win.w));
        EditWindow chosen;
        const QString c = chosen.folder.write(QStringLiteral("chosen.xlsx"), moreLinkBook());
        {
            readonlybar::AlertCount opened;
            QVERIFY(chosen.win.open(c, OpenHow::ReadOnly));
            QCOMPARE(opened.alerts, 1);   // (said once when the document opens)
        }
        readonlybar::checkBarSays(&chosen.win.w, Why::Chosen, false);
        readonlybar::checkBarLook(&chosen.win.w);
        readonlybar::checkAnnouncedOnce(&chosen.win.w, Why::Chosen);
        // (the status line is still there for a refused change)
        chosen.win.w.refuseReadOnlyChange();
        QVERIFY(!chosen.win.w.statusBar()->currentMessage().isEmpty());
        chosen.win.w.setReadOnlyWhy(Why::Final);
        readonlybar::checkBarSays(&chosen.win.w, Why::Final, false);
        chosen.win.w.setReadOnlyWhy(Why::ByChoice);
        readonlybar::checkBarSays(&chosen.win.w, Why::ByChoice, false);
        chosen.win.w.setReadOnlyWhy(Why::SecondView);
        readonlybar::checkBarSays(&chosen.win.w, Why::SecondView, false);
        chosen.win.w.setReadOnly(false);
        readonlybar::checkBarGone(&chosen.win.w);
        EditWindow held;
        const QString h = held.folder.write(QStringLiteral("held.xlsx"), moreLinkBook());
        trust::setOutsideStandIn([&](const QString &q) { return q == h; });
        QVERIFY(held.win.open(h));
        readonlybar::checkBarSays(&held.win.w, Why::Outside, true);
    }

    // Pictures of the bar, light and dark (a developer tool: nothing is checked without JO_SHOT_DIR).
    void grabTheReadOnlyBar()
    {
        EditWindow e;
        const QString p = e.folder.write(QStringLiteral("shot.xlsx"), moreLinkBook());
        QVERIFY(e.win.open(p, OpenHow::ReadOnly));
        e.win.w.resize(1100, 700);
        e.win.w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&e.win.w));
        const QString shots = qEnvironmentVariable("JO_SHOT_DIR");
        if (shots.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        readonlybar::shootAll(&e.win.w, shots, QStringLiteral("crunch"), jp::AppWindow::ReadOnlyWhy::ByChoice);
        // The download reason, with its Enable Editing button.
        EditWindow held;
        const QString h = held.folder.write(QStringLiteral("held.xlsx"), moreLinkBook());
        trust::setOutsideStandIn([&](const QString &q) { return q == h; });
        struct Reset {
            ~Reset() { trust::setOutsideStandIn({}); }
        } reset;
        QVERIFY(held.win.open(h));
        held.win.w.resize(1100, 700);
        held.win.w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&held.win.w));
        readonlybar::shoot(&held.win.w, shots, QStringLiteral("crunch-download"));
    }

    // A link whose target is on another computer is neither asked about nor read when the file opens (the question is asked from the link parts alone), "update" leaves it, and Edit Links says it was not read.
    void aSourceOnAnotherComputerIsNotTouchedWhenTheFileOpens()
    {
        EditWindow e;
        e.win.linksAnswer = true;
        int touchedAtAsk = -1;
        e.win.onLinksAsked = [&] { touchedAtAsk = e.win.w.session()->externals()->fileTouches(); };
        const QByteArray book = repack(moreLinkBook(), [](Parts &p) { p[QStringLiteral("xl/externalLinks/_rels/externalLink1.xml.rels")].replace("prices.xlsx", "\\\\host\\share\\prices.xlsx"); });
        QVERIFY(e.open(book, QStringLiteral("links.xlsx")));
        QVERIFY(e.settle());
        QVERIFY(e.settle());
        QCOMPARE(e.win.linksAsked, 0);   // (nothing on this computer to read: nothing to ask about)
        QCOMPARE(touchedAtAsk, -1);
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.session()->externals()->fileTouches(), 0);   // (not after the answer either)
        QCOMPARE(e.shownAt(QStringLiteral("A6")), QStringLiteral("6"));
        const std::vector<crunch::EditSession::ExternalSource> sources = e.win.w.session()->externalLinkSources(false);
        QCOMPARE(int(sources.size()), 1);
        QVERIFY(sources[0].network);
        QVERIFY(!sources[0].local);
        EditLinksDialog d(e.win.w.session(), e.folder.dir.path());
        QVERIFY2(d.table()->item(0, 2)->text().startsWith(QLatin1String("Not read: on another computer")), qPrintable(d.table()->item(0, 2)->text()));
        QCOMPARE(e.win.w.session()->externals()->fileTouches(), 0);
    }

    // A link to a workbook at a web address is never fetched: whatever way it is written, opening the file, Update Links at open with every choice set to "update", Edit Links (Update Values, check status, Change Source), and
    // a save make no connection, touch no file, and ask nothing; the stored values are shown; and the link is written back as the file had it.
    void aLinkToAWebAddressIsNeverFetched()
    {
        struct Reset {
            ~Reset() { trust::setLinkedFiles(trust::Choice::Ask); }
        } reset;
        trust::setLinkedFiles(trust::Choice::Yes);
        WebWatch watch;
        QVERIFY(watch.start());
        for (const QString &address : watch.addresses()) {
            const QByteArray book = moreLinkBook(address);
            EditWindow e;
            e.win.linksAnswer = true;
            QVERIFY(e.open(book, QStringLiteral("links.xlsx")));
            QVERIFY(e.settle());
            WebWatch::settle();
            crunch::EditSession *session = e.win.w.session();
            const std::vector<crunch::EditSession::ExternalSource> sources = session->externalLinkSources();
            QCOMPARE(int(sources.size()), 1);
            QVERIFY2(sources[0].web, qPrintable(address));
            QVERIFY2(!sources[0].local && !sources[0].network, qPrintable(address));
            QCOMPARE(e.win.linksAsked, 0);   // (nothing on this computer to read: nothing is asked)
            // the values the file stored are shown, and an edit elsewhere keeps them
            QCOMPARE(e.shownAt(QStringLiteral("A5")), QStringLiteral("84"));
            QCOMPARE(e.shownAt(QStringLiteral("A6")), QStringLiteral("6"));
            // the book itself, with the network allowed, live, and every link set to update: no file is touched or read
            {
                jp::office::sheet::ExternalBooks books;
                const int n = books.addLink(address, {QStringLiteral("Sheet1")});
                books.setLive(n, true);
                books.setAllowNetwork(n, true);
                jp::calc::Value v;
                QVERIFY2(!books.probe(n), qPrintable(address));
                books.resolve(QStringLiteral("[%1]Sheet1!A1").arg(n), &v);
                QCOMPARE(books.fileTouches(), 0);
                QCOMPARE(books.fileReads(), 0);
            }
            // formulas that name the link, worked out by hand and automatically, use the values the link stores (42 in A1), never an error
            e.win.w.act(QStringLiteral("formulas.calcManual"))->trigger();
            e.select(QStringLiteral("B1"));
            e.enter(QStringLiteral("10"));
            QTRY_VERIFY(e.win.w.calculationDue());
            e.win.w.act(QStringLiteral("formulas.calculate"))->trigger();
            QVERIFY(e.settle());
            QCOMPARE(e.shownAt(QStringLiteral("A6")), QStringLiteral("42"));
            QCOMPARE(e.shownAt(QStringLiteral("B7")), QStringLiteral("52"));
            e.win.w.act(QStringLiteral("formulas.calcAuto"))->trigger();
            e.select(QStringLiteral("B1"));
            e.enter(QStringLiteral("20"));
            QVERIFY(e.settle());
            QCOMPARE(e.shownAt(QStringLiteral("A6")), QStringLiteral("42"));
            QCOMPARE(e.shownAt(QStringLiteral("B7")), QStringLiteral("62"));
            QCOMPARE(e.win.w.session()->externals()->fileTouches(), 0);
            // Edit Links: the status, Update Values, Update All, and Change Source to another web address
            EditLinksDialog d(session, e.folder.dir.path());
            QVERIFY2(d.table()->item(0, 2)->text().startsWith(QLatin1String("Not updated")), qPrintable(d.table()->item(0, 2)->text()));
            QVERIFY(d.note().contains(QLatin1String("Links to web addresses are not updated")));
            QVERIFY(!d.updateRow(0));
            QVERIFY(d.note().contains(QLatin1String("Links to web addresses are not updated")));
            d.checkStatus();
            int updated = -1;
            QVERIFY(session->updateAllExternalLinks(&updated).ok);
            QCOMPARE(updated, 0);
            const int steps = e.win.w.undoStack()->count();
            QVERIFY(!session->changeExternalSource(1, address).ok);
            QCOMPARE(e.win.w.undoStack()->count(), steps);
            QVERIFY(e.settle());
            QCOMPARE(e.shownAt(QStringLiteral("A6")), QStringLiteral("42"));
            // a save through the window, after an edit elsewhere: the link's two parts are as the file had them
            e.select(QStringLiteral("D1"));
            e.enter(QStringLiteral("5"));
            QVERIFY(e.settle());
            QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
            QVERIFY(e.win.w.save());
            QVERIFY2(savedOk(saved), qPrintable(address));
            Parts before, now;
            readZip(book, before);
            QFile f(e.path);
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QByteArray savedBytes = f.readAll();
            f.close();
            readZip(savedBytes, now);
            const QString rels = QStringLiteral("xl/externalLinks/_rels/externalLink1.xml.rels"), part = QStringLiteral("xl/externalLinks/externalLink1.xml");
            QVERIFY2(!before.value(rels).isEmpty() && now.value(rels) == before.value(rels), qPrintable(address));
            QVERIFY2(now.value(part) == before.value(part), qPrintable(address));
            QVERIFY(now.value(QStringLiteral("xl/workbook.xml")).contains("<externalReference "));
            QCOMPARE(session->externals()->fileTouches(), 0);
            QCOMPARE(session->externals()->fileReads(), 0);
            // opened again from the saved file: the same link, the same values
            EditWindow again;
            QVERIFY(again.open(savedBytes, QStringLiteral("again.xlsx")));
            QVERIFY(again.settle());
            QCOMPARE(again.shownAt(QStringLiteral("A6")), QStringLiteral("42"));
            QVERIFY(again.win.w.session()->externalLinkSources(false)[0].web);
            QCOMPARE(again.win.w.session()->externals()->fileTouches(), 0);
        }
        watch.drain();
        QCOMPARE(watch.connections, 0);
    }

    // The person is told when a workbook with a link to a web address opens, in the status bar, and that is so whether the file asks, updates, or leaves its links.
    void aWorkbookWithALinkToAWebAddressSaysItsLinksAreNotUpdated()
    {
        for (const char *mode : {static_cast<const char *>(nullptr), "always", "never"}) {
            EditWindow e;
            QByteArray book = moreLinkBook(QStringLiteral("https://example.org/prices.xlsx"));
            if (mode) book = repack(book, [&](Parts &p) { p[QStringLiteral("xl/workbook.xml")].replace("<sheets>", QByteArray("<workbookPr updateLinks=\"") + mode + "\"/><sheets>"); });
            QVERIFY(e.open(book, QStringLiteral("links.xlsx")));
            QVERIFY(e.settle());
            QTRY_VERIFY2(e.win.w.statusText().contains(QLatin1String("Links to web addresses are not updated")), qPrintable(e.win.w.statusText()));
        }
        // a workbook with no link to the web says nothing of the kind
        EditWindow plain;
        QVERIFY(plain.open(moreLinkBook(QStringLiteral("prices.xlsx")), QStringLiteral("links.xlsx")));
        QVERIFY(plain.settle());
        QVERIFY(!plain.win.w.statusText().contains(QLatin1String("web addresses")));
    }

    // Only an address on the web is told apart as such: a file here, a file: address of this computer, a share, and a drive path are not.
    void onlyAWebAddressIsTakenForOne()
    {
        for (const QString &local : {QStringLiteral("prices.xlsx"), QStringLiteral("C:\\data\\prices.xlsx"), QStringLiteral("C:/data/prices.xlsx"), QStringLiteral("file:///C:/data/prices.xlsx"), QStringLiteral("file:///home/a/prices.xlsx"),
                                     QStringLiteral("../up/prices.xlsx"), QStringLiteral("\\\\host\\share\\prices.xlsx"), QStringLiteral("//host/share/prices.xlsx"), QStringLiteral("file://host/share/prices.xlsx"), QStringLiteral("report: final.xlsx"), QStringLiteral("C:\\DavWWWRootX\\x.xlsx"), QStringLiteral("/home/DavWWWRoot/x.xlsx"), QStringLiteral("D:\\DavWWWRoot\\b.xlsx"), QStringLiteral("//h/s/DavWWWRoot/x.xlsx"), QStringLiteral("\\\\h\\s\\DavWWWRoot\\x.xlsx"), QStringLiteral("file://h/s/DavWWWRoot/x.xlsx")})
            QVERIFY2(!jp::office::sheet::externalTargetIsOnTheWeb(local), qPrintable(local));
        for (const QString &web : {QStringLiteral("http://a/b.xlsx"), QStringLiteral(" https://a/b.xlsx"), QStringLiteral("ftp://a/b.xlsx"), QStringLiteral("\\\\host@SSL\\share\\b.xlsx"), QStringLiteral("\\\\?\\UNC\\host@443\\share\\b.xlsx"), QStringLiteral("//host@8080/share/b.xlsx"), QStringLiteral("\\\\host\\DavWWWRoot\\b.xlsx"), QStringLiteral("file://host/DavWWWRoot/b.xlsx"), QStringLiteral("\\\\\\h@SSL\\s"), QStringLiteral("file:////h@SSL/s"), QStringLiteral("file://///h@SSL/s"),
                                   QStringLiteral("file:////////h@SSL/s"), QStringLiteral("FILE://///h@8080/s"), QStringLiteral("file:///%5C%5Ch@SSL/s")})
            QVERIFY2(jp::office::sheet::externalTargetIsOnTheWeb(web), qPrintable(web));
    }

    // Update Values in Edit Links reads the file on a thread of its own, not the window's.
    void updateValuesReadsTheFileOnAnotherThread()
    {
        EditWindow e;
        e.folder.write(QStringLiteral("prices.xlsx"), bookOfSheets({{"A1=7", "A2=8", "A3=9"}}));
        QVERIFY(e.open(moreLinkBook(), QStringLiteral("links.xlsx")));
        QVERIFY(e.settle());
        EditLinksDialog d(e.win.w.session(), e.folder.dir.path());
        QVERIFY(d.updateRow(0));
        QVERIFY(e.settle());
        QCOMPARE(e.shownAt(QStringLiteral("A6")), QStringLiteral("24"));
        QVERIFY(e.win.w.session()->externals()->lastReadThread() != 0);
        QVERIFY(e.win.w.session()->externals()->lastReadThread() != quintptr(QThread::currentThreadId()));
    }

    // A workbook with macros opens with no change at all: nothing ran, so there is no step to undo and nothing to save.
    void aMacroWorkbookRunsNothingWhenItOpens()
    {
        const QByteArray book = repack(macroBookOf(QStringLiteral("application/vnd.ms-excel.sheet.macroEnabled.main+xml"), true), [](Parts &p) {
            p[QStringLiteral("xl/workbook.xml")].replace("</sheets>", "</sheets><definedNames><definedName name=\"_xlnm.Auto_Open\">Sheet1!$A$1</definedName></definedNames>");
        });
        EditWindow e;
        QVERIFY(e.open(book, QStringLiteral("macros.xlsm")));
        QVERIFY(e.settle());
        QCOMPARE(e.win.w.undoStack()->count(), 0);
        QVERIFY(e.win.w.undoStack()->isClean());
        QCOMPARE(e.shownAt(QStringLiteral("A1")), QStringLiteral("1"));
        QCOMPARE(e.shownAt(QStringLiteral("B1")), QStringLiteral("2"));
    }

    // Inspect Workbook takes the links to other workbooks out: a cell that read one keeps the value it showed, a name that stood for one is #REF!, and the file has no part, link,
    // list entry, or type for them.
    void inspectTakesExternalLinksOut()
    {
        const QByteArray book = repack(externalLinkBook(), [](Parts &p) {
            p[QStringLiteral("xl/workbook.xml")].replace("</externalReferences>", "</externalReferences><definedNames><definedName name=\"Px\">[1]Prices!$A$1</definedName></definedNames>");
        });
        EditWindow e;
        QVERIFY(e.open(book, QStringLiteral("links.xlsx")));
        QVERIFY(e.settle());
        const QVector<InspectItem> items = e.win.w.inspectItems();
        const InspectItem *item = nullptr;
        for (const InspectItem &i : items)
            if (i.title == QLatin1String("External links")) item = &i;
        QVERIFY(item);
        QCOMPARE(item->count(), 1);
        QVERIFY(item->removable);
        QVERIFY(item->remove() >= 1);
        QVERIFY(e.settle());
        QCOMPARE(item->count(), 0);
        QCOMPARE(e.win.w.session()->editText(0, 4, 0), QStringLiteral("84"));
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        Parts now;
        QFile f(e.path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        readZip(f.readAll(), now);
        for (auto it = now.begin(); it != now.end(); ++it) QVERIFY2(!it.key().contains(QLatin1String("externalLink")), qPrintable(it.key()));
        QVERIFY(!now.value(QStringLiteral("xl/workbook.xml")).contains("externalReference"));
        QVERIFY(!now.value(kBookRels).contains("externalLink"));
        QVERIFY(!now.value(QStringLiteral("[Content_Types].xml")).contains("externalLink"));
        QVERIFY2(!now.value(kSheet).contains("[1]"), now.value(kSheet).constData());
        QVERIFY(now.value(QStringLiteral("xl/workbook.xml")).contains("#REF!"));
        f.seek(0);
        EditWindow again;
        QVERIFY(again.open(f.readAll(), QStringLiteral("links2.xlsx")));
        const QVector<InspectItem> items2 = again.win.w.inspectItems();
        for (const InspectItem &i : items2)
            if (i.title == QLatin1String("External links")) QCOMPARE(i.count(), 0);
    }

    // Edit Links lists the workbooks this one reads, in the order of the numbers in its formulas, as the file writes them and as a person reads them; Break Link on one makes the cells that read
    // it its values, and when none is left the saver leaves the link parts out.
    void editLinksListsTheSourcesAndBreaksOne()
    {
        const QByteArray book = repack(externalLinkBook(), [](Parts &p) {
            addType(p, QStringLiteral("xl/externalLinks/externalLink2.xml"), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.externalLink+xml"));
            p[QStringLiteral("xl/externalLinks/externalLink2.xml")] = "<externalLink xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"><externalBook r:id=\"rId1\"><sheetNames><sheetName val=\"S\"/></sheetNames></externalBook></externalLink>";
            relate(p, QStringLiteral("xl/externalLinks/_rels/externalLink2.xml.rels"), QStringLiteral("rId1"), QStringLiteral("externalLinkPath"), QStringLiteral("https://example.org/My%20Costs.xlsx"), true);
            relate(p, kBookRels, QStringLiteral("rIdEy"), QStringLiteral("externalLink"), QStringLiteral("externalLinks/externalLink2.xml"));
            p[QStringLiteral("xl/workbook.xml")].replace("<externalReference r:id=\"rIdEx\"/>", "<externalReference r:id=\"rIdEx\"/><externalReference r:id=\"rIdEy\"/>");
            p[kSheet].replace("</row></sheetData>", "</row><row r=\"6\"><c r=\"A6\"><f>[2]S!A1+1</f><v>8</v></c></row></sheetData>");
        });
        EditWindow e;
        QVERIFY(e.open(book, QStringLiteral("links.xlsx")));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        const std::vector<crunch::EditSession::ExternalSource> sources = s->externalLinkSources();
        QCOMPARE(int(sources.size()), 2);
        QCOMPARE(sources[0].index, 1);
        QCOMPARE(sources[0].target, QStringLiteral("file:///C:/data/prices.xlsx"));
        QCOMPARE(sources[0].shown, QStringLiteral("C:/data/prices.xlsx"));
        QVERIFY(sources[0].local);
        QCOMPARE(sources[1].index, 2);
        QCOMPARE(sources[1].shown, QStringLiteral("https://example.org/My Costs.xlsx"));
        QVERIFY(!sources[1].local);
        QVERIFY(e.win.w.act(QStringLiteral("data.editLinks")));
        // break the second: its cell is a value, the first stays a link and the parts stay
        QVERIFY(s->breakExternalLinks(nullptr, nullptr, 2).ok);
        QCOMPARE(s->editText(0, 5, 0), QStringLiteral("8"));
        QCOMPARE(s->editText(0, 4, 0), QStringLiteral("=[1]Prices!A1*2"));
        QVERIFY(!s->externalLinksDropped());
        QCOMPARE(int(s->externalLinkSources().size()), 2);
        // break the rest
        QVERIFY(s->breakExternalLinks(nullptr, nullptr, 1).ok);
        QCOMPARE(s->editText(0, 4, 0), QStringLiteral("84"));
        QVERIFY(s->externalLinksDropped());
        QCOMPARE(int(s->externalLinkSources().size()), 0);
    }

    // The Edit Links window lists the sources, checks whether each is a file that is there, opens one that is, and breaks the links to the one chosen.
    void theEditLinksWindowShowsTheStatusOfEachSource()
    {
        EditWindow e;
        QVERIFY(e.open(externalLinkBook(), QStringLiteral("links.xlsx")));
        QVERIFY(e.settle());
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        EditLinksDialog d(e.win.w.session(), dir.path());
        QCOMPARE(d.table()->rowCount(), 1);
        QCOMPARE(d.table()->item(0, 0)->text(), QStringLiteral("C:/data/prices.xlsx"));
        QVERIFY(d.table()->item(0, 2)->text().startsWith(QLatin1String("Not found")));
        d.checkStatus();
        d.show();
        saveShot(&d, QStringLiteral("edit-links"));
        QVERIFY(d.table()->item(0, 2)->text().startsWith(QLatin1String("Not found")));
        // a source with no folder is looked for beside this workbook
        crunch::EditSession::ExternalSource s;
        s.shown = QStringLiteral("prices.xlsx");
        s.local = true;
        QCOMPARE(EditLinksDialog::localPath(s, dir.path()), QDir(dir.path()).absoluteFilePath(QStringLiteral("prices.xlsx")));
        s.local = false;
        QVERIFY(EditLinksDialog::localPath(s, dir.path()).isEmpty());
        QSignalSpy broken(&d, &EditLinksDialog::linksBroken);
        QVERIFY(d.breakRow(0, false));
        QCOMPARE(broken.count(), 1);
        QCOMPARE(d.table()->rowCount(), 0);
        QCOMPARE(e.win.w.session()->editText(0, 4, 0), QStringLiteral("84"));
    }

    // Update Values keeps the values it read in the link's own part, so that a save and a reopen without the source show them; Undo of the update takes the cells back to what the file stored.
    void updateValuesAreKeptInTheLinkPart()
    {
        const QByteArray book = repack(externalLinkBook(), [](Parts &p) {
            p[QStringLiteral("xl/externalLinks/externalLink1.xml")].replace("<sheetName val=\"Prices\"/>", "<sheetName val=\"Sheet1\"/>");
            p[kSheet].replace("[1]Prices!A1*2", "[1]Sheet1!A1*2");
            p[kSheet].replace("</row></sheetData>", "</row><row r=\"6\"><c r=\"A6\"><f>[1]Sheet1!A1</f><v>42</v></c></row></sheetData>");
        });
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString source = QDir(dir.path()).absoluteFilePath(QStringLiteral("prices.xlsx"));
        {
            QFile f(source);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(bookOfSheets({{"A1=7", "A2=hello"}}));
        }
        EditWindow e;
        QVERIFY(e.open(book, QStringLiteral("links.xlsx")));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        crunch::EditSession::ExternalUpdate result;
        QVERIFY(s->updateExternalValues(1, source, &result).ok);
        QCOMPARE(result.updated, 2);
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("A6")), QStringLiteral("n:7"));
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        QFile f(e.path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray bytes = f.readAll();
        f.close();
        Parts now;
        readZip(bytes, now);
        const QByteArray part = now.value(QStringLiteral("xl/externalLinks/externalLink1.xml"));
        QVERIFY2(part.contains("<v>7</v>") && !part.contains("<v>42</v>"), part.constData());
        QVERIFY2(part.contains("sheetId=\"0\"") && part.contains("r=\"A1\""), part.constData());
        // reopened, and the source is not asked for: the cell shows the new value, and the part still has it
        EditWindow again;
        QVERIFY(again.open(bytes, QStringLiteral("links2.xlsx")));
        QVERIFY(again.settle());
        QCOMPARE(again.valueAt(QStringLiteral("A6")), QStringLiteral("n:7"));
        QCOMPARE(int(again.win.w.session()->externalLinkSources().size()), 1);
    }

    // Undo of Update Values takes the link back to what it was: nothing of it is written to the link's part at the next save, and Redo marks it again.
    void undoOfUpdateValuesTakesTheLinkBackToWhatItWas()
    {
        const QByteArray book = repack(externalLinkBook(), [](Parts &p) {
            p[QStringLiteral("xl/externalLinks/externalLink1.xml")].replace("<sheetName val=\"Prices\"/>", "<sheetName val=\"Sheet1\"/>");
            p[kSheet].replace("[1]Prices!A1*2", "[1]Sheet1!A1*2");
            p[kSheet].replace("</row></sheetData>", "</row><row r=\"6\"><c r=\"A6\"><f>[1]Sheet1!A1</f><v>42</v></c></row></sheetData>");
        });
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString source = QDir(dir.path()).absoluteFilePath(QStringLiteral("prices.xlsx"));
        {
            QFile f(source);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(bookOfSheets({{"A1=7", "A2=hello"}}));
        }
        EditWindow e;
        QVERIFY(e.open(book, QStringLiteral("links.xlsx")));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->externalCachedValues().empty());
        QVERIFY(s->updateExternalValues(1, source).ok);
        QVERIFY(!s->externalCachedValues().empty());
        QCOMPARE(s->undoStack()->undoText(), QStringLiteral("Update Values"));
        s->undoStack()->undo();
        QVERIFY(e.settle());
        QVERIFY(s->externalCachedValues().empty());
        s->undoStack()->redo();
        QVERIFY(!s->externalCachedValues().empty());
    }

    // A link part that has no sheetDataSet gets one before an extension list.
    void aNewSheetDataSetIsPutBeforeTheExtensionsOfALinkPart()
    {
        const QByteArray book = repack(externalLinkBook(), [](Parts &p) {
            QByteArray &link = p[QStringLiteral("xl/externalLinks/externalLink1.xml")];
            link.replace("<sheetName val=\"Prices\"/>", "<sheetName val=\"Sheet1\"/>");
            link.replace(link.indexOf("<sheetDataSet>"), link.indexOf("</sheetDataSet>") + 15 - link.indexOf("<sheetDataSet>"), "<extLst/>");
            p[kSheet].replace("[1]Prices!A1*2", "[1]Sheet1!A1*2");
            p[kSheet].replace("</row></sheetData>", "</row><row r=\"6\"><c r=\"A6\"><f>[1]Sheet1!B3</f><v>0</v></c></row><row r=\"7\"><c r=\"A7\"><f>[1]Sheet1!A1</f><v>0</v></c></row></sheetData>");
        });
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString source = QDir(dir.path()).absoluteFilePath(QStringLiteral("prices.xlsx"));
        {
            QFile f(source);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(bookOfSheets({{"A1=7", "B3=9"}}));
        }
        EditWindow e;
        QVERIFY(e.open(book, QStringLiteral("links.xlsx")));
        QVERIFY(e.settle());
        QVERIFY(e.win.w.session()->updateExternalValues(1, source).ok);
        QVERIFY(e.settle());
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        QFile f(e.path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        Parts now;
        readZip(f.readAll(), now);
        const QByteArray part = now.value(QStringLiteral("xl/externalLinks/externalLink1.xml"));
        QVERIFY2(part.indexOf("<sheetDataSet") > 0 && part.indexOf("<sheetDataSet") < part.indexOf("<extLst"), part.constData());
    }

    // The cells of a link part are put in order: the rows by their numbers, and the cells of a row by their columns, whatever order they were read in.
    void updatedValuesAreWrittenInTheOrderOfRowsAndCells()
    {
        const QByteArray book = repack(externalLinkBook(), [](Parts &p) {
            QByteArray &link = p[QStringLiteral("xl/externalLinks/externalLink1.xml")];
            link.replace("<sheetName val=\"Prices\"/>", "<sheetName val=\"Sheet1\"/>");
            link.replace(link.indexOf("<sheetDataSet>"), link.indexOf("</sheetDataSet>") + 15 - link.indexOf("<sheetDataSet>"), "");
            p[kSheet].replace("[1]Prices!A1*2", "[1]Sheet1!A1*2");
            p[kSheet].replace("</row></sheetData>", "</row><row r=\"6\"><c r=\"A6\"><f>[1]Sheet1!B3</f><v>0</v></c><c r=\"B6\"><f>[1]Sheet1!A3</f><v>0</v></c></row><row r=\"7\"><c r=\"A7\"><f>[1]Sheet1!A1</f><v>0</v></c></row></sheetData>");
        });
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString source = QDir(dir.path()).absoluteFilePath(QStringLiteral("prices.xlsx"));
        {
            QFile f(source);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(bookOfSheets({{"A1=7", "A3=8", "B3=9"}}));
        }
        EditWindow e;
        QVERIFY(e.open(book, QStringLiteral("links.xlsx")));
        QVERIFY(e.settle());
        QVERIFY(e.win.w.session()->updateExternalValues(1, source).ok);
        QVERIFY(e.settle());
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        QFile f(e.path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        Parts now;
        readZip(f.readAll(), now);
        const QByteArray part = now.value(QStringLiteral("xl/externalLinks/externalLink1.xml"));
        QVERIFY2(part.indexOf("<row r=\"1\"") > 0 && part.indexOf("<row r=\"1\"") < part.indexOf("<row r=\"3\""), part.constData());
        QVERIFY2(part.indexOf("r=\"A3\"") > 0 && part.indexOf("r=\"A3\"") < part.indexOf("r=\"B3\""), part.constData());
        QVERIFY2(part.contains("<v>9</v>") && part.contains("<v>8</v>") && part.contains("<v>7</v>"), part.constData());
    }

    // Break Link with nothing to break (no link in the workbook, or none that anything reads, of the number asked for) does nothing: no step of Undo, and the links are not marked to leave out.
    void breakLinkWithNothingToBreakDoesNothing()
    {
        EditWindow none;
        QVERIFY(none.open(editBook(), QStringLiteral("none.xlsx")));
        QVERIFY(none.settle());
        crunch::EditSession *s = none.win.w.session();
        int steps = s->undoStack()->count();
        QVERIFY(s->breakExternalLinks(nullptr, nullptr, 0).ok);
        QCOMPARE(s->undoStack()->count(), steps);
        QVERIFY(!s->externalLinksDropped());
        EditWindow some;
        QVERIFY(some.open(externalLinkBook(), QStringLiteral("some.xlsx")));
        QVERIFY(some.settle());
        s = some.win.w.session();
        steps = s->undoStack()->count();
        QVERIFY(s->breakExternalLinks(nullptr, nullptr, 2).ok);   // (there is no second link)
        QCOMPARE(s->undoStack()->count(), steps);
        QVERIFY(!s->externalLinksDropped());
        QCOMPARE(s->editText(0, 4, 0), QStringLiteral("=[1]Prices!A1*2"));
    }

    // A save that was started before Break Link was undone took the links out: its own snapshot says so, and the steps are let go of whatever the flag is when the save is finished.
    void anUndoOfBreakLinkDuringASaveStillLetsGoOfTheSteps()
    {
        EditWindow e;
        QVERIFY(e.open(externalLinkBook(), QStringLiteral("links.xlsx")));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->insertRows(0, 10, 1).ok);   // (a step before the break)
        QVERIFY(s->breakExternalLinks(nullptr, nullptr, 0).ok);
        QVERIFY(s->externalLinksDropped());
        crunch::EditSession::Snapshot snapshot;
        QString why;
        QVERIFY2(s->takeSnapshot(&snapshot, &why), qPrintable(why));
        QVERIFY(snapshot.changes.dropExternalLinks);
        s->undoStack()->undo();   // (while the file is being written)
        QVERIFY(!s->externalLinksDropped());
        QVERIFY(s->canUndo());
        s->saved(snapshot, s->workbook()->package());
        QVERIFY2(!s->canUndo(), "the file has no links to go back to");
    }

    // Break Link is one step of Undo: the cells that read the sources are their values, the names are #REF!, and the links are left out of the file; Undo brings all of that back. After a save
    // that left the links out, the step is let go of (the file no longer has the links to go back to).
    void breakLinkIsOneStepOfUndo()
    {
        EditWindow e;
        QVERIFY(e.open(externalLinkBook(), QStringLiteral("links.xlsx")));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        const int steps = s->undoStack()->count();
        QVERIFY(s->breakExternalLinks(nullptr, nullptr, 0).ok);
        QVERIFY(e.settle());
        QCOMPARE(s->editText(0, 4, 0), QStringLiteral("84"));
        QVERIFY(s->externalLinksDropped());
        QCOMPARE(s->undoStack()->count(), steps + 1);
        QCOMPARE(s->undoStack()->undoText(), QStringLiteral("Break Link"));
        QVERIFY(s->canUndo());
        s->undoStack()->undo();
        QVERIFY(e.settle());
        QCOMPARE(s->editText(0, 4, 0), QStringLiteral("=[1]Prices!A1*2"));
        QVERIFY(!s->externalLinksDropped());
        QCOMPARE(int(s->externalLinkSources().size()), 1);
        s->undoStack()->redo();
        QVERIFY(e.settle());
        QCOMPARE(s->editText(0, 4, 0), QStringLiteral("84"));
        QVERIFY(s->externalLinksDropped());
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        QVERIFY(!s->canUndo());
    }

    // Change Source points a link at another file (one step of Undo, written to the link's relationships at the next save, the formulas as they were), and Update Values gives the cells that are
    // only a reference to the source the values it has now; a cell that does more with them keeps the value its file stored.
    void editLinksChangeTheSourceAndUpdateTheValues()
    {
        const QByteArray book = repack(externalLinkBook(), [](Parts &p) {
            p[kSheet].replace("[1]Prices!A1*2", "[1]Sheet1!A1*2");
            p[kSheet].replace("</row></sheetData>", "</row><row r=\"6\"><c r=\"A6\"><f>[1]Sheet1!A1</f><v>42</v></c></row></sheetData>");
        });
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString source = QDir(dir.path()).absoluteFilePath(QStringLiteral("prices.xlsx"));
        {
            QFile f(source);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(bookOfSheets({{"A1=7", "A2=hello"}}));
        }
        EditWindow e;
        QVERIFY(e.open(book, QStringLiteral("links.xlsx")));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        EditLinksDialog d(s, dir.path());
        d.setSourceChooser([&](const QString &) { return source; });
        // the file named is not on this computer: nothing is read
        QVERIFY(!d.updateRow(0));
        QVERIFY(d.note().contains(QStringLiteral("can't be found")));
        QCOMPARE(e.valueAt(QStringLiteral("A6")), QStringLiteral("n:42"));
        // Change Source
        QVERIFY(d.changeRow(0));
        QCOMPARE(s->externalLinkSources()[0].shown, source);
        QVERIFY(s->externalLinkSources()[0].local);
        QCOMPARE(d.table()->item(0, 0)->text(), source);
        // (the values of the new file are read with the change, in the same step)
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("A6")), QStringLiteral("n:7"));
        d.show();
        saveShot(&d, QStringLiteral("edit-links-change-source"));
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Change Source"));
        e.win.w.undoStack()->undo();
        QCOMPARE(s->externalLinkSources()[0].shown, QStringLiteral("C:/data/prices.xlsx"));
        e.win.w.undoStack()->redo();
        QCOMPARE(s->externalLinkSources()[0].shown, source);
        // Update Values
        QSignalSpy changed(&d, &EditLinksDialog::linksChanged);
        QVERIFY(d.updateRow(0));
        QCOMPARE(changed.count(), 1);
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("A6")), QStringLiteral("n:7"));
        QCOMPARE(e.valueAt(QStringLiteral("A5")), QStringLiteral("n:14"));   // (it multiplies the value: worked out from the source)
        QCOMPARE(s->editText(0, 5, 0), QStringLiteral("=[1]Sheet1!A1"));
        QVERIFY2(d.note().contains(QStringLiteral("now: 2.")), qPrintable(d.note()));
        QCOMPARE(e.win.w.undoStack()->undoText(), QStringLiteral("Update Values"));
        e.win.w.undoStack()->undo();
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("A6")), QStringLiteral("n:7"));   // (Change Source read the file's values already)
        e.win.w.undoStack()->redo();
        QVERIFY(e.settle());
        QCOMPARE(e.valueAt(QStringLiteral("A6")), QStringLiteral("n:7"));
        // the save writes the new address in the link's relationships and the new value in the cell, and keeps the formula
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        Parts now;
        QFile f(e.path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        readZip(f.readAll(), now);
        f.close();   // (an open file can't be replaced on Windows: the next save would fail)
        const QByteArray rels = now.value(QStringLiteral("xl/externalLinks/_rels/externalLink1.xml.rels"));
        QVERIFY2(rels.contains(QUrl::fromLocalFile(source).toString(QUrl::FullyEncoded).toUtf8()), rels.constData());
        QVERIFY2(!rels.contains("C:/data"), rels.constData());
        QVERIFY2(now.value(kSheet).contains("<f>[1]Sheet1!A1</f><v>7</v>"), now.value(kSheet).constData());
        QVERIFY(now.value(QStringLiteral("xl/externalLinks/externalLink1.xml")).contains("<v>42</v>"));
        // Undo after the save goes back to the address the file had before the change, and the next save writes it
        e.win.w.undoStack()->undo();   // (the values)
        e.win.w.undoStack()->undo();   // (the source)
        QCOMPARE(s->externalLinkSources()[0].shown, QStringLiteral("C:/data/prices.xlsx"));
        QVERIFY(e.settle());
        QSignalSpy again(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(again), "the second save failed");
        Parts later;
        QFile g(e.path);
        QVERIFY(g.open(QIODevice::ReadOnly));
        readZip(g.readAll(), later);
        const QByteArray rels2 = later.value(QStringLiteral("xl/externalLinks/_rels/externalLink1.xml.rels"));
        QVERIFY2(rels2.contains("file:///C:/data/prices.xlsx") && !rels2.contains(QUrl::fromLocalFile(source).toString(QUrl::FullyEncoded).toUtf8()), rels2.constData());
        // only a file is read: a folder is refused, with the reason
        QVERIFY(!s->updateExternalValues(1, dir.path()).ok);
    }

    // Inspect Workbook leaves the custom XML out: the parts, what they relate to, the workbook's link to them, and their types; nothing else of the file changes.
    void inspectTakesCustomXmlOut()
    {
        EditWindow e;
        QVERIFY(e.open(otherPartsBook(), QStringLiteral("xmlparts.xlsx")));
        QVERIFY(e.settle());
        const QVector<InspectItem> items = e.win.w.inspectItems();
        const InspectItem *item = nullptr;
        for (const InspectItem &i : items)
            if (i.title == QLatin1String("Custom XML data")) item = &i;
        QVERIFY(item);
        QCOMPARE(item->count(), 1);
        QVERIFY(item->remove() >= 1);
        QCOMPARE(item->count(), 0);
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        Parts now;
        QFile f(e.path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        readZip(f.readAll(), now);
        for (auto it = now.begin(); it != now.end(); ++it) QVERIFY2(!it.key().startsWith(QLatin1String("customXml")), qPrintable(it.key()));
        QVERIFY(!now.value(kBookRels).contains("customXml"));
        QVERIFY(!now.value(QStringLiteral("[Content_Types].xml")).contains("customXml"));
        QVERIFY(now.contains(kSheet));
    }

    // A picture, its drawing, and the image are written back as they were.
    void aPictureAndItsDrawingSurviveAnEditElsewhere() { keepsWhatItDoesNotEdit(drawingBook(), QStringLiteral("D1"), QStringLiteral("5")); }

    // A note, its text, and the drawing that places it are written back as they were.
    void notesSurviveAnEditElsewhere() { keepsWhatItDoesNotEdit(commentBook(), QStringLiteral("D1"), QStringLiteral("5")); }

    // The outline of rows and columns (levels, collapsed groups, hidden members, the summary's side) is written back as it was, whether the edit is in a collapsed row or not.
    // A text with some of its letters formatted (the runs of a shared string) is written back as it was when another cell is typed in, and when a new text is added to the strings.
    void richTextSurvivesAnEditInAnotherCell()
    {
        const QString rich = QStringLiteral("<r><rPr><b/><sz val=\"11\"/></rPr><t>bo</t></r><r><rPr><i/></rPr><t xml:space=\"preserve\">ld </t></r><r><t>word</t></r>");
        const QString rows = QStringLiteral("<row r=\"1\"><c r=\"A1\" t=\"s\"><v>0</v></c><c r=\"B1\" t=\"s\"><v>1</v></c></row>");
        const QByteArray book = buildXlsx({worksheet(rows)}, sharedStringsXml({rich, QStringLiteral("<t>plain</t>")}));
        for (const QString &text : {QStringLiteral("5"), QStringLiteral("a new text")}) {
            EditWindow e;
            QVERIFY(e.open(book, QStringLiteral("rich.xlsx")));
            e.select(QStringLiteral("C1"));
            e.enter(text);
            QVERIFY(e.settle());
            QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
            QVERIFY(e.win.w.save());
            QVERIFY2(savedOk(saved), "the save failed");
            Parts now;
            QFile f(e.path);
            QVERIFY(f.open(QIODevice::ReadOnly));
            readZip(f.readAll(), now);
            const QByteArray strings = now.value(QStringLiteral("xl/sharedStrings.xml"));
            QVERIFY2(strings.contains(rich.toUtf8()), strings.constData());
            QVERIFY(strings.contains("<t>plain</t>"));
        }
    }

    void outlinesSurviveAnEditInAndOutOfAGroup()
    {
        keepsWhatItDoesNotEdit(outlineBook(), QStringLiteral("D1"), QStringLiteral("5"));
        keepsWhatItDoesNotEdit(outlineBook(), QStringLiteral("A2"), QStringLiteral("5"));
    }

    // Parts nothing here reads (custom XML, custom properties, printer settings, people, the extension lists of a sheet) are written back as they were.
    void partsNoOneReadsSurviveAnEditElsewhere() { keepsWhatItDoesNotEdit(otherPartsBook(), QStringLiteral("D1"), QStringLiteral("5")); }

    // A macro-enabled workbook keeps its project, its signature, its ribbon, and the relationships and types that name them, and the macros are not run.
    void aMacroWorkbookKeepsItsProjectAndNamesItsKind()
    {
        const QByteArray book = macroBookOf(QStringLiteral("application/vnd.ms-excel.sheet.macroEnabled.main+xml"), true);
        keepsWhatItDoesNotEdit(book, QStringLiteral("D1"), QStringLiteral("5"), QStringLiteral("macros.xlsm"));
        // saved again after another edit, and once untouched, the project is still the same bytes
        EditWindow e;
        QVERIFY(e.open(book, QStringLiteral("macros.xlsm")));
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        e.select(QStringLiteral("A1"));
        e.enter(QStringLiteral("3"));
        QVERIFY(e.settle());
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        const Parts now = readParts(e.path), before = readRaw(book);
        for (const QString &name : {QStringLiteral("xl/vbaProject.bin"), QStringLiteral("xl/vbaProjectSignature.bin"), QStringLiteral("customUI/customUI14.xml")})
            QCOMPARE(rawOf(e.path).value(name), before.value(name));
        const QString rels = QString::fromUtf8(now.value(kBookRels));
        QVERIFY2(rels.contains(QLatin1String("2006/relationships/vbaProject\"")) && rels.contains(QLatin1String("vbaProject.bin")), qPrintable(rels));
        QVERIFY(QString::fromUtf8(now.value(QStringLiteral("xl/_rels/vbaProject.bin.rels"))).contains(QLatin1String("vbaProjectSignature.bin")));
        const QString types = QString::fromUtf8(now.value(QStringLiteral("[Content_Types].xml")));
        QVERIFY(types.contains(QLatin1String("macroEnabled.main+xml")) && types.contains(QLatin1String("/xl/vbaProject.bin")) && types.contains(QLatin1String("vbaProjectSignature")));
    }

    // ---- a kept macro project is in every copy the window writes: Version History, the recovery copy, Email, and Pack and Go

    void aWorkbookWithMacrosKeepsThemInEveryCopy()
    {
        const QByteArray book = macroBookOf(QStringLiteral("application/vnd.ms-excel.sheet.macroEnabled.main+xml"), true);
        Parts before;
        readZip(book, before);
        // what is wrong with a copy: its project and signature are the file's, byte for byte, and the types and links name them
        auto problem = [&](const QByteArray &zip) {
            Parts now;
            readZip(zip, now);
            for (const QString &name : {QStringLiteral("xl/vbaProject.bin"), QStringLiteral("xl/vbaProjectSignature.bin")})
                if (now.value(name).isEmpty() || now.value(name) != before.value(name)) return QStringLiteral("not kept: ") + name;
            if (!QString::fromUtf8(now.value(kBookRels)).contains(QLatin1String("relationships/vbaProject\""))) return QStringLiteral("no link to the project");
            if (!QString::fromUtf8(now.value(QStringLiteral("[Content_Types].xml"))).contains(QLatin1String("macroEnabled.main+xml"))) return QStringLiteral("the main part is the plain kind");
            return QString();
        };
        QTemporaryDir root;
        QVERIFY(root.isValid());
        recovery::setRoot(root.path());
        recovery::setCopySuffix(QStringLiteral(".xlsx"));
        const auto restore = qScopeGuard([] { recovery::setRoot(QString()); });
        EditWindow e;
        QVERIFY(e.open(book, QStringLiteral("macros.xlsm")));
        e.select(QStringLiteral("A1"));
        e.enter(QStringLiteral("3"));
        QVERIFY(e.settle());
        // Version History
        write::VersionStore store(e.path, QStringLiteral(".xlsx"));
        store.removeAll();
        QSignalSpy kept(&e.win.w, &CrunchWindow::versionKept);
        QVERIFY(e.win.w.saveVersion(QStringLiteral("v")));
        QTRY_VERIFY_WITH_TIMEOUT(kept.count() > 0, 60000);
        QVERIFY2(problem(store.read(e.win.w.versions().first().file)).isEmpty(), qPrintable(QStringLiteral("version: ") + problem(store.read(e.win.w.versions().first().file))));
        // the recovery copy
        QSignalSpy written(&e.win.w, &CrunchWindow::recoveryWritten);
        e.win.w.autoRecover();
        QTRY_VERIFY_WITH_TIMEOUT(written.count() > 0, 60000);
        QVERIFY2(problem(rawBytes(e.win.w.recoveryCopy())).isEmpty(), qPrintable(QStringLiteral("recovery: ") + problem(rawBytes(e.win.w.recoveryCopy()))));
        // Email: a file of the macro kind, named so
        const QString eml = e.folder.dir.filePath(QStringLiteral("m.eml"));
        e.win.w.setSavePicker([&](const QString &, const QString &) { return eml; });
        QVERIFY(e.win.w.exportEmail(CrunchWindow::EmailWhat::Workbook));
        const QByteArray message = rawBytes(eml), attached = jptest::attachmentOf(message, ".xlsm");
        QVERIFY2(!attached.isEmpty() && message.contains("macroEnabled.12"), "the attachment is named .xlsm");
        QVERIFY2(problem(attached).isEmpty(), qPrintable(QStringLiteral("email: ") + problem(attached)));
        // Pack and Go
        const QString dest = e.folder.dir.filePath(QStringLiteral("dest"));
        QVERIFY(QDir().mkpath(dest));
        const jp::PackReport packed = e.win.w.packAndGoTo(dest, jp::PackMode::Folder);
        QVERIFY2(packed.ok, qPrintable(packed.error));
        QVERIFY2(problem(rawBytes(packed.path + QStringLiteral("/macros.xlsm"))).isEmpty(), qPrintable(QStringLiteral("pack: ") + problem(rawBytes(packed.path + QStringLiteral("/macros.xlsm")))));
        // going back to a version works for the macro kind, and keeps the project
        QSignalSpy again(&e.win.w, &CrunchWindow::loadFinished);
        QVERIFY(e.win.w.restoreVersion(e.win.w.versions().first().file));
        QTRY_VERIFY_WITH_TIMEOUT(again.count() > 0, 60000);
        QVERIFY2(problem(rawBytes(e.path)).isEmpty(), qPrintable(QStringLiteral("restored: ") + problem(rawBytes(e.path))));
    }

    // A workbook with no macros, a plain one or a template, is copied as it was before: the main part keeps its type in every copy (a template stays a template), and no project is written.
    void aWorkbookWithNoMacrosKeepsItsKindInEveryCopy()
    {
        using Row = std::pair<QString, QString>;
        for (const auto &[type, ending] : {Row{QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"), QStringLiteral("xlsx")},
                                                     Row{QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.template.main+xml"), QStringLiteral("xltx")}}) {
            const QByteArray book = repack(editBook(), [&](Parts &p) { p[QStringLiteral("[Content_Types].xml")].replace("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml", type.toUtf8()); });
            // what is wrong with a copy: another type for the main part, or a project
            auto problem = [&](const QByteArray &zip) {
                Parts now;
                readZip(zip, now);
                const QString types = QString::fromUtf8(now.value(QStringLiteral("[Content_Types].xml")));
                if (!types.contains(type)) return QStringLiteral("the main part's type changed: ") + types;
                if (types.contains(QLatin1String("macroEnabled")) || now.contains(QStringLiteral("xl/vbaProject.bin"))) return QStringLiteral("a macro kind");
                return QString();
            };
            QTemporaryDir root;
            QVERIFY(root.isValid());
            recovery::setRoot(root.path());
            recovery::setCopySuffix(QStringLiteral(".xlsx"));
            const auto restore = qScopeGuard([] { recovery::setRoot(QString()); });
            EditWindow e;
            QVERIFY(e.open(book, QStringLiteral("model.") + ending));
            if (ending == QLatin1String("xltx")) {
                // (a template opens as a new workbook with no file: it is saved as a template of its own first, which is the file that has versions)
                QSignalSpy first(&e.win.w, &CrunchWindow::saved);
                QVERIFY(e.win.w.saveAs(e.path));
                QVERIFY(savedOk(first));
                QTRY_VERIFY_WITH_TIMEOUT(!e.win.w.isSaving(), 60000);
            }
            e.select(QStringLiteral("A1"));
            e.enter(QStringLiteral("3"));
            QVERIFY(e.settle());
            write::VersionStore store(e.path, QStringLiteral(".xlsx"));
            store.removeAll();
            QSignalSpy kept(&e.win.w, &CrunchWindow::versionKept);
            QVERIFY(e.win.w.saveVersion(QStringLiteral("v")));
            QTRY_VERIFY_WITH_TIMEOUT(kept.count() > 0, 60000);
            QVERIFY2(problem(store.read(e.win.w.versions().first().file)).isEmpty(), qPrintable(ending + QStringLiteral(" version: ") + problem(store.read(e.win.w.versions().first().file))));
            QSignalSpy written(&e.win.w, &CrunchWindow::recoveryWritten);
            e.win.w.autoRecover();
            QTRY_VERIFY_WITH_TIMEOUT(written.count() > 0, 60000);
            QVERIFY2(problem(rawBytes(e.win.w.recoveryCopy())).isEmpty(), qPrintable(ending + QStringLiteral(" recovery: ") + problem(rawBytes(e.win.w.recoveryCopy()))));
            const QString eml = e.folder.dir.filePath(QStringLiteral("m.eml"));
            e.win.w.setSavePicker([&](const QString &, const QString &) { return eml; });
            QVERIFY(e.win.w.exportEmail(CrunchWindow::EmailWhat::Workbook));
            const QByteArray attached = jptest::attachmentOf(rawBytes(eml), ".xlsx");
            QVERIFY2(!attached.isEmpty() && problem(attached).isEmpty(), qPrintable(ending + QStringLiteral(" email: ") + problem(attached)));
            QVERIFY(e.win.w.emailMacrosNote().isEmpty());
            const QString dest = e.folder.dir.filePath(QStringLiteral("dest"));
            QVERIFY(QDir().mkpath(dest));
            const jp::PackReport packed = e.win.w.packAndGoTo(dest, jp::PackMode::Folder);
            QVERIFY2(packed.ok, qPrintable(packed.error));
            QVERIFY2(problem(rawBytes(packed.path + QStringLiteral("/model.xlsx"))).isEmpty(), qPrintable(ending + QStringLiteral(" pack: ") + problem(rawBytes(packed.path + QStringLiteral("/model.xlsx")))));
        }
    }

    // The Make an Email box says, before the message is saved, that a workbook with macros keeps them and what the attachment is named.
    void theEmailBoxSaysAWorkbookKeepsItsMacros()
    {
        EditWindow e;
        QVERIFY(e.open(macroBookOf(QStringLiteral("application/vnd.ms-excel.sheet.macroEnabled.main+xml"), false), QStringLiteral("macros.xlsm")));
        QCOMPARE(e.win.w.emailMacrosNote(), QStringLiteral("The workbook keeps its macros. It is attached as \"macros.xlsm\"."));
        QString shown;
        QVERIFY(jptest::emailBoxMacrosNote([&] { QVERIFY(!e.win.w.exportEmailAsk()); }, &shown));
        QCOMPARE(shown, e.win.w.emailMacrosNote());
    }

    // A macro-enabled template keeps its ending: it is saved as a .xltm (the type of its main part), not forced into a .xlsm that the template's type would not fit.
    void aMacroTemplateIsSavedAsATemplate()
    {
        const QByteArray book = macroBookOf(QStringLiteral("application/vnd.ms-excel.template.macroEnabled.main+xml"), false);
        EditWindow e;
        QVERIFY(e.open(book, QStringLiteral("model.xltm")));
        e.select(QStringLiteral("D1"));
        e.enter(QStringLiteral("5"));
        QVERIFY(e.settle());
        // the ending of its kind is accepted, an ending of no kind it may become is refused with the kind named
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(!e.win.w.saveAs(e.folder.dir.filePath(QStringLiteral("model.xlam"))));
        QVERIFY2(e.win.told.last().contains(QLatin1String(".xltm")), qPrintable(e.win.told.last()));
        QVERIFY(e.win.w.saveAs(e.folder.dir.filePath(QStringLiteral("copy.xltm"))));
        QVERIFY2(savedOk(saved), "the save failed");
        const Parts now = readParts(e.folder.dir.filePath(QStringLiteral("copy.xltm")));
        QVERIFY(QString::fromUtf8(now.value(QStringLiteral("[Content_Types].xml"))).contains(QLatin1String("template.macroEnabled.main+xml")));
        QCOMPARE(rawOf(e.folder.dir.filePath(QStringLiteral("copy.xltm"))).value(QStringLiteral("xl/vbaProject.bin")), readRaw(book).value(QStringLiteral("xl/vbaProject.bin")));
    }

    // The main-part types of the four kinds of workbook are the ones every file of them has had.
    void theWorkbookMainTypesAreTheOldOnes()
    {
        using office::MacroKind;
        using office::MacroProgram;
        QCOMPARE(office::macroMainType(MacroProgram::Workbook, MacroKind::Plain, false), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"));
        QCOMPARE(office::macroMainType(MacroProgram::Workbook, MacroKind::Plain, true), QStringLiteral("application/vnd.ms-excel.sheet.macroEnabled.main+xml"));
        QCOMPARE(office::macroMainType(MacroProgram::Workbook, MacroKind::Template, false), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.template.main+xml"));
        QCOMPARE(office::macroMainType(MacroProgram::Workbook, MacroKind::Template, true), QStringLiteral("application/vnd.ms-excel.template.macroEnabled.main+xml"));
    }

    // A template without macros is saved as a template, and one with an add-in's type as an add-in.
    void templatesAndAddInsKeepTheirEnding()
    {
        for (const auto &[type, ending, other] : {std::tuple<QString, QString, QString>{QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.template.main+xml"), QStringLiteral("xltx"), QStringLiteral("xlsb")},
                                                  {QStringLiteral("application/vnd.ms-excel.addin.macroEnabled.main+xml"), QStringLiteral("xlam"), QStringLiteral("xlsb")}}) {
            const QByteArray book = repack(editBook(), [&](Parts &p) { p[QStringLiteral("[Content_Types].xml")].replace("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml", type.toUtf8()); });
            EditWindow e;
            QVERIFY(e.open(book, QStringLiteral("model.") + ending));
            e.select(QStringLiteral("D1"));
            e.enter(QStringLiteral("5"));
            QVERIFY(e.settle());
            QVERIFY2(!e.win.w.saveAs(e.folder.dir.filePath(QStringLiteral("model.") + other)), qPrintable(ending));
            QVERIFY2(e.win.told.last().contains(QLatin1String(".") + ending), qPrintable(e.win.told.last()));
            QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
            // (a template opens as a new workbook with no file: Save asks for a name, and the person names the template itself)
            e.win.w.setSavePicker([&](const QString &, const QString &) { return e.path; });
            QVERIFY(e.win.w.save());
            e.win.w.setSavePicker({});
            QVERIFY2(savedOk(saved), "the save failed");
            QVERIFY(QString::fromUtf8(readParts(e.path).value(QStringLiteral("[Content_Types].xml"))).contains(QString::fromLatin1(type.toLatin1())));
        }
    }


    // ---- a file that can't be read says why, in words, and costs nothing that was open

    // The reason a file is refused with, from the message the window shows; empty if it was opened.
    QString refusalOf(const QByteArray &bytes, const QString &name)
    {
        Folder folder;
        Window win;
        QSignalSpy loaded(&win.w, &CrunchWindow::loadFinished);
        if (!win.w.openFile(folder.write(name, bytes))) return QStringLiteral("(not started)");
        if (!loaded.wait(20000)) return QStringLiteral("(no answer)");
        if (loaded.first().first().toBool()) return QString();
        return win.told.isEmpty() ? QStringLiteral("(no message)") : win.told.first();
    }

    void anEmptyFileSaysItIsEmpty()
    {
        const QString said = refusalOf(QByteArray(), QStringLiteral("empty.xlsx"));
        QVERIFY2(said.contains(QLatin1String("empty.xlsx")) && said.contains(QLatin1String("is empty")), qPrintable(said));
    }

    void aFileOfAnotherKindIsNamedForWhatItIs()
    {
        QString said = refusalOf(QByteArray("%PDF-1.7\n1 0 obj\n"), QStringLiteral("report.xlsx"));
        QVERIFY2(said.contains(QLatin1String("PDF document, not a workbook")), qPrintable(said));
        said = refusalOf(tinyPng(), QStringLiteral("chart.xlsx"));
        QVERIFY2(said.contains(QLatin1String("picture, not a workbook")), qPrintable(said));
        said = refusalOf(QByteArray("\x13\x37random bytes that no program here knows \x00\x01\x02"), QStringLiteral("odd.xlsx"));
        QVERIFY2(said.contains(QLatin1String("not a workbook")) && said.contains(QLatin1String("wrong name")), qPrintable(said));
        // a text document and a presentation, which are packages of the same kind
        for (const auto &[type, word] : {std::pair<QString, QString>{QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"), QStringLiteral("text document")},
                                         {QStringLiteral("application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"), QStringLiteral("presentation")}}) {
            const QByteArray other = repack(editBook(), [&](Parts &p) {
                p[QStringLiteral("[Content_Types].xml")].replace("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml", type.toUtf8());
                p[QStringLiteral("xl/workbook.xml")] = "<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"><w:body/></w:document>";
            });
            said = refusalOf(other, QStringLiteral("letter.xlsx"));
            QVERIFY2(said.contains(word) && said.contains(QLatin1String("not a workbook")), qPrintable(said));
        }
    }

    void aPackageCutShortSaysSo()
    {
        const QByteArray whole = editBook();
        const QString said = refusalOf(whole.left(whole.size() / 2), QStringLiteral("cut.xlsx"));
        QVERIFY2(said.contains(QLatin1String("cut short")) && said.contains(QLatin1String("copy it again")), qPrintable(said));
    }

    void aWorkbookThatNeedsAPasswordSaysSo()
    {
        cfb::File container;
        container.entries.resize(3);
        container.entries[0].type = cfb::Entry::Root;
        container.entries[0].name = QStringLiteral("Root Entry");
        container.entries[0].children = {1, 2};
        container.entries[1].name = QStringLiteral("EncryptionInfo");
        container.entries[1].data = QByteArray(64, '\x04');
        container.entries[2].name = QStringLiteral("EncryptedPackage");
        container.entries[2].data = QByteArray(4096, '\x05');
        const QString said = refusalOf(cfb::write(container), QStringLiteral("locked.xlsx"));
        QVERIFY2(said.contains(QLatin1String("protected")), qPrintable(said));
    }

    void aCompoundFileWithNoWorkbookSaysSo()
    {
        cfb::File container;
        container.entries.resize(2);
        container.entries[0].type = cfb::Entry::Root;
        container.entries[0].name = QStringLiteral("Root Entry");
        container.entries[0].children = {1};
        container.entries[1].name = QStringLiteral("Contents");
        container.entries[1].data = QByteArray(4096, 'x');
        const QString said = refusalOf(cfb::write(container), QStringLiteral("other.xls"));
        QVERIFY2(said.contains(QLatin1String("no workbook in it")), qPrintable(said));
    }

    // A file that can't be opened, asked for while a workbook is open, costs that workbook nothing: it is still there, still the one in the window, and has its changes.
    void aFileThatCantBeReadLeavesTheOpenWorkbookAlone()
    {
        EditWindow e;
        QVERIFY(e.open(editBook()));
        e.select(QStringLiteral("D1"));
        e.enter(QStringLiteral("5"));
        QVERIFY(e.settle());
        const QString broken = e.folder.write(QStringLiteral("broken.xlsx"), QByteArray("PK\x03\x04 and then nothing a package has"));
        const int told = e.win.told.size();
        e.win.w.openFile(broken);
        QTRY_COMPARE(e.win.told.size(), told + 1);
        QVERIFY2(e.win.told.last().contains(QLatin1String("broken.xlsx")), qPrintable(e.win.told.last()));
        QVERIFY2(e.win.told.last().contains(QLatin1String("The file is damaged: it starts like a zip package (.xlsx or .xlsm), but its contents can't be read. It may have been cut short when it was downloaded or copied. "
                                                         "If you have the original, copy it again.")),
                 qPrintable(e.win.told.last()));
        QVERIFY(e.win.w.hasWorkbook());
        QVERIFY(e.win.w.isModified());
        QCOMPARE(e.valueAt(QStringLiteral("D1")), QStringLiteral("n:5"));
    }

    // The kind of a workbook file is the type of its main part; the dialogs offer the templates, and a name's ending names its kind.
    void theKindOfAWorkbookFileComesFromTheTypeOfItsMainPart()
    {
        QCOMPARE(crunch::workbookKindOfType(QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml")), QStringLiteral("xlsx"));
        QCOMPARE(crunch::workbookKindOfType(QStringLiteral("application/vnd.ms-excel.sheet.macroEnabled.main+xml")), QStringLiteral("xlsm"));
        QCOMPARE(crunch::workbookKindOfType(QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.template.main+xml")), QStringLiteral("xltx"));
        QCOMPARE(crunch::workbookKindOfType(QStringLiteral("application/vnd.ms-excel.template.macroEnabled.main+xml")), QStringLiteral("xltm"));
        QCOMPARE(crunch::workbookKindOfType(QStringLiteral("application/vnd.ms-excel.addin.macroEnabled.main+xml")), QStringLiteral("xlam"));
        QCOMPARE(crunch::workbookKindOfType(QString()), QStringLiteral("xlsx"));
        QVERIFY(crunch::openFilter().contains(QLatin1String("*.xltx")) && crunch::openFilter().contains(QLatin1String("*.xltm")) && crunch::openFilter().contains(QLatin1String("*.xlam")));
        for (const char *name : {"a.xltx", "a.xltm", "a.xlam", "A.XLTM"}) QVERIFY2(crunch::fileKind(QString::fromLatin1(name)) != QLatin1String("other"), name);
        for (const QString &kind : {QStringLiteral("xlsx"), QStringLiteral("xlsm"), QStringLiteral("xltx"), QStringLiteral("xltm"), QStringLiteral("xlam")}) {
            QVERIFY2(crunch::workbookKindFilter(kind).contains(QLatin1String("*.") + kind), qPrintable(kind));
            QVERIFY2(crunch::workbookKindNotice(kind, QStringLiteral("JeffCrunch")).contains(QLatin1String(".") + kind), qPrintable(kind));
        }
    }


    // ---- the kind of the file follows the ending chosen: a template may become a workbook

    void aTemplateIsSavedAsAWorkbookWithTheWorkbooksType()
    {
        const QString sheetType = QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml");
        const QString macroSheetType = QStringLiteral("application/vnd.ms-excel.sheet.macroEnabled.main+xml");
        const QByteArray xltx = repack(editBook(), [](Parts &p) { p[QStringLiteral("[Content_Types].xml")].replace("sheet.main+xml", "template.main+xml"); });
        QString asked;
        QVERIFY(saveAsKind(xltx, QStringLiteral("model.xltx"), QStringLiteral("book.xlsx"), &asked));
        KindOf k = m_kind;
        QCOMPARE(k.type, sheetType);
        QVERIFY(k.reads && !k.project && !k.signature);
        QVERIFY2(asked.isEmpty(), "a template with no macros has nothing to say about them");
        // .xltm as .xlsm keeps the project, its signature, and what names them
        const QByteArray xltm = macroBookOf(QStringLiteral("application/vnd.ms-excel.template.macroEnabled.main+xml"), true);
        QVERIFY(saveAsKind(xltm, QStringLiteral("model.xltm"), QStringLiteral("book.xlsm"), &asked));
        k = m_kind;
        QCOMPARE(k.type, macroSheetType);
        QVERIFY(k.reads && k.project && k.signature && k.projectLink && k.projectType);
        QCOMPARE(m_project, readRaw(xltm).value(QStringLiteral("xl/vbaProject.bin")));
        QVERIFY2(asked.isEmpty(), "nothing is lost, so nothing is asked");
        // .xltm as .xlsx: the person is told, and the copy has no project, no signature, and no link or type that names them
        asked.clear();
        QVERIFY(saveAsKind(xltm, QStringLiteral("model.xltm"), QStringLiteral("book.xlsx"), &asked));
        k = m_kind;
        QCOMPARE(k.type, sheetType);
        QVERIFY(k.reads && !k.project && !k.signature && !k.projectLink && !k.projectType);
        QVERIFY2(asked.contains(QLatin1String("macros")) && asked.contains(QLatin1String(".xlsx")), qPrintable(asked));
        // the answer "no" writes nothing
        {
            EditWindow e;
            QVERIFY(e.open(xltm, QStringLiteral("model.xltm")));
            e.win.w.setLossAsker([](const QString &, const QString &) { return CrunchWindow::LossAnswer::Cancel; });
            e.select(QStringLiteral("D1"));
            e.enter(QStringLiteral("5"));
            QVERIFY(e.settle());
            QVERIFY(!e.win.w.saveAs(e.folder.dir.filePath(QStringLiteral("no.xlsx"))));
            QVERIFY(!QFileInfo::exists(e.folder.dir.filePath(QStringLiteral("no.xlsx"))));
        }
        // an add-in as .xlsm keeps its project; a workbook with macros as .xlsx loses it, with the question
        const QByteArray xlam = macroBookOf(QStringLiteral("application/vnd.ms-excel.addin.macroEnabled.main+xml"), false);
        asked.clear();
        QVERIFY(saveAsKind(xlam, QStringLiteral("tool.xlam"), QStringLiteral("tool.xlsm"), &asked));
        k = m_kind;
        QCOMPARE(k.type, macroSheetType);
        QVERIFY(k.reads && k.project && k.projectLink && asked.isEmpty());
        asked.clear();
        QVERIFY(saveAsKind(macroBookOf(macroSheetType, true), QStringLiteral("m.xlsm"), QStringLiteral("m.xlsx"), &asked));
        k = m_kind;
        QCOMPARE(k.type, sheetType);
        QVERIFY(k.reads && !k.project && !k.signature && !k.projectLink && !k.projectType);
        QVERIFY(asked.contains(QLatin1String("macros")));
        // a template cannot become an add-in, nor a workbook a template: refused, with the kinds it may be named
        EditWindow e;
        QVERIFY(e.open(xltx, QStringLiteral("model.xltx")));
        QVERIFY(!e.win.w.saveAs(e.folder.dir.filePath(QStringLiteral("x.xlam"))));
        QVERIFY2(e.win.told.last().contains(QLatin1String(".xltx")) && e.win.told.last().contains(QLatin1String(".xlsx")), qPrintable(e.win.told.last()));
    }

    // After a template is saved as a workbook the window holds a workbook: Save writes a workbook again.
    void afterSavingATemplateAsAWorkbookSaveWritesAWorkbook()
    {
        const QByteArray xltx = repack(editBook(), [](Parts &p) { p[QStringLiteral("[Content_Types].xml")].replace("sheet.main+xml", "template.main+xml"); });
        EditWindow e;
        QVERIFY(e.open(xltx, QStringLiteral("model.xltx")));
        e.select(QStringLiteral("D1"));
        e.enter(QStringLiteral("5"));
        QVERIFY(e.settle());
        const QString target = e.folder.dir.filePath(QStringLiteral("book.xlsx"));
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.saveAs(target));
        QVERIFY(savedOk(saved));
        e.select(QStringLiteral("D2"));
        e.enter(QStringLiteral("6"));
        QVERIFY(e.settle());
        QVERIFY(e.win.w.save());
        QVERIFY(savedOk(saved));
        const QString type = kindOf(target).type;
        QVERIFY2(type.contains(QLatin1String("sheet.main+xml")) && !type.contains(QLatin1String("template")), qPrintable(type));
    }

    // ---- the words for a file that can't be read, each true to what is wrong

    void zipThatIsNotWholeIsToldAsWhatIsWrongWithIt()
    {
        const QByteArray whole = editBook();
        // zip64: the record at the end says to look in the other record
        QString said = refusalOf(patched(whole, [](QByteArray &z) {
                                     const qsizetype eocd = findLast(z, "PK\x05\x06");
                                     z[eocd + 10] = char(0xFF);
                                     z[eocd + 11] = char(0xFF);
                                 }),
                                 QStringLiteral("big.xlsx"));
        QVERIFY2(said.contains(QLatin1String("can't read yet")) && said.contains(QLatin1String("zip64")) && !said.contains(QLatin1String("cut short")), qPrintable(said));
        // a part packed by method 9 (deflate64)
        said = refusalOf(patched(whole, [](QByteArray &z) { z[findLast(z, "PK\x01\x02") + 10] = char(9); }), QStringLiteral("nine.xlsx"));
        QVERIFY2(said.contains(QLatin1String("packed in a way")) && !said.contains(QLatin1String("cut short")), qPrintable(said));
        // a local header that is not one
        said = refusalOf(patched(whole, [](QByteArray &z) {
                             const qsizetype central = findLast(z, "PK\x01\x02");
                             const qsizetype local = qFromLittleEndian<quint32>(z.constData() + central + 42);
                             z[local] = 'X';
                         }),
                         QStringLiteral("local.xlsx"));
        QVERIFY2(said.contains(QLatin1String("list of parts")) && said.contains(QLatin1String("damaged")) && !said.contains(QLatin1String("cut short")), qPrintable(said));
        // an entry whose data goes past the end of the file
        said = refusalOf(patched(whole, [](QByteArray &z) {
                             const qsizetype central = findLast(z, "PK\x01\x02");
                             z[central + 20] = char(0xF0);
                             z[central + 21] = char(0xFF);
                             z[central + 22] = char(0xFF);
                             z[central + 23] = char(0x0F);
                         }),
                         QStringLiteral("long.xlsx"));
        QVERIFY2(said.contains(QLatin1String("damaged")) && said.contains(QLatin1String("not all there")) && !said.contains(QLatin1String("cut short")), qPrintable(said));
        // the end of the file gone: cut short
        said = refusalOf(whole.left(whole.size() - 30), QStringLiteral("cut.xlsx"));
        QVERIFY2(said.contains(QLatin1String("cut short")), qPrintable(said));
    }

    void aCompoundFileWhoseWorkbookCantBeReadIsDamagedNotWithoutOne()
    {
        cfb::File container;
        container.entries.resize(2);
        container.entries[0].type = cfb::Entry::Root;
        container.entries[0].name = QStringLiteral("Root Entry");
        container.entries[0].children = {1};
        container.entries[1].name = QStringLiteral("Workbook");   // (a real stream, of regular sectors)
        container.entries[1].data = QByteArray(8192, 'x');
        QByteArray file = cfb::write(container);
        // its first sector is moved past the end of the file: the stream is there, and its sectors are not
        QByteArray name;
        for (QChar c : QStringLiteral("Workbook")) name.append(char(c.unicode() & 0xFF)), name.append('\0');
        const qsizetype entry = file.indexOf(name);
        QVERIFY(entry >= 0);
        qToLittleEndian<quint32>(0x00FFFF00u, file.data() + entry + 116);
        const QString said = refusalOf(file, QStringLiteral("odd.xls"));
        QVERIFY2(said.contains(QLatin1String("damaged")) && !said.contains(QLatin1String("no workbook in it")), qPrintable(said));
    }

    void textDocumentsAndPresentationsWithMacrosAreNamedToo()
    {
        for (const auto &[type, word] : {std::pair<QString, QString>{QStringLiteral("application/vnd.ms-word.document.macroEnabled.main+xml"), QStringLiteral(".docm")},
                                         {QStringLiteral("application/vnd.ms-powerpoint.presentation.macroEnabled.main+xml"), QStringLiteral(".pptm")}}) {
            const QByteArray other = repack(editBook(), [&](Parts &p) {
                p[QStringLiteral("[Content_Types].xml")].replace("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml", type.toUtf8());
                p[QStringLiteral("xl/workbook.xml")] = "<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"><w:body/></w:document>";
            });
            const QString said = refusalOf(other, QStringLiteral("x.xlsx"));
            QVERIFY2(said.contains(word) && said.contains(QLatin1String("not a workbook")), qPrintable(said));
        }
    }

    // A workbook of 1,000 sheets (the most a workbook may have) is asked about before a .csv is written, and the question does not make the window wait.
    void theQuestionBeforeACsvOfAHugeWorkbookIsQuick()
    {
        QVector<QByteArray> sheets;
        for (int i = 0; i < 1000; ++i) sheets << worksheet(QStringLiteral("<row r=\"1\"><c r=\"A1\"><v>%1</v></c></row>").arg(i));
        const QByteArray book = repack(buildXlsx(sheets), [](Parts &p) {
            for (int i = 1; i <= 1000; ++i) {
                relate(p, QStringLiteral("xl/worksheets/_rels/sheet%1.xml.rels").arg(i), QStringLiteral("rId1"), QStringLiteral("printerSettings"), QStringLiteral("../printerSettings/p.bin"));
                relate(p, QStringLiteral("xl/worksheets/_rels/sheet%1.xml.rels").arg(i), QStringLiteral("rId2"), QStringLiteral("hyperlink"), QStringLiteral("https://example.test/"), true);
            }
            relate(p, QStringLiteral("xl/worksheets/_rels/sheet1000.xml.rels"), QStringLiteral("rId3"), QStringLiteral("comments"), QStringLiteral("../comments1.xml"));
        });
        if (qEnvironmentVariableIsSet("JC_KEEP_DUMP")) {
            QFile dump(qEnvironmentVariable("JC_KEEP_DUMP") + QStringLiteral("/huge.xlsx"));
            if (dump.open(QIODevice::WriteOnly)) dump.write(book);
        }
        EditWindow e;
        QVERIFY(e.open(book, QStringLiteral("huge.xlsx")));
        QString text;
        e.win.w.setLossAsker([&](const QString &, const QString &t) {
            text = t;
            return CrunchWindow::LossAnswer::Cancel;
        });
        QElapsedTimer clock;
        clock.start();
        e.win.w.saveAs(e.folder.dir.filePath(QStringLiteral("huge.csv")));
        qInfo("the question about a .csv of 1,000 sheets took %lld ms", clock.elapsed());
        QVERIFY2(text.contains(QLatin1String("999 other sheets")) && text.contains(QLatin1String("notes")), qPrintable(text));
    }

private:
    // What a saved file says of its kind: the type of its main part, whether the project is there (the part, its signature, the links and types that name them), and that it reads.
    struct KindOf {
        QString type;
        bool project = false, signature = false, projectLink = false, projectType = false;
        bool reads = false;
    };
    static KindOf kindOf(const QString &path)
    {
        KindOf k;
        const Parts p = readParts(path);
        const QString types = QString::fromUtf8(p.value(QStringLiteral("[Content_Types].xml")));
        static const QRegularExpression main(QStringLiteral("PartName=\"/xl/workbook\\.xml\"\\s+ContentType=\"([^\"]*)\""));
        k.type = main.match(types).captured(1);
        k.project = p.contains(QStringLiteral("xl/vbaProject.bin"));
        k.signature = p.contains(QStringLiteral("xl/vbaProjectSignature.bin")) || p.contains(QStringLiteral("xl/_rels/vbaProject.bin.rels"));
        k.projectLink = QString::fromUtf8(p.value(kBookRels)).contains(QLatin1String("vbaProject"));
        k.projectType = types.contains(QLatin1String("vbaProject"));
        jp::office::Package package;
        QString why;
        jp::office::sheet::Workbook book;
        k.reads = package.readLazyFile(path, &why) && book.open(package, &why);
        return k;
    }
    // Opens `book` under `name`, edits a cell, saves it as `target` (answering the question about macros as `answer`), and says whether it was written.
    bool saveAsKind(const QByteArray &book, const QString &name, const QString &target, QString *asked, CrunchWindow::LossAnswer answer = CrunchWindow::LossAnswer::Continue)
    {
        EditWindow e;
        if (!e.open(book, name)) return false;
        e.win.w.setLossAsker([&](const QString &, const QString &text) {
            if (asked) *asked = text;
            return answer;
        });
        e.select(QStringLiteral("D1"));
        e.enter(QStringLiteral("5"));
        if (!e.settle()) return false;
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        const QString path = e.folder.dir.filePath(target);
        if (!e.win.w.saveAs(path)) return false;
        if (!savedOk(saved)) return false;
        m_kind = kindOf(path);
        m_project = rawOf(path).value(QStringLiteral("xl/vbaProject.bin"));
        return true;
    }
    KindOf m_kind;
    QByteArray m_project;

    static QByteArray patched(QByteArray zip, const std::function<void(QByteArray &)> &change)
    {
        change(zip);
        return zip;
    }
    static qsizetype findLast(const QByteArray &zip, const char *signature) { return zip.lastIndexOf(QByteArray(signature, 4)); }

    static Parts readParts(const QString &path)
    {
        QFile f(path);
        Parts out;
        if (f.open(QIODevice::ReadOnly)) readZip(f.readAll(), out);
        return out;
    }
    static QByteArray rawBytes(const QString &path)
    {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }
    static Parts readRaw(const QByteArray &zip)
    {
        Parts out;
        QVector<ZipEntry> dir;
        if (readZipDirectory(zip, &dir))
            for (const ZipEntry &e : dir) out.insert(e.name, zip.mid(int(e.dataAt), int(e.csize)));
        return out;
    }
    static Parts rawOf(const QString &path)
    {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? readRaw(f.readAll()) : Parts();
    }

    // Opens the workbook, types `text` in `cell`, saves over the file, and checks: every part but those a save rewrites is the old one to the byte (as it is stored, compressed), the
    // sheet that was edited is the old one but for its cells, and the part list is the old list.
    void keepsWhatItDoesNotEdit(const QByteArray &book, const QString &cell, const QString &text, const QString &name = QStringLiteral("book.xlsx"))
    {
        if (qEnvironmentVariableIsSet("JC_KEEP_DUMP")) {
            QFile dump(qEnvironmentVariable("JC_KEEP_DUMP") + QLatin1Char('/') + QTest::currentTestFunction() + QStringLiteral(".xlsx"));
            if (dump.open(QIODevice::WriteOnly)) dump.write(book);
        }
        EditWindow e;
        QVERIFY(e.open(book, name));
        e.select(cell);
        e.enter(text);
        QVERIFY(e.settle());
        QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
        QVERIFY(e.win.w.save());
        QVERIFY2(savedOk(saved), "the save failed");
        const Parts oldRaw = readRaw(book), newRaw = rawOf(e.path);
        QStringList missing, changed;
        // (what a save of a cell edit may write anew: the sheet, the shared strings, the styles, the calculation chain, the workbook part, its relationships, the types, and the properties)
        static const QRegularExpression rewritten(QStringLiteral("^(xl/worksheets/sheet1\\.xml|xl/sharedStrings\\.xml|xl/styles\\.xml|xl/calcChain\\.xml|xl/workbook\\.xml|xl/_rels/workbook\\.xml\\.rels|\\[Content_Types\\]\\.xml|docProps/(core|app)\\.xml)$"));
        for (auto it = oldRaw.begin(); it != oldRaw.end(); ++it) {
            if (!newRaw.contains(it.key())) {
                if (it.key() != QLatin1String("xl/calcChain.xml")) missing << it.key();
            } else if (!rewritten.match(it.key()).hasMatch() && newRaw.value(it.key()) != it.value()) {
                changed << it.key();
            }
        }
        QVERIFY2(missing.isEmpty(), qPrintable(QStringLiteral("gone: ") + missing.join(QLatin1String(", "))));
        QVERIFY2(changed.isEmpty(), qPrintable(QStringLiteral("changed: ") + changed.join(QLatin1String(", "))));
        for (auto it = newRaw.begin(); it != newRaw.end(); ++it) QVERIFY2(oldRaw.contains(it.key()), qPrintable(QStringLiteral("new: ") + it.key()));
        // the sheet: all that is not a cell is as it was
        Parts oldDecoded, newDecoded;
        readZip(book, oldDecoded);
        QFile f(e.path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        readZip(f.readAll(), newDecoded);
        const QByteArray oldSkeleton = skeleton(oldDecoded.value(kSheet)), newSkeleton = skeleton(newDecoded.value(kSheet));
        if (oldSkeleton != newSkeleton) {
            qsizetype at = 0;
            while (at < oldSkeleton.size() && at < newSkeleton.size() && oldSkeleton[at] == newSkeleton[at]) ++at;
            QFAIL(qPrintable(QStringLiteral("the sheet is not as it was, from byte %1:\n  was %2\n  now %3")
                                 .arg(at).arg(QString::fromUtf8(oldSkeleton.mid(std::max<qsizetype>(0, at - 40), 160)), QString::fromUtf8(newSkeleton.mid(std::max<qsizetype>(0, at - 40), 160)))));
        }
        // and every relationship and type the old file had is still there, for the parts that stay
        auto relationships = [](const QByteArray &xml) {
            QStringList out;
            static const QRegularExpression rel(QStringLiteral("<Relationship [^>]*>"));
            auto m = rel.globalMatch(QString::fromUtf8(xml));
            while (m.hasNext()) out << m.next().captured(0);
            return out;
        };
        for (auto it = oldDecoded.begin(); it != oldDecoded.end(); ++it) {
            if (!it.key().endsWith(QLatin1String(".rels"))) continue;
            const QStringList now = relationships(newDecoded.value(it.key()));
            for (const QString &r : relationships(it.value()))
                QVERIFY2(now.contains(r), qPrintable(it.key() + QLatin1String(" lost ") + r));
        }
        const QString typesNow = QString::fromUtf8(newDecoded.value(QStringLiteral("[Content_Types].xml")));
        static const QRegularExpression typeElement(QStringLiteral("<(Default|Override) [^>]*/>"));
        auto it = typeElement.globalMatch(QString::fromUtf8(oldDecoded.value(QStringLiteral("[Content_Types].xml"))));
        while (it.hasNext()) {
            const QString t = it.next().captured(0);
            if (t.contains(QLatin1String("calcChain"))) continue;
            QVERIFY2(typesNow.contains(t), qPrintable(QStringLiteral("types lost ") + t));
        }
    }
};

JP_TEST_CLASS(CrunchKeepTests)
#include "tst_crunch_keep.moc"
