#pragma once
// Files of our own making for the tests of Insert > Chart > From File (core/chartimport.h): a presentation, a document, and a workbook that each hold charts, built in code as the writers of
// other programs write them: a chart part that reads the cells of a small workbook kept beside it (a presentation's and a document's), or the cells of the workbook itself.

#include "chartembedhelpers.h"
#include "office/chart_write.h"
#include "office/package.h"
#include "sheet/chartops.h"

#include <QByteArray>
#include <QString>
#include <QStringList>

namespace jp::testing {

inline QString relBase() { return QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/"); }
inline QString headXml() { return QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"); }
inline QString chartType() { return QStringLiteral("application/vnd.openxmlformats-officedocument.drawingml.chart+xml"); }

// A chart part: two series (Sales 1 2 3 and Costs 4 5 6) over Q1 to Q3 that read the cells of Sheet1 (the cells of salesBook), naming the workbook relationship `externalId` when it is not empty.
// `form` makes a column, a pie, and the rest.
inline QByteArray readingChartPart(const QString &externalId = QStringLiteral("rId1"), office::sheet::ChartForm form = office::sheet::ChartForm::Column)
{
    office::sheet::ChartData data;
    data.categories = {QStringLiteral("Q1"), QStringLiteral("Q2"), QStringLiteral("Q3")};
    data.seriesNames = {QStringLiteral("Sales"), QStringLiteral("Costs")};
    data.values = {{1, 2, 3}, {4, 5, 6}};
    office::Chart chart = office::sheet::chartOfData(form, data, office::defaultTheme());
    const QStringList columns = {QStringLiteral("B"), QStringLiteral("C")};
    for (int i = 0; i < int(chart.plots[0].series.size()); ++i) {
        office::ChartSeries &s = chart.plots[0].series[i];
        s.nameRef = QStringLiteral("Sheet1!$%1$1").arg(columns[i]);
        s.categoryRef = QStringLiteral("Sheet1!$A$2:$A$4");
        s.valueRef = QStringLiteral("Sheet1!$%1$2:$%1$4").arg(columns[i]);
    }
    chart.externalDataId = externalId;
    return office::writeChartPart(chart);
}

// A chart part of a kind that is not drawn (a surface chart), as a file would hold it.
inline QByteArray surfaceChartPart()
{
    return (headXml() + QStringLiteral("<c:chartSpace xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\"><c:chart><c:plotArea><c:layout/>"
                                       "<c:surfaceChart><c:wireframe val=\"0\"/><c:ser><c:idx val=\"0\"/><c:order val=\"0\"/><c:val><c:numLit><c:ptCount val=\"2\"/><c:pt idx=\"0\"><c:v>1</c:v></c:pt><c:pt idx=\"1\"><c:v>2</c:v></c:pt></c:numLit></c:val></c:ser>"
                                       "<c:axId val=\"1\"/><c:axId val=\"2\"/><c:axId val=\"3\"/></c:surfaceChart></c:plotArea></c:chart></c:chartSpace>")).toUtf8();
}

struct ChartsInPresentation {
    int slides = 3;
    QVector<int> chartOnSlide = {1};   // the slides (from 1) that hold a chart
    bool workbook = true;              // each chart names a workbook kept beside it
    bool linkedWorkbook = false;       // the workbook is a link to another file (never followed)
    int extraParts = 0;                // parts the chart relates to besides its workbook (a style part each)
    qint64 extraPartBytes = 0;         // each extra part holds this many bytes once inflated (they compress to almost nothing)
    qint64 listPadding = 0;            // bytes of padding in the part that lists the slides
    int slideIds = 0;                  // when above 0: the list names this many slides, each the first
    bool missingBook = false;          // the chart names a workbook part that the file does not have
    QByteArray part;                   // the chart part (default readingChartPart)
};

// A presentation: `slides` slides, each chart's part /ppt/charts/chartN.xml with its workbook /ppt/embeddings/bookN.xlsx (salesBook).
inline QByteArray presentationWithCharts(const ChartsInPresentation &c = ChartsInPresentation())
{
    office::PackageWriter w;
    const QString ns = QStringLiteral("xmlns:p=\"http://schemas.openxmlformats.org/presentationml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\"");
    QString ids;
    for (int i = 1; i <= (c.slideIds > 0 ? c.slideIds : c.slides); ++i) ids += QStringLiteral("<p:sldId id=\"%1\" r:id=\"rId%2\"/>").arg(255 + i).arg(c.slideIds > 0 ? 1 : i);
    const QString padding = c.listPadding > 0 ? QStringLiteral("<!--") + QString(int(c.listPadding), QLatin1Char('x')) + QStringLiteral("-->") : QString();
    w.addPart(QStringLiteral("/ppt/presentation.xml"), (headXml() + QStringLiteral("<p:presentation %1><p:sldIdLst>%2</p:sldIdLst><p:sldSz cx=\"9144000\" cy=\"6858000\"/>%3</p:presentation>").arg(ns, ids, padding)).toUtf8(),
              QStringLiteral("application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"));
    w.addRelationship(QStringLiteral("/"), relBase() + QStringLiteral("officeDocument"), QStringLiteral("/ppt/presentation.xml"));
    const QByteArray chart = c.part.isEmpty() ? readingChartPart(c.workbook ? QStringLiteral("rId1") : QString()) : c.part;
    for (int i = 1; i <= c.slides; ++i) {
        const QString slide = QStringLiteral("/ppt/slides/slide%1.xml").arg(i);
        w.addPart(slide, (headXml() + QStringLiteral("<p:sld %1><p:cSld><p:spTree><p:nvGrpSpPr><p:cNvPr id=\"1\" name=\"\"/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr/></p:spTree></p:cSld></p:sld>").arg(ns)).toUtf8(),
                  QStringLiteral("application/vnd.openxmlformats-officedocument.presentationml.slide+xml"));
        w.addRelationship(QStringLiteral("/ppt/presentation.xml"), relBase() + QStringLiteral("slide"), slide);
        if (!c.chartOnSlide.contains(i)) continue;
        const QString part = QStringLiteral("/ppt/charts/chart%1.xml").arg(i);
        w.addPart(part, chart, chartType());
        w.addRelationship(slide, relBase() + QStringLiteral("chart"), part);
        if (c.workbook) {
            if (c.missingBook) {
                w.addRelationshipWithId(part, QStringLiteral("rId1"), relBase() + QStringLiteral("package"), QStringLiteral("/ppt/embeddings/gone.xlsx"));
            } else if (c.linkedWorkbook) {
                w.addRelationshipWithId(part, QStringLiteral("rId1"), relBase() + QStringLiteral("oleObject"), QStringLiteral("file:///etc/not-fetched.xlsx"), true);
            } else {
                const QString book = QStringLiteral("/ppt/embeddings/book%1.xlsx").arg(i);
                w.addPart(book, salesBook(), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet"));
                w.addRelationshipWithId(part, QStringLiteral("rId1"), relBase() + QStringLiteral("package"), book);
            }
        }
        for (int k = 0; k < c.extraParts; ++k) {
            const QString extra = QStringLiteral("/ppt/charts/style%1_%2.xml").arg(i).arg(k);
            QByteArray style("<cs:chartStyle xmlns:cs=\"http://schemas.microsoft.com/office/drawing/2012/chartStyle\"/>");
            if (c.extraPartBytes > 0) style += "<!--" + QByteArray(int(c.extraPartBytes), 'x') + "-->";
            w.addPart(extra, style, QStringLiteral("application/vnd.ms-office.chartstyle+xml"));
            w.addRelationship(part, QStringLiteral("http://schemas.microsoft.com/office/2011/relationships/chartStyle"), extra);
        }
    }
    return w.finish();
}

// A document with `charts` charts in its paragraphs (each after a paragraph of its own), each with the workbook beside it.
inline QByteArray documentWithCharts(int charts = 2, qint64 paddingChars = 0)
{
    office::PackageWriter w;
    const QString ns = QStringLiteral("xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
                                      "xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\"");
    QString body;
    if (paddingChars > 0) body += QStringLiteral("<w:p><w:r><w:t>") + QString(int(paddingChars), QLatin1Char('x')) + QStringLiteral("</w:t></w:r></w:p>");
    for (int i = 1; i <= charts; ++i)
        body += QStringLiteral("<w:p><w:r><w:t>Text %1</w:t></w:r></w:p><w:p><w:r><w:drawing><wp:inline xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\"><wp:extent cx=\"4572000\" cy=\"2743200\"/>"
                               "<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/chart\"><c:chart r:id=\"rId%1\"/></a:graphicData></a:graphic></wp:inline></w:drawing></w:r></w:p>").arg(i);
    w.addPart(QStringLiteral("/word/document.xml"), (headXml() + QStringLiteral("<w:document %1><w:body>%2</w:body></w:document>").arg(ns, body)).toUtf8(),
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), relBase() + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    for (int i = 1; i <= charts; ++i) {
        const QString part = QStringLiteral("/word/charts/chart%1.xml").arg(i), book = QStringLiteral("/word/embeddings/book%1.xlsx").arg(i);
        w.addPart(part, readingChartPart(), chartType());
        w.addPart(book, salesBook(), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet"));
        w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rId%1").arg(i), relBase() + QStringLiteral("chart"), part);
        w.addRelationshipWithId(part, QStringLiteral("rId1"), relBase() + QStringLiteral("package"), book);
    }
    return w.finish();
}

// A workbook with sheet "Q1" (the cells of salesBook), a drawing on it holding a chart that reads them, and a chart sheet "Chart1" that holds a second chart.
// `padding`: bytes of padding in the part that lists the sheets; `firstChart`: the part of the first chart when it is not the usual; `sheetNames` above 0: the list names this many sheets (each a sheet with no chart) before the two it has.
inline QByteArray workbookWithCharts(qint64 padding = 0, int sheetNames = 0, const QByteArray &firstChart = QByteArray())
{
    office::PackageWriter w;
    const QString ns = QStringLiteral("xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"");
    w.addPart(QStringLiteral("/xl/workbook.xml"), (headXml() + QStringLiteral("<workbook %1><sheets>%2<sheet name=\"Q1\" sheetId=\"1\" r:id=\"rId1\"/><sheet name=\"Chart1\" sheetId=\"2\" r:id=\"rId2\"/></sheets>%3</workbook>").arg(ns, QStringLiteral("<sheet name=\"Again\" sheetId=\"3\" r:id=\"rId3\"/>").repeated(sheetNames),
                                                                                                                                                  padding > 0 ? QStringLiteral("<!--") + QString(int(padding), QLatin1Char('x')) + QStringLiteral("-->") : QString())).toUtf8(),
              QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"));
    w.addRelationship(QStringLiteral("/"), relBase() + QStringLiteral("officeDocument"), QStringLiteral("/xl/workbook.xml"));
    const QByteArray book = salesBook();
    office::Package p;
    p.read(book);
    w.addPart(QStringLiteral("/xl/worksheets/sheet1.xml"), p.part(QStringLiteral("/xl/worksheets/sheet1.xml")), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"));
    w.addPart(QStringLiteral("/xl/chartsheets/sheet2.xml"), (headXml() + QStringLiteral("<chartsheet %1><drawing r:id=\"rId1\"/></chartsheet>").arg(ns)).toUtf8(),
              QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.chartsheet+xml"));
    w.addRelationshipWithId(QStringLiteral("/xl/workbook.xml"), QStringLiteral("rId1"), relBase() + QStringLiteral("worksheet"), QStringLiteral("/xl/worksheets/sheet1.xml"));
    w.addRelationshipWithId(QStringLiteral("/xl/workbook.xml"), QStringLiteral("rId2"), relBase() + QStringLiteral("chartsheet"), QStringLiteral("/xl/chartsheets/sheet2.xml"));
    // (the sheets a long list repeats hold no chart)
    w.addPart(QStringLiteral("/xl/worksheets/sheet3.xml"), (headXml() + QStringLiteral("<worksheet %1><sheetData/></worksheet>").arg(ns)).toUtf8(), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"));
    w.addRelationshipWithId(QStringLiteral("/xl/workbook.xml"), QStringLiteral("rId3"), relBase() + QStringLiteral("worksheet"), QStringLiteral("/xl/worksheets/sheet3.xml"));
    const QString drawingType = QStringLiteral("application/vnd.openxmlformats-officedocument.drawing+xml");
    for (int i = 1; i <= 2; ++i) {
        const QString drawing = QStringLiteral("/xl/drawings/drawing%1.xml").arg(i), chart = QStringLiteral("/xl/charts/chart%1.xml").arg(i);
        w.addPart(drawing, (headXml() + QStringLiteral("<xdr:wsDr xmlns:xdr=\"http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing\"/>")).toUtf8(), drawingType);
        w.addPart(chart, i == 1 && !firstChart.isEmpty() ? firstChart : readingChartPart(QString(), i == 1 ? office::sheet::ChartForm::Column : office::sheet::ChartForm::Line), chartType());
        w.addRelationship(i == 1 ? QStringLiteral("/xl/worksheets/sheet1.xml") : QStringLiteral("/xl/chartsheets/sheet2.xml"), relBase() + QStringLiteral("drawing"), drawing);
        w.addRelationship(drawing, relBase() + QStringLiteral("chart"), chart);
    }
    return w.finish();
}

// A package of `parts` small parts that is no presentation, document, or workbook (it has more parts than a file may).
inline QByteArray packageOfManyParts(int parts)
{
    office::PackageWriter w;
    for (int i = 0; i < parts; ++i) w.addPart(QStringLiteral("/data/p%1.xml").arg(i), QByteArray("<a/>"), QStringLiteral("application/xml"));
    return w.finish();
}

} // namespace jp::testing

#include "app/chartfromfile.h"

#include <QFile>
#include <QTemporaryDir>

namespace jp::testing {

// Writes `bytes` to a file of the folder and says where.
inline QString writeChartFile(const QTemporaryDir &dir, const QString &name, const QByteArray &bytes)
{
    QFile f(dir.filePath(name));
    if (!f.open(QIODevice::WriteOnly)) return QString();
    f.write(bytes);
    return f.fileName();
}

// What the command asks of a person, answered for a test: the file to pick, and which of the listed charts to choose; what the command listed and what it refused in words are kept. Puts the
// real questions back when it goes out of scope.
struct ChartFileAnswers {
    QString file;
    int choice = 0;
    QStringList refused;
    QStringList listed;   // "Chart 1, Slide 1" for each listed chart of the last list shown
    int listsShown = 0;
    ChartFileAnswers(const QString &path, int pick) : file(path), choice(pick)
    {
        ChartFromFileSeam seam;
        seam.pickFile = [this] { return file; };
        seam.pickChart = [this](const ChartFile &f) {
            ++listsShown;
            listed.clear();
            for (const ListedChart &c : f.charts) listed << c.name + QStringLiteral(", ") + c.where;
            return choice;
        };
        seam.refuse = [this](const QString &text) { refused << text; };
        setChartFromFileSeamForTest(seam);
    }
    ~ChartFileAnswers() { setChartFromFileSeamForTest(ChartFromFileSeam()); }
    ChartFileAnswers(const ChartFileAnswers &) = delete;
    ChartFileAnswers &operator=(const ChartFileAnswers &) = delete;
};

} // namespace jp::testing
