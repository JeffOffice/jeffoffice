#include "core/chartimport.h"

#include "core/chartobject.h"
#include "core/items.h"
#include "office/chart_write.h"
#include "io/zipindex.h"
#include "sheet/chartembed.h"
#include "sheet/chartops.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFileInfo>
#include <QJsonArray>
#include <QXmlStreamReader>
#include <atomic>

namespace jp {

QString chartShownAsItIsText(const office::Chart &chart, const QByteArray &workbook)
{
    QString why = office::sheet::chartDataProblem(chart, nullptr, workbook);
    if (why.isEmpty()) why = QCoreApplication::translate("jp::ChartActions", "This chart has parts that are kept as they are, so its numbers can't be changed here.");
    return QCoreApplication::translate("jp::ChartFile", "This chart is shown as it is. %1").arg(why);
}

namespace {
std::atomic<qint64> g_taken{0};
}

bool keepChartParts(const office::Package &pkg, const QString &part, QJsonObject *parts, QSet<QString> *seen, qint64 *bytes, int depth, const ChartPartLimits &limits, ChartKeepFault *fault)
{
    ChartKeepFault none;
    if (!fault) fault = &none;
    if (seen->contains(part.toLower())) return true;
    if (!pkg.hasPart(part)) {
        *fault = ChartKeepFault::Missing;
        return false;
    }
    if (depth > limits.depth || seen->size() >= limits.parts) {
        *fault = ChartKeepFault::TooMany;
        return false;
    }
    seen->insert(part.toLower());
    // (The size the file states is asked first: the package inflates no more than it, and a part that does not fit is never inflated.)
    if (*bytes + pkg.partSize(part) > limits.bytes) {
        *fault = ChartKeepFault::TooLarge;
        return false;
    }
    const QByteArray data = pkg.part(part);
    *bytes += data.size();
    QJsonArray links;
    for (const office::Relationship &r : pkg.relationships(part)) {
        QJsonObject link{{"id", r.id}, {"type", r.type}, {"target", r.target}};
        if (r.external) link.insert(QStringLiteral("external"), true);
        else if (!keepChartParts(pkg, r.target, parts, seen, bytes, depth + 1, limits, fault)) return false;
        links.append(link);
    }
    parts->insert(part, QJsonObject{{"type", pkg.contentType(part)}, {"data", QString::fromLatin1(data.toBase64())}, {"sha", QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha1).toHex())}, {"rels", links}});
    return true;
}

namespace {

constexpr const char kContext[] = "jp::ChartFile";

QString say(const char *text) { return QCoreApplication::translate(kContext, text); }

// The id a relationship attribute (r:id) of an element holds, whichever namespace spelling the file uses for relationships.
QString relIdOf(const QXmlStreamAttributes &attrs)
{
    for (const QXmlStreamAttribute &a : attrs)
        if (a.name() == QLatin1String("id") && a.namespaceUri().endsWith(QLatin1String("/relationships"))) return a.value().toString();
    return QString();
}

struct Lister {
    ChartFile &file;
    QSet<QString> seen;

    const office::Package &pkg() const { return *file.package; }
    // Adds the chart part that `rel` names, unless it is listed already; false once the list is full.
    bool add(const office::Relationship &rel, const QString &where)
    {
        if (rel.external || !pkg().hasPart(rel.target) || seen.contains(rel.target.toLower())) return true;
        if (file.charts.size() >= kMostChartsListed) {
            file.more = true;
            return false;
        }
        seen.insert(rel.target.toLower());
        file.charts.append({rel.target, QCoreApplication::translate(kContext, "Chart %1").arg(file.charts.size() + 1), where});
        return true;
    }
    bool addAll(const QString &owner, const QString &where)
    {
        for (const office::Relationship &r : pkg().relationshipsOfType(owner, QStringLiteral("/chart")))
            if (!add(r, where)) return false;
        return true;
    }

    // Whether the part that says what the file holds may be looked through; if not, the file is too large to look through.
    bool lookable(const QString &main)
    {
        if (!pkg().hasPart(main)) return false;
        if (pkg().partSize(main) > kMostListPartBytes) {
            file.tooLarge = true;
            return false;
        }
        return true;
    }

    void presentation(const QString &main)
    {
        if (!lookable(main)) return;
        const QByteArray xml = pkg().part(main);
        ++file.partsRead;
        QXmlStreamReader r(xml);
        int slide = 0;
        while (!r.atEnd()) {
            if (r.readNext() != QXmlStreamReader::StartElement || r.name() != QLatin1String("sldId")) continue;
            const office::Relationship rel = pkg().relationship(main, relIdOf(r.attributes()));
            if (rel.id.isEmpty() || rel.external || !rel.type.endsWith(QLatin1String("/slide"))) continue;
            if (slide >= kMostSlidesListed) {
                file.tooLarge = true;
                return;
            }
            ++slide;
            if (!addAll(rel.target, QCoreApplication::translate(kContext, "Slide %1").arg(slide))) return;
        }
    }

    void workbook(const QString &main)
    {
        if (!lookable(main)) return;
        const QByteArray xml = pkg().part(main);
        ++file.partsRead;
        QXmlStreamReader r(xml);
        int sheets = 0;
        while (!r.atEnd()) {
            if (r.readNext() != QXmlStreamReader::StartElement || r.name() != QLatin1String("sheet")) continue;
            const QString name = r.attributes().value(QLatin1String("name")).toString();
            const office::Relationship rel = pkg().relationship(main, relIdOf(r.attributes()));
            if (rel.id.isEmpty() || rel.external) continue;
            if (sheets >= kMostSheetsListed) {
                file.tooLarge = true;
                return;
            }
            ++sheets;
            const bool chartSheet = rel.type.endsWith(QLatin1String("/chartsheet"));
            const QString where = chartSheet ? QCoreApplication::translate(kContext, "Chart sheet \"%1\"").arg(name) : QCoreApplication::translate(kContext, "Sheet \"%1\"").arg(name);
            for (const office::Relationship &d : pkg().relationshipsOfType(rel.target, QStringLiteral("/drawing")))
                if (!d.external && !addAll(d.target, where)) return;
        }
    }

    void document(const QString &main)
    {
        if (!pkg().hasPart(main)) return;
        const std::unique_ptr<QIODevice> device = pkg().openPart(main);
        if (!device) return;
        ++file.partsRead;
        QXmlStreamReader r(device.get());
        int paragraph = 0;
        while (!r.atEnd()) {
            if (r.characterOffset() > kMostDocumentCharsListed) {
                file.more = true;
                file.tooLarge = true;
                return;
            }
            if (r.readNext() != QXmlStreamReader::StartElement) continue;
            if (r.name() == QLatin1String("p") && r.namespaceUri().endsWith(QLatin1String("/main"))) {
                ++paragraph;
            } else if (r.name() == QLatin1String("chart") && r.namespaceUri().endsWith(QLatin1String("/chart"))) {
                const office::Relationship rel = pkg().relationship(main, relIdOf(r.attributes()));
                if (rel.id.isEmpty() || !rel.type.endsWith(QLatin1String("/chart"))) continue;
                if (!add(rel, QCoreApplication::translate(kContext, "Paragraph %1").arg(paragraph))) return;
            }
        }
    }
};

// A chart that read cells of a workbook, as the numbers it shows: its references to cells are let go, so its numbers are its own (and read by the data grid as any chart's made here).
void asOwnNumbers(office::Chart &chart)
{
    auto title = [](office::ChartTitle &t) { t.ref.clear(); };
    title(chart.title);
    for (office::ChartAxis &a : chart.axes) title(a.title);
    for (office::ChartPlot &p : chart.plots)
        for (office::ChartSeries &s : p.series) {
            s.nameRef.clear();
            s.categoryRef.clear();
            s.valueRef.clear();
            s.xRef.clear();
            s.sizeRef.clear();
            s.labelCellsRef.clear();
            for (office::ChartErrorBars &e : s.errorBars) {
                e.plusRef.clear();
                e.minusRef.clear();
            }
        }
    chart.clearPartLinks();
}

// The kept parts without their links to other files and web addresses: a chart taken from a file is a copy, and what it named outside the file is not kept (and never fetched).
void withoutExternalLinks(QJsonObject *parts)
{
    for (auto it = parts->begin(); it != parts->end(); ++it) {
        QJsonObject part = it.value().toObject();
        QJsonArray links;
        for (const QJsonValue &v : part.value(QStringLiteral("rels")).toArray())
            if (!v.toObject().value(QStringLiteral("external")).toBool()) links.append(v);
        part[QStringLiteral("rels")] = links;
        it.value() = part;
    }
}

bool isDrawn(const office::Chart &chart)
{
    if (chart.plots.isEmpty()) return false;
    qint64 series = 0;
    for (const office::ChartPlot &p : chart.plots) {
        if (p.type == office::ChartType::Other) return false;
        series += p.series.size();
    }
    return series > 0;
}

QString frameFor(qint64 number)
{
    return QStringLiteral("<p:graphicFrame xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
                          "xmlns:p=\"http://schemas.openxmlformats.org/presentationml/2006/main\"><p:nvGraphicFramePr><p:cNvPr id=\"%1\" name=\"\"/><p:cNvGraphicFramePr/><p:nvPr/></p:nvGraphicFramePr>"
                          "<p:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"0\" cy=\"0\"/></p:xfrm><a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/chart\">"
                          "<c:chart xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\" r:id=\"rId1\"/></a:graphicData></a:graphic></p:graphicFrame>").arg(number);
}

// Whether a package the reader refused is a package that is too large for it (from the directory's sizes and count, as the reader counts them), not one that is damaged.
bool packageIsTooLarge(const QByteArray &zip)
{
    QVector<ZipEntry> entries;
    if (!readZipDirectory(zip, &entries)) return false;
    qint64 inflated = 0;
    int parts = 0;
    for (const ZipEntry &e : std::as_const(entries)) {
        inflated += e.usize;
        if (!e.name.endsWith(QLatin1String(".rels"))) ++parts;
    }
    return inflated > office::Package::kLazyMaxInflated || parts > office::kMostPartsRead;
}

ChartFile refused(const QString &why)
{
    ChartFile f;
    f.problem = why;
    return f;
}

} // namespace

ChartFile openChartFileBytes(const QByteArray &bytes)
{
    ChartFile f;
    f.package = std::make_shared<office::Package>();
    QString error;
    if (!f.package->readLazy(bytes, &error)) {
        if (packageIsTooLarge(bytes)) return refused(say("This file is too large to look through for charts."));
        return refused(say("This file can't be read as a presentation, a document, or a workbook. Charts can be taken from .pptx, .docx, and .xlsx files."));
    }
    const QString main = f.package->mainPart();
    const QString type = main.isEmpty() ? QString() : f.package->contentType(main);
    if (type.contains(QLatin1String("presentationml"))) f.kind = ChartFileKind::Presentation;
    else if (type.contains(QLatin1String("wordprocessingml"))) f.kind = ChartFileKind::Document;
    else if (type.contains(QLatin1String("spreadsheetml"))) f.kind = ChartFileKind::Workbook;
    else return refused(say("This file can't be read as a presentation, a document, or a workbook. Charts can be taken from .pptx, .docx, and .xlsx files."));
    Lister lister{f, {}};
    if (f.kind == ChartFileKind::Presentation) lister.presentation(main);
    else if (f.kind == ChartFileKind::Workbook) lister.workbook(main);
    else lister.document(main);
    if (f.charts.isEmpty() && f.tooLarge)
        return refused(f.kind == ChartFileKind::Document ? say("This document is too long to look through for charts, so none were found.") : say("This file is too large to look through for charts."));
    if (f.charts.isEmpty()) {
        const ChartFileKind kind = f.kind;
        f = refused(kind == ChartFileKind::Presentation ? say("This presentation holds no charts.") : kind == ChartFileKind::Document ? say("This document holds no charts.") : say("This workbook holds no charts."));
    }
    return f;
}

ChartFile openChartFile(const QString &path)
{
    QByteArray bytes;
    QString error;
    if (!office::readWholeFile(path, &bytes, &error)) return refused(error.isEmpty() ? say("This file can't be opened.") : error);
    return openChartFileBytes(bytes);
}

qint64 chartPartsTakenForTest() { return g_taken.load(); }

bool takeChartFromFile(const ChartFile &file, int index, const office::Theme &theme, qint64 frameNumber, bool keepParts, ChartTaken *out)
{
    *out = ChartTaken();
    if (!file.package || index < 0 || index >= file.charts.size()) {
        out->problem = say("That chart is not in the file.");
        return false;
    }
    const office::Package &pkg = *file.package;
    const QString part = file.charts[index].part;
    if (!pkg.hasPart(part)) {
        out->problem = say("That chart is not in the file.");
        return false;
    }
    if (pkg.partSize(part) > office::sheet::kMostChartPartBytes) {
        out->problem = say("That chart is too large to take in, so it was not inserted.");
        return false;
    }
    const QByteArray bytes = pkg.part(part);
    ++g_taken;
    office::Chart &chart = out->chart;
    if (bytes.isEmpty() || !office::readChart(bytes, theme, office::ColorMap(), &chart)) {
        out->problem = say("That chart can't be read, so it was not inserted.");
        return false;
    }
    if (!isDrawn(chart)) {
        out->problem = say("That chart is a kind that can't be drawn yet, so it was not inserted.");
        return false;
    }
    if (!chartIsWithinLimits(chart)) {
        out->problem = say("That chart has more series or points than a chart here can hold, so it was not inserted.");
        return false;
    }
    if (chart.pointsLeftOut) out->told << say("Some points of this chart have looks of their own that are more than a chart keeps, so those points show the look of their series. Format those points again to give them a look.");
    // What the chart keeps of the file it came from: its parts (a workbook behind it, a drawing laid over it) as the file wrote them, kept for saving it again; or, from a workbook (whose cells are
    // the workbook's own, not a small workbook of the chart's), or when the parts are too many or too large, only the numbers the chart shows.
    QJsonObject parts;
    bool kept = false;
    if (file.kind != ChartFileKind::Workbook) {
        if (keepParts) {
            const KeptChartLimits lim = keptChartLimits();
            QSet<QString> seen;
            qint64 total = 0;
            ChartKeepFault fault = ChartKeepFault::None;
            kept = keepChartParts(pkg, part, &parts, &seen, &total, 0, ChartPartLimits{lim.parts, 4, lim.copied}, &fault);
            if (kept) withoutExternalLinks(&parts);
            else if (fault == ChartKeepFault::Missing) out->told << say("A part the chart names is not in the file, so it comes with the numbers it shows.");
            else out->told << say("The parts behind the chart are too many or too large to keep, so it comes with the numbers it shows.");
        }
    } else {
        out->told << say("This chart read cells of a workbook, so it comes with the numbers it shows, not the workbook's cells.");
    }
    out->xml = bytes;
    if (!kept) {
        asOwnNumbers(chart);
        out->xml = office::writeChartPart(chart);
        if (out->xml.isEmpty() || out->xml.size() > office::sheet::kMostChartPartBytes) {
            out->problem = say("That chart can't be read, so it was not inserted.");
            return false;
        }
    }
    if (kept) out->entry = QJsonObject{{"main", part}, {"frameXml", frameFor(frameNumber)}, {"parts", parts}};
    return true;
}

bool chartFromFile(Document &doc, const ChartFile &file, int index, const QRectF &rect, qint64 frameNumber, ChartFromFile *out)
{
    *out = ChartFromFile();
    ChartTaken taken;
    if (!takeChartFromFile(file, index, chartThemeOf(doc), frameNumber, true, &taken)) {
        out->problem = taken.problem;
        return false;
    }
    out->told = taken.told;
    auto pic = std::make_shared<PictureItem>();
    pic->rect = QRectF(rect.topLeft(), rect.size());
    pic->lockAspect = false;
    pic->name = QCoreApplication::translate("jp::Chart", "Chart");
    pic->altText = QCoreApplication::translate("jp::Chart", "Chart");
    const QSizeF size = pic->rect.size();
    bool coarser = false;
    const QString image = doc.addImage(office::chartSvg(taken.chart, size, &coarser), QStringLiteral("svg"));
    if (image.isEmpty()) {
        out->problem = say("That chart can't be read, so it was not inserted.");
        return false;
    }
    pic->imageId = image;
    pic->imgRect = QRectF(0, 0, size.width(), size.height());
    pic->chartXml = taken.xml;
    pic->chartSize = size;
    if (!taken.entry.isEmpty()) {
        out->entry = taken.entry;
        out->entry.insert(QStringLiteral("item"), pic->id);
    }
    out->picture = pic;
    return true;
}

} // namespace jp
