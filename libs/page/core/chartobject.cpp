#include "core/chartobject.h"
#include "core/items.h"

#include "office/chart_write.h"
#include "sheet/chartembed.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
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
thread_local QVector<QPair<QString, QByteArray>> g_decoded;

QString digestOfKept(const KeptWorkbook &w)
{
    const QString sha = w.object.value(QStringLiteral("sha")).toString();
    if (!sha.isEmpty() || w.object.isEmpty()) return sha;
    return QString::fromLatin1(QCryptographicHash::hash(QByteArray::fromBase64(w.object.value(QStringLiteral("data")).toString().toLatin1()), QCryptographicHash::Sha1).toHex());
}
} // namespace

namespace {
// What the last charts said of themselves, by their part: selecting a chart and showing its tab asks again and again, and a part is read and checked whole each time otherwise.
struct Said {
    office::sheet::ChartInfo info;
    bool fullyModeled = false;
};
constexpr int kSaidKept = 16;
thread_local QHash<QByteArray, Said> g_said;
thread_local qint64 g_infosMade = 0;

const Said *said(const Document &doc, const PictureItem &pic)
{
    if (pic.chartXml.isEmpty()) return nullptr;
    // (What a chart says does not depend on the colors it is read with, but whether it reads does not either: the key is the part.)
    // (A chart that reads a workbook kept with it says what the cells hold: the workbook is part of the key.)
    // (the digest the page kept with the workbook is in the key: the workbook is decoded only for a chart not said yet)
    QByteArray key = QCryptographicHash::hash(pic.chartXml, QCryptographicHash::Sha1);
    if (pic.chartXml.contains("externalData")) key += digestOfKept(keptWorkbookOf(doc, pic)).toLatin1();
    if (const auto it = g_said.constFind(key); it != g_said.cend()) return &*it;
    office::Chart chart;
    Said made;
    if (readChartOf(doc, pic, &chart)) {
        ++g_infosMade;
        made.info = office::sheet::chartInfoOf(chart, pic.chartXml, chart.externalDataId.isEmpty() ? QByteArray() : chartWorkbookOf(doc, pic));
        made.fullyModeled = office::chartIsFullyModeled(pic.chartXml);
    }
    if (g_said.size() >= kSaidKept) g_said.clear();
    return &*g_said.insert(key, made);
}
} // namespace

qint64 chartInfosMadeForTest() { return g_infosMade; }

office::sheet::ChartInfo chartInfoOfPicture(const Document &doc, const PictureItem &pic)
{
    const Said *s = said(doc, pic);
    return s ? s->info : office::sheet::ChartInfo();
}

bool chartIsChangeable(const Document &doc, const PictureItem &pic)
{
    const Said *s = said(doc, pic);
    return s && s->fullyModeled;
}

QByteArray chartWorkbookOf(const Document &doc, const PictureItem &pic)
{
    const KeptWorkbook w = keptWorkbookOf(doc, pic);
    if (w.object.isEmpty()) return QByteArray();
    const QString sha = w.object.value(QStringLiteral("sha")).toString();
    if (!sha.isEmpty())
        for (const auto &d : std::as_const(g_decoded))
            if (d.first == sha) return d.second;
    const QString data = w.object.value(QStringLiteral("data")).toString();
    // (a workbook past what a chart's is read with is not read: the base64 is a third larger than the bytes)
    if (data.size() > office::sheet::kMostEmbeddedWorkbookBytes / 3 * 4 + 8) return QByteArray();
    const QByteArray bytes = QByteArray::fromBase64(data.toLatin1());
    if (!sha.isEmpty()) {
        // (at most 4 workbooks and 32 MB in all, oldest out first: a closed document's stay here until pushed out)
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
    const Said *s = said(doc, pic);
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
    workbook[QStringLiteral("sha")] = QString::fromLatin1(QCryptographicHash::hash(made, QCryptographicHash::Sha1).toHex());
    parts[part] = workbook;
    entry[QStringLiteral("parts")] = parts;
    if (!setChartOf(doc, pic, chart, pic.rect.size())) return false;
    QJsonArray charts = kept.page->props.value(QStringLiteral("charts")).toArray();
    charts[kept.at] = entry;
    kept.page->props[QStringLiteral("charts")] = charts;
    return true;
}

bool changeChartOf(Document &doc, PictureItem &pic, const std::function<bool(office::Chart &)> &edit)
{
    office::Chart chart;
    if (!readChartOf(doc, pic, &chart)) return false;
    // A chart with parts the model does not hold is changed in what it holds only when writing it back loses nothing.
    const Said *s = said(doc, pic);
    if (!s || !s->fullyModeled) return false;
    if (!edit(chart)) return false;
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
// The kept parts of a chart (an entry of the page's "charts" with no kind: the others are objects, diagrams, and equations).
bool isChartEntry(const QJsonObject &e) { return e.value(QStringLiteral("kind")).toString().isEmpty(); }

qint64 partBytesOf(const QJsonObject &part) { return part.value(QStringLiteral("data")).toString().size() / 4 * 3; }

qint64 entryBytesOf(const QJsonObject &e)
{
    qint64 n = 0;
    const QJsonObject parts = e.value(QStringLiteral("parts")).toObject();
    for (auto it = parts.begin(); it != parts.end(); ++it) n += partBytesOf(it.value().toObject());
    return n;
}

// The name of the part the chart's own part relates to as its workbook (a package or an object), else empty.
QString workbookNameOf(const QJsonObject &e)
{
    const QJsonObject parts = e.value(QStringLiteral("parts")).toObject();
    const QJsonObject main = parts.value(e.value(QStringLiteral("main")).toString()).toObject();
    for (const QJsonValue &r : main.value(QStringLiteral("rels")).toArray()) {
        const QJsonObject rel = r.toObject();
        const QString type = rel.value(QStringLiteral("type")).toString();
        if (!rel.value(QStringLiteral("external")).toBool() && (type.endsWith(QLatin1String("/package")) || type.endsWith(QLatin1String("/oleObject"))) && parts.contains(rel.value(QStringLiteral("target")).toString()))
            return rel.value(QStringLiteral("target")).toString();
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
bool entryIsWithinLimits(const QJsonObject &e)
{
    const QJsonObject parts = e.value(QStringLiteral("parts")).toObject();
    return parts.size() <= kMostKeptChartParts && parts.contains(e.value(QStringLiteral("main")).toString());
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
} // namespace

KeptWorkbookTotals keptWorkbooksIn(const Document &doc)
{
    KeptWorkbookTotals t;
    auto count = [&](const PageBase &p) {
        for (const QJsonValue &v : p.props.value(QStringLiteral("charts")).toArray()) {
            const QJsonObject e = v.toObject();
            if (!isChartEntry(e) || workbookNameOf(e).isEmpty()) continue;
            ++t.workbooks;
            t.bytes += entryBytesOf(e);
        }
    };
    for (const auto &p : doc.pages) count(*p);
    for (const auto &m : doc.masters) count(*m);
    return t;
}

QJsonArray keptChartEntriesOf(const PageBase &page, const QSet<QString> &ids)
{
    QJsonArray found;
    qint64 bytes = 0;
    for (const QJsonValue &v : page.props.value(QStringLiteral("charts")).toArray()) {
        if (!isChartEntry(v.toObject()) || !ids.contains(v.toObject().value(QStringLiteral("item")).toString())) continue;
        // (what a copy carries is held under what a paste takes: past it, the chart is pasted without its workbook, and the person is told)
        const qint64 size = entryBytesOf(v.toObject());
        if (bytes + size > kMostCopiedKeptBytes) continue;
        bytes += size;
        found.append(v);
    }
    return found;
}

int putKeptChartEntries(Document &doc, PageBase &page, const QJsonArray &entries, const QHash<QString, QString> &copies)
{
    KeptWorkbookTotals total = keptWorkbooksIn(doc);
    QJsonArray charts = page.props.value(QStringLiteral("charts")).toArray();
    QSet<QString> held;
    for (const QJsonValue &v : charts) held.insert(v.toObject().value(QStringLiteral("item")).toString());
    QSet<QString> withBook;
    for (const QJsonValue &v : entries) {
        QJsonObject e = v.toObject();
        const QString id = copies.value(e.value(QStringLiteral("item")).toString());
        if (id.isEmpty() || held.contains(id) || !isChartEntry(e) || !entryIsWithinLimits(e)) continue;
        if (const QString book = workbookNameOf(e); !book.isEmpty()) {
            const qint64 size = entryBytesOf(e);
            if (partBytesOf(e.value(QStringLiteral("parts")).toObject().value(book).toObject()) > office::sheet::kMostEmbeddedWorkbookBytes || total.workbooks + 1 > kMostKeptWorkbooksInDocument || total.bytes + size > kMostKeptWorkbookBytesInDocument) {
                e = withoutWorkbook(e);
            } else {
                ++total.workbooks;
                total.bytes += size;
                withBook.insert(id);
            }
        }
        e[QStringLiteral("item")] = id;
        charts.append(e);
        held.insert(id);
    }
    if (!charts.isEmpty()) page.props[QStringLiteral("charts")] = charts;
    QHash<QString, PictureItem *> pictures;
    picturesWithCharts(page.items, &pictures);
    int left = 0;
    for (auto it = copies.begin(); it != copies.end(); ++it) {
        PictureItem *pic = pictures.value(it.value());
        if (!pic || !namesWorkbook(*pic) || withBook.contains(it.value())) continue;
        dropExternalData(*pic);
        ++left;
    }
    return left;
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
    return putKeptChartEntries(doc, to, keptChartEntriesOf(from, ids), copies);
}

namespace {
// One page's workbooks, against what the document has already (`total`, added to); the pictures of the page lose the name of the workbook taken off.
int limitPage(PageBase &p, KeptWorkbookTotals *total, const QHash<QString, PictureItem *> &pictures)
{
    int dropped = 0;
    QJsonArray charts = p.props.value(QStringLiteral("charts")).toArray();
    bool changed = false;
    for (int i = 0; i < charts.size(); ++i) {
        const QJsonObject e = charts[i].toObject();
        const QString book = isChartEntry(e) ? workbookNameOf(e) : QString();
        if (book.isEmpty()) continue;
        const qint64 size = entryBytesOf(e);
        if (partBytesOf(e.value(QStringLiteral("parts")).toObject().value(book).toObject()) > office::sheet::kMostEmbeddedWorkbookBytes || total->workbooks + 1 > kMostKeptWorkbooksInDocument || total->bytes + size > kMostKeptWorkbookBytesInDocument) {
            charts[i] = withoutWorkbook(e);
            changed = true;
            ++dropped;
            if (PictureItem *pic = pictures.value(e.value(QStringLiteral("item")).toString())) dropExternalData(*pic);
            continue;
        }
        ++total->workbooks;
        total->bytes += size;
    }
    if (changed) p.props[QStringLiteral("charts")] = charts;
    return dropped;
}
} // namespace

int limitKeptWorkbooks(Document &doc)
{
    KeptWorkbookTotals total;
    QHash<QString, PictureItem *> pictures;
    for (const auto &p : doc.pages) picturesWithCharts(p->items, &pictures);
    for (const auto &m : doc.masters) picturesWithCharts(m->items, &pictures);
    int dropped = 0;
    for (const auto &p : doc.pages) dropped += limitPage(*p, &total, pictures);
    for (const auto &m : doc.masters) dropped += limitPage(*m, &total, pictures);
    return dropped;
}

int limitKeptWorkbooksOn(const Document &doc, PageBase &page)
{
    KeptWorkbookTotals total = keptWorkbooksIn(doc);
    QHash<QString, PictureItem *> pictures;
    picturesWithCharts(page.items, &pictures);
    return limitPage(page, &total, pictures);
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

} // namespace jp
