#include "core/chartobject.h"
#include "core/items.h"

#include "office/chart_write.h"
#include "office/package.h"
#include "sheet/chartbook.h"
#include "sheet/chartembed.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QHash>
#include <QList>
#include <QSharedPointer>
#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <atomic>
#include <mutex>
#include <algorithm>
#include <cmath>

namespace jp {

namespace {

// Every picture of the document that holds a chart.
void eachChart(Document &doc, const std::function<void(PictureItem &)> &fn)
{
    auto list = [&](ItemList &items) {
        walkItems(items, [&](const ItemPtr &it) {
            if (it->type() != ItemType::Picture) return;
            auto *pic = static_cast<PictureItem *>(it.get());
            if (!pic->chartXml.isEmpty()) fn(*pic);
        });
    };
    for (const auto &p : doc.pages) list(p->items);
    for (const auto &m : doc.masters) list(m->items);
    list(doc.scratch);
    list(doc.extra);
}

// The page's kept chart of the picture (its "charts" entry: the parts of the chart as the file had them, by name, with their relationships).
struct KeptChart {
    PageBase *page = nullptr;
    int at = -1;
    QJsonObject entry;
};

KeptChart keptChartOf(const Document &doc, const QString &itemId)
{
    auto look = [&](PageBase *p) {
        KeptChart k;
        const QJsonArray charts = p->props.value(QStringLiteral("charts")).toArray();
        for (int i = 0; i < charts.size(); ++i)
            if (charts[i].toObject().value(QStringLiteral("item")).toString() == itemId && charts[i].toObject().value(QStringLiteral("kind")).toString().isEmpty()) {
                k.page = p;
                k.at = i;
                k.entry = charts[i].toObject();
                break;
            }
        return k;
    };
    for (const auto &p : doc.pages)
        if (KeptChart k = look(p.get()); k.page) return k;
    for (const auto &m : doc.masters)
        if (KeptChart k = look(m.get()); k.page) return k;
    return KeptChart();
}

// The id of the relationship the chart part's c:externalData names, read from the part's bytes without reading the chart.
QString externalIdOf(const QByteArray &chartXml)
{
    const qsizetype at = chartXml.indexOf("externalData");
    if (at < 0) return QString();
    const qsizetype id = chartXml.indexOf("id=\"", at);
    if (id < 0 || id - at > 200) return QString();
    const qsizetype end = chartXml.indexOf('"', id + 4);
    return end < 0 || end - id > 100 ? QString() : QString::fromUtf8(chartXml.mid(id + 4, end - id - 4));
}

// The name of the workbook part among the kept parts, and the kept part's place.
QString workbookPartOf(const QJsonObject &kept, const QString &relId)
{
    const QJsonObject parts = kept.value(QStringLiteral("parts")).toObject();
    const QJsonObject main = parts.value(kept.value(QStringLiteral("main")).toString()).toObject();
    for (const QJsonValue &r : main.value(QStringLiteral("rels")).toArray())
        if (r.toObject().value(QStringLiteral("id")).toString() == relId && !r.toObject().value(QStringLiteral("external")).toBool()) return r.toObject().value(QStringLiteral("target")).toString();
    return QString();
}

QSizeF clampedSize(const QSizeF &s)
{
    return QSizeF(std::clamp(s.width(), 8.0, office::kChartMaxSide), std::clamp(s.height(), 8.0, office::kChartMaxSide));
}

} // namespace

office::Theme chartThemeOf(const Document &doc)
{
    office::Theme t = office::defaultTheme();
    auto take = [&](office::Theme::Color slot, int scheme) {
        const QColor c = doc.colors.slot(scheme);
        if (c.isValid()) t.colors[slot] = c;
    };
    take(office::Theme::Dark1, Main);
    take(office::Theme::Accent1, Accent1);
    take(office::Theme::Accent2, Accent2);
    take(office::Theme::Accent3, Accent3);
    take(office::Theme::Accent4, Accent4);
    take(office::Theme::Accent5, Accent5);
    take(office::Theme::Hyperlink, Hyperlink);
    take(office::Theme::FollowedHyperlink, Followed);
    t.xml.clear();
    return t;
}

QJsonObject chartLookOf(const office::Theme &theme, const office::ColorMap &map)
{
    QJsonArray colors, slots;
    for (const QColor &c : theme.colors) colors.append(c.name(QColor::HexArgb));
    const office::Theme::Color all[12] = {map.bg1, map.tx1, map.bg2, map.tx2, map.accent[0], map.accent[1], map.accent[2], map.accent[3], map.accent[4], map.accent[5], map.hlink, map.folHlink};
    for (const auto slot : all) slots.append(int(slot));
    return QJsonObject{{"colors", colors}, {"map", slots}, {"major", theme.majorLatin}, {"minor", theme.minorLatin}};
}

namespace {
// What a picture's chart is read with: its own look when a file gave one, else the document's colors.
void lookOf(const Document &doc, const PictureItem &pic, office::Theme *theme, office::ColorMap *map)
{
    *theme = chartThemeOf(doc);
    *map = office::ColorMap();
    const QJsonArray colors = pic.chartLook.value(QStringLiteral("colors")).toArray(), slots = pic.chartLook.value(QStringLiteral("map")).toArray();
    if (colors.size() != office::Theme::ColorCount || slots.size() != 12) return;
    for (int i = 0; i < office::Theme::ColorCount; ++i)
        if (const QColor c(colors[i].toString()); c.isValid()) theme->colors[i] = c;
    theme->majorLatin = pic.chartLook.value(QStringLiteral("major")).toString();
    theme->minorLatin = pic.chartLook.value(QStringLiteral("minor")).toString();
    office::Theme::Color *to[12] = {&map->bg1, &map->tx1, &map->bg2, &map->tx2, &map->accent[0], &map->accent[1], &map->accent[2], &map->accent[3], &map->accent[4], &map->accent[5], &map->hlink, &map->folHlink};
    for (int i = 0; i < 12; ++i) {
        const int v = slots[i].toInt(-1);
        if (v >= 0 && v < office::Theme::ColorCount) *to[i] = office::Theme::Color(v);
    }
}
} // namespace

office::Theme chartThemeOfPicture(const Document &doc, const PictureItem &pic)
{
    office::Theme theme;
    office::ColorMap map;
    lookOf(doc, pic, &theme, &map);
    return theme;
}

bool chartIsWithinLimits(const office::Chart &chart)
{
    int series = 0;
    qint64 points = 0;
    for (const office::ChartPlot &p : chart.plots) {
        series += int(p.series.size());
        for (const office::ChartSeries &s : p.series) points += std::max<qsizetype>(s.values.size(), s.categories.size());
    }
    return series <= kMostChartObjectSeries && points <= kMostChartObjectPoints;
}

bool readChartOf(const Document &doc, const PictureItem &pic, office::Chart *chart)
{
    if (pic.chartXml.isEmpty() || pic.chartXml.size() > office::sheet::kMostChartPartBytes) return false;
    office::Chart read;
    office::Theme theme;
    office::ColorMap map;
    lookOf(doc, pic, &theme, &map);
    if (!office::readChart(pic.chartXml, theme, map, &read) || !chartIsWithinLimits(read)) return false;
    if (chart) *chart = read;
    return true;
}

bool setChartOf(Document &doc, PictureItem &pic, const office::Chart &chart, const QSizeF &wanted)
{
    const QSizeF size = clampedSize(wanted);
    const QByteArray part = office::writeChartPart(chart);
    if (part.isEmpty() || part.size() > office::sheet::kMostChartPartBytes) return false;
    const QString id = doc.addImage(office::chartSvg(chart, size), QStringLiteral("svg"));
    if (id.isEmpty()) return false;
    pic.imageId = id;
    pic.imgRect = QRectF(0, 0, pic.rect.width(), pic.rect.height());
    pic.chartXml = part;
    pic.chartSize = QSizeF(pic.rect.width(), pic.rect.height());
    return true;
}

std::shared_ptr<PictureItem> makeChartObject(Document &doc, office::sheet::ChartForm form, const office::sheet::ChartData &data, const QRectF &rect)
{
    if (!office::sheet::chartDataIsUsable(data)) return nullptr;
    const office::Chart chart = office::sheet::chartOfData(form, data, chartThemeOf(doc));
    auto pic = std::make_shared<PictureItem>();
    pic->rect = QRectF(rect.topLeft(), clampedSize(rect.size()));
    pic->lockAspect = false;
    pic->name = QCoreApplication::translate("jp::Chart", "Chart");
    pic->altText = QCoreApplication::translate("jp::Chart", "Chart");
    if (!setChartOf(doc, *pic, chart, pic->rect.size())) return nullptr;
    return pic;
}

namespace {
// The part of the kept chart that is the chart's workbook, as the page keeps it (its bytes in base64, and their digest, set where the bytes are: the reader that kept the part, and a change).
struct KeptWorkbook {
    QString part;
    QJsonObject object;
};

KeptWorkbook keptWorkbookOf(const Document &doc, const PictureItem &pic, KeptChart *kept = nullptr)
{
    KeptWorkbook w;
    const QString id = externalIdOf(pic.chartXml);
    if (id.isEmpty()) return w;
    const KeptChart k = keptChartOf(doc, pic.id);
    if (!k.page) return w;
    w.part = workbookPartOf(k.entry, id);
    if (!w.part.isEmpty()) w.object = k.entry.value(QStringLiteral("parts")).toObject().value(w.part).toObject();
    if (kept) *kept = k;
    return w;
}

// The workbooks decoded lately, by digest: a chart is asked for its workbook with every refresh of the window's commands.
std::mutex g_decodedLock;
QVector<QPair<QString, QByteArray>> g_decoded;

QString digestOfKept(const KeptWorkbook &w)
{
    const QString sha = w.object.value(QStringLiteral("sha")).toString();
    if (!sha.isEmpty() || w.object.isEmpty()) return sha;
    return QString::fromLatin1(QCryptographicHash::hash(QByteArray::fromBase64(w.object.value(QStringLiteral("data")).toString().toLatin1()), QCryptographicHash::Sha1).toHex());
}
} // namespace

namespace {
// What the charts said of themselves lately, by their part and workbook (the content, never where a chart is): selecting a chart and showing its tab asks again and again, and a part is read and
// checked whole each time otherwise. As many as a file has charts, so that going through a deck of them, again and again, asks each only once; oldest out first.
struct Said {
    office::sheet::ChartInfo info;
    bool fullyModeled = false;
    bool own = false;   // the chart reads a workbook made here (sheet/chartbook.h): it is edited as a chart that holds its own numbers
    bool house = false; // the chart made here whose workbook a sheet's edit has changed (it keeps the mark, and its references are still the block): its numbers are as a chart's that holds its own, its workbook is kept unless they change
};
constexpr int kSaidKept = office::sheet::kMostChartsInFile;
// (and no more than 16 MB in all, by what each holds: a chart of 24 series of 200 numbers holds about 50 KB)
constexpr qint64 kSaidKeptBytes = 16 * 1024 * 1024;
qint64 g_saidKeptBytes = kSaidKeptBytes, g_saidHeld = 0;
std::mutex g_saidLock;
QHash<QByteArray, QSharedPointer<const Said>> g_said;
QList<QByteArray> g_saidOrder;
QHash<QByteArray, qint64> g_saidSizes;

qint64 saidBytes(const QByteArray &key, const Said &s)
{
    const office::sheet::ChartInfo &i = s.info;
    qint64 n = key.size() + qint64(sizeof(Said)) + 2 * (i.title.size() + i.legendPosition.size() + i.categoryAxisTitle.size() + i.valueAxisTitle.size());
    for (const QString &w : i.data.categories) n += 2 * w.size() + 24;
    for (const QString &w : i.data.seriesNames) n += 2 * w.size() + 24;
    for (const QVector<double> &v : i.data.values) n += 8 * v.size() + 24;
    return n;
}
std::atomic<qint64> g_infosMade{0};

QSharedPointer<const Said> said(const Document &doc, const PictureItem &pic)
{
    if (pic.chartXml.isEmpty()) return nullptr;
    // (What a chart says does not depend on the colors it is read with, but whether it reads does not either: the key is the part.)
    // (A chart that reads a workbook kept with it says what the cells hold: the workbook is part of the key.)
    // (the digest the page kept with the workbook is in the key: the workbook is decoded only for a chart not said yet)
    QByteArray key = QCryptographicHash::hash(pic.chartXml, QCryptographicHash::Sha1);
    if (pic.chartXml.contains("externalData")) key += digestOfKept(keptWorkbookOf(doc, pic)).toLatin1();
    {
        std::lock_guard<std::mutex> lock(g_saidLock);
        if (const auto it = g_said.constFind(key); it != g_said.cend()) return *it;
    }
    office::Chart chart;
    auto made = QSharedPointer<Said>::create();
    if (readChartOf(doc, pic, &chart)) {
        g_infosMade.fetch_add(1);
        const QByteArray book = chart.externalDataId.isEmpty() ? QByteArray() : chartWorkbookOf(doc, pic);
        made->own = !book.isEmpty() && office::sheet::chartKeepsOwnBook(chart, pic.chartXml, book);
        made->house = !made->own && !book.isEmpty() && office::sheet::chartBookIsMarked(book) && office::sheet::chartReadsBlock(chart);
        if (made->own || made->house) {
            const office::Chart plain = office::sheet::chartWithoutBook(chart);
            made->info = office::sheet::chartInfoOf(plain, office::writeChartPart(plain));
            // (its sheet is the workbook made here: the chart that names it is the one that reads it)
            made->info.dataInSheet = !plain.plots.isEmpty() && office::chartIsFullyModeled(pic.chartXml) && office::sheet::embeddedChartSheetProblem(chart).isEmpty();
        } else {
            made->info = office::sheet::chartInfoOf(chart, pic.chartXml, book);
        }
        made->fullyModeled = office::chartIsFullyModeled(pic.chartXml);
    }
    std::lock_guard<std::mutex> lock(g_saidLock);
    if (!g_said.contains(key)) {
        const qint64 size = saidBytes(key, *made);
        while (!g_saidOrder.isEmpty() && (g_saidOrder.size() >= kSaidKept || g_saidHeld + size > g_saidKeptBytes)) {
            const QByteArray oldest = g_saidOrder.takeFirst();
            g_said.remove(oldest);
            g_saidHeld -= g_saidSizes.take(oldest);
        }
        g_saidOrder.append(key);
        g_saidSizes.insert(key, size);
        g_saidHeld += size;
    }
    g_said.insert(key, made);
    return made;
}
} // namespace

qint64 chartInfosMadeForTest() { return g_infosMade.load(); }

void forgetWhatChartsSaidForTest()
{
    std::lock_guard<std::mutex> lock(g_saidLock);
    g_said.clear();
    g_saidOrder.clear();
    g_saidSizes.clear();
    g_saidHeld = 0;
}

qint64 chartsSaidBytesForTest()
{
    std::lock_guard<std::mutex> lock(g_saidLock);
    return g_saidHeld;
}

int chartsSaidForTest()
{
    std::lock_guard<std::mutex> lock(g_saidLock);
    return int(g_said.size());
}

void setChartsSaidBytesLimitForTest(qint64 bytes)
{
    std::lock_guard<std::mutex> lock(g_saidLock);
    g_saidKeptBytes = bytes > 0 ? bytes : kSaidKeptBytes;
}

office::sheet::ChartInfo chartInfoOfPicture(const Document &doc, const PictureItem &pic)
{
    const auto s = said(doc, pic);
    return s ? s->info : office::sheet::ChartInfo();
}

bool chartIsChangeable(const Document &doc, const PictureItem &pic)
{
    const auto s = said(doc, pic);
    return s && s->fullyModeled;
}

bool chartHasOwnWorkbook(const Document &doc, const PictureItem &pic)
{
    const auto s = said(doc, pic);
    return s && s->own;
}

bool chartIsMadeHere(const Document &doc, const PictureItem &pic)
{
    const auto s = said(doc, pic);
    return s && (s->own || s->house);
}

bool readChartAsOwnOf(const Document &doc, const PictureItem &pic, office::Chart *chart)
{
    office::Chart read;
    if (!readChartOf(doc, pic, &read)) return false;
    if (chart) *chart = chartIsMadeHere(doc, pic) ? office::sheet::chartWithoutBook(read) : read;
    return true;
}

QByteArray chartWorkbookOf(const Document &doc, const PictureItem &pic)
{
    const KeptWorkbook w = keptWorkbookOf(doc, pic);
    if (w.object.isEmpty()) return QByteArray();
    const QString sha = w.object.value(QStringLiteral("sha")).toString();
    if (!sha.isEmpty()) {
        std::lock_guard<std::mutex> lock(g_decodedLock);
        for (const auto &d : std::as_const(g_decoded))
            if (d.first == sha) return d.second;
    }
    const QString data = w.object.value(QStringLiteral("data")).toString();
    // (a workbook past what a chart's is read with is not read: the base64 is a third larger than the bytes)
    if (data.size() > office::sheet::kMostEmbeddedWorkbookBytes / 3 * 4 + 8) return QByteArray();
    const QByteArray bytes = QByteArray::fromBase64(data.toLatin1());
    if (!sha.isEmpty()) {
        // (at most 4 workbooks and 32 MB in all, oldest out first: a closed document's stay here until pushed out)
        std::lock_guard<std::mutex> lock(g_decodedLock);
        qint64 held = bytes.size();
        for (const auto &d : std::as_const(g_decoded)) held += d.second.size();
        while (!g_decoded.isEmpty() && (g_decoded.size() >= 4 || held > 32 * 1024 * 1024)) {
            held -= g_decoded.first().second.size();
            g_decoded.removeFirst();
        }
        g_decoded.append({sha, bytes});
    }
    return bytes;
}

bool changeChartDataOf(Document &doc, PictureItem &pic, const office::sheet::ChartData &data)
{
    office::Chart chart;
    if (!readChartOf(doc, pic, &chart) || chart.externalDataId.isEmpty()) return false;
    const auto s = said(doc, pic);
    if (!s || !s->fullyModeled) return false;
    const KeptChart kept = keptChartOf(doc, pic.id);
    const QByteArray book = chartWorkbookOf(doc, pic);
    QByteArray made;
    if (!kept.page || book.isEmpty() || !office::sheet::embeddedChartSetData(chart, book, data, &made)) return false;
    const QString part = workbookPartOf(kept.entry, chart.externalDataId);
    QJsonObject entry = kept.entry;
    QJsonObject parts = entry.value(QStringLiteral("parts")).toObject();
    QJsonObject workbook = parts.value(part).toObject();
    workbook[QStringLiteral("data")] = QString::fromLatin1(made.toBase64());
    workbook[QStringLiteral("bytes")] = double(made.size());
    workbook[QStringLiteral("sha")] = QString::fromLatin1(QCryptographicHash::hash(made, QCryptographicHash::Sha1).toHex());
    parts[part] = workbook;
    entry[QStringLiteral("parts")] = parts;
    if (!setChartOf(doc, pic, chart, pic.rect.size())) return false;
    QJsonArray charts = kept.page->props.value(QStringLiteral("charts")).toArray();
    charts[kept.at] = entry;
    kept.page->props[QStringLiteral("charts")] = charts;
    return true;
}

bool chartSheetSourceOf(const Document &doc, const PictureItem &pic, office::Chart *chart, QByteArray *workbook, bool *ours)
{
    office::Chart read;
    if (!readChartOf(doc, pic, &read) || read.externalDataId.isEmpty()) return false;
    const auto s = said(doc, pic);
    if (!s || !s->fullyModeled || !s->info.dataInSheet) return false;
    const QByteArray book = chartWorkbookOf(doc, pic);
    if (book.isEmpty()) return false;
    if (chart) *chart = read;
    if (workbook) *workbook = book;
    if (ours) *ours = s->own || s->house;
    return true;
}

bool changeChartWorkbookOf(Document &doc, PictureItem &pic, const QByteArray &book, const std::function<bool(office::Chart &)> &putValues)
{
    office::Chart chart;
    if (!readChartOf(doc, pic, &chart) || chart.externalDataId.isEmpty() || book.isEmpty() || book.size() > office::sheet::kMostEmbeddedWorkbookBytes) return false;
    const auto s = said(doc, pic);
    if (!s || !s->fullyModeled) return false;
    const KeptChart kept = keptChartOf(doc, pic.id);
    if (!kept.page || !putValues(chart)) return false;
    const QString part = workbookPartOf(kept.entry, chart.externalDataId);
    QJsonObject entry = kept.entry;
    QJsonObject parts = entry.value(QStringLiteral("parts")).toObject();
    QJsonObject workbook = parts.value(part).toObject();
    workbook[QStringLiteral("data")] = QString::fromLatin1(book.toBase64());
    workbook[QStringLiteral("bytes")] = double(book.size());
    workbook[QStringLiteral("sha")] = QString::fromLatin1(QCryptographicHash::hash(book, QCryptographicHash::Sha1).toHex());
    parts[part] = workbook;
    entry[QStringLiteral("parts")] = parts;
    if (!setChartOf(doc, pic, chart, pic.rect.size())) return false;
    QJsonArray charts = kept.page->props.value(QStringLiteral("charts")).toArray();
    charts[kept.at] = entry;
    kept.page->props[QStringLiteral("charts")] = charts;
    return true;
}

bool changeChartOf(Document &doc, PictureItem &pic, const std::function<bool(office::Chart &)> &edit, bool *workbookLost)
{
    if (workbookLost) *workbookLost = false;
    office::Chart chart;
    if (!readChartOf(doc, pic, &chart)) return false;
    // A chart with parts the model does not hold is changed in what it holds only when writing it back loses nothing.
    const auto s = said(doc, pic);
    if (!s || !s->fullyModeled) return false;
    // A chart that holds its numbers itself, or behind a workbook made here, is edited as the first and kept with a workbook made again from what it holds.
    const bool own = s->own;
    // (one made here whose workbook a sheet's edit changed is edited the same way, but its workbook and references stay as they are while the numbers it holds do: a change of the look or of the kind keeps its formulas)
    const office::Chart reading = chart;
    if (own || s->house) chart = office::sheet::chartWithoutBook(chart);
    if (!edit(chart)) return false;
    if (s->house && office::sheet::chartReattachRefs(reading, &chart)) return setChartOf(doc, pic, chart, pic.rect.size());
    if (own || s->house || chart.externalDataId.isEmpty()) {
        bool noRoom = false;
        const bool done = setChartKeepingBook(doc, pic, chart, pic.rect.size(), &noRoom);
        if (workbookLost) *workbookLost = done && noRoom && (own || s->house);
        return done;
    }
    return setChartOf(doc, pic, chart, pic.rect.size());
}

bool redrawResizedCharts(Document &doc)
{
    bool any = false;
    eachChart(doc, [&](PictureItem &pic) {
        if (std::abs(pic.chartSize.width() - pic.rect.width()) < 0.01 && std::abs(pic.chartSize.height() - pic.rect.height()) < 0.01) return;
        office::Chart chart;
        if (!readChartOf(doc, pic, &chart)) {
            pic.chartSize = pic.rect.size();   // (a chart that can't be read is the picture it was: no more tries at each change)
            return;
        }
        const QByteArray part = pic.chartXml;
        if (setChartOf(doc, pic, chart, pic.rect.size())) pic.chartXml = part;   // (as it was written: drawing it again is no change to the chart)
        any = true;
    });
    return any;
}

int chartObjectsIn(const Document &doc)
{
    int n = 0;
    eachChart(const_cast<Document &>(doc), [&](PictureItem &) { ++n; });
    return n;
}

int limitChartsRead(Document &doc)
{
    int seen = 0, dropped = 0;
    qint64 bytes = 0;
    eachChart(doc, [&](PictureItem &pic) {
        bytes += pic.chartXml.size();
        if (++seen > office::sheet::kMostChartsInFile || pic.chartXml.size() > office::sheet::kMostChartPartBytes || bytes > office::sheet::kMostChartBytesInFile) {
            pic.chartXml.clear();
            pic.chartSize = QSizeF();
            pic.chartLook = QJsonObject();
            ++dropped;
        }
    });
    return dropped;
}

namespace {
// The limits in force: the constants of chartobject.h, or what a test lowered (so that no test builds megabytes).
std::atomic<int> g_limitWorkbooks{0}, g_limitParts{0};
std::atomic<qint64> g_limitBytes{0}, g_limitWorkbook{0};
// How many characters of base64 were turned to a string to say how large a part is (a part that carries its size is not).
std::atomic<qint64> g_converted{0};

// The kept parts of a chart (an entry of the page's "charts" with no kind: the others are objects, diagrams, and equations).
bool isChartEntry(const QJsonObject &e) { return e.value(QStringLiteral("kind")).toString().isEmpty(); }

// A part's size: the number its entry carries (set where the entry is taken in, from the bytes themselves), else counted from the text.
qint64 partBytesOf(const QJsonObject &part)
{
    if (const QJsonValue v = part.value(QStringLiteral("bytes")); v.isDouble()) return std::max<qint64>(0, qint64(v.toDouble()));
    const qsizetype n = part.value(QStringLiteral("data")).toString().size();
    g_converted += n;
    return n / 4 * 3;
}

qint64 entryBytesOf(const QJsonObject &e)
{
    qint64 n = 0;
    const QJsonObject parts = e.value(QStringLiteral("parts")).toObject();
    for (const QString &name : parts.keys()) n += partBytesOf(parts.value(name).toObject());
    return n;
}

// Every part's own size, from its bytes (what a file or a clipboard says of it is not taken: the number is set here).
void stampBytes(QJsonObject *e)
{
    QJsonObject parts = e->value(QStringLiteral("parts")).toObject();
    for (const QString &name : parts.keys()) {
        QJsonObject part = parts.value(name).toObject();
        const qsizetype n = part.value(QStringLiteral("data")).toString().size();
        g_converted += n;
        part[QStringLiteral("bytes")] = double(n / 4 * 3);
        parts[name] = part;
    }
    (*e)[QStringLiteral("parts")] = parts;
}

// A name a part can have in a package: not empty, no control character, no empty segment (but the first), no "." or ".." segment.
bool usablePartName(const QString &name)
{
    if (name.isEmpty() || name.size() > 256 || name.endsWith(QLatin1Char('/'))) return false;
    for (const QChar c : name)
        if (c.unicode() < 0x20 || c.unicode() == 0x7f || c == QLatin1Char('\\')) return false;
    const QStringList segments = name.split(QLatin1Char('/'));
    for (int i = name.startsWith(QLatin1Char('/')) ? 1 : 0; i < segments.size(); ++i)
        if (segments[i].isEmpty() || segments[i] == QLatin1String(".") || segments[i] == QLatin1String("..")) return false;
    return true;
}

bool isWorkbookRel(const QJsonObject &rel)
{
    const QString type = rel.value(QStringLiteral("type")).toString();
    return !rel.value(QStringLiteral("external")).toBool() && (type.endsWith(QLatin1String("/package")) || type.endsWith(QLatin1String("/oleObject")));
}

// Whether the chart's own part links to a workbook of the package (whether or not the part is there under a usable name).
bool hasWorkbookRel(const QJsonObject &e)
{
    const QJsonObject parts = e.value(QStringLiteral("parts")).toObject();
    const QJsonObject main = parts.value(e.value(QStringLiteral("main")).toString()).toObject();
    for (const QJsonValue &r : main.value(QStringLiteral("rels")).toArray())
        if (isWorkbookRel(r.toObject())) return true;
    return false;
}

// The name of the part the chart's own part relates to as its workbook (a package or an object), else empty; a name no part can have is no workbook.
QString workbookNameOf(const QJsonObject &e)
{
    const QJsonObject parts = e.value(QStringLiteral("parts")).toObject();
    const QJsonObject main = parts.value(e.value(QStringLiteral("main")).toString()).toObject();
    for (const QJsonValue &r : main.value(QStringLiteral("rels")).toArray()) {
        const QJsonObject rel = r.toObject();
        const QString target = rel.value(QStringLiteral("target")).toString();
        if (isWorkbookRel(rel) && usablePartName(target) && parts.contains(target)) return target;
    }
    return QString();
}

// The entry without its workbook: the part and the chart part's link to it.
QJsonObject withoutWorkbook(QJsonObject e)
{
    const QString name = workbookNameOf(e);
    if (name.isEmpty()) return e;
    QJsonObject parts = e.value(QStringLiteral("parts")).toObject();
    const QString main = e.value(QStringLiteral("main")).toString();
    QJsonObject mainPart = parts.value(main).toObject();
    QJsonArray rels;
    for (const QJsonValue &r : mainPart.value(QStringLiteral("rels")).toArray())
        if (r.toObject().value(QStringLiteral("target")).toString() != name) rels.append(r);
    mainPart[QStringLiteral("rels")] = rels;
    parts[main] = mainPart;
    parts.remove(name);
    e[QStringLiteral("parts")] = parts;
    return e;
}

// The parts whose names no part can have are taken out, and the links to them (and links to no name): a part is never written under no name.
void cleanParts(QJsonObject *e)
{
    const QJsonObject parts = e->value(QStringLiteral("parts")).toObject();
    const QStringList names = parts.keys();
    QSet<QString> bad;
    for (const QString &name : names)
        if (!usablePartName(name)) bad.insert(name);
    auto badLink = [&](const QJsonObject &rel) {
        if (rel.value(QStringLiteral("external")).toBool()) return false;
        const QString target = rel.value(QStringLiteral("target")).toString();
        return target.isEmpty() || bad.contains(target);
    };
    bool dirty = !bad.isEmpty();
    for (const QString &name : names)
        for (const QJsonValue &r : parts.value(name).toObject().value(QStringLiteral("rels")).toArray())
            if (badLink(r.toObject())) dirty = true;
    if (!dirty) return;
    QJsonObject clean;
    for (const QString &name : names) {
        if (bad.contains(name)) continue;
        QJsonObject part = parts.value(name).toObject();
        QJsonArray rels;
        for (const QJsonValue &r : part.value(QStringLiteral("rels")).toArray())
            if (!badLink(r.toObject())) rels.append(r);
        if (part.contains(QStringLiteral("rels"))) part[QStringLiteral("rels")] = rels;
        clean[name] = part;
    }
    (*e)[QStringLiteral("parts")] = clean;
}

// Whether the workbook is a package the reader takes: its own bounded read of the directory (the sizes, the names, the content types), nothing unpacked.
bool workbookIsReadable(const QJsonObject &part, qint64 most)
{
    const QString data = part.value(QStringLiteral("data")).toString();
    g_converted += data.size();
    if (data.size() > most / 3 * 4 + 8) return false;
    const QByteArray bytes = QByteArray::fromBase64(data.toLatin1());
    if (bytes.isEmpty() || bytes.size() > most) return false;
    office::Package package;
    return package.readLazy(bytes, nullptr, office::sheet::kMostEmbeddedInflatedBytes);
}

// A chart that names no workbook: the name (c:externalData) is taken out of its part, as a save does for a chart with no parts kept.
void dropExternalData(PictureItem &pic)
{
    static const QRegularExpression external(QStringLiteral("<(\\w+:)?externalData\\b[^>]*?(/>|>.*?</(\\w+:)?externalData>)"), QRegularExpression::DotMatchesEverythingOption);
    QString text = QString::fromUtf8(pic.chartXml);
    text.remove(external);
    pic.chartXml = text.toUtf8();
}

bool namesWorkbook(const PictureItem &pic) { return pic.chartXml.contains("externalData"); }

// Whether an entry is within what one chart keeps: its parts (so many, its own part among them).
bool entryIsWithinLimits(const QJsonObject &e, const KeptChartLimits &lim)
{
    const QJsonObject parts = e.value(QStringLiteral("parts")).toObject();
    return parts.size() <= lim.parts && parts.contains(e.value(QStringLiteral("main")).toString());
}

// Every picture with a chart at any depth of the list, by id.
void picturesWithCharts(const ItemList &items, QHash<QString, PictureItem *> *out)
{
    walkItems(items, [&](const ItemPtr &it) {
        if (it->type() != ItemType::Picture) return;
        auto *pic = static_cast<PictureItem *>(it.get());
        if (!pic->chartXml.isEmpty()) out->insert(pic->id, pic);
    });
}

// What one entry becomes against the document's totals (added to when it is kept): kept as it is or with the workbook taken out, or not kept; `lost` when the chart gave up its workbook or its parts.
// `verified` is an entry this program made and the document already holds (a copy inside it): its names, its sizes, and its workbook were looked at when it was taken in.
struct Took {
    QJsonObject entry;
    bool keep = false;
    bool lost = false;
};

Took takeEntry(QJsonObject e, KeptWorkbookTotals *total, bool verified)
{
    Took t;
    const KeptChartLimits lim = keptChartLimits();
    const bool hadWorkbook = hasWorkbookRel(e);
    if (!verified) cleanParts(&e);
    if (!entryIsWithinLimits(e, lim)) {
        t.lost = true;
        return t;
    }
    if (!verified) stampBytes(&e);
    QString book = workbookNameOf(e);
    if (!book.isEmpty()) {
        const QJsonObject part = e.value(QStringLiteral("parts")).toObject().value(book).toObject();
        if (partBytesOf(part) > lim.workbook || total->workbooks + 1 > lim.workbooks || (!verified && !workbookIsReadable(part, lim.workbook))) {
            e = withoutWorkbook(e);
            book.clear();
        }
    }
    qint64 size = entryBytesOf(e);
    if (total->bytes + size > lim.bytes && !book.isEmpty()) {
        e = withoutWorkbook(e);
        book.clear();
        size = entryBytesOf(e);
    }
    if (total->bytes + size > lim.bytes) {
        t.lost = true;
        return t;
    }
    if (!book.isEmpty()) ++total->workbooks;
    total->bytes += size;
    t.keep = true;
    t.lost = hadWorkbook && book.isEmpty();
    t.entry = e;
    return t;
}

// Whether the chart's part names the workbook the entry keeps (the relationship its c:externalData names is the entry's workbook).
bool namesItsWorkbook(const PictureItem &pic, const QJsonObject &entry)
{
    const QString book = workbookNameOf(entry);
    return !book.isEmpty() && workbookPartOf(entry, externalIdOf(pic.chartXml)) == book;
}

// The kept parts of copied charts put on `page` for their copies, as putKeptChartEntries says; `verified` for entries of this document.
int putEntries(Document &doc, PageBase &page, const QJsonArray &entries, const QHash<QString, QString> &copies, bool verified)
{
    QHash<QString, PictureItem *> pictures;
    picturesWithCharts(page.items, &pictures);
    KeptWorkbookTotals total = keptWorkbooksIn(doc);
    QJsonArray charts = page.props.value(QStringLiteral("charts")).toArray();
    QSet<QString> held;
    for (const QJsonValue &v : charts) held.insert(v.toObject().value(QStringLiteral("item")).toString());
    QSet<QString> withBook, told;
    for (const QJsonValue &v : entries) {
        const QJsonObject e = v.toObject();
        const QString id = copies.value(e.value(QStringLiteral("item")).toString());
        if (id.isEmpty() || held.contains(id) || !isChartEntry(e) || !pictures.contains(id)) continue;
        Took t = takeEntry(e, &total, verified);
        if (t.lost) told.insert(id);
        if (!t.keep) continue;
        if (namesItsWorkbook(*pictures.value(id), t.entry)) withBook.insert(id);
        t.entry[QStringLiteral("item")] = id;
        charts.append(t.entry);
        held.insert(id);
    }
    if (!charts.isEmpty()) page.props[QStringLiteral("charts")] = charts;
    int left = 0;
    for (auto it = copies.begin(); it != copies.end(); ++it) {
        PictureItem *pic = pictures.value(it.value());
        if (!pic) continue;
        if (namesWorkbook(*pic) && !withBook.contains(it.value())) {
            dropExternalData(*pic);
            ++left;
        } else if (told.contains(it.value())) {
            ++left;
        }
    }
    return left;
}

// One page's chart entries, against what the document has already (`total`, added to). An entry of no chart in the document is not kept; a chart that gives up its workbook has the name taken out.
int limitPage(PageBase &p, KeptWorkbookTotals *total, const QHash<QString, PictureItem *> &pictures, bool verified)
{
    const QJsonArray charts = p.props.value(QStringLiteral("charts")).toArray();
    if (charts.isEmpty()) return 0;
    int dropped = 0;
    QJsonArray kept;
    for (const QJsonValue &v : charts) {
        const QJsonObject e = v.toObject();
        if (!isChartEntry(e)) {
            kept.append(v);
            continue;
        }
        PictureItem *pic = pictures.value(e.value(QStringLiteral("item")).toString());
        if (!pic) continue;
        const Took t = takeEntry(e, total, verified);
        if (t.keep) kept.append(t.entry);
        if (!t.lost) continue;
        ++dropped;
        if (namesWorkbook(*pic)) dropExternalData(*pic);
    }
    p.props[QStringLiteral("charts")] = kept;
    return dropped;
}
} // namespace

KeptChartLimits keptChartLimits()
{
    KeptChartLimits l;
    l.workbooks = g_limitWorkbooks ? g_limitWorkbooks.load() : kMostKeptWorkbooksInDocument;
    l.bytes = g_limitBytes ? g_limitBytes.load() : kMostKeptWorkbookBytesInDocument;
    l.parts = g_limitParts ? g_limitParts.load() : kMostKeptChartParts;
    l.workbook = g_limitWorkbook ? g_limitWorkbook.load() : office::sheet::kMostEmbeddedWorkbookBytes;
    l.copied = l.bytes / 2;
    return l;
}

void setKeptChartLimitsForTest(int workbooks, qint64 bytes, int parts, qint64 workbook)
{
    g_limitWorkbooks = workbooks;
    g_limitBytes = bytes;
    g_limitParts = parts;
    g_limitWorkbook = workbook;
}

qint64 keptBytesConvertedForTest() { return g_converted; }

QSet<QString> chartIdsIn(const Document &doc)
{
    QSet<QString> ids;
    eachChart(const_cast<Document &>(doc), [&](PictureItem &pic) { ids.insert(pic.id); });
    return ids;
}

KeptWorkbookTotals keptWorkbooksIn(const Document &doc)
{
    KeptWorkbookTotals t;
    QSet<QString> live;
    bool computed = false;
    auto count = [&](const PageBase &p) {
        for (const QJsonValue &v : p.props.value(QStringLiteral("charts")).toArray()) {
            const QJsonObject e = v.toObject();
            if (!isChartEntry(e)) continue;
            if (!computed) {
                live = chartIdsIn(doc);
                computed = true;
            }
            if (!live.contains(e.value(QStringLiteral("item")).toString())) continue;
            t.bytes += entryBytesOf(e);
            if (!workbookNameOf(e).isEmpty()) ++t.workbooks;
        }
    };
    for (const auto &p : doc.pages) count(*p);
    for (const auto &m : doc.masters) count(*m);
    return t;
}

QJsonObject propsKeptForSave(const QJsonObject &props, const QSet<QString> &live)
{
    const QJsonArray charts = props.value(QStringLiteral("charts")).toArray();
    bool orphans = false;
    for (const QJsonValue &v : charts)
        if (isChartEntry(v.toObject()) && !live.contains(v.toObject().value(QStringLiteral("item")).toString())) orphans = true;
    if (!orphans) return props;
    QJsonArray kept;
    for (const QJsonValue &v : charts)
        if (!isChartEntry(v.toObject()) || live.contains(v.toObject().value(QStringLiteral("item")).toString())) kept.append(v);
    QJsonObject out = props;
    if (kept.isEmpty()) out.remove(QStringLiteral("charts"));
    else out[QStringLiteral("charts")] = kept;
    return out;
}

int dropOrphanChartEntries(Document &doc)
{
    bool any = false;
    for (const auto &p : doc.pages) any = any || p->props.contains(QStringLiteral("charts"));
    for (const auto &m : doc.masters) any = any || m->props.contains(QStringLiteral("charts"));
    if (!any) return 0;
    const QSet<QString> live = chartIdsIn(doc);
    int n = 0;
    auto prune = [&](PageBase &p) {
        const QJsonObject kept = propsKeptForSave(p.props, live);
        if (kept.value(QStringLiteral("charts")).toArray().size() == p.props.value(QStringLiteral("charts")).toArray().size()) return;
        n += p.props.value(QStringLiteral("charts")).toArray().size() - kept.value(QStringLiteral("charts")).toArray().size();
        p.props = kept;
    };
    for (const auto &p : doc.pages) prune(*p);
    for (const auto &m : doc.masters) prune(*m);
    return n;
}

QJsonArray keptChartEntriesOf(const PageBase &page, const QSet<QString> &ids)
{
    QJsonArray found;
    qint64 bytes = 0;
    const qint64 most = keptChartLimits().copied;
    for (const QJsonValue &v : page.props.value(QStringLiteral("charts")).toArray()) {
        if (!isChartEntry(v.toObject()) || !ids.contains(v.toObject().value(QStringLiteral("item")).toString())) continue;
        // (what a copy carries is held under what a paste takes: past it, the chart is pasted without its workbook, and the person is told)
        const qint64 size = entryBytesOf(v.toObject());
        if (bytes + size > most) continue;
        bytes += size;
        found.append(v);
    }
    return found;
}

int putKeptChartEntries(Document &doc, PageBase &page, const QJsonArray &entries, const QHash<QString, QString> &copies)
{
    return putEntries(doc, page, entries, copies, false);
}

int copyKeptCharts(Document &doc, const PageBase &from, PageBase &to, const ItemList &originals, const ItemList &clones)
{
    QHash<QString, QString> copies;
    QSet<QString> ids;
    std::vector<const Item *> was;
    walkItems(originals, [&](const ItemPtr &it) { was.push_back(it.get()); });
    size_t k = 0;
    walkItems(clones, [&](const ItemPtr &it) {
        if (k < was.size()) {
            copies.insert(was[k]->id, it->id);
            ids.insert(was[k]->id);
        }
        ++k;
    });
    if (was.size() != k) return 0;
    return putEntries(doc, to, keptChartEntriesOf(from, ids), copies, true);
}

namespace {
// Every picture with a chart anywhere in the document, by id.
QHash<QString, PictureItem *> chartPicturesOf(Document &doc)
{
    QHash<QString, PictureItem *> pictures;
    eachChart(doc, [&](PictureItem &pic) { pictures.insert(pic.id, &pic); });
    return pictures;
}
} // namespace

int limitKeptWorkbooks(Document &doc)
{
    KeptWorkbookTotals total;
    const QHash<QString, PictureItem *> pictures = chartPicturesOf(doc);
    int dropped = 0;
    for (const auto &p : doc.pages) dropped += limitPage(*p, &total, pictures, false);
    for (const auto &m : doc.masters) dropped += limitPage(*m, &total, pictures, false);
    return dropped;
}

int limitKeptWorkbooksOn(const Document &doc, PageBase &page)
{
    KeptWorkbookTotals total = keptWorkbooksIn(doc);
    QHash<QString, PictureItem *> pictures;
    picturesWithCharts(page.items, &pictures);
    return limitPage(page, &total, pictures, true);
}

int dropChartWorkbookNames(const ItemList &items)
{
    QHash<QString, PictureItem *> pictures;
    picturesWithCharts(items, &pictures);
    int n = 0;
    for (PictureItem *pic : std::as_const(pictures))
        if (namesWorkbook(*pic)) {
            dropExternalData(*pic);
            ++n;
        }
    return n;
}

namespace {
const QString kBookRelType = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/package");
const QString kBookType = QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet");

PageBase *pageHolding(Document &doc, const QString &id)
{
    PageBase *found = nullptr;
    auto look = [&](PageBase &p) {
        if (!found)
            walkItems(p.items, [&](const ItemPtr &it) {
                if (it->id == id) found = &p;
            });
    };
    for (const auto &p : doc.pages) look(*p);
    for (const auto &m : doc.masters) look(*m);
    return found;
}

QJsonObject partOf(const QByteArray &bytes, const QString &type, const QJsonArray &rels)
{
    return QJsonObject{{"type", type}, {"data", QString::fromLatin1(bytes.toBase64())}, {"bytes", double(bytes.size())}, {"sha", QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha1).toHex())}, {"rels", rels}};
}

// The kept chart for a chart made here: its part, and the frame that shows it (the frame is numbered when it is written).
QJsonObject newKeptChart(const QString &id)
{
    const QString main = QStringLiteral("/ppt/charts/chart1.xml");
    const QString frame = QStringLiteral("<p:graphicFrame xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
                                         "xmlns:p=\"http://schemas.openxmlformats.org/presentationml/2006/main\"><p:nvGraphicFramePr><p:cNvPr id=\"2\" name=\"\"/><p:cNvGraphicFramePr/><p:nvPr/></p:nvGraphicFramePr>"
                                         "<p:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"0\" cy=\"0\"/></p:xfrm><a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/chart\">"
                                         "<c:chart xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\" r:id=\"rId1\"/></a:graphicData></a:graphic></p:graphicFrame>");
    return QJsonObject{{"item", id}, {"main", main}, {"frameXml", frame}, {"parts", QJsonObject{{main, QJsonObject{{"type", QStringLiteral("application/vnd.openxmlformats-officedocument.drawingml.chart+xml")}, {"rels", QJsonArray()}}}}}};
}

// The entry the workbook is to be put in (the chart's own, or a new one) and the name its part is to have, when there is room: false when the chart is on no page, when its part already links to
// something else under the id the chart names, or when the document keeps all the workbooks (or bytes) it may.
bool roomForBook(Document &doc, const PictureItem &pic, qint64 bytes, QJsonObject *entry, QString *name, bool *limit)
{
    *limit = false;
    if (!pageHolding(doc, pic.id)) return false;
    const KeptChart k = keptChartOf(doc, pic.id);
    *entry = k.page ? k.entry : newKeptChart(pic.id);
    const QString main = entry->value(QStringLiteral("main")).toString();
    const QJsonObject parts = entry->value(QStringLiteral("parts")).toObject();
    const QString id = office::sheet::chartBookRelationshipId();
    QString have;
    for (const QJsonValue &r : parts.value(main).toObject().value(QStringLiteral("rels")).toArray()) {
        const QJsonObject rel = r.toObject();
        if (rel.value(QStringLiteral("id")).toString() != id) continue;
        if (!isWorkbookRel(rel)) return false;
        have = rel.value(QStringLiteral("target")).toString();
    }
    const KeptChartLimits lim = keptChartLimits();
    if (bytes > lim.workbook) {
        *limit = true;
        return false;
    }
    qint64 heldBytes = 0;
    if (!have.isEmpty()) {
        if (!usablePartName(have)) return false;
        *name = have;
        heldBytes = partBytesOf(parts.value(have).toObject());
    } else {
        for (int i = 1; i < 1000; ++i) {
            const QString candidate = QStringLiteral("/ppt/embeddings/ChartData%1.xlsx").arg(i);
            if (!parts.contains(candidate)) {
                *name = candidate;
                break;
            }
        }
        if (name->isEmpty()) return false;
    }
    const KeptWorkbookTotals now = keptWorkbooksIn(doc);
    const bool room = now.workbooks + (have.isEmpty() ? 1 : 0) <= lim.workbooks && now.bytes - heldBytes + bytes <= lim.bytes;
    *limit = !room;
    return room;
}

// Puts the workbook in the chart's kept entry, with the chart part it was just written into (roomForBook said it fits).
void putBook(Document &doc, const PictureItem &pic, QJsonObject entry, const QString &name, const QByteArray &book)
{
    const QString main = entry.value(QStringLiteral("main")).toString();
    QJsonObject parts = entry.value(QStringLiteral("parts")).toObject();
    QJsonObject mainPart = parts.value(main).toObject();
    QJsonArray rels = mainPart.value(QStringLiteral("rels")).toArray();
    bool linked = false;
    for (const QJsonValue &r : std::as_const(rels))
        if (r.toObject().value(QStringLiteral("id")).toString() == office::sheet::chartBookRelationshipId()) linked = true;
    if (!linked) rels.append(QJsonObject{{"id", office::sheet::chartBookRelationshipId()}, {"type", kBookRelType}, {"target", name}});
    const QJsonObject was = mainPart;
    mainPart = partOf(pic.chartXml, was.value(QStringLiteral("type")).toString(), rels);
    parts[main] = mainPart;
    parts[name] = partOf(book, kBookType, QJsonArray());
    entry[QStringLiteral("parts")] = parts;
    entry.remove(QStringLiteral("unchanged"));
    PageBase *page = pageHolding(doc, pic.id);
    if (!page) return;
    QJsonArray charts = page->props.value(QStringLiteral("charts")).toArray();
    bool put = false;
    for (int i = 0; i < charts.size() && !put; ++i)
        if (charts[i].toObject().value(QStringLiteral("item")).toString() == pic.id && charts[i].toObject().value(QStringLiteral("kind")).toString().isEmpty()) {
            charts[i] = entry;
            put = true;
        }
    if (!put) charts.append(entry);
    page->props[QStringLiteral("charts")] = charts;
}
} // namespace

bool setChartKeepingBook(Document &doc, PictureItem &pic, const office::Chart &chart, const QSizeF &wanted, bool *noRoom)
{
    if (noRoom) *noRoom = false;
    // (a chart that was kept with a workbook of ours and is laid out no more, or has no room for it, is kept as a chart that holds its numbers, and its workbook goes)
    const KeptChart was = keptChartOf(doc, pic.id);
    const bool hadBook = !was.entry.isEmpty() && !workbookNameOf(was.entry).isEmpty() && !pic.chartXml.isEmpty() && !externalIdOf(pic.chartXml).isEmpty();
    office::Chart pointed = chart;
    QByteArray book;
    QJsonObject entry;
    QString name;
    if (office::sheet::chartMakeBook(pointed, &book)) {
        bool limit = false;
        if (roomForBook(doc, pic, book.size(), &entry, &name, &limit)) {
            if (!setChartOf(doc, pic, pointed, wanted)) return false;
            putBook(doc, pic, entry, name, book);
            office::sheet::chartNoteOwnBook(pic.chartXml, book);
            return true;
        }
        if (noRoom) *noRoom = limit;
    }
    if (!setChartOf(doc, pic, chart, wanted)) return false;
    if (hadBook && was.page) {
        QJsonArray charts = was.page->props.value(QStringLiteral("charts")).toArray();
        QJsonObject e = withoutWorkbook(was.entry);
        QJsonObject parts = e.value(QStringLiteral("parts")).toObject();
        const QString main = e.value(QStringLiteral("main")).toString();
        QJsonObject mainPart = parts.value(main).toObject();
        const QByteArray bytes = pic.chartXml;
        mainPart[QStringLiteral("data")] = QString::fromLatin1(bytes.toBase64());
        mainPart[QStringLiteral("bytes")] = double(bytes.size());
        mainPart[QStringLiteral("sha")] = QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha1).toHex());
        parts[main] = mainPart;
        e[QStringLiteral("parts")] = parts;
        e.remove(QStringLiteral("unchanged"));
        charts[was.at] = e;
        was.page->props[QStringLiteral("charts")] = charts;
    }
    return true;
}

bool giveChartItsBook(Document &doc, PictureItem &pic, bool *noRoom)
{
    if (noRoom) *noRoom = false;
    office::Chart chart;
    if (!readChartOf(doc, pic, &chart) || !chart.externalDataId.isEmpty()) return false;
    const auto s = said(doc, pic);
    if (!s || !s->fullyModeled) return false;
    return setChartKeepingBook(doc, pic, chart, pic.rect.size(), noRoom) && !externalIdOf(pic.chartXml).isEmpty();
}


} // namespace jp
