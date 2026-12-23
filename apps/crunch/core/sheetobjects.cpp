#include "core/sheetobjects.h"
#include "core/cellstyles.h"
#include "core/items.h"
#include "text/fontreplace.h"

#include "core/barcodeclip.h"
#include "grid/gridsheet.h"
#include "office/barcodemarker.h"
#include "sheet/cellref.h"
#include "sheet/xlsformula.h"
#include "office/chart_write.h"
#include "sheet/drawingadd.h"
#include "sheet/drawingsave.h"
#include "io/zip.h"
#include "sheet/xmlscan.h"
#include "office/theme.h"
#include "office/xml.h"
#include "wml/wmlmathpath.h"

#include <QCoreApplication>
#include <QMetaObject>
#include <QRegularExpression>
#include <QPainter>
#include <QPointer>
#include <QSvgRenderer>
#include <QTextBlock>
#include <QTextDocument>
#include "core/barcodeitem.h"
#include "core/syslocale.h"
#include <QThreadPool>

#include <climits>
#include <algorithm>
#include <cmath>
#include <set>

namespace jp::crunch {

using namespace jp::office;
using namespace jp::office::sheet;
using jp::grid::LayerObject;
using jp::grid::RenderRequest;

// What the numbers and words a chart is drawn from come to (never 0).
quint64 chartDataKey(const jp::office::Chart &c)
{
    quint64 h = 1469598103934665603ull;
    auto mix = [&h](quint64 v) { h = (h ^ v) * 1099511628211ull; };
    auto text = [&](const QString &t) { mix(quint64(qHash(t, 7))); mix(quint64(t.size())); };
    text(c.title.text);
    for (const jp::office::ChartAxis &a : c.axes) text(a.title.text);
    for (const jp::office::ChartPlot &plot : c.plots)
        for (const jp::office::ChartSeries &s : plot.series) {
            text(s.name);
            mix(quint64(s.categories.size()));
            for (const QString &t : s.categories) text(t);
            mix(quint64(s.values.size()));
            for (const double v : s.values) mix(quint64(qHash(v, 11)));
            mix(quint64(s.categoryNumbers.size()));
            for (const double v : s.categoryNumbers) mix(quint64(qHash(v, 13)));
            mix(quint64(s.xValues.size()));
            for (const double v : s.xValues) mix(quint64(qHash(v, 17)));
            for (const jp::office::ChartErrorBars &b : s.errorBars) {
                mix(quint64(b.plus.size()));
                for (const double v : b.plus) mix(quint64(qHash(v, 19)));
                mix(quint64(b.minus.size()));
                for (const double v : b.minus) mix(quint64(qHash(v, 23)));
            }
        }
    for (const QStringList *names : {&c.pivotButtons.filterNames, &c.pivotButtons.categoryNames, &c.pivotButtons.dataNames, &c.pivotButtons.seriesNames}) {
        mix(quint64(names->size()));
        for (const QString &t : *names) text(t);
    }
    return h | 1;
}

namespace {

jp::office::sheet::ObjectMarks marksOf(const jp::office::sheet::DrawingObject &m) { return {m.locked, m.hidden}; }

// An object's shape as the drawing code reads it, whether or not the file hides it: the object is listed and drawn, or not drawn, by the layer (its box in the Selection Pane), not by the item.
jp::ItemPtr readShownShape(const QDomElement &element, const jp::office::DrawingContext &context)
{
    jp::ItemPtr item = jp::office::readShape(element, context);
    if (item) item->hidden = false;
    return item;
}

// What the drawing code may keep for the whole workbook, as a presentation's import may (the sample workbooks' largest drawing holds 1,889 shapes, 313 texts, and 75 pictures).
// The objects the file hides that are listed (a real file hides a few; the limit is the workbook's object limit).
constexpr int kMaxHiddenListed = kMaxWorkbookObjects;
int g_hiddenListedLimit = kMaxHiddenListed;   // (a test sets it lower)
constexpr qint64 kBudgetObjects = kMaxWorkbookObjects, kBudgetStories = 30000, kBudgetParagraphs = 300000, kBudgetRuns = 500000, kBudgetLetters = 20000000;
// A chart part, once inflated, is read only if it is no larger than this (the largest real one is 1.8 MB).
constexpr qint64 kMaxChartPartBytes = qint64(32) << 20;
// A sheet's chart parts' references are read for saving from at most this many parts.
constexpr int kMaxChartParts = 20000;
// When rows or columns are inserted or deleted, the charts on the screen are looked at to see whether they would be drawn from other numbers: at most this many points are read for it in all
// (past it, a chart is drawn again without looking).
constexpr qint64 kMaxMovedChartCells = 400000;

// How far a stroke reaches beyond the edge of the box, in the grid's units at 100% (points are 4/3 of them).
double strokeReach(const Item &item, int depth)
{
    double reach = item.stroke.width * 4.0 / 3.0 / 2.0 + 2.0;
    if (item.type() == ItemType::Line) reach += 4.0;   // (a line's arrow heads)
    if (item.type() == ItemType::Group && depth < 64)
        for (const ItemPtr &c : static_cast<const GroupItem &>(item).children) reach = std::max(reach, strokeReach(*c, depth + 1));
    return std::min(reach, 24.0);
}

// How far the shadow, glow, and reflection of a shape reach beyond its box, in the grid's units at 100% (points are 4/3 of them): the margin its picture is made with, so that they are not
// cut off at the box. Past a few hundred units (a reflection of a tall shape, a glow of the widest the format has) the rest is left off. A group reaches as far as the widest of its shapes do.
double effectsReach(const Item &item, int depth)
{
    const Effects &fx = item.fx;
    double points = 0;
    if (fx.shadow.on && !fx.shadow.inner) points = std::max(points, fx.shadow.distance + fx.shadow.blur * 2 + std::max(0.0, fx.shadow.size - 100) / 100 * std::max(item.rect.width(), item.rect.height()) / 2);
    if (fx.glow.on) points = std::max(points, fx.glow.size + 2);
    if (fx.reflection.on) points = std::max(points, fx.reflection.distance + fx.reflection.size * item.rect.height() + fx.reflection.blur * 2);
    double reach = std::min(points * 4.0 / 3.0, 400.0);
    if (item.type() == ItemType::Group && depth < 64)
        for (const ItemPtr &c : static_cast<const GroupItem &>(item).children) reach = std::max(reach, effectsReach(*c, depth + 1));
    return reach;
}

bool hasLine(const Item &item, int depth)
{
    if (item.type() == ItemType::Line) return true;
    if (item.type() == ItemType::Group && depth < 64)
        for (const ItemPtr &c : static_cast<const GroupItem &>(item).children)
            if (hasLine(*c, depth + 1)) return true;
    return false;
}

bool sameEdit(const StructEdit &a, const StructEdit &b)
{
    return a.kind == b.kind && a.sheet == b.sheet && a.first == b.first && a.count == b.count && a.row1 == b.row1 && a.col1 == b.col1 && a.row2 == b.row2 && a.col2 == b.col2 && a.toSheet == b.toSheet &&
           a.toRow == b.toRow && a.toCol == b.toCol && a.dRow == b.dRow && a.dCol == b.dCol;
}

// A chart made into a picture: this runs on a worker, and touches nothing but what it is given.
QImage drawChart(const Chart &chart, const QSizeF &points, const RenderRequest &q)
{
    Chart shown = chart;
    shown.drawTrendlines = true;
    const QByteArray svg = chartSvg(shown, points);
    QSvgRenderer renderer(svg);
    if (!renderer.isValid()) return QImage();
    QImage img(q.pixels, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    renderer.render(&p, q.inner);
    return img;
}

QImage nothing(const RenderRequest &q)
{
    QImage img(q.pixels, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    return img;
}

// The document a sheet's drawings are set in. Its text policy is what a workbook's shapes do with their words: the words shrink where the shape says they do (as a text box's
// do), are not hyphenated (a text box's from a workbook are not), stay upright in a shape flipped left to right, and turn 180 degrees in one flipped top to bottom.
std::unique_ptr<jp::Document> newDrawingDocument()
{
    auto doc = std::make_unique<jp::Document>();
    doc->textPolicy = Document::TextPolicy::sheet();
    return doc;
}

} // namespace

SheetObjects::SheetObjects(QObject *parent) : QObject(parent), m_doc(newDrawingDocument())
{
    // a control that changed (a cell it is linked to, an Undo): put in the layer if it is to be there, and drawn again
    connect(&m_controls, &SheetControls::changed, this, [this](int sheet, int id) {
        if (sheet != m_shown) return;
        const jp::grid::ObjectLayer &layer = m_layer;
        bool inLayer = false;
        for (int i = 0; i < layer.count() && !inLayer; ++i) inLayer = layer.object(i).id == id;
        const bool gone = m_controls.isGone(sheet, id);
        if (inLayer) {
            m_layer.setDeleted(id, gone);
            m_layer.setAnchor(id, m_controls.controlOf(sheet, id).anchor);
            m_layer.invalidate(id);
        } else if (!gone) {
            if (const std::optional<jp::grid::LayerObject> lo = m_controls.layerObjectOf(sheet, id)) m_layer.addObject(*lo);
        }
    });
    // an embedded object that changed (a step, an edit saved in the app that made it): put in the layer if it is to be there, and drawn again
    connect(&m_embeds, &SheetEmbeds::changed, this, [this](int sheet, int id) {
        if (sheet != m_shown) return;
        const jp::grid::ObjectLayer &layer = m_layer;
        bool inLayer = false;
        for (int i = 0; i < layer.count() && !inLayer; ++i) inLayer = layer.object(i).id == id;
        const bool gone = m_embeds.isGone(sheet, id);
        if (inLayer) {
            m_layer.setDeleted(id, gone);
            m_layer.setAnchor(id, m_embeds.anchorOf(sheet, id));
            m_layer.invalidate(id);
        } else if (!gone) {
            if (const std::optional<jp::grid::LayerObject> lo = m_embeds.layerObjectOf(sheet, id)) m_layer.addObject(*lo);
        }
    });
    // a slicer that moved, or came back or went with its cells: as a control is, and a slicer whose look changed is drawn again
    connect(&m_slicers, &SheetSlicers::changed, this, [this](int sheet, int id) {
        if (sheet != m_shown) return;
        const jp::grid::ObjectLayer &layer = m_layer;
        bool inLayer = false;
        for (int i = 0; i < layer.count() && !inLayer; ++i) inLayer = layer.object(i).id == id;
        const bool gone = m_slicers.isGone(sheet, id);
        if (inLayer) {
            m_layer.setDeleted(id, gone);
            m_layer.setAnchor(id, m_slicers.anchorOf(sheet, id));
            m_layer.invalidate(id);
        } else if (!gone) {
            if (const std::optional<jp::grid::LayerObject> lo = m_slicers.layerObjectOf(sheet, id)) {
                m_layer.addObject(*lo);
                // (it comes back where the file draws it, not over the others: after the objects whose place in the drawing is before its own)
                const int ordinal = m_slicers.ordinalOf(sheet, id);
                size_t before = 0;
                for (int k = 0; k + 1 < m_layer.count(); ++k) {
                    const int other = m_layer.object(k).id;
                    int theirs = INT_MAX;
                    if (isSlicerId(other)) theirs = m_slicers.ordinalOf(sheet, other);
                    else if (!isControlId(other) && !isEmbedId(other))
                        if (const Object *o = find(sheet, other)) theirs = o->meta.ordinal;
                    if (theirs < ordinal) ++before;
                }
                m_layer.moveObject(id, before);
            }
        }
    });
    connect(&m_slicers, &SheetSlicers::lookChanged, this, [this](int sheet, int id) {
        if (sheet == m_shown) m_layer.invalidate(id);
    });
    m_embeds.setBoxSource([this](int sheet, int id, double *w, double *h) {
        if (sheet != m_shown) return false;
        bool ok = false;
        const jp::grid::ObjectBox box = m_layer.boxNow(id, &ok);
        if (!ok) return false;
        *w = box.w;
        *h = box.h;
        return true;
    });
}

SheetObjects::~SheetObjects()
{
    m_layer.setObjects({});   // (the pictures' draw functions refer to this)
}

namespace {
// Whether a drawing part has a textlink that is not empty (the programs that write them put textlink="" on every shape).
bool hasTextLink(const QByteArray &xml)
{
    for (qsizetype at = xml.indexOf("textlink="); at >= 0; at = xml.indexOf("textlink=", at + 9)) {
        const qsizetype q = at + 9;
        if (q + 1 < xml.size() && (xml[q] == '"' || xml[q] == '\'') && xml[q + 1] != xml[q]) return true;
    }
    return false;
}
} // namespace

void SheetObjects::open(const std::shared_ptr<Workbook> &book)
{
    ++m_generation;
    m_layer.setObjects({});
    m_book = book;
    m_controls.open(book);
    m_embeds.open(book);
    m_slicers.open(book);
    m_cells.reset();
    m_source = nullptr;
    m_values = nullptr;
    m_sheets.clear();
    m_applied.clear();
    m_partRefs.clear();
    m_chartSheet.clear();
    m_drawingOwner.clear();
    m_linkIndex.clear();
    m_linkIndexClean = false;
    m_anyLinked = false;
    m_linksListed = false;
    m_linkSheets.clear();
    m_linkChars = 0;
    if (m_book) {
        m_sheets.resize(size_t(m_book->info().sheets.size()));
        // the sheet each chart is on, by the drawing of the sheet (its relationships only: no part is read)
        const Package &package = m_book->objectPackage();
        for (int sheet = 0; sheet < m_book->info().sheets.size(); ++sheet) {
            const QString drawing = drawingPartOf(package, m_book->info().sheets[sheet].part);
            if (drawing.isEmpty()) continue;
            if (m_drawingOwner.contains(drawing.toLower())) continue;   // (a drawing two sheets name is the first sheet's: the second has none)
            m_drawingOwner.insert(drawing.toLower(), sheet);
            if (hasTextLink(package.part(drawing))) m_linkSheets.push_back(sheet);   // (its shapes' links follow the edits, and are saved, though the sheet is never shown)
            for (const Relationship &r : package.relationshipsOfType(drawing, QStringLiteral("/chart")))
                if (!r.external && !m_chartSheet.contains(r.target.toLower())) m_chartSheet.insert(r.target.toLower(), sheet);
        }
    }
    m_doc = newDrawingDocument();
    m_layoutCache.clear();
    m_images.clear();
    m_budget = DrawingBudget();
    m_diagramPictures.clear();
    m_diagramsDrawn = m_diagramPartsRead = 0;
    m_diagramBytes = m_diagramDataBytes = 0;
    m_contextRead = false;
    m_shown = -1;
    m_objectsMade = 0;
    m_deadMade = 0;
    m_hiddenListed = 0;
    m_chartPartsRead = 0;
}

void SheetObjects::setCells(const WorkbookSource *source, const jp::grid::ValueStore *values)
{
    ++m_linkEpoch;
    m_source = source;
    m_values = values;
    m_cells.reset();
    if (!m_book || !source) return;
    m_cells = std::make_unique<jp::grid::WorkbookChartCells>(source, values, &m_book->styles(), m_book->info().dateSystem);
    // the charts shown are drawn again, from the cells
    m_layer.invalidateAll();
    listLinkedSheets();
    for (size_t i = 0; i < m_sheets.size(); ++i)
        if (m_sheets[i].listed) resolveLinks(int(i), m_sheets[i]);
    refreshAllLinked();
}

void SheetObjects::listLinkedSheets()
{
    if (m_linksListed) return;
    m_linksListed = true;
    for (const int sheet : std::as_const(m_linkSheets)) sheetState(sheet);
}

bool SheetObjects::isChartSheet(int sheet) const
{
    return m_book && sheet >= 0 && sheet < m_book->info().sheets.size() && m_book->info().sheets[sheet].kind == SheetKind::Chartsheet;
}

QStringList SheetObjects::sheetNames() const
{
    QStringList names;
    if (m_book)
        for (const SheetEntry &e : m_book->info().sheets) {
            if (!e.isNew) {
                names << e.fileName;
                continue;
            }
            // a sheet a person added is named in references by the name it was made with (the renames since are followed after the edits)
            QString name = e.deleted ? QString() : e.name;
            if (m_sheetOps && !name.isEmpty()) {
                const std::vector<SheetOp> &ops = m_sheetOps();
                for (size_t i = ops.size(); i-- > 0;)
                    if (ops[i].kind == SheetOp::Kind::Rename && ops[i].newName.compare(name, Qt::CaseInsensitive) == 0) name = ops[i].name;
            }
            names << name;
        }
    return names;
}

QString SheetObjects::followSheetOps(const QString &ref) const
{
    if (!m_sheetOps || ref.isEmpty()) return ref;
    QString f = ref;
    for (const SheetOp &op : m_sheetOps()) {
        if (op.kind == SheetOp::Kind::Rename) f = renameSheetInFormula(f, op.name, op.newName);
        else f = deleteSheetInFormula(f, op.name);
    }
    return f;
}

void SheetObjects::refreshRefs(Object &o) const
{
    o.refs = o.movedRefs;
    for (QString &ref : o.refs) ref = followSheetOps(ref);
}

void SheetObjects::sheetsChanged()
{
    ++m_linkEpoch;
    m_linkIndexClean = false;
    if (!m_book) return;
    // room for the sheets there are (one added or copied has no drawing; one taken away by Undo is let go of)
    m_sheets.resize(size_t(m_book->info().sheets.size()));
    m_embeds.sheetsChanged();
    if (m_shown >= int(m_sheets.size())) m_shown = -1;
    qint64 budget = kMaxMovedChartCells;
    for (size_t i = 0; i < m_sheets.size(); ++i)
        for (const std::shared_ptr<Object> &o : m_sheets[i].objects) {
            if (o->movedRefs.isEmpty() && o->baseRefs.isEmpty()) continue;
            const QStringList before = o->refs;
            refreshRefs(*o);
            if (o->refs != before && int(i) == m_shown && o->chart && chartDataChanged(int(i), *o, &budget)) m_layer.invalidate(o->id);
        }
    refreshAllLinked();
}

void SheetObjects::readContext()
{
    if (m_contextRead) return;
    m_contextRead = true;
    m_theme = defaultTheme();
    m_formats = QDomElement();
    m_themeDoc = QDomDocument();
    using B = DrawingBudget;
    m_budget.left[B::Objects] = kBudgetObjects;
    m_budget.left[B::Stories] = kBudgetStories;
    m_budget.left[B::Cells] = 50000;
    m_budget.left[B::Paragraphs] = kBudgetParagraphs;
    m_budget.left[B::Runs] = kBudgetRuns;
    m_budget.left[B::Letters] = kBudgetLetters;
    loadTheme();
}

// The workbook's theme as it is now (a theme set here is not in the package until the workbook is saved): the colors, the fonts, and the format scheme the shapes take their effects from.
void SheetObjects::loadTheme()
{
    m_theme = defaultTheme();
    m_formats = QDomElement();
    m_themeDoc = QDomDocument();
    if (m_book->hasTheme()) {
        const Theme t = m_book->theme();
        // (the theme has the colors and fonts in use; its part says the rest)
        ++m_themeParses;
        if (!t.xml.isEmpty() && parseXml(t.xml, &m_themeDoc)) {
            m_theme = t;
            m_formats = child(child(m_themeDoc.documentElement(), ns::A, QStringLiteral("themeElements")), ns::A, QStringLiteral("fmtScheme"));
        } else {
            m_themeDoc = QDomDocument();
        }
    }
    m_doc->fonts = {m_theme.name, m_theme.majorLatin, m_theme.minorLatin};
    // (what is drawn with a color of the theme, an equation's letters among it, is drawn with the workbook's: the scheme the pickers offer)
    m_doc->colors = workbookColorScheme(m_book->styles());
}

void SheetObjects::themeChanged()
{
    // (not read yet: it is read as it is when the first object needs it)
    if (!m_book || !m_contextRead) return;
    loadTheme();
    for (size_t si = 0; si < m_sheets.size(); ++si) {
        Sheet &s = m_sheets[si];
        const bool shown = int(si) == m_shown;
        if (s.context) {
            s.context->theme = m_theme;
            s.context->formats = m_formats;
        }
        // (the charts read are read again with the colors the theme has now, when each is next wanted: a workbook of many charts does not read them all here)
        s.parsed.clear();
        for (const std::shared_ptr<Object> &o : s.objects) {
            if (!o->built || o->deleted) continue;
            if (o->meta.kind == ObjectKind::Chart) {
                if (!o->chart || !o->fileChart || o->added) continue;   // (a chart made here has the colors it was given; one changed here is read again for what still follows the theme)
                o->chartStale = true;
                o->drawnKey = 0;
                if (shown) m_layer.invalidate(o->id);
            } else if (o->meta.kind == ObjectKind::Diagram) {
                if (const jp::ItemPtr again2 = diagramItem(s, *o)) {
                    o->item = again2;
                    if (shown) m_layer.invalidate(o->id);
                }
            } else if (o->item && (!o->madeHere || (o->meta.kind != ObjectKind::Picture && !isBarcodeItem(o->item.get())))) {   // (a shape a person made, pasted, or restyled here follows the theme too: it is drawn from its own element)
                if (o->textLinked && o->linkShownValid) setShapeLinkText(o->meta.element, o->linkShown);
                if (o->ownContext) {   // (the context a made shape was drawn in is a copy of the sheet's: it has the theme as it was)
                    o->ownContext->theme = m_theme;
                    o->ownContext->formats = m_formats;
                }
                if (const jp::ItemPtr again2 = readShownShape(o->meta.element, o->ownContext ? *o->ownContext : *s.context)) {
                    o->item = again2;
                    o->linkStale = false;
                    if (o->equationRgb && again2->type() == jp::ItemType::Equation) {
                        const auto &equation = static_cast<const jp::EquationItem &>(*again2);
                        o->equationRgb->store((equation.fill.isNone() ? QColor(Qt::black) : equation.fill.color.resolve(m_doc->colors)).rgb());
                    }
                    if (shown) m_layer.invalidate(o->id);
                }
            }
        }
    }
    m_layer.layoutChanged();
}

const jp::office::Theme &SheetObjects::theme()
{
    if (m_book) readContext();
    return m_theme;
}

SheetObjects::Sheet &SheetObjects::sheetState(int sheet)
{
    static Sheet none;
    if (sheet < 0 || size_t(sheet) >= m_sheets.size() || !m_book) return none;
    Sheet &s = m_sheets[size_t(sheet)];
    if (!s.listed) list(sheet, s);
    return s;
}

void SheetObjects::list(int sheet, Sheet &s)
{
    s.listed = true;
    readContext();
    const SheetEntry &entry = m_book->info().sheets[sheet];
    s.chartSheet = entry.kind == SheetKind::Chartsheet;
    s.drawingPart = drawingPartOf(m_book->objectPackage(), entry.part);
    if (!s.drawingPart.isEmpty() && m_drawingOwner.value(s.drawingPart.toLower(), sheet) != sheet) s.drawingPart.clear();
    if (s.drawingPart.isEmpty()) return;
    {
        const HiddenInDrawing found = hiddenObjectsOf(m_book->objectPackage().part(s.drawingPart));
        s.hiddenComplete = found.complete;
        for (const int ordinal : found.whole) s.hidden.push_back({ordinal, false});
        for (const HiddenInDrawing::Nested &n : found.nested) s.hidden.push_back({n.ordinal, true});
    }
    QString why;
    const std::shared_ptr<QDomDocument> parsedApart = std::move(s.parsedDoc);   // (what a worker made, if one did)
    s.parsedDoc.reset();
    if (!readDrawing(m_book->objectPackage(), s.drawingPart, &s.drawing, &why, parsedApart)) {
        s.counts.why << tr("a drawing that could not be read (%1)").arg(why);
        return;
    }
    m_slicers.list(sheet, s.drawing.slicers);
    DrawingCounts &c = s.counts;
    c.anchors = s.drawing.anchorsInPart;
    c.skipped = s.drawing.skipped;
    c.truncated = s.drawing.truncated;
    if (s.drawing.truncated) c.why << tr("more than %1 objects in a drawing; the rest are left out").arg(kMaxDrawingAnchors);
    s.context = baseContext();
    s.context->package = &m_book->objectPackage();
    s.context->part = s.drawingPart;
    s.nextId = int(s.drawing.objects.size());
    std::set<int> listedHidden;
    for (const DrawingObject &d : std::as_const(s.drawing.objects)) s.nextShapeId = std::max<qint64>(s.nextShapeId, d.id + 1);
    for (const DrawingObject &d : std::as_const(s.drawing.objects)) {
        switch (d.kind) {
        case ObjectKind::Chart: ++c.charts; break;
        case ObjectKind::Picture: ++c.pictures; break;
        case ObjectKind::Shape: ++c.shapes; break;
        case ObjectKind::Group: ++c.groups; break;
        case ObjectKind::Connector: ++c.connectors; break;
        case ObjectKind::Diagram: ++c.diagrams; break;
        case ObjectKind::Other: break;
        }
        if (d.hidden) {
            ++c.hidden;
            // (an object the file hides is listed, not drawn, and saved hidden unless shown; past the limit it stays in the file unlisted, and Inspect counts and removes it as before)
            if (m_hiddenListed >= g_hiddenListedLimit) {
                c.why << tr("more than %1 hidden objects in a workbook; the rest are not listed").arg(g_hiddenListedLimit);
                continue;
            }
            ++m_hiddenListed;
            listedHidden.insert(d.ordinal);
        }
        auto o = std::make_shared<Object>();
        o->id = d.index;
        o->meta = d;
        o->fileAnchor = o->base = o->anchor = d.anchor;
        o->fileName = d.name;
        o->fileDescription = d.description;
        o->filePrints = d.prints;
        o->fileMarks = marksOf(d);
        readFileLink(s, *o);
        replay(sheet, *o);
        s.objects.push_back(std::move(o));
    }
    // (a hidden object that is listed is an object like the others, and Inspect counts it as one; the byte scan keeps only those that are not: a hidden object inside a group, or of a kind that is not read)
    if (!listedHidden.empty())
        s.hidden.erase(std::remove_if(s.hidden.begin(), s.hidden.end(), [&](const Sheet::HiddenAt &h) { return !h.nested && listedHidden.count(h.ordinal) > 0; }), s.hidden.end());
    if (m_cells) resolveLinks(sheet, s);
}

std::vector<StructEdit> SheetObjects::editsFrom(int at, int to) const
{
    const int end = to < 0 ? int(m_applied.size()) : std::min(to, int(m_applied.size()));
    if (at < 0) at = 0;
    if (at >= end) return {};
    return std::vector<StructEdit>(m_applied.begin() + at, m_applied.begin() + end);
}

QStringList SheetObjects::movedRefList(const QStringList &refs, int sheet, int at, int to) const
{
    QStringList out = refs;
    const std::vector<StructEdit> edits = editsFrom(at, to);
    if (edits.empty()) return out;
    const QStringList names = sheetNames();
    for (QString &ref : out) ref = movedChartRef(ref, names, edits, sheet);
    return out;
}

std::shared_ptr<DrawingContext> SheetObjects::baseContext()
{
    readContext();
    auto context = std::make_shared<DrawingContext>();
    DrawingContext &ctx = *context;
    ctx.theme = m_theme;
    ctx.colors = ColorMap();
    ctx.formats = m_formats;
    ctx.images = &m_images;
    ctx.budget = &m_budget;
    ctx.equations = true;
    ctx.keepHidden = true;   // (an object the file hides is read like the others; whether it is drawn is the layer's, see readShownShape)
    ctx.addImage = [this](const QByteArray &bytes, const QString &format) { return m_doc->addImage(bytes, format); };
    ctx.addMedia = [this](const QByteArray &bytes, const QString &type, const QString &extension) { return m_doc->addMedia(bytes, type, extension); };
    ctx.newStory = [this] { return m_doc->createStory(); };
    ctx.storyDoc = [this](const QString &id) { return m_doc->storyDoc(id); };
    return context;
}

void SheetObjects::replay(int sheet, Object &o)
{
    m_editSteps += qint64(m_applied.size());
    const int n = int(m_applied.size());
    // the anchor: the file's, and each place a person put it, with the edits made between them
    {
        DrawingAnchor anchor = o.base;
        int done = 0;
        for (const jp::crunch::AnchorPlacement &p : o.placements) {
            if (p.at > n) break;
            if (p.at > done) anchor = movedAnchor(anchor, sheet, editsFrom(done, p.at));
            done = std::max(done, p.at);
            anchor = p.anchor;
        }
        if (done < n) anchor = movedAnchor(anchor, sheet, editsFrom(done, n));
        o.anchor = anchor;
    }
    if (!o.baseRefs.isEmpty() || !o.refPlacements.empty()) {
        QStringList refs = o.baseRefs;
        int done = 0;
        for (const jp::crunch::RefPlacement &p : o.refPlacements) {
            if (p.at > n) break;
            if (p.at > done) refs = movedRefList(refs, sheet, done, p.at);
            done = std::max(done, p.at);
            refs = p.refs;
        }
        if (done < n) refs = movedRefList(refs, sheet, done, n);
        o.movedRefs = refs;
        refreshRefs(o);
    }
}

void SheetObjects::applyEdit(int sheet, Object &o, const StructEdit &edit)
{
    ++m_editSteps;
    const std::vector<StructEdit> one = {edit};
    o.anchor = movedAnchor(o.anchor, sheet, one);
    if (o.movedRefs.isEmpty()) return;
    const QStringList names = sheetNames();
    for (QString &ref : o.movedRefs) ref = movedChartRef(ref, names, one, sheet);
    refreshRefs(o);
}

// A diagram of a sheet as a picture: its drawing as the file keeps it (the part its data part names), or a box that says what it is where the file keeps none or the workbook has drawn as many
// diagrams as it may. The size the drawing was made for is the frame's, else what its shapes say.
ItemPtr SheetObjects::diagramItem(Sheet &s, Object &o)
{
    readContext();
    const Package &package = m_book->objectPackage();
    // (The caps come first: past them no data part is inflated, and the diagram is a box.)
    const bool room = m_diagramsDrawn < kMaxDiagramsDrawn && m_diagramBytes < kMaxDiagramBytes && m_diagramPartsRead < kMaxDiagramsDrawn && m_diagramDataBytes < kMaxDiagramBytes;
    const QString key = s.drawingPart + QLatin1Char('|') + o.meta.diagramData;
    auto found = s.diagramParts.constFind(key);
    if (found == s.diagramParts.cend() && room) {
        ++m_diagramPartsRead;
        const Relationship data = package.relationship(s.drawingPart, o.meta.diagramData);
        if (!data.id.isEmpty() && !data.external) m_diagramDataBytes += std::max<qint64>(0, package.partSize(data.target));
        found = s.diagramParts.insert(key, diagramDrawingPartOf(package, s.drawingPart, o.meta.diagramData));
    }
    const QString drawing = found == s.diagramParts.cend() ? QString() : found.value();
    const QSizeF frame(std::clamp(emuToPoints(o.meta.diagramCx), 0.0, kChartMaxSide), std::clamp(emuToPoints(o.meta.diagramCy), 0.0, kChartMaxSide));
    const QString pictureKey = QStringLiteral("%1|%2x%3").arg(drawing).arg(frame.width()).arg(frame.height());
    auto made = m_diagramPictures.constFind(pictureKey);
    if (made == m_diagramPictures.cend()) {
        DiagramPicture pic;
        QByteArray svg;
        if (!drawing.isEmpty() && m_diagramsDrawn < kMaxDiagramsDrawn && m_diagramBytes < kMaxDiagramBytes) {
            ++m_diagramsDrawn;
            svg = diagramDrawingSvg(package.part(drawing), drawing, &package, m_theme, frame, QSizeF(), nullptr, &pic.size);
        }
        if (svg.isEmpty()) {
            pic.size = frame.isEmpty() ? QSizeF(288, 216) : frame;
            svg = diagramPlaceholderSvg(pic.size);
        }
        m_diagramBytes += svg.size();
        pic.svg = svg;
        pic.imageId = m_doc->addImage(svg, QStringLiteral("svg"));
        made = m_diagramPictures.insert(pictureKey, pic);
    }
    auto pic = std::make_shared<PictureItem>();
    pic->rect = QRectF(QPointF(0, 0), made->size);
    pic->imgRect = QRectF(QPointF(0, 0), made->size);
    pic->imageId = made->imageId;
    pic->name = o.meta.name;
    pic->altText = o.meta.description;
    pic->wrap.mode = Wrap::None;
    o.diagramKey = pictureKey;
    return pic;
}

QJsonObject SheetObjects::barcodeOf(int sheet, int id)
{
    Object *o = find(sheet, id);
    if (!o || o->deleted) return {};
    ensureBuilt(sheet, *o);
    return isBarcodeItem(o->item.get()) ? static_cast<const GroupItem *>(o->item.get())->barcode : QJsonObject();
}

QByteArray SheetObjects::diagramPicture(int sheet, int id)
{
    Object *o = find(sheet, id);
    if (!o) return {};
    ensureBuilt(sheet, *o);
    return m_diagramPictures.value(o->diagramKey).svg;
}

// A chart the file gave, whose colors follow the theme, read again with the theme as it is now: done when the chart is next wanted (drawn, edited, copied), not when the theme changes.
void SheetObjects::freshChart(int sheet, Object &o)
{
    o.chartStale = false;
    if (!o.chart || !o.fileChart || o.added) return;   // (a chart made here has the colors it was given)
    const bool changedHere = o.chart != o.fileChart;
    Sheet &s = m_sheets[size_t(sheet)];
    std::shared_ptr<const Chart> chart = s.parsed.value(o.meta.chartPart);
    if (!chart) {
        auto parsed = std::make_shared<Chart>();
        QString error;
        ++m_chartPartsRead;
        if (!readChart(m_book->objectPackage().part(o.meta.chartPart), m_theme, ColorMap(), parsed.get(), &error)) return;
        chart = parsed;
        s.parsed.insert(o.meta.chartPart, chart);
    }
    if (changedHere) {
        // A chart changed here keeps what was changed: only what still has the color the file's chart had (it follows the theme) takes the new theme's, and the chart's own palette and style colors are the new theme's.
        auto merged = std::make_shared<Chart>(*o.chart);
        const Chart &was = *o.fileChart;
        if (merged->originalPalette.isEmpty()) merged->palette = chart->palette;
        else merged->originalPalette = chart->palette;
        if (merged->styleBase == was.styleBase) merged->styleBase = chart->styleBase;
        if (merged->textColor == was.textColor) merged->textColor = chart->textColor;
        merged->styleText = chart->styleText;
        if (merged->plots.size() == chart->plots.size() && was.plots.size() == chart->plots.size()) {
            for (qsizetype p = 0; p < merged->plots.size(); ++p) {
                const bool same = merged->plots[p].series.size() == chart->plots[p].series.size() && was.plots[p].series.size() == chart->plots[p].series.size();
                if (!same) continue;
                for (qsizetype k = 0; k < merged->plots[p].series.size(); ++k) {
                    ChartSeries &now = merged->plots[p].series[k];
                    if (now.color == was.plots[p].series[k].color) now.color = chart->plots[p].series[k].color;
                }
            }
        }
        o.chart = merged;
        o.fileChart = chart;
        o.drawnKey = 0;
        return;
    }
    o.chart = o.fileChart = chart;
    o.drawnKey = 0;
}

void SheetObjects::ensureBuilt(int sheet, Object &o)
{
    if (o.chartStale) freshChart(sheet, o);
    if (o.built) return;
    o.built = true;
    Sheet &s = m_sheets[size_t(sheet)];
    auto leaveOut = [&](const QString &why) {
        ++s.counts.leftOut;
        s.counts.why << why;
    };
    if (m_objectsMade - m_deadMade >= kMaxWorkbookObjects) {
        leaveOut(tr("more objects than the %1 a workbook may show").arg(kMaxWorkbookObjects));
        return;
    }
    if (o.meta.kind == ObjectKind::Chart) {
        const QString part = o.meta.chartPart;
        std::shared_ptr<const Chart> chart = s.parsed.value(part);
        if (!chart) {
            if (s.failedParts.contains(part)) {
                leaveOut(s.failedParts.value(part));
                return;
            }
            // (a part is read once, however many anchors name it)
            QString why;
            if (m_book->objectPackage().partSize(part) > kMaxChartPartBytes) {
                why = tr("a chart part that is too large (%1)").arg(o.meta.name);
            } else {
                auto parsed = std::make_shared<Chart>();
                ++m_chartPartsRead;
                QString error;
                if (readChart(m_book->objectPackage().part(part), m_theme, ColorMap(), parsed.get(), &error)) {
                    chart = parsed;
                    s.parsed.insert(part, chart);
                } else {
                    why = tr("a chart that could not be read (%1)").arg(error);
                }
            }
            if (!chart) {
                s.failedParts.insert(part, why);
                leaveOut(why);
                return;
            }
        }
        o.chart = chart;
        o.fileChart = chart;
        o.baseRefs = chartRefs(*chart);
        o.movedRefs = o.baseRefs;
        const QStringList names = sheetNames();
        if (!m_applied.empty())
            for (QString &ref : o.movedRefs) ref = movedChartRef(ref, names, m_applied, sheet);
        refreshRefs(o);
        o.made = true;
    } else if (o.meta.kind == ObjectKind::Diagram) {
        o.item = diagramItem(s, o);
        if (!o.item) {
            leaveOut(tr("a diagram that could not be shown"));
            return;
        }
        o.made = true;
    } else {
        if (o.textLinked && o.linkShownValid) setShapeLinkText(o.meta.element, o.linkShown);   // (the element holds the text its cell shows now)
        o.linkStale = false;
        o.item = readShownShape(o.meta.element, o.ownContext ? *o.ownContext : *s.context);
        if (!o.item) {
            leaveOut(o.meta.kind == ObjectKind::Group ? tr("a group with nothing in it that is drawn") : tr("a shape or picture that could not be read"));
            return;
        }
        o.made = true;
        linkBarcode(sheet, o, false);
    }
    ++m_objectsMade;
    o.counted = true;
    if (o.deleted) ++m_deadMade;
    ++s.counts.shown;
}

void SheetObjects::linkBarcode(int sheet, Object &o, bool made)
{
    if (!isBarcodeItem(o.item.get())) return;
    const QString cell = static_cast<const GroupItem *>(o.item.get())->barcode.value(QStringLiteral("cell")).toString();
    if (cell.isEmpty()) return;
    if (made) {
        // (as a chart made here: the reference by the names the file has for the sheets, given after the edits made so far)
        o.baseRefs = {unfollowSheetOps(cell)};
        o.refPlacements.push_back(jp::crunch::RefPlacement{int(m_applied.size()), o.baseRefs});
        o.movedRefs = o.baseRefs;
    } else {
        o.baseRefs = {cell};
        o.movedRefs = o.baseRefs;
        const QStringList names = sheetNames();
        if (!m_applied.empty())
            for (QString &ref : o.movedRefs) ref = movedChartRef(ref, names, m_applied, sheet);
    }
    refreshRefs(o);
}

QString SheetObjects::barcodeLinkOf(int sheet, int id)
{
    Object *o = find(sheet, id);
    if (!o || o->deleted) return {};
    ensureBuilt(sheet, *o);
    return isBarcodeItem(o->item.get()) && !o->refs.isEmpty() ? o->refs.front() : QString();
}

qint64 SheetObjects::heldBytesOf(int sheet, int id)
{
    Object *o = find(sheet, id);
    if (!o || !o->madeHere || !o->added || !isBarcodeItem(o->item.get())) return 0;
    // (the element and the parts it was made from, and what the drawing, the package, and the document of the object hold: about 400 KB for a barcode: what 5,000 swaps held in all, over the 128 MB Undo keeps, divided by the swaps Undo kept, past its parts)
    qint64 n = o->pasteXml.size() + kHeldBytesOfAnObject;
    for (const jp::crunch::ClipMedia &m : std::as_const(o->pasteMedia)) n += m.bytes.size();
    return n;
}

void SheetObjects::releaseDead(int sheet, int id)
{
    Object *o = find(sheet, id);
    if (!o || !o->deleted || !o->madeHere || o->released) return;
    o->released = true;
    forgetLinkedText(*o);
    o->item.reset();
    o->ownDoc.reset();
    o->ownPackage.reset();
    o->ownContext.reset();
    o->meta.element = QDomElement();
    o->pasteXml.clear();
    o->pasteMedia.clear();
    o->pasteMedia.squeeze();
}

QString SheetObjects::barcodeCellRef(int sheet, quint32 row, quint32 col) const
{
    if (!m_book || sheet < 0 || sheet >= m_book->info().sheets.size()) return {};
    return quoteSheetName(m_book->info().sheets[sheet].name) + QStringLiteral("!$") + columnName(col) + QStringLiteral("$") + QString::number(qint64(row) + 1);
}

bool SheetObjects::mayBeLinked(Object &o)
{
    if (o.meta.kind != ObjectKind::Picture) return false;
    if (o.built) return !o.refs.isEmpty() && isBarcodeItem(o.item.get());
    if (o.linkState >= 0) return o.linkState == 1;
    o.linkState = 0;
    for (QDomElement nv = o.meta.element.firstChildElement(); !nv.isNull(); nv = nv.nextSiblingElement()) {
        if (nv.localName() != QLatin1String("nvPicPr")) continue;
        for (QDomElement props = nv.firstChildElement(); !props.isNull(); props = props.nextSiblingElement()) {
            if (props.localName() != QLatin1String("cNvPr")) continue;
            for (QDomElement list = props.firstChildElement(); !list.isNull(); list = list.nextSiblingElement())
                for (QDomElement ext = list.firstChildElement(); !ext.isNull(); ext = ext.nextSiblingElement()) {
                    if (ext.attribute(QStringLiteral("uri")) != QLatin1String(kBarcodeExtUri)) continue;
                    for (QDomElement m = ext.firstChildElement(); !m.isNull(); m = m.nextSiblingElement())
                        if (m.localName() == QLatin1String("barcode") && m.attribute(QStringLiteral("settings")).contains(QLatin1String("\"cell\""))) o.linkState = 1;
                }
            break;
        }
        break;
    }
    return o.linkState == 1;
}

bool SheetObjects::linkedBarcodeOf(int sheet, int id, LinkedBarcode *out)
{
    Object *o = find(sheet, id);
    if (!o || o->deleted || o->gone || !mayBeLinked(*o)) return false;
    ensureBuilt(sheet, *o);
    if (o->refs.isEmpty() || !isBarcodeItem(o->item.get())) return false;
    LinkedBarcode l;
    l.sheet = sheet;
    l.id = id;
    l.ref = o->refs.front();
    l.settings = static_cast<const GroupItem *>(o->item.get())->barcode;
    if (o->linkEpoch != m_linkEpoch || !m_cells) {
        // (the cell is found again only after rows, columns, or sheets moved)
        QVector<ChartBlock> blocks;
        o->linkFound = m_cells && chartBlocks(l.ref, sheet, *m_cells, &blocks) && !blocks.isEmpty();
        if (o->linkFound) {
            o->linkSheet = blocks.front().sheet;
            o->linkRow = blocks.front().range.row1;
            o->linkCol = blocks.front().range.col1;
        }
        o->linkEpoch = m_cells ? m_linkEpoch : 0;
    }
    l.found = o->linkFound;
    l.cellSheet = o->linkSheet;
    l.row = o->linkRow;
    l.col = o->linkCol;
    *out = l;
    return true;
}

std::vector<SheetObjects::LinkedBarcode> SheetObjects::linkedBarcodes()
{
    std::vector<LinkedBarcode> out;
    int candidates = 0;   // (a document honors at most kMostBarcodesHonored barcodes: pictures with a marker past those are not made to find out)
    for (size_t i = 0; i < m_sheets.size(); ++i) {
        if (!m_sheets[i].listed) continue;
        for (const std::shared_ptr<Object> &o : m_sheets[i].objects) {
            if (o->deleted || o->gone || !mayBeLinked(*o)) continue;
            if (++candidates > kMostBarcodesHonored) return out;
            LinkedBarcode l;
            if (linkedBarcodeOf(int(i), o->id, &l)) out.push_back(l);
        }
    }
    return out;
}

// A barcode linked to a cell is saved with the cell's text and the reference as they are now: its pictures, the marker that holds the settings and the pictures' hashes, and its alternative
// text (if that is still the one the barcode makes itself). What it is in the window is left as it is: the window changes it when the cell changes.
void SheetObjects::saveBarcode(int sheet, Sheet &s, Object &o, SaveChanges *changes, QSet<QString> *claimed)
{
    if (!m_cells || !m_cellText || !mayBeLinked(o)) return;   // (a picture that holds no link is not made to find out)
    ensureBuilt(sheet, o);
    if (o.refs.isEmpty() || !isBarcodeItem(o.item.get())) return;
    if (o.added && (o.reviveOwn || o.revive.lock())) return;   // (written as it was)
    const QJsonObject was = static_cast<const GroupItem *>(o.item.get())->barcode;
    QJsonObject want = was;
    want.insert(QStringLiteral("cell"), o.refs.front());
    QVector<ChartBlock> blocks;
    if (chartBlocks(o.refs.front(), sheet, *m_cells, &blocks) && !blocks.isEmpty()) {
        const QString text = m_cellText(blocks.front().sheet, blocks.front().range.row1, blocks.front().range.col1).trimmed();
        if (!text.isEmpty()) want.insert(QStringLiteral("data"), text);
    }
    if (want == was && !o.provisional) return;
    jp::crunch::ObjectClip clip;
    if (!jp::crunch::barcodeClip(want, &clip)) {
        // (a value the code can't hold: the barcode keeps what it had, and the reference is still written)
        want.insert(QStringLiteral("data"), was.value(QStringLiteral("data")));
        if ((want == was && !o.provisional) || !jp::crunch::barcodeClip(want, &clip)) return;
    }
    QByteArray png, svg;
    for (const jp::crunch::ClipMedia &m : std::as_const(clip.media)) (m.extension == QLatin1String("png") ? png : svg) = m.bytes;
    const QByteArray ext = barcodeMarkerExtXml(want, barcodeHash(png), barcodeHash(svg));
    QString description = o.meta.description;
    if (description == barcodeDescription(was, barcodeLayout(was))) description = barcodeDescription(want, barcodeLayout(want));
    if (o.added) {
        o.pasteXml = withFirstObjectBarcodeMarker(o.pasteXml, ext);
        for (jp::crunch::ClipMedia &m : o.pasteMedia) {
            if (m.extension == QLatin1String("png")) m.bytes = png;
            else if (m.extension == QLatin1String("svg")) m.bytes = svg;
        }
        o.meta.description = description;
        o.provisional = false;
        return;
    }
    if (s.drawingPart.isEmpty() || o.meta.ordinal < 0) return;
    // (the pictures the file has for it: the part of each picture the element names, written again)
    static const QString relNs = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships");
    QString pngPart, svgPart;
    std::function<void(const QDomElement &, int)> walk = [&](const QDomElement &e, int depth) {
        if (depth > 16) return;
        if (e.localName() == QLatin1String("blip") || e.localName() == QLatin1String("svgBlip")) {
            const Relationship r = m_book->objectPackage().relationship(s.drawingPart, e.attributeNS(relNs, QStringLiteral("embed")));
            if (!r.id.isEmpty() && !r.external) (e.localName() == QLatin1String("blip") ? pngPart : svgPart) = r.target;
        }
        for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) walk(c, depth + 1);
    };
    walk(o.meta.element, 0);
    if (pngPart.isEmpty() || svgPart.isEmpty() || !pngPart.endsWith(QLatin1String(".png"), Qt::CaseInsensitive) || !svgPart.endsWith(QLatin1String(".svg"), Qt::CaseInsensitive)) return;
    if (claimed->contains(pngPart.toLower()) || claimed->contains(svgPart.toLower())) return;   // (shared with another object: left as it is)
    claimed->insert(pngPart.toLower());
    claimed->insert(svgPart.toLower());
    changes->producedParts[pngPart] = [png] { return png; };
    changes->producedParts[svgPart] = [svg] { return svg; };
    changes->objectBarcodeMarkers[s.drawingPart][o.meta.ordinal] = ext;
    o.meta.description = description;
}

// A shape that shows a cell is saved with the reference as it is now and the text its cell showed (what a program that does not follow the link shows).
void SheetObjects::saveTextLink(int sheet, Sheet &s, Object &o, SaveChanges *changes)
{
    Q_UNUSED(sheet);
    o.linkSavingRef.clear();
    if (!o.textLinked || o.refs.isEmpty()) return;
    if (o.added) {
        o.pasteXml = withFirstObjectTextLink(o.pasteXml, o.refs.front(), o.linkShown, o.linkShownValid);
        return;
    }
    if (s.drawingPart.isEmpty() || o.meta.ordinal < 0) return;
    // (a reference the edits have not changed is written as the file had it, with its "=" if it had one)
    const bool eq = o.linkFileAttr.trimmed().startsWith(QLatin1Char('='));
    const QString ref = o.refs == o.baseRefs && !o.linkFileAttr.isEmpty() ? o.linkFileAttr : (eq ? QStringLiteral("=") : QString()) + o.refs.front();
    o.linkSavingRef = ref;
    changes->objectTextLinks[s.drawingPart][o.meta.ordinal] = jp::office::sheet::TextLinkWrite{ref, o.linkShown, o.linkShownValid};
}

DrawingCounts SheetObjects::counts(int sheet)
{
    Sheet &s = sheetState(sheet);
    // (an object the file or the Selection Pane hides is not made here: it is made when it is shown, and spends none of the workbook's budget before)
    for (const std::shared_ptr<Object> &o : s.objects)
        if (!o->meta.hidden) ensureBuilt(sheet, *o);
    s.counts.why.removeDuplicates();
    return s.counts;
}

int SheetObjects::hiddenLive(const Sheet &s) const
{
    if (s.hiddenDropped || s.drawingPart.isEmpty()) return 0;
    QSet<int> deleted;   // (the hidden objects inside a group that a person deleted went with it)
    for (const std::shared_ptr<Object> &o : s.objects)
        if (o->deleted && !o->added && !o->gone && o->meta.ordinal >= 0) deleted.insert(o->meta.ordinal);
    int n = 0;
    for (const Sheet::HiddenAt &h : s.hidden)
        if (!(h.nested && deleted.contains(h.ordinal))) ++n;
    return n;
}

int SheetObjects::hiddenCount()
{
    if (!m_book) return 0;
    int n = 0;
    for (size_t i = 0; i < m_sheets.size() && i < size_t(m_book->info().sheets.size()); ++i) {
        if (m_book->info().sheets[int(i)].deleted) continue;
        Sheet &s = sheetState(int(i));
        n += hiddenLive(s);
        for (const std::shared_ptr<Object> &o : s.objects)
            if (o->meta.hidden && !o->deleted && !o->gone) ++n;
    }
    return n;
}

std::vector<std::pair<int, int>> SheetObjects::hiddenObjects()
{
    std::vector<std::pair<int, int>> out;
    if (!m_book) return out;
    for (size_t i = 0; i < m_sheets.size() && i < size_t(m_book->info().sheets.size()); ++i) {
        if (m_book->info().sheets[int(i)].deleted) continue;
        for (const std::shared_ptr<Object> &o : sheetState(int(i)).objects)
            if (o->meta.hidden && !o->deleted && !o->gone) out.emplace_back(int(i), o->id);
    }
    return out;
}

int SheetObjects::dropHidden(std::vector<int> *sheets)
{
    if (!m_book) return 0;
    int n = 0;   // (only those the list does not hold: the listed ones are taken away as objects)
    for (size_t i = 0; i < m_sheets.size() && i < size_t(m_book->info().sheets.size()); ++i) {
        if (m_book->info().sheets[int(i)].deleted) continue;
        Sheet &s = sheetState(int(i));
        const int live = hiddenLive(s);
        if (live > 0) {
            s.hiddenDropped = true;
            if (sheets) sheets->push_back(int(i));
        }
        n += live;
    }
    return n;
}

void SheetObjects::restoreHidden(const std::vector<int> &sheets)
{
    for (const int i : sheets)
        if (i >= 0 && size_t(i) < m_sheets.size()) m_sheets[size_t(i)].hiddenDropped = false;   // (one the save has already written without them is not here to bring back: its flag is already off)
}

void SheetObjects::dropHiddenAgain(const std::vector<int> &sheets)
{
    for (const int i : sheets)
        if (i >= 0 && size_t(i) < m_sheets.size() && hiddenLive(m_sheets[size_t(i)]) > 0) m_sheets[size_t(i)].hiddenDropped = true;
}

void SheetObjects::setHiddenListedLimit(int limit) { g_hiddenListedLimit = limit > 0 ? limit : kMaxHiddenListed; }

SheetObjects::HiddenUnread SheetObjects::hiddenUnread()
{
    HiddenUnread out;
    if (!m_book) return out;
    for (size_t i = 0; i < m_sheets.size() && i < size_t(m_book->info().sheets.size()); ++i) {
        if (m_book->info().sheets[int(i)].deleted) continue;
        Sheet &s = sheetState(int(i));
        if (!s.drawingPart.isEmpty() && !s.hiddenComplete) ++out.longDrawings;
        if (s.oldStyleShapes < 0) {
            s.oldStyleShapes = 0;
            const Package &package = m_book->objectPackage();
            for (const Relationship &r : package.relationshipsOfType(m_book->info().sheets[int(i)].part, QStringLiteral("/vmlDrawing")))
                if (!r.external && package.hasPart(r.target)) s.oldStyleShapes += legacyDrawingShapes(package.part(r.target));
        }
        out.oldStyleShapes += s.oldStyleShapes;
    }
    return out;
}

std::vector<SheetObjects::ObjectInfo> SheetObjects::describe(int sheet)
{
    std::vector<ObjectInfo> out;
    Sheet &s = sheetState(sheet);
    if (!s.listed && !s.parsing) list(sheet, s);
    if (!s.listed) return out;
    for (const std::shared_ptr<Object> &o : s.objects) {
        if (o->deleted) continue;
        ObjectInfo info;
        info.id = o->id;
        info.kind = o->meta.kind;
        info.name = o->meta.name;
        info.description = o->meta.description;
        info.row = o->anchor.from.row;
        info.col = o->anchor.from.col;
        info.hidden = o->meta.hidden;
        out.push_back(info);
    }
    return out;
}

namespace {

// A turned shape, box, or picture is put in the box its anchor gives by its frame (the anchor of a turned object holds the frame as the file has it, not the box the turn covers), so it is
// drawn at its own proportions and what the turn puts outside the frame is drawn in the margin around it.
bool anchoredByFrame(const jp::Item &it)
{
    return it.rotation != 0 && it.type() != jp::ItemType::Group && it.type() != jp::ItemType::Line;
}

// The box an object's drawing fills: a group's is that of the children that show, so one the file hides (and which may stand far outside) does not change how the others are fitted to the anchor.
QRectF shownBounds(const jp::Item &it, int depth = 0)
{
    if (it.type() != jp::ItemType::Group || depth >= 64) return it.bounds();
    QRectF r;
    for (const jp::ItemPtr &c : static_cast<const jp::GroupItem &>(it).children) {
        if (c->hidden) continue;
        const QRectF b = shownBounds(*c, depth + 1);
        r = r.isNull() ? b : r.united(b);
    }
    return r.isNull() ? it.bounds() : r;
}

// How far a turned frame reaches outside itself, at most, on any side.
double turnOverhang(const jp::Item &it)
{
    if (!anchoredByFrame(it)) return 0;
    const double radians = it.rotation * 3.14159265358979323846 / 180, c = std::abs(std::cos(radians)), s = std::abs(std::sin(radians));
    const double w = it.rect.width(), h = it.rect.height();
    return std::max(0.0, std::max((w * c + h * s - w) / 2, (w * s + h * c - h) / 2)) * 4.0 / 3.0;   // (in the grid's units: points are 4/3 of them)
}

// Whether the anchor's box (the grid's units) is the box the turned frame covers and not the frame: it is as large as that, and not as large as the frame. (Where the two are alike, as in a
// half turn, the frame is the box.)
bool turnedFrameIsCovered(const jp::Item &it, const QSizeF &box)
{
    const double radians = it.rotation * 3.14159265358979323846 / 180, c = std::abs(std::cos(radians)), s = std::abs(std::sin(radians));
    const double w = it.rect.width() * 4.0 / 3.0, h = it.rect.height() * 4.0 / 3.0;
    auto alike = [](double a, double b) { return std::abs(a - b) <= 2 + 0.03 * std::max(a, b); };
    const bool asFrame = alike(box.width(), w) && alike(box.height(), h);
    const bool asCover = alike(box.width(), w * c + h * s) && alike(box.height(), w * s + h * c);
    return asCover && !asFrame;
}

} // namespace

std::function<QImage()> SheetObjects::prepareChart(int sheet, Object &o, const RenderRequest &q)
{
    ensureBuilt(sheet, o);
    if (!o.chart) return {};
    // what the picture needs is taken here (the cells it reads are the window's); the picture is made from that alone
    auto chart = std::make_shared<Chart>(*o.chart);
    setChartRefs(chart.get(), o.refs);
    if (m_cells) {
        applyChartCells(chart.get(), sheet, *m_cells);
        if (m_pivotFielder && !chart->pivotName.isEmpty() && chart->pivotButtons.set) m_pivotFielder(chart.get(), sheet);
        if (o.added || o.chart != o.fileChart) applyChartFormats(chart.get(), sheet, *m_cells);   // (a chart made here has no format of its own: its cells' are what it shows its numbers in)
        if (o.reads.isEmpty()) registerReader(sheet, o);
        o.reads = ChartReadIndex(jp::office::sheet::chartReads(*chart, sheet, *m_cells));
        o.drawnKey = chartDataKey(*chart);
        ++m_chartsDrawn;
    }
    const double side = kChartMaxSide;
    const QSizeF points(std::clamp(q.units.width() * 0.75, 1.0, side), std::clamp(q.units.height() * 0.75, 1.0, side));
    return [chart, points, q] { return drawChart(*chart, points, q); };
}

QImage SheetObjects::renderItem(int sheet, Object &o, const RenderRequest &q)
{
    if (o.linkStale) rebuildLinked(sheet, o);
    if (!o.item) return nothing(q);
    QImage img(q.pixels, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    const QRectF b = anchoredByFrame(*o.item) ? o.item->rect : shownBounds(*o.item);
    double sx = b.width() > 1e-6 ? q.inner.width() / b.width() : 0, sy = b.height() > 1e-6 ? q.inner.height() / b.height() : 0;
    if (sx == 0) sx = sy;
    if (sy == 0) sy = sx;
    if (sx == 0) return img;
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.setRenderHint(QPainter::TextAntialiasing);
    // the object's frame (as the file has it) is put in the box the anchor gives, whatever the two say; a line, with no width or no height, is put in the middle of the picture
    PaintContext ctx;
    ctx.doc = m_doc.get();
    ctx.cache = &m_layoutCache;
    ctx.opt.output = true;
    if (o.item->type() == jp::ItemType::Equation) {
        // an equation keeps its proportions in whatever box the anchor gives, as large as fits and in the middle
        jp::EquationItem eq = static_cast<const jp::EquationItem &>(*o.item);
        eq.rect = q.inner;
        eq.rotation = 0;
        eq.flipH = eq.flipV = false;
        Renderer::paintItem(&p, ctx, eq);
        return img;
    }
    if (anchoredByFrame(*o.item)) {
        // A turned frame is drawn whole, with its own proportions: scaling it before it is turned would shear it. It is as large as the anchor's box when that is the frame, and as the frame
        // is when the box is what the turned frame covers (the way the frame's own size and place are written beside the box, by some programs): in the middle of the box either way.
        const double s = q.units.width() > 1e-6 ? q.inner.width() / q.units.width() * 4.0 / 3.0 : sx;
        QSizeF frame = q.inner.size();
        if (turnedFrameIsCovered(*o.item, q.units)) frame = QSizeF(b.width() * s, b.height() * s);
        jp::ItemPtr turned = o.item->clone();
        turned->rect = QRectF(QPointF(0, 0), QSizeF(frame.width() / s, frame.height() / s));
        if (turned->type() == jp::ItemType::Picture && b.width() > 1e-6 && b.height() > 1e-6) {
            // (where the whole picture sits in its frame, which is in the frame's own units, goes with the frame's size)
            QRectF &whole = static_cast<jp::PictureItem &>(*turned).imgRect;
            const double kx = turned->rect.width() / b.width(), ky = turned->rect.height() / b.height();
            whole = QRectF(whole.x() * kx, whole.y() * ky, whole.width() * kx, whole.height() * ky);
        }
        p.translate(q.inner.center());
        p.scale(s, s);
        p.translate(-turned->rect.center());
        Renderer::paintItem(&p, ctx, *turned);
        return img;
    }
    p.translate(q.inner.center());
    p.scale(sx, sy);
    p.translate(-b.center());
    Renderer::paintItem(&p, ctx, *o.item);
    return img;
}

LayerObject SheetObjects::layerObject(int sheet, const std::shared_ptr<Object> &o)
{
    LayerObject l;
    l.id = o->id;
    l.anchor = o->anchor;
    l.kind = o->meta.kind;
    l.name = o->meta.name;
    l.thin = o->meta.kind == ObjectKind::Connector;
    l.margin = 4;   // (until the object is made and says)
    l.hitInk = o->meta.kind != ObjectKind::Picture && o->meta.kind != ObjectKind::Chart && o->meta.kind != ObjectKind::Diagram;
    const bool chart = o->meta.kind == ObjectKind::Chart;
    if (chart) l.prepare = [this, sheet, o](const RenderRequest &q) { return prepareChart(sheet, *o, q); };
    else l.render = [this, sheet, o](const RenderRequest &q) { return renderItem(sheet, *o, q); };
    // the object is made when a picture of it is first wanted: what is left of it to draw, and its margin, are known then
    l.settle = [this, sheet, o, chart](LayerObject *lo) {
        ensureBuilt(sheet, *o);
        if (!o->made) {
            lo->render = nullptr;
            lo->prepare = nullptr;
            return;
        }
        if (chart) return;
        lo->thin = o->meta.kind == ObjectKind::Connector || hasLine(*o->item, 0);
        lo->effectsReach = effectsReach(*o->item, 0);
        lo->margin = std::max(strokeReach(*o->item, 0), lo->effectsReach) + turnOverhang(*o->item);
        lo->rotation = o->item->rotation;
        if (o->item->type() == jp::ItemType::Equation) {
            // printed and exported as outlines, not as a picture of them (the markup and the color are copied: it may be drawn on another thread)
            const auto &equation = static_cast<const jp::EquationItem &>(*o->item);
            const QByteArray markup = equation.markup;
            const QColor color = equation.fill.isNone() ? QColor(Qt::black) : equation.fill.color.resolve(m_doc->colors);
            if (!o->equationRgb) o->equationRgb = std::make_shared<std::atomic<quint32>>();
            o->equationRgb->store(color.rgb());
            const auto rgb = o->equationRgb;   // (a theme change puts the color it comes to here: see themeChanged)
            lo->margin = 0;
            lo->paintVector = [markup, rgb](QPainter *painter, const QRectF &box) { jp::office::wml::paintEquation(painter, markup, box, QColor::fromRgb(rgb->load())); };
        }
    };
    return l;
}

bool SheetObjects::parseApart(int sheet, Sheet &s)
{
    if (s.listed) return false;
    if (s.parsing) return true;
    const QString part = drawingPartOf(m_book->objectPackage(), m_book->info().sheets[sheet].part);
    if (part.isEmpty() || m_book->objectPackage().partSize(part) <= kParseApartBytes) return false;
    s.parsing = true;
    const QByteArray bytes = m_book->objectPackage().part(part);   // (inflated here, where the package is used; the parsing, which is most of the time, needs no package)
    const QPointer<SheetObjects> self(this);
    const quint64 generation = m_generation;
    QThreadPool::globalInstance()->start([self, sheet, generation, bytes] {
        QString why;
        const std::shared_ptr<QDomDocument> doc = parseDrawing(bytes, &why);
        QMetaObject::invokeMethod(QCoreApplication::instance(), [self, sheet, generation, doc, why] {
            if (self) self->parsed(sheet, generation, doc, why);
        }, Qt::QueuedConnection);
    });
    return true;
}

void SheetObjects::parsed(int sheet, quint64 generation, const std::shared_ptr<QDomDocument> &doc, const QString &why)
{
    Q_UNUSED(why);   // (a drawing that could not be parsed is read again by list, which says why)
    if (generation != m_generation || sheet < 0 || size_t(sheet) >= m_sheets.size()) return;
    Sheet &s = m_sheets[size_t(sheet)];
    if (!s.parsing) return;
    s.parsing = false;
    if (!s.listed) {
        s.parsedDoc = doc;
        if (doc) ++m_parsedApart;
        list(sheet, s);
    }
    if (s.showPending && m_shown == sheet) showNow(sheet);
    s.showPending = false;
}

void SheetObjects::show(int sheet)
{
    if (m_book && sheet >= 0 && size_t(sheet) < m_sheets.size()) {
        Sheet &s = m_sheets[size_t(sheet)];
        if (parseApart(sheet, s)) {
            // (nothing of the sheet before is left over its rows: the objects come when the drawing is read)
            s.showPending = true;
            m_layer.setObjects({});
            m_layer.setFillsView(false);
            m_shown = sheet;
            return;
        }
    }
    showNow(sheet);
}

// The slicers the file draws before the object whose place in the drawing is `ordinal` (one added here has none) go into the list now, so that what the file draws later is above them (none: all that are left).
void SheetObjects::takeSlicersBefore(int sheet, int ordinal, std::vector<jp::grid::LayerObject> &slicers, size_t *next, std::vector<jp::grid::LayerObject> *into)
{
    while (*next < slicers.size() && (ordinal < 0 || m_slicers.ordinalOf(sheet, slicers[*next].id) < ordinal)) into->push_back(std::move(slicers[(*next)++]));
}

std::vector<jp::grid::LayerObject> SheetObjects::printObjects(int sheet)
{
    std::vector<jp::grid::LayerObject> out;
    if (!m_book || sheet < 0 || size_t(sheet) >= m_sheets.size()) return out;
    Sheet &s = sheetState(sheet);
    std::vector<jp::grid::LayerObject> slicers = m_slicers.layerObjects(sheet, true);
    size_t nextSlicer = 0;
    for (const std::shared_ptr<Object> &o : s.objects) {
        if (o->deleted || o->meta.hidden || !o->meta.prints) continue;
        takeSlicersBefore(sheet, o->meta.ordinal, slicers, &nextSlicer, &out);
        out.push_back(layerObject(sheet, o));
    }
    for (jp::grid::LayerObject &c : m_controls.layerObjects(sheet, true)) out.push_back(std::move(c));
    for (jp::grid::LayerObject &c : m_embeds.layerObjects(sheet)) out.push_back(std::move(c));
    takeSlicersBefore(sheet, -1, slicers, &nextSlicer, &out);
    return out;
}

int SheetObjects::tooComplexPrintPictures(int sheet)
{
    int count = 0;
    if (!m_book || sheet < 0 || size_t(sheet) >= m_sheets.size()) return count;
    Sheet &s = sheetState(sheet);
    for (const std::shared_ptr<Object> &o : s.objects) {
        if (o->deleted || o->meta.hidden || !o->meta.prints) continue;
        ensureBuilt(sheet, *o);
        if (!o->made || !o->item) continue;
        const jp::ItemList one{o->item};
        jp::walkItems(one, [&](const jp::ItemPtr &item) {
            if (item->type() != jp::ItemType::Picture) return;
            const auto *pic = static_cast<const jp::PictureItem *>(item.get());
            if (!pic->imageId.isEmpty() && m_doc->pictureTooComplexToDraw(pic->imageId)) ++count;
        });
    }
    return count;
}

void SheetObjects::showNow(int sheet)
{
    Sheet &s = sheetState(sheet);
    std::vector<LayerObject> objects;
    objects.reserve(s.objects.size());
    std::vector<jp::grid::LayerObject> slicers = m_slicers.layerObjects(sheet);
    size_t nextSlicer = 0;
    for (const std::shared_ptr<Object> &o : s.objects) {
        takeSlicersBefore(sheet, o->meta.ordinal, slicers, &nextSlicer, &objects);
        objects.push_back(layerObject(sheet, o));
    }
    for (jp::grid::LayerObject &c : m_controls.layerObjects(sheet)) objects.push_back(std::move(c));
    for (jp::grid::LayerObject &c : m_embeds.layerObjects(sheet)) objects.push_back(std::move(c));
    takeSlicersBefore(sheet, -1, slicers, &nextSlicer, &objects);
    m_shown = sheet;
    m_layer.setObjects(std::move(objects));
    for (const std::shared_ptr<Object> &o : s.objects)
        if (o->deleted || o->meta.hidden) m_layer.setDeleted(o->id, true);
    m_layer.setFillsView(s.chartSheet);
    // (a workbook that is whole has the sheet's rows and columns as the file gives them: the objects that keep their size are measured now)
    if (m_cells) geometryKnown(sheet);
}

void SheetObjects::geometryKnown(int sheet)
{
    if (sheet != m_shown || !m_applied.empty()) return;
    // (a drawing that is being parsed has no objects yet: they are measured when it is listed and shown)
    if (!m_book || sheet < 0 || size_t(sheet) >= m_sheets.size() || !m_sheets[size_t(sheet)].listed) return;
    Sheet &s = sheetState(sheet);
    for (const std::shared_ptr<Object> &o : s.objects) {
        if (o->frozen || o->anchor.kind != AnchorKind::TwoCell || o->meta.anchor.editAs == AnchorKind::TwoCell) continue;
        bool ok = false;
        const jp::grid::ObjectBox b = m_layer.boxNow(o->id, &ok);
        if (!ok) continue;
        DrawingAnchor f = o->anchor;
        const qint64 emu = kEmuPerPixel;
        if (o->meta.anchor.editAs == AnchorKind::OneCell) {
            f.kind = AnchorKind::OneCell;
            f.cx = qint64(std::llround(b.w * double(emu)));
            f.cy = qint64(std::llround(b.h * double(emu)));
        } else {
            f.kind = AnchorKind::Absolute;
            f.x = qint64(std::llround(b.x * double(emu)));
            f.y = qint64(std::llround(b.y * double(emu)));
            f.cx = qint64(std::llround(b.w * double(emu)));
            f.cy = qint64(std::llround(b.h * double(emu)));
        }
        o->base = o->anchor = f;
        o->frozen = true;
        m_layer.setAnchor(o->id, f);
    }
}

bool SheetObjects::canDelete(int sheet, int id, QString *why)
{
    Sheet &s = sheetState(sheet);
    int ordinal = -1;
    for (const std::shared_ptr<Object> &o : s.objects)
        if (o->id == id) ordinal = o->meta.ordinal;
    if (ordinal < 0) return true;
    int same = 0;
    for (const DrawingObject &d : std::as_const(s.drawing.objects))
        if (d.ordinal == ordinal) ++same;
    if (same <= 1) return true;
    if (why) *why = tr("The file stores this object together with %n other(s), so they can't be deleted one at a time.", nullptr, same - 1);
    return false;
}

bool SheetObjects::isDeleted(int sheet, int id)
{
    if (isSlicerId(id)) return m_slicers.isDeleted(sheet, id);
    if (isEmbedId(id)) return m_embeds.isDeleted(sheet, id);
    for (const std::shared_ptr<Object> &o : sheetState(sheet).objects)
        if (o->id == id) return o->deleted;
    return false;
}

void SheetObjects::cellsChanged(const std::vector<jp::grid::ValueStore::Item> &cells)
{
    if (!cells.empty()) m_controls.refreshCells(cells);   // (a control follows its cell; only those the cells touch look again)
    if (cells.empty() || !m_cells) return;
    if (m_anyLinked && m_linkText) {
        // the shapes that show these cells (found by the cell, not by looking at every shape)
        if (!m_linkIndexClean) buildLinkIndex();
        auto keyOf = [](int sheet, quint32 row, quint32 col) { return (quint64(quint32(sheet)) << 40) | (quint64(row) << 16) | quint64(col); };
        for (const jp::grid::ValueStore::Item &c : cells) {
            const auto found = m_linkIndex.constFind(keyOf(c.sheet, c.row, c.col));
            if (found == m_linkIndex.cend()) continue;
            // (the cell's text is asked once, not for each of its shapes: they take the string, and no item or element is made here)
            QString text;
            if (!m_linkText(c.sheet, c.row, c.col, &text)) continue;
            text = jp::office::sheet::normalizedShapeLinkText(text);
            const QVector<LinkEntry> entries = found.value();
            for (const LinkEntry &e : entries) {
                ++m_linkVisits;
                const std::shared_ptr<Object> o = e.object.lock();
                if (!o || o->deleted || o->gone || !o->textLinked) continue;
                if (applyLinkedText(e.sheet, *o, &text)) ++m_linkUpdates;
            }
        }
    }
    // the charts that read these cells (those that have a record of them: not every object of every sheet is looked at)
    for (size_t i = 0; i < m_sheets.size(); ++i) {
        Sheet &s = m_sheets[i];
        for (size_t k = 0; k < s.readers.size();) {
            const std::shared_ptr<Object> o = s.readers[k].lock();
            if (!o || !o->chart || o->reads.isEmpty()) {
                s.readers.erase(s.readers.begin() + qsizetype(k));
                continue;
            }
            ++k;
            ++m_readerVisits;
            bool hit = false;
            for (const jp::grid::ValueStore::Item &c : cells)
                if (o->reads.reads(c.sheet, c.row, c.col)) {
                    hit = true;
                    break;
                }
            if (!hit) continue;
            if (int(i) == m_shown) m_layer.invalidate(o->id);
            else o->reads = ChartReadIndex();   // (drawn from the cells again when its sheet is shown)
        }
    }
}

namespace {

// The typefaces of the letters (a:latin, a:ea, a:cs) of one document's elements given the values of the other's, which has the same shape (a part with only its fonts renamed).
void copyTypefaces(const QDomElement &from, QDomElement to)
{
    const QString tag = to.localName();
    if ((tag == QLatin1String("latin") || tag == QLatin1String("ea") || tag == QLatin1String("cs")) && to.hasAttribute(QStringLiteral("typeface")) && from.localName() == tag)
        to.setAttribute(QStringLiteral("typeface"), from.attribute(QStringLiteral("typeface")));
    QDomElement a = from.firstChildElement(), b = to.firstChildElement();
    for (; !a.isNull() && !b.isNull(); a = a.nextSiblingElement(), b = b.nextSiblingElement()) copyTypefaces(a, b);
}

} // namespace

void SheetObjects::partsChanged(const QStringList &parts)
{
    if (!m_book || parts.isEmpty()) return;
    QSet<QString> changed;
    for (const QString &p : parts) changed.insert(p.toLower());
    for (size_t si = 0; si < m_sheets.size(); ++si) {
        Sheet &s = m_sheets[si];
        const bool shown = int(si) == m_shown;
        if (s.listed && s.drawing.document && !s.drawingPart.isEmpty() && changed.contains(s.drawingPart.toLower())) {
            QString why;
            if (const std::shared_ptr<QDomDocument> fresh = parseDrawing(m_book->objectPackage().part(s.drawingPart), &why)) {
                copyTypefaces(fresh->documentElement(), s.drawing.document->documentElement());
                // (a shape that was made is made again from its element, unless a person made or changed it)
                for (const std::shared_ptr<Object> &o : s.objects) {
                    if (!o->built || !o->item || o->ownDoc || o->madeHere || o->deleted || o->meta.kind == ObjectKind::Chart || o->meta.kind == ObjectKind::Diagram) continue;
                    if (o->textLinked && o->linkShownValid) setShapeLinkText(o->meta.element, o->linkShown);   // (it shows what its cell shows, not the words the part has)
                    if (const jp::ItemPtr again = readShownShape(o->meta.element, o->ownContext ? *o->ownContext : *s.context)) {
                        o->item = again;
                        o->linkStale = false;
                        if (shown) m_layer.invalidate(o->id);
                    }
                }
            }
        }
        // the charts of the parts that changed, as the file gave them
        QHash<QString, std::shared_ptr<const Chart>> again;
        for (const std::shared_ptr<Object> &o : s.objects) {
            if (o->meta.kind != ObjectKind::Chart || !o->built || !o->chart || o->chart != o->fileChart || o->deleted || !changed.contains(o->meta.chartPart.toLower())) continue;
            std::shared_ptr<const Chart> chart = again.value(o->meta.chartPart);
            if (!chart) {
                auto parsed = std::make_shared<Chart>();
                QString error;
                if (!readChart(m_book->objectPackage().part(o->meta.chartPart), m_theme, ColorMap(), parsed.get(), &error)) continue;
                chart = parsed;
                again.insert(o->meta.chartPart, chart);
                s.parsed.insert(o->meta.chartPart, chart);
            }
            o->chart = o->fileChart = chart;
            o->drawnKey = 0;
            if (shown) m_layer.invalidate(o->id);
        }
    }
    m_layer.layoutChanged();
}

QColor SheetObjects::shapeFillOf(int sheet, int id)
{
    Object *o = find(sheet, id);
    if (!o || o->deleted) return {};
    ensureBuilt(sheet, *o);
    if (!o->item || o->item->fill.type != jp::Fill::Solid || o->item->fill.color.kind() != jp::ColorRef::Rgb) return {};
    return o->item->fill.color.rgbValue();
}

jp::Effects SheetObjects::shapeEffectsOf(int sheet, int id)
{
    Object *o = find(sheet, id);
    if (!o || o->deleted) return {};
    ensureBuilt(sheet, *o);
    return o->item ? o->item->fx : jp::Effects();
}

QColor SheetObjects::equationColorOf(int sheet, int id)
{
    Object *o = find(sheet, id);
    if (!o || o->deleted) return {};
    ensureBuilt(sheet, *o);
    if (!o->item || o->item->type() != jp::ItemType::Equation) return {};
    const auto &equation = static_cast<const jp::EquationItem &>(*o->item);
    return equation.fill.isNone() ? QColor(Qt::black) : equation.fill.color.resolve(m_doc->colors);
}

QColor SheetObjects::chartColorOf(int sheet, int id)
{
    Object *o = find(sheet, id);
    if (!o || o->deleted) return {};
    ensureBuilt(sheet, *o);
    if (!o->chart || o->chart->plots.isEmpty() || o->chart->plots.first().series.isEmpty()) return {};
    return o->chart->plots.first().series.first().color;
}

QString SheetObjects::textFontOf(int sheet, int id)
{
    Object *o = find(sheet, id);
    if (!o) return {};
    ensureBuilt(sheet, *o);
    QString family;
    if (o->item) {
        jp::ItemList one{o->item};
        jp::walkItems(one, [&](const jp::ItemPtr &it) {
            if (!family.isEmpty()) return;
            QString story;
            if (it->type() == jp::ItemType::Text) story = static_cast<const jp::TextItem *>(it.get())->storyId;
            else if (it->type() == jp::ItemType::Shape) story = static_cast<const jp::ShapeItem *>(it.get())->storyId;
            if (story.isEmpty() || !m_doc->storyDoc(story)) return;
            const QStringList families = jp::fontFamiliesOf(m_doc->storyDoc(story)->begin().begin().fragment().charFormat());
            if (!families.isEmpty()) family = families.first();
        });
    }
    return family;
}

bool SheetObjects::hasObjects() const
{
    if (!m_drawingOwner.isEmpty()) return true;
    for (const Sheet &s : m_sheets)
        if (!s.objects.empty()) return true;
    return false;
}

void SheetObjects::cellsMoved()
{
    ++m_linkEpoch;
    m_linkIndexClean = false;
    m_controls.cellsMoved();
    m_embeds.cellsMoved();
    m_slicers.cellsMoved();
    if (!m_edits) return;
    const std::vector<StructEdit> &edits = m_edits();
    if (m_cells) m_cells->sizesChanged();   // (a hidden row moves with the rows inserted or deleted above it)
    const bool oneMore = edits.size() == m_applied.size() + 1 && (m_applied.empty() || sameEdit(edits[edits.size() - 2], m_applied.back()));
    if (oneMore) {
        // the edit that is new is worked in
        for (size_t i = 0; i < m_sheets.size(); ++i)
            for (const std::shared_ptr<Object> &o : m_sheets[i].objects) applyEdit(int(i), *o, edits.back());
        m_applied.push_back(edits.back());
    } else {
        // an Undo (or anything else that is not one more): they are worked out again from what the objects were
        m_applied = edits;
        for (size_t i = 0; i < m_sheets.size(); ++i)
            for (const std::shared_ptr<Object> &o : m_sheets[i].objects) replay(int(i), *o);
    }
    if (m_shown >= 0 && size_t(m_shown) < m_sheets.size()) {
        // the objects are where the edits put them, as they were made (a picture is drawn again only if its size is not the one it has); a chart is drawn again if what it reads is not what it
        // was drawn from (a chart whose cells only moved with it is the same picture)
        qint64 budget = kMaxMovedChartCells;
        for (const std::shared_ptr<Object> &o : m_sheets[size_t(m_shown)].objects) {
            m_layer.setAnchor(o->id, o->anchor);
            if (o->chart && chartDataChanged(m_shown, *o, &budget)) m_layer.invalidate(o->id);
        }
    }
    refreshAllLinked();
    m_layer.layoutChanged();
}

bool SheetObjects::chartDataChanged(int sheet, Object &o, qint64 *budget)
{
    if (!m_cells || o.drawnKey == 0) return false;   // (never drawn from the cells: it is drawn from them when it is first wanted)
    if (*budget <= 0) return true;
    Chart c = *o.chart;
    setChartRefs(&c, o.refs);
    applyChartCells(&c, sheet, *m_cells);
    if (m_pivotFielder && !c.pivotName.isEmpty() && c.pivotButtons.set) m_pivotFielder(&c, sheet);
    qint64 points = 1;
    for (const ChartPlot &plot : std::as_const(c.plots))
        for (const ChartSeries &s : plot.series) {
            points += s.values.size() + s.categories.size();
            for (const jp::office::ChartErrorBars &b : s.errorBars) points += b.plus.size() + b.minus.size();
        }
    *budget -= points;
    return chartDataKey(c) != o.drawnKey;
}

void SheetObjects::sizesChanged(int sheet)
{
    Q_UNUSED(sheet);
    if (m_cells) m_cells->sizesChanged();
    // (a chart that leaves out what is hidden is drawn again if what is hidden changed what it reads; the others come out the same)
    if (m_shown >= 0 && size_t(m_shown) < m_sheets.size()) {
        qint64 budget = kMaxMovedChartCells;
        for (const std::shared_ptr<Object> &o : m_sheets[size_t(m_shown)].objects)
            if (o->chart && o->chart->plotVisibleOnly && chartDataChanged(m_shown, *o, &budget)) m_layer.invalidate(o->id);
    }
    m_layer.layoutChanged();
}

namespace {

// Whether a cell that changed is in the block (the cells are sorted by row, then column).
template <class Cells>
bool changedIn(const Cells &cells, const jp::office::sheet::CellRange &r)
{
    auto it = std::lower_bound(cells.begin(), cells.end(), r.row1, [](const auto &c, quint32 row) { return c.row < row; });
    for (; it != cells.end() && it->row <= r.row2; ++it)
        if (it->col >= r.col1 && it->col <= r.col2) return true;
    return false;
}

jp::office::sheet::AddedPart addedFromRevive(const jp::crunch::RevivePart &p);

bool nearly(const AnchorPoint &a, const AnchorPoint &b)
{
    return a.col == b.col && a.row == b.row && std::llabs(a.colOff - b.colOff) <= kEmuPerPixel / 2 && std::llabs(a.rowOff - b.rowOff) <= kEmuPerPixel / 2;
}

} // namespace

const QStringList &SheetObjects::partRefs(const QString &part)
{
    auto it = m_partRefs.find(part);
    if (it == m_partRefs.end()) it = m_partRefs.insert(part, chartPartRefs(m_book->objectPackage().part(part)));
    return it.value();
}

DrawingAnchor SheetObjects::twoCellFor(const Object &o, const jp::grid::Axis &rows, const jp::grid::Axis &cols) const
{
    const jp::grid::ObjectBox b = jp::grid::anchorBox(o.anchor, rows, cols);
    DrawingAnchor a = o.meta.anchor;
    a.kind = AnchorKind::TwoCell;
    a.x = a.y = a.cx = a.cy = 0;
    a.from = o.anchor.kind == AnchorKind::OneCell ? o.anchor.from : jp::grid::anchorPointAt(rows, cols, b.x, b.y);
    a.to = jp::grid::anchorPointAt(rows, cols, b.x + b.w, b.y + b.h);
    return a;
}

void SheetObjects::addToSave(SaveChanges *changes)
{
    if (!m_book) return;
    m_controls.addToSave(changes);
    m_embeds.addToSave(changes);
    m_fallbackBytes = 0;
    bool fallbackNoted = false;
    const QStringList names = sheetNames();
    const std::vector<StructEdit> none;
    const std::vector<StructEdit> &edits = m_edits ? m_edits() : none;
    QSet<QString> deletedParts, aliveParts, editedParts, taken, claimedMedia;
    auto sheetGone = [&](int sheet) { return sheet >= 0 && sheet < m_book->info().sheets.size() && m_book->info().sheets[sheet].deleted; };
    bool namesRead = false;
    auto takenNames = [&]() -> QSet<QString> & {
        if (!namesRead) {
            namesRead = true;
            for (const QString &n : m_book->objectPackage().partNames()) taken.insert(n.toLower());
        }
        return taken;
    };
    for (size_t i = 0; i < m_sheets.size(); ++i) {
        Sheet &s = m_sheets[i];
        if (!s.listed || sheetGone(int(i))) continue;
        std::shared_ptr<jp::grid::GridGeometry> geometry;
        auto geometryOf = [&]() -> jp::grid::GridGeometry & {
            if (!geometry) geometry = jp::grid::GridSheet::makeGeometry(m_source->sheet(int(i)), m_book->styles());
            return *geometry;
        };
        AddedDrawing add;
        s.savedDrawing.clear();   // (chosen again for each save: a name kept from a save that failed could be one another sheet's save now takes)
        // where each object will be among the children of the drawing's root: the file's, less those taken away, then those added; and the order they are drawn in
        std::vector<int> removedOrdinals;
        for (const std::shared_ptr<Object> &o : s.objects)
            if (o->deleted && !o->added && !o->gone && o->meta.ordinal >= 0) removedOrdinals.push_back(o->meta.ordinal);
        for (const int ordinal : m_slicers.removedOrdinals(int(i))) removedOrdinals.push_back(ordinal);
        const std::vector<int> deletedOrdinals = removedOrdinals;   // (the objects a person deleted)
        std::vector<const DrawingObject *> hiddenOnes;   // (the objects the file hides that go with a chart part only they used)
        s.hiddenAfterSave.clear();
        s.hiddenAfterSaveSet = true;
        s.hiddenWholeGone = 0;
        if (s.hiddenDropped) {
            for (const Sheet::HiddenAt &h : s.hidden) {
                if (h.nested) {
                    changes->removedNestedHidden.insert(s.drawingPart);
                    continue;
                }
                if (std::find(deletedOrdinals.begin(), deletedOrdinals.end(), h.ordinal) != deletedOrdinals.end()) continue;
                removedOrdinals.push_back(h.ordinal);
                ++s.hiddenWholeGone;
                for (const DrawingObject &d : std::as_const(s.drawing.objects))
                    if (d.hidden && d.ordinal == h.ordinal && !d.chartPart.isEmpty()) hiddenOnes.push_back(&d);
            }
        }
        std::sort(removedOrdinals.begin(), removedOrdinals.end());
        removedOrdinals.erase(std::unique(removedOrdinals.begin(), removedOrdinals.end()), removedOrdinals.end());
        m_slicers.addToSave(int(i), s.drawingPart, changes, removedOrdinals, [&](const DrawingAnchor &a) {
            // (a place and a size, as the layer gives one that keeps its size, is the two places it covers on the rows and columns now)
            if (a.kind == AnchorKind::TwoCell || !m_source) return a;
            const jp::grid::GridGeometry &g = geometryOf();
            const jp::grid::ObjectBox b = jp::grid::anchorBox(a, g.layout.rows, g.layout.cols);
            DrawingAnchor t = a;
            t.kind = AnchorKind::TwoCell;
            t.x = t.y = t.cx = t.cy = 0;
            if (a.kind != AnchorKind::OneCell) t.from = jp::grid::anchorPointAt(g.layout.rows, g.layout.cols, b.x, b.y);
            t.to = jp::grid::anchorPointAt(g.layout.rows, g.layout.cols, b.x + b.w, b.y + b.h);
            return t;
        });
        if (!s.hiddenDropped)
            for (const Sheet::HiddenAt &h : s.hidden) {
                if (h.nested && std::find(deletedOrdinals.begin(), deletedOrdinals.end(), h.ordinal) != deletedOrdinals.end()) continue;
                s.hiddenAfterSave.push_back({h.ordinal - int(std::lower_bound(removedOrdinals.begin(), removedOrdinals.end(), h.ordinal) - removedOrdinals.begin()), h.nested});
            }
        const int survivors = std::max(0, s.drawing.rootChildren - int(removedOrdinals.size()));
        std::vector<std::pair<std::shared_ptr<Object>, int>> placed;   // (object, its place among the children after what is above), in the order they are drawn
        int addedSoFar = 0;
        bool shares = false;
        {
            std::set<int> used;
            for (const std::shared_ptr<Object> &o : s.objects) {
                if (o->deleted || o->gone) continue;
                if (o->added && !(m_source && m_cells && (o->chart || o->item))) {
                    o->savedPart.clear();   // (it cannot be written now: it stays as it is, not in the file, and is not said to be)
                    continue;
                }
                int at = 0;
                if (o->added) {
                    at = survivors + addedSoFar++;
                } else {
                    at = o->meta.ordinal - int(std::lower_bound(removedOrdinals.begin(), removedOrdinals.end(), o->meta.ordinal) - removedOrdinals.begin());
                    if (!used.insert(at).second) shares = true;
                }
                placed.emplace_back(o, at);
            }
        }
        std::vector<int> perm(size_t(survivors + addedSoFar));
        for (size_t k = 0; k < perm.size(); ++k) perm[k] = int(k);
        bool reordered = false;
        if (!shares && !s.drawingPart.isEmpty() && placed.size() > 1) {
            std::vector<int> slots;
            for (const auto &p : placed) slots.push_back(p.second);
            std::vector<int> desired = slots;
            std::sort(slots.begin(), slots.end());
            for (size_t k = 0; k < slots.size(); ++k) {
                perm[size_t(slots[k])] = desired[k];
                if (desired[k] != slots[k]) reordered = true;
            }
        }
        std::vector<int> inverse(perm.size());
        for (size_t k = 0; k < perm.size(); ++k) inverse[size_t(perm[k])] = int(k);
        for (const auto &p : placed) p.first->savedOrdinal = size_t(p.second) < inverse.size() ? inverse[size_t(p.second)] : p.second;
        if (reordered) changes->drawingOrder[s.drawingPart] = perm;
        for (const DrawingObject *d : hiddenOnes) deletedParts.insert(d->chartPart.toLower());
        if (s.hiddenDropped)
            for (const Sheet::HiddenAt &h : s.hidden)
                if (!h.nested) changes->removedObjects[s.drawingPart].push_back(h.ordinal);
        for (const std::shared_ptr<Object> &o : s.objects) {
            if (o->deleted) {
                if (!o->added && !o->gone && !s.drawingPart.isEmpty()) {
                    changes->removedObjects[s.drawingPart].push_back(o->meta.ordinal);
                    if (!o->meta.chartPart.isEmpty()) deletedParts.insert(o->meta.chartPart.toLower());
                }
                continue;
            }
            if (o->gone) continue;
            saveBarcode(int(i), s, *o, changes, &claimedMedia);
            saveTextLink(int(i), s, *o, changes);
            if (o->added) {
                // a chart a person made: its part, and its anchor at the end of the drawing
                if (!m_source || !m_cells || (!o->chart && !o->item)) continue;
                // an object of the file that was taken away and brought back (or moved to another sheet): written as it was, with every part it reached
                if (const auto rec = o->reviveOwn ? o->reviveOwn : o->revive.lock()) {
                    const bool isChart = o->meta.kind == ObjectKind::Chart;
                    // a chart as the file had it (the same model, reading the same cells) comes back byte for byte; one changed since (or one that reads other cells) is written from its model, and keeps
                    // of what it reached only its style and its colors
                    const bool raw = !isChart || (o->chart && o->chart == rec->chart && o->refs == rec->refs);
                    const bool onChartSheet = isChartSheet(int(i)) && o->anchor.kind == AnchorKind::Absolute && isChart;   // (a chart sheet's chart has a place and a size, no cells)
                    DrawingAnchor want = o->anchor;
                    if (want.kind != AnchorKind::TwoCell && !onChartSheet) want = twoCellFor(*o, geometryOf().layout.rows, geometryOf().layout.cols);
                    else if (!onChartSheet) want.editAs = o->anchor.editAs;
                    o->savedAnchor = want;
                    if (o->meta.id <= 0) o->meta.id = s.nextShapeId++;
                    QByteArray xml = rec->anchorXml;
                    if (onChartSheet) {
                        // (the chart's frame as the file had it, in an anchor of a place and a size)
                        const qsizetype from = xml.indexOf("<xdr:graphicFrame"), to = xml.lastIndexOf("</xdr:graphicFrame>");
                        if (from >= 0 && to > from) {
                            const QByteArray frame = xml.mid(from, to + 19 - from);
                            const QByteArray shell = chartAnchorXml(want, 1, QString(), QStringLiteral("x"));
                            const qsizetype pos = shell.indexOf("<xdr:graphicFrame"), end = shell.lastIndexOf("</xdr:graphicFrame>");
                            xml = shell.left(pos) + frame + shell.mid(end + 19);
                        }
                    } else if (rec->anchor.kind != AnchorKind::TwoCell || !nearly(want.from, rec->anchor.from) || !nearly(want.to, rec->anchor.to) || want.editAs != rec->anchor.editAs) {
                        const QByteArray wrapped = "<xdr:wsDr xmlns:xdr=\"http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing\">" + xml + "</xdr:wsDr>";
                        QByteArray patched;
                        bool changed = false;
                        if (setDrawingAnchors(wrapped, {{0, want}}, &patched, &changed) && changed) {
                            const QByteArray child = drawingChildXml(patched, 0);
                            if (!child.isEmpty()) xml = child;
                        }
                    }
                    xml = withFirstObjectMarks(withFirstObjectPrints(withFirstObjectId(withFirstObjectName(xml, o->meta.name), o->meta.id), o->meta.prints), marksOf(o->meta));
                    if (o->textLinked && !o->refs.isEmpty()) xml = withFirstObjectTextLink(xml, o->refs.front(), o->linkShown, o->linkShownValid);
                    if (!o->meta.description.isEmpty() || o->meta.description != o->fileDescription) xml = withFirstObjectDescription(xml, o->meta.description);
                    AddedObject obj;
                    obj.xml = xml;
                    o->savedPivotName.clear();
                    for (const auto &[token, part] : rec->parts) {
                        AddedPart p = addedFromRevive(part);
                        p.token = token;
                        if (p.relType.endsWith(QLatin1String("/chart"))) {
                            p.part = freePartName(QStringLiteral("/xl/charts/chart"), QStringLiteral(".xml"), takenNames());
                            takenNames().insert(p.part.toLower());
                            o->savedPart = p.part;
                            if (!raw && o->chart) {
                                auto c = std::make_shared<Chart>(*o->chart);
                                setChartRefs(c.get(), o->refs);
                                applyChartCells(c.get(), int(i), *m_cells);
                                applyChartFormats(c.get(), int(i), *m_cells);
                                if (c->pivotTable >= 0 && m_pivotNamer) c->pivotName = o->savedPivotName = m_pivotNamer(*c);
                                p.bytes.clear();
                                p.produce = [c] { return writeChartPart(*c); };
                                p.contentType = QStringLiteral("application/vnd.openxmlformats-officedocument.drawingml.chart+xml");
                                std::vector<AddedPart> keep;
                                for (AddedPart &child : p.children)
                                    if (child.relType.endsWith(QLatin1String("/chartStyle")) || child.relType.endsWith(QLatin1String("/chartColorStyle"))) keep.push_back(std::move(child));
                                p.children = std::move(keep);
                            }
                        } else if (p.relType.endsWith(QLatin1String("/image")) && !p.external) {
                            const int dot = int(part.name.lastIndexOf(QLatin1Char('.')));
                            p.part = freePartName(QStringLiteral("/xl/media/image"), dot >= 0 ? part.name.mid(dot) : QStringLiteral(".png"), takenNames());
                            takenNames().insert(p.part.toLower());
                        }
                        obj.parts.push_back(std::move(p));
                    }
                    if (!isChart) o->savedPart = QStringLiteral("-");
                    o->savedName = o->meta.name;
                    o->savedDescription = o->meta.description;
                    o->savedPrints = o->meta.prints;
                o->savedMarks = marksOf(o->meta);
                    add.objects.push_back(std::move(obj));
                    continue;
                }
                if (!o->chart) {
                    // a picture or shape from a copy: its element, and its pictures as parts of their own
                    DrawingAnchor want = o->anchor;
                    if (want.kind != AnchorKind::TwoCell) want = twoCellFor(*o, geometryOf().layout.rows, geometryOf().layout.cols);
                    else want.editAs = o->anchor.editAs;
                    o->savedAnchor = want;
                    AddedObject obj;
                    const QByteArray element = withFirstObjectDescription(withFirstObjectName(o->pasteXml, o->meta.name), o->meta.description);
                    obj.xml = objectAnchorXml(want, o->pasteNamespaces, element);
                    if (!o->meta.prints) obj.xml = withFirstObjectPrints(obj.xml, false);
                    obj.xml = withFirstObjectMarks(obj.xml, marksOf(o->meta));
                    if (o->item && o->item->type() == jp::ItemType::Equation) {
                        // An equation is kept as math in a text box, with a picture of it beside it for the programs that don't read math: the pair of alternatives such programs write.
                        const QString token = QStringLiteral("rIdEq%1Z").arg(add.objects.size());
                        const jp::grid::ObjectBox box = m_layer.boxNow(o->id);
                        const double w = box.w > 1 ? box.w : o->item->rect.width() * 96 / 72, h = box.h > 1 ? box.h : o->item->rect.height() * 96 / 72;
                        const auto &equation = static_cast<const jp::EquationItem &>(*o->item);
                        // (in the color the equation is drawn in; the pictures of one save are held to a total)
                        QByteArray png;
                        bool overBudget = m_fallbackBytes >= m_fallbackLimit;
                        if (!overBudget) {
                            png = jp::office::wml::equationPng(equation.markup, int(std::ceil(w * 3)), int(std::ceil(h * 3)), equation.fill.isNone() ? QColor(Qt::black) : equation.fill.color.resolve(m_doc->colors));
                            if (m_fallbackBytes + png.size() > m_fallbackLimit) png.clear(), overBudget = true;
                            else m_fallbackBytes += png.size();
                        }
                        if (overBudget && !fallbackNoted) {
                            fallbackNoted = true;
                            if (m_saveNote) m_saveNote(QCoreApplication::translate("jp::crunch::SheetObjects", "The pictures that stand for equations come to more than %1, so the equations past that are saved as math alone.").arg(jp::systemLocale().formattedDataSize(m_fallbackLimit)));
                        }
                        if (!png.isEmpty()) {
                            const QByteArray pic = "<xdr:pic><xdr:nvPicPr><xdr:cNvPr id=\"" + QByteArray::number(o->meta.id) + "\" name=\"" + o->meta.name.toHtmlEscaped().toUtf8() + "\"" + (o->meta.description.isEmpty() ? QByteArray() : " descr=\"" + o->meta.description.toHtmlEscaped().toUtf8() + "\"")
                                                   + "/><xdr:cNvPicPr/></xdr:nvPicPr><xdr:blipFill><a:blip r:embed=\"" + token.toUtf8() + "\"/><a:stretch><a:fillRect/></a:stretch></xdr:blipFill><xdr:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\""
                                                   + QByteArray::number(qint64(std::llround(w * 9525))) + "\" cy=\"" + QByteArray::number(qint64(std::llround(h * 9525))) + "\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></xdr:spPr></xdr:pic>";
                            QByteArray fallback = objectAnchorXml(want, QByteArray(), pic);
                            if (!o->meta.prints) fallback = withFirstObjectPrints(fallback, false);
                            fallback = withFirstObjectMarks(fallback, marksOf(o->meta));
                            obj.xml = "<mc:AlternateContent xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\"><mc:Choice xmlns:a14=\"http://schemas.microsoft.com/office/drawing/2010/main\" Requires=\"a14\">"
                                      + obj.xml + "</mc:Choice><mc:Fallback>" + fallback + "</mc:Fallback></mc:AlternateContent>";
                            AddedPart part;
                            part.part = freePartName(QStringLiteral("/xl/media/image"), QStringLiteral(".png"), takenNames());
                            takenNames().insert(part.part.toLower());
                            part.relType = QStringLiteral("image");
                            part.contentType = QStringLiteral("image/png");
                            part.bytes = png;
                            part.token = token;
                            obj.parts.push_back(std::move(part));
                        }
                    }
                    o->savedName = o->meta.name;
                    o->savedDescription = o->meta.description;
                    o->savedPrints = o->meta.prints;
                o->savedMarks = marksOf(o->meta);
                    for (const jp::crunch::ClipMedia &m : std::as_const(o->pasteMedia)) {
                        AddedPart part;
                        part.part = freePartName(QStringLiteral("/xl/media/image"), QLatin1Char('.') + m.extension, takenNames());
                        takenNames().insert(part.part.toLower());
                        part.relType = QStringLiteral("image");
                        part.contentType = m.contentType;
                        part.bytes = m.bytes;
                        part.token = m.token;
                        obj.parts.push_back(std::move(part));
                    }
                    o->savedPart = QStringLiteral("-");   // (written: there is no part of its own to name)
                    add.objects.push_back(std::move(obj));
                    continue;
                }
                auto c = std::make_shared<Chart>(*o->chart);
                setChartRefs(c.get(), o->refs);
                applyChartCells(c.get(), int(i), *m_cells);
                applyChartFormats(c.get(), int(i), *m_cells);
                o->savedPivotName.clear();
                if (c->pivotTable >= 0 && m_pivotNamer) c->pivotName = o->savedPivotName = m_pivotNamer(*c);
                o->savedPart = freePartName(QStringLiteral("/xl/charts/chart"), QStringLiteral(".xml"), takenNames());
                takenNames().insert(o->savedPart.toLower());
                DrawingAnchor want = o->anchor;
                if (want.kind != AnchorKind::TwoCell && !(isChartSheet(int(i)) && want.kind == AnchorKind::Absolute)) want = twoCellFor(*o, geometryOf().layout.rows, geometryOf().layout.cols);
                else want.editAs = o->anchor.editAs;
                o->savedAnchor = want;
                if (o->meta.id <= 0) o->meta.id = s.nextShapeId++;
                const QString token = QStringLiteral("@@chart%1@@").arg(add.objects.size());
                AddedObject obj;
                obj.xml = chartAnchorXml(want, int(o->meta.id), o->meta.name, token);
                if (!o->meta.description.isEmpty()) obj.xml = withFirstObjectDescription(obj.xml, o->meta.description);
                if (!o->meta.prints) obj.xml = withFirstObjectPrints(obj.xml, false);
                    obj.xml = withFirstObjectMarks(obj.xml, marksOf(o->meta));
                o->savedName = o->meta.name;
                o->savedDescription = o->meta.description;
                o->savedPrints = o->meta.prints;
                o->savedMarks = marksOf(o->meta);
                // (the part is written by the thread that writes the file: it is made from the model, which is a copy)
                AddedPart part;
                part.part = o->savedPart;
                part.relType = QStringLiteral("chart");
                part.contentType = QStringLiteral("application/vnd.openxmlformats-officedocument.drawingml.chart+xml");
                part.produce = [c] { return writeChartPart(*c); };
                part.token = token;
                obj.parts.push_back(std::move(part));
                add.objects.push_back(std::move(obj));
                continue;
            }
            if (!o->meta.chartPart.isEmpty()) aliveParts.insert(o->meta.chartPart.toLower());
            // what the file will have for the object: the anchor as the cells' edits leave it, or, for one a person moved or that keeps its size, as its size and place now give it
            o->savedDescription = o->meta.description;
            if (o->meta.description != o->fileDescription && !s.drawingPart.isEmpty() && o->meta.ordinal >= 0) changes->objectDescriptions[s.drawingPart][o->meta.ordinal] = o->meta.description;
            o->savedName = o->meta.name;
            if (o->meta.name != o->fileName && !s.drawingPart.isEmpty() && o->meta.ordinal >= 0) changes->objectNames[s.drawingPart][o->meta.ordinal] = o->meta.name;
            o->savedPrints = o->meta.prints;
                o->savedMarks = marksOf(o->meta);
            if (o->meta.prints != o->filePrints && !s.drawingPart.isEmpty() && o->meta.ordinal >= 0) changes->objectPrints[s.drawingPart][o->meta.ordinal] = o->meta.prints;
            if (marksOf(o->meta) != o->fileMarks && !s.drawingPart.isEmpty() && o->meta.ordinal >= 0) changes->objectMarks[s.drawingPart][o->meta.ordinal] = marksOf(o->meta);
            const DrawingAnchor inFile = movedAnchor(o->fileAnchor, int(i), edits);
            o->savedAnchor = inFile;
            if (o->frozen && m_source && !isChartSheet(int(i))) {
                const DrawingAnchor want = twoCellFor(*o, geometryOf().layout.rows, geometryOf().layout.cols);
                if (!nearly(want.from, inFile.from) || !nearly(want.to, inFile.to) || want.editAs != inFile.editAs) {
                    changes->anchors[s.drawingPart][o->meta.ordinal] = want;
                    o->savedAnchor = want;
                }
            } else if (o->anchor.kind == AnchorKind::TwoCell && !s.drawingPart.isEmpty() && (!nearly(o->anchor.from, inFile.from) || !nearly(o->anchor.to, inFile.to) || o->anchor.editAs != inFile.editAs)) {
                changes->anchors[s.drawingPart][o->meta.ordinal] = o->anchor;
                o->savedAnchor = o->anchor;
            }
            // a chart a person changed is written whole from the model, over its part
            o->savedPivotName.clear();
            const bool pivotRenamed = o->chart && o->chart->pivotTable >= 0 && m_pivotNamer && m_pivotNamer(*o->chart) != o->chart->pivotName;   // (the table, the sheet, or the file has another name now)
            if (o->chart && o->fileChart && (o->chart != o->fileChart || pivotRenamed) && !o->meta.chartPart.isEmpty() && m_source && m_cells) {
                auto c = std::make_shared<Chart>(*o->chart);
                setChartRefs(c.get(), o->refs);
                applyChartCells(c.get(), int(i), *m_cells);
                applyChartFormats(c.get(), int(i), *m_cells);
                if (c->pivotTable >= 0 && m_pivotNamer) c->pivotName = o->savedPivotName = m_pivotNamer(*c);
                changes->producedParts[o->meta.chartPart] = [c] { return writeChartPart(*c); };
                editedParts.insert(o->meta.chartPart.toLower());
            }
        }
        if (!add.objects.empty()) {
            if (s.drawingPart.isEmpty()) {
                if (s.savedDrawing.isEmpty()) s.savedDrawing = freePartName(QStringLiteral("/xl/drawings/drawing"), QStringLiteral(".xml"), takenNames());
                takenNames().insert(s.savedDrawing.toLower());
                add.part = s.savedDrawing;
            } else {
                add.part = s.drawingPart;
            }
            changes->addedObjects[int(i)] = std::move(add);
        }
    }
    for (const QString &n : taken) changes->reservedParts.insert(n);   // (the names chosen above are the only ones the saver keeps clear of when it names the parts that come back)
    // the caches of the charts whose cells changed or whose references moved, found in the parts of the file: a sheet that was never shown is not read for it
    if (!m_cells) return;
    int partsLooked = 0;
    static const QRegularExpression chartPartRe(QStringLiteral("/charts/chart\\d*\\.xml$"), QRegularExpression::CaseInsensitiveOption);
    for (const QString &part : m_book->objectPackage().partNames()) {
        if (!chartPartRe.match(part).hasMatch() || ++partsLooked > kMaxChartParts) continue;
        const QString key = part.toLower();
        if (deletedParts.contains(key) && !aliveParts.contains(key)) continue;
        if (editedParts.contains(key)) continue;   // (written whole from the model)
        const int own = m_chartSheet.value(key, -1);
        if (sheetGone(own)) continue;   // (the part goes with its sheet)
        for (const QString &ref : partRefs(part)) {
            // (as the saver writes the part: the edits to rows and columns, then the renames and deletes of sheets)
            const QString moved = followSheetOps(movedChartRef(ref, names, edits, std::max(own, 0)));
            bool dirty = moved != ref;
            QVector<ChartBlock> blocks;
            if (!chartBlocks(moved, own, *m_cells, &blocks)) continue;
            for (const ChartBlock &b : std::as_const(blocks)) {
                const auto sheetChanges = changes->sheets.find(b.sheet);
                if (dirty || sheetChanges == changes->sheets.end()) continue;
                dirty = changedIn(sheetChanges->second.cells, b.range) || changedIn(sheetChanges->second.results, b.range);
            }
            if (!dirty) continue;
            ChartRefData data;
            if (readChartRef(moved, own, *m_cells, kMaxChartSeriesCells, &data)) changes->chartCaches[part][moved] = data;
        }
    }
}

void SheetObjects::saved()
{
    m_controls.saved();
    m_embeds.saved();
    m_slicers.saved();
    for (Sheet &sh : m_sheets)
        for (const std::shared_ptr<Object> &o : sh.objects)
            if (o->textLinked && !o->linkSavingRef.isEmpty()) o->linkFileAttr = o->linkSavingRef;
    m_linkIndexClean = false;
    m_partRefs.clear();   // (the parts are the new file's: their references are the moved ones)
    if (!m_applied.empty()) ++m_epoch;   // (the places steps of Undo hold are of the rows and columns before the edits the file now has)
    m_applied.clear();
    for (size_t i = 0; i < m_sheets.size(); ++i) {
        Sheet &s = m_sheets[i];
        s.parsed.clear();
        s.failedParts.clear();
        // what is in the file now: the objects taken away are not (they stay in the list as they were, so that the places Undo holds are what they were), those added are, at the places
        // addToSave said
        int removedNow = 0, addedNow = 0;
        for (const std::shared_ptr<Object> &o : s.objects) {
            if (o->deleted) {
                if (!o->gone && !o->added) ++removedNow;
                if (!o->gone) {
                    // (what the file holds now is what the object's place and references are measured from, as for any other object: the rows the edits inserted are counted)
                    o->base = o->anchor;
                    o->fileAnchor = o->anchor;
                    o->placements.clear();
                    o->refPlacements.clear();
                    o->baseRefs = o->refs;
                    o->movedRefs = o->refs;
                }
                o->gone = true;
                continue;
            }
            if (o->gone) continue;
            if (o->added && o->savedPart.isEmpty()) continue;   // (not written: still to be)
            if (o->added) {
                ++addedNow;
                o->added = false;
                o->reviveOwn.reset();   // (written: the steps that took it away hold the record for the next time)
                if (o->meta.kind == ObjectKind::Chart) {
                    o->meta.chartPart = o->savedPart;
                    m_chartSheet.insert(o->savedPart.toLower(), int(i));
                }
            }
            if (o->savedOrdinal >= 0) o->meta.ordinal = o->savedOrdinal;
            o->base = o->anchor;
            o->placements.clear();
            o->refPlacements.clear();
            o->fileAnchor = o->savedAnchor;   // (what addToSave said the file has)
            o->baseRefs = o->refs;
            o->movedRefs = o->refs;
            if (!o->savedPivotName.isEmpty() && o->chart) {
                // (the name the file has is the chart's own now)
                auto named = std::make_shared<Chart>(*o->chart);
                named->pivotName = o->savedPivotName;
                o->chart = named;
                o->savedPivotName.clear();
            }
            o->fileChart = o->chart;
            o->fileName = o->savedName;
            o->fileDescription = o->savedDescription;
            o->filePrints = o->savedPrints;
            o->fileMarks = o->savedMarks;
        }
        if (s.hiddenDropped) {
            // (the file has none of those it hid now)
            removedNow += s.hiddenWholeGone;
            s.counts.hidden = 0;
            s.hiddenDropped = false;
        }
        if (s.hiddenAfterSaveSet) s.hidden = s.hiddenAfterSave;
        s.hiddenAfterSaveSet = false;
        s.hiddenAfterSave.clear();
        s.hiddenWholeGone = 0;
        s.drawing.rootChildren = std::max(0, s.drawing.rootChildren - removedNow) + addedNow;
        QVector<DrawingObject> kept;
        for (DrawingObject d : std::as_const(s.drawing.objects))
            for (const std::shared_ptr<Object> &o : s.objects)
                if (o->id == d.index && !o->gone) {
                    d.ordinal = o->meta.ordinal;
                    kept << d;
                    break;
                }
        s.drawing.objects = kept;
        if (addedNow > 0 && s.drawingPart.isEmpty()) s.drawingPart = s.savedDrawing;
    }
}

SheetObjects::Object *SheetObjects::find(int sheet, int id)
{
    for (const std::shared_ptr<Object> &o : sheetState(sheet).objects)
        if (o->id == id) return o.get();
    return nullptr;
}

QString SheetObjects::unfollowSheetOps(const QString &ref) const
{
    if (!m_sheetOps || ref.isEmpty()) return ref;
    QString f = ref;
    const std::vector<SheetOp> &ops = m_sheetOps();
    for (size_t i = ops.size(); i-- > 0;)
        if (ops[i].kind == SheetOp::Kind::Rename) f = renameSheetInFormula(f, ops[i].newName, ops[i].name);
    return f;
}

int SheetObjects::addedCount() const
{
    int n = 0;
    for (const Sheet &s : m_sheets)
        for (const std::shared_ptr<Object> &o : s.objects)
            if (o->added && !o->deleted) ++n;
    return n;
}

qint64 SheetObjects::chartPointsHeld() const
{
    qint64 n = 0;
    for (const Sheet &s : m_sheets)
        for (const std::shared_ptr<Object> &o : s.objects)
            if (!o->deleted && !o->gone && o->chart && (o->added || o->chart != o->fileChart)) n += o->points;
    return n;
}

qint64 SheetObjects::pointsOf(int sheet, const Chart &chart) const
{
    qint64 n = 0;
    for (const ChartPlot &plot : chart.plots)
        for (const ChartSeries &s : plot.series) {
            auto cells = [&](const QString &ref, qint64 held) -> qint64 {
                if (ref.isEmpty() || !m_cells) return held;
                QVector<ChartBlock> blocks;
                if (!chartBlocks(ref, sheet, *m_cells, &blocks)) return held;
                qint64 total = 0;
                for (const ChartBlock &b : std::as_const(blocks)) total += std::min<qint64>(b.range.cellCount(), kMaxChartSeriesCells);
                return std::min<qint64>(total, kMaxChartSeriesCells);
            };
            n += cells(s.valueRef, s.values.size()) + cells(s.categoryRef, s.categories.size()) + cells(s.xRef, s.xValues.size()) + cells(s.sizeRef, s.sizes.size()) + 8;   // (and what its name and settings hold)
        }
    return n;
}

qint64 SheetObjects::pastedBytesHeld() const
{
    qint64 n = 0;
    for (const Sheet &s : m_sheets)
        for (const std::shared_ptr<Object> &o : s.objects)
            if (o->added && !o->deleted && !o->gone)
                for (const jp::crunch::ClipMedia &m : o->pasteMedia) n += m.bytes.size();
    return n;
}

bool SheetObjects::chartRoom(int sheet, const Chart &chart, int replacing, QString *why) const
{
    qint64 held = chartPointsHeld();
    const qint64 wanted = pointsOf(sheet, chart);
    if (replacing >= 0)
        for (const std::shared_ptr<Object> &o : m_sheets[size_t(sheet)].objects)
            if (o->id == replacing && !o->deleted && o->chart && (o->added || o->chart != o->fileChart)) {
                if (wanted <= o->points) return true;   // (a change that adds no numbers needs no room)
                held -= o->points;
            }
    if (held + wanted > m_limits.maxPoints) {
        if (why) *why = QCoreApplication::translate("jp::crunch::SheetObjects", "The charts made or changed here since the last save already hold as many numbers as JeffCrunch keeps (%1). Save the workbook first.").arg(jp::systemLocale().toString(m_limits.maxPoints));
        return false;
    }
    return true;
}

void SheetObjects::knowShapeIds(int sheet, Sheet &s)
{
    if (s.shapeIdsKnown) return;
    s.shapeIdsKnown = true;
    Q_UNUSED(sheet);
    if (s.drawingPart.isEmpty()) return;
    // the largest number any shape of the part has, found by looking through the part (a drawing is read for at most kMaxDrawingAnchors, and the rest must not be given ids again)
    const QByteArray xml = m_book->objectPackage().part(s.drawingPart);
    xmlscan::Tag t;
    qsizetype pos = 0;
    qint64 most = 1;
    while (xmlscan::nextTag(xml, pos, &t)) {
        pos = t.end;
        if (t.closing || t.local != "cNvPr") continue;
        bool found = false;
        const QByteArrayView v = xmlscan::attribute(QByteArrayView(xml).sliced(t.start, t.end - t.start), "id", &found);
        if (found) most = std::max(most, QByteArray(v).toLongLong());
    }
    s.nextShapeId = std::max(s.nextShapeId, most + 1);
}

bool SheetObjects::exists(int sheet, int id)
{
    if (isSlicerId(id)) return m_slicers.owns(sheet, id);
    return isEmbedId(id) ? m_embeds.owns(sheet, id) : find(sheet, id) != nullptr;
}

bool SheetObjects::equationOf(int sheet, int id, QString *linear, QByteArray *markup)
{
    Object *o = find(sheet, id);
    if (!o) return false;
    ensureBuilt(sheet, *o);
    if (!o->made || !o->item || o->item->type() != jp::ItemType::Equation) return false;
    const auto *e = static_cast<const jp::EquationItem *>(o->item.get());
    if (linear) *linear = e->linear;
    if (markup) *markup = e->markup;
    return true;
}

ObjectKind SheetObjects::kindOf(int sheet, int id)
{
    const Object *o = find(sheet, id);
    return o ? o->meta.kind : ObjectKind::Other;
}

QString SheetObjects::nameOf(int sheet, int id)
{
    if (isSlicerId(id)) return m_slicers.nameOf(sheet, id);
    if (isEmbedId(id)) return m_embeds.nameOf(sheet, id);
    const Object *o = find(sheet, id);
    return o ? o->meta.name : QString();
}

std::vector<int> SheetObjects::idsOf(int sheet)
{
    std::vector<int> ids;
    for (const std::shared_ptr<Object> &o : sheetState(sheet).objects)
        if (!o->deleted) ids.push_back(o->id);
    return ids;
}

QString SheetObjects::newName(int sheet, ObjectKind kind)
{
    const QString base = kind == ObjectKind::Chart ? tr("Chart") : kind == ObjectKind::Picture ? tr("Picture") : tr("Shape");
    Sheet &s = sheetState(sheet);
    QSet<QString> used;
    for (const std::shared_ptr<Object> &o : s.objects) used.insert(o->meta.name);
    for (int n = 1;; ++n) {
        const QString name = QStringLiteral("%1 %2").arg(base).arg(n);
        if (!used.contains(name)) return name;
    }
}

ObjectState SheetObjects::stateOf(int sheet, int id)
{
    ObjectState st;
    if (isSlicerId(id)) return m_slicers.stateOf(sheet, id, m_epoch);
    if (isEmbedId(id)) return m_embeds.stateOf(sheet, id, m_epoch);
    if (isControlId(id)) {
        bool found = false;
        const jp::office::sheet::FormControl c = m_controls.controlOf(sheet, id, &found);
        if (!found) return st;
        st.control = std::make_shared<const jp::office::sheet::FormControl>(c);
        st.deleted = m_controls.isDeleted(sheet, id);
        st.epoch = m_epoch;
        return st;
    }
    Object *o = find(sheet, id);
    if (!o) return st;
    ensureBuilt(sheet, *o);
    st.placements = o->placements;
    st.chart = o->chart;
    st.name = o->meta.name;
    st.describes = true;
    st.description = o->meta.description;
    st.madeHere = o->madeHere;
    st.prints = o->meta.prints ? 1 : 0;
    st.locked = o->meta.locked ? 1 : 0;
    st.hidden = o->meta.hidden ? 1 : 0;
    st.refs = o->refPlacements;
    st.deleted = o->deleted;
    st.epoch = m_epoch;
    const Sheet &s = sheetState(sheet);
    for (size_t k = 0; k < s.objects.size(); ++k)
        if (s.objects[k].get() == o) st.order = int(k);
    return st;
}

ObjectState SheetObjects::stateWithChart(int sheet, int id, const Chart &chart)
{
    ObjectState st = stateOf(sheet, id);
    st.chart = std::make_shared<const Chart>(chart);
    jp::crunch::RefPlacement p;
    p.at = int(m_applied.size());
    p.refs = chartRefs(chart);
    for (QString &ref : p.refs) ref = unfollowSheetOps(ref);
    st.refs.push_back(p);
    return st;
}

QString SheetObjects::descriptionOf(int sheet, int id)
{
    const Object *o = find(sheet, id);
    return o ? o->meta.description : QString();
}

bool SheetObjects::nameTaken(int sheet, int id, const QString &name)
{
    const Sheet &s = sheetState(sheet);
    for (const std::shared_ptr<Object> &o : s.objects)
        if (o->id != id && !o->deleted && o->meta.name.compare(name, Qt::CaseInsensitive) == 0) return true;
    return false;
}

ObjectState SheetObjects::stateWithNames(int sheet, int id, const QString &name, const QString &description)
{
    ObjectState st = stateOf(sheet, id);
    if (!name.isEmpty()) st.name = name;
    st.describes = true;
    st.description = description;
    return st;
}

ObjectState SheetObjects::stateWithPrints(int sheet, int id, bool prints)
{
    ObjectState st = stateOf(sheet, id);
    st.prints = prints ? 1 : 0;
    return st;
}

bool SheetObjects::printsOf(int sheet, int id)
{
    const Object *o = find(sheet, id);
    return !o || o->meta.prints;
}

ObjectState SheetObjects::stateWithLocked(int sheet, int id, bool locked)
{
    ObjectState st = stateOf(sheet, id);
    st.locked = locked ? 1 : 0;
    return st;
}

ObjectState SheetObjects::stateWithHidden(int sheet, int id, bool hidden)
{
    ObjectState st = stateOf(sheet, id);
    st.hidden = hidden ? 1 : 0;
    return st;
}

bool SheetObjects::lockedOf(int sheet, int id)
{
    const Object *o = find(sheet, id);
    return !o || o->meta.locked;
}

bool SheetObjects::hiddenOf(int sheet, int id)
{
    const Object *o = find(sheet, id);
    return o && o->meta.hidden;
}

ObjectState SheetObjects::stateMoved(int sheet, int id, const DrawingAnchor &anchor)
{
    if (isSlicerId(id)) return m_slicers.stateMoved(sheet, id, anchor, m_epoch);
    if (isEmbedId(id)) {
        // (the size the anchor gives on the rows and columns now: an object of ours that is sized has its picture drawn again at it)
        QSizeF units;
        bool ok = false;
        if (sheet == m_shown) {
            const jp::grid::ObjectBox box = m_layer.boxOfAnchor(anchor, &ok);
            if (ok) units = QSizeF(box.w, box.h);
        }
        return m_embeds.stateMoved(sheet, id, anchor, m_epoch, units);
    }
    ObjectState st = stateOf(sheet, id);
    st.placements.push_back(jp::crunch::AnchorPlacement{int(m_applied.size()), anchor});
    return st;
}

ObjectState SheetObjects::stateWithEmbed(int sheet, int id, const jp::office::ole::EmbeddedObject &object) { return m_embeds.stateChanged(sheet, id, object, m_epoch); }

void SheetObjects::applyState(int sheet, int id, const ObjectState &st)
{
    if (isSlicerId(id)) {
        m_slicers.apply(sheet, id, st, st.epoch == m_epoch);
        return;
    }
    if (isEmbedId(id)) {
        if (st.embed) m_embeds.apply(sheet, id, *st.embed, st.deleted, st.epoch == m_epoch);
        return;
    }
    if (isControlId(id)) {
        if (st.control) m_controls.apply(sheet, id, *st.control, st.deleted);
        return;
    }
    Object *o = find(sheet, id);
    if (!o && !st.deleted && st.chart && st.madeHere && !st.placements.empty() && m_book && sheet >= 0 && size_t(sheet) < m_sheets.size() && m_sheets[size_t(sheet)].nextId == id) {
        // (a chart made on a sheet that was made here, and the sheet was taken away by Undo and is back by Redo: the sheet has no objects now, and the chart is made again as it was)
        if (makeChart(sheet, *st.chart, st.placements.back().anchor) != id) return;
        o = find(sheet, id);
    }
    if (!o && !st.deleted && st.remake && st.madeHere && !st.placements.empty() && m_book && sheet >= 0 && size_t(sheet) < m_sheets.size() && m_sheets[size_t(sheet)].nextId == id) {
        // (a picture or shape put on a sheet that was made here, and the sheet was taken away by Undo and is back by Redo: it is made again from what the step holds)
        if (makeElement(sheet, *st.remake, st.placements.back().anchor) != id) return;
        o = find(sheet, id);
    }
    if (!o) return;
    // (a state of before a save that followed edits to rows and columns has places that are of other rows and columns: what it says of them is not used)
    const bool placed = st.epoch == m_epoch;
    if (placed) {
        o->placements = st.placements;
        if (st.chart) {
            o->chart = st.chart;
            o->refPlacements = st.refs;
            o->built = o->made = true;
            o->drawnKey = 0;
            o->points = pointsOf(sheet, *st.chart);
        } else if (!st.refs.empty() || !o->refPlacements.empty()) {
            o->refPlacements = st.refs;   // (a barcode linked to a cell)
        }
    }
    if (!st.name.isEmpty()) o->meta.name = st.name;
    if (st.describes) o->meta.description = st.description;
    if (st.prints >= 0) o->meta.prints = st.prints != 0;
    if (st.locked >= 0) o->meta.locked = st.locked != 0;
    if (st.hidden >= 0) o->meta.hidden = st.hidden != 0;
    replay(sheet, *o);
    o->linkEpoch = 0;
    o->frozen = o->anchor.kind != AnchorKind::TwoCell;
    o->meta.anchor.editAs = o->anchor.editAs;
    if (st.revive) o->revive = st.revive;
    // an object the saved file lacks (a delete was saved) is put back: written again by the next save, from what was kept of it (an object of the file) or from what is held of it (one made here)
    if (o->gone && !st.deleted) {
        const std::shared_ptr<const jp::crunch::ObjectRevive> rec = o->revive.lock();
        if (rec || o->madeHere) {
            o->gone = false;
            o->added = true;
            o->meta.ordinal = -1;
            o->savedPart.clear();
            o->reviveOwn = rec;   // (held until it is written: a new edit may give up the steps that held it)
        }
    }
    if (o->counted && o->deleted != st.deleted) {
        // (the slots count the objects that are there: one taken away gives its slot back, and so does its place among the barcodes a document may have)
        m_deadMade += st.deleted ? 1 : -1;
        if (isBarcodeItem(o->item.get())) m_budget.barcodes = std::max(0, m_budget.barcodes + (st.deleted ? -1 : 1));
    }
    o->deleted = st.deleted;
    // a chart put on and taken away again lets go of its numbers (the step that put it on holds them, and gives them back)
    if (o->deleted && o->added && o->chart) {
        o->chart.reset();
        o->points = 0;
    }
    if (o->textLinked) {
        m_linkIndexClean = false;
        if (o->deleted) forgetLinkedText(*o);
        else applyLinkedText(sheet, *o);
    }
    // its place among the others, in the order they are drawn
    Sheet &s = sheetState(sheet);
    size_t at = s.objects.size();
    for (size_t k = 0; k < s.objects.size(); ++k)
        if (s.objects[k].get() == o) at = k;
    if (placed && at < s.objects.size() && st.order >= 0 && size_t(st.order) < s.objects.size() && size_t(st.order) != at) {
        const std::shared_ptr<Object> keep = s.objects[at];
        s.objects.erase(s.objects.begin() + qsizetype(at));
        s.objects.insert(s.objects.begin() + st.order, keep);
        if (sheet == m_shown) m_layer.moveObject(o->id, size_t(st.order));
    }
    if (sheet != m_shown) return;
    m_layer.setName(o->id, o->meta.name);
    m_layer.setAnchor(o->id, o->anchor);
    m_layer.setDeleted(o->id, o->deleted || o->meta.hidden);   // (a hidden object stays in the list but is not drawn, and no click picks it)
    if (placed && st.chart) m_layer.invalidate(o->id);
    m_layer.layoutChanged();
}

namespace {
quint64 linkKey(int sheet, quint32 row, quint32 col) { return (quint64(quint32(sheet)) << 40) | (quint64(row) << 16) | quint64(col); }
} // namespace

// The link a file's shape has: its textlink, read from the element when the sheet is listed (no item is made). A reference that cannot be one (too long, a list, a range) is not used, and the
// sheet's counts say so; the others wait to be resolved against the cells.
void SheetObjects::readFileLink(Sheet &s, Object &o)
{
    if (o.meta.kind != ObjectKind::Shape || o.meta.element.isNull() || o.meta.element.localName() != QLatin1String("sp")) return;
    const QString attr = o.meta.element.attribute(QStringLiteral("textlink"));
    QString ref = attr.trimmed();
    if (ref.startsWith(QLatin1Char('='))) ref = ref.mid(1).trimmed();
    if (ref.isEmpty()) return;
    if (!validShapeLink(ref)) {
        ++s.counts.linksRefused;
        s.counts.why << tr("a shape whose link to a cell can't be used (it must be one cell)");
        return;
    }
    o.linkFileAttr = attr;
    o.baseRefs = {ref};
    o.linkPending = true;
}

// The links read are resolved when the cells are known: one that names one cell is linked; the others (a cell of another file, a name that holds a formula or a number, a sheet that is not
// there) stay as the file has them: the shape keeps its words and its textlink, and is saved as it was.
void SheetObjects::resolveLinks(int sheet, Sheet &s)
{
    if (!m_cells) return;
    for (const std::shared_ptr<Object> &o : s.objects) {
        if (!o->linkPending) continue;
        o->linkPending = false;
        int cs = 0;
        quint32 row = 0, col = 0;
        if (linkTarget(sheet, *o, &cs, &row, &col)) {
            o->textLinked = true;
            m_anyLinked = true;
            m_linkIndexClean = false;
        } else {
            o->baseRefs.clear();
            o->movedRefs.clear();
            o->refs.clear();
        }
    }
}

void SheetObjects::linkMadeShape(int sheet, Object &o)
{
    if (o.meta.kind != ObjectKind::Shape || !o.item || isBarcodeItem(o.item.get()) || o.meta.element.isNull()) return;
    QString ref = o.meta.element.attribute(QStringLiteral("textlink")).trimmed();
    if (ref.startsWith(QLatin1Char('='))) ref = ref.mid(1).trimmed();
    if (ref.isEmpty() || !validShapeLink(ref)) return;
    // (as a chart made here: the reference by the names the file has for the sheets, given after the edits made so far)
    o.baseRefs = {unfollowSheetOps(ref)};
    o.refPlacements.push_back(jp::crunch::RefPlacement{int(m_applied.size()), o.baseRefs});
    o.movedRefs = o.baseRefs;
    refreshRefs(o);
    int cs = 0;
    quint32 row = 0, col = 0;
    if (m_cells && !linkTarget(sheet, o, &cs, &row, &col)) {
        o.baseRefs.clear();
        o.movedRefs.clear();
        o.refs.clear();
        o.refPlacements.clear();
        return;
    }
    o.textLinked = true;
    m_anyLinked = true;
    // (shown the text the cell has now, if that is known; else what the element holds)
    applyLinkedText(sheet, o);
    if (m_linkIndexClean && m_cells) {
        for (const std::shared_ptr<Object> &p : m_sheets[size_t(sheet)].objects)
            if (p.get() == &o) {
                m_linkIndex[linkKey(cs, row, col)].push_back(LinkEntry{sheet, p});
                break;
            }
    } else {
        m_linkIndexClean = false;
    }
}

bool SheetObjects::linkTarget(int sheet, const Object &o, int *cellSheet, quint32 *row, quint32 *col) const
{
    if (!m_cells || o.refs.isEmpty() || o.refs.front().contains(QLatin1String("#REF!"))) return false;
    QVector<ChartBlock> blocks;
    if (!chartBlocks(o.refs.front(), sheet, *m_cells, &blocks) || blocks.size() != 1) return false;
    const auto &r = blocks.front().range;
    if (r.row1 != r.row2 || r.col1 != r.col2) return false;
    *cellSheet = blocks.front().sheet;
    *row = r.row1;
    *col = r.col1;
    return true;
}

bool SheetObjects::linkWantedText(int sheet, const Object &o, QString *text) const
{
    if (o.refs.isEmpty()) return false;
    if (o.refs.front().contains(QLatin1String("#REF!"))) {
        *text = QStringLiteral("#REF!");   // (the link resolved once, and its row, column, or sheet is gone)
        return true;
    }
    if (!m_cells || !m_linkText) return false;
    int cs = 0;
    quint32 row = 0, col = 0;
    if (!linkTarget(sheet, o, &cs, &row, &col)) return false;
    QString t;
    if (!m_linkText(cs, row, col, &t)) return false;
    *text = jp::office::sheet::normalizedShapeLinkText(t);
    return true;
}

bool SheetObjects::applyLinkedText(int sheet, Object &o, const QString *known)
{
    if (!o.textLinked || o.meta.element.isNull()) return false;
    QString text;
    if (known) text = *known;
    else if (!linkWantedText(sheet, o, &text)) return false;
    // (the shapes show 4 MB in all: one past that is cut to a few characters)
    const qint64 others = m_linkChars - (o.linkShownValid ? o.linkShown.size() : 0);
    const qint64 room = std::max(kMinLinkedChars, kMaxLinkedChars - others);
    if (text.size() > room) text.truncate(qsizetype(room));
    if (o.linkShownValid && o.linkShown == text) return false;
    m_linkChars += text.size() - (o.linkShownValid ? o.linkShown.size() : 0);
    o.linkShown = text;
    o.linkShownValid = true;
    if (o.built && o.item) {
        o.linkStale = true;   // (made again when it is drawn, if it ever is)
        if (sheet == m_shown) m_layer.invalidate(o.id);
    }
    return true;
}

void SheetObjects::forgetLinkedText(Object &o)
{
    if (o.linkShownValid) m_linkChars -= o.linkShown.size();
    o.linkShown.clear();
    o.linkShown.squeeze();
    o.linkShownValid = false;
}

// The item of a linked shape made again with the text its cell has: the element is given the text first, so that what is made from it again (a change of parts) shows it.
void SheetObjects::rebuildLinked(int sheet, Object &o)
{
    o.linkStale = false;
    if (!o.linkShownValid || o.meta.element.isNull() || sheet < 0 || size_t(sheet) >= m_sheets.size()) return;
    Sheet &s = m_sheets[size_t(sheet)];
    if (!o.ownContext && !s.context) return;
    setShapeLinkText(o.meta.element, o.linkShown);
    DrawingContext context = o.ownContext ? *o.ownContext : *s.context;
    context.budget = nullptr;   // (the same shape again: no new object or story counts against what a file may hold)
    const jp::ItemPtr again = readShownShape(o.meta.element, context);
    if (!again) return;
    if (o.item && o.item->type() == jp::ItemType::Shape) {
        const QString old = static_cast<const jp::ShapeItem *>(o.item.get())->storyId;
        if (!old.isEmpty()) m_doc->removeStory(old);
    }
    o.item = again;
    ++m_linkRebuilds;
}

void SheetObjects::registerReader(int sheet, Object &o)
{
    if (sheet < 0 || size_t(sheet) >= m_sheets.size()) return;
    for (const std::shared_ptr<Object> &p : m_sheets[size_t(sheet)].objects)
        if (p.get() == &o) {
            m_sheets[size_t(sheet)].readers.push_back(p);
            return;
        }
}

QString SheetObjects::copyLinkRef(int sheet, const Object &o) const
{
    const QString ref = o.refs.front();
    int cs = 0;
    quint32 row = 0, col = 0, rr = 0, cc = 0;
    if (!linkTarget(sheet, o, &cs, &row, &col)) return ref;
    // (a cell is written with its sheet, so that a copy put on another sheet reads the same cell; a name stays a name)
    if (!jp::office::sheet::parseCellRef(ref.mid(ref.lastIndexOf(QLatin1Char('!')) + 1), &rr, &cc)) return ref;
    return barcodeCellRef(cs, row, col);
}

void SheetObjects::buildLinkIndex()
{
    m_linkIndex.clear();
    ++m_linkIndexBuilds;
    for (size_t i = 0; i < m_sheets.size(); ++i)
        for (const std::shared_ptr<Object> &o : m_sheets[i].objects) {
            if (!o->textLinked || o->deleted || o->gone) continue;
            int cs = 0;
            quint32 row = 0, col = 0;
            if (linkTarget(int(i), *o, &cs, &row, &col)) m_linkIndex[linkKey(cs, row, col)].push_back(LinkEntry{int(i), o});
        }
    m_linkIndexClean = m_cells != nullptr;
}

void SheetObjects::refreshAllLinked()
{
    if (!m_anyLinked) return;
    m_linkIndexClean = false;
    QHash<quint64, std::pair<bool, QString>> asked;   // (a cell's text is asked once, however many shapes show it)
    for (size_t i = 0; i < m_sheets.size(); ++i)
        for (const std::shared_ptr<Object> &o : m_sheets[i].objects) {
            if (!o->textLinked || o->deleted || o->gone) continue;
            ++m_linkVisits;
            int cs = 0;
            quint32 row = 0, col = 0;
            bool changed = false;
            if (m_linkText && linkTarget(int(i), *o, &cs, &row, &col)) {
                auto it = asked.find(linkKey(cs, row, col));
                if (it == asked.end()) {
                    QString t;
                    const bool ok = m_linkText(cs, row, col, &t);
                    it = asked.insert(linkKey(cs, row, col), {ok, ok ? jp::office::sheet::normalizedShapeLinkText(t) : QString()});
                }
                if (!it->first) continue;
                changed = applyLinkedText(int(i), *o, &it->second);
            } else {
                changed = applyLinkedText(int(i), *o);
            }
            if (changed) ++m_linkUpdates;
        }
    if (m_cells) buildLinkIndex();
}

QString SheetObjects::textLinkOf(int sheet, int id)
{
    Object *o = find(sheet, id);
    if (!o || o->deleted || o->meta.kind != ObjectKind::Shape) return {};
    ensureBuilt(sheet, *o);
    return o->textLinked && !o->refs.isEmpty() ? o->refs.front() : QString();
}

QString SheetObjects::itemTextOf(int sheet, int id)
{
    Object *o = find(sheet, id);
    if (!o) return {};
    ensureBuilt(sheet, *o);
    if (o->linkStale) rebuildLinked(sheet, *o);
    QString text;
    if (o->item) {
        jp::ItemList one{o->item};
        jp::walkItems(one, [&](const jp::ItemPtr &it) {
            QString story;
            if (it->type() == jp::ItemType::Text) story = static_cast<const jp::TextItem *>(it.get())->storyId;
            else if (it->type() == jp::ItemType::Shape) story = static_cast<const jp::ShapeItem *>(it.get())->storyId;
            if (!story.isEmpty() && m_doc->storyDoc(story)) text += m_doc->storyDoc(story)->toPlainText();
        });
    }
    return text;
}

QString SheetObjects::linkedTextOf(int sheet, int id)
{
    Object *o = find(sheet, id);
    return o && o->textLinked && o->linkShownValid ? o->linkShown : QString();
}

bool SheetObjects::textLinkCell(int sheet, int id, int *cellSheet, quint32 *row, quint32 *col)
{
    Object *o = find(sheet, id);
    return o && o->textLinked && linkTarget(sheet, *o, cellSheet, row, col);
}

bool SheetObjects::resolveTextLink(int sheet, const QString &refIn, QString *canonical, QString *why)
{
    auto refuse = [&](const QString &text) {
        if (why) *why = text;
        return false;
    };
    QString ref = refIn.trimmed();
    if (ref.startsWith(QLatin1Char('='))) ref = ref.mid(1).trimmed();
    if (!m_cells) return refuse(tr("The workbook is not ready yet."));
    if (ref.isEmpty()) return refuse(tr("Type a cell, such as =A1."));
    if (!jp::office::sheet::validShapeLink(ref)) return refuse(tr("A shape can show one cell: type a reference such as =A1, =Sheet2!B3, or the name of a cell."));
    QVector<ChartBlock> blocks;
    if (!chartBlocks(ref, sheet, *m_cells, &blocks) || blocks.size() != 1) return refuse(tr("That is not a cell, or the name of one, in this workbook."));
    const auto &r = blocks.front().range;
    if (r.row1 != r.row2 || r.col1 != r.col2) return refuse(tr("A shape can show one cell, not a range of cells."));
    // (a cell is written with its sheet, as the file has it; a name stays a name)
    quint32 rr = 0, cc = 0;
    const QString tail = ref.mid(ref.lastIndexOf(QLatin1Char('!')) + 1);
    const bool cellLike = jp::office::sheet::parseCellRef(tail, &rr, &cc);
    *canonical = cellLike ? barcodeCellRef(blocks.front().sheet, r.row1, r.col1) : ref;
    return true;
}


namespace {

// What one capture has read: each part once (a part reached by two ways is not read twice), and what is left of the bytes it may hold.
struct ReviveRead {
    QHash<QString, QByteArray> bytes;
    qint64 budget = 0;
};

// A part and the parts it reaches, as the package has them; false if more is held than the limits allow. A part's size is asked before it is inflated.
bool captureRevivePart(const Package &package, const Relationship &r, int depth, ReviveRead *read, jp::crunch::RevivePart *out)
{
    if (depth > 4) return false;
    out->relType = r.type;
    out->relId = r.id;
    if (r.external) {
        out->external = true;
        out->externalTarget = r.target;
        return true;
    }
    if (!package.hasPart(r.target)) return false;
    out->name = r.target;
    out->contentType = package.contentType(r.target);
    const QString key = r.target.toLower();
    auto seen = read->bytes.constFind(key);
    if (seen == read->bytes.constEnd()) {
        const qint64 size = package.partSize(r.target);
        if (size < 0 || size > read->budget) return false;
        read->budget -= size + 256;
        seen = read->bytes.insert(key, package.part(r.target));
    }
    out->bytes = seen.value();
    for (const Relationship &child : package.relationships(r.target)) {
        jp::crunch::RevivePart c;
        if (!captureRevivePart(package, child, depth + 1, read, &c)) return false;
        out->children.push_back(std::move(c));
    }
    return true;
}

jp::office::sheet::AddedPart addedFromRevive(const jp::crunch::RevivePart &p)
{
    jp::office::sheet::AddedPart a;
    a.relType = p.relType;
    a.external = p.external;
    a.externalTarget = p.externalTarget;
    a.keepId = p.relId;
    a.preferred = p.name;
    a.contentType = p.contentType;
    a.bytes = p.bytes;
    for (const jp::crunch::RevivePart &c : p.children) a.children.push_back(addedFromRevive(c));
    return a;
}

constexpr qint64 kMaxReviveBytes = qint64(48) << 20;
constexpr qint64 kMaxWorkbookReviveBytes = qint64(192) << 20;

} // namespace

std::shared_ptr<const jp::crunch::ObjectRevive> SheetObjects::captureRevive(int sheet, int id, QString *why)
{
    Object *o = find(sheet, id);
    if (!o || !m_book) return nullptr;
    if (o->added) return o->reviveOwn ? o->reviveOwn : o->revive.lock();   // (not in the file: put back or moved here, its record is what writes it; none for one made here)
    if (o->gone || o->meta.ordinal < 0) return nullptr;
    ensureBuilt(sheet, *o);
    Sheet &s = sheetState(sheet);
    if (s.drawingPart.isEmpty()) return nullptr;
    // (what the objects hold already counts against the same total)
    qint64 held = 0;
    {
        std::set<const void *> seen;
        for (const Sheet &sh : m_sheets)
            for (const std::shared_ptr<Object> &other : sh.objects)
                if (const auto r = other->reviveOwn ? other->reviveOwn : other->revive.lock(); r && seen.insert(r.get()).second) held += r->bytes();
    }
    if (held >= kMaxWorkbookReviveBytes) {
        if (why) *why = tr("JeffCrunch keeps no more of the objects taken away for Undo after a save.");
        return nullptr;
    }
    const Package &package = m_book->objectPackage();
    const QByteArray drawing = package.part(s.drawingPart);
    QByteArray anchor = jp::office::sheet::drawingChildXml(drawing, o->meta.ordinal);
    if (anchor.isEmpty()) {
        if (why) *why = tr("This object can't be kept for Undo.");
        return nullptr;
    }
    auto rec = std::make_shared<jp::crunch::ObjectRevive>();
    ReviveRead read;
    read.budget = std::min(kMaxReviveBytes, kMaxWorkbookReviveBytes - held) - anchor.size();
    // each attribute that names a relationship of the drawing (in either kind of quotes) gets a token in its place; one that names none is dropped, and a chart that names none is not kept
    static const QRegularExpression attribute(QStringLiteral("\\s([A-Za-z_][\\w.-]*:(?:id|embed|link|pict|dm|lo|qs|cs))\\s*=\\s*(\"([^\"]*)\"|'([^']*)')"));
    QString text = QString::fromUtf8(anchor);
    QString out;
    qsizetype last = 0;
    int n = 0;
    QHash<QString, QString> tokens;
    bool unusable = false;
    auto it = attribute.globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        const QString rid = m.captured(3).isNull() ? m.captured(4) : m.captured(3);
        const QString quote = m.captured(2).left(1);
        out += text.mid(last, m.capturedStart() - last);
        last = m.capturedEnd();
        const Relationship r = package.relationship(s.drawingPart, rid);
        if (r.id.isEmpty()) {
            static const QRegularExpression chartTag(QStringLiteral("<[\\w.-]+:chart\\b[^<>]*$"));
            if (m.captured(1).endsWith(QLatin1String(":id")) && chartTag.match(text.left(m.capturedStart())).hasMatch()) unusable = true;
            continue;   // (it names nothing: the attribute is left out)
        }
        QString token = tokens.value(rid);
        if (token.isEmpty()) {
            jp::crunch::RevivePart part;
            if (!captureRevivePart(package, r, 0, &read, &part)) {
                if (why) *why = tr("This object holds more than JeffCrunch keeps for Undo.");
                return nullptr;
            }
            token = QStringLiteral("@@revive%1@@").arg(n++);
            tokens.insert(rid, token);
            rec->parts.emplace_back(token, std::move(part));
        }
        out += QLatin1Char(' ') + m.captured(1) + QLatin1Char('=') + quote + token + quote;
    }
    out += text.mid(last);
    // A diagram's data part names the link of its drawing, which no attribute of the frame names: the drawing is kept too, and the data part says its token (the id it is given when it comes back).
    if (o->meta.kind == ObjectKind::Diagram) {
        std::vector<std::pair<QString, jp::crunch::RevivePart>> drawings;
        for (auto &[token, part] : rec->parts) {
            if (!part.relType.endsWith(QLatin1String("/diagramData"))) continue;
            const QString linkId = diagramDrawingLinkId(part.bytes);
            const Relationship drawingLink = linkId.isEmpty() ? Relationship() : package.relationship(s.drawingPart, linkId);
            if (drawingLink.id.isEmpty() || drawingLink.external || !drawingLink.type.endsWith(QLatin1String("/diagramDrawing"))) continue;
            jp::crunch::RevivePart drawingPart;
            if (!captureRevivePart(package, drawingLink, 0, &read, &drawingPart)) {
                if (why) *why = tr("This object holds more than JeffCrunch keeps for Undo.");
                return nullptr;
            }
            const QString drawingToken = QStringLiteral("@@revive%1@@").arg(n++);
            part.bytes = withDiagramDrawingLinkId(part.bytes, drawingToken);
            drawings.emplace_back(drawingToken, std::move(drawingPart));
        }
        for (auto &d : drawings) rec->parts.emplace_back(std::move(d));
    }
    if (unusable) {
        if (why) *why = tr("This chart names a part the file does not have, so it can't be kept for Undo.");
        return nullptr;
    }
    rec->anchorXml = out.toUtf8();
    rec->anchor = o->fileAnchor;   // (the anchor the bytes have: the file's, whatever the edits since have done to the object's own)
    rec->chart = o->fileChart;
    rec->unchanged = o->fileChart && o->chart == o->fileChart && o->refs == o->baseRefs;
    rec->refs = o->baseRefs;   // (what the bytes read: the file's references; a chart that reads anything else now is written from its model)
    o->revive = rec;
    return rec;
}

double SheetObjects::wordsNeed(const QDomElement &element, double widthUnits, double heightUnits)
{
    // The shape is read into a document of its own, as the sheet's are (so nothing is added to the sheet's), and set at the size it is to have.
    auto d = newDrawingDocument();
    d->fonts = m_doc->fonts;
    d->colors = m_doc->colors;
    DrawingContext ctx = *baseContext();
    ctx.newStory = [&d] { return d->createStory(); };
    ctx.storyDoc = [&d](const QString &id) { return d->storyDoc(id); };
    ctx.addImage = [&d](const QByteArray &bytes, const QString &format) { return d->addImage(bytes, format); };
    ctx.addMedia = [&d](const QByteArray &bytes, const QString &type, const QString &extension) { return d->addMedia(bytes, type, extension); };
    const jp::ItemPtr item = readShownShape(element, ctx);
    if (!item || (item->type() != jp::ItemType::Shape && item->type() != jp::ItemType::Text)) return -1;
    item->rect = QRectF(QPointF(0, 0), QSizeF(widthUnits * 0.75, heightUnits * 0.75));
    LayoutCache cache;
    PaintContext pc;
    pc.doc = d.get();
    pc.cache = &cache;
    return Renderer::bodyNeed(pc, *item);
}

DrawingAnchor SheetObjects::anchorKeepingSize(int sheet, const DrawingAnchor &absolute)
{
    if (absolute.kind != AnchorKind::Absolute || absolute.editAs == AnchorKind::Absolute || !m_source || !m_book || sheet < 0 || sheet >= int(m_sheets.size())) return absolute;
    const std::shared_ptr<jp::grid::GridGeometry> geometry = jp::grid::GridSheet::makeGeometry(m_source->sheet(sheet), m_book->styles());
    const double x = double(absolute.x) / double(kEmuPerPixel), y = double(absolute.y) / double(kEmuPerPixel);
    const double w = double(absolute.cx) / double(kEmuPerPixel), h = double(absolute.cy) / double(kEmuPerPixel);
    DrawingAnchor a;
    a.kind = AnchorKind::TwoCell;
    a.editAs = absolute.editAs;
    a.from = jp::grid::anchorPointAt(geometry->layout.rows, geometry->layout.cols, x, y);
    a.to = jp::grid::anchorPointAt(geometry->layout.rows, geometry->layout.cols, x + w, y + h);
    return a;
}

void SheetObjects::adoptRevive(int sheet, int id, const std::shared_ptr<const jp::crunch::ObjectRevive> &revive)
{
    Object *o = find(sheet, id);
    if (!o || !revive) return;
    o->revive = revive;
    o->reviveOwn = revive;   // (held until it is written)
    // a chart that was as the file had it comes with the file's model, so that its part is written as it was; one changed is written from its own model
    if (revive->unchanged && revive->chart && o->meta.kind == ObjectKind::Chart) {
        o->chart = revive->chart;
        o->refs = revive->refs;
    }
}

bool SheetObjects::canMakeChart(int sheet, const Chart &chart, QString *why)
{
    auto refuse = [&](const QString &text) {
        if (why) *why = text;
        return false;
    };
    if (!m_book || sheet < 0 || sheet >= int(m_sheets.size())) return refuse(tr("There is no such sheet."));
    if (addedCount() >= m_limits.maxAdded)
        return refuse(tr("%1 new objects are as many as JeffCrunch saves in one go. Save the workbook, and then add more.").arg(jp::systemLocale().toString(m_limits.maxAdded)));
    if (m_objectsMade - m_deadMade >= kMaxWorkbookObjects) return refuse(tr("The workbook has as many objects as JeffCrunch holds (%1).").arg(jp::systemLocale().toString(kMaxWorkbookObjects)));
    return chartRoom(sheet, chart, -1, why);
}

int SheetObjects::makeChart(int sheet, const Chart &chart, const DrawingAnchor &anchor, QString *why)
{
    auto refuse = [&](const QString &text) {
        if (why) *why = text;
        return -1;
    };
    if (!m_book || sheet < 0 || sheet >= int(m_sheets.size())) return refuse(tr("There is no such sheet."));
    Sheet &s = sheetState(sheet);
    if (m_book->info().sheets[sheet].kind != SheetKind::Worksheet) {
        // (a chart sheet a person made holds one chart: the one put on it here)
        const bool empty = std::none_of(s.objects.begin(), s.objects.end(), [](const std::shared_ptr<Object> &o) { return !o->deleted; });
        if (!(m_book->info().sheets[sheet].isNew && m_book->info().sheets[sheet].kind == SheetKind::Chartsheet && empty)) return refuse(tr("A chart sheet holds one chart. Put charts on a worksheet."));
    }
    if (addedCount() >= m_limits.maxAdded)
        return refuse(tr("%1 new objects are as many as JeffCrunch saves in one go. Save the workbook, and then add more.").arg(jp::systemLocale().toString(m_limits.maxAdded)));
    if (m_objectsMade - m_deadMade >= kMaxWorkbookObjects) return refuse(tr("The workbook has as many objects as JeffCrunch holds (%1).").arg(jp::systemLocale().toString(kMaxWorkbookObjects)));
    if (!chartRoom(sheet, chart, -1, why)) return -1;
    knowShapeIds(sheet, s);
    auto o = std::make_shared<Object>();
    o->id = s.nextId++;
    o->added = true;
    o->madeHere = true;
    o->deleted = true;   // (until the step that makes it is done)
    o->meta.kind = ObjectKind::Chart;
    o->meta.name = newName(sheet, ObjectKind::Chart);
    o->meta.id = s.nextShapeId++;
    o->meta.anchor = anchor;
    o->meta.ordinal = -1;
    o->fileAnchor = o->base = o->anchor = anchor;
    o->frozen = anchor.kind != AnchorKind::TwoCell;
    o->placements.push_back(jp::crunch::AnchorPlacement{int(m_applied.size()), anchor});
    {
        // (a chart put in a part of its own has none of the links the part it came from had)
        Chart fresh = chart;
        fresh.clearPartLinks();
        o->chart = std::make_shared<const Chart>(fresh);
    }
    o->baseRefs = chartRefs(chart);
    for (QString &ref : o->baseRefs) ref = unfollowSheetOps(ref);
    o->refPlacements.push_back(jp::crunch::RefPlacement{int(m_applied.size()), o->baseRefs});
    o->movedRefs = o->baseRefs;
    refreshRefs(*o);
    o->points = pointsOf(sheet, chart);
    o->built = o->made = true;
    ++m_objectsMade;
    o->counted = true;
    ++m_deadMade;   // (it is taken away until the step that makes it is done)
    ++s.counts.charts;
    ++s.counts.shown;
    s.objects.push_back(o);
    if (sheet == m_shown) {
        m_layer.addObject(layerObject(sheet, o));
        m_layer.setDeleted(o->id, true);
    }
    return o->id;
}

void SheetObjects::discardMade(int sheet, int id)
{
    Sheet &s = sheetState(sheet);
    for (size_t k = 0; k < s.objects.size(); ++k)
        if (s.objects[k]->id == id && s.objects[k]->added) {
            if (s.objects[k]->counted && s.objects[k]->deleted) --m_deadMade;
            s.objects.erase(s.objects.begin() + qsizetype(k));
            --m_objectsMade;
            --s.counts.charts;
            --s.counts.shown;
            if (sheet == m_shown) show(sheet);   // (the layer has one object less)
            return;
        }
}

int SheetObjects::zTarget(int sheet, int id, int how)
{
    Sheet &s = sheetState(sheet);
    int at = -1;
    for (size_t k = 0; k < s.objects.size(); ++k)
        if (s.objects[k]->id == id) at = int(k);
    if (at < 0) return -1;
    const int last = int(s.objects.size()) - 1;
    // (a click moves the object past one that shows: it steps over those that are hidden or taken away, which would not change the picture)
    auto live = [&](int k) { return !s.objects[size_t(k)]->deleted && !s.objects[size_t(k)]->meta.hidden; };
    int to = at;
    if (how == 2) {
        to = last;
    } else if (how == -2) {
        to = 0;
    } else if (how > 0) {
        for (int k = at + 1; k <= last; ++k)
            if (live(k)) {
                to = k;
                break;
            }
    } else {
        for (int k = at - 1; k >= 0; --k)
            if (live(k)) {
                to = k;
                break;
            }
    }
    return to == at ? -1 : to;
}

bool SheetObjects::canReorder(int sheet, int id, QString *why)
{
    Sheet &s = sheetState(sheet);
    const Object *o = find(sheet, id);
    if (!o) return false;
    if (!o->added) {
        int same = 0;
        for (const std::shared_ptr<Object> &p : s.objects)
            if (!p->added && !p->gone && p->meta.ordinal == o->meta.ordinal) ++same;
        if (same > 1) {
            if (why) *why = tr("The file stores this object together with %n other(s), so it can't be put in another place in the order they are drawn.", nullptr, same - 1);
            return false;
        }
    }
    return true;
}


namespace {

// The relationship ids (the values of r:embed, r:link, r:pict, and r:id attributes) of the XML replaced by others, only where they stand as those attributes' values.
QByteArray remapIds(const QByteArray &xml, const QHash<QString, QString> &map)
{
    static const QRegularExpression attr(QStringLiteral("(\\b[A-Za-z_][\\w.-]*:(?:embed|link|pict|id)\\s*=\\s*)(\"([^\"]*)\"|'([^']*)')"));
    const QString text = QString::fromUtf8(xml);
    QString out;
    qsizetype last = 0;
    for (QRegularExpressionMatchIterator it = attr.globalMatch(text); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        const QString id = m.captured(3).isEmpty() ? m.captured(4) : m.captured(3);
        if (!map.contains(id)) continue;
        out += text.mid(last, m.capturedStart(2) - last) + QLatin1Char('"') + map.value(id) + QLatin1Char('"');
        last = m.capturedEnd(2);
    }
    return (out + text.mid(last)).toUtf8();
}

const char *const kPastePart = "/xl/drawings/p.xml";

} // namespace

bool SheetObjects::copyElement(int sheet, int id, jp::crunch::ObjectClip *clip, QString *why)
{
    auto refuse = [&](const QString &text) {
        if (why) *why = text;
        return false;
    };
    Object *o = find(sheet, id);
    if (!o || o->meta.kind == ObjectKind::Chart || o->meta.kind == ObjectKind::Diagram || o->meta.kind == ObjectKind::Other) return refuse(tr("This object can't be copied."));
    Sheet &s = sheetState(sheet);
    ensureBuilt(sheet, *o);
    if (!o->made || o->meta.element.isNull()) return refuse(tr("This object can't be shown here, so it can't be copied."));
    QString text;
    {
        QTextStream ts(&text);
        o->meta.element.save(ts, -1);
    }
    QByteArray xml = text.toUtf8();
    if (xml.size() > jp::crunch::kMaxClipElementBytes) return refuse(tr("This object is too large to copy."));
    // the namespaces its element uses (the anchor that holds it will declare the usual three)
    QByteArray namespaces;
    const QDomNamedNodeMap attrs = o->meta.element.ownerDocument().documentElement().attributes();
    for (int i = 0; i < attrs.size() && i < 64; ++i) {
        const QDomAttr a = attrs.item(i).toAttr();
        if (a.name().startsWith(QLatin1String("xmlns:")) && a.name() != QLatin1String("xmlns:xdr") && a.name() != QLatin1String("xmlns:a") && a.name() != QLatin1String("xmlns:r"))
            namespaces += " " + a.name().toUtf8() + "=\"" + xmlscan::escapeAttribute(a.value()) + "\"";
    }
    // the pictures it names
    const Package &package = o->ownPackage ? *o->ownPackage : m_book->objectPackage();
    const QString part = o->ownPackage ? QString::fromLatin1(kPastePart) : s.drawingPart;
    QHash<QString, QString> tokens;
    QList<jp::crunch::ClipMedia> media;
    qint64 total = 0;
    for (const QString &rid : namedRelationships(xml)) {
        const Relationship r = package.relationship(part, rid);
        if (r.id.isEmpty() || r.external || !r.type.endsWith(QLatin1String("/image")) || !package.hasPart(r.target))
            return refuse(tr("This object uses something that is not a picture in the workbook (a link, say), so it can't be copied."));
        const QByteArray bytes = package.part(r.target);
        total += bytes.size();
        if (bytes.isEmpty() || bytes.size() > jp::crunch::kMaxClipMediaBytes || total > jp::crunch::kMaxClipMediaTotal || media.size() >= jp::crunch::kMaxClipMedia) return refuse(tr("The pictures in this object are too large to copy."));
        jp::crunch::ClipMedia m;
        m.token = QStringLiteral("rIdPaste%1Z").arg(media.size());
        m.extension = r.target.mid(r.target.lastIndexOf(QLatin1Char('.')) + 1).toLower();
        bool plain = !m.extension.isEmpty() && m.extension.size() <= 8;
        for (const QChar ch : m.extension) plain = plain && ch.isLetterOrNumber();
        if (!plain) return refuse(tr("This object has a picture this program can't copy."));
        m.contentType = package.contentType(r.target);
        if (m.contentType.isEmpty()) m.contentType = QStringLiteral("image/") + m.extension;
        m.bytes = bytes;
        tokens.insert(rid, m.token);
        media.append(m);
    }
    jp::crunch::ObjectClip c;
    const QString kind = o->meta.element.localName();
    c.kind = kind == QLatin1String("pic") ? QStringLiteral("picture") : kind == QLatin1String("grpSp") ? QStringLiteral("group") : kind == QLatin1String("cxnSp") ? QStringLiteral("connector") : QStringLiteral("shape");
    const jp::grid::ObjectBox box = m_layer.boxNow(id);
    c.width = std::clamp(box.w, 4.0, 20000.0);
    c.height = std::clamp(box.h, 4.0, 20000.0);
    c.sheetName = m_book->info().sheets[sheet].name;
    c.elementXml = remapIds(xml, tokens);
    c.namespaces = namespaces;
    c.media = media;
    if (!o->refs.isEmpty() && isBarcodeItem(o->item.get())) {
        // (a barcode linked to a cell is copied linked to the cell it reads now)
        BarcodeMarker marker = readBarcodeMarkerXml(c.elementXml, namespaces);
        if (!marker.isEmpty() && o->provisional) {
            // (made with a stand-in picture: the copy is made with the real one)
            jp::crunch::ObjectClip full;
            marker.settings.insert(QStringLiteral("cell"), o->refs.front());
            if (!jp::crunch::barcodeClip(marker.settings, &full)) return refuse(tr("This object can't be copied."));
            c.elementXml = full.elementXml;
            c.namespaces = full.namespaces;
            c.media = full.media;
        } else if (!marker.isEmpty()) {
            marker.settings.insert(QStringLiteral("cell"), o->refs.front());
            c.elementXml = withFirstObjectBarcodeMarker(c.elementXml, barcodeMarkerExtXml(marker.settings, marker.pngHash, marker.svgHash));
        }
    }
    if (o->textLinked && !o->refs.isEmpty()) c.elementXml = withFirstObjectTextLink(c.elementXml, copyLinkRef(sheet, *o), o->linkShown, o->linkShownValid);   // (a copy shows the text its cell has now, linked to the cell it reads now)
    *clip = c;
    return true;
}

int SheetObjects::makeElement(int sheet, const jp::crunch::ObjectClip &clip, const DrawingAnchor &anchor, QString *why)
{
    auto refuse = [&](const QString &text) {
        if (why) *why = text;
        return -1;
    };
    if (!m_book || sheet < 0 || sheet >= int(m_sheets.size()) || !clip.valid() || clip.kind == QLatin1String("chart")) return refuse(tr("There is nothing to paste here."));
    if (m_book->info().sheets[sheet].kind != SheetKind::Worksheet) return refuse(tr("A chart sheet holds one chart. Put objects on a worksheet."));
    Sheet &s = sheetState(sheet);
    if (addedCount() >= m_limits.maxAdded)
        return refuse(tr("%1 new objects are as many as JeffCrunch saves in one go. Save the workbook, and then add more.").arg(jp::systemLocale().toString(m_limits.maxAdded)));
    if (m_objectsMade - m_deadMade >= kMaxWorkbookObjects) return refuse(tr("The workbook has as many objects as JeffCrunch holds (%1).").arg(jp::systemLocale().toString(kMaxWorkbookObjects)));
    qint64 held = pastedBytesHeld();
    for (const jp::crunch::ClipMedia &m : clip.media) held += m.bytes.size();
    if (held > m_limits.maxBytes)
        return refuse(tr("The pictures put in since the last save are as many as JeffCrunch saves in one go (%1 MB). Save the workbook, and then paste more.").arg(jp::systemLocale().toString(m_limits.maxBytes >> 20)));
    knowShapeIds(sheet, s);
    // the element in a document of its own
    QByteArray wrapped = "<w xmlns:xdr=\"http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"" + clip.namespaces + ">" + clip.elementXml + "</w>";
    auto doc = std::make_shared<QDomDocument>();
    QString problem;
    if (!parseXml(wrapped, doc.get(), &problem)) return refuse(tr("The object on the clipboard can't be read."));
    QDomElement el = doc->documentElement().firstChildElement();
    if (el.isNull()) return refuse(tr("The object on the clipboard can't be read."));
    // its numbers in the drawing: each shape in it a new one
    qint64 nextId = s.nextShapeId;
    QString name, description;
    qint64 firstId = 0;
    int count = 0;
    std::function<bool(QDomElement &, int)> number = [&](QDomElement &e, int depth) {
        if (depth > 64 || count > 1000) return false;
        if (e.localName() == QLatin1String("cNvPr")) {
            ++count;
            if (name.isEmpty()) name = e.attribute(QStringLiteral("name"));
            if (count == 1) description = e.attribute(QStringLiteral("descr"));
            if (!firstId) firstId = nextId;
            e.setAttribute(QStringLiteral("id"), QString::number(nextId++));
        }
        for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement())
            if (!number(c, depth + 1)) return false;
        return true;
    };
    if (!number(el, 0)) return refuse(tr("The object on the clipboard has more parts than JeffCrunch keeps."));
    s.nextShapeId = nextId;
    QString text;
    {
        QTextStream ts(&text);
        el.save(ts, -1);
    }
    // a package of its own, with the pictures it names, so that it is read as any object of a drawing is
    jp::ZipWriter zip;
    QByteArray types = "<?xml version=\"1.0\"?><Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\"><Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/><Default Extension=\"xml\" ContentType=\"application/xml\"/>";
    QSet<QString> seen;
    for (const jp::crunch::ClipMedia &m : clip.media)
        if (!seen.contains(m.extension.toLower())) {
            seen.insert(m.extension.toLower());
            types += "<Default Extension=\"" + xmlscan::escapeAttribute(m.extension) + "\" ContentType=\"" + xmlscan::escapeAttribute(m.contentType) + "\"/>";
        }
    types += "</Types>";
    zip.add(QStringLiteral("[Content_Types].xml"), types, true);
    zip.add(QStringLiteral("xl/drawings/p.xml"), QByteArray("<xdr:wsDr xmlns:xdr=\"http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing\"/>"), true);
    QByteArray rels;
    for (int i = 0; i < clip.media.size(); ++i) {
        const jp::crunch::ClipMedia &m = clip.media[i];
        zip.add(QStringLiteral("xl/media/paste%1.%2").arg(i).arg(m.extension), m.bytes, true);
        rels = rels.isEmpty() ? QByteArray() : rels;
        rels += relationshipXml(m.token, QStringLiteral("image"), QStringLiteral("../media/paste%1.%2").arg(i).arg(m.extension));
    }
    zip.add(QStringLiteral("xl/drawings/_rels/p.xml.rels"), "<?xml version=\"1.0\"?><Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">" + rels + "</Relationships>", true);
    auto package = std::make_shared<Package>();
    if (!package->readLazy(zip.finish(), &problem)) return refuse(tr("The object on the clipboard can't be read."));
    auto context = std::make_shared<DrawingContext>(*baseContext());
    context->package = package.get();
    context->part = QString::fromLatin1(kPastePart);
    // (a barcode made again for one that is there: the old one's place among the barcodes a document honors is the new one's until the step is done)
    const bool room = clip.provisional && m_budget.barcodes > 0;
    if (room) --m_budget.barcodes;
    jp::ItemPtr item = readShownShape(el, *context);
    if (room && !isBarcodeItem(item.get())) ++m_budget.barcodes;
    if (!item) return refuse(tr("The object on the clipboard can't be drawn."));
    if (clip.provisional && !isBarcodeItem(item.get())) return refuse(tr("The workbook has as many barcodes as JeffCrunch draws (%1).").arg(jp::systemLocale().toString(kMostBarcodesHonored)));   // (a stand-in picture is shown only by a barcode that is drawn)
    auto o = std::make_shared<Object>();
    o->id = s.nextId++;
    o->added = true;
    o->madeHere = true;
    o->deleted = true;
    const QString kind = el.localName();
    o->meta.kind = kind == QLatin1String("pic") ? ObjectKind::Picture : kind == QLatin1String("grpSp") ? ObjectKind::Group : kind == QLatin1String("cxnSp") ? ObjectKind::Connector : ObjectKind::Shape;
    o->meta.name = name.isEmpty() ? newName(sheet, o->meta.kind) : name;
    o->meta.description = description;   // (its alternative text: that of the object it was made from, or of the picture put in)
    o->meta.id = firstId;
    o->meta.anchor = anchor;
    o->meta.element = el;
    o->meta.ordinal = -1;
    o->fileAnchor = o->base = o->anchor = anchor;
    o->frozen = anchor.kind != AnchorKind::TwoCell;
    o->placements.push_back(jp::crunch::AnchorPlacement{int(m_applied.size()), anchor});
    o->item = item;
    o->ownDoc = doc;
    o->ownPackage = package;
    o->ownContext = context;
    o->pasteXml = text.toUtf8();
    o->pasteNamespaces = clip.namespaces;
    o->pasteMedia = clip.media;
    o->provisional = clip.provisional;
    o->built = o->made = true;
    linkBarcode(sheet, *o, true);
    linkMadeShape(sheet, *o);
    if (isBarcodeItem(item.get()) && !room) m_budget.barcodes = std::max(0, m_budget.barcodes - 1);   // (it is taken away until its step is done: it takes a place among the barcodes then)
    ++m_objectsMade;
    o->counted = true;
    ++m_deadMade;
    ++s.counts.shown;
    switch (o->meta.kind) {
    case ObjectKind::Picture: ++s.counts.pictures; break;
    case ObjectKind::Group: ++s.counts.groups; break;
    case ObjectKind::Connector: ++s.counts.connectors; break;
    default: ++s.counts.shapes; break;
    }
    s.objects.push_back(o);
    if (sheet == m_shown) {
        m_layer.addObject(layerObject(sheet, o));
        m_layer.setDeleted(o->id, true);
    }
    return o->id;
}

bool SheetObjects::canEditChart(int sheet, int id, QString *why, bool onChartSheet)
{
    auto refuse = [&](const QString &text) {
        if (why) *why = text;
        return false;
    };
    Sheet &s = sheetState(sheet);
    Object *o = find(sheet, id);
    if (!o || o->meta.kind != ObjectKind::Chart) return refuse(tr("This is not a chart."));
    ensureBuilt(sheet, *o);
    if (!o->chart || !o->made) return refuse(tr("This chart can't be shown here, so it can't be changed."));
    if (isChartSheet(sheet) && !onChartSheet) return refuse(tr("This chart is on a chart sheet."));
    if (o->added || o->chart != o->fileChart) return true;   // (made here, or changed here: the model is what there is)
    if (o->editable < 0) {
        int same = 0;
        for (const DrawingObject &d : std::as_const(s.drawing.objects))
            if (!d.chartPart.isEmpty() && d.chartPart.compare(o->meta.chartPart, Qt::CaseInsensitive) == 0) ++same;
        QString problem;
        o->editable = 1;
        if (same > 1) {
            o->editable = 0;
            o->editWhy = tr("The file stores this chart together with %n other(s), so it can't be changed here.", nullptr, same - 1);
        } else if (!chartIsFullyModeled(m_book->objectPackage().part(o->meta.chartPart), &problem)) {
            o->editable = 0;
            o->editWhy = tr("This chart has something JeffCrunch can't keep when it changes a chart (%1). It can be moved, sized, and deleted.").arg(problem);
        }
    }
    if (o->editable == 0) return refuse(o->editWhy);
    return true;
}

Chart SheetObjects::chartNow(int sheet, int objectId)
{
    for (const std::shared_ptr<Object> &o : sheetState(sheet).objects)
        if (o->id == objectId) {
            ensureBuilt(sheet, *o);
            if (!o->chart) return Chart();
            Chart c = *o->chart;
            setChartRefs(&c, o->refs);
            if (m_cells) {
                applyChartCells(&c, sheet, *m_cells);
                if (o->added || o->chart != o->fileChart) applyChartFormats(&c, sheet, *m_cells);
            }
            return c;
        }
    return Chart();
}

void SheetObjects::chartRefCounts(int sheet, int objectId, int *refs, int *found, QStringList *missed)
{
    *refs = *found = 0;
    if (!m_cells) return;
    for (const std::shared_ptr<Object> &o : sheetState(sheet).objects) {
        if (o->id != objectId) continue;
        ensureBuilt(sheet, *o);
        for (const QString &ref : std::as_const(o->refs)) {
            if (ref.isEmpty()) continue;
            ++*refs;
            QVector<ChartBlock> blocks;
            if (chartBlocks(ref, sheet, *m_cells, &blocks)) ++*found;
            else if (missed) *missed << ref;
        }
        return;
    }
}

QVector<ChartBlock> SheetObjects::chartReads(int sheet, int objectId)
{
    if (!m_cells) return {};
    for (const std::shared_ptr<Object> &o : sheetState(sheet).objects)
        if (o->id == objectId) {
            ensureBuilt(sheet, *o);
            if (!o->chart) return {};
            Chart c = *o->chart;
            setChartRefs(&c, o->refs);
            return jp::office::sheet::chartReads(c, sheet, *m_cells);
        }
    return {};
}

DrawingAnchor SheetObjects::anchorOf(int sheet, int objectId)
{
    if (isSlicerId(objectId)) return m_slicers.anchorOf(sheet, objectId);
    if (isEmbedId(objectId)) return m_embeds.anchorOf(sheet, objectId);
    for (const std::shared_ptr<Object> &o : sheetState(sheet).objects)
        if (o->id == objectId) return o->anchor;
    return DrawingAnchor();
}

} // namespace jp::crunch
